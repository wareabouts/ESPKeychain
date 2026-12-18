#pragma once
#include <stdint.h>
#include <string.h>

namespace keychain {

constexpr uint32_t holdMs = 700;
struct Frame {
  uint32_t nowMs, deltaMs;
  bool held, pressed, released;  // Debounced D8 level and one-frame edges.
  bool singleTap, doubleTap;     // Game gestures. The second press has 320 ms to begin.
  bool wokeFromSlide;
  float gravityX, gravityY;      // Screen right and down in g. Flat is near zero.
  bool longPress, tapReleased;  // Menu events. A hold consumes its release.
  bool redraw;                  // Restore the current scene without restarting.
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
  virtual void begin() {}
  virtual void update(const Frame& frame, Screen& screen) = 0;
  virtual bool needsModules() const { return true; }
  virtual const char* name() const { return ""; }
  virtual ~Game() = default;
};

void start(Game& game, void (*diagnostic)() = nullptr);
void tick();
void led(bool on);
bool powered();  // For the shared drivers to check between I2C transactions.

}  // namespace keychain
