# Make your first app

**The prompt** — design a one-minute game that fits on a keyring. Tilt is your joystick. One physical button gives you a tap and a double-tap. You have 16,384 pixels, each either on or off. What would you keep on screen if moving every pixel cost you three frames?

[Play with Ink](https://wareabouts.github.io/ESPKeychain/) · [Source](../examples/Ink.h) · [Input and drawing types](../firmware/ESPKeychain/Keychain.h) · [Launcher](../firmware/ESPKeychain/Launcher.h)

## Put Ink on the device

An app is one instance of a C++ class derived from `keychain::Game`. It lives in RAM alongside the other apps. You build the entire sketch and upload it over USB. The launcher pauses inactive apps, remembers their clocks and reserves a long hold for navigation.

1. Download the [project ZIP](https://github.com/wareabouts/ESPKeychain/archive/refs/heads/main.zip) and extract it. Copy [examples/Ink.h](../examples/Ink.h) into `firmware/ESPKeychain/`. Open `ESPKeychain.ino` there.
2. Add the following just above `Sand sand;` in the sketch.

   ```cpp
   #include "Ink.h"
   Ink ink;
   ```

3. Add one line inside the existing `apps[]` array, after Labyrinth. The action label is a hint for a single tap. The first entry is the boot app. Use uppercase titles of up to 11 characters and hints of up to 12.

   ```cpp
   {ink, "INK", "PEN"},
   ```

4. Use Arduino IDE with **esp32 by Espressif Systems 3.3.12**, **XIAO_ESP32C6**, **USB CDC On Boot enabled** and default partitions. Slide ON and upload over USB-C. Keep the other files beside the sketch. If USB disappears, use the [recovery steps](hardware.md#usb-uploads-with-the-case-closed).
5. From Sand, hold for 0.7 seconds and release. Tap twice **with a pause of half a second between taps**, then hold to open Ink. Draw a line, lift the pen with a tap and move across the page. Tap again to draw. A double-tap erases the page. Switch away and back to check that your drawing survived.

The supplied Ink header and a three-app build were compiled for the C6. To turn Ink into a different game, give the file, class, instance and menu entry your own names.

## The smallest useful loop

Here is a second complete example. Register it the same way as Ink. Tilt aims a cursor, a tap toggles its size and a double-tap restores the small cursor.

```cpp
#pragma once
#include "Keychain.h"
#include "Pixel.h"

class Sight final : public keychain::Game {
  int x = -1, y = -1;
  bool large = false;

  static int target(float g) {
    int p = 64 + int(g * 60);
    return p < 3 ? 3 : p > 124 ? 124 : p;
  }

 public:
  void update(const keychain::Frame& f, keychain::Screen& s) override {
    if (f.singleTap) large = !large;
    if (f.doubleTap) large = false;
    int nx = target(f.gravityX), ny = target(f.gravityY);
    if (!f.redraw && !f.singleTap && !f.doubleTap && nx == x && ny == y) return;
    x = nx;
    y = ny;
    const int r = large ? 3 : 1;
    s.clear();
    pixel::fill(s, x-r, y-r, 2*r+1, 2*r+1);
  }
};
```

## What the runtime gives you

| Field or callback | Contract |
|---|---|
| `begin()` | Optional initialization on first launch. A return from the menu resumes the existing object. |
| `update(f, s)` | Do one short step and return. The runtime reads the sensor, debounces D8, transfers changed pixels and handles sleep. |
| `f.gravityX`, `f.gravityY` | Downhill vector in g, positive right and down on the glass. Flat is near zero. Try a ±0.04 g dead zone. Use Tests to see the axes. |
| `f.deltaMs`, `f.nowMs` | Elapsed milliseconds and app-local time. Both exclude pauses. The first frame after resume has zero delta. Use unsigned subtraction across rollover. |
| `f.singleTap` | Confirmed after the 320 ms double-tap window. Good for an action that cannot be undone. |
| `f.doubleTap` | True on the second short release. It consumes both taps. |
| `f.pressed`, `f.held`, `f.released` | Debounced button state for immediate feedback. A press might become a hold. Reserve irreversible actions for confirmed gestures. |
| `f.redraw` | Reconstruct the entire view even without motion. The launcher or hardware recovery may have replaced the previous pixels. |

A **700 ms hold** always opens the launcher. Do not bind it as an app action. A reset or full sleep discards in-memory state. The device starts in the first registered app again. The app’s own object is the right place to keep a score, board or canvas.

## Drawing without stutter

The origin is top left, with coordinates 0–127. `s.clear()` and `s.plot(x,y)` mark the 2,048-byte framebuffer dirty. [Pixel.h](../firmware/ESPKeychain/Pixel.h) adds `pixel::dot`, `pixel::fill` and uppercase `pixel::text`. Pass `false` as the final ink argument to erase. Direct byte access uses `s.pixels[(y / 8) * 128 + x]`, bit `y % 8`. Set `s.dirty = true` after raw writes.

- **Spend the bus on motion.** The display driver compares the finished picture to its last copy. Clearing and redrawing the same walls in RAM is fine. Leave the screen untouched on idle frames. Updating four full-width eight-row strips took 12.87 ms on this board. At 60 updates/s that leaves about 3.8 ms for everything else.
- **Use elapsed time.** Tilt refreshes roughly every 8 ms while the bus is free. Loop cadence varies. Ink accumulates 8 ms steps and caps catch-up at 64 ms. A slow frame should never teleport a ball through a wall.
- **Share the hardware.** Avoid delays, blocking loops, direct Wire calls, raw button polling and separate sleep logic. Reserve USB input for `?` status and the opt-in benchmark. Wi-Fi is user-controlled. A future network app should check `hotspot::active()`, handle a disappearing peer and avoid blocking while it waits.
- **Check the build size.** The menu with Wi-Fi takes about 76% of the default 1,310,720-byte app slot. The Arduino build summary reports your actual size. Use small bitmaps, keep large arrays off the call stack and check free heap in Tests with and without Wi-Fi.

[Labyrinth](../firmware/ESPKeychain/Labyrinth.h) demonstrates a cached maze and collision tests. [Sand](../firmware/ESPKeychain/Sand.h) shows a dense simulation. Try the [frame calculator](https://wareabouts.github.io/ESPKeychain/firmware/Benchmarks.html) to see how page count changes the budget.

## Check before gifting

Run `python3 -B tests/run.py` from the project root with Python 3 and a C++17 compiler. It exercises controls, timing, game rules, the radio lifecycle with simulated hardware and Ink. Add your own checks beside [tests/ink.cpp](../tests/ink.cpp). Run `python3 -B tests/run.py --preview` for the bundled animations and `python3 -B design/build.py` to refresh the sketch ZIP and offline wiring study.

On the device, try a long hold mid-action, switch away and back, then check OFF, wake and another USB upload. If your game appears blank after returning, handle `f.redraw`. If the menu opens late, look for a long step in `update()`. If an object drifts while flat, inspect Tests → Live tilt before widening the dead zone.
