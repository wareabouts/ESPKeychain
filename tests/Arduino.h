#pragma once
#include <cassert>
#include <cstdint>
#include <string>
#include "PowerConfig.h"

#define CONFIG_IDF_TARGET_ESP32C6 1
#define ARDUINO_ISR_ATTR
constexpr int D1 = 1, D4 = 22, D5 = 23, D8 = 19, LED_BUILTIN = 15;
constexpr int LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2, CHANGE = 3;
constexpr int INPUT_PULLDOWN = 4;
constexpr int slideOn = KEYCHAIN_LEGACY_WIRING ? LOW : HIGH;
constexpr int slideOff = KEYCHAIN_LEGACY_WIRING ? HIGH : LOW;
constexpr int slideMode = KEYCHAIN_LEGACY_WIRING ? INPUT_PULLUP : INPUT_PULLDOWN;

struct Board {
  uint32_t now = 0;
  int mode[24] = {}, level[24] = {};
  void (*edge)() = nullptr;
  bool wake = false, sleeping = false, isolated = false, armFails = false;
  bool pullup = false, pulldownDisabled = false, armed = false;
  bool pulldown = false, pullupDisabled = false;
  uint32_t holds = 0;

  void slide(int value) {
    assert(value != level[D1] && edge);
    level[D1] = value;
    edge();
  }
};
inline Board board;
inline uint32_t millis() { return board.now; }
inline void delay(uint32_t ms) { board.now += ms; }
inline void pinMode(int pin, int mode) {
  if (pin == D1) assert(mode == slideMode);
  if (pin == 0) assert(mode == INPUT);
  board.mode[pin] = mode;
}
inline int digitalRead(int pin) { return board.level[pin]; }
inline void digitalWrite(int pin, int value) {
  assert(board.mode[pin] == OUTPUT);
  board.level[pin] = value;
}
inline void attachInterrupt(int pin, void (*fn)(), int mode) {
  assert(pin == D1 && mode == CHANGE);
  board.edge = fn;
}
struct FakeSerial {
  std::string log;
  int incoming = -1;
  void begin(int baud) { assert(baud == 115200); log.clear(); incoming = -1; }
  int available() { return incoming >= 0; }
  int read() { int value = incoming; incoming = -1; return value; }
  void print(const char* s) { log += s; }
  void println(const char* s) { print(s); log += '\n'; }
};
inline FakeSerial Serial;

inline unsigned getCpuFrequencyMhz() { return 160; }
struct TestEsp {
  unsigned image = 1066704, reads = 0;
  unsigned getFreeHeap() const { return 300*1024; }
  unsigned getSketchSize() { ++reads; return image; }
};
inline TestEsp ESP;
constexpr int D7=17;
struct TestPwm {
  unsigned hz=0,duty=0;
  bool attached=false, fail=false;
};
inline TestPwm pwm;
inline bool ledcAttach(int pin, unsigned hz, int bits) {
  assert(pin==D7 && bits==8 && hz && !pwm.attached);
  if (pwm.fail) return false;
  pwm.hz=hz;
  return pwm.attached=true;
}
inline bool ledcWrite(int pin, unsigned value) {
  assert(pin==D7 && value<=128 && pwm.attached);
  pwm.duty=value;
  return !pwm.fail;
}
inline bool ledcDetach(int pin) {
  assert(pin==D7 && pwm.attached);
  pwm.attached=false;
  return true;
}
inline unsigned ledcChangeFrequency(int pin,unsigned hz,int bits) {
  assert(pin==D7 && bits==8 && hz && pwm.attached);
  pwm.hz=hz;
  return pwm.fail ? 0 : hz;
}
constexpr int D0 = 0, A0 = 0, ADC_11db = 3;
inline unsigned adcReading = 0, adcReads = 0, cutAdcAt = 0;
inline void analogSetPinAttenuation(int pin, int db) { assert(pin == A0 && db == ADC_11db); }
inline unsigned analogReadMilliVolts(int pin) {
  assert(pin == A0 && digitalRead(D1) == slideOn);
  if (++adcReads == cutAdcAt) board.slide(slideOff);
  return adcReading;
}
