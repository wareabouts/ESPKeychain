#define KEYCHAIN_OTA_TEST 1
#include "Update.cpp"

using ota::Stage;
using ota::status;
using std::string;
using std::to_string;

constexpr uint32_t newer=ota::build+1;
static const string base=string("https://wareabouts.github.io/ESPKeychain/updates/")+ota::profile;
static const string image=string(1,char(0xe9))+string(5018,'\0');
static const string header=string("ESPKeychain-C6-v1|")+ota::profile+"|";
static const string signature=string(140,'b')+"\n";
static const string notes="UPDATE OVER WI-FI\nSAVE 3 NETWORKS\nCHOOSE GABARITO OR\nGAEGU IN SETTINGS\n";
static string manifest(string version=to_string(newer),size_t size=image.size(),const string& text=notes) {
  return header+version+"|"+to_string(size)+"|"+string(64,'a')+"\n"+text+signature;
}

static void failed(const char* message) {
  auto s=status();
  assert(s.stage==Stage::Failed && !s.busy() && *s.remedy && !strcmp(s.problem,message));
  assert(!m.worker && !m.selected && !m.reboot);
  ota::install(true,true); // A failure must require a new explicit check.
  assert(!m.worker);
}

static void process(bool online=true,bool power=true) {
  m.run();
  assert(!m.selected && !m.reboot);
  ota::poll(online,power);
}

static void available(int active=0) {
  m={};
  m.active=active;
  m.reply(manifest());
  m.cached=true;
  m.fragment=11;
  ota::check(true);
  assert(status().stage==Stage::Checking);
  ota::install(true,true);
  process(true,false); // Checking is allowed even with low charge.
  assert(m.url==base+".txt" && m.checks==1 && !m.begins);
  assert(m.signedPart==m.body.substr(0,m.body.size()-signature.size()));
  assert(status().stage==Stage::Available && status().version==newer && status().bytes==image.size());
  assert(!strcmp(status().notes.lines[0],"UPDATE OVER WI-FI"));
  assert(!strcmp(status().notes.lines[3],"GAEGU IN SETTINGS"));
}

static void loading(int active=0) {
  available(active);
  m.cached=false;
  m.reply(image);
  m.fragment=761;
  ota::install(true,true);
  assert(status().stage==Stage::Loading);
  ota::check(true); ota::install(true,true);
  assert(status().stage==Stage::Loading);
}

static void checkReleases() {
  ota::check(false);
  failed("WI-FI LOST");
  m.slots[0].size=0x140000;
  ota::check(true);
  failed("WRONG FLASH LAYOUT");
  m={};
  m.slots[1]=m.slots[0];
  ota::check(true);
  failed("WRONG FLASH LAYOUT");
  assert(!m.checks && !m.begins);

  for (bool chunked:{false,true}) {
    m={};
    m.cached=true;
    m.chunked=chunked;
    m.reply(manifest(to_string(ota::build)));
    ota::check(true);
    process();
    assert(status().stage==Stage::Current && status().version==ota::build);
    assert(!strcmp(status().notes.lines[1],"SAVE 3 NETWORKS"));
    ota::install(true,true);
    assert(!m.worker && !m.begins);
  }
  if (ota::build>1) {
    m={};
    m.reply(manifest(to_string(ota::build-1)));
    ota::check(true);
    process();
    ota::install(true,true);
    assert(!m.worker && !m.begins && status().stage==Stage::Current);
  }
  m={};
  m.reply(manifest(to_string(newer),image.size(),"ONE LINE\n"));
  ota::check(true);
  process();
  assert(status().stage==Stage::Available && !strcmp(status().notes.lines[0],"ONE LINE"));
  assert(!status().notes.lines[1][0]);
  m={};
  const string full=string(19,'X')+"\n";
  m.reply(manifest("999999",ota::slotBytes,full+full+full+full));
  ota::check(true);
  process();
  assert(status().version==999999 && status().bytes==ota::slotBytes);
  assert(strlen(status().notes.lines[3])==19);
  for (const auto& bad:{manifest("0"),manifest("01"),manifest("1000000"),
         manifest("2",1024,""),manifest("2",1024,"\n"),manifest("2",1024,notes+"MORE\n"),
         manifest("2",1024,"A"+full),manifest("2",1024,"BAD?\n"),manifest("2",1024," BAD\n"),
         manifest("2",1024,"BAD \n"),manifest("2",1024,string("A\0B\n",4)),
         manifest("2",1023),manifest("2",ota::slotBytes+1),manifest()+"\n",
         string("ESPKeychain-C6-v1|other|")+manifest().substr(header.size()),
         manifest().substr(0,manifest().size()-1),string(ota::manifestLimit+1,'A')}) {
    m={};
    m.chunked=true;
    m.reply(bad);
    ota::check(true);
    process();
    failed("UNTRUSTED RELEASE");
    assert(!m.checks && !m.begins);
  }
  m={};
  m.fault=Fault::Signature;
  m.reply(manifest());
  ota::check(true);
  process();
  failed("UNTRUSTED RELEASE");
  assert(m.checks==1 && !m.begins && !status().notes.lines[0][0]);
  m={};
  m.reply(manifest());
  ++m.length;
  ota::check(true);
  process();
  failed("GITHUB UNREACHABLE");
  assert(!m.checks);

  for (int code:{302,404,500}) {
    m={};
    m.response=code;
    m.reply(manifest());
    ota::check(true);
    process();
    failed(code==404 ? "RELEASE NOT FOUND" : "GITHUB UNREACHABLE");
    assert(!m.checks && !m.pos);
  }
  for (auto fault:{Fault::Task,Fault::Client,Fault::Connect,Fault::Headers,Fault::Read}) {
    m={};
    m.reply(manifest());
    m.fragment=29;
    m.fault=fault;
    ota::check(true);
    if (fault!=Fault::Task) process();
    failed(fault==Fault::Task || fault==Fault::Client ? "LOW MEMORY" : "GITHUB UNREACHABLE");
  }
}

static void failedImages() {
  available();
  ota::install(true,false);
  failed("POWER TOO LOW");
  available();
  ota::install(false,true);
  failed("WI-FI LOST");
  loading();
  ++m.length;
  process();
  failed("WRONG IMAGE SIZE");
  assert(!m.begins);
  loading();
  m.body[0]='x';
  process();
  failed("BAD DOWNLOAD");
  assert(!m.begins);
  for (bool chunked:{false,true}) {
    loading();
    m.chunked=chunked;
    m.body.pop_back();
    process();
    failed(chunked ? "WRONG IMAGE SIZE" : "GITHUB UNREACHABLE");
    assert(m.aborts==1 && !m.ends);
  }
  loading();
  m.chunked=true;
  m.body+='x';
  process();
  failed("BAD DOWNLOAD");
  assert(m.aborts==1 && m.written.size()<image.size());
  loading();
  m.chunked=true;
  m.complete=false;
  process();
  failed("GITHUB UNREACHABLE");
  assert(m.aborts==1);

  for (auto fault:{Fault::Read,Fault::Begin,Fault::Write,Fault::Digest,Fault::End,Fault::Select}) {
    loading();
    m.fault=fault;
    process();
    failed(fault==Fault::Read ? "GITHUB UNREACHABLE" :
           fault==Fault::Digest || fault==Fault::End ? "BAD DOWNLOAD" : "FLASH ERROR");
    assert(m.begins==1);
    assert(m.aborts==unsigned(fault==Fault::Read || fault==Fault::Write || fault==Fault::Digest));
    assert(m.ends==unsigned(fault==Fault::End || fault==Fault::Select));
    assert(m.selects==unsigned(fault==Fault::Select));
  }
}

static void interruptedTransfers() {
  m={};
  m.reply(manifest());
  ota::check(true);
  ota::cancel();
  process();
  assert(status().stage==Stage::Idle && !m.checks && !m.begins);
  m={};
  m.reply(manifest());
  ota::check(true);
  m.now+=25001; // Across millis() rollover.
  ota::poll(true,true);
  assert(status().stage==Stage::Cancelling);
  process();
  failed("GITHUB UNREACHABLE");
  assert(!m.checks);
  loading();
  ota::cancel();
  ota::cancel();
  process();
  assert(status().stage==Stage::Idle && !m.begins);
  loading();
  m.afterChunk=[] { ota::cancel(); };
  process();
  assert(status().stage==Stage::Idle && m.aborts==1 && !m.ends);
  loading();
  m.afterChunk=[] { ota::poll(false,true); };
  process();
  failed("WI-FI LOST");
  assert(m.aborts==1);
  loading();
  m.afterChunk=[] { m.now+=180001; ota::poll(true,true); };
  process();
  failed("GITHUB UNREACHABLE");
  assert(m.aborts==1);
  loading();
  m.afterChunk=[] { ota::poll(true,false); };
  process();
  failed("POWER TOO LOW");
  assert(m.aborts==1);
  loading();
  m.beforeEnd=[] {
    ota::poll(true,true);
    assert(status().stage==Stage::Verifying);
    ota::cancel();
  };
  process();
  assert(status().stage==Stage::Idle && m.ends==1 && !m.selects);
  loading(1);
  m.on=false; // Slide off after all bytes have been transferred.
  process();
  failed("POWER TOO LOW");
  assert(m.ends==1 && !m.selects);
  loading(1);
  process(true,false);
  failed("POWER TOO LOW");
  assert(m.ends==1 && !m.selects);
}

int main() {
  assert(!ota::adequatePower(3749,true) && ota::adequatePower(3750,false));
  assert(!ota::adequatePower(0,false) && ota::adequatePower(0,true));
  if (!ota::supported) {
    ota::check(true);
    failed("WRONG FLASH LAYOUT");
    return 0;
  }
  checkReleases();
  failedImages();
  interruptedTransfers();
  loading(1);
  m.cached=m.chunked=true;
  m.afterChunk=[] {
    ota::poll(true,true);
    assert(status().stage==Stage::Loading && status().received==m.written.size());
  };
  process();
  assert(m.url==base+"-"+to_string(newer)+".bin");
  assert(m.written==image && m.hashed==image && m.selected && m.ends==1);
  assert(status().stage==Stage::Restarting && status().received==image.size());
  ota::cancel();
  m.now+=849;
  ota::poll(false,false);
  assert(!m.reboot);
  ++m.now;
  ota::poll(true,true);
  assert(m.reboot && m.selects==1);
  puts("OTA passed: release checks, cached and streamed HTTP, failures, cancellation, slot selection and restart");
}
