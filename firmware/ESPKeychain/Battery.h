#pragma once
#include <stdint.h>

// One standard 4.2 V LiPo under light load. These are user-interface
// estimates, not a cell-specific discharge curve or protection limits.
struct Battery {
  static constexpr unsigned lowMv = 3600, pauseMv = 3500, resumeMv = 3750;
  static constexpr uint32_t sampleMs = 5000;
  unsigned mv = 0;
  bool low = false, paused = false;

  // Zero mV is an unavailable reading. Reserve 0% for a valid empty cell.
  static int percent(unsigned voltage) {
    if (!voltage) return -1;
    struct Point { unsigned mv, pct; };
    static constexpr Point curve[] = {
      {3400,0}, {pauseMv,5}, {lowMv,10}, {3700,25}, {3750,40},
      {3800,50}, {3850,60}, {3950,75}, {4050,85}, {4150,95}, {4200,100}
    };
    Point prev = curve[0];
    if (voltage <= prev.mv) return 0;
    for (auto p : curve) {
      if (voltage <= p.mv) {
        const unsigned span = p.mv - prev.mv;
        const unsigned steps = (p.pct - prev.pct) / 5;
        return prev.pct + 5 * (((voltage - prev.mv) * steps + span/2) / span);
      }
      prev = p;
    }
    return 100;
  }

  // Called once per fresh ADC average, never for cached reads. A short
  // voltage sag under load or a rebound after pausing cannot toggle play.
  void sample(unsigned value) {
    mv = value >= 2300 && value <= 4400 ? value : 0;
    if (!mv) {
      previous = recovered = 0;
      low = false;
      return;  // A broken divider must not release an existing pause.
    }
    if (previous && previous <= lowMv && mv <= lowMv) low = true;
    if (mv >= 3700) low = false;
    if (previous && previous <= pauseMv && mv <= pauseMv) paused = true;
    previous = mv;
    if (!paused || mv < resumeMv) recovered = 0;
    else if (!ready()) ++recovered;
  }

  bool ready() const { return recovered >= 1 + 30000 / sampleMs; }
  void resume() {
    if (ready()) {
      paused = false;
      recovered = 0;
    }
  }

 private:
  unsigned previous = 0, recovered = 0;
};
