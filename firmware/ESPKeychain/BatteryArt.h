#pragma once
#include "Battery.h"
#include "Pixel.h"
#include <stdio.h>

namespace batteryArt {
using keychain::Screen;
using pixel::center;
using pixel::fill;

// A two-page overlay, saved only while transferring the frame. Ink and
// other apps that keep their drawing in the framebuffer never see it.
struct Badge {
  static constexpr int width = 42, left = (Screen::width - width) / 2;
  uint8_t under[2][width];
  void draw(Screen& s) {
    for (int i=0; i<2; ++i) memcpy(under[i],s.pixels+128*i+left,width);
    fill(s,left,0,width,16,false);
    fill(s,left+1,1,width-2,14);
    fill(s,left+4,4,12,8,false);
    fill(s,left+16,6,2,4,false);
    fill(s,left+5,5,10,6);
    fill(s,left+6,6,2,4,false);
    pixel::text(s,left+21,4,"LOW",1,false);
  }
  void restore(Screen& s) const {
    for (int i=0; i<2; ++i) memcpy(s.pixels+128*i+left,under[i],width);
  }
};

inline void reminder(Screen& s, const Battery& b) {
  s.clear();
  const bool ready = b.ready();
  center(s,6,ready ? "PLAY PAUSED" : "LOW BATTERY");
  fill(s,38,24,48,25);
  fill(s,86,31,4,11);
  fill(s,40,26,44,21,false);
  if (b.mv) {
    const int pct = Battery::percent(b.mv);
    fill(s,42,28,(pct*40+99)/100,17);
    char line[24];
    snprintf(line,sizeof line,"EST %d%% / %u MV",pct,b.mv);
    center(s,57,line);
  } else {
    center(s,57,"CHECK D0 DIVIDER");
  }
  fill(s,10,73,108,1);
  pixel::text(s,5,84,ready ? "TAP TO" : "SLIDE OFF",2);
  pixel::text(s,5,105,ready ? "RESUME" : "AND CHARGE",2);
}
} // namespace batteryArt
