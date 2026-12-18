# What would SPI buy us?

[Open the V2 3D assembly, schematic and clock calculator](https://wareabouts.github.io/ESPKeychain/Wiring.html#v2) · [Measured V1 timing](../firmware/Benchmarks.md)

The installed [GME128128-01-IIC](https://goldenmorninglcd.com/oled-display-module/1.5-inch-128x128-sh1107-gme128128-01-iic/) has four posts. They expose power, ground, SDA and SCL. The SH1107 controller also supports SPI, but this module does not expose the necessary signals. A [different SH1107 breakout](https://goldenmorninglcd.com/oled-display-module/1.5-inch-128x128-sh1107-gme128128-01/) or a round TFT needs new wiring and a driver.

| Transfer | Clock | Time | Speedup vs full V1 |
|---|---:|---:|---:|
| V1 SH1107, 128 × 128 mono, measured | 400 kHz I²C | 51.31 ms | 1× |
| SPI SH1107, 2,048 bytes + 48 command bytes | 4 MHz | 4.19 ms | 12.2× |
| Round GC9A01, RGB565, entire 240 × 240 | 20 MHz | 46.08 ms | 1.11× |
| Round GC9A01, RGB565, entire 240 × 240 | 40 MHz | 23.04 ms | 2.23× |
| Round GC9A01, RGB565, centered 128 × 128 | 40 MHz | 6.55 ms | 7.83× |

SPI entries are theoretical wire times. At 40 MHz, 115,200 bytes × 8 bits takes 23.04 ms, before commands, color conversion, gaps and panel scanning. That limits full writes to about 43 per second. A full RGB565 square at 60 writes/s needs at least 55.3 Mbit/s just for color data. The [controller timing](https://files.waveshare.com/wiki/common/GC9A01A.pdf#page=190), [SH1107 timing](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=52) and [C6 limits](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=51) describe individual devices. The complete assembly still needs a bench test.

## Building a round version

The [round GLB model](../ESPKeychain-round.glb) illustrates the wiring with a 38 mm example carrier. The 1.28-inch size describes the active display. Check the outer PCB, header and supports on your actual module. Use the Front view to see how the original game canvas fits inside the dial.

Keep the existing 128 × 128 logical canvas centered at (56, 56). Its corners fit inside the circle. Translate only changed rectangles to RGB565, preferably with a reusable line buffer. A 168 × 168 centered square would also fit, but would need resampling. A full 240 × 240 image clips the corners of square games. Use the outer ring for a timer, score or compass.

| Seven-pin TFT function | XIAO |
|---|---|
| VCC and GND | Verified switched 3.3 V supply and common ground |
| SCK / SCL | D9 / GPIO20 |
| MOSI / SDA | D10 / GPIO18 |
| RES | D2 / GPIO2 |
| DC | D6 / GPIO16 |
| CS | D3 / GPIO21 |

**Moving from the previous TFT drawing?** Move DC from D7 to D6 first. Keep D6 clear of the nearby GY-521 ground pad. Reserve D7 for [the piezo through its own 1 kΩ resistor](hardware.md#optional-piezo). These pins double as UART0 TX and RX. Use native USB for serial and keep CS inactive during startup so the TFT ignores traffic on DC.

Match **labels**, since pin order differs. Verify the module accepts 3.3 V for both supply and logic. A module with BLK or no CS needs its own pinout. Use `SPI.begin(D9, -1, D10, D3)` and explicitly control CS, DC and reset. Keep the [GY-521 on D4/D5](hardware.md#stack-and-pin-map), D1 on the switched supply for wake and D0 on the [switched divider](battery.md). Use the same two switch rows as the OLED. [D8 is the default SPI clock](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map) and the button shorts it to ground when pressed. Never drive D8 as a clock on this assembly.

Check the backlight, sensor and startup current against the switch and regulator before routing power. A TFT with no backlight control may stay lit on a black frame. Release the SPI pins when the switched supply drops. Verify the rail really goes dark. Plan new board supports and a new case. The supplied firmware and print files target the square OLED only.
