#pragma once
#include "Pixel.h"

// Extend the menu's 5 x 7 font for case-sensitive network names and keys.
namespace typefont {
inline void glyph(keychain::Screen& s, int x, int y, char ch, int size=1, bool ink=true) {
  static constexpr char extra[] = "abcdefghijklmnopqrstuvwxyz\"#$&'()*,;=?@[\\]^_`{|}~";
  static constexpr uint8_t columns[][5] = {
    {32,84,84,84,120}, {127,72,68,68,56}, {56,68,68,68,32}, {56,68,68,72,127},
    {56,84,84,84,24}, {8,126,9,1,2}, {12,82,82,82,62}, {127,8,4,4,120},
    {0,68,125,64,0}, {32,64,68,61,0}, {0,127,16,40,68}, {0,65,127,64,0},
    {124,4,120,4,120}, {124,8,4,4,120}, {56,68,68,68,56}, {126,18,18,18,12},
    {12,18,18,18,126}, {124,8,4,4,8}, {72,84,84,84,32}, {4,63,68,64,32},
    {60,64,64,32,124}, {28,32,64,32,28}, {60,64,56,64,60}, {68,40,16,40,68},
    {14,80,80,80,62}, {68,100,84,76,68},
    // " # $ & ' ( ) * , ; = ? @ [ \ ] ^ _ grave { | } ~
    {0,7,0,7,0}, {20,127,20,127,20}, {36,42,127,42,18}, {54,73,85,34,80},
    {0,0,7,0,0}, {0,28,34,65,0}, {0,65,34,28,0}, {20,8,62,8,20},
    {0,64,48,0,0}, {0,64,52,0,0}, {20,20,20,20,20}, {2,1,81,9,6},
    {62,65,93,85,30}, {0,127,65,65,0}, {1,2,12,16,32}, {0,65,65,127,0},
    {4,2,1,2,4}, {64,64,64,64,64}, {0,1,2,4,0}, {8,8,54,65,0},
    {0,0,127,0,0}, {0,65,54,8,8}, {8,4,8,16,8}
  };
  static_assert(sizeof columns/sizeof columns[0]==sizeof extra-1);
  if (ch<' ' || ch>'~') ch='?';
  const char* at=strchr(extra,ch);
  if (!at) {
    const char one[]={ch,0};
    return pixel::text(s,x,y,one,size,ink);
  }
  for (int i=0;i<5;++i)
    for (int j=0;j<7;++j)
      if ((columns[at-extra][i]>>j)&1) pixel::fill(s,x+i*size,y+j*size,size,size,ink);
}
}  // namespace typefont
