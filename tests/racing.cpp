// Drive the race using only tilt and button events. Read the HUD, cars and
// pedals from the same page buffer that goes to the OLED.
#include "Racing.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using keychain::Screen;

static bool lit(const Screen& screen, int x, int y) {
  return (screen.pixels[y/8*128+x] >> (y%8)) & 1;
}

static bool same(const Screen& a, const Screen& b) {
  return !memcmp(a.pixels,b.pixels,sizeof a.pixels);
}

struct Driver {
  Racing game;
  Screen s;
  keychain::Frame f{};

  Driver() {
    game.begin();
    f.nowMs=UINT32_MAX-1000;
    step(0,0,0);
    assert(s.dirty);
    step(0,0);
    assert(!s.dirty);
    tap();
    assert(lap()==1);
  }

  void step(float x, float y, unsigned ms=40) {
    f.gravityX=x;
    f.gravityY=y;
    f.deltaMs=ms;
    f.nowMs+=ms;
    s.dirty=false;
    game.update(f,s);
    f.tapReleased=f.released=f.doubleTap=f.redraw=false;
  }

  void tap(bool second=false) {
    f.tapReleased=f.released=true;
    f.doubleTap=second;
    step(0,0);
  }

  void redraw() {
    const Screen before=s;
    s.clear();
    f.redraw=true;
    step(f.gravityX,f.gravityY,0);
    assert(s.dirty && same(s,before));
  }

  int lap() const {
    for (int n=1;n<=3;++n) {
      Screen expected;
      char caption[]="LAP 1/3";
      caption[4]=char('0'+n);
      pixel::text(expected,2,2,caption);
      bool match=true;
      for (int y=2;y<=8;++y)
        for (int x=2;x<43;++x)
          if (lit(s,x,y)!=lit(expected,x,y)) match=false;
      if (match) return n;
    }
    return 0;
  }

  int carX() const {
    // The rear bumper and two adjacent fenders form one 23-pixel row.
    for (int x=30;x<=98;++x) {
      if (lit(s,x-12,108) || lit(s,x+12,108)) continue;
      int i=-11;
      while (i<=11 && lit(s,x+i,108)) ++i;
      if (i==12) return x;
    }
    return -1;
  }

  int pedal(int y) const {
    int filled=0;
    for (int x=103;x<=124;++x) filled+=lit(s,x,y);
    return filled;
  }

  bool stopped() const {
    Screen expected;
    pixel::text(expected,47,2,"000");
    for (int y=2;y<=8;++y)
      for (int x=47;x<64;++x)
        if (lit(s,x,y)!=lit(expected,x,y)) return false;
    return true;
  }

  int rivals() const {
    // Each opponent has a solid 2×2 dot. The player is a hollow diamond.
    int count=0;
    for (int y=0;y<29;++y)
      for (int x=92;x<127;++x)
        if (lit(s,x,y) && lit(s,x+1,y) && lit(s,x,y+1) && lit(s,x+1,y+1)) ++count;
    return count;
  }

  void drive(int frame) {
    // Follow the visible bumper. Give the other cars some space on the
    // starting straight, then tap the brakes going into the first bend.
    const int x=carX();
    assert(x>=0);
    const float aim=64+6*std::sin(.052f*frame);
    const float steer=std::clamp((aim-x)*.035f,-.38f,.38f);
    step(steer,frame>=110 && frame<124 ? .22f : -.42f);
  }
};

static void controls() {
  Driver left, right;
  const Screen grid=left.s;
  assert(left.stopped() && left.rivals()==3);
  for (int t=0;t<1500;t+=40) {
    const float steer=t<800 ? 0 : .16f;
    left.step(-steer,-.45f);
    right.step(steer,-.45f);
  }
  assert(left.carX()>0 && left.carX()+10<right.carX());
  assert(!right.stopped() && right.pedal(112)>15 && !right.pedal(122));
  bool moved=false;
  for (int y=0;y<30;++y)
    for (int x=92;x<128;++x)
      if (lit(grid,x,y)!=lit(left.s,x,y)) moved=true;
  assert(moved && left.rivals()==3);
  right.redraw();
  for (int i=0;i<30;++i) right.step(0,.45f);
  assert(right.stopped() && !right.pedal(112) && right.pedal(122)>15);
  right.tap();
  const auto paused=right.s;
  right.step(.5f,-.5f,5000);
  assert(same(paused,right.s));
  right.redraw();
  right.tap(true);
  assert(same(grid,right.s));
}

static void camera() {
  Driver left, right;
  for(int i=0;i<27;++i) {
    left.step(0,-.42f);
    right.step(0,-.42f);
  }
  assert(same(left.s,right.s));
  // From the same spot on the opening straight, steer in opposite
  // directions. The horizon rolls, but the instrument panel stays level.
  for(int i=0;i<5;++i) {
    left.step(-.44f,-.42f);
    right.step(.44f,-.42f);
  }
  auto horizon=[](const Screen& s,int x) {
    // The banked line can step one pixel even across this small window.
    for(int y=64;y>=42;--y) {
      int hits=0;
      for(int dx=-3;dx<=3;++dx) hits+=lit(s,x+dx,y)||lit(s,x+dx,y-1);
      if(hits>=6) return y;
    }
    return -1;
  };
  const int a=horizon(left.s,4),b=horizon(left.s,121);
  const int c=horizon(right.s,4),d=horizon(right.s,121);
  assert(a>0 && d>0 && b-a>5 && c-d>5);
  assert(!memcmp(left.s.pixels,right.s.pixels,128*2));
  assert(left.pedal(112)==22 && right.pedal(112)==22);
  left.redraw();
  right.redraw();
}

static unsigned race(bool pause, bool steer=true) {
  Driver d;
  int lap=1;
  for (unsigned elapsed=40;elapsed<=180000;elapsed+=40) {
    if (pause && elapsed==5040) {
      d.tap();
      d.step(1,0,3000);
      d.tap();
    }
    if (steer) d.drive(int(elapsed/40)-1);
    else d.step(0,-.45f);
    const auto score=d.game.takeScore();
    if (score.value) {
      assert(lap==3 && !score.category && score.value<=elapsed);
      d.redraw();
      assert(!d.game.takeScore().value);
      d.tap();
      assert(d.lap()==1 && !d.game.takeScore().value);
      return score.value;
    }
    const int now=d.lap();
    assert(now==lap || now==lap+1);
    lap=now;
  }
  assert(false && "No finish time after three minutes at full throttle");
  return 0;
}

static void preview() {
  Driver d;
  for (int i=0;i<240;++i) {
    d.drive(i);
    fwrite(d.s.pixels,1,sizeof d.s.pixels,stdout);
  }
}

int main(int argc,char**) {
  if (argc>1) preview();
  else {
    controls();
    camera();
    const auto time=race(false);
    assert(time==race(true));
    assert(time<race(false,false)); // A driver who corners beats one who never steers.
    puts("Racing passed: tilt, horizon banking, level HUD, gas, brake, minimap, pause, restart, three laps and timing");
  }
}
