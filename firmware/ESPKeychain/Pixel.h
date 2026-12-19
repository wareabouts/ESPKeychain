#pragma once
#include "Keychain.h"
#include "FontBitmaps.h"

// Small opaque strokes, with the same page layout as the OLED.
namespace pixel {
using keychain::Screen;

enum class Face : uint8_t { Gabarito, Gaegu, Pixel };
inline Face selectedFace = Face::Gabarito;
inline Face face() { return selectedFace; }
inline void setFace(Face f) { selectedFace = f <= Face::Pixel ? f : Face::Gabarito; }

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
inline void pixelText(Screen& s, int x, int y, const char* str, int scale, bool ink) {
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
// A glyph's columns have the same bit order as the panel. At 14, 21
// and 28 pixels tall each column takes exactly 'scale' bytes of flash.
inline void drawText(Screen& s, int x, int y, const char* word, int scale, bool ink, bool centered,
                     Face style = face()) {
  const int length = int(strlen(word));
  if (!length || scale <= 0) return;
  const int budget = (length * 6 - 1) * scale;
  if (scale < 2 || scale > 4 || style >= Face::Pixel) {
    pixelText(s, centered ? (128-budget)/2 : x, y, word, scale, ink);
    return;
  }
  const auto& font = fonts::sizes[unsigned(style)][scale-2];
  auto columns = [&](char c) -> const uint16_t* {
    const char* p = strchr(fonts::letters, c);
    return p ? font.offsets + (p - fonts::letters) : nullptr;
  };
  int width = 0;
  for (const char* p = word; *p; ++p) {
    const auto* gl = columns(*p);
    width += gl ? gl[1]-gl[0] : 2*scale;
  }
  // Respect the existing 5x7 layout, even for wide names like WWW.
  // Tighten tracking before resampling any strokes.
  int gap = scale;
  while (gap > 1 && width + gap*(length-1) > budget) --gap;
  const int space = gap*(length-1);
  const int target = width + space > budget ? budget-space : width;
  if (centered) x = (128 - target - space)/2;
  int used = 0, drawn = 0;
  for (const char* p = word; *p; ++p) {
    const auto* gl = columns(*p);
    const int src = gl ? gl[1]-gl[0] : 2*scale;
    used += src;
    const int dst = (used*target + width/2)/width - drawn;
    if (gl) {
      for (int i = 0; i < dst; ++i) {
        const auto* data = font.columns + (gl[0] + (2*i+1)*src/(2*dst))*scale;
        for (int j = 0; j < scale*7; ++j)
          if (data[j >> 3] & (1 << (j & 7))) dot(s, x+i, y+j, ink);
      }
    }
    x += dst + gap;
    drawn += dst;
  }
}
inline void text(Screen& s, int x, int y, const char* word, int scale=1, bool ink=true) {
  if (scale == 1) pixelText(s, x, y, word, 1, ink);
  else drawText(s, x, y, word, scale, ink, false);
}
inline void center(Screen& s, int y, const char* word, int scale=1, bool ink=true) {
  drawText(s, 0, y, word, scale, ink, true);
}
}  // namespace pixel
