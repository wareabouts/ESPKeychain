# Add battery voltage to the menu

[Find the three pads and preview the meter reading in the V1 wiring study](https://wareabouts.github.io/ESPKeychain/Wiring.html#battery)

The stock XIAO ESP32-C6 charges a cell through its BAT pads. Those pads have no built-in path to the ADC on this board. The red LED gives charging status. The 3V3 pin is regulated, so measuring it cannot tell you how much charge remains. See [Seeed’s battery guide](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#reading-battery-voltage) and [board schematic, sheet 4](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32C6/XIAO_ESP32_C6_v1.0_SCH_260114.pdf#page=4).

With standard wiring, **N/A** in Apps means the sense input is disabled. It says nothing about whether the pack is attached or charged.

## Optional two-resistor modification

Use two 200 kΩ 1% resistors and, for filtering, a 100 nF ceramic capacitor. Reserve D0 (A0 / GPIO0). The voltage divider stays attached to the cell in sleep and draws about 9.3 µA at 3.7 V, or 10.5 µA at 4.2 V. Account for this in standby estimates.

```text
BAT+ ─── 200 kΩ ───┬──── D0 / A0
                   │
                   ├──── 100 nF ─── GND
                   │
                 200 kΩ
                   │
                  GND
```

1. Disconnect USB and isolate the pack. If it is hardwired and you cannot isolate it safely, leave the hardware unchanged. Review the [pack checks](hardware.md#pack-checks-before-removing-the-plug) first.
2. Assemble the divider on an insulated support, clear of the pouch. Connect the upper end to board BAT+, the lower end to board ground and the capacitor between the midpoint and ground. **Never connect raw BAT+ directly to D0.**
3. Check resistor values and continuity unpowered. With the midpoint still separate from D0, verify with a meter that it reads about half of the pack voltage (about 2.10 V at 4.20 V). Isolate both supplies again before connecting the midpoint to D0.
4. Change `#define KEYCHAIN_BATTERY_DIVIDER 0` to `1` in [Console.h](../firmware/ESPKeychain/Console.h), rebuild and upload. Leave this option off for the normal wiring.
5. Check **Tests → Power** against a meter with USB disconnected. Apps displays volts, Power displays millivolts. A missing or implausible reading shows N/A. If the reading jumps, verify the ground, divider ratio and capacitor before relying on it.

Each menu sample averages 16 [calibrated ADC readings](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html#analogreadmillivolts) and doubles the result. The cache refreshes at most every five seconds. [Espressif recommends filtering and multisampling](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/peripherals/adc_calibration.html#minimize-noise). The optional build was compiled and tested with simulated ADC values. Physical calibration depends on your circuit.

**Why volts?** Load, temperature, cell chemistry and charging all change terminal voltage. A percentage would need a measured discharge curve or a dedicated fuel gauge. This display provides no cell protection or automatic cutoff.
