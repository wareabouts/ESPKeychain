#pragma once
#include "Keychain.h"
#include <Arduino.h>
#include <nvs.h>

namespace keychain {

// Passive diaphragm on D7 through its own 1 kΩ series resistor. One LEDC
// channel plays at a time. Short notes never delay physics or button reads.
class Speaker {
  static_assert(D7 == 17, "Check the XIAO ESP32-C6 sound pin");
  struct Note { uint16_t hz, ms; };
  Note phrase[3]{};
  unsigned index = 0;
  uint32_t since = 0;
  uint8_t level = 0;
  bool attached = false, playing = false, error = false, unsaved = false;

  void release() {
    playing = false;
    if (!attached) return;
    ledcWrite(D7, 0);
    ledcDetach(D7);
    pinMode(D7, INPUT_PULLDOWN);
    attached = false;
  }

  void note() {
    // Pulse width changes the fundamental and timbre. This is relative
    // loudness, not a calibrated gain control.
    static constexpr uint8_t duty[] = {0, 5, 24, 128};
    const auto hz = phrase[index].hz;
    if (!attached) {
      attached = ledcAttach(D7, hz, 8);
      error = !attached;
    } else {
      error = !ledcChangeFrequency(D7, hz, 8);
    }
    if (error || !ledcWrite(D7, duty[level])) {
      error = true;
      return release();
    }
    playing = true;
    since = millis();
  }

  void start(Note a, Note b = {}, Note c = {}) {
    phrase[0] = a;
    phrase[1] = b;
    phrase[2] = c;
    index = 0;
    note();
  }

 public:
  unsigned volume() const { return level; }
  bool failed() const { return error; }
  bool saveFailed() const { return unsaved; }

  void begin() {
    release();
    level = 0;  // No pin activity until the owner opts in.
    error = unsaved = false;
    nvs_handle_t handle;
    auto result = nvs_open("arcade", NVS_READONLY, &handle);
    uint8_t stored = 0;
    if (result == ESP_OK) {
      result = nvs_get_u8(handle, "volume", &stored);
      nvs_close(handle);
    }
    if (result == ESP_OK && stored <= 3) level = stored;
    else if (result != ESP_ERR_NVS_NOT_FOUND) unsaved = true;
  }

  void setVolume(unsigned value) {
    if (value > 3 || !powered()) return;
    error = false;
    if (!value) release();
    if (value != level || unsaved) {
      level = uint8_t(value);
      nvs_handle_t handle;
      unsaved = true;
      if (nvs_open("arcade", NVS_READWRITE, &handle) == ESP_OK) {
        unsaved = nvs_set_u8(handle, "volume", level) != ESP_OK ||
                  nvs_commit(handle) != ESP_OK;
        nvs_close(handle);
      }
    }
    if (level && powered()) start({1047,85},{1568,110});
  }

  void play(Cue cue) {
    if (!level || error || !powered()) return;
    switch (cue) {
      case Cue::Tick:    return start({880,75});
      case Cue::Go:      return start({1760,190});
      case Cue::Bump:    return start({659,45},{330,75});
      case Cue::Skid:    return start({2349,45},{1976,55});
      case Cue::Finish:  return start({1047,85},{1319,90},{2093,170});
      case Cue::Fall:    return start({1175,70},{784,85},{392,110});
      case Cue::Shoot:   return start({2637,40},{988,50});
      case Cue::Hit:     return start({1319,55},{1976,80});
      case Cue::Scatter: return start({784,45},{2093,45},{1568,60});
      case Cue::Bounce:  return start({523,65},{1047,85});
      case Cue::PenUp:   return start({1568,50});
      case Cue::PenDown: return start({784,50});
    }
  }

  void stop() { release(); }
  void poll() {
    if (!playing) return;
    if (!powered()) return release();
    if (millis()-since < phrase[index].ms) return;
    if (++index < 3 && phrase[index].hz) return note();
    playing = false;
    if (!ledcWrite(D7, 0)) {
      error = true;
      release();
    }
  }
};

inline Speaker speaker;
} // namespace keychain
