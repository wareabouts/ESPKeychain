#pragma once
#include <Arduino.h>
#include "Battery.h"
#include "Hotspot.h"
#include "MenuServices.h"
#include "PowerConfig.h"
#include "Sound.h"
#include <esp_ota_ops.h>

// The menu asks for a snapshot. Only an explicit user action starts a radio.
class Console final : public MenuServices {
  static constexpr uint32_t idleMs = 10u * 60u * 1000u;
  uint32_t lastClient = 0, lastCheck = 0;
  unsigned joined = 0;
  Wifi wifi = Wifi::Off;
  // Verifying the sketch walks the entire running image. Do that once,
  // never in a game's frame loop. Saved scores can change between visits.
  mutable unsigned imageBytes = 0, capacity = 0, used = 0, total = 0;
  mutable uint32_t statsTime = 0;

  void storage(Status& s) const {
    const uint32_t now = millis();
    if (!capacity || now-statsTime >= 1000) {
      statsTime = now;
      if (!imageBytes) {
        const auto* running = esp_ota_get_running_partition();
        capacity = running ? running->size : 0;
        const auto bytes = capacity ? ESP.getSketchSize() : 0;
        if (bytes <= capacity) imageBytes = bytes;
      }
      nvs_stats_t stats{};
      if (nvs_get_stats(nullptr, &stats) == ESP_OK && stats.used_entries <= stats.total_entries) {
        used = stats.used_entries;
        total = stats.total_entries;
      } else used = total = 0;
    }
    s.sketchBytes = imageBytes;
    s.slotBytes = imageBytes ? capacity : 0;
    s.nvsUsed = used;
    s.nvsTotal = total;
  }

  mutable Battery meter;
#if KEYCHAIN_BATTERY_DIVIDER
  mutable uint32_t last = 0, lastPower = 0;
  mutable bool sampled = false;
#endif

  unsigned readBattery() const {
#if KEYCHAIN_BATTERY_DIVIDER
    static_assert(D0 == A0 && A0 == 0, "Check board and battery wiring");
    const uint32_t now = millis();
    const uint32_t power = keychain::powerChangedMs();
    // Two 220 kΩ resistors and 100 nF give an 11 ms time constant.
    // Let the divider settle after a switch edge, including a short bounce.
    if (!keychain::powered() || now - power < 100) return 0;
    if (sampled && lastPower == power && now - last < Battery::sampleMs) return meter.mv;
    if (!sampled) pinMode(A0, INPUT);
    if (lastPower != power) meter.sample(0); // Break a run across a slide edge.
    // Equal resistors halve the input. Average 16 calibrated readings.
    uint32_t sum = 0;
    for (int i=0; i<16; ++i) {
      if (!keychain::powered()) return 0;
      sum += analogReadMilliVolts(A0);
    }
    if (!keychain::powered()) return 0;
    sampled = true;
    last = now;
    lastPower = power;
    meter.sample((sum + 4) / 8);
    return meter.mv;
#else
    return 0;  // The stock XIAO ESP32C6 has no internal battery sense path.
#endif
  }

 public:
  Battery& battery() { return meter; }
  void setVolume(unsigned level) override { keychain::speaker.setVolume(level); }

  void setWifi(bool on) override {
    if (!on) {
      joined = 0;
      const bool stopped = hotspot::stop();
      wifi = stopped ? Wifi::Off : (hotspot::active() ? Wifi::StopError : Wifi::Error);
      return;
    }
    if (!keychain::powered() || meter.paused || wifi == Wifi::Ready || wifi == Wifi::StopError) return;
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
    readBattery();
    if (wifi == Wifi::StopError) {
      if (!keychain::powered() || millis() - lastCheck >= 1000) {
        lastCheck = millis();
        setWifi(false);
      }
      return;
    }
    if (wifi != Wifi::Ready) return;
    if (!keychain::powered() || meter.paused) return setWifi(false);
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
    storage(s);
    s.volume = keychain::speaker.volume();
    s.soundFault = keychain::speaker.failed();
    s.volumeUnsaved = keychain::speaker.saveFailed();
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
