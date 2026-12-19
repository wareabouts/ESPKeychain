// Synthetic networks only. Tests the actual tilt hit zones and the NVS boundary.
#include "JoinScreen.h"
#include <cassert>
#include <cstdio>
#include <string>

struct Panel : MenuServices {
  JoinScreen form;
  Status info;
  std::string lastName, lastKey;
  unsigned attempts=0;

  Status status() const override { return info; }
  void setWifi(bool on) override {
    assert(!on);
    info={};
  }
  void joinWifi(const char* name,const char* key) override {
    ++attempts;
    lastName=name;
    lastKey=key;
    info.wifi=Wifi::Connecting;
    info.ssid=lastName.c_str();
  }
  void drawQR(keychain::Screen&) const override { assert(false); }

  void draw(bool pending=false) {
    keychain::Screen s{};
    form.draw(s,{},pending,info);
    assert(s.dirty);
  }
  void open() {
    setWifi(false);
    form.begin(false);
    draw();
  }
  bool tap(int x,int y) {
    const bool done=form.select(*this,{x,y});
    if (!done) draw();
    return done;
  }
  bool containsKey() const {
    const char* bytes=reinterpret_cast<const char*>(&form);
    for(size_t i=0;i+lastKey.size()<=sizeof form;++i)
      if (!memcmp(bytes+i,lastKey.data(),lastKey.size())) return true;
    return false;
  }
  void typeKey(int column) {
    for(int i=0;i<8;++i) assert(!tap(6+13*column,46));
    assert(!tap(115,116));
    assert(lastKey==std::string(8,char('1'+column)));
    assert(info.wifi==Wifi::Connecting);
    assert(containsKey());
  }
  void type(int column) {
    open();
    if (!form.editing()) assert(!tap(60,100)); // + New Network
    assert(form.editing());
    assert(!tap(6+13*column,46));
    assert(!tap(115,116));
    typeKey(column);
    assert(lastName==std::string(1,char('1'+column)));
  }
  void online() { info.wifi=Wifi::Connected; draw(); }
};

static void preview() {
  Panel p;
  const char example[64]="example-key";
  const char demo[33]="Demo Studio", lab[33]="Demo Lab";
  assert(SavedNetworks::save(0,demo,example) && SavedNetworks::save(1,lab,example));
  auto capture=[&](int x,int y) {
    keychain::Screen s{};
    p.info.batteryMv=3952;
    p.form.draw(s,{x,y},false,p.info);
    fwrite(s.pixels,1,sizeof s.pixels,stdout);
  };
  p.open();
  capture(70,52);
  assert(!p.tap(70,52));
  capture(82,53);
  p.online();
  p.info.ip="192.0.2.15";
  capture(82,53);
  p.open();
  capture(116,28);
  assert(!p.tap(116,28));
  capture(90,99);
}

int main(int argc,char** argv) {
  if (argc==2 && !strcmp(argv[1],"--frames")) { preview(); return 0; }
  using namespace fakeNvs;
  using Wifi=MenuServices::Wifi;
  Panel panel;
  flash["progress/stages"]={1};
  flash["highscores"]={2};
  panel.type(0);
  assert(panel.form.back(panel) && panel.info.wifi==Wifi::Off && !panel.containsKey());
  panel.type(0);
  panel.info.wifi=Wifi::Connected;
  panel.draw(true); // A pending cancel at the instant DHCP responds cannot opt in.
  assert(panel.tap(18,95) && !panel.containsKey());
  panel.type(0);
  panel.online();
  assert(panel.tap(95,95) && !panel.containsKey()); // Skip
  panel.type(0);
  panel.online();
  panel.form.clear(); // Launcher timeout
  assert(!panel.containsKey() && !writes);

  panel.type(0);
  panel.online();
  failWrite=true;
  assert(!panel.tap(18,95) && !writes && panel.containsKey());
  failWrite=false;
  assert(panel.tap(18,95) && writes==1 && !panel.containsKey());
  assert(flash.count("wifiSaved/net1")==1);
  Panel restart;
  restart.open();
  assert(!restart.form.editing() && !restart.attempts);
  assert(!restart.tap(40,25) && restart.lastName=="1" && restart.lastKey=="11111111");
  assert(!restart.containsKey());
  restart.info.wifi=Wifi::JoinError;
  restart.draw();
  assert(!restart.tap(18,95) && restart.attempts==2 && !restart.containsKey());
  restart.info.wifi=Wifi::JoinError;
  assert(!restart.tap(93,95) && restart.form.editing()); // Edit a saved key
  restart.typeKey(3);
  restart.online();
  assert(restart.tap(18,95) && !restart.containsKey() && writes==2);
  restart.open();
  assert(!restart.tap(40,25) && restart.lastName=="1" && restart.lastKey=="44444444");
  restart.online();
  assert(restart.tap(20,95) && writes==2); // No second prompt on recall

  for(int i=1;i<3;++i) {
    panel.type(i);
    panel.online();
    assert(panel.tap(20,95));
  }
  assert(writes==4 && flash.size()==5);
  panel.type(3);
  panel.online();
  assert(!panel.tap(20,95)); // All slots occupied
  assert(!panel.tap(40,50)); // Select the second to replace
  assert(!panel.tap(93,95) && writes==4); // Cancel
  assert(!panel.tap(40,50) && panel.tap(20,95));
  assert(writes==5 && flash.size()==5 && !panel.containsKey());
  panel.open();
  assert(!panel.tap(40,50) && panel.lastName=="4" && !panel.containsKey());
  assert(!panel.form.back(panel) && panel.info.wifi==Wifi::Off);
  assert(!panel.tap(115,50) && !panel.tap(93,95) && writes==5); // Cancel Forget
  failWrite=true;
  assert(!panel.tap(115,50) && !panel.tap(20,95) && writes==5);
  failWrite=false;
  assert(!panel.tap(20,95) && writes==6 && !flash.count("wifiSaved/net2"));

  const unsigned old=panel.attempts;
  failOpen=true;
  panel.open();
  assert(!panel.tap(35,27) && panel.attempts==old);
  failOpen=false;
  assert(!panel.tap(35,27) && panel.attempts==old); // Retry only reloads list
  failRead=true;
  assert(!panel.tap(35,27) && panel.attempts==old);
  failRead=false;
  flash["wifiSaved/net1"].assign(97,'x'); // Missing terminators
  flash["wifiSaved/net3"].resize(10);
  panel.open();
  assert(!panel.tap(35,27) && !panel.tap(35,73) && panel.attempts==old);
  assert(!panel.tap(115,27) && !panel.tap(20,95));
  assert(!panel.tap(115,73) && !panel.tap(20,95));
  assert(panel.form.editing() && flash.size()==2);
  assert(flash.at("progress/stages")[0]==1 && flash.at("highscores")[0]==2);
  char name[33]{}, key[64]{};
  memset(name,'N',32); memset(key,'K',63);
  assert(!SavedNetworks::save(3,name,key));
  assert(SavedNetworks::save(0,name,key));
  panel.open();
  assert(!panel.tap(32,25) && panel.lastName==name && panel.lastKey==key && !panel.containsKey());
  puts("Saved Wi-Fi passed: consent, recall, recovery, bounded replacement, forget and isolation");
}
