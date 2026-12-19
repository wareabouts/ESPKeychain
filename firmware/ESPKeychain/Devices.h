#pragma once

#include <stdint.h>

namespace devices {
// Calibrate once with the header at the top, looking at the front. Mirror
// the source horizontally first, then apply 0–3 clockwise quarter turns.
constexpr uint8_t displayQuarterTurns = 0;
constexpr bool mirrorX = false;
constexpr uint8_t displayOffset = 0;  // SH1107 COM offset, 0–127
constexpr unsigned wireBufferSize = 7 + 128;  // Cursor, data control and one page.

enum class Result { Ok, Interrupted, Display, Motion, WrongSensor };

// The runtime owns Wire and power. Call after every rail restart or bus fault.
// Motion and WrongSensor leave the OLED available to show recovery instructions.
Result begin();

// One coherent MPU-6050 sample in sensor axes, ±2 g, 16,384 counts/g.
// Failed or interrupted reads leave all three outputs unchanged.
Result readTilt(int16_t& x, int16_t& y, int16_t& z);
Result enableGyro(bool enabled);
Result sleepMotion();
Result readGyro(int16_t& x, int16_t& y, int16_t& z);

// 2,048 bytes. Pixel (x,y) is bit y%8 of pixels[(y/8)*128+x].
struct Traffic {
  uint16_t bytes = 0, spans = 0; // Includes address and command overhead.
};
Result show(const uint8_t* pixels, void (*betweenPages)() = nullptr, Traffic* traffic = nullptr);
Result setPanel(bool on);
Result setContrast(uint8_t value);
}  // namespace devices
