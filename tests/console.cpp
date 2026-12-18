#define KEYCHAIN_BATTERY_DIVIDER 1
#include "Console.h"
#include <cstdio>

namespace keychain { bool powered() { return board.level[D1] == LOW; } }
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
  adcReading = 1850;
  auto s = c.status();
  assert(s.wifi == W::Off && !*s.password && s.batteryMv == 3700 && adcReads == 16);
  adcReading = 0;
  assert(c.status().batteryMv == 3700 && adcReads == 16);
  c.setWifi(true);
  assert(c.status().wifi == W::Ready && *c.status().password);
  board.now += 5000;
  c.poll();
  assert(!c.status().batteryMv && adcReads == 32);
  adcReading = 2100;
  hotspot::stations = 1;
  board.now += 600000;
  c.poll();
  assert(c.status().clients == 1 && c.status().batteryMv == 4200);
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
  board.level[D1] = HIGH;
  c.poll();
  c.setWifi(true);
  assert(!hotspot::on && c.status().wifi == W::Off);
  puts("Console passed: ADC scaling and cache, rollover, timeout, guests, retry, slide");
}
