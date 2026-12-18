// Capture the same one-bit screens a player sees. Radio and telemetry data
// here are synthetic. Previews never include QR codes or credentials.
#include "Sand.h"
#include "Labyrinth.h"
#include "Launcher.h"
#include "Ink.h"
#include "Jelly.h"
#include "Hunter.h"
#include "Orbit.h"
#include <cassert>
#include <cstdio>

struct SimulatedServices : MenuServices {
  Status info;
  unsigned starts = 0, stops = 0;
  mutable unsigned codes = 0;
  bool fail = false, failStop = false;
  SimulatedServices() {
    info.cpuMHz=160;
    info.freeKiB=203;
    info.uptimeSec=154;
  }

  Status status() const override { return info; }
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
  template<size_t N> Device(Launcher::App (&apps)[N], SimulatedServices& services)
    : launcher(apps,&services) {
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
  d.tap();
  d.tap();
  d.hold();
  assert(d.named("THIRD") && c.starts==1 && !b.starts);
  d.hold();
  d.tap();
  assert(d.named("Wi-Fi"));
  d.tap();
  assert(d.named("Diagnostics"));
  d.tap();
  d.hold();
  assert(d.named("FIRST") && a.starts==1 && !services.starts);
}

int main(int argc, char** argv) {
  checkRegistration();
  Sand sand;
  Labyrinth maze;
  SimulatedServices services;
  Launcher::App apps[]={{sand,"SAND","SCATTER",Launcher::Icon::Sand},
                        {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze}};
  Device d(apps,services);
  const bool preview = argc == 1 || strcmp(argv[1],"--check");
  if (preview) {
    Scores scores;
    Ink ink; Jelly jelly; Hunter hunter; Orbit orbit;
    Launcher::App list[]={{sand,"SAND","SCATTER",Launcher::Icon::Sand},
                          {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze},
                          {ink,"INK","PEN",Launcher::Icon::Pen},
                          {jelly,"JELLY","BOUNCE",Launcher::Icon::Jelly},
                          {hunter,"HUNTER","FIRE",Launcher::Icon::Target},
                          {orbit,"ORBIT","FIRE",Launcher::Icon::Ship}};
    Launcher system(list,&services,&scores);
    system.begin();
    keychain::Frame f{};
    f.longPress=true;
    f.accelX=.537f; f.accelY=.291f; f.accelZ=.771f;
    f.gravityX=-f.accelY; f.gravityY=-f.accelX;
    f.gyroReady=true; f.gyroX=45.f; f.gyroY=-62.f; f.gyroZ=23.f;
    for (int i=0; i<=9+int(menu::probeCount)-1; ++i) {
      f.nowMs+=1000;
      f.longPress=i==0 || i==9;
      f.tapReleased=i>0 && i<9;
      f.singleTap=i>9;
      system.update(f,d.screen);
      if (i==1 || i==3 || i==5) continue;
      fwrite(d.screen.pixels,1,sizeof d.screen.pixels,stdout);
    }
    return 0;
  }

  d.hold();
  const auto stock = d.screen;
  services.info.batteryMv=3952;
  d.step(500);
  assert(!equal(stock,d.screen));
  services.info.batteryMv=0;
  d.step(500);
  assert(equal(stock,d.screen));
  d.tap();
  d.tap();
  assert(d.named("Wi-Fi") && !services.starts);
  const auto offline = d.screen;
  services.fail=true;
  d.hold();
  assert(services.starts==1 && !services.codes && !equal(offline,d.screen));
  services.fail=false;
  d.hold();
  assert(services.starts==2 && services.codes==1);
  const auto qr = d.screen;
  d.step(1000);
  assert(services.codes==1 && !d.screen.dirty);
  d.tap(false);
  assert(equal(qr,d.screen)); // No credential flash on the first half of Back.
  d.f.singleTap=true;
  d.step(321);
  assert(!equal(qr,d.screen));
  d.tap();
  assert(equal(qr,d.screen) && services.codes==2);
  d.back();
  assert(d.named("Wi-Fi") && !services.stops && !equal(offline,d.screen));
  d.hold();
  d.tap();
  services.failStop=true;
  d.hold();
  assert(!equal(offline,d.screen) && services.stops==1 && d.named("Wi-Fi"));
  services.failStop=false;
  d.hold();
  assert(equal(offline,d.screen) && services.stops==2 && services.starts==2);
  d.hold();
  assert(equal(qr,d.screen));
  services.info.wifi=MenuServices::Wifi::Off;
  d.step(500);
  assert(equal(offline,d.screen)); // The QR disappears if a session expires.

  d.tap();
  assert(d.named("Diagnostics"));
  d.hold();
  const auto tilt = d.screen;
  d.f.gravityX=-.4f;
  d.step(50);
  assert(!equal(tilt,d.screen));
  for (unsigned i=1; i<menu::probeCount; ++i) {
    d.tap();
  }
  d.back();
  assert(d.named("Diagnostics"));
  d.back();
  assert(d.named("SAND"));
  d.hold();
  d.tap();
  d.tap();
  d.hold();
  assert(equal(qr,d.screen));
  d.step(120001);
  assert(d.named("SAND") && !equal(qr,d.screen));
}
