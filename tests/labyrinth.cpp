// Play through each maze by reading the OLED image and supplying tilt.
// No access to internal ball state, timers or level selection.
#include "Labyrinth.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>

struct Point { int x, y; };
using keychain::Screen;

static bool lit(const Screen& s, int x, int y) {
  return (s.pixels[128*(y/8)+x] >> (y%8)) & 1;
}

static bool marble(const Screen& s, int x, int y) {
  if (!lit(s,x,y) || !lit(s,x+1,y) || !lit(s,x,y+1) || !lit(s,x-1,y)) return false;
  for (int j=-4; j<=4; ++j)
    for (int i=-4; i<=4; ++i) {
      if (i*i+j*j > 27) continue;
      const bool dimple = (i == -2 && j == -2) || (i >= 0 && j >= 0 && i+j == 3);
      if (lit(s, x+i, y+j) != (i*i+j*j <= 18 && !dimple)) return false;
    }
  return true;
}

static Point findBall(const Screen& s) {
  for (int y=19; y<=121; ++y)
    for (int x=6; x<=121; ++x)
      if (marble(s,x,y)) return {x,y};
  return {-1,-1};
}

static bool card(const Screen& screen) {
  for (int i=5; i<123; ++i)
    if (!lit(screen,i,39) || !lit(screen,i,100)) return false;
  return true;
}

struct Simulation {
  Labyrinth game;
  keychain::Frame f{};
  Screen screen;
  bool record = false;

  Simulation() { game.begin(); tick(0,0,0); }

  void tick(float x=0, float y=0, unsigned ms=32, int taps=0) {
    f.nowMs += ms;
    f.deltaMs = ms;
    f.gravityX = x;
    f.gravityY = y;
    f.singleTap = taps == 1;
    f.doubleTap = taps == 2;
    screen.dirty = false;
    game.update(f, screen);
    if (record) fwrite(screen.pixels, 1, sizeof screen.pixels, stdout);
  }

  // Tilt toward a waypoint. Estimate speed from the last visible step.
  void aim(Point target, bool flag=false, bool slow=false) {
    const unsigned dt = slow ? 24 : 32;
    Point previous = findBall(screen);
    auto tilt = [dt,slow](int distance, int change) {
      const float g = (slow ? .048f : .024f)*distance - 1.6f*change/dt;
      return std::clamp(g, -.54f, .54f);
    };
    for (unsigned ms=0; ms<4600; ms+=dt) {
      if (flag && card(screen)) return;
      Point ball = findBall(screen);
      assert(ball.x > 0);
      const int dx = target.x-ball.x, dy = target.y-ball.y;
      if (!flag && std::abs(dx) <= 2 && std::abs(dy) <= 2) return;
      tick(tilt(dx,ball.x-previous.x), tilt(dy,ball.y-previous.y), dt);
      previous = ball;
    }
    std::fprintf(stderr, "Stuck at %d,%d aiming at %d,%d\n",
                 previous.x,previous.y,target.x,target.y);
    std::abort();
  }
};

static constexpr Point starts[] = {{14,27},{16,30},{15,69},{14,107},{14,27},{13,113}};
static constexpr Point routes[][14] = {
  {{110,27},{110,68},{16,68},{16,108},{111,108}},
  {{20,105},{44,105},{44,33},{86,33},{86,114},{115,114},{115,80},{106,74},{106,40},{112,30}},
  {{15,23},{45,23},{45,61},{75,61},{75,27},{108,27},{112,69}},
  {{10,28},{109,28},{109,108},{43,108},{43,55},{88,55},{88,83},{64,83}},
  {{14,30},{75,30},{75,45},{109,45},{109,73},{63,73},{61,67},{34,67},
   {34,96},{93,96},{93,111},{15,115}},
  {{13,87},{42,91},{42,64},{34,64},{34,23},{68,23},{68,50},
   {108,50},{108,80},{116,84},{116,107},{89,107},{86,72}}
};

static void solve(bool slow, bool boards) {
  Simulation sim;
  assert(card(sim.screen));
  sim.tick(0,0,32,1);
  if (slow) sim.tick(0,0,32,1);
  for (int i=0; i<6; ++i) {
    assert(marble(sim.screen, starts[i].x, starts[i].y));
    if (boards) fwrite(sim.screen.pixels, 1, sizeof sim.screen.pixels, stdout);
    // Forks has an alternate path. Take the lower route on the second run.
    static constexpr Point lower[] = {
      {23,82},{23,108},{54,108},{54,80},{78,80},{78,103},
      {99,103},{99,116},{119,116},{119,82},{112,69},{}
    };
    const Point* route = i == 2 && slow ? lower : routes[i];
    for (unsigned k=0; route[k].x; ++k) sim.aim(route[k], !route[k+1].x, slow);
    assert(card(sim.screen));
    for (int j=0; j<60; ++j) sim.tick();
  }
  // Final celebration stays put until replay. A clean run reads PERFECT RUN!
  assert(card(sim.screen));
  Screen expected;
  pixel::text(expected, 28, 69, "PERFECT RUN!");
  for (int y=69; y<=75; ++y)
    for (int x=28; x<100; ++x) assert(lit(expected,x,y) == lit(sim.screen,x,y));
  sim.tick(0,0,32,1);
  for (int i=0; i<15; ++i) sim.tick();
  assert(!card(sim.screen) && marble(sim.screen,14,27));
}

static void pitAndRecovery(bool preview) {
  Simulation sim;
  sim.record = preview;
  for (int i=0; i<88; ++i) sim.tick();
  assert(!card(sim.screen));
  sim.aim({52,27});
  for (int i=0; i<20; ++i) sim.tick(0,.36f);
  assert(findBall(sim.screen).x == -1);
  for (int i=0; i<30; ++i) sim.tick();
  assert(marble(sim.screen,14,27));
  if (!preview) return;
  for (int i=0; routes[0][i].x; ++i) sim.aim(routes[0][i], !routes[0][i+1].x);
  for (int i=0; i<65; ++i) sim.tick();
  sim.aim({20,105});
}

static void controlsAndPhysics() {
  Simulation normal, slow, fineSteps;
  for (auto* sim : {&normal,&slow,&fineSteps}) sim->tick(0,0,32,1);
  slow.tick(0,0,32,1);
  for (auto* sim : {&normal,&slow}) for (int i=0; i<16; ++i) sim->tick(.32f);
  for (int i=0; i<64; ++i) fineSteps.tick(.32f,0,8);
  const Point fast = findBall(normal.screen), fine = findBall(slow.screen);
  assert(fine.x > 14 && fast.x-14 > (fine.x-14)*2);
  assert(!memcmp(normal.screen.pixels, fineSteps.screen.pixels, sizeof normal.screen.pixels));

  // Redraw on resume preserves momentum and discards time spent in the menu.
  normal.screen.clear();
  normal.f.nowMs += 100000;
  normal.f.redraw = true;
  normal.tick(0,0,0);
  normal.f.redraw = false;
  for (auto* sim : {&normal,&fineSteps}) sim->tick(.25f);
  assert(!memcmp(normal.screen.pixels, fineSteps.screen.pixels, sizeof normal.screen.pixels));
  normal.tick(0,0,32,2);
  for (int i=0; i<20; ++i) normal.tick(.03f,-.03f);
  assert(!normal.screen.dirty && marble(normal.screen,14,27));

  // Slam against the left edge and first rail under frame stalls.
  for (int i=0; i<50; ++i) {
    normal.tick(-1,1,144);
    const Point p = findBall(normal.screen);
    assert(p.x >= 6 && p.y >= 19 && p.y <= 45);
  }
  assert(marble(normal.screen,6,45));
}

int main(int argc, char** argv) {
  if (argc > 1 && !strcmp(argv[1],"--frames")) pitAndRecovery(true);
  else if (argc > 1 && !strcmp(argv[1],"--boards")) solve(false,true);
  else {
    controlsAndPhysics();
    pitAndRecovery(false);
    solve(false,false);
    solve(true,false);
    puts("Labyrinth passed: 6 boards at both speeds, pit, retry, replay, resume, walls and timing");
  }
}
