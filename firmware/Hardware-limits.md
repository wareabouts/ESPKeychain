# Designing games for the XIAO keychain

**For smooth motion, keep the background still and redraw the moving objects.** A ball moving one pixel across a maze can cost less than 2 ms on the wire. Changing every pixel takes at least 48.96 ms. Both examples use the fitted [128 × 128 SH1107 I²C module](https://goldenmorninglcd.com/oled-display-module/1.5-inch-128x128-sh1107-gme128128-01-iic/). The figures below are calculated planning limits. Compare them with the [measurements from both games](Benchmarks.md) or [try the display calculator](Benchmarks.html).

## Frame budget

These examples reserve **4 ms per update** for game logic, drawing, the scheduler and driver overhead, plus one six-byte accelerometer read. Replace 4 ms with the measured cost for your game. Many short transfers add overhead, so leave margin.

| Target updates/s | Time per update | OLED bytes including commands | Full 128 × 8 strips that fit |
|---:|---:|---:|---:|
| 30 | 33.33 ms | 1,294 | 9 |
| 45 | 22.22 ms | 800 | 5 |
| 60 | 16.67 ms | 553 | 4 |
| 90 | 11.11 ms | 307 | 2 |

The [XIAO controller](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/peripherals/i2c.html#introduction), [display](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=54) and [motion sensor](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6000-datasheet1.pdf#page=15) all specify a **400 kHz maximum**. At [nine clocks per byte](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=14), each bus byte takes 22.5 µs. Budget `floor((1,000,000 / updates_per_second − overhead_us) / 22.5) − 9 × tilt_reads` for the display.

The [driver](ESPKeychain/Devices.cpp) splits the screen into 16 horizontal strips called pages. It adds eight bus bytes to each changed span. A 16 × 16 sprite moving one pixel in any direction fits inside a 17 × 17 box spanning at most three pages. With everything else static, that costs at most `3 × (17 + 8) = 75` bytes, or **1.69 ms**. A full rewrite costs `16 × (128 + 8) = 2,176` bytes.

The SH1107 scans its own memory at [104 Hz typical under the datasheet conditions](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=47). Firmware can time when the write ends. Measuring when a pixel lights up requires an optical test.

## Processor and memory

- **Compute.** The [ESP32-C6 main core](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=37) supports 32-bit integer multiply and divide at up to 160 MHz. The separate low-power core tops out at 20 MHz. The main core gets 1.28 million clock cycles in an 8 ms step at full speed, including time spent waiting for peripherals. Both `float` and `double` [run in software](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-guides/performance/speed.html#improving-overall-speed). For thousands of particles, convert tilt once per step and use fixed-point positions and velocities inside the loop.
- **RAM.** [512 KiB of main SRAM](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=40) holds code, data, stacks and heap. The 16 KiB low-power SRAM is separate. The [drawing buffer](ESPKeychain/Keychain.h) and [last image sent](ESPKeychain/Devices.cpp) together use 4 KiB for pixels. Check [the largest free block](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/system/heap_debug.html) before adding a large map or sprite atlas.
- **Storage.** The [FH4](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf#page=13) includes 4 MiB of flash. The [bundled table](ESPKeychain/partitions.csv) reserves **1,966,080 bytes per application image**, up from 1,310,720 in the [board default](https://github.com/espressif/arduino-esp32/blob/3.3.12/tools/partitions/default.csv). All games share one image. The [wireless updater](../docs/updates.md) stages a new image in the other slot. [Upload over USB](../docs/apps.md#flash-layout) and leave the full-chip erase option disabled to keep scores and unlocks.

Measure whole updates with [elapsed microseconds](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-guides/performance/speed.html#basic-performance-measurements). For small kernels, time repeated batches and report results after the timed section. Flash cache misses, scheduling and serial logging can all affect a short run.

## Tilt and response time

The MPU-6050 accelerometer can produce [1,000 samples/s at 16,384 counts/g in the ±2 g range](https://product.tdk.com/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/mpu-6000-datasheet1.pdf#page=13). The [runtime](ESPKeychain/Keychain.cpp) requests a fresh sample at most every 8 ms, about 125 reads/s. A long display transfer can delay the next poll. A faster sensor read loop alone would still have to wait for the bus.

The [current filter](ESPKeychain/Devices.cpp) uses setting 4, with **21 Hz bandwidth and 8.5 ms nominal delay**. Setting 3 gives 44 Hz and 4.9 ms. That saves 3.6 ms while admitting more high-frequency movement. Compare resting ball drift and steering before changing it. [InvenSense register map, p. 13](https://www.invensense.com/wp-content/uploads/2015/02/MPU-6000-Register-Map1.pdf#page=13)

## When faster hardware helps

For scrolling scenes or a full-screen particle field, a [four-wire SPI display](https://goldenmorninglcd.com/oled-display-module/1.5-inch-128x128-sh1107-gme128128-01/) could move a complete image and 48 command bytes in **4.19 ms** at [4 MHz under the specified logic and temperature conditions](https://goldenmorninglcd.com/wp-content/uploads/2025/06/SH1107.pdf#page=52), before software and control-pin overhead. That would also leave I²C available to the sensor. This requires a different module and wiring. [D8 is the default SPI clock](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map) and already serves as the game button.
