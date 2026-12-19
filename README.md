# ESPKeychain

**What can you make with 128 × 128 pixels, one button and gravity?**

A pocket-sized game platform built around a Seeed Studio XIAO ESP32-C6. Tilt it to pour sand or water, roll a marble, draw, squish a drop of jelly, line up a bullseye, pilot a starfighter, take a hairpin at speed or survive a swarm. Add your own app with a C++ class and one entry in the launcher.

[**Try Ink in your browser**](https://wareabouts.github.io/ESPKeychain/) · [**Make an app**](docs/apps.md) · [**Explore the wiring**](https://wareabouts.github.io/ESPKeychain/Wiring.html) · [**Download the sketch**](https://wareabouts.github.io/ESPKeychain/firmware/ESPKeychain.zip)

> **Before uploading** — the default sketch now expects D1 HIGH in ON. [Rewire the slide for switched battery sensing](docs/battery.md) or set `KEYCHAIN_LEGACY_WIRING` to `1` in [PowerConfig.h](firmware/ESPKeychain/PowerConfig.h) for an original build that grounds D1.

| Flow | Labyrinth | Ink |
|:---:|:---:|:---:|
| ![Sand melting into liquid on the OLED](firmware/Sand-preview.png) | ![Marble rolling toward a checkered cup](firmware/Labyrinth-preview.png) | ![A tilt sketch](firmware/Ink-preview.png) |
| **Jelly** | **Hunter** | **Orbit** |
| ![A squishy drop bouncing off walls](firmware/Jelly-preview.png) | ![Three timed shooting galleries](firmware/Hunter-preview.png) | ![A spaceship dodging enemies](firmware/Orbit-preview.png) |

| **Racing** | **Swarm** | **Flow controls** |
|:---:|:---:|:---:|
| ![A race on Ridge](firmware/Racing-preview.png) | ![Lantern keeper fighting a horde](firmware/Swarm-preview.png) | ![Particle and material settings](firmware/Flow-controls.png) |

*Firmware frames with simulated tilt, menu data and a 3 mm corner radius.*

## Play

Slide ON to start **Flow** with 1,024 grains. **Hold the button for 0.7 seconds**, release and hold the screen still at a comfortable angle. When the bar fills, tilt to aim and tap to open a tile. Double-tap to go back.

On the main menu, **Apps** and **Best** are on top, **Wi-Fi** and **Settings** below, with sound controls across the bottom. Apps fill each row from the left. Find **Racing** at bottom left and **Swarm** beside it. The empty corner is yours to fill.

**Choose your play angle.** After selecting an app, hold it still for about a second. Even upright works. Tap to set neutral manually or double-tap to cancel. Your game and the initials keyboard share this angle. The main menu centers separately each time you open it, so you can adjust sound or brightness without changing your steering.

| Screen | Tap | Double-tap |
|---|---|---|
| Flow | Open material controls | Melt the pile into water or freeze it back into grains |
| Labyrinth | Toggle precision steering, skip the intro or advance after a win | Restart the current board |
| Ink | Lift or lower the pen | Clear the drawing |
| Jelly | Bounce away from the wall | Recenter the drop |
| Hunter | Start, fire at the crosshairs or retry | Two shots during play |
| Orbit | Start, fire, enter the next wave or retry | Two shots during play |
| Racing | Start, pause, resume, tow when prompted or retry | Return to course selection |
| Swarm | Start, pulse, pick an upgrade or advance | Two taps, subject to pulse recharge |
| Menu tiles | Select the highlighted tile | Go up one level or resume play from the main menu |
| Scoreboard | Next table in the group | Back to the game or board choices |
| Diagnostic | Next instrument | Back to Settings |
| OLED | Choose brightness or open the test pattern | Back to Settings |
| Sound | Choose volume, toggle music or test the piezo | Back to the previous menu |

All eight apps keep their place while you switch apps. Slide OFF puts the XIAO to sleep and disconnects the battery divider, screen and sensor. Wake or reset starts fresh. USB charging stays available.

**[Swarm](firmware/ESPKeychain/Swarm.h)** puts you in charge of a lantern keeper. Tilt to weave through enemies. Your lantern fires automatically. Tap when the pulse is ready to blast nearby foes and clear incoming shots. Gather gems to level up, then tilt up, center or down and tap to take one of three upgrades. Stack 14 kinds of gear, from orbiting blades to lightning. Defeat the Stag in the Grove, the Wraith in the Ruins and the Queen in the Hive. Your gear travels with you.

**Flow** has separate settings for sand and water. Tap to pause, then aim and tap a bar to change particle count, friction or viscosity. Choose **Scatter** or **Splash** to stir things up. Choose **Resume** or double-tap to return. Double-tap during play to switch materials. Each material remembers its settings until sleep or reset.

**Jelly** simulates 37 points that attract and repel one another. Try slamming the drop into a wall at an angle, then coax the pieces back together. **Ink** lifts or lowers the pen as soon as you release the button.

**[Labyrinth](firmware/Labyrinth-boards.png)** has 16 courses. Roll past the plain holes into the checkered cup. The clock starts when the ball is released and resets on each attempt. In **Hunter**, take on 32 moving targets across Ridge, Tide and Moon. Each stage lasts 20 seconds. Tilt to shift perspective. A hit scores 40 at dead center and loses four points per pixel out to eight points at the rim in every scene. In **Orbit**, tilt left and right through eight waves. Watch for diving enemies and finish quickly for bonus points. The screen shakes and tears briefly when you lose a life. Both shooters fire on each short release.

**[Racing](firmware/ESPKeychain/Racing.h)** runs in 3D on the XIAO. Nudge sideways to move one card. From **Ridge**, tilt right briefly for **Harbor** or hold right for half a second for **Mesa**. A steep tilt jumps to that end. The arrow fills as you hold, and the selection stays put when you straighten up.

**Tap at your preferred driving angle**. Each start or retry centers both steering and pedals. Hold the device like a steering wheel if you like. Pause and tow keep your calibration. All four cars line up side by side. Lean on the gas during the 3–2–1 countdown and listen to the revs rise. The clock starts at GO.

Tilt sideways to steer, forward for gas and back to brake. The **G** and **B** bars show your input. The hollow diamond on the map marks your car and dots mark your rivals. You steer every turn. Brake before the chevrons for a clean line.

**Try a drift.** Carry speed into a bend and keep some gas on as you turn. When the tail swings out, ease off and steer toward the slide. Look for tyre smoke on asphalt, grit on the shoulder and sparks when you clip a rival or the rail. You can brush the edge without losing much speed. The tyres make a rougher sound on gravel. Listen for brake squeal, metal scrapes against the rail and heavier hits on hard contact. A fast sideways slide into gravel can catch the wheels and tip the car over.

If you get stuck, wait for **TAP TO TOW** and tap once. You'll restart upright at the same point along the course. The clock keeps running.

### Leave your initials

| Set the volume | Enter a record | Aim at a tile |
|:---:|:---:|:---:|
| ![Music toggle and volume bars](firmware/Sound-controls.png) | ![Crosshairs typing initials on a QWERTY keyboard](firmware/Scores-preview.png) | ![Crosshairs selecting apps, records, Wi-Fi and diagnostics](firmware/Games.png) |

**Aim at a letter and tap.** The keyboard takes the highlighted letter on release and frees the cursor immediately. Double-tap to undo. After the third letter, tap to save or double-tap to edit. With no letters entered, double-tap to skip the record and continue playing. Labyrinth advances to the next board. Tap after saving to continue.

**Best** keeps the top five positive scores in Hunter, Orbit and Swarm, the five quickest three-lap times on each Racing course and the fastest successful attempt on each Labyrinth board. Tilt to choose a game. In Racing, tap to cycle through courses. Older times appear under Classic if present. For Labyrinth, choose a group of four boards. Names and records are stored locally in flash and survive sleep and reset. Erasing all flash removes them. A failed write keeps the entry on screen for another attempt.

### Battery, storage and sound

The **top right** of each menu estimates battery charge in 5% steps. **Settings → Power** shows millivolts. A plug inside the battery means a USB data host is active. Wall chargers can go undetected. Use the red LED to check charging. A brief low-battery icon warns you during play. If the game pauses with a charge prompt, **slide OFF and charge**. The display and meter lose power in OFF, so use the red charging LED. [How the meter and warnings work](docs/battery.md#reading-the-meter)

The **top left** of Apps shows the percentage of the firmware slot in use. **Settings → Space** gives the used, total and free space in KiB. The separate NVS count tracks entries shared by scores, settings and system data. **Settings → System** shows working memory.

Open **Settings → OLED** for five brightness levels. Aim at a bar and tap to save it. **Test Pattern** opens the display check.

Tap the **volume and music strip** on the main menu or open **Settings → Sound**. Tap the crossed speaker to mute, or choose a rising bar for **Low**, **Med** or **High**. Tap **Test** to hear the current level. Volume starts muted. Music starts enabled and plays once you raise the volume. Tap **Music** for effects only. Both settings survive a restart.

All eight apps have effects. Try flipping a settled pile in Flow, listening to the marble speed up in Labyrinth or squashing Jelly into a wall. Hunter, Orbit, Swarm and Racing play chiptunes during a round. In Racing, short notes share the piezo with engine pulses and yield to collisions. [Trace the optional piezo in 3D](https://wareabouts.github.io/ESPKeychain/Wiring.html#sound).

### Connections

From **Wi-Fi**, pick **Host** to make a local network or **Join** to connect the keychain to a router. **Details** shows the active connection. Choose **Stop** before switching modes. Slide OFF and the low-battery pause both shut down Wi-Fi.

**Host** displays a QR code for one phone. Tap to see the temporary network name, password and IP address. The hotspot shuts down after ten minutes without a client. It provides a local link for future games, with no internet sharing, game server or firmware upload service. Bluetooth LE and Matter are unused.

**Join** supports 2.4 GHz WPA2 or WPA3 Personal networks. Open and enterprise networks are unsupported.

1. Aim and tap to type the exact network name (1–32 bytes), then choose **Next**. Enter the masked password (8–63 characters) and choose **Join**.
2. The keyboard covers all 95 printable ASCII characters. Use the arrow key to toggle case, **#+=** for symbols, **Space** for spaces and backspace to delete. Double-tap in Password to edit the name.
3. Allow up to 20 seconds for an IP address. Double-tap to cancel a pending connection. If joining fails, tap **Edit** to correct the existing fields and retry. [Wi-Fi troubleshooting](docs/hardware.md#troubleshooting)

![Typing a sample network name and masked password with the tilt keyboard](firmware/Keyboard-preview.png)

After connecting, tap to return to Wi-Fi. The connection stays active while you play. The form clears on success or exit. The Wi-Fi driver keeps credentials in RAM only. If the link drops, choose **Join** and enter the details again.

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
4. Try **Settings → Tilt** and **Settings → Power** before closing the case. [Recover a blank screen or missing USB port](docs/hardware.md#troubleshooting).

[3D wiring](https://wareabouts.github.io/ESPKeychain/Wiring.html) · [Full-size fit sheet](https://wareabouts.github.io/ESPKeychain/Fit-check.html) · [Case preview](https://wareabouts.github.io/ESPKeychain/case/Preview.html) · [Printable parts](case/print) · [Test methods](firmware/Benchmarks.md) · [Dependency audit](DEPENDENCY-AUDIT.md)

### Round-screen experiment

The [V2 3D wiring study](https://wareabouts.github.io/ESPKeychain/Wiring.html#v2) maps a seven-pin 240 × 240 GC9A01 TFT to SPI while keeping the accelerometer and button. [Compare transfer times](docs/displays.md) before choosing a module. Download the [round model](ESPKeychain-round.glb) to check the layout against your own parts. The released sketch and enclosure target the square OLED.
