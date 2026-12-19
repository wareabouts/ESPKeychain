#include "Jelly.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <initializer_list>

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

using keychain::Cue;
static unsigned sounds=0,splits=0,merges=0;
static Cue last;

// The two drops should open a real gap on impact. Ignore the star field.
static int bands(const keychain::Screen& s,bool vertical) {
  int count=0;
  bool active=false;
  for (int i=0;i<128;++i) {
    int lit=0;
    for (int j=0;j<128;++j) {
      const int x=vertical?i:j, y=vertical?j:i;
      if ((s.pixels[y/8*128+x]>>(y%8))&1) ++lit;
    }
    if (lit>6 && !active) ++count;
    active=lit>6;
  }
  return count;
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
    for (int i=0;i<168;++i) {
      f.singleTap=i==140;
      step(i<28 ? .55f : i<77 ? -1.f : i<140 ? 0.f : .3f,
           i<77 ? 0.f : i<97 ? .6f : i<140 ? -1.f : -.25f);
      fwrite(s.pixels,1,sizeof s.pixels,stdout);
    }
    assert(splits && merges);
    return 0;
  }
  auto b=step(0,0);
  assert(b.left>=42 && b.right<=86 && b.bottom-b.top>=39);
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
  // An extreme tilt from center compresses a single drop. Give the
  // membrane a longer run on the way back for enough energy to divide.
  for (bool vertical : {true,false}) {
    f.doubleTap=true;
    const unsigned before=splits;
    auto lean=[&](float g) { step(vertical?0:g,vertical?g:0,16); };
    for (int i=0;i<180;++i) lean(1);
    assert(splits==before && bands(s,vertical)==1);
    for (int i=0;i<45;++i) lean(-1);
    assert(splits==before+1 && merges==before && bands(s,vertical)==2);
    const auto old=s;
    s.clear();
    f.redraw=true;
    step(0,0,0);
    f.redraw=false;
    assert(!memcmp(old.pixels,s.pixels,sizeof s.pixels));
    for (int i=0;i<120;++i) lean(-1);
    assert(splits==before+1 && merges==splits && bands(s,vertical)==1);
  }
  f.doubleTap=true;
  b=step(0,0);
  assert(b.left==43 && b.right==85);
  for (int i=0;i<8000;++i) {
    f.singleTap=i%71==0;
    b=step(std::sin(i*.063)*1.9,std::cos(i*.077)*1.9,i%143);
  }
  f.redraw=true;
  step(0,0,0);
  printf("Jelly passed: 42 px diameter to %d px on impact, soft contacts, split, merge, bounce, reset and stress\n",squash);
}
