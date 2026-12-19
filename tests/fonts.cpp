#include "Pixel.h"
#include <cassert>
#include <cstdio>

using pixel::Face;
using pixel::Screen;

static void check(const char* word, int scale, bool center) {
  Screen mask, inverse;
  memset(inverse.pixels, 0xff, sizeof inverse.pixels);
  if (center) {
    pixel::center(mask, 13, word, scale);
    pixel::center(inverse, 13, word, scale, false);
  } else {
    pixel::text(mask, 9, 13, word, scale);
    pixel::text(inverse, 9, 13, word, scale, false);
  }
  const int width = (int(strlen(word))*6-1)*scale;
  const int left = center ? (128-width)/2 : 9;
  int first = 128, last = 0;
  for (int y = 0; y < 128; ++y) {
    for (int x = 0; x < 128; ++x) {
      const int i = y/8*128+x;
      assert((mask.pixels[i]^inverse.pixels[i]) == 255);
      if (mask.pixels[i] & (1u << (y%8))) {
        assert(x >= left && x < left + width && y >= 13 && y < 13+7*scale);
        if (x < first) first = x;
        if (x > last) last = x;
      }
    }
  }
  assert(mask.dirty && first <= last);
  if (center) assert(first+last >= 124 && first+last <= 129);
}

int main(int argc, char**) {
  assert(pixel::face() == Face::Gabarito);
  Screen small;
  pixel::text(small, 3, 5, "AIM 99%");
  const Face faces[] = {Face::Gabarito, Face::Gaegu, Face::Pixel};
  Screen samples[3];
  for (auto face : faces) {
    pixel::setFace(face);
    assert(pixel::face() == face);
    Screen label;
    pixel::text(label, 3, 5, "AIM 99%");
    assert(!memcmp(small.pixels, label.pixels, sizeof small.pixels));
    for (int scale = 2; scale <= 4; ++scale) {
      check("WWW", scale, false);
      check("99%", scale, true);
      check("GINO", scale, true);
      check("A I!", scale, false);
      for (const char* c = pixel::fonts::letters; *c; ++c) {
        char letter[] = {*c, 0};
        check(letter, scale, false);
      }
    }
    check("HOLD STILL", 2, true);
    auto& s = samples[unsigned(face)];
    pixel::center(s, 6, "HOLD STILL", 2);
    pixel::center(s, 25, "LABYRINTH", 2);
    pixel::center(s, 43, "100%", 2);
    pixel::center(s, 61, "83%", 3);
    pixel::center(s, 91, "ACE", 4);
    Screen preview;
    pixel::setFace(Face::Pixel);
    pixel::drawText(preview, 0, 6, "HOLD STILL", 2, true, true, face);
    assert(pixel::face() == Face::Pixel);
    assert(!memcmp(preview.pixels, s.pixels, 3*128));
    if (argc > 1) fwrite(s.pixels, 1, sizeof s.pixels, stdout);
  }
  for (int i = 0; i < 3; ++i)
    assert(memcmp(samples[i].pixels, samples[(i+1)%3].pixels, sizeof small.pixels));
  pixel::setFace(Face(255));
  assert(pixel::face() == Face::Gabarito);
}
