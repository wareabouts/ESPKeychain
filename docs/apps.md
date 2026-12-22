# Make your first app

**The prompt** — design a one-minute game that fits on a keyring. Tilt is your joystick. One physical button gives you a tap and a double-tap. You have 16,384 pixels, each either on or off. What would you keep on screen if moving every pixel cost you three frames?

[Play Thimble](https://alexfiel.com/Thimble/) · [Play with Ink](https://wareabouts.github.io/ESPKeychain/) · [Source](../firmware/ESPKeychain/Ink.h) · [Input and drawing types](../firmware/ESPKeychain/Keychain.h) · [Launcher](../firmware/ESPKeychain/Launcher.h)

## Start with Ink

Ink is already installed. Hold D8 for 0.7 seconds and release. Hold still while the menu centers, then tilt to aim the crosshairs at **Apps** in the upper left and tap. Then tap **Ink** in the upper right. Tilt sets the position of the sight, just as in Hunter. When the centering bar appears, hold the device at your preferred play angle. Pressing D8 locks the highlighted tile until the single tap resolves or a double-tap takes you back.

Draw a line, lift the pen with a tap and move across the page. Tap again to draw. A double-tap erases the page. Switch away and back to check that your drawing survived.

An app is one instance of a C++ class derived from `keychain::Game`. It lives in RAM alongside the other apps. You build the entire sketch and upload it over USB. First [match PowerConfig.h to the switch](battery.md#match-the-sketch-to-the-switch). The launcher pauses inactive apps, remembers their clocks and reserves a long hold for navigation.

## Add your own app

1. Download the [sketch ZIP](https://wareabouts.github.io/ESPKeychain/firmware/ESPKeychain.zip), extract it and open `ESPKeychain.ino`. Keep all the files together. Add a tab named `Sight.h` in that folder and paste in the example below.
2. Add the following just above `Sand sand;` in the sketch.

   ```cpp
   #include "Sight.h"
   Sight sight;
   ```

3. Add one line at the end of the existing `apps[]` array, after `screenShow`. The first entry is the boot app. Keep titles uppercase and aim for six characters to fit a three-column tile. The third field describes the tap action. Without a fourth field for an icon, the tile shows the title’s first letter.

   ```cpp
   {sight, "SIGHT", "SIZE"},
   ```

4. Use Arduino IDE with **esp32 by Espressif Systems 3.3.12**, **XIAO_ESP32C6**, **4 MB** flash and **USB CDC On Boot → Enabled**. Keep the bundled [flash layout](#flash-layout) and **Erase All Flash Before Sketch Upload → Disabled**. Slide ON and upload the whole sketch over USB-C. If USB disappears, use the [recovery steps](hardware.md#usb-uploads-with-the-case-closed).
5. Open **Apps → More**. The second page starts with **DOGFIGHT**, **GINO** and **SCREEN**. Your new **SIGHT** tile starts the next row on the left. The launcher fills rows in registration order. Up to nine apps fit on one page. With ten or more, each page holds eight apps and a page switch at bottom right.

## The smallest useful loop

Tilt aims a cursor, a tap toggles its size and a double-tap restores the small cursor.

Paste this whole block into `Sight.h`. The launcher calls `update()` repeatedly. Each call reads one snapshot of the controls, decides whether the picture needs to change and returns control to the launcher.

```cpp
#pragma once           // Skip repeat includes while compiling one source file.
#include "Keychain.h"  // The Game interface, input Frame and Screen buffer.
#include "Pixel.h"     // Drawing helpers such as pixel::fill().
#include "Bezel.h"     // The rounded opening in Thimble's case.

// Inherit from Game so the launcher can run Sight like any other app.
class Sight final : public keychain::Game {
  // These fields survive between calls. Remember the last position we drew
  // and the size the player picked. No pixel has coordinate -1, so the
  // first valid position always counts as a move.
  int x = -1, y = -1;
  bool large = false;

  // Map one axis of tilt directly to a position. At rest, g is near zero
  // and the cursor sits near the center. At +0.5 g it moves 30 pixels.
  // Increase 60 if you want less wrist movement to cover the same distance.
  static int target(float g) {
    int p = 64 + int(g * 60);

    // Pixels run from 0 to 127. Leave three on each side for the largest
    // cursor, so its center can range from 3 to 124.
    return p < 3 ? 3 : p > 124 ? 124 : p;
  }

 public:
  // Read input through f and draw into s. Both are passed by reference,
  // so each frame can reuse the same 2 KB screen buffer.
  void update(const keychain::Frame& f, keychain::Screen& s) override {
    // Wait for a confirmed single tap. Acting on the first release of a
    // double-tap would briefly enlarge the cursor before shrinking it.
    if (f.singleTap) large = !large;
    if (f.doubleTap) large = false;

    // Positive X points right and positive Y points down. Work out the
    // next position before overwriting the last one.
    int nx = target(f.gravityX), ny = target(f.gravityY);

    // The straight edges are safe, but the case covers part of each corner.
    // Adjust both coordinates in place. 1 means whole pixels and 3 reserves
    // room to grow the cursor without moving its center when the player taps.
    bezel::keepInside(nx,ny,1,3);

    // Skip an unchanged frame to save drawing and OLED traffic. A tap can
    // resize a stationary cursor. After a menu, f.redraw asks us to
    // rebuild the picture because the menu used the same screen buffer.
    if (!f.redraw && !f.singleTap && !f.doubleTap && nx == x && ny == y) return;
    x = nx;
    y = ny;

    // Clear the old square so it leaves no trail. fill() takes the top-left
    // corner, width and height. Count r pixels on each side plus the center
    // pixel to get a 3 x 3 or 7 x 7 square.
    const int r = large ? 3 : 1;
    s.clear();
    pixel::fill(s, x-r, y-r, 2*r+1, 2*r+1);
  }
};
```

**Try it.** Hold Thimble still, tap once and wait for the square to grow. Tilt toward a corner, then double-tap. The square should shrink around the same center. Open the menu and return to Sight without tilting. The square reappears because `f.redraw` bypasses the early return.

## Follow a frame through a game

Pick one visible action and trace it from `update()` to the pixels. A **tick** advances the game by a small slice of time. A **frame** shows the result. If a frame arrives late, a game can take several short ticks before drawing once.

| Try this in [Thimble](https://alexfiel.com/Thimble/) | Follow the code |
|---|---|
| Hold a slight tilt in [Ink](../firmware/ESPKeychain/Ink.h). | Compare `move()` with Sight's `target()`. Ink adds a little distance every tick. Sight picks a position directly. Read the end of `update()` to see why lifting the pen leaves the page intact. |
| Jump through a ledge in [Gino](../firmware/ESPKeychain/Gino.h). | Follow the feet in `step()` as they cross the ledge going up and coming down. Then find the camera offset in `playfield()`. Moving the camera changes where you draw a ledge while its collision tests stay in world coordinates. |
| Fire in [Orbit](../firmware/ESPKeychain/Orbit.h) and [Swarm](../firmware/ESPKeychain/Swarm.h). | In Orbit, follow a laser slot from `shoot()` through `advanceLasers()`. In Swarm, follow `step()` into `fire()` and `missiles()` to see how automatic targeting works. |
| Roll into a wall in [Labyrinth](../firmware/ESPKeychain/Labyrinth.h). | Follow `accelerate()`, `roll()` and `collide()`. Compare the component of velocity pointing into the wall with the component running along it. |
| Pour sand, then double-tap for water in Flow. | [Sand](../firmware/ESPKeychain/Sand.h) checks whether a grain can enter another cell. [Liquid](../firmware/ESPKeychain/Liquid.h) uses nearby parcels to spread pressure and share velocity. Look for `freeCell()` and `neighbours()`. |
| Stretch [Jelly](../firmware/ESPKeychain/Jelly.h) until it tears. | Compare `springs()` with `render()`. Nearby points exchange forces, then the display draws a smooth outline from their combined influence. |
| Tilt across a scene in [Hunter](../firmware/ESPKeychain/Hunter.h). | Start in `project()` and compare the shift of two points at different depths. Find the same perspective divide in `cube()` in [Screen](../firmware/ESPKeychain/ScreenShow.h). |
| Bank in [Dogfight](../firmware/ESPKeychain/Dogfight.h). | Follow a world point through `camera()` and `project()`. Watch which axis measures distance in front of the pilot and where the horizon gets its angle. |
| Turn hard in [Racing](../firmware/ESPKeychain/Racing.h). | Trace `advance()` through the [physics step](../firmware/ESPKeychain/RacePhysics.h) into [tyre grip](../firmware/ESPKeychain/RaceDynamics.h). Then follow one triangle through the [renderer](../firmware/ESPKeychain/RaceRenderer.h) to see which car covers the other. |

## What the runtime gives you

| Field or callback | Contract |
|---|---|
| `begin()` | Optional initialization on first launch. A return from the menu resumes the existing object. |
| `update(f, s)` | Do one short step and return. The runtime reads the sensor, debounces D8, transfers changed pixels and handles sleep. |
| `resetProgress()` | Optional hook for clearing cached unlocks after the player confirms a progress reset. |
| `celebrate(s, elapsed)` | Optional result animation during the brief delay before initials entry. Racing uses elapsed milliseconds to draw confetti. |
| `f.gravityX`, `f.gravityY` | Downhill vector in g relative to the play angle. Positive right and down on the glass. Try a ±0.04 g dead zone. Use Settings to see the axes. |
| `f.accelX`, `f.accelY`, `f.accelZ` | GY-521 sensor axes in g. The launcher maps negative Y and negative X to downhill X and Y on the display. |
| `f.gyroX`, `f.gyroY`, `f.gyroZ` | Angular rate in degrees per second on sensor axes. Override `bool needsGyro() const override { return true; }` to request gyro power. Wait for `f.gyroReady` before using the sample. |
| `f.relativeTilt` | True after centering. The launcher rotates gravity into the play frame and leaves raw sensor axes intact. |
| `f.tapReleased` | Immediate short release. Use this alone for rapid fire. A quick pair generates two releases, the second also sets `doubleTap`. |
| `f.deltaMs`, `f.nowMs` | Elapsed milliseconds and app-local time. Both exclude pauses. The first frame after resume has zero delta. Use unsigned subtraction across rollover. |
| `f.singleTap` | Confirmed after the 320 ms double-tap window. Good for an action that cannot be undone. |
| `f.doubleTap` | True on the second short release. It consumes both taps. |
| `f.pressed`, `f.held`, `f.released` | Debounced button state for immediate feedback. A press might become a hold. Reserve irreversible actions for confirmed gestures. |
| `f.scoreClosed` | The score overlay just closed. Advance to the next board here without passing the dismissing tap to the game. |
| `f.redraw` | Reconstruct the entire view even without motion. The launcher or hardware recovery may have replaced the previous pixels. |

A **700 ms hold** in an app opens the launcher. Do not bind it as an app action. A reset or full sleep discards in-memory state. The device starts in the first registered app again. The app’s own object is the right place to keep a score, board or canvas.

**Try combining gestures.** [Gino](../firmware/ESPKeychain/Gino.h) jumps on the first short release. A quick second release adds a Spark shockwave. The jump feels immediate because both actions share the same beginning. [Dogfight](../firmware/ESPKeychain/Dogfight.h) uses each release to start a three-round burst and spaces the shots over several updates. [Screen](../firmware/ESPKeychain/ScreenShow.h) waits for a confirmed single tap to cycle effects so double-tapping returns directly to the gallery.

The boot app starts with natural gravity. A long hold opens a separate centering step for the main menu. Returning via Back restores the game’s original reference. On selection, [PlayAngle](../firmware/ESPKeychain/PlayAngle.h) allows 480 ms for the player to relax the selection tilt, then averages a steady 320 ms interval. [Racing](../firmware/ESPKeychain/Racing.h) overrides `centerOnPress()` on its start and retry screens. A confirmed tap uses the orientation at button down. The steering calculation separates wheel twist from pedal pitch when playing upright.

## Game sounds

Call `f.play(keychain::Cue::Squish);` when the ball hits a wall. A new effect replaces the previous one on the single channel, so trigger once on impact. [Jelly](../firmware/ESPKeychain/Jelly.h) groups hits along its rim into one sound. [Labyrinth](../firmware/ESPKeychain/Labyrinth.h) counts distance traveled to time each rolling tick. See the [list of cues](../firmware/ESPKeychain/Keychain.h).

The runtime handles timing, the D7 [piezo](hardware.md#optional-piezo), mute and sleep. Keep updating the game while notes play. To add music, follow the `soundtrack()` override in [Hunter](../firmware/ESPKeychain/Hunter.h) or [Orbit](../firmware/ESPKeychain/Orbit.h). Return `keychain::Song::Silent` outside play. Effects take priority over the melody.

[Racing](../firmware/ESPKeychain/Racing.h) leaves music off and passes speed, throttle, tyre contact, slip and contact strength to `f.motor` when available. [DriveSound](../firmware/ESPKeychain/DriveSound.h) smooths one engine pitch, adds gentle vibrato on gravel and bends the note down on impact. Noise for shots and water uses an independent random sequence so muting never changes a game's physics.

Volume starts at OFF. Tap the strip at the bottom of the main menu or open **Settings → More → Sound**. Pick one of the three rising bars and tap **Test**. **Music** toggles the soundtrack separately and defaults to on. Both choices persist. Screen, previews and benchmarks run silently.

## Saving records

Hunter, Orbit, Swarm, Dogfight and Gino call `reportScore(points)` once at the end of a run. [Labyrinth](../firmware/ESPKeychain/Labyrinth.h) calls `reportScore(milliseconds, zeroBasedBoard)` after reaching the checkered cup. [Racing](../firmware/ESPKeychain/Racing.h) shows each split as you pass under the arch and calls `reportScore(milliseconds, zeroBasedCourse)` after three laps. Each course keeps five times in ascending order. The earlier assisted times stay under Classic. A zero value skips the entry. Keep drawing the result screen until the player chooses to continue. The launcher pauses the game, handles the three-letter keyboard for qualifying results, and sends a redraw on return.

The fifth app registration field selects a `Scores::Table`. Its default, `None`, leaves records disabled. To give a new game a separate table, extend [Scores.h](../firmware/ESPKeychain/Scores.h) with a distinct table identifier, page, ranking rule and versioned storage key. Update the Best tile labels and counts in [MenuArt.h](../firmware/ESPKeychain/MenuArt.h) and the page mapping in [Launcher.h](../firmware/ESPKeychain/Launcher.h). Reusing another game's key would mix their leaderboards. Simulate the flow and a failed write with [the score tests](../tests/scores.cpp).

**Save unlocks separately.** [Swarm](../firmware/ESPKeychain/Swarm.h) grants Ruins after 60 seconds in Grove and Hive after 120 seconds in Ruins. It stores the highest unlocked stage in the `progress` namespace of nonvolatile storage (NVS). It writes when an arena opens, so the player can carry on surviving or switch off without waiting for the run to end. On a failed save, the new arena stays open in RAM and the game offers a retry. [The Swarm tests](../tests/swarm.cpp) exercise that path, overlapping bosses and long runs.

**Settings → More** has two independent resets. **Runs** restarts the games that keep scores and clears stage unlocks. **Scores** removes leaderboard entries from the `arcade` namespace. Both preserve font, sound, brightness and saved networks. Leave the private `wifiSaved` namespace alone. Never attach a flash dump to a bug report. Tap to cancel or start a new hold to confirm. When adding saved progress, give your app its own key, include it in `Launcher::resetRuns()` and clear the in-memory copy in `resetProgress()`. Test both resets with a record and an unlock present.

## Flash layout

The XIAO has **4 MiB** of flash. The sketch’s [partitions.csv](../firmware/ESPKeychain/partitions.csv) reserves two **1,920 KiB** (1.875 MiB) firmware slots. The launcher, all games and all compiled assets must fit together in one slot. Each slot gains **640 KiB** over the old 1,280 KiB layout. The [wireless updater](updates.md) writes another complete firmware image to the second slot. An official image replaces any custom games in your local build. For a fork, publish a separate signed channel or keep using USB.

For the first upload with this layout, **keep `partitions.csv` beside `ESPKeychain.ino` and upload the full sketch** so the board gets the new partition table. The bundled table keeps NVS at `0x9000` with size `0x5000`, preserving the location of records and settings. Leave **Erase All Flash Before Sketch Upload** disabled. The SPIFFS region moves and shrinks to 128 KiB. Back up any custom files there before migrating. The bundled games keep their saves in NVS.

The Arduino board profile may still report a **1,310,720-byte** limit. To check a build against the actual **1,966,080-byte** slot with Arduino CLI and the same board package, run this from the repository root.

```sh
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6:CDCOnBoot=cdc \
  --build-property upload.maximum_size=1966080 firmware/ESPKeychain
```

The flag sets the build size check. The CSV sets the addresses on the device. If the sketch exceeds 1,966,080 bytes, reduce compiled assets or remove unused apps before uploading.

## Drawing without stutter

The 3 mm case corners cover about 14.3 pixels of the 26.86 mm active square. [Bezel.h](../firmware/ESPKeychain/Bezel.h) rounds up to 15. At each row, keep important pixels from `bezel::inset(y)` through `127 - bezel::inset(y)`. For a seven-pixel font at y = 2 or 118, leave eight pixels on each side. The preview generator masks the openings so you can check a frame before uploading.

The origin is top left, with coordinates 0–127. `s.clear()` and `s.plot(x,y)` mark the 2,048-byte framebuffer dirty. [Pixel.h](../firmware/ESPKeychain/Pixel.h) adds `pixel::dot`, `pixel::fill` and uppercase `pixel::text`. Pass `false` as the final ink argument to erase. Direct byte access uses `s.pixels[(y / 8) * 128 + x]`, bit `y % 8`. Set `s.dirty = true` after raw writes.

- **Use the player’s font.** Use `pixel::text(s, 7, 42, "READY", 2)` for left-aligned text and `pixel::center(s, 42, "READY", 2)` for a centered title. Scale 1 uses the small pixel font. Scales 2, 3 and 4 follow Settings → More → Font, at 14, 21 and 28 px. Budget the same width as Pixel. Both bitmap families together take about 11.7 KiB of flash. [The generator](../design/fonts.swift) uses macOS Core Text on the supplied Gabarito and Gaegu files. [Font credits and license](../firmware/ESPKeychain/Font-Licenses.txt)
- **Spend the bus on motion.** The display driver compares the finished picture to its last copy. Clearing and redrawing the same walls in RAM is fine. Leave the screen untouched on idle frames. Updating four full-width eight-row strips took 12.87 ms on this board. At 60 updates/s that leaves about 3.8 ms for everything else.
- **Use elapsed time.** Tilt refreshes roughly every 8 ms while the bus is free. Loop cadence varies. Ink accumulates 8 ms steps and caps catch-up at 64 ms. A slow frame should never teleport a ball through a wall.
- **Share the hardware.** Avoid delays, blocking loops, direct Wire calls, raw button polling and separate sleep logic. Reserve USB input for `?` status and the opt-in benchmark.
- **Handle a lost link.** Players choose [Host or Join](../README.md#connections). The [console](../firmware/ESPKeychain/Console.h) reports `MenuServices::Wifi::Ready` for a hotspot and `Connected` after joining a router and receiving an IP address. Pass your app a status provider if it needs to distinguish the two. Check for a lost peer, keep frames moving and offer a return to Wi-Fi if the connection drops.
- **Check the build size.** The Apps meter shows the percentage of the current slot in use, rounded down. Settings → Space shows free space in KiB and counts NVS entries separately. Recheck your build after adding assets. Use small bitmaps, keep large arrays off the call stack and check free heap in Settings → System with and without Wi-Fi.

[Screen](../firmware/ESPKeychain/ScreenShow.h) uses the same drawing functions in its six live previews and the full-screen display. Try changing the Cube rotation speed in one place and watching both views. [Labyrinth](../firmware/ESPKeychain/Labyrinth.h) demonstrates a cached maze and collision tests. Flow switches between a [grid of grains](../firmware/ESPKeychain/Sand.h) and [up to 192 liquid parcels](../firmware/ESPKeychain/Liquid.h). Try the [frame calculator](https://wareabouts.github.io/ESPKeychain/firmware/Benchmarks.html) to see how page count changes the budget.

### Building a 3D scene

[Racing](../firmware/ESPKeychain/Racing.h) keeps simulation and drawing separate. [RacePhysics.h](../firmware/ESPKeychain/RacePhysics.h) advances all four cars every 16 ms of game time. Only rivals aim at points on the track. To make a new course, start with the sixteen plan-view knots and matching heights in `Track`. Leave space on either side of the opening straight for the starting grid.

[RaceDynamics.h](../firmware/ESPKeychain/RaceDynamics.h) stores heading and velocity separately so a car can slide sideways. The front and rear axles each share grip between turning, acceleration and braking. Try changing the drive split in `integrate()` and repeating the [countersteering test](../tests/race_physics.cpp). The model combines motion in the ground plane with vertical suspension travel and body roll. Gravel resists sideways tyre motion below the centre of mass. That force can lift a wheel, and gravity and contact with the doors and roof decide where the car settles. The angle check in `tipped()` is for the warning and tow prompt.

[RaceParticles.h](../firmware/ESPKeychain/RaceParticles.h) keeps 20 tyre particles and 12 impact sparks in separate rings, using 1,164 bytes. Spawn particles in the physics step. Rendering the same frame twice must leave the simulation and its random sequence unchanged.

The [car](../firmware/ESPKeychain/RaceCar.h) and [scenery](../firmware/ESPKeychain/RaceScenery.h) use local coordinates in metres. X points right, Y points up and Z points forward. [RaceModels.h](../firmware/ESPKeychain/RaceModels.h) turns the faces into indexed meshes at compile time. The [renderer](../firmware/ESPKeychain/RaceRenderer.h) transforms each shared vertex once and depth-tests both black and white surfaces. Its 128 × 106 array of 16-bit depths costs 27,136 bytes. Keep it inside a persistent app object, off the loop stack.

[Drive all three courses](../tests/racing.cpp) with scripted inputs on the desktop or [measure the hardware](../firmware/Benchmarks.md#3d-racing). The animated preview uses 40 ms steps. Your board's actual cadence depends on the visible geometry and how many pixels change.

## Check before gifting

Run `python3 -B tests/run.py` from the project root with Python 3 and a C++17 compiler. It exercises controls, timing, game rules, the radio lifecycle with simulated hardware and Ink. Add your own checks beside [tests/ink.cpp](../tests/ink.cpp). Run `python3 -B tests/run.py --preview` for the bundled animations and `python3 -B design/build.py` to refresh the sketch ZIP and offline wiring study.

On the device, try a long hold mid-action, switch away and back, then check OFF, wake and another USB upload. If your game appears blank after returning, handle `f.redraw`. If the menu opens late, look for a long step in `update()`. If an object drifts while flat, inspect Settings → Tilt before widening the dead zone.
