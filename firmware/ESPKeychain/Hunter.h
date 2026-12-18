#pragma once
#include "Pixel.h"
#include <stdio.h>

// A one-minute shooting gallery. The same 32 flights repeat on each run,
// so comparisons between players use identical targets and time limits.
class Hunter final : public keychain::Game {
  using Screen = keychain::Screen;
  struct Point { int x, y; };
  struct Stage { const char* title; int targets, lifeMs; };
  static constexpr Stage stages[] = {
    {"1 RIDGE", 8, 3500}, {"2 TIDE", 10, 3000}, {"3 MOON", 14, 2400}
  };
  static constexpr int stageMs = 20000;
  enum class View { Title, Range, Result };
  View view;
  int stage, elapsed, hits, centers, points;
  uint32_t shots, debt;
  unsigned cleared;
  Point aim, pop;
  int bonus, flash;
  bool repaint;

  static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

  // Quarter-cycle in pixels. Interpolate to keep diagonal motion smooth.
  static int arc(int angle) {
    static constexpr int quarter[] = {0, 3, 6, 9, 11, 13, 15, 16, 16};
    int t = angle & 63;
    if (angle & 64) t = 64-t;
    const int n = t / 8;
    const int value = n == 8 ? 16 : quarter[n]+(quarter[n+1]-quarter[n])*(t%8)/8;
    return angle & 128 ? -value : value;
  }

  // Adjacent flights overlap briefly in opposite lanes. The last flight
  // gets its entire lifetime before the stage clock expires.
  int target(int index, Point& p) const {
    const Stage& scene = stages[stage];
    const int age = elapsed - index*(stageMs-scene.lifeMs)/(scene.targets-1);
    if (age < 0 || age >= scene.lifeMs || (cleared & (1u << index))) return 0;
    const int t = age*256/scene.lifeMs;
    const int lane = index & 1;
    if (stage == 0) {
      p.x = lane ? 113-98*t/256 : 14+98*t/256;
      p.y = 61+lane*43 - 20*t*(256-t)/16384 - (index*5)%12;
    } else if (stage == 1) {
      p.x = 35+lane*57+arc(t+index*40);
      p.y = 105-76*t/256;
    } else {
      const int a = t+index*53;
      p.x = 36+lane*55+arc(a);
      p.y = 68+2*arc(a+64);
    }
    return 11-t*11/256;  // Remaining lifetime as the bar under the target.
  }

  void fire() {
    ++shots;
    bonus = 0;
    flash = 120;
    for (int i=0; i<stages[stage].targets; ++i) {
      Point p;
      if (!target(i,p)) continue;
      const int dx = aim.x-p.x, dy = aim.y-p.y;
      const int r2 = dx*dx + dy*dy;
      if (r2 > 64) continue;
      ++hits;
      cleared |= 1u << i;
      bonus = 10*(stage+1);
      if (r2 <= 9) {
        ++centers;
        bonus += 10;
      }
      points += bonus;
      flash = 380;
      pop = p;
      return;
    }
  }

  static void disk(Screen& s, int x, int y, int radius, bool ink) {
    for (int j=-radius; j<=radius; ++j)
      for (int i=-radius; i<=radius; ++i)
        if (i*i+j*j <= radius*radius + radius/2) pixel::dot(s,x+i,y+j,ink);
  }

  static void bullseye(Screen& s, Point p) {
    disk(s,p.x,p.y,9,false);
    disk(s,p.x,p.y,8,true);
    disk(s,p.x,p.y,6,false);
    disk(s,p.x,p.y,3,true);
  }

  static void sight(Screen& s, Point p, bool recoil=false) {
    // A black halo keeps all four sight lines visible on bright scenery.
    const int inner = recoil ? 6 : 4;
    for (int d=-1; d<=1; d+=2) {
      const int x = p.x + (d<0 ? -10 : inner);
      const int y = p.y + (d<0 ? -10 : inner);
      pixel::fill(s,x-1,p.y-1,13-inner,3,false);
      pixel::fill(s,p.x-1,y-1,3,13-inner,false);
      pixel::fill(s,x,p.y,11-inner,1);
      pixel::fill(s,p.x,y,1,11-inner);
    }
    disk(s,p.x,p.y,2,false);
    s.plot(p.x,p.y);
  }

  static void landscape(Screen& s, int scene) {
    if (scene == 0) {
      disk(s,100,39,11,true);
      for (int j=40; j<51; j+=3) pixel::fill(s,89,j,23,1,false);
      for (int i=0; i<128; ++i) {
        const int h = 124 - (i%48>24 ? 48-i%48 : i%48)*3/4;
        s.plot(i,h);
        if (h < 112) pixel::fill(s,i,h,1,112-h-((i/3)&1));
        s.plot(i,121+arc(i*5)/3);
      }
    } else if (scene == 1) {
      for (int i=0; i<128; ++i) {
        s.plot(i,116+arc(i*8)/6);
        if (i%13 < 8) s.plot(i,123+arc(i*8+80)/6);
      }
      pixel::fill(s,17,95,5,20);
      pixel::fill(s,15,99,9,2);
      pixel::fill(s,16,93,7,2);
      pixel::fill(s,18,95,3,4,false);
      for (int i=0; i<4; ++i) pixel::fill(s,16+i,92-i,7-2*i,1);
      for (int i=0; i<10; ++i) {
        s.plot(24+i,96-i/4);
        s.plot(24+i,97+i/4);
      }
    } else {
      for (int i=0; i<38; ++i) s.plot((i*31)%127,18+(i*i*3)%95);
      disk(s,62,36,6,true);
      for (int i=-12; i<=12; ++i) {
        pixel::dot(s,62+i,36-i/3,false);
        s.plot(62+i,37-i/3);
      }
      for (int i=0; i<128; ++i) {
        const int y = 112+(i-64)*(i-64)/300;
        s.plot(i,y);
        if (i%3 == 0) s.plot(i, y+2+(i*7)%11);
      }
    }
  }

  void card(Screen& s) const {
    using namespace pixel;
    const bool title = view == View::Title;
    fill(s,2,2,124,21);
    center(s,6,title ? "HUNTER" : "TIME UP!",2,false);
    if (title) {
      landscape(s,0);
      bullseye(s,{60,42});
      sight(s,{64,40});
      center(s,61,"TILT TO AIM");
      center(s,73,"TAP TO FIRE");
      center(s,87,"3 ROUNDS X 20S");
    } else {
      char label[24];
      snprintf(label,sizeof label,"%d PTS",points);
      center(s,32,label,2);
      snprintf(label,sizeof label,"HITS  %2d / 32",hits);
      center(s,56,label);
      snprintf(label,sizeof label,"BULLSEYES  %2d",centers);
      center(s,70,label);
      snprintf(label,sizeof label,"SHOTS  %u",unsigned(shots));
      center(s,84,label);
    }
    fill(s,16,106,96,15,false);
    fill(s,18,108,92,11);
    center(s,110,title ? "TAP TO PLAY" : "TAP TO RETRY",1,false);
  }

  void draw(Screen& s) const {
    using namespace pixel;
    s.clear();
    if (view != View::Range) return card(s);
    landscape(s,stage);
    const Stage& scene = stages[stage];
    fill(s,0,0,48,11);
    text(s,3,2,scene.title,1,false);
    char label[24];
    snprintf(label,sizeof label,"%03d PTS",points);
    text(s,55,2,label);
    const int time = (stageMs-elapsed+999)/1000;
    snprintf(label,sizeof label,"%02dS",time);
    if (time <= 5) fill(s,104,0,24,11);
    text(s,107,2,label,1,time>5);
    fill(s,0,13,128-(elapsed*128/stageMs),1);
    for (int i=0; i<scene.targets; ++i) {
      Point p;
      const int bar = target(i,p);
      if (bar) {
        bullseye(s,p);
        fill(s,p.x-6,p.y+9,13,3,false);
        fill(s,p.x-5,p.y+10,bar,1);
      }
    }
    sight(s,aim,flash && (!bonus || flash > 260));
    if (flash && bonus) {
      const int x = clamp(pop.x-10,0,107), y = clamp(pop.y-10-(380-flash)/35,16,113);
      snprintf(label,sizeof label,"+%d",bonus);
      fill(s,x,y,21,11);
      text(s,x+2,y+2,label,1,false);
    }
  }

 public:
  const char* name() const override { return "Hunter"; }
  keychain::Song soundtrack() const override {
    return view==View::Range ? keychain::Song::Gallery : keychain::Song::Silent;
  }

  void begin() override {
    view = View::Title;
    stage = elapsed = hits = centers = points = flash = bonus = 0;
    shots = debt = cleared = 0;
    aim = {64,70};
    repaint = true;
  }

  void update(const keychain::Frame& f, Screen& s) override {
    if (view != View::Range) {
      if (f.tapReleased) {
        begin();
        view = View::Range;
      }
      if (repaint || f.redraw) draw(s);
      repaint = false;
      return;
    }

    // Fire at the last *visible* positions on release, before moving either
    // the target or the reticle. Single-tap confirmation would add 320 ms.
    if (f.tapReleased) {
      const int previous = hits;
      fire();
      f.play(previous == hits ? keychain::Cue::Shoot : keychain::Cue::Hit);
    }
    debt += f.deltaMs;
    if (debt < 16 && !f.tapReleased && !f.redraw) return;
    const int dt = int(debt < 60000u ? debt : 60000u);
    debt = 0;
    elapsed += dt;
    flash = flash > dt ? flash-dt : 0;
    while (elapsed >= stageMs) {
      elapsed -= stageMs;
      cleared = 0;
      flash = 0;
      if (++stage == 3) {
        view = View::Result;
        f.play(keychain::Cue::Finish);
        if (points) reportScore(points);
        return draw(s);
      }
    }
    // Light smoothing without a frame-rate-dependent lag or a sticky last pixel.
    auto follow = [dt](int from, int to) {
      const int delta = to-from;
      if (!dt || !delta) return from;
      return from+(delta*dt+(delta<0 ? -24 : 24))/(24+dt);
    };
    aim.x = follow(aim.x, clamp(64+int(f.gravityX*125),10,117));
    aim.y = follow(aim.y, clamp(70+int(f.gravityY*125),24,117));
    draw(s);
  }
};
