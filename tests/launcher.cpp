// Capture the same one-bit screens a player sees. Radio and telemetry data
// here are synthetic. Previews never include QR codes or credentials.
#include "Sand.h"
#include "Labyrinth.h"
#include "Launcher.h"
#include "Ink.h"
#include "Jelly.h"
#include "Hunter.h"
#include "Orbit.h"
#include "Racing.h"
#include "BatteryArt.h"
#include <cassert>
#include <cstdio>

struct SimulatedServices : MenuServices {
  Status info;
  unsigned starts = 0, stops = 0, soundActions = 0;
  mutable unsigned codes = 0;
  bool fail = false, failStop = false;
  SimulatedServices() {
    info.cpuMHz=160;
    info.freeKiB=203;
    info.uptimeSec=154;
    info.sketchBytes=1078412;
    info.slotBytes=1310720;
    info.nvsUsed=43;
    info.nvsTotal=630;
  }

  Status status() const override { return info; }
  void setVolume(unsigned level) override {
    assert(level<4);
    info.volume=level;
    ++soundActions;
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
  void point(unsigned i,unsigned n) {
    const float a=6.2831853f*i/n;
    f.gravityX=.55f*sinf(a);
    f.gravityY=-.55f*cosf(a);
    step(16);
  }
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
  void hold() {
    f.pressed=f.held=true;
    step(50);
    f.longPress=true;
    step(keychain::holdMs);
    f.held=false;
    f.released=true;
    step(100);
  }
  void back() {
    tap(false);
    f.held=f.pressed=true;
    step(70);
    f.held=false;
    f.doubleTap=f.tapReleased=f.released=true;
    step(60);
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
  d.pick(0,3); // A launcher without records omits Best.
  assert(d.named("Apps"));
  d.point(2,3);
  d.tap(false);
  d.point(1,3); // Button movement should not change the selection.
  d.f.singleTap=true;
  d.step(321);
  assert(d.named("THIRD") && c.starts==1 && !b.starts);
  d.hold();
  d.pick(0,3);
  d.pick(0,3);
  assert(d.named("FIRST") && a.starts==1 && !services.starts);
}

static void checkSectors() {
  keychain::Frame f{};
  for (unsigned n=1; n<=26; ++n) {
    for (unsigned i=0;i<n;++i) {
      f.gravityX=TiltRing::x(i,n)/1500.f;
      f.gravityY=TiltRing::y(i,n)/1500.f;
      for (unsigned j=0;j<n;++j) assert(TiltRing::point(f,j,n)==i);
      f.gravityX=.07f; f.gravityY=.04f;
      assert(TiltRing::point(f,i,n)==i);
    }
  }
  f.gravityX=.53f; f.gravityY=-.5f;
  assert(TiltRing::point(f,0,4)==0 && TiltRing::point(f,1,4)==1);
  f.gravityX=-.53f;
  assert(TiltRing::point(f,0,4)==0 && TiltRing::point(f,3,4)==3);
}

static void checkWifi(Device& d,SimulatedServices& services) {
  d.pick(2,4);
  assert(d.named("Wi-Fi") && !services.starts);
  d.pick(1,3);
  assert(!services.starts && !services.codes);
  d.point(0,3);
  d.back();
  assert(d.named("Menu") && !services.starts); // Back never starts a radio.
  d.pick(2,4);
  d.point(0,3);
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
  d.pick(1,3);
  const auto details=d.screen;
  d.tap();
  assert(equal(qr,d.screen) && services.codes==2);
  d.tap(false);
  assert(equal(qr,d.screen)); // Don't flash credentials before a confirmed tap.
  d.f.singleTap=true;
  d.step(321);
  assert(equal(details,d.screen));
  d.back();
  services.failStop=true;
  d.pick(2,3);
  assert(services.stops==1 && services.info.wifi==MenuServices::Wifi::StopError);
  services.failStop=false;
  d.tap();
  assert(services.stops==2 && services.starts==2);
  d.pick(0,3);
  assert(equal(qr,d.screen));
  services.info.wifi=MenuServices::Wifi::Off;
  d.step(500);
  assert(equal(offline,d.screen));
  d.tap();
  d.tap();
  d.hold(); // Preserve the credentials screen's stop shortcut.
  assert(services.stops==3 && d.named("Wi-Fi"));
  d.back();
  assert(d.named("Menu"));
}

static void checkStorageAndSound(Device& d,SimulatedServices& services) {
  auto& info=services.info;
  const unsigned slot=info.slotBytes, sketch=info.sketchBytes;
  assert(menu::programPercent(info)==82);
  d.pick(0,4);
  const auto apps=d.screen;
  info.sketchBytes=slot;
  d.step(500);
  assert(menu::programPercent(info)==100 && !equal(apps,d.screen));
  d.back();
  d.pick(3,4);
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

  d.pick(menu::soundPage,menu::settingsCount);
  const auto muted=d.screen;
  d.hold();
  assert(!services.soundActions);
  d.tap();
  const auto low=d.screen;
  assert(!equal(muted,low) && info.volume==1 && services.soundActions==1);
  info.soundFault=true;
  d.step(500);
  const auto error=d.screen;
  assert(!equal(error,low));
  info.soundFault=false;
  info.volumeUnsaved=true;
  d.hold();
  assert(!equal(error,d.screen) && !equal(low,d.screen) && info.volume==1);
  info.volumeUnsaved=false;
  d.hold();
  assert(equal(low,d.screen) && services.soundActions==3);
  d.back();
  assert(services.soundActions==3 && d.named("Settings"));
  d.pick(menu::soundPage,menu::settingsCount);
  assert(equal(low,d.screen));
  d.tap(); assert(info.volume==2);
  d.tap(); assert(info.volume==3);
  info.soundFault=true; // A persistent audio failure cannot lock out mute.
  d.tap();
  assert(!info.volume && services.soundActions==6);
  info.soundFault=false;
  d.step(500);
  assert(equal(muted,d.screen));
  d.back();
  d.back();
  assert(d.named("Menu"));
}

int main(int argc,char** argv) {
  checkRegistration();
  checkSectors();
  Sand sand; Labyrinth maze; Ink ink; Jelly jelly; Hunter hunter; Orbit orbit; Racing racing;
  Scores scores;
  SimulatedServices services;
  Launcher::App apps[]={{sand,"SAND","SCATTER",Launcher::Icon::Sand},
                        {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze,Scores::Table::Maze},
                        {ink,"INK","PEN",Launcher::Icon::Pen},
                        {jelly,"JELLY","BOUNCE",Launcher::Icon::Jelly},
                        {hunter,"HUNTER","FIRE",Launcher::Icon::Target,Scores::Table::Hunter},
                        {orbit,"ORBIT","FIRE",Launcher::Icon::Ship,Scores::Table::Orbit},
                        {racing,"RACING","PAUSE",Launcher::Icon::Car,Scores::Table::Racing}};
  constexpr unsigned appCount=sizeof apps / sizeof apps[0];
  Device d(apps,services,&scores);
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
  d.point(0,4);
  const auto stock=d.screen;
  services.info.batteryMv=3952;
  d.step(500);
  assert(!equal(stock,d.screen));
  if (preview) {
    auto capture=[&] { fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout); };
    capture();
    d.tap();
    for (unsigned i=0;i<appCount;++i) { d.point(i,appCount); capture(); }
    d.back(); d.point(1,4); capture();
    d.tap(); d.point(2,4); capture();
    d.tap(); d.point(1,4); capture();
    d.back(); d.back(); d.point(2,4); capture();
    d.tap(); d.point(0,3); capture();
    d.back(); d.point(3,4); capture();
    d.tap();
    d.f.accelX=.537f; d.f.accelY=.291f; d.f.accelZ=.771f;
    d.f.gyroReady=true; d.f.gyroX=45.f; d.f.gyroY=-62.f; d.f.gyroZ=23.f;
    for (unsigned i=0;i<menu::settingsCount;++i) {
      d.point(i,menu::settingsCount);
      capture();
      d.tap();
      d.f.gravityX=-d.f.accelY; d.f.gravityY=-d.f.accelX;
      d.step(500);
      capture();
      if (i==menu::soundPage) {
        d.tap(); capture();
        d.tap(); capture();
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
  d.pick(1,4);
  assert(d.named("Best"));
  for (unsigned i=0;i<2;++i) {
    d.pick(i,4);
    assert(d.named("Scores") && scores.currentPage()==i);
    d.tap();
    assert(scores.currentPage()==1-i);
    d.back();
    assert(d.named("Best"));
  }
  d.pick(3,4);
  for (unsigned i=0;i<raceTracks::count;++i) {
    assert(d.named("Scores") && scores.currentPage()==Scores::racingPage+i);
    if (i+1<raceTracks::count) d.tap();
  }
  d.f.gravityX=d.f.gravityY=0;
  d.back();
  assert(d.named("Best"));
  d.tap(); // Back from Mesa leaves Racing selected on the Best ring.
  assert(d.named("Scores") && scores.currentPage()==Scores::racingPage);
  d.back();
  d.pick(2,4);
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
  checkStorageAndSound(d,services);
  d.pick(3,4);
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
  assert(d.named("SAND"));
  d.hold();
  d.pick(2,4);
  d.pick(0,3);
  d.step(120001);
  assert(d.named("SAND"));
  puts("Launcher passed: sectors, latching, navigation, Wi-Fi, records, sensors, storage and sound");
}
