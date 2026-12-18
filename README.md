# ESPKeychain

**What can you make with 128 × 128 pixels, one button and gravity?**

A pocket-sized game platform built around a Seeed Studio XIAO ESP32-C6. Tilt it to pour sand, roll a marble, draw, squish a drop of jelly, line up a bullseye, pilot a starfighter or take a hairpin at speed. Add your own app with a C++ class and one entry in the launcher.

[**Try Ink in your browser**](https://wareabouts.github.io/ESPKeychain/) · [**Make an app**](docs/apps.md) · [**Explore the wiring**](https://wareabouts.github.io/ESPKeychain/Wiring.html) · [**Download the sketch**](https://wareabouts.github.io/ESPKeychain/firmware/ESPKeychain.zip)

> **Before uploading** — the default sketch now expects D1 HIGH in ON. [Rewire the slide for switched battery sensing](docs/battery.md) or set `KEYCHAIN_LEGACY_WIRING` to `1` in [PowerConfig.h](firmware/ESPKeychain/PowerConfig.h) for an original build that grounds D1.

| Sand | Labyrinth | Ink |
|:---:|:---:|:---:|
| ![1,024 grains flowing across the OLED](firmware/Sand-preview.png) | ![Marble rolling toward a flag](firmware/Labyrinth-preview.png) | ![A tilt sketch](firmware/Ink-preview.png) |
| **Jelly** | **Hunter** | **Orbit** |
| ![A squishy drop bouncing off walls](firmware/Jelly-preview.png) | ![Three timed shooting galleries](firmware/Hunter-preview.png) | ![A spaceship dodging enemies](firmware/Orbit-preview.png) |

*Previews captured from the firmware with simulated tilt and menu data.*

## Play

Slide ON to start Sand. **Hold the button for 0.7 seconds**, then release. **Tilt toward an icon and tap to select.** The four directions are Apps ↑, Best →, Wi-Fi ↓ and Settings ←. Tilt again on the next ring to pick any game, record table, Wi-Fi action or diagnostic. Lay it flat to keep the last selection. Double-tap to step back one level. From the first ring, double-tap resumes your game.

To reach Racing from Sand, hold and release, tilt up and tap Apps, then tilt toward the upper left and tap Racing. A press locks the highlighted icon while the console waits 320 ms for a possible second tap.

| Screen | Tap | Double-tap |
|---|---|---|
| Sand | Scatter the pile | Turn the OLED off or on while the simulation continues |
| Labyrinth | Toggle precision steering, skip the intro or advance after a win | Restart the current board |
| Ink | Lift or lower the pen | Clear the drawing |
| Jelly | Bounce away from the wall | Recenter the drop |
| Hunter | Start, fire at the crosshairs or retry | Two shots during play |
| Orbit | Start, fire, enter the next wave or retry | Two shots during play |
| Racing | Start, pause, resume, tow when prompted or retry | Return to course selection |
| Menu rings | Select the highlighted icon | Go up one level or resume from the main ring |
| Scoreboard | Next table in the group | Back to the selection ring |
| Diagnostic | Next instrument | Back to Settings |
| Sound | Change volume and hear a sample when enabled | Back to Settings |

All seven apps keep their place while you switch apps. Slide OFF puts the XIAO to sleep and disconnects the battery divider, screen and sensor. Wake or reset starts fresh. USB charging stays available.

**[Labyrinth](firmware/Labyrinth-boards.png)** has 16 courses. The markings on the marble rotate as you roll it. The clock starts when the ball is released and resets on each attempt. In **Hunter**, take on 32 moving targets across Ridge, Tide and Moon. Each stage lasts 20 seconds. A hit scores 10, 20 or 30 by stage, with 10 extra for the center. In **Orbit**, tilt left and right through eight waves. Watch for diving enemies and finish quickly for bonus points. Both shooters fire on each short release.

**[Racing](firmware/ESPKeychain/Racing.h)** runs in 3D on the XIAO. Nudge sideways to move one card. From **Ridge**, tilt right briefly for **Harbor** or hold right for half a second for **Mesa**. A steep tilt jumps to that end. The arrow fills as you hold, and the selection stays put when you straighten up.

**Tap at your preferred driving angle**. Each start or retry sets that pitch as neutral. Hold the device like a steering wheel if you like. Pause and tow keep your calibration. All four cars line up side by side. Lean on the gas during the 3–2–1 countdown. The clock starts at GO.

Tilt sideways to steer, forward for gas and back to brake. The **G** and **B** bars show your input. The hollow diamond on the map marks your car and dots mark your rivals. You steer every turn. Brake before the chevrons for a clean line.

**Try a drift.** Carry speed into a bend and keep some gas on as you turn. When the tail swings out, ease off and steer toward the slide. Look for tyre smoke on asphalt, grit on the shoulder and sparks when you clip a rival or the rail. You can brush the edge without losing much speed. The gravel slows you progressively as you go wider. A fast sideways slide into gravel can catch the wheels and tip the car over.

If you get stuck, wait for **TAP TO TOW** and tap once. You'll restart upright at the same point along the course. The clock keeps running.

### Leave your initials

| Racing | Enter a record | Explore the rings |
|:---:|:---:|:---:|
| ![Driving with a live minimap and gas and brake bars](firmware/Racing-preview.png) | ![Arrow pointing at letters on a tilt wheel](firmware/Scores-preview.png) | ![Tilt rings for apps, records, Wi-Fi and diagnostics](firmware/Games.png) |

**Tilt toward a letter and tap.** The arrow holds its position when you lay the screen flat. Pause briefly between letters. Double-tap to undo, or double-tap with no letters to return to Apps. The third confirmed letter saves the record. Tap to return to the game.

**Best** keeps the top five positive scores for each shooter, the five quickest three-lap times on each Racing course and the fastest successful attempt on each Labyrinth board. Tilt to choose a game. In Racing, tap to cycle through courses. Older times appear under Classic if present. For Labyrinth, choose a group of four boards. Names and records are stored locally in flash and survive sleep and reset. Erasing all flash removes them. A failed write keeps the entry on screen for another attempt.

### Battery, storage and sound

The **top right** of each menu estimates battery charge in 5% steps. **Settings → Power** shows millivolts. A brief low-battery icon warns you during play. If the game pauses with a charge prompt, **slide OFF and charge**. The display and meter lose power in OFF, so use the red charging LED. [How the meter and warnings work](docs/battery.md#reading-the-meter)

The **top left** of Apps shows the percentage of the firmware slot in use. **Settings → Storage** gives the used, total and free space in KiB. The separate NVS count tracks entries shared by scores, settings and system data. **Settings → System** shows working memory.

**Settings → Sound** starts at OFF. Tap to cycle through LOW, MED, HIGH and OFF. Hold to replay the two-note sample at the selected level. The console remembers the setting. All seven apps have effects, including the starting lights, skids and collisions in Racing. [Trace the optional piezo in 3D](https://wareabouts.github.io/ESPKeychain/Wiring.html#sound).

### Connections

**Local Wi-Fi** starts only when you select **Wi-Fi → Join**. Scan the code to join from one phone, or tap to see the network, password and IP. Choose **Wi-Fi → Stop** or hold on the details screen to stop. The access point shuts down on sleep or after ten minutes without a client. It provides a local network for future games, with no internet, game server or firmware upload service. Bluetooth LE and Matter are unused.

## Make something

Try the bundled [Ink](firmware/ESPKeychain/Ink.h), a tiny tilt sketchbook. Tap to lift the pen, draw a second shape, then double-tap to clear. The [app guide](docs/apps.md) walks through adding your own app, drawing pixels, reading motion and getting the timing right.

**A first challenge** — make a game someone can understand in one tilt and finish in a minute. Keep the background still and let a handful of moving pixels do the work. The [hardware benchmarks](https://wareabouts.github.io/ESPKeychain/firmware/Benchmarks.html) measure a 32 × 32 OLED write at 4.02 ms and a full rewrite at 51.31 ms.

## Parts

| Qty | Part | Notes |
|---:|---|---|
| 1 | [Seeed Studio XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/) | USB-C, 160 MHz, onboard charger |
| 1 | [1.5″ SH1107 OLED](https://goldenmorninglcd.com/oled-display-module/1.5-inch-128x128-sh1107-gme128128-01-iic/) | GME128128-01-IIC, 128 × 128, four-pin I²C |
| 1 | GY-521 with MPU-6050 | Tilt input on the shared I²C bus |
| 1 | MSS-22D18G2 slide switch | Two poles, two positions. Verify pinout and peripheral current |
| 1 | Normally open momentary button | D8 to ground. Check the case pocket before ordering |
| 1 | Protected 1S 3.7 V LiPo | Prototype size LP502030, 250 mAh. Check 4.2 V charge, charge current and radio peak load |
| 1 set | Insulated hookup wire, flexible leads, insulation, spacers and strain relief | Use a USB-C data cable for uploads |
| Optional | [Printed case](case/README.md), four M2 × 10 mm screws and keyring | First-fit design. Check the actual stack before printing |
| 1 set | Three ¼ W axial resistors (2 × 220 kΩ at 1%, 1 × 1 kΩ), a 100 nF radial ceramic capacitor and insulation | [Switched meter on D0 and rail discharge for D1](docs/battery.md). [Inspect in 3D](https://wareabouts.github.io/ESPKeychain/Wiring.html#parts) |
| Optional | 27 × 0.4 mm passive piezo disc, separate 1 kΩ ¼ W resistor R4, insulating rim pads and film | [D7 to the centre via R4, brass to GND](docs/hardware.md#optional-piezo) · [Back cover fit](case/README.md#piezo-on-the-back-cover) |

## Build the OLED version

[![Assembled rear and separated layers from the wiring study](docs/images/stack.png)](https://wareabouts.github.io/ESPKeychain/Wiring.html)

*Rear views from the wiring model. The three blue resistors and yellow capacitor below the switch form the sensing and discharge circuit. The right view shows the shared display and sensor posts. The [case model](https://wareabouts.github.io/ESPKeychain/case/Preview.html) shows the insulating divider under the battery.*

1. Read the [wiring and pack checks](docs/hardware.md). Start on USB with the pack isolated. Leave EN free. Keep USB-C, BOOT and RESET reachable.
2. Wire D4 to SDA, D5 to SCL, D8 to the button and D1 to the switched module supply. Verify [the meter midpoint](docs/battery.md#first-upload-and-meter-checks) before connecting D0. Follow the [rear wiring diagram](docs/images/wiring.svg) for both power rails and the two switch poles.
3. Open [ESPKeychain.ino](firmware/ESPKeychain/ESPKeychain.ino) with the whole sketch folder in Arduino IDE. Select **esp32 by Espressif Systems 3.3.12 → XIAO_ESP32C6**, USB CDC On Boot enabled and the default 4 MB partition layout. Slide ON, select the USB port and upload. No extra Arduino libraries are needed.
4. Try **Settings → Live tilt** and **Settings → Power** before closing the case. [Recover a blank screen or missing USB port](docs/hardware.md#troubleshooting).

[3D wiring](https://wareabouts.github.io/ESPKeychain/Wiring.html) · [Full-size fit sheet](https://wareabouts.github.io/ESPKeychain/Fit-check.html) · [Case preview](https://wareabouts.github.io/ESPKeychain/case/Preview.html) · [Printable parts](case/print) · [Test methods](firmware/Benchmarks.md) · [Dependency audit](DEPENDENCY-AUDIT.md)

### Round-screen experiment

The [V2 3D wiring study](https://wareabouts.github.io/ESPKeychain/Wiring.html#v2) maps a seven-pin 240 × 240 GC9A01 TFT to SPI while keeping the accelerometer and button. [Compare transfer times](docs/displays.md) before choosing a module. Download the [round model](ESPKeychain-round.glb) to check the layout against your own parts. The released sketch and enclosure target the square OLED.
