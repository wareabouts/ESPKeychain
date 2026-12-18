// Verify the rendered framebuffer, without relying on private particle state.
#include "Sand.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

struct Simulation {
  Sand sand;
  keychain::Screen screen;
  keychain::Frame frame{};
  double x = 0, y = 0;

  Simulation() { sand.begin(); }

  void run(float gx, float gy, int frames, bool scatter = false, int dt = 48) {
    frame.gravityX = gx;
    frame.gravityY = gy;
    for (int i = 0; i < frames; ++i) {
      frame.nowMs += dt;
      frame.deltaMs = dt;
      frame.singleTap = frame.pressed = scatter && !i;
      sand.update(frame, screen);
      int count = 0;
      x = y = 0;
      for (int py = 0; py < 64; ++py)
        for (int px = 0; px < 64; ++px) {
          const int k = py/4*128 + 2*px, bits = 2*(py%4);
          if (!((screen.pixels[k] >> bits) & 1)) continue;
          const int block = ((screen.pixels[k] >> bits) & 3) |
                            (((screen.pixels[k+1] >> bits) & 3) << 2);
          assert(block == 7 || block == 11 || block == 13 || block == 15);
          ++count;
          x += px;
          y += py;
        }
      assert(count == 1024);
      x /= count;
      y /= count;
    }
  }
};

// A 180-degree turn often leaves a small, persistent sideways component.
// Check both directions repeatedly so a pile wedged against one wall fails.
void checkFlips(bool horizontal, float sideways) {
  Simulation sim;
  int fastest = 3000, slowest = 0;
  const float downhill = std::sqrt(1 - sideways*sideways);
  for (int i = 0; i <= 8; ++i) {
    const int sign = (i % 2) ? -1 : 1;
    int reached = 0;
    for (int ms = 24; ms <= 2040; ms += 24) {
      sim.run(horizontal ? sign*downhill : sideways,
              horizontal ? sideways : sign*downhill, 1, false, 24);
      if (!reached && sign * ((horizontal ? sim.x : sim.y) - 31.5) >= 17)
        reached = ms;
    }
    if (!i) continue;
    if (!reached) reached = 2064;
    if (fastest > reached) fastest = reached;
    if (slowest < reached) slowest = reached;
  }
  std::printf("%c flips with %+.2f g sideways: %d-%d ms to cross\n",
              horizontal ? 'X' : 'Y', sideways, fastest, slowest);
  std::fflush(stdout);
  assert(slowest < 1050 && slowest - fastest <= 200);
}

int main(int argc, char** argv) {
  Simulation sim;
  if (argc > 1 && !strcmp(argv[1], "--corners")) {
    // Rock the device through flat between opposite corners. Output the
    // actual framebuffers at fixed intervals, independent of USB or I2C.
    sim.run(.707f, -.707f, 80, false, 24);
    for (int sign : {1, -1}) {
      for (int i = 0; i < 64; ++i) {
        float g = sign * .707f * (i < 20 ? float(std::cos(i * 3.141592653589793 / 20)) : -1.f);
        sim.run(g, -g, 1, false, 24);
        fwrite(sim.screen.pixels, 1, sizeof sim.screen.pixels, stdout);
      }
    }
    return 0;
  }
  if (argc > 1) {
    // Scripted inputs for a loop of actual 128x128 game frames.
    for (int i = 0; i < 156; ++i) {
      const double angle = (i < 27 ? 0 : i < 134 ? i-27 : 107) * 6.283185307 / 107;
      sim.run(float(.89*sin(angle)), float(.89*cos(angle)), 1, i==0);
      fwrite(sim.screen.pixels, 1, sizeof sim.screen.pixels, stdout);
    }
    return 0;
  }

  for (bool horizontal : {false, true})
    for (float sideways : {0.25f, -0.25f, 0.f}) checkFlips(horizontal, sideways);
  // A gentle tilt must accelerate the grains even at the lowest active force.
  for (int sign : {-1, 1}) {
    Simulation gentle;
    gentle.run(0, sign*.08f, 48);
    assert((gentle.y - 31.5)*sign > 17);
  }

  // From a fresh toss, the center should settle within 12 cells of any
  // lowered edge. A subsequent 90-degree turn leaves a sloped corner pile.
  for (int sign : {-1, 1}) {
    Simulation horizontal, vertical;
    horizontal.run(sign, 0, 42);
    vertical.run(0, sign, 42);
    assert((horizontal.x - 31.5) * sign > 19.5);
    assert((vertical.y - 31.5) * sign > 19.5);
  }
  sim.run(0, 1, 42);
  assert(sim.y > 51);
  sim.run(1, 0, 42);
  assert(sim.x > 45);
  sim.run(0, -1, 42);
  assert(sim.y < 18);
  sim.run(-1, 0, 42);
  assert(sim.x < 18);
  sim.run(.7f, .7f, 42);
  assert(sim.x > 43 && sim.y > 43);
  sim.run(0, 0, 1, true);
  assert(sim.x > 24 && sim.x < 40 && sim.y > 24 && sim.y < 40);
  sim.run(0, 0, 20);
  auto flat = sim.screen;
  sim.run(.015f, -.025f, 40);
  assert(memcmp(flat.pixels, sim.screen.pixels, sizeof flat.pixels) == 0);

  // Fixed physics step must be independent of OLED transfer time.
  Simulation fast, slow;
  fast.run(.25f, -.66f, 240, false, 8);
  slow.run(.25f, -.66f, 40);
  assert(memcmp(fast.screen.pixels, slow.screen.pixels, sizeof fast.screen.pixels) == 0);
  for (int i = 0; i < 1000; ++i)
    sim.run(float(sin(i*.019)), float(cos(i*.035)), 1, i%73==0, 1 + (i*41)%121);
  puts("Sand passed: 1,024 distinct grains, four edges, diagonal, scatter, flat, timing and stress");
}
