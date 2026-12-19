#include "Console.h"
#include <cstdio>

namespace keychain {
uint32_t changed;
uint32_t powerChangedMs() { return changed; }
bool powered() { return board.level[D1] == slideOn; }
}
namespace hotspot {
bool on = false, fails = false;
unsigned stations = 0, joins = 0;
Link stationLink = Link::Searching;
bool start() { return on = !fails; }
const char* join(const char*, const char*) {
  ++joins;
  on = !fails;
  return fails ? "WI-FI ERROR / RETRY" : nullptr;
}
Link link() { return stationLink; }
bool stop() { if (fails && on) return false; on = false; return true; }
bool active() { return on; }
unsigned clients() { return stations; }
const char* ssid() { return "DEMO"; }
const char* ip() { return "192.0.2.1"; }
const char* password() { return "TEST"; }
void draw(keychain::Screen& s) { s.plot(1,1); }
}

void checkStation() {
  using W = MenuServices::Wifi;
  using L = hotspot::Link;
  Console c;
  auto join=[&] { c.joinWifi("DEMO", "sample-key"); };
  auto poll=[&](uint32_t ms, L next) {
    hotspot::stationLink=next;
    board.now+=ms;
    c.poll();
    auto s=c.status();
    assert(!*s.password && !s.clients);
    return s;
  };
  auto failed=[&](const char* hint) {
    auto s=c.status();
    assert(s.wifi==W::JoinError && !hotspot::on);
    assert(!*s.ssid && !*s.ip && !*s.password);
    assert(!strcmp(s.wifiHint,hint) && strlen(s.wifiHint)<=20);
  };
  board.now=UINT32_MAX-700;
  board.level[D1]=slideOn;
  adcReading=1900;
  c.setWifi(true);
  join();
  assert(!hotspot::joins && c.status().wifi==W::Ready);
  c.setWifi(false);
  join();
  join();
  c.setWifi(true);
  assert(hotspot::joins==1 && c.status().wifi==W::Connecting);
  auto s=poll(250,L::Searching);
  assert(!*s.ip && !strcmp(s.ssid,"DEMO") && !*s.wifiHint);
  assert(poll(250,L::WaitingIP).wifi==W::Connecting);
  s=poll(250,L::Online);
  assert(s.wifi==W::Connected && !strcmp(s.ip,"192.0.2.1"));
  assert(poll(610000,L::Online).wifi==W::Connected);
  poll(1000,L::Failed);
  failed("LOST LINK / RETRY");
  assert(poll(30000,L::Online).wifi==W::JoinError && hotspot::joins==1);
  for (const auto state : {L::Searching,L::WaitingIP}) {
    join();
    assert(poll(19750,state).wifi==W::Connecting);
    poll(250,state);
    failed(state==L::Searching ? "JOIN TIMEOUT / RETRY" : "NO IP / RETRY");
  }
  join(); poll(250,L::BadKey); failed("CHECK PASSWORD");
  join(); poll(250,L::NoNetwork); failed("CHECK NAME / 2.4 GHZ");
  join(); poll(250,L::Security); failed("USE WPA2/3 PERSONAL");
  hotspot::fails=true;
  join();
  failed("WI-FI ERROR / RETRY");
  hotspot::fails=false;
  join();
  c.setWifi(false); // Cancel during association.
  assert(!hotspot::on && c.status().wifi==W::Off);
  join();
  board.level[D1]=slideOff;
  assert(poll(1,L::Online).wifi==W::Off && !hotspot::on);
  join();
  assert(!hotspot::on);
  board.level[D1]=slideOn;
  join();
  assert(poll(250,L::Online).wifi==W::Connected);
  c.battery().paused=true;
  assert(poll(1,L::Online).wifi==W::Off && !hotspot::on);
  join();
  assert(!hotspot::on);
}

void checkBattery() {
  assert(Battery::percent(0)==-1);
  assert(Battery::percent(3300)==0 && Battery::percent(3500)==5);
  assert(Battery::percent(3600)==10 && Battery::percent(3800)==50);
  assert(Battery::percent(4200)==100 && Battery::percent(4400)==100);
  for (unsigned mv=2300;mv<=4400;++mv) {
    const int p=Battery::percent(mv);
    assert(p>=Battery::percent(mv-1) && p<=100 && p%5==0);
  }
  Battery b;
  b.sample(3450);
  b.sample(4401);
  assert(!b.mv && !b.paused);
  b.sample(3490);
  b.sample(3750); // Brief sag.
  b.sample(3600);
  assert(!b.low && !b.paused);
  b.sample(3600);
  assert(b.low && !b.paused);
  b.sample(3660);
  assert(b.low);
  b.sample(3700);
  assert(!b.low);
  b.sample(3500);
  assert(!b.paused);
  b.sample(3500);
  assert(b.paused);
  for (int i=0;i<6;++i) b.sample(3900);
  assert(!b.ready());
  b.sample(0);
  b.resume();
  assert(!b.mv && b.paused);
  for (int i=0;i<6;++i) b.sample(3750);
  assert(!b.ready());
  b.sample(3750);
  assert(b.ready() && b.paused);
  b.sample(3749);
  b.resume();
  assert(!b.ready() && b.paused);
}

int main() {
  checkBattery();
  using W = MenuServices::Wifi;
  Console c;
  board.now = UINT32_MAX-2048;
  board.level[D1] = slideOn;
  keychain::changed = board.now - 99;
  adcReading = 1850;
  assert(!c.status().batteryMv && !adcReads);
  ++board.now;
  constexpr unsigned samples = KEYCHAIN_BATTERY_DIVIDER ? 16 : 0;
  auto s = c.status();
  assert(s.slotBytes==1310720 && s.sketchBytes==ESP.image && ESP.reads==1);
  assert(s.nvsUsed==37 && s.nvsTotal==630);
  assert(s.wifi == W::Off && !*s.password && adcReads == samples);
  assert(s.batteryMv == (samples ? 3700 : 0));
  adcReading = 0;
  assert(c.status().batteryMv == s.batteryMv && adcReads == samples);
  c.setWifi(true);
  assert(c.status().wifi == W::Ready && *c.status().password);
  board.now += 5000;
  c.poll();
  fakeNvs::statsFail=true;
  s=c.status();
  assert(!s.batteryMv && adcReads == 2*samples);
  assert(s.slotBytes==1310720 && !s.nvsTotal && ESP.reads==1);
  fakeNvs::statsFail=false;
  fakeNvs::stats.used_entries=43;
  adcReading = 2100;
  hotspot::stations = 1;
  board.now += 600000;
  c.poll();
  assert(c.status().clients == 1 && c.status().batteryMv == (samples ? 4200 : 0));
  assert(c.status().nvsUsed==43 && ESP.reads==1);
  ESP.image=testSlot.size+1;
  Console bad;
  assert(!bad.status().slotBytes && !bad.status().sketchBytes);
  ESP.image=1073216;
  board.now+=1000;
  assert(bad.status().sketchBytes==ESP.image && c.status().sketchBytes==1066704);
  c.poll(); // The connected client is still present during the retry.
  hotspot::stations = 0;
  board.now += 599000;
  c.poll();
  assert(c.status().wifi == W::Ready);
  board.now += 1000;
  c.poll();
  assert(c.status().wifi == W::Off && !*c.status().password && !hotspot::on);
  hotspot::fails = true;
  c.setWifi(true);
  assert(c.status().wifi == W::Error && !*c.status().ssid);
  hotspot::fails = false;
  c.setWifi(true);
  hotspot::fails = true;
  c.setWifi(false);
  assert(hotspot::on && c.status().wifi == W::StopError);
  hotspot::fails = false;
  board.now += 1001;
  c.poll();
  assert(!hotspot::on && c.status().wifi == W::Off);
  c.setWifi(true);
  adcReading=1750;
  board.now+=5000;
  c.poll();
  for (int i=0;i<100;++i) c.poll(); // Cached reads cannot confirm the dip.
  assert(hotspot::on && !c.battery().paused);
  board.now+=5000;
  c.poll();
  assert(c.battery().paused==bool(samples));
  c.setWifi(true);
  assert(hotspot::on==!samples);
  board.level[D1] = slideOff;
  const unsigned before = adcReads;
  c.poll();
  c.setWifi(true);
  assert(!hotspot::on && c.status().wifi == W::Off);
  assert(!c.status().batteryMv && adcReads == before);
  if (!samples) assert(!adcReads);
  checkStation();
  board.level[D1]=slideOn;
  assert(c.status().brightness==3 && !c.status().usbHost);
  usbHostActive=true;
  assert(c.status().usbHost);
  c.setBrightness(2);
  assert(displayPrefs.contrast()==60 && !c.status().brightnessUnsaved);
  DisplayPrefs restored;
  assert(restored.get()==2);
  const int writes=fakeNvs::writes;
  c.setBrightness(2);
  assert(writes==fakeNvs::writes);
  fakeNvs::failWrite=true;
  c.setBrightness(0);
  assert(c.status().brightnessUnsaved && displayPrefs.contrast()>0);
  fakeNvs::failWrite=false;
  c.setBrightness(0);
  assert(!c.status().brightnessUnsaved && displayPrefs.contrast()==10);
  c.setBrightness(5);
  assert(c.status().brightness==0);
  puts("Console passed: ADC, rollover, timeout, guests, slide, station, DHCP, retry, power");
}
