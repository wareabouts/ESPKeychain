#pragma once
#include "Keychain.h"
#include "Pixel.h"
#include "Bezel.h"

// Tilt to draw. Tap lifts the pen. Double-tap clears the page.
// A complete small app. See docs/apps.md to adapt it.
class Ink final : public keychain::Game {
  keychain::Screen paper;                 // Keep the artwork while paused.
  int x = 64*256, y = 64*256;             // 1 pixel = 256 units.
  unsigned elapsed = 0;
  bool pen = true;

  static int move(int pos, float tilt) {
    if (tilt > -0.04f && tilt < 0.04f) return pos;
    pos += int(tilt * 224);
    return pos < 512 ? 512 : pos > 125*256 ? 125*256 : pos;
  }

 public:
  void update(const keychain::Frame& f, keychain::Screen& screen) override {
    // Both releases toggle, leaving a double-tap clear in the original mode.
    if (f.tapReleased) {
      pen = !pen;
      if (!f.doubleTap) f.play(pen ? keychain::Cue::PenDown : keychain::Cue::PenUp);
    }
    if (f.doubleTap) {
      paper.clear();
      f.play(keychain::Cue::Scatter);
    }
    const int oldX = x/256, oldY = y/256;
    elapsed += f.deltaMs > 64 ? 64 : f.deltaMs;
    while (elapsed >= 8) {
      elapsed -= 8;
      x = move(x, f.gravityX);
      y = move(y, f.gravityY);
      // Keep the whole five-pixel nib inside the rounded opening.
      bezel::keepInside(x,y,256,2);
      if (pen) paper.plot(x/256, y/256);
    }
    int px = x/256, py = y/256;
    if (!f.redraw && !f.tapReleased && !f.doubleTap && px == oldX && py == oldY) return;
    memcpy(screen.pixels, paper.pixels, sizeof screen.pixels);
    // Draw the cursor on the display copy only.
    pixel::fill(screen, px-2, py-2, 5, 5);
    pixel::fill(screen, px-1, py-1, 3, 3, false);
    if (pen) screen.plot(px, py);
  }
};
