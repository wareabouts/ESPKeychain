#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// A single QR profile for exactly 42 Wi-Fi payload bytes. Version 3-M has
// 44 data bytes, one Reed-Solomon block of 26 check bytes and 7 spare bits.
namespace wifiqr {
inline void erase(void* buffer, size_t count) {
  auto p = static_cast<volatile uint8_t*>(buffer);
  while (count--) *p++ = 0;
}

class Code {
 public:
  static constexpr int size = 29;
  bool dark(int x, int y) const { return modules[y][x] & 1; }

  void encode(const char (&message)[43]) {
    // Byte mode 0100, length 00101010, 42 bytes, then a zero terminator.
    uint8_t words[70] = {0x42, 0xa0};
    for (int i=0; i<42; ++i) {
      words[i+1] |= uint8_t(message[i]) >> 4;
      words[i+2] = uint8_t(message[i]) << 4;
    }
    parity(words);
    memset(modules, 0, sizeof modules);
    target(3,3,4);
    target(25,3,4);
    target(3,25,4);
    target(22,22,2);
    for (int i=8; i<=20; ++i) {
      reserve(6,i,!(i&1));
      reserve(i,6,!(i&1));
    }
    format(0);
    int bit = 0;
    bool up = true;
    for (int right=28; right>=1; right-=2, up=!up) {
      if (right==6) --right;
      for (int row=0; row<size; ++row) {
        const int y = up ? 28-row : row;
        for (int x=right; x>=right-1; --x) {
          if (modules[y][x] & fixed) continue;
          if (bit < 560) modules[y][x] = (words[bit/8] >> (7-bit%8)) & 1;
          ++bit;
        }
      }
    }
    erase(words, sizeof words);

    int best = 0, least = 100000;
    for (int m=0; m<8; ++m) {
      mask(m);
      format(m);
      const int cost = penalty();
      if (cost < least) { least = cost; best = m; }
      mask(m);
    }
    mask(best);
    format(best);
  }

 private:
  static constexpr uint8_t fixed = 2;
  uint8_t modules[size][size];

  static uint8_t multiply(uint8_t a, uint8_t b) {
    uint8_t result = 0;
    while (b) {
      if (b & 1) result ^= a;
      b >>= 1;
      a = (a << 1) ^ (a & 128 ? 0x11d : 0);
    }
    return result;
  }

  static void parity(uint8_t* words) {
    // Generator roots 2^0 through 2^25 in GF(256).
    uint8_t generator[27] = {1}, root = 1;
    for (int i=0; i<26; ++i) {
      for (int j=i+1; j>=1; --j) generator[j] ^= multiply(generator[j-1],root);
      root = multiply(root,2);
    }
    uint8_t* check = words+44;
    for (int i=0; i<44; ++i) {
      const uint8_t lead = check[0] ^ words[i];
      for (int j=0; j<26; ++j)
        check[j] = (j==25 ? 0 : check[j+1]) ^ multiply(generator[j+1],lead);
    }
  }

  void reserve(int x, int y, bool ink) { modules[y][x] = fixed | ink; }

  void target(int cx, int cy, int radius) {
    for (int y=-radius; y<=radius; ++y)
      for (int x=-radius; x<=radius; ++x) {
        if (unsigned(cx+x)>=size || unsigned(cy+y)>=size) continue;
        const int r = abs(x)>abs(y) ? abs(x) : abs(y);
        reserve(cx+x, cy+y, radius==4 ? r!=4 && r!=2 : r!=1);
      }
  }

  void format(int m) {
    // M-level bits are 00. Add the 10-bit BCH remainder to the mask index.
    int rem = m << 10;
    for (int i=12; i>=10; --i) if (rem & (1<<i)) rem ^= 0x537 << (i-10);
    const int flags = ((m<<10) | rem) ^ 0x5412;
    for (int i=0; i<15; ++i) {
      const bool bit = (flags >> i) & 1;
      if (i<8) {
        reserve(8, i<6 ? i : i+1, bit);
        reserve(28-i, 8, bit);
      } else {
        reserve(i==8 ? 7 : 14-i, 8, bit);
        reserve(8,14+i,bit);
      }
    }
    reserve(8,21,true);
  }

  static bool invert(int m, int x, int y) {
    switch (m) {
      case 0: return (x+y)%2 == 0;
      case 1: return y%2 == 0;
      case 2: return x%3 == 0;
      case 3: return (x+y)%3 == 0;
      case 4: return (y/2+x/3)%2 == 0;
      case 5: return (x*y)%2+(x*y)%3 == 0;
      case 6: return ((x*y)%2+(x*y)%3)%2 == 0;
      default: return ((x+y)%2+(x*y)%3)%2 == 0;
    }
  }

  void mask(int m) {
    for (int y=0; y<size; ++y)
      for (int x=0; x<size; ++x)
        if (!(modules[y][x] & fixed)) modules[y][x] ^= invert(m,x,y);
  }

  int penalty() const {
    // Avoid long runs, finder-like patterns, solid blocks and skewed ink.
    int cost = 0, ink = 0;
    for (int axis=0; axis<2; ++axis) {
      for (int i=0; i<size; ++i) {
        int run = 0, bits = 0;
        for (int j=0; j<size; ++j) {
          const bool value = axis ? dark(i,j) : dark(j,i);
          run = (bits & 1)==value ? run+1 : 1;
          if (run>=5) cost += run==5 ? 3 : 1;
          bits = ((bits<<1) | value) & 0x7ff;
          if (j>=10 && (bits==0x5d0 || bits==0x05d)) cost += 40;
        }
      }
    }
    for (int y=0; y<size; ++y)
      for (int x=0; x<size; ++x) {
        const bool value = dark(x,y);
        ink += value;
        if (x && y && dark(x-1,y)==value && dark(x,y-1)==value &&
            dark(x-1,y-1)==value) cost += 3;
      }
    return cost + 10 * (abs(ink*20-size*size*10)/(size*size));
  }
};
}  // namespace wifiqr
