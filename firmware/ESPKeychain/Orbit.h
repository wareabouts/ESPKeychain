#pragma once
#include "Pixel.h"
#include <stdio.h>

// Eight formations descend toward the dotted line. A diving scout is
// worth twice its usual score, but can ram the pilot on the way through.
// Start in update() at the bottom. Each tap can launch a laser. step()
// moves the ships and resolves hits. draw() turns the resulting positions
// into pixels once, even if several steps ran since the last display update.
class Orbit final : public keychain::Game {
  using Screen = keychain::Screen;
  struct Point { int x, y; };
  struct Shot { int x, y, dx; };  // Enemy projectiles in eighths of a pixel.
  enum class View { Title, Play, Clear, Result };
  static constexpr int waves = 8, fleetSize = 10, pilotY = 117, tickMs = 16;
  static constexpr int warning = 22;
  View view;
  int wave, lives, points, bonus, kills;
  int shipX, shield, tick, limit, cleared, debt, nextShot, nextDive;
  int diver, diveAge, diveX, diveY, intercept;
  Point lasers[10], blast;
  int sparks;
  Shot shots[5];
  bool repaint, won;

  static int clamp(int n, int a, int b) { return n < a ? a : n > b ? b : n; }
  static int mag(int n) { return n < 0 ? -n : n; }
  // Each enemy keeps its formation index for the whole wave. Bit i becomes
  // 1 when that enemy dies, so surviving ships never change columns.
  bool alive(int i) const { return !(cleared & (1<<i)); }
  int seconds() const { return ((limit-tick)*tickMs+999)/1000; }

  void launch() {
    view = View::Play;
    shield = tick = cleared = sparks = debt = 0;
    limit = (26-wave)*1000/tickMs;
    shipX = 64;
    nextShot = 77;
    nextDive = 165;
    diver = -1;
    for (auto& p : lasers) p = {};
    for (auto& p : shots) p = {};
  }

  // Drawing and collision checks both call this function with the same tick.
  // The entire formation fits in a clock and a few numbers for the diver.
  Point position(int i) const {
    if (i == diver && diveAge >= warning) {
      // Fix the destination once at launch so a quick sidestep always works.
      const int t = diveAge-warning;
      const int duration = 74-3*wave;
      return {diveX + (intercept-diveX)*t/duration,
              diveY + (pilotY-diveY)*t/duration};
    }
    // Fold a repeating ramp into a triangle wave, from -11 to +11 and back.
    // For ship 7, 7 % 5 gives column 2 and 7 / 5 gives the second row.
    // The rows sway in opposite directions while the clock lowers both.
    const int phase = tick*(3+wave)/8;
    const int sway = 11-mag((phase+11)%44-22);
    const int x = 24+20*(i%5)+(i<5 ? sway : -sway);
    const int y = 25+16*(i/5)+63*tick/limit;
    return {x,y};
  }

  void damage() {
    if (!shield) {
      --lives;
      shield = 95;
    }
  }

  int choose(int seed) const {
    for (int j=0; j<fleetSize; ++j) {
      // A stride of 3 visits every slot in a fleet of 10 before it repeats.
      // That lets a shot pick a different survivor if the first choice is gone.
      const int i = (seed+3*j)%fleetSize;
      if (alive(i) && i!=diver) return i;
    }
    return -1;
  }

  void attack() {
    if (tick >= nextDive && diver == -1) {
      diver = choose(tick*7+wave);
      diveAge = 0;
      nextDive = tick+265-13*wave;
    }
    if (diver >= 0) {
      if (diveAge == warning-1) {
        const Point p = position(diver);
        diveX = p.x;
        diveY = p.y;
        intercept = shipX;
      }
      ++diveAge;
      const Point p = position(diver);
      if (p.y >= pilotY-7 && mag(p.x-shipX)<=8) {
        damage();
        diver = -1;
      } else if (p.y > 134) {
        diver = -1;
      }
    }
    if (tick >= nextShot) {
      nextShot = tick+107-7*wave;
      int i = choose(tick/3+wave);
      if (i >= 0) {
        if (i < 5 && alive(i+5) && i+5 != diver) i += 5;
        const Point p = position(i);
        for (auto& shot : shots) {
          if (shot.y) continue;
          shot = {8*p.x,8*(p.y+5),clamp((shipX-p.x)/11,-4,4)};
          break;
        }
      }
    }
    for (auto& shot : shots) {
      if (!shot.y) continue;
      // A step of 4 here is half a pixel. Keep the fractions between ticks
      // and divide by 8 when comparing against the pilot's pixel position.
      shot.x += shot.dx;
      shot.y += 4+wave/2;
      if (mag(shot.y/8-pilotY)<=5 && mag(shot.x/8-shipX)<=5) {
        damage();
        shot.y = 0;
      }
      if (shot.y >= 130*8 || shot.x<0 || shot.x>127*8) shot.y=0;
    }
  }

  // The lasers live in ten reusable slots. They stay below the score strip
  // until they expire, so y == 0 can safely mean an empty slot.
  bool shoot() {
    for (auto& p : lasers) {
      if (!p.y) {
        p = {shipX,pilotY-7};
        return true;
      }
    }
    return false;
  }

  void advanceLasers() {
    for (auto& p : lasers) {
      if (!p.y) continue;
      p.y -= 3;
      if (p.y < 16) {
        p.y = 0;
        continue;
      }
      for (int i=fleetSize-1; i>=0; --i) {
        if (!alive(i)) continue;
        const Point target = position(i);
        // Test a small square around the enemy center. A laser can score
        // once, so consume it and stop checking ships at the first hit.
        if (mag(p.y-target.y)>5 || mag(p.x-target.x)>5) continue;
        p.y = 0;
        ++kills;
        points += (i<5 ? 20 : 10)*(i==diver && diveAge>=warning ? 2 : 1);
        if (i==diver) diver = -1;
        cleared |= 1 << i;
        blast = target;
        sparks = 11;
        break;
      }
    }
  }

  void finish(bool victory) {
    view = View::Result;
    won = victory;
    if (points) reportScore(points);
  }

  void step(int aim) {
    // Let the final hit finish shaking the playfield before the result card.
    if (!lives) {
      if (--shield<=78) finish(false);
      return;
    }
    ++tick;
    if (shield) --shield;
    if (sparks) --sparks;
    // Tilt picks a destination. Approach it by up to five pixels per tick
    // so a sudden tilt still sends the pilot through the intervening space.
    shipX += clamp(aim-shipX,-5,5);
    attack();
    advanceLasers();
    if (!lives) return;
    // For ten ships, this builds a mask with all ten low bits set.
    // Checking it before the timeout lets a last-tick hit win the wave.
    if (cleared == (1<<fleetSize)-1) {
      bonus = seconds()*10;
      points += bonus;
      if (wave==waves) return finish(true);
      view = View::Clear;
    } else if (tick>=limit) finish(false);
  }

  // Rows run top to bottom. Center pixel in bit 5.
  // Read the low eleven bits from left to right. For example, 0x020
  // lights one pixel in the middle and 0x7ff lights the full row.
  static void sprite(Screen& s, int x, int y, const uint16_t* rows, int height) {
    for (int j=0; j<height; ++j)
      for (int i=0; i<11; ++i)
        if (rows[j] & (1u<<i)) s.plot(x+i-5,y+j-height/2);
  }
  static void pilot(Screen& s, int x, int y, bool flame) {
    static constexpr uint16_t craft[] = {
      0x020,0x020,0x070,0x070,0x1dc,0x3de,0x7ff,0x38e,0x102
    };
    sprite(s,x,y,craft,9);
    for (int i=-3; i<=3; i+=6) pixel::fill(s,x+i,y+5,1,flame ? 3 : 1);
  }
  static void enemy(Screen& s, Point p, bool sentry, bool flap) {
    static constexpr uint16_t eye[] = {
      0x1fc,0x306,0x7ff,0x623,0x3fe,0x104,0x18c
    };
    static constexpr uint16_t moth[] = {
      0x202,0x124,0x3fe,0x6db,0x1fc,0x070,0x020
    };
    sprite(s,p.x,p.y,sentry ? eye : moth,7);
    const int y = p.y+(flap ? 2 : -3);
    s.plot(p.x-5,y);
    s.plot(p.x+5,y);
  }

  static void stars(Screen& s) {
    for (int i=0; i<41; ++i) s.plot((i*103+1)%127,16+((i+3)*i*7+9)%111);
  }

  void card(Screen& s) const {
    using namespace pixel;
    const bool title = view==View::Title, clear = view==View::Clear;
    char label[24];
    fill(s,10,2,108,21);
    center(s,6,title ? "ORBIT" : clear ? "ALL CLEAR" : won ? "VICTORY!" :
           !lives ? "GAME OVER" : "BREACH!",2,false);
    if (title) {
      enemy(s,{36,37},false,true);
      enemy(s,{64,33},true,false);
      enemy(s,{92,37},false,true);
      pilot(s,64,54,true);
      for (int x=17; x<=111; x+=15) {
        s.plot(x,45);
        s.plot(x+2,60);
      }
      pixel::text(s,9,69,"TILT LEFT OR RIGHT");
      pixel::text(s,9,81,"TAP TO FIRE");
      pixel::text(s,9,93,"STOP ALL 8 WAVES");
    } else {
      snprintf(label,sizeof label,"%d PTS",points);
      center(s,32,label,2);
      snprintf(label,sizeof label,"WAVE %d / %d",wave,waves);
      center(s,56,label);
      snprintf(label,sizeof label,"%d SHIPS DOWN",kills);
      center(s,70,label);
      if (clear || won) snprintf(label,sizeof label,"TIME BONUS +%d",bonus);
      center(s,84,clear || won ? label : !lives ? "DODGE AND FIRE" : "BEAT THE CLOCK");
    }
    fill(s,16,108,96,15);
    center(s,112,title ? "TAP TO PLAY" : clear ? "TAP NEXT WAVE" : "TAP TO RETRY",1,false);
  }

  void impact(Screen& s) const {
    // Kick the whole playfield sideways, then let a few rows tear as the
    // shake settles. The score, timer and remaining lives stay readable.
    static constexpr int kick[]={4,4,-4,-4,3,3,-2,-2,2,2,-1,-1,0,0,0,0,0};
    const int age=95-shield;
    if (age>=17) return;
    // Each byte stores eight pixels stacked vertically. Shifting 128
    // bytes sideways moves a whole strip. Start below the top 16 pixels
    // and use memmove because the source and destination overlap.
    for (int page=2;page<16;++page) {
      int dx=kick[age];
      if ((page+age*3)%5==0) dx+=(page&1 ? -1 : 1)*(9-age/2);
      uint8_t* row=s.pixels+page*128;
      if (dx>0) {
        memmove(row+dx,row,128-dx);
        memset(row,0,dx);
      } else if (dx<0) {
        memmove(row,row-dx,128+dx);
        memset(row+128+dx,0,-dx);
      }
    }
    for (int side=-1;side<=1;side+=2) {
      const int x=shipX+side*(6+age);
      pixel::fill(s,x-2,pilotY-age,5,2);
      s.plot(x,pilotY+age/2);
      s.plot(shipX+side*age/2,pilotY-age-6);
    }
  }

  void draw(Screen& s) const {
    using namespace pixel;
    s.clear();
    if (view != View::Play) return card(s);
    stars(s);
    fill(s,12,0,19,11);
    char label[24];
    snprintf(label,sizeof label,"W%d",wave);
    text(s,16,2,label,1,false);
    snprintf(label,sizeof label,"%04d",points);
    text(s,35,2,label);
    snprintf(label,sizeof label,"%02dS",seconds());
    if (seconds()<=5) fill(s,61,0,21,11);
    text(s,63,2,label,1,seconds()>5);
    static constexpr uint16_t heart[] = {0x0d8,0x1fc,0x1fc,0x0f8,0x070,0x020};
    for (int i=0; i<lives; ++i) sprite(s,88+10*i,5,heart,6);
    fill(s,0,13,128,1);
    for (int x=2; x<128; x+=5) s.plot(x,105);
    for (int i=0; i<fleetSize; ++i) {
      if (!alive(i)) continue;
      const Point p = position(i);
      enemy(s,p,i<5,(tick/15)%2);
      if (diver==i && diveAge<warning) text(s,p.x-2,p.y-11,"!");
    }
    for (const auto& p : lasers)
      if (p.y) fill(s,p.x,p.y-2,1,5);
    for (const auto& p : shots) {
      if (!p.y) continue;
      fill(s,p.x/8-1,p.y/8,3,2);
      s.plot(p.x/8,p.y/8+2);
    }
    if (sparks) {
      const int r = 13-sparks;
      for (int d=-1; d<=1; d+=2) {
        s.plot(blast.x+r*d,blast.y);
        s.plot(blast.x,blast.y+r*d);
        s.plot(blast.x+r*d*2/3,blast.y-r*2/3);
        s.plot(blast.x+r*d*2/3,blast.y+r*2/3);
      }
    }
    if (lives || shield>90) pilot(s,shipX,pilotY,!shield && (tick/5)%2);
    if (shield) impact(s);
  }

 public:
  keychain::Song soundtrack() const override {
    return view==View::Play ? keychain::Song::Starfield : keychain::Song::Silent;
  }
  const char* name() const override { return "Orbit"; }
  void begin() override {
    view = View::Title;
    wave = 1;
    lives = 3;
    points = kills = bonus = 0;
    won = false;
    repaint = true;
  }

  void update(const keychain::Frame& f, Screen& s) override {
    if (view != View::Play) {
      if (f.tapReleased) {
        if (view==View::Clear) ++wave;
        else begin();
        launch();
        repaint = true;
      }
      if (f.redraw || repaint) draw(s);
      repaint = false;
      return;
    }
    // Fire on each short release, even if the next tap follows immediately.
    const bool fired = lives && f.tapReleased && shoot();
    const int priorLives = lives, priorKills = kills;
    const int aim = clamp(64+int(f.gravityX*132),9,118);
    // Save leftover milliseconds in debt. For example, 35 ms buys two
    // 16 ms steps and leaves 3 ms for next time. Cap each incoming delay
    // so a stall cannot make us replay a long stretch in a single update.
    debt += int(f.deltaMs < 160 ? f.deltaMs : 160);
    if (debt<tickMs && !f.redraw && !f.tapReleased) return;
    while (debt >= tickMs && view==View::Play) {
      debt -= tickMs;
      step(aim);
    }
    // The piezo plays one cue at a time. Compare totals with the start
    // of this frame and let the most important event take priority.
    if (view==View::Result || view==View::Clear)
      f.play(view==View::Clear || won ? keychain::Cue::Finish : keychain::Cue::Fall);
    else if (lives < priorLives) f.play(keychain::Cue::Bump);
    else if (kills > priorKills) f.play(keychain::Cue::Hit);
    else if (fired) f.play(keychain::Cue::Shoot);
    draw(s);
  }
};
