#pragma once
#include "Keychain.h"

// Small opaque strokes, with the same page layout as the OLED.
namespace pixel {
using keychain::Screen;

inline void dot(Screen& s, int x, int y, bool ink = true) {
  if (unsigned(x) >= 128 || unsigned(y) >= 128) return;
  auto& value = s.pixels[(y >> 3) * 128 + x];
  const unsigned bit = 1u << (y & 7);
  if (ink) value |= bit;
  else value &= ~bit;
  s.dirty = true;
}

inline void fill(Screen& s, int x, int y, int w, int h, bool ink = true) {
  for (int j = 0; j < h; ++j)
    for (int i = 0; i < w; ++i) dot(s, x+i, y+j, ink);
}

// Five columns, least significant bit at the top.
inline void text(Screen& s, int x, int y, const char* str, int scale = 1, bool ink = true) {
  static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-+!<>% ";
  static constexpr uint8_t font[][5] = {
    {126,9,9,9,126}, {127,73,73,73,54}, {62,65,65,65,34}, {127,65,65,34,28},
    {127,73,73,73,65}, {127,9,9,9,1}, {62,65,73,73,122}, {127,8,8,8,127},
    {65,65,127,65,65}, {32,64,65,63,1}, {127,8,20,34,65}, {127,64,64,64,64},
    {127,2,12,2,127}, {127,4,8,16,127}, {62,65,65,65,62}, {127,9,9,9,6},
    {62,65,81,33,94}, {127,9,25,41,70}, {38,73,73,73,50}, {1,1,127,1,1},
    {63,64,64,64,63}, {31,32,64,32,31}, {63,64,56,64,63}, {99,20,8,20,99},
    {3,4,120,4,3}, {97,81,73,69,67},
    {62,81,73,69,62}, {0,66,127,64,0}, {98,81,73,73,70}, {34,65,73,73,54},
    {24,20,18,127,16}, {39,69,69,69,57}, {62,73,73,73,50}, {1,1,113,9,7},
    {54,73,73,73,54}, {38,73,73,73,62},
    {0,96,96,0,0}, {0,0,36,0,0}, {64,48,8,6,1}, {8,8,8,8,8},
    {8,8,62,8,8}, {0,0,95,0,0}, {8,20,34,65,0}, {0,65,34,20,8}, {67,35,16,100,98}, {}
  };
  static_assert(sizeof font / sizeof font[0] == sizeof alphabet - 1);
  for (; *str; ++str, x += 6*scale) {
    const char* glyph = strchr(alphabet, *str);
    if (!glyph) continue;
    const auto& columns = font[glyph-alphabet];
    for (int i=0; i<5; ++i)
      for (int j=0; j<7; ++j)
        if ((columns[i] >> j) & 1)
          fill(s, x+i*scale, y+j*scale, scale, scale, ink);
  }
}
inline void center(Screen& s, int y, const char* word, int scale=1, bool ink=true) {
  text(s, (128-(int(strlen(word))*6-1)*scale)/2, y, word, scale, ink);
}
}  // namespace pixel
