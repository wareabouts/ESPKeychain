#pragma once
#include "Pixel.h"
#include "Bezel.h"
#include <stdio.h>

// Roll to the checkered cup. Tap for finer control, double-tap to retry.
class Labyrinth final : public keychain::Game {
  using Screen = keychain::Screen;
  struct Point { uint8_t x, y; };
  struct Wall { uint8_t left, top, right, bottom; };
  struct Board {
    const char* name;
    Point start, goal;
    Wall walls[11];  // Ordered endpoints of each rail's centerline.
    Point holes[9];  // Unused entries have x == 0.
  };
  // A level is data shared by drawing and collision detection. For
  // RIBBON, the first rail runs from (1,50) to (89,50). To move it
  // down a pixel, change both 50s to 51. Unused slots default to zero.
  static constexpr Board boards[] = {
    {"RIBBON", {14,27}, {111,108},
     {{1,50,89,50}, {39,87,126,87}},
     {{52,40}, {77,77}, {61,98}}},
    {"SLALOM", {16,30}, {112,30},
     {{32,14,32,95}, {64,43,64,126}, {96,14,96,95}},
     {{11,70}, {30,117}, {56,72}, {74,23}, {74,84}, {104,102}, {115,57}}},
    {"FORKS", {15,69}, {112,69},
     {{32,43,32,96}, {32,69,54,69}, {95,43,95,96}, {73,69,95,69},
      {63,14,63,45}, {63,93,63,126}},
     {{37,33}, {56,52}, {86,40}, {119,51}, {15,97}, {46,119}, {71,88}, {87,112}, {110,103}}},
    {"SPIRAL", {14,107}, {64,83},
     {{27,39,27,126}, {27,39,100,39}, {100,39,100,99}, {53,99,100,99},
      {53,64,53,99}, {53,64,76,64}},
     {{18,77}, {60,22}, {118,59}, {74,117}, {35,78}, {84,47}}},
    {"WEAVE", {14,27}, {15,115},
     {{1,37,64,37}, {86,37,126,37}, {1,59,101,59}, {1,81,23,81},
      {45,81,126,81}, {1,103,82,103}, {104,103,126,103}},
     {{44,22}, {91,51}, {118,67}, {78,65}, {46,75}, {12,49}, {55,89}, {114,95}, {70,118}}},
    {"VAULT", {13,113}, {86,72},
     {{27,96,27,126}, {1,76,21,76}, {27,14,27,55}, {50,36,50,126}, {50,107,74,107},
      {74,57,74,107}, {74,57,98,57}, {98,57,98,85}, {74,36,126,36}},
     {{33,83}, {42,46}, {19,29}, {60,31}, {85,44}, {65,82}, {105,97}, {118,67}, {82,96}}},
    {"CRANK", {13,113}, {112,70},
     {{27,81,27,126}, {1,56,48,56}, {48,56,48,104}, {48,104,93,104},
      {77,40,77,82}, {77,40,99,40}, {77,82,126,82}, {48,14,48,35}, {15,34,48,34}},
     {{19,91}, {40,89}, {75,112}, {92,91}, {69,68}, {56,33}, {87,22}, {13,44}, {103,52}}},
    {"QUAD", {112,30}, {113,108},
     {{64,14,64,50}, {64,73,64,90}, {64,111,64,126}, {1,70,20,70}, {42,70,126,70},
      {29,14,29,44}, {94,42,94,70}, {30,97,30,126}, {93,70,93,98}},
     {{110,54}, {76,38}, {52,62}, {14,41}, {43,91}, {17,114}, {89,111}, {75,81}, {109,89}}},
    {"SNAKE", {13,24}, {112,115},
     {{1,36,99,36}, {29,58,126,58}, {1,80,99,80}, {29,102,126,102}, {28,36,28,44},
      {58,50,58,58}, {78,80,78,88}, {40,94,40,102}, {76,14,76,22}, {55,102,55,112}},
     {{45,28}, {84,49}, {10,53}, {40,66}, {91,72}, {54,88}, {118,92}, {80,118}, {35,118}}},
    {"ORBIT", {62,71}, {113,26},
     {{22,35,104,35}, {104,35,104,107}, {22,107,104,107}, {22,35,22,55}, {22,85,22,107},
      {44,55,82,55}, {44,86,82,86}, {44,55,44,86}, {82,55,82,61}, {82,81,82,86}},
     {{72,63}, {96,81}, {67,47}, {76,99}, {30,49}, {36,88}, {14,95}, {31,118}, {95,22}}},
    {"BOWTIE", {13,113}, {113,113},
     {{64,39,64,126}, {1,37,34,37}, {94,37,126,37}, {30,63,98,63},
      {1,87,34,87}, {94,87,126,87}, {34,87,34,103}, {94,87,94,103}, {54,107,74,107}},
     {{27,118}, {42,88}, {37,71}, {16,55}, {61,22}, {86,45}, {96,79}, {82,98}, {101,118}}},
    {"ELBOW", {13,25}, {52,51},
     {{1,38,66,38}, {66,38,66,84}, {66,84,103,84}, {103,84,103,107}, {91,61,126,61},
      {91,36,91,61}, {40,62,40,126}, {17,62,40,62}, {17,62,17,97}, {40,105,78,105}},
     {{35,22}, {74,34}, {83,54}, {94,69}, {118,93}, {94,107}, {65,97}, {48,84}, {18,110}}},
    {"HARP", {13,25}, {114,114},
     {{24,14,24,46}, {24,70,24,126}, {49,14,49,84}, {49,104,49,126},
      {76,14,76,25}, {76,49,76,126}, {101,14,101,73}, {101,97,101,126},
      {32,47,49,47}, {76,96,94,96}},
     {{15,40}, {38,75}, {32,102}, {57,88}, {67,65}, {57,27}, {93,50}, {84,76}, {118,100}}},
    {"RINGS", {30,53}, {98,86},
     {{20,37,20,104}, {20,37,56,37}, {56,37,56,104}, {20,104,29,104},
      {108,37,108,104}, {72,104,108,104}, {72,37,72,104}, {96,37,108,37},
      {56,70,72,70}, {38,37,38,63}, {90,79,90,104}},
     {{28,73}, {48,81}, {30,112}, {15,44}, {51,29}, {84,51}, {117,81}, {94,67}, {74,113}}},
    {"STEPS", {13,24}, {12,114},
     {{1,37,26,37}, {26,37,26,82}, {26,82,76,82}, {76,82,76,102}, {76,102,101,102},
      {51,14,51,57}, {51,57,101,57}, {101,57,101,78}, {101,78,126,78}, {51,104,51,126}},
     {{34,51}, {47,65}, {80,75}, {84,94}, {116,86}, {90,118}, {59,111}, {43,93}, {27,115}}},
    {"SUMMIT", {63,114}, {64,26},
     {{26,37,26,103}, {26,81,101,81}, {101,37,101,103}, {51,14,51,59}, {76,14,76,59},
      {51,102,51,126}, {76,102,76,126}, {1,48,10,48}, {115,48,126,48},
      {26,60,35,60}, {92,60,101,60}},
     {{57,95}, {42,113}, {12,69}, {36,29}, {88,43}, {115,78}, {68,59}, {59,41}, {88,105}}},
  };
  static constexpr unsigned levels = sizeof boards / sizeof boards[0];
  static_assert(levels < 100);

  // update() handles one phase at a time. A fall, for example, has its
  // own shrinking animation before Ready puts the ball back into play.
  // The launcher can still handle a long press during these animations.
  enum class Phase { Intro, Ready, Rolling, Falling, Clear, Complete };
  Phase phase;
  unsigned level, falls, elapsed, debt, attemptMs;
  unsigned clackDelay = 0;
  int rollDistance = 0;
  bool slow, redraw;
  Screen backdrop;  // Static geometry is only drawn on level changes.

  // Subpixels per pixel. One fixed 8 ms step travels at most one pixel.
  static constexpr int unit = 256;
  int x, y, vx, vy;
  static int pixelAt(int p) { return (p + unit/2) / unit; }
  static int mag(int n) { return n < 0 ? -n : n; }
  static int clamp(int n, int lo, int hi) { return n < lo ? lo : n > hi ? hi : n; }

  // Three pairs of opposite spots on a four-pixel sphere. Rotate each
  // diameter around the axis perpendicular to actual travel after collisions.
  // A midpoint update preserves length without trig or a square root.
  // Store one direction per pair. Its x and y locate a mark on the
  // projected ball and the sign of z tells ball() which end faces us.
  struct Diameter {
    float x, y, z;
    void rotate(int dx, int dy) {
      const float mid = (64*z - 8*(dx*x+dy*y)) / (64 + dx*dx + dy*dy);
      x += dx * mid * .25f;
      y += dy * mid * .25f;
      z = 2*mid - z;
    }
  } spot[3];

  void enter(Phase next) {
    phase = next;
    if (next == Phase::Rolling) attemptMs = 0;
    // Restart the animation clock and discard any unfinished physics
    // steps so motion from the previous phase cannot leak through.
    elapsed = debt = 0;
    redraw = true;
  }

  void place(Point p, Phase next) {
    x = p.x*unit;
    y = p.y*unit;
    vx = vy = 0;
    rollDistance = 0;
    spot[0] = {0,0,1};
    spot[1] = {.707107f,.707107f,0};
    spot[2] = {-.707107f,.707107f,0};
    enter(next);
  }

  int accelerate(int v, float g) const {
    // Dead zone near flat. In precision mode braking is stronger too.
    int force = clamp(int(g * 256), -256, 256);
    int push = mag(force) > 10 ? 1 + (mag(force)-10) * (slow ? 16 : 30) / 256 : 0;
    int drag = slow ? 56 : push ? 61 : 59;
    // Keep a fraction of the old speed, then add a push from tilt.
    // When you level the device, drag slows the ball over several steps.
    return v * drag / 64 + (force < 0 ? -push : push);
  }

  static void stop(int& p, int& v, int edge) {
    p = edge;
    v = mag(v) > 64 ? -v/5 : 0;
  }

  void collide(const Wall& wall) {
    // Closest point on the solid rail to the ball's center. Fast rejection
    // first, then flat sides. Only rounded corner hits require a square root.
    constexpr int radius = 4*unit + unit/2;
    const int cx = clamp(x, (wall.left-1)*unit, (wall.right+1)*unit);
    const int cy = clamp(y, (wall.top-1)*unit, (wall.bottom+1)*unit);
    const int dx = x-cx, dy = y-cy;
    if (mag(dx) >= radius || mag(dy) >= radius) return;
    if (!dy) return stop(x, vx, cx + (dx < 0 ? -radius : radius));
    if (!dx) return stop(y, vy, cy + (dy < 0 ? -radius : radius));
    // The closest point is a corner. Compare squared distances first.
    // For an overlap, build the integer distance one bit at a time.
    const int r2 = dx*dx + dy*dy;
    if (r2 >= radius*radius) return;
    int r = 0;
    for (int bit = 1024; bit; bit >>= 1)
      if ((r+bit)*(r+bit) <= r2) r += bit;
    // Move the center out along the line from the corner to the ball.
    // Two extra subpixels cover integer rounding at the contact.
    x = cx + dx*(radius+2)/r;
    y = cy + dy*(radius+2)/r;
    // Project velocity onto that same line. Remove motion into the
    // rail and give hard hits a small rebound. The velocity along
    // the rail survives, letting the ball slide around a corner.
    const int inward = -(vx*dx + vy*dy);
    if (inward <= 0) return;
    const int impulse = inward > 64*r ? inward + inward/5 : inward;
    vx += impulse*dx/r2;
    vy += impulse*dy/r2;
  }

  bool near(Point p, int distance) const {
    const int dx = x - p.x*unit, dy = y - p.y*unit;
    return mag(dx) <= distance && mag(dy) <= distance && dx*dx + dy*dy <= distance*distance;
  }

  void roll(float gx, float gy, bool& clack) {
    const int previousX = x, previousY = y;
    vx = accelerate(vx, gx);
    vy = accelerate(vy, gy);
    // Approximate the speed without a floating-point square root on the C6.
    const int a = mag(vx), b = mag(vy);
    const int speed = a > b ? a + 3*b/8 : b + 3*a/8;
    // Cap both components with the same scale factor so direction
    // is preserved. Even at full speed, check for collisions after
    // less than one pixel of travel.
    const int limit = slow ? 96 : 224;
    if (speed > limit) {
      vx = vx*limit/speed;
      vy = vy*limit/speed;
    }
    const int inboundX = vx, inboundY = vy;
    x += vx;
    y += vy;
    if (x < 6*unit || x > 121*unit) stop(x, vx, clamp(x, 6*unit, 121*unit));
    if (y < 19*unit || y > 121*unit) stop(y, vy, clamp(y, 19*unit, 121*unit));
    bezel::keepInside(x,y,unit,4);
    const Board& board = boards[level];
    for (Wall rail : board.walls) {
      if (!rail.left) break;
      collide(rail);
    }
    // Use the collision impulse so sliding along a rail stays quiet.
    clack |= mag(vx-inboundX) > 88 || mag(vy-inboundY) > 88;
    for (Point hole : board.holes) {
      if (!hole.x) break;
      // Let the ball skim a pit's rim. Only the center can drop in.
      if (near(hole, 4*unit)) {
        if (falls < 99) ++falls;
        return place(hole, Phase::Falling);
      }
    }
    if (near(board.goal, 7*unit)) {
      // Hand the time and board index to the launcher. It handles
      // initials and storage, then signals scoreClosed on return.
      reportScore(attemptMs, level);
      return place(board.goal, level+1 == levels ? Phase::Complete : Phase::Clear);
    }
    // One light tick per half turn. Count actual displacement after
    // collisions so the rhythm follows speed and stops against a wall.
    const int ax = mag(x-previousX), ay = mag(y-previousY);
    rollDistance += ax > ay ? ax + 3*ay/8 : ay + 3*ax/8;
    const int dx = pixelAt(x)-pixelAt(previousX), dy = pixelAt(y)-pixelAt(previousY);
    if (dx || dy) {
      for (auto& mark : spot) mark.rotate(dx,dy);
      redraw = true;
    }
  }

  static void pit(Screen& s, int px, int py) {
    for (int j = -6; j <= 6; ++j)
      for (int i = -6; i <= 6; ++i) {
        const int r = i*i + j*j;
        if (r <= 41) pixel::dot(s, px+i, py+j, r >= 31 || (r >= 20 && j > 1));
      }
  }

  static void cup(Screen& s, int px, int py) {
    // A solid inner lip and two rows of checks around the 7 px goal radius.
    for (int j=-9; j<=9; ++j)
      for (int i=-9; i<=9; ++i) {
        const int r = i*i+j*j;
        if (r > 90) continue;
        const bool check = ((i+9)/2+(j+9)/2)%2 == 0;
        pixel::dot(s, px+i, py+j, r >= 20 && (r < 31 || check));
      }
  }

  void ball(Screen& s, int px, int py, int radius) const {
    if (radius <= 0) return;
    for (int j = -radius-1; j <= radius+1; ++j)
      for (int i = -radius-1; i <= radius+1; ++i) {
        const int r = i*i + j*j;
        if (r <= (radius+1)*(radius+1)+2) pixel::dot(s, px+i, py+j, r <= radius*radius+2);
      }
    if (radius != 4) return;
    for (const auto& mark : spot) {
      // The far spot is hidden. Foreshorten the visible one at the rim.
      const float front = mark.z < 0 ? -mark.z : mark.z;
      if (front < .16f) continue;
      const float scale = mark.z < 0 ? -3.5f : 3.5f;
      const int cx = int(px + scale*mark.x + .5f);
      const int cy = int(py + scale*mark.y + .5f);
      pixel::dot(s,cx,cy,false);
      if (front > .7f) {
        pixel::dot(s,cx-1,cy,false);
        pixel::dot(s,cx+1,cy,false);
        pixel::dot(s,cx,cy-1,false);
        pixel::dot(s,cx,cy+1,false);
      }
    }
  }

  void buildBoard() {
    Screen& s = backdrop;
    s.clear();
    const Board& board = boards[level];
    for (int j = 22; j < 125; j += 12)
      for (int i = 10; i < 125; i += 12) s.plot(i,j);
    for (int i = 0; i < 2; ++i) {
      pixel::fill(s, 2, 13+i, 124, 1);
      pixel::fill(s, 2, 127-i, 124, 1);
      pixel::fill(s, i, 15, 1, 111);
      pixel::fill(s, 127-i, 15, 1, 111);
    }
    s.plot(1,14); s.plot(126,14); s.plot(1,126); s.plot(126,126);
    for (Wall w : board.walls) {
      if (!w.left) break;
      pixel::fill(s, w.left-1, w.top-1, w.right-w.left+3, w.bottom-w.top+3);
      for (int j = w.top; j <= w.bottom; j += 4)
        for (int i = w.left; i <= w.right; i += 4) pixel::dot(s, i, j, false);
    }
    for (Point p : board.holes) {
      if (!p.x) break;
      pit(s,p.x,p.y);
    }
    cup(s, board.goal.x, board.goal.y);
    const char id[] = {char('0'+(level+1)/10), char('0'+(level+1)%10), '/',
                       char('0'+levels/10), char('0'+levels%10), 0};
    pixel::fill(s, 0, 0, 38, 11);
    pixel::text(s, 8, 2, id, 1, false);
    pixel::text(s, 40, 2, board.name);
    pixel::text(s, 102, 2, "X");
  }

  static void center(Screen& s, int y, const char* label, int size=1, bool ink=true) {
    pixel::center(s,y,label,size,ink);
  }

  void card(Screen& s) const {
    const bool intro = phase == Phase::Intro, clear = phase == Phase::Clear;
    pixel::fill(s, 3, 37, 122, 66, false);
    pixel::fill(s, 5, 39, 118, 62);
    pixel::fill(s, 6, 61, 116, 39, false);
    center(s, 43, intro ? "LABYRINTH" : clear ? "CLEAR!" : "ALL CLEAR", 2, false);
    if (intro) {
      cup(s, 19, 71);
      pixel::text(s, 31, 68, "TILT TO CUP");
      pixel::text(s, 31, 80, "TAP FOR SLOW");
      pixel::text(s, 31, 90, "DOUBLE TO RETRY");
    } else {
      char time[22];
      snprintf(time,sizeof time,"%u.%03u S",attemptMs/1000,attemptMs%1000);
      if (clear) {
        center(s, 65, time);
        center(s, 76, "NEXT");
        return center(s, 85, boards[level+1].name, 2);
      }
      char total[] = {'F','A','L','L','S',' ',char('0'+falls/10),char('0'+falls%10),0};
      center(s, 69, falls ? total : "PERFECT RUN!");
      center(s, 80, time);
      center(s, 90, "TAP TO REPLAY");
    }
  }

  void draw(Screen& screen) const {
    // Copy the 2 KB board before adding the moving ball and labels.
    // This erases the old ball and restores any rail or pit it covered.
    memcpy(screen.pixels, backdrop.pixels, sizeof screen.pixels);
    screen.dirty = true;
    char count[] = {char('0'+falls/10), char('0'+falls%10), 0};
    pixel::text(screen, 109, 2, count);
    if (slow) {
      pixel::fill(screen, 76, 0, 25, 11);
      pixel::text(screen, 77, 2, "SLOW", 1, false);
    }
    const int px = pixelAt(x), py = pixelAt(y);
    if (phase == Phase::Falling) {
      ball(screen, px, py, 4-int(elapsed/64));
      pixel::fill(screen, 39, 0, 37, 11, false);
      pixel::text(screen, 39, 2, "FELL!");
    } else if (phase != Phase::Clear && phase != Phase::Complete) {
      ball(screen, px, py, 4);
      if (phase == Phase::Ready) {
        const int offset = 10-int(elapsed/90);
        pixel::text(screen, clamp(px-offset-4,3,118), py-3, ">");
        pixel::text(screen, clamp(px+offset,4,118), py-3, "<");
      }
    }
    if (phase == Phase::Intro || phase == Phase::Clear || phase == Phase::Complete) card(screen);
  }

 public:
  const char* name() const override { return "Labyrinth"; }

  void begin() override {
    level = falls = 0;
    slow = false;
    buildBoard();
    place(boards[level].start, Phase::Intro);
  }

  void update(const keychain::Frame& f, Screen& screen) override {
    const Phase prior = phase;
    // Only game time advances timers. Long presses are handled by the launcher.
    const unsigned dt = f.deltaMs < 96 ? f.deltaMs : 96;
    clackDelay = dt < clackDelay ? clackDelay-dt : 0;
    const unsigned before = elapsed;
    elapsed += dt;
    const Board& board = boards[level];
    if (f.doubleTap) {
      place(board.start, Phase::Ready);
    } else if (phase == Phase::Intro) {
      if (f.singleTap || elapsed >= 2600) enter(Phase::Rolling);
    } else if (phase == Phase::Complete) {
      if (f.singleTap) {
        begin();
        enter(Phase::Ready);
      }
    } else if (phase == Phase::Clear) {
      if (elapsed >= 1350 || f.singleTap || f.scoreClosed) {
        ++level;
        buildBoard();
        place(boards[level].start, Phase::Ready);
      }
    } else {
      if (f.singleTap) {
        slow = !slow;
        f.play(keychain::Cue::Tick);
        rollDistance = 0;
        redraw = true;
      }
      if (phase == Phase::Ready) {
        redraw |= before/90 != elapsed/90;
        if (elapsed >= 360) enter(Phase::Rolling);
      } else if (phase == Phase::Falling) {
        redraw |= before/64 != elapsed/64;
        if (elapsed >= 640) place(board.start, Phase::Ready);
      } else {
        // Count real play time even when the physics catch-up cap is hit.
        // The launcher excludes time spent paused or entering initials.
        attemptMs = f.deltaMs > UINT32_MAX-attemptMs ? UINT32_MAX : attemptMs+f.deltaMs;
        debt += dt;
        bool clack = false;
        // Run as many complete 8 ms steps as fit, keeping the remainder.
        // roll() can end the attempt mid-loop. enter() clears the debt,
        // so no extra steps run after falling into a hole or reaching the cup.
        while (debt >= 8) {
          debt -= 8;
          roll(f.gravityX, f.gravityY, clack);
        }
        if (clack && !clackDelay && !f.singleTap && phase == Phase::Rolling) {
          f.play(keychain::Cue::Clack);
          clackDelay = 140;
          rollDistance = 0;
        } else if (rollDistance >= 12*unit) {
          rollDistance -= 12*unit;
          if (!clackDelay && !f.singleTap) f.play(keychain::Cue::Roll);
        }
      }
    }
    if (prior != phase) {
      if (phase == Phase::Falling) f.play(keychain::Cue::Fall);
      if (phase == Phase::Clear || phase == Phase::Complete) f.play(keychain::Cue::Finish);
    }
    // Our redraw flag tracks visible changes. The launcher's flag
    // also restores a motionless board when returning from a menu.
    if (redraw || f.redraw) draw(screen);
    redraw = false;
  }
};
