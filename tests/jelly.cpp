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
    assert(lit>500 && lit<2800);
  }
};

using keychain::Cue;
static unsigned sounds=0,splits=0,merges=0;
static Cue last;

// Flood-fill the screen. A tiny glint or a star is not a second drop.
static int fragments(const keychain::Screen& s,int& biggest,int& smallest) {
  bool active[128][128];
  for (int y=0;y<128;++y)
    for (int x=0;x<128;++x) active[y][x]=(s.pixels[y/8*128+x]>>(y%8))&1;
  int total=0;
  biggest=0;
  smallest=16384;
  int pending[16384];
  for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
    if (!active[y][x]) continue;
    int size=0;
    auto add=[&](int i,int j) {
      if (unsigned(i)<128 && unsigned(j)<128 && active[j][i]) {
        active[j][i]=false;
        pending[size++]=j*128+i;
      }
    };
    add(x,y);
    for (int k=0;k<size;++k) {
      int i=pending[k]%128,j=pending[k]/128;
      add(i-1,j); add(i+1,j); add(i,j-1); add(i,j+1);
    }
    if (size<70) continue;
    ++total;
    if (size>biggest) biggest=size;
    if (size<smallest) smallest=size;
  }
  return total;
}

int main(int argc,char**) {
  Jelly game;
  game.begin();
  keychain::Frame f{};
  f.audio=[](Cue cue) {
    ++sounds;
    last=cue;
    if (cue==Cue::Split) ++splits;
    if (cue==Cue::Merge) ++merges;
  };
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
    for (int i=0;i<180;++i) {
      f.singleTap=i==154;
      step(i<34 ? 1.f : i<82 ? -1.f : 0.f,
           i<34 ? 0.f : i<82 ? -.075f : i<124 ? 1.f : -1.f);
      fwrite(s.pixels,1,sizeof s.pixels,stdout);
    }
    assert(splits && merges);
    return 0;
  }
  auto b=step(0,0);
  assert(b.left>=39 && b.right<=89 && b.bottom-b.top>=39);
  const auto first=s;
  for (int y=55;y<=73;++y)
    for (int x=55;x<=73;++x) assert(s.pixels[y/8*128+x] & (1<<(y%8)));
  for (int i=0;i<60;++i) step(.2f,0);
  assert(sounds==1 && last==Cue::Soft);
  f.doubleTap=true;
  step(0,0);
  int squash=42;
  for(int j=0;j<100;++j) {
    b=step(1,0,16);
    if (b.right==127 && b.right-b.left<squash) squash=b.right-b.left;
  }
  assert(b.right==127 && squash<=25);
  assert(sounds==2 && last==Cue::Squish);
  f.singleTap=true;
  for (int i=0;i<6;++i) b=step(0,0);
  assert(b.right<110);
  // A fast reversal tears an uneven lobe off the gel. Compare actual
  // areas, then watch the two free surfaces flow back together.
  f.doubleTap=true;
  int big,small;
  for (int i=0;i<34;++i) step(1,0);
  assert(fragments(s,big,small)==1);
  const auto before=splits, joined=merges;
  for (int i=0;i<21;++i) step(-1,-.075f);
  assert(splits>before && fragments(s,big,small)>=3 && big>small*2);
  const auto old=s;
  s.clear();
  f.redraw=true;
  step(0,0,0);
  f.redraw=false;
  assert(!memcmp(old.pixels,s.pixels,sizeof s.pixels));
  for (int i=0;i<27;++i) step(-1,-.075f);
  assert(fragments(s,big,small)>=2);
  for (int i=0;i<14;++i) step(0,1);
  assert(merges>joined && fragments(s,big,small)==1);
  f.doubleTap=true;
  b=step(0,0);
  assert(!memcmp(first.pixels,s.pixels,sizeof s.pixels));
  for (int i=0;i<8000;++i) {
    f.singleTap=i%71==0;
    b=step(std::sin(i*.063)*1.9,std::cos(i*.077)*1.9,i%143);
  }
  f.redraw=true;
  step(0,0,0);
  printf("Jelly passed: %d px on impact, soft contacts, uneven breakup, merge, bounce, reset and stress\n",squash);
}
