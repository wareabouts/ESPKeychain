#pragma once
#include "Keychain.h"
#include <math.h>

// Menu and initials use the same clockwise sectors. Zero points up on the glass.
// Keep the current item when flat and across a small overlap at each boundary.
struct TiltRing {
  static constexpr float turn = 6.28318530718f;
  static int x(unsigned i, unsigned n) { return int(lroundf(1000*sinf(turn*i/n))); }
  static int y(unsigned i, unsigned n) { return int(lroundf(-1000*cosf(turn*i/n))); }

  static unsigned point(const keychain::Frame& f, unsigned current, unsigned count) {
    const float u=f.gravityX, v=f.gravityY;
    if (count<2 || u*u+v*v < .12f*.12f) return current;
    float sector=atan2f(u,-v)*(count/turn);
    if (sector<0) sector+=count;
    const float distance=fabsf(sector-current);
    if (distance<=.56f || distance>=count-.56f) return current;
    return unsigned(sector+.5f)%count;
  }
};
