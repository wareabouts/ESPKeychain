#pragma once
#include "Pixel.h"

// Roll to the checkered flag. Tap for finer control, double-tap to retry.
class Labyrinth final : public keychain::Game {
  using Screen = keychain::Screen;
  struct Point { uint8_t x, y; };
  struct Wall { uint8_t left, top, right, bottom; };
  struct Board {
    const char* name;
    Point start, goal;
    Wall walls[10];  // Ordered endpoints of each rail's centerline.
    Point holes[9];  // Unused entries have x == 0.
  };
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
  };
  static constexpr unsigned levels = sizeof boards / sizeof boards[0];
  static_assert(levels < 10);

  enum class Phase { Intro, Ready, Rolling, Falling, Clear, Complete };
  Phase phase;
  unsigned level, falls, elapsed, debt;
  bool slow, redraw;
  Screen backdrop;  // Static geometry is only drawn on level changes.

  // Subpixels per pixel. One fixed 8 ms step travels at most one pixel.
  static constexpr int unit = 256;
  int x, y, vx, vy;
  static int pixelAt(int p) { return (p + unit/2) / unit; }
  static int mag(int n) { return n < 0 ? -n : n; }
  static int clamp(int n, int lo, int hi) { return n < lo ? lo : n > hi ? hi : n; }

  void enter(Phase next) {
    phase = next;
    elapsed = debt = 0;
    redraw = true;
  }

  void place(Point p, Phase next) {
    x = p.x*unit;
    y = p.y*unit;
    vx = vy = 0;
    enter(next);
  }

  int accelerate(int v, float g) const {
    // Dead zone near flat. In precision mode braking is stronger too.
    int force = clamp(int(g * 256), -256, 256);
    int push = mag(force) > 10 ? 1 + (mag(force)-10) * (slow ? 16 : 30) / 256 : 0;
    int drag = slow ? 56 : push ? 61 : 59;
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
    const int r2 = dx*dx + dy*dy;
    if (r2 >= radius*radius) return;
    int r = 0;
    for (int bit = 1024; bit; bit >>= 1)
      if ((r+bit)*(r+bit) <= r2) r += bit;
    x = cx + dx*(radius+2)/r;
    y = cy + dy*(radius+2)/r;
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

  void roll(float gx, float gy) {
    vx = accelerate(vx, gx);
    vy = accelerate(vy, gy);
    // Approximate the speed without a floating-point square root on the C6.
    const int a = mag(vx), b = mag(vy);
    const int speed = a > b ? a + 3*b/8 : b + 3*a/8;
    const int limit = slow ? 96 : 224;
    if (speed > limit) {
      vx = vx*limit/speed;
      vy = vy*limit/speed;
    }
    x += vx;
    y += vy;
    if (x < 6*unit || x > 121*unit) stop(x, vx, clamp(x, 6*unit, 121*unit));
    if (y < 19*unit || y > 121*unit) stop(y, vy, clamp(y, 19*unit, 121*unit));
    const Board& board = boards[level];
    for (Wall rail : board.walls) {
      if (!rail.left) break;
      collide(rail);
    }
    for (Point hole : board.holes) {
      if (!hole.x) break;
      // Let the ball skim a pit's rim. Only the center can drop in.
      if (near(hole, 4*unit)) {
        if (falls < 99) ++falls;
        return place(hole, Phase::Falling);
      }
    }
    if (near(board.goal, 7*unit)) place(board.goal, Phase::Clear);
  }

  static void pit(Screen& s, int px, int py) {
    for (int j = -6; j <= 6; ++j)
      for (int i = -6; i <= 6; ++i) {
        const int r = i*i + j*j;
        if (r <= 41) pixel::dot(s, px+i, py+j, r >= 31 || (r >= 20 && j > 1));
      }
  }

  static void flag(Screen& s, int px, int py) {
    pixel::fill(s, px-5, py-7, 12, 9, false);
    pixel::fill(s, px-5, py-7, 1, 14);
    pixel::fill(s, px-7, py+6, 6, 1);
    for (int i = 0; i < 5; ++i)
      for (int j = 0; j < 4; ++j)
        if (!((i+j) & 1)) pixel::fill(s, px-4+2*i, py-7+2*j, 2, 2);
  }

  static void ball(Screen& s, int px, int py, int radius) {
    if (radius <= 0) return;
    for (int j = -radius-1; j <= radius+1; ++j)
      for (int i = -radius-1; i <= radius+1; ++i) {
        const int r = i*i + j*j;
        if (r <= (radius+1)*(radius+1)+2) pixel::dot(s, px+i, py+j, r <= radius*radius+2);
      }
    if (radius == 4) {
      for (int i = 0; i <= 3; ++i) pixel::dot(s, px+i, py+3-i, false);
      pixel::dot(s, px-2, py-2, false);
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
    flag(s, board.goal.x, board.goal.y);
    char id[] = {char('1'+level), '/', char('0'+levels), 0};
    pixel::fill(s, 0, 0, 23, 11);
    pixel::text(s, 3, 2, id, 1, false);
    pixel::text(s, 27, 2, board.name);
    pixel::text(s, 107, 2, "X");
  }

  static void center(Screen& s, int y, const char* label, int size=1, bool ink=true) {
    pixel::text(s, (128 - (int(strlen(label))*6-1)*size)/2, y, label, size, ink);
  }

  void card(Screen& s) const {
    const bool intro = phase == Phase::Intro, clear = phase == Phase::Clear;
    pixel::fill(s, 3, 37, 122, 66, false);
    pixel::fill(s, 5, 39, 118, 62);
    pixel::fill(s, 6, 61, 116, 39, false);
    center(s, 43, intro ? "LABYRINTH" : clear ? "CLEAR!" : "ALL CLEAR", 2, false);
    if (intro) {
      flag(s, 21, 72);
      pixel::text(s, 36, 68, "TILT TO FLAG");
      center(s, 80, "TAP FOR SLOW");
      center(s, 90, "DOUBLE TAP RETRY");
    } else if (clear) {
      center(s, 68, "NEXT");
      center(s, 80, boards[level+1].name, 2);
    } else {
      char total[] = {'F','A','L','L','S',' ',char('0'+falls/10),char('0'+falls%10),0};
      center(s, 69, falls ? total : "PERFECT RUN!");
      center(s, 86, "TAP TO REPLAY");
    }
  }

  void draw(Screen& screen) const {
    memcpy(screen.pixels, backdrop.pixels, sizeof screen.pixels);
    screen.dirty = true;
    char count[] = {char('0'+falls/10), char('0'+falls%10), 0};
    pixel::text(screen, 116, 2, count);
    if (slow) {
      pixel::fill(screen, 73, 0, 29, 11);
      pixel::text(screen, 76, 2, "SLOW", 1, false);
    }
    const int px = pixelAt(x), py = pixelAt(y);
    if (phase == Phase::Falling) {
      ball(screen, px, py, 4-int(elapsed/64));
      pixel::fill(screen, 25, 0, 46, 11, false);
      pixel::text(screen, 27, 2, "FELL IN");
    } else if (phase != Phase::Clear && phase != Phase::Complete) {
      ball(screen, px, py, 4);
      if (phase == Phase::Ready) {
        const int offset = 10-int(elapsed/90);
        pixel::text(screen, px-offset-4, py-3, ">");
        pixel::text(screen, px+offset, py-3, "<");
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
    // Only game time advances timers. Long presses are handled by the launcher.
    const unsigned dt = f.deltaMs < 96 ? f.deltaMs : 96;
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
      if (elapsed >= 1350 || f.singleTap) {
        ++level;
        buildBoard();
        place(boards[level].start, Phase::Ready);
      }
    } else {
      if (f.singleTap) {
        slow = !slow;
        redraw = true;
      }
      if (phase == Phase::Ready) {
        redraw |= before/90 != elapsed/90;
        if (elapsed >= 360) enter(Phase::Rolling);
      } else if (phase == Phase::Falling) {
        redraw |= before/64 != elapsed/64;
        if (elapsed >= 640) place(board.start, Phase::Ready);
      } else {
        const int lastX = pixelAt(x), lastY = pixelAt(y);
        debt += dt;
        while (debt >= 8) {
          debt -= 8;
          roll(f.gravityX, f.gravityY);
        }
        if (phase == Phase::Clear && level+1 == levels) enter(Phase::Complete);
        redraw |= pixelAt(x) != lastX || pixelAt(y) != lastY;
      }
    }
    if (redraw || f.redraw) draw(screen);
    redraw = false;
  }
};
