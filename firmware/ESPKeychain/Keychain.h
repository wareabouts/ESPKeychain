#pragma once
#include <stdint.h>
#include <string.h>
struct Battery;

namespace keychain {

constexpr uint32_t holdMs = 700;
enum class Song : uint8_t { Silent, Gallery, Starfield };
// Games request short effects. The runtime owns the timer and sound pin.
enum class Cue : uint8_t {
  Tick, Go, Bump, Skid, Finish, Fall, Shoot, Hit, Scatter, Bounce, PenUp, PenDown,
  Pour, Squish, Clack, Roll, Blast, Slosh, Splash, Soft, Split, Merge
};
struct Motor {
  bool active;
  float speed, pedal, gravel, skid, scrape, crash;
  bool rail;
};
struct Frame {
  uint32_t nowMs, deltaMs;
  bool held, pressed, released;  // Debounced D8 level and one-frame edges.
  bool singleTap, doubleTap;     // Game gestures. The second press has 320 ms to begin.
  bool wokeFromSlide;
  float gravityX, gravityY;      // Screen right and down in g. Flat is near zero.
  bool longPress, tapReleased;  // Menu events. A hold consumes its release.
  bool redraw;                  // Restore the current scene without restarting.
  float accelX, accelY, accelZ;  // Sensor axes in g, including support at rest.
  float gyroX, gyroY, gyroZ;     // Angular velocity in degrees/s when enabled.
  bool gyroReady;
  void (*audio)(Cue) = nullptr;  // Absent in the silent benchmark and previews.
  void (*motor)(Motor) = nullptr;
  bool relativeTilt = false;  // Launcher has rotated gravity into the player's rest pose.
  bool scoreClosed = false;  // Resume a result without replaying the dismiss gesture.
  void play(Cue cue) const { if (audio) audio(cue); }
};

struct Screen {
  static constexpr int width = 128, height = 128;
  uint8_t pixels[width * height / 8] = {};
  bool dirty = false;
  bool panelOn = true;  // Panel drive only. Drawing and RAM transfers continue.

  void clear() {
    memset(pixels, 0, sizeof pixels);
    dirty = true;
  }

  void plot(int x, int y) {
    if (unsigned(x) >= width || unsigned(y) >= height) return;
    pixels[(y / 8) * width + x] |= 1u << (y % 8);
    dirty = true;
  }
};

// Only update() is required. Keep it short and return each frame.
// All hardware work runs on the same thread, outside game callbacks.
struct Game {
  struct Score { uint32_t value; uint8_t category; };
  virtual void begin() {}
  virtual void resetProgress() {}  // Called after a confirmed progress reset.
  virtual void update(const Frame& frame, Screen& screen) = 0;
  virtual void celebrate(Screen&,uint32_t) {}  // Animate results before the initials prompt.
  virtual bool needsModules() const { return true; }
  virtual bool centerOnPress() const { return false; }
  virtual bool needsGyro() const { return false; }
  virtual Song soundtrack() const { return Song::Silent; }
  virtual bool allowBatteryBadge() const { return true; }
  virtual const char* name() const { return ""; }
  virtual ~Game() = default;

  Score takeScore() {
    const Score result = pending;
    pending = {};
    return result;
  }
 protected:
  void reportScore(uint32_t value, uint8_t category=0) { pending = {value, category}; }
 private:
  Score pending{};
};

void start(Game& game, void (*diagnostic)() = nullptr);
void tick(Battery* battery = nullptr);
void led(bool on);
bool powered();  // For the shared drivers to check between I2C transactions.
uint32_t powerChangedMs();  // Last D1 change, for settling and cache invalidation.

}  // namespace keychain
