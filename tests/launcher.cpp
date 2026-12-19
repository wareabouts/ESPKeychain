// Capture the same one-bit screens a player sees. Radio and telemetry data
// here are synthetic. Previews never include QR codes or credentials.
#include "Sand.h"
#include "Labyrinth.h"
#include "Launcher.h"
#include "Ink.h"
#include "Jelly.h"
#include "Hunter.h"
#include "Orbit.h"
#include <utility>
#include "Racing.h"
#include "Swarm.h"
#include "Dogfight.h"
#include "Gino.h"
#include "ScreenShow.h"
#include "BatteryArt.h"
#include <cassert>
#include <cstdio>

struct SimulatedServices : MenuServices {
  Status info;
  unsigned starts = 0, stops = 0, soundActions = 0;
  mutable unsigned codes = 0;
  unsigned joins=0, checks=0, installs=0, cancels=0;
  ota::Status job;
  ota::Status updateStatus() const override { return job; }
  void checkUpdate() override {
    assert(info.wifi==Wifi::Connected && !job.busy());
    ++checks;
    job={ota::Stage::Checking};
  }
  void installUpdate() override {
    assert(job.stage==ota::Stage::Available && info.wifi==Wifi::Connected);
    ++installs;
    job.stage=ota::Stage::Loading;
  }
  void cancelUpdate() override {
    assert(job.busy());
    ++cancels;
    job.stage=ota::Stage::Cancelling;
  }
  bool fail = false, failStop = false;
  SimulatedServices() {
    info.cpuMHz=160;
    info.freeKiB=203;
    info.uptimeSec=154;
    info.sketchBytes=1192070;
    info.slotBytes=1966080;
    info.nvsUsed=43;
    info.nvsTotal=630;
  }

  Status status() const override { return info; }
  void setVolume(unsigned level) override {
    assert(level<4);
    info.volume=level;
    ++soundActions;
  }
  void setBrightness(unsigned level) override { info.brightness=level; }
  void setMusic(bool enabled) override { info.music=enabled; }
  void joinWifi(const char* name,const char* password) override {
    assert(!strcmp(name,"a"));
    assert(!strcmp(password,joins==1 ? "11111112" : "11111111"));
    ++joins;
    info.wifi=Wifi::Connecting;
    info.ssid="a"; info.password=""; info.ip="";
  }
  void setWifi(bool on) override {
    if (!on) {
      ++stops;
      info.wifi=failStop ? Wifi::StopError : Wifi::Off;
      return;
    }
    ++starts;
    info.wifi=fail ? Wifi::Error : Wifi::Ready;
    info.ssid="KEY-DEMO";
    info.password="SIMULATION222222";
    info.ip="192.168.4.1";
  }
  void drawQR(keychain::Screen& s) const override {
    ++codes;
    s.clear();
    s.plot(0,0);
  }
};

struct Device {
  Launcher launcher;
  keychain::Frame f{};
  keychain::Screen screen;
  template<size_t N> Device(Launcher::App (&apps)[N], SimulatedServices& services, Scores* scores=nullptr)
    : launcher(apps,&services,scores) {
    launcher.begin();
    f.nowMs = UINT32_MAX-1000;
    f.gravityX = .325f;
    f.gravityY = -.537f;
    step(0);
  }

  void step(unsigned ms) {
    f.nowMs += ms;
    f.deltaMs = ms;
    screen.dirty = false;
    launcher.update(f,screen);
    f.tapReleased=f.doubleTap=f.singleTap=f.pressed=f.released=f.longPress=false;
  }
  void move(int x,int y) {
    f.gravityX=(x-64)/125.f;
    f.gravityY=(y-64)/125.f;
    for(int i=0;i<22;++i)step(16);
  }
  void point(unsigned i,unsigned n) {
    const auto cell=menu::Grid{n,0}.rect(i);
    move(cell.x+cell.w/2,cell.y+cell.h/2);
  }
  void key(int x,int y) { move(x,y); tap(); }
  void pick(unsigned i,unsigned n) { point(i,n); tap(); }
  void tap(bool wait=true) {
    f.pressed=f.held=true;
    step(10);
    f.released=f.tapReleased=true;
    f.held=false;
    step(50);
    if (wait) {
      f.singleTap=true;
      step(321);
    }
  }
  void hold(bool levelMenu=true) {
    f.pressed=f.held=true;
    step(50);
    f.longPress=true;
    step(keychain::holdMs);
    f.held=false;
    f.released=true;
    step(100);
    if (levelMenu && named("Center")) level();
  }
  void back() {
    tap(false);
    f.held=f.pressed=true;
    step(70);
    f.held=false;
    f.doubleTap=f.tapReleased=f.released=true;
    step(60);
  }
  void level() {
    assert(named("Center"));
    f.accelZ=1;
    f.gravityX=f.gravityY=0;
    step(500); step(320);
  }
  bool named(const char* title) const { return !strcmp(launcher.name(),title); }
};

static bool equal(const keychain::Screen& a,const keychain::Screen& b) {
  return !memcmp(a.pixels,b.pixels,sizeof a.pixels);
}

static void checkRegistration() {
  struct Dummy : keychain::Game {
    int starts=0;
    void begin() override { ++starts; }
    void update(const keychain::Frame&,keychain::Screen&) override {}
  } a,b,c;
  SimulatedServices services;
  Launcher::App apps[]={{a,"FIRST","A"},{b,"SECOND","B"},{c,"THIRD","C"}};
  Device d(apps,services);
  assert(a.starts==1 && !b.starts && !c.starts);
  d.hold();
  assert(d.named("Menu"));
  d.pick(0,4); // A launcher without records omits Best.
  assert(d.named("Apps"));
  d.point(2,3);
  d.tap(false);
  d.point(1,3); // Button movement should not change the selection.
  d.f.singleTap=true;
  d.step(321);
  d.level();
  assert(d.named("THIRD") && c.starts==1 && !b.starts);
  d.hold();
  d.pick(0,4);
  d.pick(0,3);
  d.level();
  assert(d.named("FIRST") && a.starts==1 && !services.starts);
}

static void checkCentering() {
  struct TestApp : keychain::Game {
    keychain::Frame last{};
    int frames=0;
    void update(const keychain::Frame& f,keychain::Screen&) override { last=f;++frames; }
    bool centerOnPress() const override { return true; }
  } original,driving;
  SimulatedServices services;
  Launcher::App apps[]={{original,"FIRST","TEST"},{driving,"DRIVE","TEST",menu::Icon::Car}};
  Device d(apps,services);
  d.hold(); d.pick(0,4); d.pick(1,2);
  assert(d.named("Center") && !driving.frames);
  d.back();
  assert(d.named("Apps") && !driving.frames);
  d.pick(1,2);
  d.f.gravityX=0; d.f.gravityY=.7f; d.f.accelZ=.7f;
  d.step(520);
  d.f.gravityY=1; d.f.accelZ=0;
  d.step(260);  // Motion during settling starts another sample interval.
  d.step(200);
  assert(d.named("Center") && !driving.frames);
  d.step(120);
  const auto& f=driving.last;
  assert(d.named("DRIVE") && f.relativeTilt && f.redraw && !f.deltaMs);
  assert(fabsf(f.gravityY)<.001f && fabsf(f.gravityX)<.001f);
  d.f.accelZ=.4f; d.f.gravityY=.9165f;
  d.step(40);
  assert(f.gravityY<-.39f && f.accelZ==.4f);
  d.tap(false);
  d.f.accelZ=.6f; d.f.gravityY=.8f;
  d.f.singleTap=true; d.step(321);
  // Confirmed single captures the press, not the later lean.
  assert(f.gravityY<-.2f && f.gravityY>-.26f);
  d.f.accelZ=.4f; d.f.gravityY=.9165f; d.step(20);
  assert(fabsf(f.gravityY)<.001f);
  d.hold(false);
  assert(d.named("Center"));
  d.f.gravityY=1; d.f.accelZ=0;
  d.step(500); d.step(320);
  assert(d.named("Menu"));
  d.f.accelZ=.4f; d.f.gravityY=.9165f;
  d.back();
  assert(d.named("DRIVE") && f.relativeTilt && fabsf(f.gravityY)<.001f);
}

static void checkAim() {
  keychain::Frame f{};
  f.deltaMs=8;
  menu::Aim sight;
  for (int i=0;i<100;++i) {
    f.gravityX=i%2 ? -.018f : .018f;
    sight.follow(f);
    assert(sight.x==64 && sight.y==64);
  }
  f.gravityX=.4f;
  for (int i=0;i<6;++i) sight.follow(f);
  assert(sight.x>107 && sight.x<=114);
  f.gravityX=-.4f;
  for (int i=0;i<7;++i) sight.follow(f);
  assert(sight.x<22);
}

static void checkAngle() {
  keychain::Frame f{};
  PlayAngle pose;
  for (int degrees : {0,30,55,80,90,100}) {
    const auto pitch=degrees*.01745329252f;
    f.gravityX=0;f.gravityY=sinf(pitch);f.accelZ=cosf(pitch);
    assert(pose.set(PlayAngle::Vector(f)));
    for (float offset : {-.38f,0.f,.38f}) {
      f.gravityX=0;f.gravityY=sinf(pitch+offset);f.accelZ=cosf(pitch+offset);
      pose.apply(f);
      assert(f.relativeTilt && fabsf(f.gravityX)<.001f && fabsf(f.gravityY-sinf(offset))<.001f);
    }
  }
  // A steering-wheel twist must never feed the pedals, even after
  // centering with a small amount of roll or pitching past vertical.
  for (int degrees : {35,60,78,90,100}) {
    const float pitch=degrees*.01745329252f;
    auto steer=[&](float a,float p) {
      f.gravityX=sinf(a)*sinf(p);
      f.gravityY=cosf(a)*sinf(p);
      f.accelZ=cosf(p);
    };
    steer(.13f,pitch);
    pose.set(PlayAngle::Vector(f));
    for (float offset : {-.4f,0.f,.4f}) for (float twist : {-.6f,0.f,.6f}) {
      steer(.13f+twist,pitch+offset);
      pose.apply(f,true);
      assert(fabsf(f.gravityY-sinf(offset))<.001f);
      assert(fabsf(f.gravityX-sinf(twist)*sinf(pitch+offset))<.001f);
    }
  }
  // Upright steering leaves gas and brake at zero.
  f.gravityX=0;f.gravityY=1;f.accelZ=0;
  pose.set(PlayAngle::Vector(f));
  f.gravityX=.6f;f.gravityY=.8f;
  pose.apply(f);
  assert(f.gravityX>.59f && fabsf(f.gravityY)<.001f);
  f.gravityX=.22f;f.gravityY=.82f;f.accelZ=.5f;
  pose.set(PlayAngle::Vector(f));
  pose.apply(f);
  assert(fabsf(f.gravityX)<.001f && fabsf(f.gravityY)<.001f);
}

static void checkTiles() {
  for (unsigned count=1;count<=33;++count) {
    unsigned next=0;
    for (menu::Grid g{count,0};g.page<g.pages();++g.page) {
      for (unsigned i=0;i<g.size();++i) {
        const auto cell=g.rect(i);
        if (count>=7 && count<=9) {
          assert(cell.w==40 && cell.h==30 && cell.x==2+int(i%3)*42);
          menu::Aim empty;
          empty.x=110; empty.y=90;
          if (count<9) assert(g.index(g.pick(empty))>count);
        }
        assert(cell.w>=40 && cell.h>=18 && cell.x+cell.w<128 && cell.y+cell.h<112);
        if (g.index(i)!=count) { assert(g.index(i)==next); ++next; }
        for(int x=cell.x;x<cell.x+cell.w;++x) for(int y=cell.y;y<cell.y+cell.h;++y) {
          menu::Aim aim;
          aim.x=x;
          aim.y=y;
          assert(g.pick(aim)==i);
        }
      }
    }
    assert(next==count);
  }
}

static void checkWifi(Device& d,SimulatedServices& services) {
  using Wifi=MenuServices::Wifi;
  d.pick(2,5);
  assert(d.named("Wi-Fi") && !services.starts);
  d.pick(2,menu::wifiCount);
  assert(!services.starts && !services.codes);
  d.point(0,menu::wifiCount);
  d.back();
  assert(d.named("Menu") && !services.starts);
  d.pick(2,5);
  d.point(0,menu::wifiCount);
  const auto offline=d.screen;
  services.fail=true;
  d.tap();
  assert(services.starts==1 && !services.codes && !equal(offline,d.screen));
  services.fail=false;
  d.tap();
  assert(services.starts==2 && services.codes==1);
  const auto qr=d.screen;
  d.step(1000);
  assert(services.codes==1 && !d.screen.dirty);
  d.back();
  assert(d.named("Wi-Fi") && !services.stops && !equal(offline,d.screen));
  d.pick(1,menu::wifiCount); // Stop host before opening the join editor.
  assert(!services.joins && services.info.wifi==Wifi::Ready);
  d.pick(2,menu::wifiCount);
  const auto details=d.screen;
  d.tap();
  assert(equal(qr,d.screen) && services.codes==2);
  d.tap(false);
  assert(equal(qr,d.screen));
  d.f.singleTap=true;
  d.step(321);
  assert(equal(details,d.screen));
  d.back();
  services.failStop=true;
  d.pick(3,menu::wifiCount);
  assert(services.stops==1 && services.info.wifi==Wifi::StopError);
  services.failStop=false;
  d.tap();
  assert(services.stops==2 && services.starts==2);
  d.pick(0,menu::wifiCount);
  assert(equal(qr,d.screen));
  services.info.wifi=Wifi::Off;
  d.step(500);
  d.point(0,menu::wifiCount);
  assert(equal(offline,d.screen));
  d.tap();
  d.tap();
  d.hold();
  assert(services.stops==3 && d.named("Wi-Fi"));
  d.pick(1,menu::wifiCount);
  const auto empty=d.screen;
  const auto hostCodes=services.codes;
  d.key(115,116); // Empty name.
  assert(services.joins==0);
  d.move(6,80); // a
  d.tap(false);
  d.move(32,80); // Button wobble cannot change a pending key.
  d.f.singleTap=true;
  d.step(321);
  d.key(115,116);
  d.key(115,116); // Empty password.
  assert(services.joins==0);
  d.back(); // Name is preserved.
  d.key(115,116);
  for(int i=0;i<8;++i)d.key(6,46);
  d.key(115,116);
  assert(services.joins==1 && services.info.wifi==Wifi::Connecting);
  auto waiting=d.screen;
  services.info.wifi=Wifi::JoinError;
  services.info.wifiHint="CHECK PASSWORD";
  d.step(500);
  assert(!equal(waiting,d.screen));
  d.tap(); // Edit only the final character.
  d.key(94,116);
  d.key(19,46);
  d.key(115,116);
  assert(services.joins==2 && services.info.wifi==Wifi::Connecting);
  services.info.wifi=Wifi::Connected;
  services.info.ip="192.0.2.8";
  d.step(500);
  auto online=d.screen;
  assert(!equal(waiting,online));
  d.back();
  d.pick(2,menu::wifiCount);
  assert(!equal(online,d.screen) && services.codes==hostCodes);
  d.tap();
  d.pick(3,menu::wifiCount);
  assert(services.stops==4 && services.info.wifi==Wifi::Off);
  d.pick(1,menu::wifiCount);
  assert(equal(empty,d.screen)); // No leftovers after disconnect.
  d.key(6,80);
  d.key(115,116);
  for(int i=0;i<8;++i)d.key(6,46);
  d.key(115,116);
  d.back(); // Cancel an in-flight connection.
  assert(services.stops==5 && services.info.wifi==Wifi::Off);
  d.back();
  assert(d.named("Menu"));
}

static void checkUpdates(Device& d,SimulatedServices& services) {
  using Wifi=MenuServices::Wifi;
  using Stage=ota::Stage;
  auto& link=services.info.wifi;
  auto& job=services.job;
  auto open=[&] {
    d.pick(menu::updateTile,menu::wifiCount);
    assert(d.named("Update"));
  };
  assert(link==Wifi::Off);
  d.pick(2,5);
  open();
  const auto offline=d.screen;
  d.tap();
  assert(!services.checks && d.named("Wi-Fi"));
  d.back(); // Empty name form to Wi-Fi.
  const auto stops=services.stops;
  link=Wifi::Ready;
  open();
  assert(!equal(offline,d.screen) && services.stops==stops);
  d.tap(); // Explicit stop before switching from host to client.
  assert(services.stops==stops+1 && link==Wifi::Off && equal(offline,d.screen));
  d.back();
  link=Wifi::Connected;
  open();
  assert(services.checks==1 && !services.installs);
  d.step(120001); // A busy panel never times out.
  assert(d.named("Update"));
  d.f.pressed=d.f.held=true;
  d.step(5);
  services.info.batteryMv=3900;
  job={Stage::Available,ota::build+1,1546240};
  d.step(300);
  d.f.longPress=true;
  d.step(450);
  assert(!services.installs); // Button already down when the offer appeared.
  d.f.released=true;
  d.f.held=false;
  d.step(20);
  d.tap();
  assert(!services.installs && services.checks==1);
  services.info.batteryMv=3660;
  d.hold();
  const auto low=d.screen;
  services.info.batteryMv=0;
  d.hold();
  assert(!services.installs && !equal(low,d.screen));
  services.info.usbHost=true;
  d.step(500);
  d.hold();
  assert(services.installs==1 && job.stage==Stage::Loading);
  d.step(120001);
  assert(d.named("Update"));
  const auto empty=d.screen;
  job.received=job.bytes/2;
  d.step(150);
  assert(!equal(empty,d.screen));
  d.back();
  assert(services.cancels==1 && d.named("Update"));
  job={};
  d.step(30);
  assert(d.named("Wi-Fi"));
  open();
  job={Stage::Failed,0,0,0,"CHECK FAILED","CHECK INTERNET"};
  d.step(500);
  const auto error=d.screen;
  d.tap();
  assert(services.checks==3 && !equal(error,d.screen));
  job={Stage::Current};
  d.step(250);
  d.hold();
  assert(services.installs==1);
  d.tap();
  assert(services.checks==4);
  job={Stage::Available,ota::build+1,1546240};
  d.step(125);
  services.info.usbHost=false;
  link=Wifi::JoinError;
  d.hold();
  assert(services.installs==1 && equal(offline,d.screen));
  d.back();
  services.info.usbHost=true;
  link=Wifi::Connected;
  open();
  job={Stage::Available,ota::build+1,1546240};
  d.step(125);
  d.hold();
  assert(services.installs==2);
  job.stage=Stage::Verifying;
  d.back();
  assert(services.cancels==2);
  job={};
  d.step(30);
  open();
  job.stage=Stage::Restarting;
  d.back();
  assert(services.cancels==2 && d.named("Update"));
  job={};
  d.back(); d.back();
  link=Wifi::Off;
  services.info.usbHost=false;
  assert(d.named("Menu"));
}

static void checkStorageAndSound(Device& d,SimulatedServices& services) {
  auto& info=services.info;
  const unsigned slot=info.slotBytes, sketch=info.sketchBytes;
  assert(menu::programPercent(info)==60);
  d.pick(0,5);
  const auto apps=d.screen;
  info.sketchBytes=slot;
  d.step(500);
  assert(menu::programPercent(info)==100 && !equal(apps,d.screen));
  d.back();
  d.pick(3,5);
  d.pick(menu::storageProbe,menu::settingsCount);
  const auto full=d.screen;
  --info.sketchBytes;
  d.step(500);
  assert(menu::programPercent(info)==99 && !equal(full,d.screen));
  info.slotBytes=0;
  d.step(500);
  assert(menu::programPercent(info)<0 && !equal(full,d.screen));
  info.slotBytes=slot;
  info.sketchBytes=sketch;
  d.step(500);
  const auto normal=d.screen;
  ++info.nvsUsed;
  d.step(500);
  assert(!equal(normal,d.screen));
  for (unsigned i=0;i<menu::probeCount;++i) d.tap();
  --info.nvsUsed;
  d.step(500);
  assert(equal(normal,d.screen) && !services.soundActions);
  d.back();

  d.pick(3,menu::settingsCount);
  assert(d.named("Brightness"));
  for (unsigned i=0;i<5;++i) {
    d.key(12+26*i,54);
    assert(info.brightness==i);
  }
  d.key(60,100);
  assert(d.named("Settings"));
  d.back();
  d.pick(8,9);
  d.pick(0,9);
  assert(d.named("Sound"));
  d.move(48,50);
  const auto muted=d.screen;
  d.tap();
  const auto low=d.screen;
  assert(!equal(muted,low) && info.volume==1 && services.soundActions==1);
  info.soundFault=true;
  d.step(500);
  const auto error=d.screen;
  assert(!equal(error,low));
  info.soundFault=false;
  info.volumeUnsaved=true;
  d.step(500);
  assert(!equal(error,d.screen) && !equal(low,d.screen) && info.volume==1);
  info.volumeUnsaved=false;
  d.key(96,95);
  assert(services.soundActions==2);
  d.key(32,95); assert(!info.music && info.volume==1);
  d.key(80,49); assert(info.volume==2);
  d.key(112,49); assert(info.volume==3);
  info.soundFault=true;
  d.key(16,49); assert(!info.volume && services.soundActions==5);
  info.soundFault=false;
  d.back();
  assert(d.named("Settings"));
  d.pick(3,9);
  assert(d.named("Font") && pixel::face()==pixel::Face::Gabarito);
  d.key(90,63);
  assert(pixel::face()==pixel::Face::Gaegu && fakeNvs::flash.at("font")[0]==1);
  const int savedWrites=fakeNvs::writes;
  d.tap();
  assert(fakeNvs::writes==savedWrites);
  fakeNvs::failWrite=true;
  d.key(90,96);
  assert(pixel::face()==pixel::Face::Pixel && fakeNvs::flash.at("font")[0]==1);
  const auto unsaved=d.screen;
  fakeNvs::failWrite=false;
  d.tap();
  assert(fakeNvs::flash.at("font")[0]==2 && !equal(unsaved,d.screen));
  pixel::setFace(pixel::Face::Gaegu);
  FontPanel{}.load();
  assert(pixel::face()==pixel::Face::Pixel);
  d.key(90,30);
  assert(pixel::face()==pixel::Face::Gabarito);
  d.back(); assert(d.named("Settings"));
  d.back();
  assert(d.named("Menu"));
  d.pick(4,5); // Direct shortcut from any paused app.
  assert(d.named("Sound") && !info.music);
  d.key(32,95); assert(info.music && info.volume==0);
  d.back(); assert(d.named("Menu"));
}

static void checkResets() {
  struct Run : keychain::Game {
    unsigned begins=0;
    void begin() override { ++begins; }
    void update(const keychain::Frame&,keychain::Screen&) override {}
  } run;
  Scores scores;
  SimulatedServices services;
  Launcher::App apps[]={{run,"TEST","TEST",Launcher::Icon::Target,Scores::Table::Hunter}};
  Device d(apps,services,&scores);
  auto& data=fakeNvs::flash;
  const auto original=data;
  data.clear();
  data["font"]={1}; data["light"]={2}; data["music"]={1}; data["volume"]={3};
  const auto settings=data;
  for (auto key:{"hunter1","orbit1","swarm1","maze1","flight1","gino1","ridge1","mesa1","harbor1","racing1"})
    data[key]={1};
  const auto records=data;
  data["progress/swarm1"]={2};
  const auto all=data;
  d.hold(); d.pick(3,5); d.pick(8,9);
  d.pick(4,9); // Empty tiles cannot trigger anything.
  assert(d.named("Settings"));
  d.pick(1,9);
  assert(d.named("Reset") && data==all);
  d.tap();
  d.pick(2,9); d.back();
  assert(data==all && run.begins==1);
  d.pick(1,9);
  fakeNvs::failWrite=true;
  d.hold();
  assert(d.named("Reset") && data==all && run.begins==1);
  fakeNvs::failWrite=false;
  d.hold();
  assert(data==records);
  d.tap(); d.back(); d.back();
  assert(d.named("TEST") && run.begins==2);
  data=all;
  d.hold(); d.pick(3,5); d.pick(8,9); d.pick(2,9);
  d.hold();
  assert(data.at("progress/swarm1")[0]==2);
  data.erase("progress/swarm1");
  assert(data==settings);
  d.tap(); d.back(); d.back();
  assert(run.begins==2);
  data=original;
}

int main(int argc,char** argv) {
  checkResets();
  checkRegistration();
  checkAim(); checkAngle(); checkCentering();
  checkTiles();
  Sand sand; Labyrinth maze; Ink ink; Jelly jelly; Hunter hunter; Orbit orbit; Racing racing; Swarm swarm; Dogfight flight; Gino gino; ScreenShow show;
  Scores scores;
  SimulatedServices services;
  Launcher::App apps[]={{sand,"FLOW","SCATTER",Launcher::Icon::Flow},
                        {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze,Scores::Table::Maze},
                        {ink,"INK","PEN",Launcher::Icon::Pen},
                        {jelly,"JELLY","BOUNCE",Launcher::Icon::Jelly},
                        {hunter,"HUNTER","FIRE",Launcher::Icon::Target,Scores::Table::Hunter},
                        {orbit,"ORBIT","FIRE",Launcher::Icon::Ship,Scores::Table::Orbit},
                        {racing,"RACING","PAUSE",Launcher::Icon::Car,Scores::Table::Racing},
                        {swarm,"SWARM","PULSE",Launcher::Icon::Swarm,Scores::Table::Swarm},
                        {flight,"DOGFIGHT","FIRE",Launcher::Icon::Plane,Scores::Table::Dogfight},
                        {gino,"GINO","JUMP",Launcher::Icon::Runner,Scores::Table::Gino},
                        {show,"SCREEN","NEXT",Launcher::Icon::Show}};
  constexpr unsigned appCount=sizeof apps / sizeof apps[0];
  Device d(apps,services,&scores);
  auto showUpdate=[&] {
    using Stage=ota::Stage;
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    services.info.wifi=MenuServices::Wifi::Connected;
    d.move(119,102);
    capture();
    d.tap(); capture();
    services.job={Stage::Available,ota::build+1,1546240};
    services.job.notes={{"UPDATE OVER WI-FI", "SAVE 3 NETWORKS", "CHOOSE GABARITO OR", "GAEGU IN SETTINGS"}};
    d.step(250); capture();
    d.hold();
    for (int i=0;i<=4;++i) {
      services.job.received=services.job.bytes*i/4;
      d.step(180);
      capture();
    }
    services.job.stage=Stage::Verifying;
    d.step(125); capture();
    services.job.stage=Stage::Restarting;
    d.step(125); capture();
  };
  if (argc==2 && !strcmp(argv[1],"--font")) {
    services.info.batteryMv=3952;
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    d.hold(); d.pick(3,5); d.pick(8,9); d.point(3,9); capture();
    d.tap();
    assert(d.named("Font"));
    for (int i=0;i<3;++i) {
      d.key(97,30+33*i); capture();
      keychain::Screen sample;
      sample.clear();
      menu::bold(sample,8,3,"FONT");
      menu::battery(sample,services.info);
      pixel::center(sample,21,"READY",2);
      pixel::center(sample,47,"FLOW",3);
      pixel::center(sample,78,"82%",4);
      pixel::center(sample,114,i==0?"GABARITO":i==1?"GAEGU":"PIXEL");
      fwrite(sample.pixels,1,sizeof sample.pixels,stdout);
    }
    return 0;
  }
  if (argc==2 && !strcmp(argv[1],"--update")) {
    services.info.batteryMv=3952;
    d.hold(); d.pick(2,5); showUpdate();
    return 0;
  }
  if (argc==2 && !strcmp(argv[1],"--keyboard")) {
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    services.info.batteryMv=3952;
    d.hold(); d.pick(2,5);
    d.point(1,menu::wifiCount); capture();
    d.tap();
    d.key(14,116); // Capital K.
    d.move(96,80); capture();
    d.tap();
    d.key(14,116);
    d.key(32,63); d.key(70,63); // ey
    d.key(68,116); d.key(45,46);
    d.move(19,46); capture();
    d.tap();
    d.move(115,116); capture();
    d.tap();
    d.move(83,63); capture();
    for (int i=0;i<8;++i)d.key(6,46);
    d.key(41,116);
    d.move(34,63); capture();
    d.tap();
    d.move(115,116); capture();
    // Synthetic connection result. Do not submit a real network request.
    return 0;
  }
  if (argc==2 && !strcmp(argv[1],"--sound")) {
    services.info.batteryMv=3952;
    d.hold(); d.pick(4,5);
    for (auto p : {std::pair<int,int>{48,49},{82,49},{32,95},{112,43}}) {
      d.key(p.first,p.second);
      fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout);
    }
    return 0;
  }
  if (argc==2 && !strcmp(argv[1],"--battery")) {
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    for (int i=0;i<44;++i) d.step(16);
    batteryArt::Badge badge;
    const auto before=d.screen;
    badge.draw(d.screen);
    capture();
    badge.restore(d.screen);
    assert(equal(before,d.screen));
    Battery battery;
    battery.sample(3500);
    battery.sample(3490);
    assert(battery.paused);
    batteryArt::reminder(d.screen,battery);
    capture();
    for (int i=0;i<7;++i) battery.sample(3900);
    assert(battery.ready());
    batteryArt::reminder(d.screen,battery);
    capture();
    return 0;
  }
  const bool preview = argc == 1 || strcmp(argv[1],"--check");
  d.hold();
  d.point(0,5);
  d.step(240);
  const auto stock=d.screen;
  services.info.usbHost=true;
  d.step(500);
  assert(!equal(stock,d.screen));
  services.info.usbHost=false;
  services.info.batteryMv=3952;
  d.step(500);
  assert(!equal(stock,d.screen));
  if (preview) {
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    capture();
    d.tap();
    services.info.usbHost=true;
    for (unsigned i=0;i<appCount;++i) {
      if (i==8) { d.point(8,9); capture(); d.tap(); }
      d.point(i%8,9); capture();
    }
    d.back(); d.point(1,5); capture();
    d.tap(); d.point(2,7); capture();
    d.tap(); d.point(1,4); capture();
    d.back(); d.back(); d.point(2,5); capture();
    d.tap(); d.point(0,menu::wifiCount); capture();
    showUpdate();
    services.job={};
    services.info.wifi=MenuServices::Wifi::Off;
    d.back(); d.back(); d.point(3,5); capture();
    d.tap();
    d.f.accelX=.537f; d.f.accelY=.291f; d.f.accelZ=.771f;
    d.f.gyroReady=true; d.f.gyroX=45.f; d.f.gyroY=-62.f; d.f.gyroZ=23.f;
    for (unsigned i=0;i<menu::settingsCount;++i) {
      if (i==8) d.pick(8,9);
      d.point(i%8,9);
      capture();
      d.tap();
      d.f.gravityX=-d.f.accelY; d.f.gravityY=-d.f.accelX;
      d.step(500);
      capture();
      if (i==menu::soundPage) {
        d.key(48,49); capture();
        d.key(32,95); capture();
      }
      d.back();
    }
    return 0;
  }
  services.info.batteryMv=0;
  d.step(500);
  assert(equal(stock,d.screen));
  d.tap();
  d.back();
  assert(d.named("Menu"));
  d.pick(1,5);
  assert(d.named("Best"));
  d.pick(8,9);
  assert(d.named("Best"));
  for (unsigned i=0;i<Scores::firstMaze;++i) {
    d.pick(i>=2 ? i+2 : i,7);
    assert(d.named("Scores") && scores.currentPage()==i);
    d.tap();
    assert(scores.currentPage()==(i+1)%Scores::firstMaze);
    d.back();
    assert(d.named("Best"));
  }
  d.pick(3,7);
  for (unsigned i=0;i<raceTracks::count;++i) {
    assert(d.named("Scores") && scores.currentPage()==Scores::racingPage+i);
    if (i+1<raceTracks::count) d.tap();
  }
  d.f.gravityX=d.f.gravityY=0;
  d.back();
  assert(d.named("Best"));
  d.pick(3,7); // Aim at Racing again after returning from Mesa.
  assert(d.named("Scores") && scores.currentPage()==Scores::racingPage);
  d.back();
  d.pick(2,7);
  for (unsigned page=0;page<4;++page) {
    assert(d.named("Boards"));
    d.pick(page,4);
    assert(d.named("Scores") && scores.currentPage()==page+Scores::firstMaze);
    d.tap();
    assert(scores.currentPage()==Scores::firstMaze+(page+1)%4);
    d.back();
  }
  d.back(); d.back();
  assert(d.named("Menu"));
  checkWifi(d,services);
  if (ota::supported) checkUpdates(d,services);
  checkStorageAndSound(d,services);
  d.pick(3,5);
  assert(d.named("Settings"));
  for (unsigned i=0;i<menu::probeCount;++i) {
    d.pick(i,menu::settingsCount);
    assert(d.launcher.needsGyro()==(i==menu::gyroProbe));
    if (!i) {
      const auto tilt=d.screen;
      d.f.gravityX=-.4f;
      d.step(50);
      assert(!equal(tilt,d.screen));
    }
    d.back();
    assert(!d.launcher.needsGyro() && d.named("Settings"));
  }
  d.back();
  assert(d.named("Menu"));
  d.back();
  assert(d.named("FLOW"));
  d.hold();
  d.pick(2,5);
  d.pick(0,menu::wifiCount);
  d.step(120001);
  assert(d.named("FLOW"));
  puts("Launcher passed: aim, play angles, latching, navigation, Wi-Fi, update confirmation, cancellation, records, sensors, storage and sound");
}
