#pragma once
#include <Arduino.h>
#include "Hotspot.h"
#include "MenuServices.h"
#include "PowerConfig.h"

// The menu asks for a snapshot. Only an explicit user action starts a radio.
class Console final : public MenuServices {
  static constexpr uint32_t idleMs = 10u * 60u * 1000u;
  uint32_t lastClient = 0, lastCheck = 0;
  unsigned joined = 0;
  Wifi wifi = Wifi::Off;

  static unsigned readBattery() {
#if KEYCHAIN_BATTERY_DIVIDER
    static_assert(D0 == A0 && A0 == 0, "Check board and battery wiring");
    static uint32_t last, lastPower;
    static bool valid;
    static unsigned cached;
    const uint32_t now = millis();
    const uint32_t power = keychain::powerChangedMs();
    // Two 220 kΩ resistors and 100 nF give an 11 ms time constant.
    // Let the divider settle after a switch edge, including a short bounce.
    if (!keychain::powered() || now - power < 100) return 0;
    if (valid && lastPower == power && now - last < 5000) return cached;
    if (!valid) pinMode(A0, INPUT);
    // Equal resistors halve the input. Average 16 calibrated readings.
    uint32_t sum = 0;
    for (int i=0; i<16; ++i) {
      if (!keychain::powered()) return 0;
      sum += analogReadMilliVolts(A0);
    }
    if (!keychain::powered()) return 0;
    valid = true;
    last = now;
    lastPower = power;
    const unsigned mv = (sum + 4) / 8;
    cached = mv >= 2300 && mv <= 4400 ? mv : 0;
    return cached;
#else
    return 0;  // The stock XIAO ESP32C6 has no internal battery sense path.
#endif
  }

 public:
  void setWifi(bool on) override {
    if (!on) {
      joined = 0;
      const bool stopped = hotspot::stop();
      wifi = stopped ? Wifi::Off : (hotspot::active() ? Wifi::StopError : Wifi::Error);
      return;
    }
    if (!keychain::powered() || wifi == Wifi::Ready || wifi == Wifi::StopError) return;
#if KEYCHAIN_BATTERY_DIVIDER
    pinMode(A0, INPUT);  // Release ADC ownership before using the entropy source.
#endif
    if (!hotspot::start()) {
      wifi = hotspot::active() ? Wifi::StopError : Wifi::Error;
      return;
    }
    lastClient = lastCheck = millis();
    wifi = Wifi::Ready;
    joined = 0;
  }

  // Called during games and recovery, even when the menu is closed.
  void poll() {
    if (wifi == Wifi::StopError) {
      if (!keychain::powered() || millis() - lastCheck >= 1000) {
        lastCheck = millis();
        setWifi(false);
      }
      return;
    }
    if (wifi != Wifi::Ready) return;
    if (!keychain::powered()) return setWifi(false);
    const uint32_t now = millis();
    if (now - lastCheck < 1000) return;
    lastCheck = now;
    if (!hotspot::active()) {
      hotspot::stop();
      joined = 0;
      wifi = Wifi::Error;
      return;
    }
    joined = hotspot::clients();
    if (joined) lastClient = now;
    else if (now - lastClient >= idleMs) setWifi(false);
  }

  Status status() const override {
    Status s;
    s.wifi = wifi;
    if (wifi == Wifi::Ready) {
      s.clients = joined;
      s.ssid = hotspot::ssid();
      s.ip = hotspot::ip();
      s.password = hotspot::password();
    }
    s.uptimeSec = millis()/1000;
    s.cpuMHz = getCpuFrequencyMhz();
    s.freeKiB = ESP.getFreeHeap()/1024;
    s.batteryMv = readBattery();
    return s;
  }

  void drawQR(keychain::Screen& screen) const override { hotspot::draw(screen); }
};
