# Build the OLED keychain

[Parts](../README.md#parts) · [Interactive wiring](https://wareabouts.github.io/ESPKeychain/Wiring.html) · [Printable fit sheet](https://wareabouts.github.io/ESPKeychain/Fit-check.html) · [Case](../case/README.md) · [Battery sensing](battery.md)

**Upgrading a keychain that grounds D1 in ON?** Follow the [rewire and first upload guide](battery.md) or select the original switch in [PowerConfig.h](../firmware/ESPKeychain/PowerConfig.h). The two circuits use opposite wake levels.

Start with the pack disconnected and USB unplugged. Build and test on USB before adding a cell. Slide OFF requests sleep and disconnects peripheral power. It leaves the XIAO and charging path connected to the cell.

![Rear wiring from the fit sheet](images/wiring.svg)

## Stack and pin map

Lay the OLED on a clean, soft surface with the glass down and the header at the top. Keep the XIAO shield facing you and USB-C on the right. Place the GY-521 with its chips facing the display. Its bare side and pin labels face you.

| Rear view, left to right | Pin sequence |
|---|---|
| OLED posts | **VCC · GND · SCL · SDA** |
| GY-521 | **VCC · GND · SCL · SDA** · XDA · XCL · AD0 · INT |
| XIAO upper edge | D6 · **D5 · D4** · D3 · D2 · **D1** · **D0** |
| XIAO lower edge | **D7** · **D8** · D9 · D10 · **3V3 · GND** · VBUS |

Only the first four GY-521 holes use the OLED posts. The XIAO sits on its own ledges, shifted one column right. **The shared GND post lines up with D6, a UART output. Do not bridge them.** Use the printed marks on the actual boards to check every connection, especially if viewing the underside.

| Connection | Destination | Approximate routed length |
|---|---|---|
| Shared SCL | D5 / GPIO23 | 6.7 mm |
| Shared SDA | D4 / GPIO22 | 6.7 mm |
| Shared GND | XIAO GND | 26.0 mm |
| XIAO 3V3 | B ON | 27.8 mm |
| B common | Shared VCC and D1 / GPIO1 | 11.1 + 25.5 mm |
| B OFF | R3 (1 kΩ) | 6.8 mm |
| BAT+ | R1 (220 kΩ), then A ON | 11.5 + 6.1 mm |
| A common | R2 (220 kΩ) and C1 (100 nF) junction, then D0 / GPIO0 | 5.5 + 28.7 mm |
| Other ends of R2, R3 and C1 | Grounded button lug | 9.7 mm |
| Normally open pushbutton | D8 / GPIO19 and GND | 13.8 + 25.5 mm |
| D7 / GPIO17 | R4 (1 kΩ), then piezo centre | 12.2 + 7.8 mm plus lid slack |
| Piezo brass rim | XIAO GND | 9.0 mm plus lid slack |
| Pack positive, negative | BAT+, BAT− respectively | 39.2 + 33.2 mm |

These are wire centerlines inside the model. Leave extra for bends, strain relief, soldering and final trimming. Use the board’s [documented pin names](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map). Leave VBUS, XDA, XCL and INT unused. Check the [GY-521](https://make.cs.umass.edu/uc/mpu6050.html) has a defined AD0 level. If it floats, tie it to GND for address 0x68.

## Optional piezo

[Trace sound in 3D](https://wareabouts.github.io/ESPKeychain/Wiring.html#sound) · [Check the mounting position](https://wareabouts.github.io/ESPKeychain/Wiring.html#piezo) · [Open the case model](https://wareabouts.github.io/ESPKeychain/case/Preview.html)

<a href="https://wareabouts.github.io/ESPKeychain/Wiring.html#sound"><img width="480" alt="Rear view showing D7 through the separate R4 to the piezo centre and a return from the brass rim to XIAO ground" src="images/piezo.png"></a>

Use a **passive, two-electrode piezo diaphragm** rated for a 3.3 V pulse drive. The drawing assumes a 27 × 0.4 mm disc. Check the actual electrode labels and drive rating. An active buzzer, low-impedance speaker or disc with a feedback electrode needs its own circuit.

1. Unplug USB and isolate the cell. With USB-C pointing right in the rear view, find **D7** at the lower left of the XIAO, next to D8. Wire **D7 → R4 (1 kΩ) → metallized centre**. Connect the **outer brass rim → XIAO GND**. Keep D7 free of UART RX wiring. No connection to BAT+, 3V3 or either switch pole is needed.
2. R4 is a separate ¼ W resistor beside the button. Leave R3 in the switch circuit. The drive follows [Murata's direct-drive guidance, case 2](https://www.murata.com/en-sg/support/faqs/sound/diaphragm/char/sch0001). The resistor limits current during transitions. The disc can also generate voltage when flexed. Avoid bending or striking it and check the part maker's protection requirements for an impact-prone mounting.
3. Prefer prewired leads. Insulate the joints and leave slack to open the lid. Test on USB alone. Hold and release D8, let the menu center, then aim at the volume strip on the main menu and tap. Choose the shortest bar for **Low**, then **Test** to replay the sample. **Off** mutes both effects and music. If silent, unplug, verify the electrode connections and R4, and test with the centre free to vibrate. The XIAO can flag a timer error but cannot detect a disconnected disc.
4. Mount the rim on the inside of the back cover using [the case dimensions](../case/README.md#piezo-on-the-back-cover). The ceramic and solder joints face the lid. Insulate the brass face toward the pouch. Leave room for expansion and check the lid with a dummy pack before installing a cell. [Jauch's pouch enclosure guidance](https://www.jauch.com/downloadfile/5c8fa8421814625c73ecb3a6beacac920/white_paper_guide_to_the_design_of_lipo_batteries_02-2019_en.pdf#page=7)

## Power switch

Wire a compatible protected cell directly to **BAT+** and **BAT−**. The XIAO charger U3 has its own USB path to the pack. The regulator stays live. The switch neither interrupts charging nor grounds the reset circuit. Leave EN free for normal reset and USB programming. [Seeed schematic, pp. 4–5](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32C6/XIAO_ESP32_C6_v1.0_SCH_260114.pdf#page=4)

**Check the loose MSS-22D18G2 with a continuity meter.** Look at the six terminals in two rows of three. Each middle terminal should connect to one end in one position and the other end in the other position. Check that neither row connects to the other or to the shell. Mark the position that closes both wired ends as ON. The actuator direction in the model is illustrative. If the readings disagree with the diagram, follow the measured contact functions. Stop if you cannot establish two independent poles.

| Pole | End that closes in OFF | Middle (common) | End that closes in ON |
|---|---|---|---|
| A, nearer the OLED in the model | Isolate | **D0** and R2 ∥ C1 to GND | **BAT+ through R1** |
| B, nearer the back cover | **GND through R3** | **D1** and both modules’ **VCC** | **3V3** |

In the [Shou Han drawing](https://datasheet.lcsc.com/datasheet/pdf/257b9c94564ec11493db9cf754f9732e.pdf?productCode=C431542#page=1), the rows are 1–2–3 and 4–5–6. If 2–3 and 5–6 close together in ON, leave 1 open. Connect 2 to the D0 junction, 3 through R1 to BAT+, 4 through R3 to ground, 5 to D1 and both module supplies, and 6 to 3V3. Reverse both outer assignments if the meter shows the opposite. Never join the commons or apply raw BAT+ to either GPIO. Keep D1 an input.

Use matched 220 kΩ 1% resistors for R1 and R2. Put the 100 nF capacitor in parallel with R2. Pole A breaks the divider path in OFF. Pole B connects the switched rail to ground through **1 kΩ** in OFF so the rail discharges and D1 can fall even with small leakage. Keep the original button’s ground separate from A ON. See the [circuit and meter checks](battery.md).

| Slide | D1 input | ESP32 with sleep firmware | OLED and GY-521 | USB-C |
|---|---|---|---|---|
| OFF | LOW via R3 and internal pull-down | Deep sleep after debounce | Supply disconnected | Charging available while asleep |
| ON | HIGH via switched 3V3 | Wake or run, stay awake for updates | Powered via pole B | Charge and upload |

**The switch alone cannot put the processor to sleep.** The [shared runtime](../firmware/ESPKeychain/Keychain.cpp) uses D1 as a [HIGH-level EXT1 wake source](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-reference/system/sleep_modes.html#external-wakeup-ext1) and handles sleep for all apps. Switching OFF releases I²C and starts a 40 ms debounce interval. A crash or sketch that ignores D1 can leave the CPU running in OFF. Seeed’s [15 µA typical figure](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#specifications) applies to the board in deep sleep. Measure the complete assembly on battery with USB unplugged before estimating storage life.

**Current matters.** The matching [Shou Han switch](https://www.lcsc.com/product-detail/C431542.html) is rated 100 mA at 12 V DC. The [manufacturer’s specification](https://datasheet.lcsc.com/datasheet/pdf/257b9c94564ec11493db9cf754f9732e.pdf?productCode=C431542#page=3) covers the through-hole version. Confirm your supplier’s variant. The XIAO charger alone is set to 120 mA nominal. Pole A carries the divider current. Pole B supplies the modules and D1. Charging current bypasses both poles. Check the OLED plus GY-521 at startup and full brightness before committing to direct switching. A basic meter may miss the inrush peak. If the rating is uncertain or insufficient, use a higher-rated DPDT or a 3.3 V high-side load switch with controlled rise time and a defined OFF state. For a load switch redesign, use pole B on the enable input and verify that D1 follows the output in both positions. No separate charger is needed for a compatible protected pack.

## Bench sequence

1. **Test the bare modules first.** With USB disconnected, temporarily wire one module at a time to 3V3, GND, D4 and D5. Check polarity and shorts before applying USB. Power down to change wires. Scan at 100 kHz, first individually and then together. Try a full white OLED image at the intended maximum brightness and read motion while tilting. Check module current before routing it through pole B.
2. **Dry-fit without forcing a pin.** Print the sheet at 100% and measure its 50 mm bar. Check matching order, hole clearance and post length. Keep the factory header if it fits. Raise the GY-521 on insulating supports above the plastic collar so facing components have clear air between them. If it binds or runs out of length, offset the sensor and use four short insulated links. Removing a four-pin header is worthwhile only if it obstructs the fit. The USB socket sets the modeled stack height.
3. **Prepare hidden pads with all power disconnected.** Solder separate insulated pigtails to BAT± and a sense lead from BAT+ to R1. Looking at the underside with USB up, BAT− is left and BAT+ right. Verify the marks. Insulate the free ends separately. Route D1 to B common. Prepare D0’s insulated lead but keep it isolated from the divider until the meter checks pass. Leave EN free.
4. **Form the harness.** Use thin insulated 28–30 AWG solid wire for fixed board jumpers, with protoboard as a temporary 2.54 mm bending jig if useful. Keep insulation across all crossings and exposed test pads. Use stranded wire for the switch, button and battery. Fit the slide into its pocket and gently form the loose lugs once, supporting them near their base. Sleeve exposed conductors. The slide’s 2.5 mm pitch and 3.4 mm row spacing differ from the protoboard grid.
5. **Join the boards.** Support the IMU independently, tack one post and check alignment before soldering the rest. Attach the ground and switched VCC runs. Solder the underside leads while accessible, seat the XIAO on its own supports, then form the SCL and SDA steps. Route the button’s return to XIAO GND. Join the common return for R2, C1 and R3 to this ground. Follow the switch table above. Trim only after a trial fit. Keep clipped ends and solder away from the pouch.
6. **Test with USB and no pack.** Check for shorts and confirm both switch positions before applying power. Use [the matched firmware](battery.md#match-the-sketch-to-the-switch). Check that D1 and module VCC both read about 3.3 V in ON and near 0 V in OFF. Check for backfeed through SDA or SCL. Try sleep, wake and a second upload as described below. Disconnect USB before changing wires.
7. **Connect the pack last**, only after the checks below. [Verify the midpoint](battery.md#first-upload-and-meter-checks) before connecting it to D0. Keep the enclosure open for the first supervised charge. Test USB charging in both positions and battery operation with USB removed. Check the actual off current. OFF leaves the battery and XIAO rail live. Isolate the cell and unplug USB before any rework.

### Pack checks before removing the plug

The prototype JLJLUP LP502030 is marked 3.7 V, 250 mAh, 0.925 Wh. The label does not establish protection or permitted current. Check the pack maker’s specifications for [hardware protection](https://www.ti.com/product/BQ2970) against overcharge, over-discharge, overcurrent and short circuits. Confirm the pack supports 4.2 V charging at the [XIAO’s nominal 120 mA](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32C6/XIAO_ESP32_C6_v1.0_SCH_260114.pdf#page=4) (0.48 C) with tolerance and can supply the total peak load. [Wi-Fi transmission](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=65) can exceed 300 mA for the chip alone.

**If any rating or protection is unknown, keep the pack isolated when using USB.** USB can charge an attached cell even in OFF. The [low-battery pause](battery.md#when-the-battery-runs-low) leaves BAT connected. Use a [documented protected pack](https://learn.adafruit.com/li-ion-and-lipoly-batteries/protection-circuitry) before testing on battery.

Verify actual polarity using a voltmeter. Keep the plug through testing. For a hardwired final assembly, join the factory leads to the prepared pigtails away from the cell. **Cut, join and individually insulate one lead completely before touching the other.** Never put cutters across both, work directly on the pouch tabs, or heat the cell. Stagger and insulate the joints and support the wire jackets. Follow the pack maker’s limits on lead modification. Stop using a damaged, hot or swollen pack. [LiPo lead precautions](https://www.horizonhobby.com/on/demandware.static/-/Sites-horizon-master/default/dwf466d0fb/Manuals/Reedy-LiPo-Manual-MULTI.pdf#page=1)

## USB uploads with the case closed

**First upload after rewiring** — the original build may immediately sleep in ON. Keep the battery isolated, connect USB in ON and use the BOOT + RESET sequence in step 3 to install the matching build. Leave BOOT released for normal operation.

1. **Slide ON** and connect USB-C with a known data cable. OFF can charge a compatible pack, but a sleeping C6 disappears from the computer. Plugging in alone may leave it asleep. ON wakes it even with the cable already attached.
2. Select **XIAO_ESP32C6** in Arduino IDE and the USB port that appears. Enable **USB CDC On Boot** for the sketch’s serial status. Upload normally and leave ON through verification. The native USB controller handles download entry. No external EN lead, UART adapter or button press is needed for routine uploads. [Espressif USB guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-guides/usb-serial-jtag-console.html#uploading-the-application)
3. **If the port is missing**, check the plug seats fully and try a known data cable. Close any serial monitor holding the port. For a bad image, an immediate sleep loop or a failed wake, keep ON and USB connected, hold **B / BOOT**, press and release **R / RESET**, then release B. Select the newly enumerated port, upload the sketch with the correct switch setting and tap R with B released. A battery-backed board may keep running through USB removal. Cycling the slide does not hardware-reset this revision. [Seeed recovery](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#bootloader-mode) · [Espressif boot selection](https://docs.espressif.com/projects/esptool/en/latest/esp32c6/advanced-topics/boot-mode-selection.html#gpio9)

**Case requirement.** Select **USB access** in the viewer. With the USB socket facing right in the rear view, R sits above the port and B below. Leave room for a fully inserted cable’s overmold and two independently accessible recessed plastic pushers or service openings. You must be able to hold B while tapping R with USB seated. Use the actual button centers for cutouts. The circles on the fit sheet are approximate. The action key on D8 is separate. Reserve GPIO12/13 for USB and leave the board’s GPIO8/9 boot straps alone.

### Keep your records when updating

Keep [partitions.csv](../firmware/ESPKeychain/partitions.csv) in the sketch folder. It gives the games a shared 1,920 KiB firmware slot and reserves a second slot of the same size for [wireless updates](updates.md). Install the updater once over USB. For the first upgrade from the original 4 MiB Arduino layout, upload the full sketch with **Erase All Flash Before Sketch Upload** disabled. This keeps the score and settings area in place. Back up any custom SPIFFS files first, since that area moves and shrinks. The standard games save in NVS.

After restarting, **Settings → Space** should show 1,920 KiB in total. If it still shows 1,280 KiB, check for the CSV beside the sketch and repeat the full upload. For an IDE size warning, see [the CLI size setting](apps.md#flash-layout).

### Prove the update path before fitting the battery

Open [ESPKeychain.ino](../firmware/ESPKeychain/ESPKeychain.ino) inside its folder in Arduino IDE. If using the [ZIP](../firmware/ESPKeychain.zip), unzip first and keep the source files together. The sketch targets **XIAO_ESP32C6** with Arduino-ESP32 3.3.12 and the ESP-IDF 5.5 EXT1 API. It uses the board package’s built-in Wire library. The OLED and motion drivers are included.

For an optional LED-only USB test, replace `Launcher game(apps, &services, &records);` with `SleepCheck game;` in the main tab. [SleepCheck](../firmware/ESPKeychain/SleepCheck.h) uses the built-in LED and leaves the I²C pins inactive. The OLED stays blank. If the existing firmware is unknown, first flash the bare XIAO over USB with no external wires. After this upload an open D1 will put it to sleep. Unplug USB before connecting D1 to pole B common, then set ON and power up again. Use USB alone for the following tests.

- **ON** should blink the user LED. Holding the D8 key speeds it up. At 115200 baud the USB serial monitor reports the boot source and key state. No monitor is required.
- **OFF** should stop the blink and remove the USB port after sleep entry. Check cold startup in OFF too. Test the switch with the actual contacts connected for this step.
- **ON again** should bring back the blink and USB port. Reopen the monitor to check for “Awake via D1”. Upload again without touching either onboard button. Then deliberately test the BOOT + RESET fallback with the cover dry-fitted. Do not seal the case until both paths work.

### Play Flow and check direction

With both modules connected, restore `Launcher game(apps, &services, &records);`, slide ON and upload again. Hold the screen facing you with the shared posts at the top. Lower the right edge, then the bottom edge, and make sure the grains follow. Try the other two edges, press D8 and choose Scatter, double-tap to try the liquid, then check OFF and ON while the grains are moving. A full sleep starts a fresh game. Try a second upload with the game running before closing the case.

The mapping assumes a standard GY-521 mounted chip-side toward the glass as shown in the model. With a [±2 g MPU-6050](https://cdn.sparkfun.com/assets/a/4/6/8/e/MPU_6050.pdf#page=13), the default downhill vector is (−Y, −X) divided by 16,384. Board variants and panel scans can differ. To correct the entire display, use `displayQuarterTurns` (clockwise 0–3) or `mirrorX` in [Devices.h](../firmware/ESPKeychain/Devices.h). If only the motion is reversed, swap or negate the corresponding gravity assignments in [Keychain.cpp](../firmware/ESPKeychain/Keychain.cpp) once for all games. A wrapped panel image may require a different `displayOffset`. Upload and repeat the two edge checks.

**Brightness.** Open Settings → OLED and tap a bar. The [SH1107 contrast register](https://files.seeedstudio.com/wiki/Grove-OLED-Display-1.12-%28SH1107%29_V3.0/res/SH1107V2.1.pdf#page=28) sets segment current. Five levels are available, with the fourth at the original 0x80. The setting persists. Tap Test Pattern to check the panel.

### Check both motion sensors

Hold D8 for 0.7 seconds, then release and hold still as the menu centers. Tilt the crosshairs toward **Settings** in the lower right and tap. The first row has **Tilt**, **Accel** and **Gyro**. Aim and tap to open an instrument. Tap to advance to the next one or double-tap to return to the tiles.

| Page | Try it | What moves |
|---|---|---|
| Live tilt | Lower the right edge, then the bottom | The dot moves downhill in screen coordinates, just as it does in games. |
| Accelerometer | Rest the console on the table and then raise an edge | The dot shows X and Y. The vertical marker shows Z. The three sensor axes read in g, including gravity at rest. |
| Gyroscope | Twist the console, then hold the angle | The dot and Z marker show angular rate in degrees per second. Expect small offsets at rest. |

The [MPU-6050 register map](https://sites.units.it/carrato/didatt/ES_web/part_1a/doc/peripherals/accelerometer-gyro_MPU6050/MPU-6000-Register-Map1.pdf) defines separate accelerometer and gyro registers. The firmware waits 100 ms after waking the gyro, reads the ±250°/s range and returns it to standby on exit. The game tilt always comes from the accelerometer.

Choose **Settings → Power** to compare the battery reading with a meter. See the [switched divider](https://wareabouts.github.io/ESPKeychain/Wiring.html#battery) and [firmware options](battery.md#match-the-sketch-to-the-switch).

## Troubleshooting

**Wi-Fi won’t connect?** Choose **Stop** before switching between Host and Join. For [Join](../README.md#connections), check that the router offers 2.4 GHz and WPA2 or WPA3 Personal. The keychain waits up to 20 seconds for an IP address. If you see **Join failed**, tap to edit the password or double-tap from Password to check the network name. Check case and spaces. Both fields stay available for corrections until you leave the form or connect.

**No IP or lost link?** Verify that another device can get an address from the same router. Check that DHCP is enabled, move closer and try again. **Wi-Fi → Details** shows the IP after a successful connection. For a stored network, use **Stop → Join** and select its name. Tap **Retry** after moving closer, or **Edit** for a changed password. A skipped network requires retyping the details. For a missing hotspot, choose **Host** to show a fresh QR code after the ten-minute idle timeout.

**Blank during play?** With the slide ON, press D8 to recall a [low-battery message](battery.md#when-the-battery-runs-low). If prompted, slide OFF and charge.

**Blank after a verified upload?** If you used BOOT + RESET to enter programming mode, keep the slide ON, release BOOT and tap **R / RESET alone** once. The XIAO can stay in the USB bootloader even after verification. While it waits for another upload, the green sensor LED can be lit and the game button has no effect. The slide leaves the processor powered. For routine updates, slide ON and upload directly over USB. [Espressif’s explanation](https://docs.espressif.com/projects/esptool/en/latest/esp32c6/troubleshooting.html#leaving-download-mode-in-usb-serial-jtag-mode)

Count the short flashes of the XIAO user LED in each two-second cycle. For codes 1–4, **press D8 to retry** after the fault clears. A retry keeps game state in RAM. Slide OFF still works. Disconnect USB and isolate the battery before touching any wiring.

| Flashes | Affected part | What to check |
|---|---|---|
| 1 | I²C bus | Check that D4 and D5 are free and connected to SDA and SCL respectively. |
| 2 | OLED | Check pole B, GND and the SH1107 address (0x3C or 0x3D). Test the display alone. |
| 3 | Motion sensor | Check switched VCC, ground and GY-521 SDA/SCL. Check for 0x68 or 0x69. |
| 4 | Sensor identity | A device answered with an unexpected ID. Confirm the chip is an MPU-6050 before changing drivers. |
| 5 | Power or pin setup | The processor stays awake to preserve USB access. Slide ON, check the board selection, upload SleepCheck and reset. |

A working OLED also shows sensor errors. With USB CDC On Boot enabled, open Serial Monitor at 115200 and send `?` at any time during play or a fault. The shared runtime reports module and D8 status, battery millivolts and estimated percentage when available, or the current recovery instructions. It consumes incoming serial characters, so reserve that input for diagnostics. For intermittent transfers, test at 100 kHz by setting `busHz` to `100000` in Keychain.cpp and check the pull-ups and wiring. Full-screen refresh will be slower.

### If a bench check fails

| Symptom | Next check |
|---|---|
| No USB device in ON | Check D1 is near 3.3 V and the cable supports data. Use the BOOT + RESET procedure above if USB is still missing. |
| Sleeps in ON or repeatedly wakes in OFF | Check PowerConfig.h and B common. D1 must follow the switched rail. Check R3 to ground on B OFF. If the original switch still grounds D1 in ON, use the legacy setting. |
| OFF leaves USB active | Check D1 goes LOW, then confirm the flashed firmware handles OFF even on cold boot. A sleep configuration error in SleepCheck intentionally keeps USB available for reflashing. |
| Screen or sensor stays on in OFF | Verify pole B, then check for power entering via SDA/SCL. Keep all external pull-ups on switched VCC. With power removed, disconnect one signal at a time and retest. |
| Missing I²C address | Check the individual module at 3.3 V, SDA/SCL orientation, common ground, and idle bus voltage. Check onboard pull-ups before adding more. Two sets act in parallel. |
| Button always pressed or resets board | Check the pushbutton is open at rest and only closes D8 to ground. Check that the old A ON ground link was removed. Check for a solder bridge to the reset circuit. |
| Board flexes or the lid needs pressure | Stop. Move the wire crossing, increase the standoff height or enlarge the pocket. Check every side with a dummy block before inserting the cell. |

The default GPIO22/23 have weak pull-ups during reset. Measure the switched supply in OFF to check for unwanted voltage. Keep D1 reserved for wake. If the switched rail stays powered after the bus is released, identify the source before connecting the cell. D0 is reserved for the switched battery divider. [ESP32-C6 pin states, pp. 17–18](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=18) · [I²C pull-up guidance](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-reference/peripherals/i2c.html)

The [SH1107 display-off command](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=33) stops the panel drive and internal converter. The board still receives power. Motion sensing, physics and writes to display RAM continue, so turning the screen back on shows the current pile. A change in sound implicates the display load or its supply path. Other powered parts of the module can still make noise.

A faint high tone that changes with screen activity can come from [inductor vibration](https://product.tdk.com/en/techlibrary/solutionguide/acoustic-noise.html) or [ceramic capacitors](https://www.murata.com/support/faqs/capacitor/ceramiccapacitor/char/0020). The sound alone cannot identify the component. If the cell may be making noise or there is heat, swelling, leakage or an unusual smell, stop using and charging it. The slide leaves the battery connected. [US Fire Administration battery guidance](https://www.usfa.fema.gov/prevention/home-fires/prevent-fires/batteries/)

## Fit assumptions for the case

- The [GME128128-01-IIC drawing](https://goldenmorninglcd.com/wp-content/uploads/2025/08/Drawing-GME128128-01-IIC.webp) gives a 34 × 47 mm PCB, Ø2.2 mm holes on 29 × 42 mm centers, and a centered four-post row 1.5 mm from the top edge at 2.54 mm pitch. The 26.86 mm active square is centered 20.63 mm down from the top. The game layouts allow for 3 mm corner radii centered on the active square. Check the lit pixels against the actual opening before closing the case.
- The model assumes a 20.32 × 15.6 mm IMU, a 21 × 17.8 mm XIAO and a 32.3 × 20.5 × 5.2 mm wrapped pack. Measure your boards, button, tallest components, solder, wire insulation, cable exit and cell seams. The slide body is 9.1 × 3.5 × 3.5 mm with nominal 2 mm travel and a 2 mm actuator. Its formed lugs are illustrative.
- Starting gaps are 4.2 mm between OLED and IMU PCB faces and 1.85 mm between IMU and XIAO PCB faces. The estimated glass-to-USB thickness is about 14.5 mm before shell walls. A few modeled gaps are below 0.2 mm. Increase gaps to clear actual parts and movement. These placement estimates need a physical fit check.
- The pack’s taped end moves to the left of the rear view to shorten its route. Allow a side channel beyond the PCB edge for lead slack and insulated joints. A smooth rigid divider on separate ledges must bridge the OLED inductor and solder without resting on them. Allow cell expansion per the pack specification. Keep screws, keyring loads, pin tips, and wire crossings out of the pouch pocket. [LiPo enclosure guidance](https://www.jauch.com/downloadfile/5c8fa8421814625c73ecb3a6beacac920/white_paper_guide_to_the_design_of_lipo_batteries_02-2019_en.pdf#page=7)
- Capture all three boards and both controls in the case. Do not rely on the wiring or display glass to take force. The slide and IMU overlap the top OLED mounting holes. Use edge rails and a reinforced external keyring ear away from the pack. Allow USB plug overmold access, BOOT and RESET access, and keep metal away from the XIAO antenna where possible. Test wireless range in the assembled stack if needed.

## Model and checks

Open [Wiring.html](../Wiring.html) directly in a browser. Both models are embedded for offline use. Drag to rotate. **Right-drag to pan** or use Shift-drag, the middle mouse button or **Pan**. Scroll or pinch over the part you want to zoom into. The − and + buttons zoom around the center. Labels and full detail return when you stop moving.

Changing angles, circuits or layer spacing keeps your scale. **Fit** recenters the current view and defines 100% again. With the canvas focused, use the arrows to rotate, Shift + arrows to pan, P to toggle Pan, +/− to zoom and 0 to fit.

The viewer and fit sheet share the geometry in [design/build.py](../design/build.py). Edit the `.html.in` templates in `design/` and rebuild to update both the top-level pages and the offline copies in `design/`.

In Blender, import [ESPKeychain.glb](../ESPKeychain.glb) or the [round TFT concept](../ESPKeychain-round.glb) as glTF 2.0. The nodes are separate parts and wires in metres. Use a millimetre display scale. The viewer adds labels and stretches the wires for inspection. Set **Layer spacing** to **Seated** for nominal geometry. Check the clearances on your own hardware.

Rebuild with Python 3.9+ and its standard library. No third-party packages or remote viewer scripts are required.

```sh
python3 -B design/build.py
python3 -B design/check_clearances.py
```

The checker samples rounded wire and lead paths against each other and against rectangular bounds for the parts and solder joints. It skips intended connections and the circular TFT faces. It flags nominal gaps below 0.25 mm for a physical check. Inspect the [through-hole assembly](battery.md#through-hole-fit), especially the ground splice and the BAT+ sense lead near BAT−. Actual bends, solder, insulation, slack and component sizes can change the fit. Allow for heat and cell expansion too.

Run `python3 -B tests/run.py` with a C++17 compiler to test the firmware against simulated pins, time, I²C devices and sleep, and to check all eleven apps, the score tables and the launcher. Automated tilt trajectories solve all 16 boards at both speeds. Add `--preview` to capture the animated previews from the C++ framebuffers. Run `python3 -B design/build.py` after changing the firmware to refresh the downloadable ZIP. These checks do not build a target binary or validate the physical board, screen orientation, power consumption or USB enumeration.
