# How fast can the keychain draw?

**Use a fixed background and move sprites over it.** The XIAO prepared a moving Labyrinth ball in 0.072 ms and sent the changes in 0.866 ms on average. Rewriting the entire OLED took 51.31 ms. For Sand, the diagonal flip spent about 70% of its mean update interval in the display driver. Keep all 1,024 grains and minimize changed display bytes.

[Compare the three runs and try the calculator](Benchmarks.html) · [Timing summaries](benchmarks/measurements.csv) · [Hardware specifications](Hardware-limits.md) · [Controls](../README.md)

## The games

On December 17, 2026 the XIAO completed three successive runs of the original Sand and Labyrinth firmware (before the Wi-Fi and diagnostics tabs). Each run took about 66 seconds and reported 3,617 successful sensor reads and 3,627 successful calls to the display driver. The serial connection stayed up. Sand resumed after every run.

The table shows **time between completed pixel writes**. The rate is the reciprocal of the mean interval. It describes how frequently the game changed display memory. A stationary ball or settled pile needs no new pixels. The [controller scans independently](Hardware-limits.md#frame-budget), so the fastest rates can exceed what the eye sees. P95 is the interval that 95% of samples met or beat.

| Scripted motion | Intervals per run | Mean | P95 | Longest | Changes/s | Over 16.67 ms |
|---|---:|---:|---:|---:|---:|---:|
| Gentle tilt | 298 | 8.82 ms | 9.49 ms | 56.00 ms | 113.4 | 2.3% |
| Horizontal flips | 220 | 15.14 ms | 21.01 ms | 31.12 ms | 66.0 | 57.7% |
| Vertical flips | 258 | 13.04 ms | 17.53 ms | 20.58 ms | 76.7 | 18.2% |
| Corner to corner | 152 | 18.54 ms | 32.06 ms | 33.32 ms | 53.9 | 54.6% |
| Off-axis diagonal | 206 | 16.26 ms | 25.49 ms | 29.49 ms | 61.5 | 48.5% |
| Repeated scatters | 186 | 10.49 ms | 32.35 ms | 38.83 ms | 95.3 | 9.7% |
| Labyrinth, normal | 352 | 9.36 ms | 16.00 ms | 16.00 ms | 106.8 | 0% |
| Labyrinth, precision | 356 | 21.48 ms | 24.00 ms | 32.00 ms | 46.5 | 67.4% |

**Why Sand still dips.** Horizontal and vertical flips have similar amounts of pixel data, but average 24.65 and 9.36 separate writes respectively. Addressing many short spans takes extra time. The 45° flip averaged 519 bus bytes, 4.42 ms of game work and 12.95 ms of OLED time. Its slowest 5% spent at least about 32 ms between updates. A sustained 60 updates/s in that situation would need smaller changes, less work per step, overlapping work with I/O or a faster transport. The [corner flip preview](Sand-corners.png) shows the pattern of motion.

**Why Labyrinth works.** The maze stays in memory. A ball crossing the first corridor averaged 30 bus bytes across two writes each time its visible position changed. Precision mode deliberately lowers speed. Moving between adjacent pixels takes longer even though each display write still costs about 0.87 ms. The menu changes many pixels at once. Its measured highlight changes averaged 40.13 ms, while opening and resuming Sand averaged 46.82 ms across both directions. These times exclude gesture recognition.

## 3D Racing

On December 18, 2026, before the new neutral calibration, softer gravel and game sounds, the original-wiring XIAO averaged **24.8 screen updates per second** with tyre forces, suspension and particles in a 4.4-second [Racing replay](ESPKeychain/Benchmark.cpp). All four cars accelerate from the line on Ridge. The player holds full throttle and steers hard right from 2.88 to 3.56 seconds. The countdown and initial screen write are excluded.

| XIAO build | Intervals | Physics and drawing | OLED writes | Mean interval | P95 interval | Updates/s |
|---|---:|---:|---:|---:|---:|---:|
| Direct projection | 103 | 22.96 ms | 18.62 ms | 42.43 ms | 52.60 ms | 23.6 |
| Indexed geometry | 126 | 16.41 ms | 17.49 ms | 34.65 ms | 43.33 ms | 28.9 |
| Indexed, tyre physics and particles | 109 | 19.27 ms | 20.16 ms | 40.25 ms | 47.98 ms | 24.8 |

[Recorded timing rows](benchmarks/racing.csv) · [3D preview](Racing-preview.png)

The [mesh builder](ESPKeychain/RaceModels.h) shares vertices between faces at compile time. The [renderer](ESPKeychain/RaceRenderer.h) uses fixed-point arithmetic to project each shared point once per object. Indexing reduced mean game work by 29% in the first two builds. The new handling and effects added 2.86 ms of game work and 2.67 ms of OLED writes relative to the indexed build. The steering inputs follow the same schedule, but the car takes a different path and changes different pixels. These short runs on one board cannot isolate the cost of each effect. Intervals include sensor polling and the loop yield.

The Racing window completed on all three builds. The first run later stopped at a menu test that still used the original button sequence. The current replay uses the tilt rings and confirmed taps. Version 2 of `BENCH!` adds the Racing rows before the original suite. The earlier three-run charts below use the December 17 data.

### What makes the car roll?

The [desktop test](../tests/race_physics.cpp) starts a single car on Ridge and deliberately steers off line. At each speed it tries left and right, nine steering amounts from 20% to 100%, 16 hold times from 160 to 1,360 ms and three pedal inputs (brake, coast, gas). It releases both controls after each hold and simulates up to 2.88 seconds in total. Each run counts once if the body leans past 1.1 radians (63°), even if it recovers. The angle controls the warning and tow prompt. It applies no force to the car. The rail column counts tips that precede any hit with a closing speed above 1 m/s.

| Starting speed | Previous tips / 864 | Softer gravel tips / 864 | Of those, before a significant rail impact |
|---|---:|---:|---:|
| 22 m/s | 0 | 0 | 0 |
| 26 m/s | 0 | 0 | 0 |
| 30 m/s | 2 | 0 | 0 |
| 34 m/s | 172 | 20 | 3 |
| 37 m/s | 208 | 141 | 63 |

The new shoulder builds resistance over 2.4 m. In a separate desktop simulation, the car coasted from 22 m/s for 608 ms. Straddling the painted edge retained **92% of the starting speed**, up from 77%. Deeper in the gravel it retained 80%, up from 64%. On asphalt it retained 95%.

Every tip followed a loaded tyre touching gravel. The last row starts above the car's usual top speed. These are stress tests with injected starting speeds, so the counts do not predict a player's chances in a race. On a separate flat asphalt pad, sustained full steering lock at 12, 24 and 36 m/s kept body lean below 0.25 radians. The [game replay](../tests/racing.cpp) shows a recoverable skid and a later turn that tips the car after the controls are released.

## What fits in a frame

The shared bus ran at [400 kHz, the rated ceiling](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/peripherals/i2c.html#introduction). At this setting a continuous stream of full writes could finish **19.49 per second** before any game work. The measured 51.31 ms is already close to the [48.96 ms wire minimum](Hardware-limits.md#frame-budget). Optimizing only the processor has little room to improve that case.

| Changed area | Measured mean | Time left at 60 Hz |
|---|---:|---:|
| 8 × 8 px | 0.49 ms | 16.18 ms |
| 32 × 32 px | 4.02 ms | 12.65 ms |
| 64 × 64 px | 13.84 ms | 2.83 ms |
| 128 × 32 px, four pages | 12.87 ms | 3.79 ms |
| 128 × 40 px, five pages | 16.08 ms | 0.59 ms |
| 128 × 64 px | 25.69 ms | 9.02 ms over |
| 128 × 128 px | 51.31 ms | 34.65 ms over |

A practical starting point for 60 Hz is **three to four full-width pages**, depending on logic cost. Four pages leave about 3.52 ms after one sensor read, before scheduling. Five leave only 0.32 ms. For 30 Hz, eight pages leave 7.37 ms after the read. Align frequently updated counters and graphics to eight-row page boundaries. For a scrolling game with full motion everywhere, a different [SPI display module](Hardware-limits.md#when-faster-hardware-helps) is the substantial hardware upgrade.

### Estimated capacity for future games

I fit a simple cost model to the 15 synthetic patterns with pixel writes. It estimates **86.7 µs per update + 23.19 µs per bus byte + 46.95 µs per span**. Each span already includes eight addressing and command bytes. Compared with the eight independent game scenarios, the largest difference between predicted and measured *mean transfer* times was 0.065 ms or less. Individual writes and unfamiliar patterns may differ more.

The [desktop replay](../tests/sprites.cpp) moved 8-pixel discs one pixel on each axis per frame, bouncing off edges. Discs could overlap, with no collisions between them. The real change detector generated the bytes and span counts on an emulated OLED over 480 frames per count. The estimates below exclude logic and tilt reads.

| Discs | Mean predicted write | P95 predicted write | Design implication |
|---|---:|---:|---|
| 4 | 3.33 ms | 3.48 ms | Plenty of time for a paddle game |
| 12 | 8.50 ms | 9.14 ms | Room for collisions and scoring at 60 Hz |
| 16 | 11.19 ms | 12.21 ms | About 4.46 ms left at 60 Hz |
| 24 | 15.61 ms | 16.71 ms | Little margin for 60 Hz |
| 48 | 26.36 ms | 28.41 ms | About 4.92 ms left at 30 Hz |
| 64 | 30.81 ms | 33.67 ms | Budget for slower updates |

[All projections](benchmarks/sprites.csv) · [Reproduce the fit](../tests/projection.py). Sand can show many more grains because its packed interior often keeps the same pixels even as grains trade places.

## Compute, memory and tilt

- **CPU.** The board reported 160 MHz. Simulating and drawing one 8 ms step for 1,024 grains took 2.05 ms on average and 2.35 ms at P95 in the isolated test. Two steps together cost 3.81 ms on average, four cost 7.31 ms and eight cost 14.36 ms. Long I²C writes also make the next frame more expensive as physics catches up.
- **Math.** A damped velocity and position update averaged 44 ns with scaled integers, 1,007 ns with float and 1,783 ns with double. This specific fixed-point loop was about 23 times faster than the float version. Integer truncation changes the result slightly. The C6 [emulates floating point in software](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-guides/performance/speed.html#improving-overall-speed). Keep floating point for infrequent tilt conversions. Use fixed point inside large particle loops.
- **Framebuffer.** Clearing 2,048 bytes took about 5.33 µs and copying them took 8.22 µs. Copying a cached background is inexpensive compared with one OLED write. Comparing an unchanged frame and probing the panel cost about 0.21 ms. Skip that call if the game already knows the scene is unchanged.
- **Memory.** The December 17 build predates the Wi-Fi feature. Its 329,056-byte app took 25.1% of the 1,310,720-byte app slot. The board reported 408,212 bytes free after every run and a largest free block of 385,012 bytes at the start of each run. Minimum free heap was 369,092 bytes with the temporary 38,996-byte test object. No long-term leak or battery-life inference follows from three runs.
- **Sensor.** One six-byte read took about 0.276 ms. With the board left in place the standard deviation across axes and runs was 0.93–1.50 thousandths of a g. That describes variation at one pose. The [21 Hz filter and 8 ms polling schedule](Hardware-limits.md#tilt-and-response-time) add latency, and a busy bus can delay polls. Keep the small dead zone. A lower filter delay is a possible steering experiment if more sensor noise is acceptable.

## Reproducibility and limits

[Benchmark.cpp](ESPKeychain/Benchmark.cpp) runs on explicit request. A separate set of game objects keeps the active game intact. Synthetic display and menu tests use real OLED memory with panel drive off to avoid flashing. Games run with panel drive enabled. The board reads the physical sensor during replays and substitutes a scripted gravity vector for reproducibility. Each replay uses the production game and display driver with a one-tick yield, checks the button between pages and polls tilt at 8 ms or later. Timing includes calls on the active thread and any scheduler interruptions. USB reporting takes place outside each sample window.

Each reversal starts with a settled pile, turns through flat over 240 ms and records from 80 ms into the turn until about 660 ms. Each axis runs six turns alternating direction. The Labyrinth replays cover four passes in the first corridor at each speed. The separate [desktop playthrough](../tests/labyrinth.cpp) solves all six boards at both speeds. Frame intervals exclude the first write of each window and address-only probes. Per-frame logic and transfer rows describe the corresponding changed frame. A gap can include other work or a pause before any pixel changes. A long gap alone does not prove a missed deadline.

The three captures agree exactly on the reported game and CPU timing summaries. The accelerometer readings vary slightly. Treat these as repetitions of one controlled workload. Actual hand movement, temperature and other software can change the result. Small CPU kernels use 64 timed batches after warm-up. The Sand compute cases time 192 calls each. Percentiles use the nearest rank. No photodiode, logic analyzer or current meter was attached. Optical refresh, motion-to-photon latency, battery runtime and the sound level remain unmeasured.

[Run 1](benchmarks/run-1.txt) · [Run 2](benchmarks/run-2.txt) · [Run 3](benchmarks/run-3.txt) · [All timing summaries](benchmarks/measurements.csv). The captures store per-case summaries. The BEGIN row records format version, CPU MHz, configured bus Hz, total heap, free heap, largest block, app bytes and temporary suite bytes. AXIS reports mean and population standard deviation in thousandths of a g. WINDOW records elapsed milliseconds and repetition count. END gives milliseconds, sensor reads, display calls, final free heap, minimum free heap and loop-task stack high-water mark.

To repeat on macOS, leave the slide ON, close other serial monitors and set the board down. From the project root, substitute the current port and a fresh folder name.

```sh
ls /dev/cu.usbmodem*
/usr/bin/python3 -I -B tests/record.py /dev/cu.usbmodem1101 /private/tmp/keychain-new-run --runs 3
```

Pressing D8 cancels the current pass. The slide still requests sleep. If USB disconnects the bounded run finishes on its own. Wait for play to resume and reconnect before retrying. The [capture script](../tests/record.py) preserves partial output. A serial monitor can also send `BENCH!` for a single pass, or `?` for status.

Rebuild the estimates and charts from the archived CSV with `python3 -B tests/projection.py` and `python3 -B tests/report.py`. For new data, keep a separate copy of this report and its captures before replacing the CSV. The written analysis describes the December 17 build.
