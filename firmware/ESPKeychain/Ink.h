#pragma once
#include "Keychain.h"
#include "Pixel.h"
#include "Bezel.h"

// Tilt to draw. Tap lifts the pen. Double-tap clears the page.
// A complete small app. See docs/apps.md to adapt it.
class Ink final : public keychain::Game {
  // Think of the display as two layers. The launcher reuses screen for menus.
  // Ink owns a second 128 x 128 bit page (2 KB) that holds just the strokes.
  keychain::Screen paper;                 // Keep the artwork while paused.
  int x = 64*256, y = 64*256;             // 1 pixel = 256 units.
  unsigned elapsed = 0;
  bool pen = true;

  // Tilt controls speed. Keep a small dead zone so hand tremor leaves
  // the pen still. A steady 0.5 g adds 112 units every 8 ms, so even
  // motion smaller than a pixel accumulates into a visible line.
  static int move(int pos, float tilt) {
    if (tilt > -0.04f && tilt < 0.04f) return pos;
    pos += int(tilt * 224);
    // Leave two pixels at each edge for the cursor's five-pixel width.
    return pos < 512 ? 512 : pos > 125*256 ? 125*256 : pos;
  }

 public:
  void update(const keychain::Frame& f, keychain::Screen& screen) override {
    // Use tapReleased to lift the pen immediately. Waiting for singleTap
    // would keep drawing while the launcher waits for a second press.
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
    // Sample the stroke along the entire path between display frames.
    // After 19 ms we draw two 8 ms steps and save 3 ms for next time.
    // Bound the catch-up work to eight steps after a long delay.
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
    // A fractional move needs no OLED update until the pen crosses a pixel.
    // A menu can overwrite the screen, so honor redraw even at rest.
    if (!f.redraw && !f.tapReleased && !f.doubleTap && px == oldX && py == oldY) return;
    memcpy(screen.pixels, paper.pixels, sizeof screen.pixels);
    // Draw the cursor on the display copy only.
    pixel::fill(screen, px-2, py-2, 5, 5);
    pixel::fill(screen, px-1, py-1, 3, 3, false);
    if (pen) screen.plot(px, py);
  }
};
