#include "Console.h"
#include <cstdio>

namespace keychain {
uint32_t changed;
uint32_t powerChangedMs() { return changed; }
bool powered() { return board.level[D1] == slideOn; }
}
namespace hotspot {
bool on = false, fails = false;
unsigned stations = 0;
bool start() { return on = !fails; }
bool stop() { if (fails && on) return false; on = false; return true; }
bool active() { return on; }
unsigned clients() { return stations; }
const char* ssid() { return "DEMO"; }
const char* ip() { return "192.0.2.1"; }
const char* password() { return "TEST"; }
void draw(keychain::Screen& s) { s.plot(1,1); }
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
  puts("Console passed: ADC scaling and cache, rollover, timeout, guests, retry, slide");
}
