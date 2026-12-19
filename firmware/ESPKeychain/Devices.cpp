#include "Devices.h"
#include "Keychain.h"

#include <Arduino.h>
#include <Wire.h>
#include <string.h>

namespace devices {
namespace {
static_assert(displayQuarterTurns < 4 && displayOffset < 128, "Check OLED orientation");
constexpr size_t width = 128;
constexpr size_t pages = 16;
// A new run costs eight bytes including the slave address, plus Wire setup.
constexpr size_t splitGap = 12;
uint8_t oled = 0;
uint8_t mpu = 0;
uint8_t sent[pages][width];

// A slide transition takes precedence over any error caused by losing power.
Result checked(Result result) {
  return keychain::powered() ? result : Result::Interrupted;
}

bool responds(uint8_t address) {
  if (!keychain::powered()) return false;
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

Result writeBlock(uint8_t address, uint8_t prefix, const uint8_t* bytes,
                  size_t length, Result error) {
  if (!keychain::powered()) return Result::Interrupted;
  Wire.beginTransmission(address);
  const bool queued = Wire.write(prefix) == 1 && Wire.write(bytes, length) == length;
  const uint8_t status = Wire.endTransmission();
  return checked(queued && status == 0 ? Result::Ok : error);
}

// Inverse mapping from panel RAM to the logical page buffer.
void orientPage(const uint8_t* pixels, size_t page, uint8_t* row) {
  for (size_t x = 0; x < width; ++x) {
    uint8_t value = 0;
    for (unsigned bit = 0; bit < 8; ++bit) {
      const size_t y = page * 8 + bit;
      size_t sx = x, sy = y;
      switch (displayQuarterTurns) {
        case 0: break;
        case 1: sx = y;       sy = 127 - x; break;
        case 2: sx = 127 - x; sy = 127 - y; break;
        case 3: sx = 127 - y; sy = x;       break;
      }
      if (mirrorX) sx = 127 - sx;
      if (pixels[(sy / 8) * width + sx] & (1u << (sy % 8))) value |= 1u << bit;
    }
    row[x] = value;
  }
}

// SH1107 figure 9. Each Co=1 command is followed by a new control byte.
// The final Co=0, D/C=1 switches to a single contiguous stream of pixels.
Result writeSpan(size_t page, size_t start, const uint8_t* data, size_t length) {
  const uint8_t cursor[] = {0x80, uint8_t(0xB0 | page), 0x80, uint8_t(start & 15),
                            0x80, uint8_t(0x10 | (start >> 4)), 0x40};
  static_assert(sizeof(cursor) + width <= wireBufferSize, "Wire page too large");
  if (!keychain::powered()) return Result::Interrupted;
  Wire.beginTransmission(oled);
  const bool queued = Wire.write(cursor, sizeof cursor) == sizeof cursor &&
                      Wire.write(data, length) == length;
  const uint8_t status = Wire.endTransmission();
  if (!keychain::powered()) return Result::Interrupted;
  if (!queued || status) return Result::Display;
  memcpy(sent[page] + start, data, length);
  return Result::Ok;
}

// A null source forces a full black frame during initialization.
Result flushPages(const uint8_t* pixels, void (*betweenPages)() = nullptr, Traffic* traffic = nullptr) {
  if (traffic) *traffic = {};
  uint8_t scratch[width] = {};
  bool wrote = false;
  for (size_t page = 0; page < pages; ++page) {
    if (!keychain::powered()) return Result::Interrupted;
    if (betweenPages) betweenPages();
    const uint8_t* row = scratch;
    if (!pixels) {
      const Result result = writeSpan(page, 0, row, width);
      if (result != Result::Ok) return result;
      wrote = true;
      continue;
    }
    if (displayQuarterTurns || mirrorX) orientPage(pixels, page, scratch);
    else row = pixels + page * width;
    const uint8_t* previous = sent[page];
    if (!memcmp(row, previous, width)) continue;
    size_t col = 0;
    while (col < width) {
      while (col < width && row[col] == previous[col]) ++col;
      if (col == width) break;
      const size_t start = col;
      size_t end = ++col;
      while (col < width && col - end < splitGap) {
        if (row[col] != previous[col]) end = col + 1;
        ++col;
      }
      const Result result = writeSpan(page, start, row + start, end - start);
      if (result != Result::Ok) return result;
      if (traffic) {
        traffic->bytes += 8 + end - start;
        ++traffic->spans;
      }
      wrote = true;
    }
  }
  // Keep detecting a disconnected screen even on a static menu.
  if (traffic && !wrote) traffic->bytes = 1;  // Address-only probe
  return checked((wrote || responds(oled)) ? Result::Ok : Result::Display);
}

Result startDisplay() {
  // The GME128128-01-IIC label identifies the SH1107. Probe its two SA0
  // addresses. An ACK identifies the address only, not the controller model.
  oled = responds(0x3C) ? 0x3C : (responds(0x3D) ? 0x3D : 0);
  if (!oled) return checked(Result::Display);

  // SH1107 datasheet pp. 24, 41–44. Leave panel-specific analog settings
  // at power-on values. SEG0 at top, COM0 at left, 128 rows, normal polarity.
  const uint8_t setup[] = {
      0xAE, 0x20, 0xA0, 0xC0, 0xA8, 0x7F,
      0xD3, displayOffset, 0xDC, 0x00, 0xA4, 0xA6,
  };
  Result result = writeBlock(oled, 0x00, setup, sizeof(setup), Result::Display);
  if (result != Result::Ok) return result;
  result = flushPages(nullptr);
  if (result != Result::Ok) return result;
  return setPanel(true);
}

Result readRegisters(uint8_t address, uint8_t reg, uint8_t* data, size_t length) {
  if (!keychain::powered()) return Result::Interrupted;
  Wire.beginTransmission(address);
  if (Wire.write(reg) != 1) {
    Wire.endTransmission();
    return checked(Result::Motion);
  }
  // ESP32 Wire completes a repeated-start transfer in requestFrom(). Never
  // exit between the no-STOP write and its matching read after a slide edge.
  if (Wire.endTransmission(false) != 0 ||
      Wire.requestFrom(address, length, true) != length) return checked(Result::Motion);
  for (size_t i = 0; i < length; ++i) {
    const int value = Wire.read();
    if (value < 0) return checked(Result::Motion);
    data[i] = uint8_t(value);
  }
  return checked(Result::Ok);
}

Result startMotion() {
  // MPU-6050 register map rev 4.2. AD0 changes the bus address but not
  // WHO_AM_I. Never configure a different sensor just because it ACKed.
  bool wrongId = false;
  for (uint8_t address = 0x68; address <= 0x69; ++address) {
    if (!responds(address)) continue;
    uint8_t id;
    const Result result = readRegisters(address, 0x75, &id, 1);
    if (result == Result::Interrupted) return result;
    if (result != Result::Ok) continue;
    if (id == 0x68) {
      mpu = address;
      break;
    }
    wrongId = true;
  }
  if (!mpu) return checked(wrongId ? Result::WrongSensor : Result::Motion);
  const uint8_t settings[][2] = {
      {0x6B, 0x08},  // Awake, internal oscillator, temperature off.
      {0x6C, 0x07},  // All accelerometer axes on, gyros in standby.
      {0x1B, 0x00},  // ±250 degrees/s, 131 counts per degree/s.
      {0x1C, 0x00},  // ±2 g, self-test off.
      {0x1A, 0x04},  // 21 Hz accelerometer low-pass filter.
  };
  for (const auto& setting : settings) {
    const Result result = writeBlock(mpu, setting[0], &setting[1], 1, Result::Motion);
    if (result != Result::Ok) return result;
  }
  return checked(Result::Ok);
}

int16_t axis(const uint8_t* bytes) {
  return int16_t((uint16_t(bytes[0]) << 8) | bytes[1]);
}
}  // namespace

Result begin() {
  mpu = 0;
  const Result display = startDisplay();
  if (display != Result::Ok) {
    oled = 0;
    return display;
  }
  const Result motion = startMotion();
  if (motion != Result::Ok) mpu = 0;
  // Allow the display to settle after AF and the first tilt samples to arrive.
  for (unsigned i = 0; i < 50; ++i) {
    if (!keychain::powered()) return Result::Interrupted;
    delay(2);
  }
  return checked(motion);
}

static Result readAxes(uint8_t reg, int16_t& x, int16_t& y, int16_t& z) {
  if (!mpu) return checked(Result::Motion);
  uint8_t sample[6];
  const Result result = readRegisters(mpu, reg, sample, sizeof(sample));
  if (result != Result::Ok) return result;
  x = axis(sample);
  y = axis(sample + 2);
  z = axis(sample + 4);
  return Result::Ok;
}

Result readTilt(int16_t& x, int16_t& y, int16_t& z) {
  return readAxes(0x3B, x, y, z);
}

Result enableGyro(bool enabled) {
  if (!mpu) return checked(Result::Motion);
  const uint8_t standby = enabled ? 0 : 7;
  return writeBlock(mpu, 0x6C, &standby, 1, Result::Motion);
}

Result sleepMotion() {
  if (!mpu) return checked(Result::Motion);
  const uint8_t sleep = 0x48; // PWR_MGMT_1, SLEEP and TEMP_DIS. begin() wakes it.
  return writeBlock(mpu, 0x6B, &sleep, 1, Result::Motion);
}

Result readGyro(int16_t& x, int16_t& y, int16_t& z) {
  return readAxes(0x43, x, y, z);
}

Result setContrast(uint8_t value) {
  const uint8_t contrast[] = {0x81,value};
  return writeBlock(oled,0,contrast,sizeof contrast,Result::Display);
}

Result setPanel(bool on) {
  // SH1107 p. 33. AE stops panel drive but preserves access to display RAM.
  if (!oled) return checked(Result::Display);
  const uint8_t command = on ? 0xAF : 0xAE;
  return writeBlock(oled, 0x00, &command, 1, Result::Display);
}

Result show(const uint8_t* pixels, void (*betweenPages)(), Traffic* traffic) {
  if (!oled || !pixels) return checked(Result::Display);
  return flushPages(pixels, betweenPages, traffic);
}
}  // namespace devices
