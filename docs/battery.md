# Switch the battery meter with the screen

[Follow both switch rows in 3D](https://wareabouts.github.io/ESPKeychain/Wiring.html#battery) · [Switch pin map](hardware.md#power-switch) · [Firmware settings](../firmware/ESPKeychain/PowerConfig.h)

The slide has two independent rows of contacts. **A** connects the battery meter. **B** powers the display and motion sensor and tells D1 when to wake. The protected cell stays on BAT± so the XIAO can charge it in either position. [Seeed’s battery guide](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#reading-battery-voltage) and [charger schematic, sheet 4](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32C6/XIAO_ESP32_C6_v1.0_SCH_260114.pdf#page=4) show the board connections.

| Slide | Current through the divider | D0 / A0 after settling | D1 / module VCC |
|---|---|---|---|
| ON | 8.41 µA at 3.7 V, 9.55 µA at 4.2 V | Half the BAT voltage | About 3.3 V |
| OFF | Open circuit, ideally 0 µA | Near 0 V | Near 0 V |

OFF removes the continuous divider load. The XIAO still draws sleep current and real circuits have leakage. The green GY-521 light should go out. The charging LED can still light on USB.

**Use two matching 220 kΩ resistors for R1 and R2**, preferably 1%. Equal values preserve the half-voltage ratio of [Seeed’s 200 kΩ pair](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#reading-battery-voltage), so the firmware still doubles the reading. If you have 5% parts, measure them loose and choose the closest pair. Avoid mixing 200 kΩ and 220 kΩ. R3 stays at 1 kΩ.

With the switch ON, the 100 nF capacitor sees about 110 kΩ from the two resistors in parallel. The resulting 11 ms time constant allows about nine time constants before the first reading at 100 ms. In OFF, C1 discharges through R2 with a 22 ms time constant.

## Through-hole fit

Open the [3D close-up](https://wareabouts.github.io/ESPKeychain/Wiring.html#parts) or print the [fit sheet](https://wareabouts.github.io/ESPKeychain/Fit-check.html) at 100%. Verify the 50 mm scale bar before comparing your parts.

The meter and switch use three ¼ W resistors with 6.3 × Ø2.4 mm bodies and 0.55 mm leads, based on [Yageo MFR-25](https://yageogroup.com/content/Resource%20Library/Datasheet/YAGEO-MFR_DATASHEET.pdf). The fourth resistor, R4 beside the button, belongs only to the [optional piezo](hardware.md#optional-piezo). The 100 nF ceramic marked **104** measures 3.81 × 3.14 × 2.54 mm with 2.54 mm lead spacing, based on [KEMET C315C104K5R5TA](https://search.kemet.com/component-documentation/download/specsheet/C315C104K5R5TA).

With USB and the cell disconnected, try this layout from the rear with the slide at the top.

1. Lay R2 on the left and R1 on the right, parallel to each other with their leads pointing toward the slide and button. The 8 × 5 mm insulating base sits under the bodies. The ends extend beyond it.
2. Place R3 over the pair with insulating tape between the layers. The model allows 0.2 mm for tape. Rest C1 to the left on an approximately 1.9 mm insulating pad. Its two leads connect directly across R2.
3. Trial-fit the bent leads and short insulated wires before trimming. Insulate exposed joints, check the button travel and test the lid without screws. **Only 0.55 mm separates R3 from the rear cover in the model.** If the lid touches a component, reposition the parts or use a smaller body before closing.

## Rewire an original unit

**Unplug USB and isolate the cell before soldering or using continuity mode.** OFF leaves BAT live. If you cannot isolate a hardwired cell safely, leave it intact and use the original wiring option below. Check the [pack requirements](hardware.md#pack-checks-before-removing-the-plug).

1. Identify each common and its ON and OFF terminals with a meter on the isolated switch. Mark both rows. Remove the old D1 wire from A common and the old ground link from A ON. Keep the button’s own ground.
2. Move the XIAO 3V3 feed from B common to **B ON**. Move the display and sensor VCC to **B common** and connect D1 there too. Wire **B OFF through R3, 1 kΩ, to GND** to discharge the switched rail. Never short a power rail to ground.
3. Assemble the meter on an insulated support. Route BAT+ **through R1, 220 kΩ 1%**, to **A ON**. Leave **A OFF** insulated and unused. From **A common**, run **R2, 220 kΩ 1%**, and **C1, 100 nF ceramic**, in parallel to GND. If upgrading a permanent divider, remove its old bypass path. Leave the midpoint wire insulated and separate from D0 for testing.

```text
BAT+ ─ R1 ─ A ON          A common ─┬─ to D0 after testing
            A OFF (open)            ├─ R2 ─ GND
                                    └─ C1 ─ GND

 3V3 ────── B ON          B common ─┬─ D1 (input)
 GND ─ R3 ─ B OFF                   └─ display + GY-521 VCC
```

Each common connects only to its own row’s selected end. **Never put raw BAT+ on D0, D1 or 3V3.** Keep power and sensing separate. Insulate all joints and keep the circuit clear of the battery pouch.

## First upload and meter checks

The old sketch reads ON as LOW. **After the rewire it can sleep in ON.** This can make the USB port disappear until you load the matching sketch.

1. Check all connections unpowered, especially the two resistor values, isolation between rows and absence of shorts. With the pack still isolated, set ON and plug in USB. Hold **BOOT**, tap and release **RESET**, then release **BOOT**. Select the new USB port and [upload the switched build](hardware.md#usb-uploads-with-the-case-closed) when ready. Tap RESET alone if it stays in the bootloader.
2. Check D1 against GND in both positions. Verify the display and sensor turn off and the USB port returns on wake. If the rail stays high, check B common, R3 and any power leaking in through SDA or SCL. Leave the pack isolated until this passes.
3. Unplug USB. With D0 still disconnected and a verified compatible pack connected, measure BAT+ and A common against GND. Expect about half in ON (2.10 V at 4.20 V) and near zero in OFF after a moment. A meter with 10 MΩ input resistance reads about 1% low at this midpoint. If the result differs substantially, isolate the pack and recheck the two resistors and contact assignments.
4. Disconnect both supplies again before joining A common to D0. Reconnect the pack and check **Settings → Power** against the meter with USB unplugged. Check the real sleep current before relying on a storage estimate.

## Match the sketch to the switch

Set the defaults in [PowerConfig.h](../firmware/ESPKeychain/PowerConfig.h) before building. The selection applies to every source file, including the shared sleep code.

| Physical circuit | `KEYCHAIN_LEGACY_WIRING` | `KEYCHAIN_BATTERY_DIVIDER` |
|---|---|---|
| Switched rail on D1, switched meter on D0 | 0 | Leave default (enabled) |
| Switched rail on D1, meter omitted | 0 | Set to 0 |
| Original switch grounding D1 in ON | 1 | Leave default (disabled) |
| Original switch with a permanent divider | 1 | Set to 1 |

## Reading the meter

The menu shows volts. **Settings → Power** shows millivolts. After 100 ms of stable power, the firmware averages 16 [calibrated ADC readings](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html#analogreadmillivolts), doubles the result and caches it for five seconds. The [filter capacitor and averaging](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/peripherals/adc_calibration.html#minimize-noise) help reduce noise. If you see **N/A**, allow a sample interval, verify the build options and check A common with the meter. An open input or USB alone can give a misleading reading.

Load, charging, temperature and chemistry affect terminal voltage. A measured discharge curve or fuel gauge would be needed for a useful percentage. This meter provides no protection or automatic cutoff. The switched design has been simulated and compiled. Its physical accuracy and sleep current still need bench measurements.
