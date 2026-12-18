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

int main() {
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
  board.level[D1] = slideOff;
  const unsigned before = adcReads;
  c.poll();
  c.setWifi(true);
  assert(!hotspot::on && c.status().wifi == W::Off);
  assert(!c.status().batteryMv && adcReads == before);
  if (!samples) assert(!adcReads);
  puts("Console passed: ADC scaling and cache, rollover, timeout, guests, retry, slide");
}
