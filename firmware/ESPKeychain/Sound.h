#pragma once
#include "DriveSound.h"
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
  bool music = true, musicUnsaved = false, melody = false;
  Song song = Song::Silent;
  uint32_t downbeat = 0, lastStep = 0;
  DriveSound motor;
  bool burst=false;
  Cue noise{};
  uint32_t attack=0, pulseAt=0;
  unsigned pulseMs=0, frequency=0;
  static constexpr uint8_t duty[] = {0, 5, 24, 128};

  // A single voice. Skip beats covered by an effect and rejoin on the
  // next beat instead of racing through the missed notes.
  void sequence() {
    if (song==Song::Silent || song==Song::Circuit || !music || !level || error) return;
    const bool gallery=song==Song::Gallery;
    const unsigned beat=gallery ? 152 : 126;
    const uint32_t step=(millis()-downbeat)/beat;
    if (step==lastStep) return;
    lastStep=step;
    if ((playing && !melody) || burst || motor.active) return;
    // Two original, eight-bar patterns. Zeros are rests.
    static constexpr uint16_t hunt[]={
      523,0,659,784,0,659,587,0,  440,0,523,0,659,0,784,0,
      587,0,698,880,0,698,659,0,  392,0,587,0,494,587,0,0,
      523,0,659,784,0,1047,988,0, 880,784,0,659,523,0,440,0,
      587,0,698,880,784,0,698,0,  659,587,0,494,523,0,0,0
    };
    static constexpr uint16_t space[]={
      330,659,988,0,784,659,0,494,  262,523,784,0,988,0,784,0,
      294,587,880,0,740,0,587,440,  247,494,740,0,988,0,0,0,
      330,659,988,0,1319,0,1175,988, 262,523,784,0,1047,988,0,784,
      220,440,659,880,0,784,659,0,  247,494,740,0,988,0,494,0
    };
    const auto hz=(gallery ? hunt : space)[step%64];
    if (!hz) return;
    melody=true;
    index=0;
    phrase[0]={hz,uint16_t(gallery ? 94 : 77)};
    phrase[1]={};
    note();
  }

  void release() {
    playing = melody = burst = motor.active = false;
    pulseMs = 0;
    if (!attached) return;
    ledcWrite(D7, 0);
    ledcDetach(D7);
    pinMode(D7, INPUT_PULLDOWN);
    attached = false;
  }

  // Pulse width changes the fundamental and timbre. This is relative
  // loudness, not a calibrated gain control.
  bool output(unsigned hz,unsigned width) {
    if (!attached) {
      attached = ledcAttach(D7, hz, 8);
      error = !attached;
    } else if (frequency!=hz) {
      error = !ledcChangeFrequency(D7, hz, 8);
    }
    frequency=hz;
    if (error || !ledcWrite(D7, width)) {
      error = true;
      release();
      return false;
    }
    return true;
  }

  void texture(uint32_t now) {
    if (now-pulseAt<pulseMs) return;
    // Racing keeps the motor running continuously. Give the tune short
    // slots between engine pulses, yielding to contact and effect sounds.
    auto p=burst ? motor.burst(noise,now-attack) : motor.next(now);
    if (!burst && song==Song::Circuit && music && !motor.contact()) {
      static constexpr uint16_t lead[]={
        659,0,988,0,784,0,880,988, 587,0,880,0,740,0,784,880,
        523,0,784,0,659,0,784,988, 587,0,740,880,0,740,587,0,
        659,0,988,0,1175,0,988,784, 587,0,880,0,988,880,740,0,
        523,0,784,0,988,0,880,784, 740,0,587,740,880,0,988,0
      };
      const auto elapsed=now-downbeat;
      const unsigned hz=lead[(elapsed/120)%64];
      if (hz && elapsed%120<80 && elapsed%24<9) p={hz,28,10};
    }
    if (!p.ms) return release();
    pulseAt=now;
    pulseMs=p.ms;
    output(p.hz,(p.strength*duty[level]+127)/128);
  }

  void note() {
    static constexpr uint8_t backing[] = {0, 2, 8, 24};
    burst=false;
    pulseMs=0;
    if (!output(phrase[index].hz,melody ? backing[level] : duty[level])) return;
    playing = true;
    since = millis();
  }

  void start(Note a, Note b = {}, Note c = {}) {
    melody = false;
    phrase[0] = a;
    phrase[1] = b;
    phrase[2] = c;
    index = 0;
    note();
  }

 public:
  unsigned volume() const { return level; }
  bool failed() const { return error; }
  bool saveFailed() const { return unsaved || musicUnsaved; }
  bool musicEnabled() const { return music; }

  void drive(Motor m) {
    if (!m.active) {
      if (motor.active && !playing) release();
      motor.active=false;
      return;
    }
    if (!level || error || !powered()) return;
    motor.drive(m,millis());
  }

  void track(Song next) {
    if (song==next) return;
    if (melody) release();
    song=next;
    downbeat=millis();
    lastStep=UINT32_MAX;
  }

  void begin() {
    stop();
    level = 0;  // No pin activity until the owner opts in.
    music = true;
    error = unsaved = musicUnsaved = false;
    nvs_handle_t handle;
    auto result = nvs_open("arcade", NVS_READONLY, &handle);
    uint8_t stored = 0;
    if (result == ESP_OK) {
      uint8_t enabled=1;
      const auto read=nvs_get_u8(handle,"music",&enabled);
      if (read==ESP_OK && enabled<=1) music=enabled;
      else if (read!=ESP_ERR_NVS_NOT_FOUND) musicUnsaved=true;
      result = nvs_get_u8(handle, "volume", &stored);
      nvs_close(handle);
    }
    if (result == ESP_OK && stored <= 3) level = stored;
    else if (result != ESP_ERR_NVS_NOT_FOUND) unsaved = true;
  }

  void setMusic(bool value) {
    if (!powered() || (music==value && !musicUnsaved)) return;
    music=value;
    if (!music && melody) release();
    nvs_handle_t handle;
    musicUnsaved=true;
    if (nvs_open("arcade",NVS_READWRITE,&handle)==ESP_OK) {
      musicUnsaved=nvs_set_u8(handle,"music",music)!=ESP_OK || nvs_commit(handle)!=ESP_OK;
      nvs_close(handle);
    }
    if (level && music && !error) start({659,80},{988,80},{1319,100});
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
      case Cue::Pour:    return start({2349,22},{1568,26},{988,30});
      case Cue::Squish:  return start({1175,32},{587,42},{880,48});
      case Cue::Clack:   return start({2093,19},{1047,27});
      case Cue::Roll:    if (!playing) start({1397,14}); return;
      case Cue::Soft:    return start({349,26},{392,25});
      case Cue::Split:   return start({1397,36},{698,37},{330,67});
      case Cue::Merge:   return start({392,40},{587,53},{1175,66});
      case Cue::Blast:
      case Cue::Slosh:
      case Cue::Splash:
        playing=melody=false;
        noise=cue;
        burst=true;
        pulseMs=0;
        attack=millis();
        return texture(attack);
    }
  }

  void stop() { song=Song::Silent; release(); }
  void poll() {
    if (!playing && !burst && !motor.active && song==Song::Silent) return;
    if (!powered()) return stop();
    sequence();
    if (!playing) {
      if (burst || motor.active) texture(millis());
      return;
    }
    if (millis()-since < phrase[index].ms) return;
    if (++index < 3 && phrase[index].hz) return note();
    playing = melody = false;
    if (motor.active) return texture(millis());
    if (!ledcWrite(D7, 0)) {
      error = true;
      release();
    }
  }
};

inline Speaker speaker;
} // namespace keychain
