#include "Jelly.h"
#include <cassert>
#include <cstdio>
#include <cmath>

// Observe the actual raster. Ignore isolated stars and the four tiny glints.
struct Blob {
  int left=128,top=128,right=-1,bottom=-1,lit=0;
  explicit Blob(const keychain::Screen& s) {
    int rows[128]{},cols[128]{};
    for (int y=0;y<128;++y) for (int x=0;x<128;++x)
      if (s.pixels[y/8*128+x] & (1<<(y%8))) {
        ++rows[y]; ++cols[x]; ++lit;
      }
    for (int i=0;i<128;++i) {
      if (rows[i]>6) { if (i<top) top=i; bottom=i; }
      if (cols[i]>6) { if (i<left) left=i; right=i; }
    }
    assert(lit>780 && lit<1900);
  }
};

int main(int argc,char**) {
  Jelly game;
  game.begin();
  keychain::Frame f{};
  keychain::Screen s;
  auto step=[&](float gx,float gy,unsigned ms=32) {
    f.gravityX=gx;
    f.gravityY=gy;
    f.deltaMs=ms;
    f.nowMs+=ms;
    game.update(f,s);
    f.singleTap=f.doubleTap=false;
    return Blob(s);
  };
  if (argc>1) {
    for (int i=0;i<168;++i) {
      f.singleTap=i==38 || i==105;
      step(i<25 ? 1.f : i<74 ? -.4f : i<110 ? .65f : -.5f,
           i<48 ? .2f : i<96 ? -.6f : .55f);
      fwrite(s.pixels,1,sizeof s.pixels,stdout);
    }
    return 0;
  }
  auto b=step(0,0);
  assert(b.left>=42 && b.right<=86 && b.bottom-b.top>=39);
  int squash=42;
  for(int j=0;j<100;++j) {
    b=step(1,0,16);
    if (b.right==127 && b.right-b.left<squash) squash=b.right-b.left;
  }
  assert(b.right==127 && squash<=32);
  f.singleTap=true;
  for (int i=0;i<6;++i) b=step(0,0);
  assert(b.right<110);
  f.doubleTap=true;
  b=step(0,0);
  assert(b.left==43 && b.right==85);
  for (int i=0;i<8000;++i) {
    f.singleTap=i%71==0;
    b=step(std::sin(i*.063)*1.9,std::cos(i*.077)*1.9,i%143);
  }
  f.redraw=true;
  step(0,0,0);
  printf("Jelly passed: 42 px diameter to %d px on impact, bounce, reset and stress\n",squash);
}
