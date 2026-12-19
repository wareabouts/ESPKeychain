#pragma once
#include <Arduino.h>
#include "Battery.h"
#include "Release.h"
#include "Hotspot.h"
#include "MenuServices.h"
#include "PowerConfig.h"
#include "Sound.h"
#include "UsbHost.h"
#include "DisplayPrefs.h"
#include <esp_ota_ops.h>

// The menu asks for a snapshot. Only an explicit user action starts a radio.
class Console final : public MenuServices {
  static constexpr uint32_t idleMs = 10u * 60u * 1000u;
  static constexpr uint32_t joinMs = 20000;
  uint32_t lastClient = 0, lastCheck = 0, joinStarted = 0;
  unsigned joined = 0;
  Wifi wifi = Wifi::Off;
  const char* joinHint = "";

  bool canStart() const {
    return keychain::powered() && !meter.paused &&
           (wifi==Wifi::Off || wifi==Wifi::Error || wifi==Wifi::JoinError);
  }

  void joinError(const char* hint) {
    joinHint = hint;
    wifi = hotspot::stop() ? Wifi::JoinError : Wifi::StopError;
  }

  void pollStation(uint32_t now) {
    using Link = hotspot::Link;
    const auto link = hotspot::link();
    if (link == Link::Online) {
      wifi = Wifi::Connected;
      return;
    }
    if (wifi == Wifi::Connected) return joinError("LOST LINK / RETRY");
    switch (link) {
      case Link::NoNetwork: return joinError("CHECK NAME / 2.4 GHZ");
      case Link::BadKey: return joinError("CHECK PASSWORD");
      case Link::Security: return joinError("USE WPA2/3 PERSONAL");
      case Link::Failed: return joinError("JOIN FAILED / RETRY");
      default: break;
    }
    if (now - joinStarted >= joinMs)
      joinError(link==Link::WaitingIP ? "NO IP / RETRY" : "JOIN TIMEOUT / RETRY");
  }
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
#ifdef ARDUINO
  ota::Status updateStatus() const override { return ota::status(); }
  void checkUpdate() override { ota::check(wifi==Wifi::Connected && keychain::powered()); }
  void installUpdate() override {
    ota::install(wifi==Wifi::Connected && keychain::powered(),
                 !meter.paused && ota::adequatePower(readBattery(),usbHostPresent()));
  }
  void cancelUpdate() override { ota::cancel(); }
#endif
  void setVolume(unsigned level) override { keychain::speaker.setVolume(level); }
  void setBrightness(unsigned level) override {
    if (keychain::powered()) displayPrefs.set(level);
  }
  void setMusic(bool enabled) override { keychain::speaker.setMusic(enabled); }

  void setWifi(bool on) override {
    if (!on) {
      joined = 0;
      wifi = hotspot::stop() ? Wifi::Off : Wifi::StopError;
      return;
    }
    if (!canStart()) return;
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

  void joinWifi(const char* ssid, const char* password) override {
    if (!canStart()) return;
    if (const char* error = hotspot::join(ssid, password)) return joinError(error);
    joinStarted = lastCheck = millis();
    wifi = Wifi::Connecting;
  }

  // Called during games and recovery, even when the menu is closed.
  void poll() {
    readBattery();
#ifdef ARDUINO
    if (ota::status().busy()) {
      // Keep the network stack alive until the worker has closed its socket.
      const bool on=keychain::powered() && !meter.paused;
      if (on && wifi==Wifi::Connected && millis()-lastCheck>=1000) {
        lastCheck=millis();
        if (hotspot::link()!=hotspot::Link::Online) wifi=Wifi::JoinError;
      }
      ota::poll(on && wifi==Wifi::Connected, on && ota::adequatePower(meter.mv,usbHostPresent()));
      if (ota::status().busy()) return;
      if (wifi==Wifi::JoinError) return joinError("LOST LINK / RETRY");
    }
#endif
    if (wifi == Wifi::StopError) {
      if (!keychain::powered() || millis() - lastCheck >= 1000) {
        lastCheck = millis();
        setWifi(false);
      }
      return;
    }
    const bool station = wifi==Wifi::Connecting || wifi==Wifi::Connected;
    if (wifi != Wifi::Ready && !station) return;
    if (!keychain::powered() || meter.paused) return setWifi(false);
    const uint32_t now = millis();
    if (now - lastCheck < (wifi==Wifi::Connecting ? 250u : 1000u)) return;
    lastCheck = now;
    if (station) return pollStation(now);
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
    s.usbHost = usbHostPresent();
    s.brightness = displayPrefs.get();
    s.brightnessUnsaved = displayPrefs.saveFailed();
    s.volume = keychain::speaker.volume();
    s.music = keychain::speaker.musicEnabled();
    s.soundFault = keychain::speaker.failed();
    s.volumeUnsaved = keychain::speaker.saveFailed();
    s.wifi = wifi;
    if (wifi == Wifi::Ready) {
      s.clients = joined;
      s.ssid = hotspot::ssid();
      s.ip = hotspot::ip();
      s.password = hotspot::password();
    } else if (wifi == Wifi::Connecting || wifi == Wifi::Connected) {
      s.ssid = hotspot::ssid();
      if (wifi == Wifi::Connected) s.ip = hotspot::ip();
    } else if (wifi == Wifi::JoinError) s.wifiHint = joinHint;
    s.uptimeSec = millis()/1000;
    s.cpuMHz = getCpuFrequencyMhz();
    s.freeKiB = ESP.getFreeHeap()/1024;
    s.batteryMv = readBattery();
    return s;
  }

  void drawQR(keychain::Screen& screen) const override { hotspot::draw(screen); }
};
