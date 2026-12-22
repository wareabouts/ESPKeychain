#pragma once
#include "Pixel.h"
#include <stdio.h>
#include <math.h>

// A one-minute shooting gallery. The same 32 flights repeat on each run,
// so comparisons between players use identical targets and time limits.
// This game mixes two spaces. target() and fire() work in display pixels.
// Only the scenery goes through Camera::project(), so a distant ridge
// can slide behind a target without moving its hit area.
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
  static constexpr int burstMs = 480;
  int bonus, recoil, burst;
  bool repaint;

  static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

  // Quarter-cycle in pixels. Interpolate to keep diagonal motion smooth.
  static int arc(int angle) {
    static constexpr int quarter[] = {0, 3, 6, 9, 11, 13, 15, 16, 16};
    // One full turn takes 256 counts. Mirror the first quarter with bit 6,
    // then flip the sign for the second half with bit 7. Between samples,
    // the low three bits tell us how far to blend toward the next value.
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
    // Space the starts evenly from zero to the last legal launch time.
    // A negative age means this flight is still waiting. Once hit, its bit
    // in cleared keeps it out of both the drawing and the scoring loops.
    const int age = elapsed - index*(stageMs-scene.lifeMs)/(scene.targets-1);
    if (age < 0 || age >= scene.lifeMs || (cleared & (1u << index))) return 0;
    // Map every lifetime onto 0..255. The same motion formulas now work
    // for any stage duration. The low bit of the index alternates lanes.
    const int t = age*256/scene.lifeMs;
    const int lane = index & 1;
    if (stage == 0) {
      p.x = lane ? 113-98*t/256 : 14+98*t/256;
      // At t = 128 the product peaks at 16384. Subtracting 20 pixels
      // at that point lifts the target because screen Y increases downward.
      p.y = 61+lane*43 - 20*t*(256-t)/16384 - (index*5)%12;
    } else if (stage == 1) {
      p.x = 35+lane*57+arc(t+index*40);
      p.y = 105-76*t/256;
    } else {
      // A quarter-turn offset makes X and Y trace an ellipse. Doubling
      // the vertical swing makes the orbit twice as tall as it is wide.
      const int a = t+index*53;
      p.x = 36+lane*55+arc(a);
      p.y = 68+2*arc(a+64);
    }
    return 11-t*11/256;  // Remaining lifetime as the bar under the target.
  }

  void fire() {
    ++shots;
    recoil = 120;
    for (int i=0; i<stages[stage].targets; ++i) {
      Point p;
      if (!target(i,p)) continue;
      const int dx = aim.x-p.x, dy = aim.y-p.y;
      // Compare squared distances so a miss needs no square root.
      // An 8-pixel radius gives 64 here, and a 3-pixel bullseye gives 9.
      const int r2 = dx*dx + dy*dy;
      if (r2 > 64) continue;
      ++hits;
      cleared |= 1u << i;
      // Four points off per pixel from the center in every scene.
      // sqrt(16 * r2) gives four times the distance. A hit 3 pixels
      // right and 4 down is 5 pixels off center, worth 40 - 20 = 20.
      bonus = 40-int(sqrtf(float(16*r2))+.5f);
      if (r2 <= 9) ++centers;
      points += bonus;
      burst = burstMs;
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

  // Break each ring into a dozen fragments. Give the pieces different
  // speeds, a little lift up front and a common downward acceleration.
  void fragments(Screen& s) const {
    const int age = burstMs-burst;
    if (age < 60) {
      disk(s,pop.x,pop.y,10,false);
      disk(s,pop.x,pop.y,8,true);
      disk(s,pop.x,pop.y,4+age/15,false);
    }
    for (int k=0;k<12;++k) {
      if (age > 300+((k*7)%12)*16) continue;
      // Recreate each fragment from its index and time since the hit.
      // The vertical term is negative at 120 ms and zero at 240 ms,
      // so the pieces rise and fall without storing twelve velocities.
      const int angle = k*256/12;
      const int radius = 7+age*(23+(k*13)%29)/1000;
      const int x = pop.x+arc(angle+64)*radius/16;
      const int y = pop.y+arc(angle)*radius/16+age*(age-240)/7200;
      if (y<17) continue;
      pixel::fill(s,x-1,y-1,4,4,false);
      s.plot(x,y);
      if (age < 280) s.plot(x+(k&1),y+1);
      if (age < 140) s.plot(x+1,y);
    }
  }

  // A translated pinhole camera. Every landmark, from the trail below
  // the player to the distant sun, shares the same eye and focal length.
  struct Camera {
    Point aim;
    Point project(int x,int y,int z) const {
      // Depth z is positive. The 96 scales the image and 38 is eye
      // height. Subtract aim offsets before dividing by depth to get
      // parallax. A point twice as far away shifts half as many pixels.
      return {64+(96*x-44*(aim.x-64))/z,66+(96*(38-y)-26*(aim.y-70))/z};
    }
  };

  // Bresenham's line algorithm joins two projected points. Each step
  // uses the accumulated error to move in X, Y or both, keeping even
  // steep edges continuous with only integer arithmetic.
  static void edge(Screen& s,Point a,Point b) {
    const int dx=a.x>b.x ? a.x-b.x : b.x-a.x;
    const int dy=a.y>b.y ? a.y-b.y : b.y-a.y;
    int error=dx-dy;
    while (true) {
      s.plot(a.x,a.y);
      if (a.x==b.x && a.y==b.y) break;
      const int d=2*error;
      if (d>-dy) { error-=dy; a.x+=a.x<b.x ? 1 : -1; }
      if (d< dx) { error+=dx; a.y+=a.y<b.y ? 1 : -1; }
    }
  }

  static void ridge(Screen& s,Camera cam,int frame) {
    const Point sun=cam.project(300,300,800);
    disk(s,sun.x,sun.y,11,true);
    for (int j=1; j<12; j+=3) pixel::fill(s,sun.x-11,sun.y+j,23,1,false);
    for (int bird=0; bird<3; ++bird) {
      const Point p=cam.project(5*((frame+59)%160-100-bird*10),234+arc(frame*3+bird*20)-bird*16,470);
      const int wing=arc(frame*24+bird*64)/8;
      s.plot(p.x,p.y);
      for (int side=-1;side<=1;side+=2) {
        s.plot(p.x+side,p.y+wing/2);
        s.plot(p.x+2*side,p.y+wing);
      }
    }
    // A folded ridge, a winding path and two rows of pines at different depths.
    Point prev=cam.project(-250,0,280);
    for (int i=0;i<6;++i) {
      const Point snow=cam.project(i*84-210,50+(i*23)%41,280+(i%3)*35);
      const Point foot=cam.project(i*84-166,0,280);
      edge(s,prev,snow);
      edge(s,snow,foot);
      for (int j=1;j<=4;++j) edge(s,{snow.x-j,snow.y+2*j},{snow.x+j,snow.y+2*j});
      prev=foot;
    }
    for (int side=-1;side<=1;side+=2) {
      prev=cam.project(8*side,0,280);
      for (int z=272;z>=40;z-=8) {
        const Point next=cam.project(8*side+arc(z*2)/2,0,z);
        edge(s,prev,next);
        prev=next;
      }
      for (int i=0;i<5;++i) {
        const int z=206-i*34+(side>0 ? 16 : 0);
        const int x=side*(28+(i*16)%37);
        const Point base=cam.project(x,0,z), tip=cam.project(x,26,z);
        const int h=base.y-tip.y;
        for (int j=0;j<h-2;++j) {
          const int w=(j-j/(h/3)*2)/3;
          pixel::fill(s,tip.x-w,tip.y+j,2*w+1,1);
        }
        pixel::fill(s,base.x,base.y-2,1,3);
      }
    }
  }

  static void tide(Screen& s,Camera cam,int frame) {
    // Successive rows of waves move towards the camera.
    for (int row=0;row<10;++row) {
      const int z=256-row*22-frame%22;
      for (int col=-7; col<=7; ++col) {
        const int x=col*24+arc(frame*4+row*103)/3;
        Point p=cam.project(x,arc(frame*8+col*40+z)/5,z);
        if (p.y>128 || p.x<-30 || p.x>128) continue;
        pixel::fill(s,p.x,p.y,960/z,1);
      }
    }
    const Point base=cam.project(-70,0,160), light=cam.project(-70,52,160);
    for (int y=light.y+5;y<=base.y;++y) {
      const int w=3+(y-light.y)/10;
      pixel::fill(s,base.x-w,y,2*w+1,1);
      if (((y-light.y)/6)%2==0) pixel::fill(s,base.x-w+1,y,2*w-1,1,false);
    }
    pixel::fill(s,base.x-6,light.y+3,13,2);
    pixel::fill(s,base.x-3,light.y-3,7,6);
    pixel::fill(s,base.x-2,light.y-2,5,5,false);
    for (int i=0;i<5;++i) pixel::fill(s,base.x-4+i,light.y-3-i,9-2*i,1);
    const int sweep=frame*4;
    for (int side=-1;side<=1;side+=2)
      edge(s,light,cam.project(-70+arc(sweep)*5,52+side*7,160+arc(sweep+64)*3));
    // Pier pilings and receding rails in the foreground.
    for (int x=22;x<=46;x+=24) {
      for (int z=118;z>=58;z-=20) {
        const Point cap=cam.project(x,11,z), foot=cam.project(x,0,z);
        pixel::fill(s,cap.x-120/z,cap.y,1+240/z,foot.y-cap.y+1);
        if (z!=118) edge(s,cap,cam.project(x,11,z+20));
      }
    }
  }

  static void moon(Screen& s,Camera cam,int frame) {
    for (int i=0;i<34;++i) {
      const Point p=cam.project((i*307)%1270-635,16+i*i*3%480,970);
      s.plot(p.x,p.y);
      if ((frame+i*13)%47 < 3) {
        pixel::fill(s,p.x-1,p.y,3,1);
        pixel::fill(s,p.x,p.y-1,1,3);
      }
    }
    const int meteor=(frame+3)%57;
    if (meteor<36) {
      const int x=127-meteor*4, y=18+meteor;
      pixel::fill(s,x,y,2,2);
      for (int i=2; i<12; i+=3) s.plot(x+i,y-i/4);
    }
    const Point planet=cam.project(-132,215,610);
    disk(s,planet.x,planet.y,9,true);
    for (int i=-17; i<=17; ++i) {
      pixel::dot(s,planet.x+i,planet.y-i/3,false);
      s.plot(planet.x+i,planet.y+1-i/3);
    }
    const Point horizon=cam.project(0,0,295);
    for (int i=0;i<128;++i) s.plot(i,horizon.y+(i-horizon.x)*(i-horizon.x)/480);
    // Circular craters become ellipses as they recede into the distance.
    static constexpr int craters[][3]={{-55,197,18},{76,164,22},{6,124,11},{-30,89,16},{35,61,16}};
    for (auto& c:craters) {
      Point prev=cam.project(c[0]+c[2],0,c[1]);
      for (int a=16;a<=256;a+=16) {
        const Point p=cam.project(c[0]+c[2]*arc(a+64)/16,0,c[1]+c[2]*arc(a)/16);
        edge(s,prev,p);
        if (a<=128) edge(s,{prev.x,prev.y+1},{p.x,p.y+1});
        prev=p;
      }
    }
  }

  void landscape(Screen& s) const {
    const Camera camera{aim};
    // The background animation advances every 80 ms. We still project
    // with the latest aim on every draw so the camera feels responsive.
    const int frame=elapsed/80;
    if (!stage) ridge(s,camera,frame);
    else if (stage==1) tide(s,camera,frame);
    else moon(s,camera,frame);
  }

  void card(Screen& s) const {
    using namespace pixel;
    const bool title = view == View::Title;
    fill(s,10,2,108,21);
    center(s,6,title ? "HUNTER" : "TIME UP!",2,false);
    if (title) {
      landscape(s);
      fill(s,0,57,128,48,false);
      bullseye(s,{60,42});
      sight(s,{64,40});
      pixel::text(s,11,61,"TILT TO AIM");
      pixel::text(s,11,73,"TAP TO FIRE");
      pixel::text(s,11,85,"CENTER 40 / RIM 8");
      pixel::text(s,11,95,"3 ROUNDS X 20S");
    } else {
      char label[24];
      snprintf(label,sizeof label,"%d PTS",points);
      center(s,32,label,2);
      snprintf(label,sizeof label,"HITS  %2d / 32",hits);
      pixel::text(s,11,56,label);
      snprintf(label,sizeof label,"BULLSEYES  %2d",centers);
      pixel::text(s,11,70,label);
      snprintf(label,sizeof label,"SHOTS  %u",unsigned(shots));
      pixel::text(s,11,84,label);
    }
    fill(s,16,106,96,15,false);
    fill(s,18,108,92,11);
    center(s,110,title ? "TAP TO PLAY" : "TAP TO RETRY",1,false);
  }

  void draw(Screen& s) const {
    using namespace pixel;
    s.clear();
    if (view != View::Range) return card(s);
    landscape(s);
    fill(s,0,0,128,15,false);
    if (burst) fragments(s);
    const Stage& scene = stages[stage];
    fill(s,10,0,48,11);
    text(s,13,2,scene.title,1,false);
    char label[24];
    snprintf(label,sizeof label,"%04d",points);
    text(s,64,2,label);
    const int time = (stageMs-elapsed+999)/1000;
    snprintf(label,sizeof label,"%02dS",time);
    if (time <= 5) fill(s,94,0,24,11);
    text(s,97,2,label,1,time>5);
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
    sight(s,aim,recoil>0);
    if (burst && burstMs-burst >= 80) {
      const int rise = (burstMs-burst)/42;
      const int x = clamp(pop.x-10,0,107), y = pop.y<44 ? pop.y+8+rise : pop.y-17-rise;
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
    stage = elapsed = hits = centers = points = recoil = burst = bonus = 0;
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
      fire();
      f.play(keychain::Cue::Blast);
    }
    // Batch short intervals until a new frame is due. Use the actual
    // elapsed time to evaluate the paths directly. A release or a menu
    // return can request an immediate picture between those frames.
    debt += f.deltaMs;
    if (debt < 16 && !f.tapReleased && !f.redraw) return;
    const int dt = int(debt < 60000u ? debt : 60000u);
    debt = 0;
    elapsed += dt;
    if (!f.tapReleased) {
      recoil = recoil > dt ? recoil-dt : 0;
      const int previousBurst = burst;
      burst = burst > dt ? burst-dt : 0;
      // One piezo voice. Let the blast finish before the impact response.
      if (!recoil && previousBurst > burstMs-135 && burst <= burstMs-135 && burst)
        f.play(keychain::Cue::Hit);
    }
    while (elapsed >= stageMs) {
      elapsed -= stageMs;
      cleared = 0;
      recoil = burst = 0;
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
      // Move a fraction dt / (24 + dt) of the remaining distance.
      // At 24 ms that is half the gap. The signed adjustment rounds
      // toward the goal so even a one-pixel gap closes.
      return from+(delta*dt+(delta<0 ? -24 : 24))/(24+dt);
    };
    aim.x = follow(aim.x, clamp(int(64.5f+f.gravityX*125),10,117));
    aim.y = follow(aim.y, clamp(int(70.5f+f.gravityY*125),25,117));
    draw(s);
  }
};
