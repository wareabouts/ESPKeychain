#pragma once
#include "Keychain.h"
#include "Liquid.h"
#include "FlowPanel.h"

// Flow starts here. Follow update() to see how tilt drives a pile of
// grains. Double-tap to hand the same scene to Liquid.h, where particles
// can overlap and push each other apart.
// Each grain occupies one 2x2 OLED cell. Positions and velocities are stored
// in 1/256-cell units. A fixed 8 ms step keeps motion independent of I2C speed.
class Sand final : public keychain::Game {
  Liquid water;
  FlowPanel panel;
  bool liquid = false;
  static constexpr int side = 64, unit = 256, limit = side * unit - 1;
  static constexpr int capacity = 1024, stepMs = 8;
  int count=capacity;
  struct Grain { uint16_t x, y; int16_t vx, vy; };
  Grain grains[capacity];
  // grains holds motion. filled answers "is there room here?" in one
  // lookup per cell, even with 1,024 grains. The rounded corners count
  // as occupied cells too.
  bool filled[side * side];
  uint16_t nextGrain[capacity];
  uint32_t seed = 0x6952a731;
  int debt = 0, carry = 0;
  int quietMs = 0;
  bool repaint = true;

  uint32_t nextRandom() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
  }

 public:
  void scatter() {
    flow::clear(filled);
    // An odd stride visits every cell once. Pick a new subset of a centered
    // disk on each toss, without a retry loop or overlapping spawns.
    int cell = nextRandom() % (side * side);
    const int stride = (nextRandom() % (side * side)) | 1;
    int n = 0;
    for (int i = 0; i < side * side && n < count; ++i) {
      cell = (cell + stride) % (side * side);
      // Shuffle the 12 address bits without introducing duplicate cells.
      int slot = ((cell ^ (cell >> 5)) * 1973) % (side * side);
      slot ^= slot >> 7;
      const int x = slot % side, y = slot / side;
      const int dx = 2*x - 63, dy = 2*y - 63;
      if (dx*dx + dy*dy > 46*46) continue;
      filled[slot] = true;
      grains[n++] = {uint16_t(x*unit + unit/2), uint16_t(y*unit + unit/2),
                     int16_t(dx + int(nextRandom() % 81) - 40),
                     int16_t(dy + int(nextRandom() % 81) - 40)};
    }
    debt = carry = quietMs = 0;
    repaint = true;
  }

 private:
  static int acceleration(float g) {
    const float magnitude = g < 0 ? -g : g;
    if (magnitude <= 0.045f) return 0;
    // At force 1, integer drag removes the entire previous step's gain.
    // Start above that threshold and use one response curve for both signs.
    const int strength = magnitude >= 1 ? 15 : 3 + int((magnitude - 0.045f) * 13);
    return g < 0 ? -strength : strength;
  }

  [[gnu::always_inline]] static int16_t accelerated(int16_t velocity, int force, int drag) {
    // Drag brings grains to rest when laid flat. The speed cap prevents
    // skipping occupied cells, even when the device is shaken.
    // The C6 size-optimized build emits a divide for signed /64. Bias a
    // negative value before the arithmetic shift to keep rounding toward zero.
    const int scaled = velocity * drag;
    int v = ((scaled + (scaled < 0 ? 63 : 0)) >> 6) + force;
    if (v < -230) v = -230;
    if (v > 230) v = 230;
    return v;
  }

  [[gnu::always_inline]] static int advance(int position, int16_t& velocity, int force, int drag) {
    const int v = accelerated(velocity, force, drag);
    const int p = position + v;
    if (p < 0 || p > limit) {
      velocity = 0;
      return p < 0 ? 0 : limit;
    }
    velocity = v;
    return p;
  }

  bool freeCell(int x, int y) const {
    return unsigned(x) < side && unsigned(y) < side && !filled[y*side+x];
  }

  // The pile yields into a free downhill diagonal, including when grains
  // behind it are packed solid. Randomize which side gets the first chance.
  bool roll(int x, int y, int dx, int dy, int& nx, int& ny, int ax, int ay) {
    int sign = (nextRandom() & 1) ? 1 : -1;
    for (int i = 0; i < 2; ++i, sign = -sign) {
      const int xx = x + sign*dy, yy = y + sign*dx;
      // This dot product measures the proposed diagonal along gravity.
      // A positive result means rolling that way will take us downhill.
      const int descent = (dx + sign*dy)*ax + (dy + sign*dx)*ay;
      if (descent > 0 && freeCell(xx+dx, yy+dy)) {
        nx = (xx+dx)*unit + unit/2;
        ny = (yy+dy)*unit + unit/2;
        return true;
      }
    }
    return false;
  }

  struct Step {
    int ax, ay, dragX, dragY;
  };

  [[gnu::always_inline]] bool move(Grain& p, const Step& step) {
    const int ax = step.ax, ay = step.ay;
    int nx = advance(p.x, p.vx, ax, step.dragX), ny = advance(p.y, p.vy, ay, step.dragY);
    // advance clips both coordinates. Most steps change only the fractional
    // byte, so skip all grid reads until the grain crosses a cell boundary.
    // XOR marks changed bits. Values below 256 mean only the low
    // eight bits changed, leaving both integer cell coordinates intact.
    if (((nx ^ p.x) | (ny ^ p.y)) < unit) {
      p.x = nx;
      p.y = ny;
      return false;
    }
    const int x = p.x/unit, y = p.y/unit;
    const int xx = unsigned(nx)/unit, yy = unsigned(ny)/unit;
    const int dx = xx - x, dy = yy - y;
    if (dx && dy) {
      // A diagonal step touches a corner. If both side cells are full,
      // the grain is wedged even when the destination itself is empty.
      const bool alongX = !filled[y*side+xx], alongY = !filled[yy*side+x];
      if (!alongX && !alongY) {
        p.vx = p.vy = 0;
        return false;
      }
      if (filled[yy*side+xx]) {
        // Keep tangential momentum along a pile or a wall.
        if (alongX && (!alongY || p.vx*p.vx > p.vy*p.vy)) {
          ny = p.y;
          p.vy = 0;
        } else {
          nx = p.x;
          p.vx = 0;
        }
      }
    } else if (filled[yy*side+xx]) {
      // Preserve momentum through a moving pile. A wall still stops the
      // grain immediately in advance().
      if (ax*ax + ay*ay < 81) {
        if (dx) p.vx = p.vx*3/4;
        if (dy) p.vy = p.vy*3/4;
      }
      if (ax*dx + ay*dy <= 0 || !roll(x, y, dx, dy, nx, ny, ax, ay)) {
        if (dx) nx = p.x;
        if (dy) ny = p.y;
      } else {
        // Carry a roll away from a side wall. Otherwise even slight lateral
        // gravity pulls the grain straight back into the blocked column.
        const int rollSpeed = ax*ax + ay*ay < 81 ? 9*unit/16 : 3*unit/16;
        const int sx = nx/unit-x, sy = ny/unit-y;
        if (dy && ax*sx < 0) p.vx = rollSpeed*sx;
        if (dx && ay*sy < 0) p.vy = rollSpeed*sy;
      }
    }
    p.x = nx;
    p.y = ny;
    if (nx/unit == x && ny/unit == y) return false;
    filled[y*side+x] = false;
    filled[(p.y/unit)*side + p.x/unit] = true;
    return true;
  }

  // At steep angles, try one whole cell downhill. In open space the
  // chance of taking that step rises with speed. Independent draws
  // let grains spread out as they fall across the empty screen.
  bool fall(Grain& p, const Step& step, int dx, int dy, bool horizontal) {
    const int x = p.x/unit, y = p.y/unit;
    int xx = x + dx, yy = y + dy;
    // Use full collision and rolling physics at a contact. Don't slip
    // through a diagonal gap blocked on both sides.
    if (!freeCell(xx, yy) || (dx && dy && !freeCell(x, yy) && !freeCell(xx, y)))
      return move(p, step);

    p.vx = accelerated(p.vx, step.ax, step.dragX);
    p.vy = accelerated(p.vy, step.ay, step.dragY);
    // Occasionally deflect one exposed particle off the leading surface.
    if (freeCell(xx+dx, yy+dy) && freeCell(xx+2*dx, yy+2*dy) && !(nextRandom() & 15)) {
      const int turn = (nextRandom() & 1) ? 1 : -1;
      int sx = dx ? xx : x + turn, sy = dy ? yy : y + turn;
      if (dx && dy) {
        if (turn > 0) sx = x;
        else sy = y;
      }
      if (freeCell(sx, sy) && (sx == x || sy == y || freeCell(sx, y) || freeCell(x, sy))) {
        xx = sx;
        yy = sy;
      }
    }
    // Packed grains close small gaps immediately. In open space use each
    // grain's speed to make its own decision about crossing a cell boundary.
    const int speed = horizontal ? p.vx*dx : p.vy*dy;
    if (freeCell(xx+dx, yy+dy) && freeCell(xx+2*dx, yy+2*dy)
        && int(nextRandom() & 255) >= speed*7/8 + 20) return false;
    filled[y*side+x] = false;
    filled[yy*side+xx] = true;
    p.x = xx*unit + unit/2;
    p.y = yy*unit + unit/2;
    return true;
  }

  int simulate(int ax, int ay) {
    int moved = 0;
    // Each move changes filled immediately, so order affects who wins a
    // free cell. Vary the first grain to spread that advantage around.
    int k = nextRandom() % count;
    static constexpr int damping[]={64,63,59,53};
    const int drag=damping[panel.resistance(false)];
    const Step step{ax, ay, ax ? drag : 54, ay ? drag : 54};
    const int mx = ax < 0 ? -ax : ax, my = ay < 0 ? -ay : ay;
    const int major = mx > my ? mx : my, minor = mx > my ? my : mx;
    // For gentle tilts, accumulate tiny changes in each grain's position.
    // Strong tilts use the ordered fall() pass below to empty a pile quickly.
    if (major < 9) {
      carry = 0;
      for (int i = 0; i < count; ++i) {
        moved += move(grains[k], step);
        if (++k==count) k=0;
      }
      return moved;
    }

    // Approximate the tilt angle by mixing diagonal and axial steps.
    // For example, a force of (12, 4) adds 4 each step. Every third step
    // the sum reaches 12, so we try to move down as well as right.
    carry = minor ? carry + minor : 0;
    const bool diagonal = carry >= major;
    if (diagonal) carry -= major;
    const int dx = diagonal || mx >= my ? (ax > 0 ? 1 : -1) : 0;
    const int dy = diagonal || my >= mx ? (ay > 0 ? 1 : -1) : 0;

    // Grains closer to the lowered corner go first. This gives neighbors
    // room to move into the cells they vacate in the same 8 ms step.
    // Bucket grains by distance to the corner, avoiding a full sort.
    // Each link holds a grain index plus one. Zero ends the list.
    uint16_t head[side*2] = {};
    for (int i = 0; i < count; ++i) {
      const int x = grains[k].x/unit, y = grains[k].y/unit;
      const int order = (ax > 0 ? side-1-x : x) + (ay > 0 ? side-1-y : y);
      nextGrain[k] = head[order];
      head[order] = k+1;
      if (++k==count) k=0;
    }
    for (int i = 0; i < side*2; ++i)
      for (int n = head[i]; n; n = nextGrain[n-1])
        moved += fall(grains[n-1], step, dx, dy, mx > my);
    return moved;
  }

 public:
  const char* name() const override { return "FLOW"; }
  void begin() override { liquid=false; panel={}; count=capacity; scatter(); }

  void update(const keychain::Frame& input,keychain::Screen& screen) override {
    // The settings panel owns the controls while open. When it closes,
    // restore the previous tilt and consume the menu gesture so selecting
    // a setting cannot also switch materials.
    const auto action=panel.update(input,screen,liquid);
    if (action==FlowPanel::Paused) return;
    auto f=input;
    if (action!=FlowPanel::Playing) {
      f.singleTap=action==FlowPanel::Toss;
      f.doubleTap=false;
      f.redraw=true;
      f.deltaMs=0;
      panel.restoreTilt(f);
      if (liquid) water.resize(48*panel.amount(true));
      else {
        const int target=256*panel.amount(false);
        if (target!=count) { count=target; f.singleTap=true; }
      }
    }
    if (f.doubleTap) {
      liquid = !liquid;
      if (liquid) {
        water.melt(grains,count,48*panel.amount(true));
        f.play(keychain::Cue::Slosh);
      } else {
        water.freeze(grains,filled,count);
        debt = carry = quietMs = 0;
        repaint = true;
        f.play(keychain::Cue::Scatter);
      }
    }
    if (liquid) return water.update(f,screen,panel.resistance(true));
    if (f.singleTap) {
      scatter();
      f.play(keychain::Cue::Scatter);
    }
    repaint |= f.redraw;
    const int ax = acceleration(f.gravityX), ay = acceleration(f.gravityY);
    // Simulate any complete 8 ms steps, then draw the final state once.
    // A cap of 96 ms limits work after a stall to 12 steps. Fractional
    // motion alone leaves the displayed cells unchanged.
    debt += f.deltaMs < 96 ? int(f.deltaMs) : 96;
    while (debt >= stepMs) {
      debt -= stepMs;
      const int moved = simulate(ax, ay);
      repaint |= moved != 0;
      // One cascade when a settled pile starts moving in bulk.
      if (moved >= count/4) {
        if (quietMs >= 160 && screen.panelOn) f.play(keychain::Cue::Pour);
        quietMs = 0;
      } else if (moved < count/16 && quietMs < 160) quietMs += stepMs;
    }
    if (!repaint) return;
    screen.clear();
    // Two bits per column. A 2x2 cell is always inside one OLED page.
    static constexpr uint8_t texture[][2] = {{3,2}, {1,3}, {3,1}, {3,3}, {3,3}};
    for (int i=0;i<count;++i) {
      const auto& grain=grains[i];
      const unsigned x = grain.x/unit, y = grain.y/unit;
      // An OLED byte holds eight vertical pixels, or four grain rows.
      // For row 5 we use the second page of bytes and bits 2 and 3.
      const unsigned shift = (y & 3)*2;
      // Texture follows the cell, so swapping two grains in a packed area
      // leaves both OLED bytes untouched.
      const unsigned pattern = (((x*0x9e3779b9u) ^ (y*0x7f4a7c15u)) >> 16) % 5;
      uint8_t* columns = screen.pixels + (y/4)*keychain::Screen::width + 2*x;
      columns[0] |= texture[pattern][0] << shift;
      columns[1] |= texture[pattern][1] << shift;
    }
    repaint = false;
  }
};
