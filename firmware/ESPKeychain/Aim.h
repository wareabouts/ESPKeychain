#pragma once
#include "Pixel.h"

namespace menu {

// Like Hunter, map gravity to a screen position, not a cursor velocity.
// Keep subpixel motion between samples so small keys remain reachable.
struct Aim {
  int x=64, y=64;
  float horizontal=64, vertical=64;

  bool follow(const keychain::Frame& f, bool snap=false) {
    const int oldX=x, oldY=y;

    auto axis=[&](float& value, float g, int previous) {
      const float target=64+125*g;
      // Damp hand tremor near a key, with a shorter time constant on a sweep.
      const float distance=target>value ? target-value : value-target;
      const float tau=distance<3 ? 48 : distance<10 ? 29 : 16;
      const float blend=snap ? 1.f : f.deltaMs/(tau+f.deltaMs);
      value+=blend*((target<0 ? 0 : target>127 ? 127 : target)-value);
      // Hysteresis on the last fraction of a pixel suppresses idle jitter.
      if (!snap && value>previous-.92f && value<previous+.92f) return previous;
      return int(value+.5f);
    };
    x=axis(horizontal,f.gravityX,x);
    y=axis(vertical,f.gravityY,y);
    return x!=oldX || y!=oldY;
  }
};

// Four white hairlines with dark outlines stay legible on either tile color.
// Keep the centre clear so an aimed-at letter is still visible.
inline void crosshair(keychain::Screen& s,int x,int y,bool pressed,int radius=5) {
  // Keep the sight visible on the corner keys without changing hit tests.
  if (y<10 || y>117) {
    x=x<10 ? 10 : x>117 ? 117 : x;
    y=y<10 ? 10 : 117;
  }
  const int gap=pressed ? 2 : radius==5 ? 3 : 4;
  const int len=radius-gap+1;
  for (int side=-1;side<=1;side+=2) {
    const int start=side<0 ? -radius : gap;
    pixel::fill(s,x+start-1,y-1,len+2,3,false);
    pixel::fill(s,x-1,y+start-1,3,len+2,false);
    pixel::fill(s,x+start,y,len,1);
    pixel::fill(s,x,y+start,1,len);
  }
}
} // namespace menu
