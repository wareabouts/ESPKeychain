// Play through each maze by reading the OLED image and supplying tilt.
// Observe the public score events without accessing game internals.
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
  // Detect the silhouette. The spots inside move with the ball.
  if (!lit(s,x-4,y) || !lit(s,x+4,y) || !lit(s,x,y-4) || !lit(s,x,y+4)) return false;
  for (int j=-5; j<=5; ++j)
    for (int i=-5; i<=5; ++i) {
      const int d = i*i+j*j;
      if (d < 16 || d > 27) continue;
      if (lit(s, x+i, y+j) != (d <= 18)) return false;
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
  void aim(Point target, bool goal=false, bool slow=false) {
    const unsigned dt = slow ? 24 : 32;
    Point previous = findBall(screen);
    auto tilt = [dt,slow](int distance, int change) {
      const float g = (slow ? .048f : .024f)*distance - 1.6f*change/dt;
      return std::clamp(g, -.54f, .54f);
    };
    for (unsigned ms=0; ms<4600; ms+=dt) {
      if (goal && card(screen)) return;
      Point ball = findBall(screen);
      if (ball.x < 0) {
        std::fprintf(stderr, "Fell after %d,%d aiming at %d,%d (%u ms)\n",
                     previous.x,previous.y,target.x,target.y,dt);
        std::abort();
      }
      const int dx = target.x-ball.x, dy = target.y-ball.y;
      if (!goal && std::abs(dx) <= 2 && std::abs(dy) <= 2) return;
      tick(tilt(dx,ball.x-previous.x), tilt(dy,ball.y-previous.y), dt);
      previous = ball;
    }
    std::fprintf(stderr, "Stuck at %d,%d aiming at %d,%d\n",
                 previous.x,previous.y,target.x,target.y);
    std::abort();
  }
};

static constexpr Point starts[] = {
  {14,27},{16,30},{15,69},{14,107},{14,27},{13,113},{13,113},{112,30},
  {13,24},{62,71},{13,113},{13,25},{13,25},{30,53},{13,24},{63,114}
};
static constexpr Point routes[][26] = {
  {{110,27},{110,68},{16,68},{16,108},{111,108}},
  {{20,105},{44,105},{44,33},{86,33},{86,114},{115,114},{115,80},{106,74},{106,40},{112,30}},
  {{15,23},{45,23},{45,61},{75,61},{75,27},{108,27},{112,69}},
  {{10,28},{109,28},{109,108},{43,108},{43,55},{88,55},{88,83},{64,83}},
  {{14,30},{75,30},{75,45},{109,45},{109,73},{63,73},{61,67},{34,67},
   {34,96},{93,96},{93,111},{15,115}},
  {{13,87},{42,91},{42,64},{34,64},{34,23},{68,23},{68,50},
   {108,50},{108,80},{116,84},{116,107},{89,107},{86,72}},
  {{10,67},{35,67},{34,112},{58,119},{99,119},{109,94},{62,97},
   {61,25},{78,29},{113,29},{112,70}},
  {{84,26},{84,55},{33,55},{33,81},{55,81},{55,101},{76,101},{76,118},{107,118},{113,108}},
  {{58,22},{68,29},{110,29},{110,43},{38,43},{34,50},{18,50},{18,73},{62,73},{70,65},
   {109,65},{109,95},{67,95},{47,95},{46,87},{22,87},{15,94},{15,112},{46,112},{55,120},
   {68,111},{112,115}},
  {{91,70},{91,41},{36,41},{36,70},{10,70},{10,25},{72,29},{90,29},{108,29},{113,26}},
  {{47,112},{50,79},{11,79},{10,46},{47,46},{47,30},{78,30},{78,53},
   {113,53},{113,72},{75,72},{74,88},{74,101},{84,114},{94,111},{113,113}},
  {{57,29},{82,24},{82,44},{74,47},{74,76},{111,76},{111,116},{86,116},{83,91},
   {57,91},{57,71},{52,51}},
  {{7,25},{8,57},{31,57},{31,93},{47,96},{66,95},{66,81},{59,75},{60,36},{84,36},{84,63},
   {92,68},{93,86},{111,86},{110,108},{114,114}},
  {{30,65},{39,69},{39,91},{44,118},{9,118},{8,23},{38,23},{62,21},{86,22},
   {89,40},{97,50},{97,63},{102,72},{98,86}},
  {{42,24},{42,54},{37,72},{58,72},{68,64},{92,64},{92,95},{110,95},{110,112},
   {65,111},{65,87},{53,87},{46,101},{12,100},{12,114}},
  {{66,89},{34,89},{34,119},{19,119},{18,57},{18,23},{31,22},
   {43,23},{43,71},{60,71},{60,50},{66,43},{64,26}}
};

static void solve(bool slow, bool boards) {
  Simulation sim;
  assert(card(sim.screen));
  sim.tick(0,0,32,1);
  if (slow) sim.tick(0,0,32,1);
  for (int i=0; i<16; ++i) {
    assert(marble(sim.screen, starts[i].x, starts[i].y));
    char label[6];
    snprintf(label,sizeof label,"%02d/16",i+1);
    Screen expected;
    pixel::fill(expected,0,0,38,11);
    pixel::text(expected,8,2,label,1,false);
    for (int y=0; y<11; ++y)
      for (int x=0; x<39; ++x) assert(lit(expected,x,y) == lit(sim.screen,x,y));
    if (boards) fwrite(sim.screen.pixels, 1, sizeof sim.screen.pixels, stdout);
    // Forks has an alternate path. Take the lower route on the second run.
    static constexpr Point lower[] = {
      {23,82},{23,108},{54,108},{54,80},{78,80},{78,103},
      {99,103},{99,116},{119,116},{119,82},{112,69},{}
    };
    const Point* route = i == 2 && slow ? lower : routes[i];
    // The goal has a dark center, a bright lip and two-pixel checks.
    int last=0;
    while (route[last+1].x) ++last;
    const Point goal=route[last];
    for (int d=-3;d<=3;++d) {
      assert(!lit(sim.screen,goal.x+d,goal.y));
      assert(!lit(sim.screen,goal.x,goal.y+d));
    }
    for (int d=5;d<=9;++d)
      assert(lit(sim.screen,goal.x+d,goal.y)==(d==5 || d==7 || d==8));
    for (unsigned k=0; route[k].x; ++k) sim.aim(route[k], !route[k+1].x, slow);
    assert(card(sim.screen));
    const auto score = sim.game.takeScore();
    assert(score.value > 0 && score.category == i);
    const auto win = sim.screen;
    sim.screen.clear();
    sim.f.redraw = true;
    sim.tick(0,0,0);
    sim.f.redraw = false;
    assert(!memcmp(sim.screen.pixels,win.pixels,sizeof win.pixels));
    if (slow && i<15) {
      sim.f.scoreClosed=true;
      sim.tick(0,0,0);
      sim.f.scoreClosed=false;
      assert(!card(sim.screen) && marble(sim.screen,starts[i+1].x,starts[i+1].y));
    }
    for (int j=0; j<60; ++j) sim.tick();
    assert(!sim.game.takeScore().value);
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
  assert(!sim.game.takeScore().value);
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

static void rollingSpots() {
  for (bool horizontal : {true,false}) {
    Simulation sim;
    sim.tick(0,0,32,1);
    auto step = [&](float g) { sim.tick(horizontal ? g : 0, horizontal ? 0 : g, 8); };
    auto distance = [&]() {
      Point p = findBall(sim.screen);
      assert(p.x >= 0);
      return horizontal ? p.x-14 : p.y-27;
    };
    auto texture = [&]() {
      Point p = findBall(sim.screen);
      uint64_t bits = 0;
      for (int y=p.y-3; y<=p.y+3; ++y)
        for (int x=p.x-3; x<=p.x+3; ++x) bits = bits*2 + lit(sim.screen,x,y);
      return bits;
    };
    // Follow one dark spot for the first four pixels of travel. Reverse
    // tilt and confirm that the ball rolls back through those same poses.
    uint64_t pose[5] = {texture()};
    int changes = 0;
    for (int n=0; n<50 && changes<4; ++n) {
      step(.4f);
      if (distance() == changes) continue;
      ++changes;
      pose[changes] = texture();
      // Foreshortening near the rim moves the spot less than a pixel.
      const int offset = changes + (changes < 3 ? changes : changes - 1);
      assert(!lit(sim.screen,14+(horizontal?offset:0),27+(horizontal?0:offset)));
    }
    assert(changes == 4);
    assert(pose[1] != pose[0] && pose[2] != pose[1] && pose[4] != pose[2]);
    for (int n=0; n<60 && changes>=0; ++n) {
      step(-.4f);
      if (distance() == changes) {
        assert(texture() == pose[changes]);
        --changes;
      }
    }
    assert(changes == -1);
  }
}

static void bestTime() {
  Simulation sim;
  sim.tick(0,0,32,1);
  sim.tick(0,0,5000);  // Discard this aborted attempt.
  sim.tick(0,0,32,2);
  for (int i=0; i<12; ++i) sim.tick(0,0,30);  // 360 ms countdown.
  const unsigned start = sim.f.nowMs;
  sim.tick(0,0,200);  // Count even the time beyond the 96 ms physics cap.
  for (int i=0; routes[0][i].x; ++i) sim.aim(routes[0][i], !routes[0][i+1].x);
  assert(sim.game.takeScore().value == sim.f.nowMs-start);
  assert(!sim.game.takeScore().value);
}

int main(int argc, char** argv) {
  if (argc > 1 && !strcmp(argv[1],"--frames")) pitAndRecovery(true);
  else if (argc > 1 && !strcmp(argv[1],"--boards")) solve(false,true);
  else {
    controlsAndPhysics();
    rollingSpots();
    bestTime();
    pitAndRecovery(false);
    solve(false,false);
    solve(true,false);
    puts("Labyrinth passed: 16 boards at both speeds, scores, pit, retry, replay, resume, walls and timing");
  }
}
