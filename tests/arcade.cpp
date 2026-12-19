// Feed both shooters only real Frame events. All checks use the public
// scoreboard reports or the same OLED pixels visible to players.
#include "Hunter.h"
#include "Orbit.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using keychain::Screen;

template<class Game> struct Device {
  Game game;
  Screen s;
  keychain::Frame f{};

  Device() {
    game.begin();
    step(0);
    assert(s.dirty);
    step(100);
    assert(!s.dirty);
    step(40,0,0,true);
  }

  void step(unsigned ms, float x=0, float y=0, bool fire=false) {
    f.nowMs += ms;
    f.deltaMs = ms;
    f.gravityX = x;
    f.gravityY = y;
    f.tapReleased = f.released = fire;
    s.dirty = false;
    game.update(f,s);
  }

  void resume() {
    const Screen before = s;
    f.redraw = true;
    s.clear();
    step(0);
    f.redraw = false;
    assert(!memcmp(before.pixels,s.pixels,sizeof s.pixels));
  }

  bool lit(int x, int y) const { return (s.pixels[y/8*128+x]>>(y%8))&1; }

  bool header(const char* title) const {
    Screen expected;
    pixel::fill(expected,10,2,108,21);
    pixel::center(expected,6,title,2,false);
    return !memcmp(s.pixels,expected.pixels,2*128);
  }

  void capture() const { fwrite(s.pixels,1,sizeof s.pixels,stdout); }
};

static keychain::Cue last;
static void galleryEffects() {
  using keychain::Cue;
  Device<Hunter> d;
  d.f.audio = [](Cue cue) { last=cue; };
  constexpr float gx=-1.f/125, gy=-29.f/125;
  d.step(1550,gx,gy);
  d.step(200,gx,gy);
  d.step(0,gx,gy,true);
  assert(last==Cue::Blast && !d.lit(63,43)); // First ring has broken open.
  d.step(120,1,1);
  assert(last==Cue::Blast);
  d.step(40,1,1);
  assert(last==Cue::Hit && d.lit(63,52));   // A shard has left the old ring.
  d.resume();
  d.step(320,1,1);
  assert(!d.lit(63,52));
  d.step(20,1,1,true);
  assert(last==Cue::Blast);                 // Misses also get the full blast.
  d.step(160,1,1);
  assert(last==Cue::Blast);

  // Watch just the sky, water or stars, clear of the target and HUD.
  Device<Hunter> scenery;
  for (int scene=0;scene<3;++scene) {
    const int row=scene==1 ? 112 : 16;
    const Screen first=scenery.s;
    scenery.step(400);
    assert(memcmp(first.pixels+row*16,scenery.s.pixels+row*16,256));
    if (scene<2) scenery.step(19600);
  }
}

// Keep one reticle out of the way to observe the center of each target at
// half life. Guide a second player to the observed position before firing.
static void bullseyes() {
  Device<Hunter> spotter, player;
  constexpr int count[] = {8,10,14}, life[] = {3500,3000,2400};
  int previous = 0;
  for (int stage=0; stage<3; ++stage) {
    for (int i=0; i<count[stage]; ++i) {
      const int now = stage*20000+i*(20000-life[stage])/(count[stage]-1)+life[stage]/2;
      spotter.step(now-previous,1,1);
      int cx = 0, cy = 0;
      for (int y=25; y<=106; ++y)
        for (int x=12; x<=115; ++x) {
          if (!spotter.lit(x,y)) continue;
          bool match = true;
          for (int j=-8; j<=8; ++j) {
            const bool white = abs(j)>=7 || abs(j)<=3;
            if (spotter.lit(x+j,y)!=white || spotter.lit(x,y+j)!=white) match=false;
          }
          if (match) { assert(!cx); cx=x; cy=y; }
        }
      assert(cx);
      const float gx = (cx-64)/125.0f, gy = (cy-70)/125.0f;
      player.step(now-previous-200,gx,gy);
      for (int frame=0;frame<5;++frame) player.step(40,gx,gy);
      player.resume();
      player.step(0,gx,gy,true);
      assert(!player.game.takeScore().value);
      previous = now;
    }
  }
  player.step(60000-previous);
  assert(player.header("TIME UP!"));
  assert(player.game.takeScore().value==1280);
  player.resume();
  assert(!player.game.takeScore().value);
  player.step(40,0,0,true);
  assert(!player.header("TIME UP!"));
  player.step(60000);
  assert(player.header("TIME UP!"));
  assert(!player.game.takeScore().value);
}

static void accuracy() {
  // At half life the first target passes through these positions. Test
  // actual shots one pixel apart, out to the rim and just beyond it.
  const int x[]={63,35,36}, y[]={41,67,36};
  const int half[]={1750,1500,1200};
  for (int stage=0;stage<3;++stage) {
    const int when=stage*20000+half[stage];
    for (int offset=0;offset<=9;++offset) {
      Device<Hunter> d;
      const float gx=(x[stage]+offset-64)/125.f,gy=(y[stage]-70)/125.f;
      d.step(when-160,gx,gy);
      for (int k=0;k<4;++k) d.step(40,gx,gy);
      d.step(0,gx,gy,true);
      d.step(60000-when);
      assert(d.game.takeScore().value==unsigned(offset>8 ? 0 : 40-4*offset));
    }

    // Opposite tilts at the same instant. Reticles and targets are well
    // above the landscape in these lower pages.
    Device<Hunter> left,right;
    left.step(when,-.4f,-.3f);
    right.step(when,.4f,-.3f);
    int changed=0;
    for (int i=12*128;i<16*128;++i)
      changed+=left.s.pixels[i]!=right.s.pixels[i];
    assert(changed>=32);
  }
}

static void damage() {
  using keychain::Cue;
  Device<Orbit> d;
  last=Cue::Shoot;
  d.f.audio=[](Cue cue){last=cue;};
  for (int n=0;n<800 && last!=Cue::Bump;++n) d.step(16);
  assert(last==Cue::Bump);
  d.resume();
  // One heart is gone, the playfield kicks, then the nose settles back.
  assert(d.lit(88,6) && d.lit(98,6) && !d.lit(108,6));
  assert(!d.lit(64,113) && d.lit(68,113));
  d.step(48);
  assert(d.lit(60,113));
  d.step(144);
  d.step(144);
  assert(d.lit(64,113));
  d.resume();
}

// Each clip starts at the beginning of one of the three rounds.
static void hunterPreview() {
  Device<Hunter> d;
  for (int stage=0; stage<3; ++stage) {
    const int x[] = {63,24,20}, y[] = {41,61,68};
    for (int frame=1; frame<=60; ++frame) {
      const float turn = (frame>37 ? 37 : frame)/37.0f;
      d.step(40,turn*(x[stage]-64)/125.0f,turn*(y[stage]-70)/125.0f,frame==44);
      d.capture();
    }
    if (stage!=2) d.step(17600);
  }
}

static void timing() {
  Device<Orbit> a,b;
  a.f.doubleTap = true;
  a.step(80,.36f,0,true);
  b.step(16,.36f,0,true);
  for (int i=0; i<4; ++i) b.step(16,.36f);
  assert(!memcmp(a.s.pixels,b.s.pixels,sizeof a.s.pixels));
  assert(a.lit(64,95) && a.lit(89,113));  // Moving ship left a laser in flight.
  a.resume();
  for (int i=0; i<900; ++i) a.step(32);
  assert(a.header("GAME OVER") || a.header("BREACH!"));
  a.resume();
  a.step(48,0,0,true);
  assert(!a.header("GAME OVER") && !a.header("BREACH!"));
}

static void orbit(bool preview) {
  Device<Orbit> d;
  int recorded = 0;
  for (int wave=1; wave<=8; ++wave) {
    for (int i=0; i<700; ++i) {
      const float g = (abs((i+20)%80-40)-20)*.019f;
      d.step(40,g,0,i%4==2);
      if (preview) {
        d.capture();
        if (++recorded==160) return;
      }
      if (d.header("ALL CLEAR") || d.header("VICTORY!")) break;
      if (d.header("GAME OVER") || d.header("BREACH!")) {
        fprintf(stderr,"Lost on wave %d frame %d\n",wave,i);
        abort();
      }
    }
    d.resume();
    if (wave!=8) {
      assert(d.header("ALL CLEAR") && !d.game.takeScore().value);
      if (preview) {
        for (int i=0; i<24; ++i) {
          d.capture();
          if (++recorded==160) return;
        }
      }
      d.step(40,0,0,true);
    }
  }
  assert(d.header("VICTORY!"));
  assert(d.game.takeScore().value>=1200);
  d.step(1000);
  assert(!d.game.takeScore().value);
}

int main(int argc,char** argv) {
  if (argc==2 && !strcmp(argv[1],"--hunter")) hunterPreview();
  else if (argc==2 && !strcmp(argv[1],"--orbit")) orbit(true);
  else {
    galleryEffects();
    bullseyes();
    accuracy();
    damage();
    timing();
    orbit(false);
    puts("Hunter and Orbit passed");
  }
}
