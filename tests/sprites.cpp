// Send moving discs through the production driver on the emulated OLED.
// Emit per-frame transaction counts for the host-side cost model.
#include "Devices.h"
#include "Keychain.h"
#include "Wire.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace keychain { bool powered() { return true; } }
struct Disc {
  int x,y,dx,dy;
  void step(keychain::Screen& s) {
    if (x+dx<4 || x+dx>123) dx=-dx;
    if (y+dy<4 || y+dy>123) dy=-dy;
    x+=dx;
    y+=dy;
    for (int j=-4;j<4;++j)
      for (int i=-4;i<4;++i)
        if ((2*i+1)*(2*i+1)+(2*j+1)*(2*j+1)<=64) s.plot(x+i,y+j);
  }
};
int main() {
  board.isolated=true;
  Wire.setBufferSize(devices::wireBufferSize);
  assert(Wire.begin(D4,D5,400000));
  assert(devices::begin()==devices::Result::Ok);
  for (int n:{1,4,8,12,16,20,24,32,48,64,128}) {
    uint32_t seed=42;
    auto next=[&](){seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; return seed;};
    Disc discs[128];
    for (int i=0;i<n;++i)
      discs[i]={4+int(next()%120),4+int(next()%120),next()&1?1:-1,next()&1?1:-1};
    keychain::Screen s;
    for (int k=0;k<=480;++k) {
      s.clear();
      for(int i=0;i<n;++i) discs[i].step(s);
      devices::Traffic io;
      assert(devices::show(s.pixels,nullptr,&io)==devices::Result::Ok);
      assert(!memcmp(Wire.ram,s.pixels,sizeof s.pixels));
      if (k) std::printf("%d %d %d\n",n,io.bytes,io.spans);
    }
  }
}
