#include "Keychain.h"
#include "BatteryArt.h"
#include "Devices.h"
#include "PowerConfig.h"
#include "Sound.h"
#include "DisplayPrefs.h"
#include "UsbHost.h"
#include "Update.h"
#include <Arduino.h>
#include <Wire.h>
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#ifdef ARDUINO
#include "TrialBoot.h"

// Arduino normally accepts the image before setup(), before either I2C
// peripheral has been reached. Defer this decision to the first real frame.
extern "C" bool verifyRollbackLater() { return true; }
static ota::TrialBoot trial;
#endif

#if !defined(CONFIG_IDF_TARGET_ESP32C6)
#error Select the XIAO_ESP32C6 board for this sketch.
#endif
static_assert(D1 == 1 && D4 == 22 && D5 == 23 && D8 == 19, "Check XIAO ESP32C6 pin map");

namespace keychain {
namespace {
constexpr gpio_num_t slide = GPIO_NUM_1;
constexpr int slideOn = KEYCHAIN_LEGACY_WIRING ? LOW : HIGH;
constexpr auto wakeMode = KEYCHAIN_LEGACY_WIRING ? ESP_EXT1_WAKEUP_ANY_LOW
                                                : ESP_EXT1_WAKEUP_ANY_HIGH;
constexpr uint32_t settleMs = 40, buttonMs = 15, doubleTapMs = 320;
constexpr uint32_t busHz = 400000;
using devices::Result;

enum class State { Settling, Playing, Pause, Retry, Fatal };
State state;
Game* game;
Screen screen;
Frame frame;
bool started, busStarted, sampledOn, rawButton, firstFrame;
bool tapPending, consumed;
bool gyroOn;
uint8_t appliedContrast;
bool badgeVisible, warningSent;
uint32_t warningAt, reminderAt;
unsigned reminderMv;
bool reminderReady;
uint32_t gyroStarted;
uint32_t pressedAt, releasedAt;
void (*runDiagnostic)();
uint8_t matched;
uint32_t stableSince, buttonSince, lastFrame, seenChanges, faultSince;
uint8_t flashes;
const char* faultMessage;

// Single ISR writer, aligned 32-bit reads on the C6. Catch even an OFF/ON
// pulse between frames. Pole B may have reset both modules during the pulse.
volatile uint32_t slideChanges;
void ARDUINO_ISR_ATTR slideChanged() {
  slideChanges = slideChanges + 1;
}

bool isolateBus() {
  // VCC may have disappeared already. Never send a final display command.
  const bool stopped = !busStarted || Wire.end();
  busStarted = false;
  gpio_config_t idle = {};
  idle.pin_bit_mask = (1ULL << D4) | (1ULL << D5);
  idle.mode = GPIO_MODE_DISABLE;
  idle.pull_up_en = GPIO_PULLUP_DISABLE;
  idle.pull_down_en = GPIO_PULLDOWN_DISABLE;
  idle.intr_type = GPIO_INTR_DISABLE;
  return gpio_config(&idle) == ESP_OK && stopped;
}

void fault(uint8_t count, const char* message) {
  speaker.stop();
  state = count == 5 ? State::Fatal : State::Retry;
  flashes = count;
  faultMessage = message;
  faultSince = millis();
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.println(message);
}

void fatal() {
  fault(5, "Power setup failed. Slide ON. Check board selection and reflash SleepCheck over USB.");
}

void sleepNow() {
  // EXT1 is level-sensitive. ON during entry also wakes us. Wake restarts setup.
  const bool biasOK = KEYCHAIN_LEGACY_WIRING
      ? rtc_gpio_pulldown_dis(slide) == ESP_OK && rtc_gpio_pullup_en(slide) == ESP_OK
      : rtc_gpio_pullup_dis(slide) == ESP_OK && rtc_gpio_pulldown_en(slide) == ESP_OK;
  if (!biasOK ||
      esp_sleep_enable_ext1_wakeup_io(1ULL << slide, wakeMode) != ESP_OK ||
      gpio_hold_en(GPIO_NUM_22) != ESP_OK || gpio_hold_en(GPIO_NUM_23) != ESP_OK) {
    fatal();
    return;
  }
  esp_deep_sleep_start();
}

void clearButtonEvents() {
  frame.pressed = frame.released = false;
  frame.singleTap = frame.doubleTap = false;
  frame.longPress = frame.tapReleased = false;
}

// Latch events until the next game update, even during a long OLED transfer.
void sampleButton() {
  const uint32_t now = millis();
  if (tapPending && !frame.held && now - releasedAt > doubleTapMs) {
    tapPending = false;
    frame.singleTap = true;
  }
  if (frame.held && !consumed && now - pressedAt >= holdMs) {
    tapPending = false;
    consumed = frame.longPress = true;
  }
  const bool down = digitalRead(D8) == LOW;
  if (down != rawButton) {
    rawButton = down;
    buttonSince = now;
  } else if (down != frame.held && now - buttonSince >= buttonMs) {
    frame.held = down;
    if (down) {
      frame.pressed = true;
      pressedAt = now;
      consumed = false;
    } else {
      frame.released = true;
      if (!consumed) {
        frame.tapReleased = true;
        frame.doubleTap = tapPending;
        tapPending = !tapPending;
        releasedAt = now;
      }
    }
  }
}

// Draw recovery instructions without depending on a working sensor or a font
// library. Each octal digit encodes one row of three pixels, top to bottom.
uint16_t glyph(char ch) {
  switch (ch) {
    case '8': return 075757;
    case 'A': return 025755;
    case 'C': return 074447;
    case 'D': return 065556;
    case 'E': return 074647;
    case 'G': return 074557;
    case 'I': return 072227;
    case 'L': return 044447;
    case 'M': return 057555;
    case 'N': return 057775;
    case 'O': return 075557;
    case 'R': return 065655;
    case 'S': return 074717;
    case 'T': return 072222;
    case 'U': return 055557;
    case 'V': return 055552;
    case 'W': return 055575;
    case 'Y': return 055222;
    default: return 0;
  }
}

void line(Screen& s, const char* text, int y) {
  int x = (Screen::width - (int(strlen(text)) * 12 - 3)) / 2;
  for (; *text; ++text, x += 12) {
    const uint16_t bits = glyph(*text);
    for (int i = 0; i < 15; ++i) {
      if (!(bits & (1u << (14 - i)))) continue;
      for (int dy = 0; dy < 3; ++dy)
        for (int dx = 0; dx < 3; ++dx)
          s.plot(x + (i % 3) * 3 + dx, y + (i / 3) * 3 + dy);
    }
  }
}

void deviceFault(Result status) {
  if (status == Result::Interrupted || !powered()) return;
  if (status == Result::Motion || status == Result::WrongSensor) {
    Screen notice;
    line(notice, status == Result::Motion ? "IMU ERROR" : "WRONG ID", 10);
    line(notice, "VCC GND", 39);
    line(notice, "SDA SCL", 61);
    line(notice, "D8 RETRY", 101);
    Result shown = devices::show(notice.pixels);
    if (shown == Result::Ok && !screen.panelOn) shown = devices::setPanel(true);
    if (shown == Result::Display) status = Result::Display;
  }
  if (!isolateBus()) return fatal();
  if (status == Result::Display)
    fault(2, "OLED failed. Check SH1107 power and SDA/SCL at 0x3C or 0x3D. Press D8 to retry.");
  else if (status == Result::WrongSensor)
    fault(4, "Unexpected sensor ID. Check for an MPU-6050 on the GY-521. Press D8 to retry.");
  else
    fault(3, "IMU failed. Check GY-521 power and SDA/SCL at 0x68 or 0x69. Press D8 to retry.");
}

void play() {
  led(false);
  clearButtonEvents();
  tapPending = false;
  consumed = frame.held;  // Ignore boot and retry presses until released.
  matched = 0;
  screen.panelOn = true;
  if (game->needsModules()) {
    if (!powered()) return;
    if (Wire.setBufferSize(devices::wireBufferSize) != devices::wireBufferSize)
      return fault(1, "I2C buffer unavailable. Press D8 to retry or tap RESET.");
    busStarted = true;  // Clean up a partially initialized driver on failure.
    if (!Wire.begin(int(D4), int(D5), busHz)) {
      if (!isolateBus()) return fatal();
      return fault(1, "I2C failed. Check D4, D5 and switched power. Press D8 to retry.");
    }
    Wire.setTimeOut(20);
    const Result result = devices::begin();
    if (result != Result::Ok) return deviceFault(result);
    appliedContrast=displayPrefs.contrast();
    const Result light=devices::setContrast(appliedContrast);
    if (light!=Result::Ok) return deviceFault(light);
    gyroOn = frame.gyroReady = false;
    screen.dirty = true;  // Restore the current game image after a module reset.
  }
  if (!powered()) return;
  if (!started) {
    speaker.begin();
    frame.audio = [](Cue cue) { speaker.play(cue); };
    frame.motor = [](Motor m) { speaker.drive(m); };
    game->begin();
    started = true;
  }
  firstFrame = true;
  state = State::Playing;
}

// Keep USB, D1 and the battery monitor responsive. The normal deep sleep
// wake level is already asserted while the switch is ON.
void pauseForCharge(Battery& battery) {
  const uint32_t now = millis();
  const bool entering = state != State::Pause;
  if (entering) {
    speaker.stop();
    state = State::Pause;
    matched = 0;
    tapPending = false;
    // A missing sensor shouldn't obscure the instruction to slide OFF.
    if (devices::sleepMotion()==Result::Interrupted || !powered()) return;
  } else if (frame.pressed && battery.ready() && reminderReady && screen.panelOn) {
    battery.resume();
    if (!isolateBus()) return fatal();
    return play();  // Reinitialize the modules, preserve the game and its clock.
  }
  if (entering || frame.pressed) reminderAt = now;
  clearButtonEvents();
  const bool show = now - reminderAt < 10000;
  if (show && (entering || !screen.panelOn || reminderMv != battery.mv ||
               reminderReady != battery.ready())) {
    Screen notice;
    batteryArt::reminder(notice,battery);
    const Result sent = devices::show(notice.pixels);
    if (sent != Result::Ok) return deviceFault(sent);
    reminderMv = battery.mv;
    reminderReady = battery.ready();
  }
  if (screen.panelOn != show) {
    const Result toggled = devices::setPanel(show);
    if (toggled != Result::Ok) return deviceFault(toggled);
    screen.panelOn = show;
  }
  delay(15);
}

void renderFrame(const Battery* battery) {
  // Reuse the sample between 8 ms simulation steps. Poll the button and
  // slide every tick even when the OLED is idle.
  static uint32_t lastTilt;
  const uint32_t sampleTime = millis();
  if (busStarted && (firstFrame || sampleTime - lastTilt >= 8)) {
    int16_t x, y, z;
    const Result read = devices::readTilt(x, y, z);
    if (read != Result::Ok) return deviceFault(read);
    lastTilt = sampleTime;
    // Glass facing you, posts at the top. Accelerometers measure support
    // force, so negate the axes to obtain the downhill vector. Range +/-2 g.
    frame.accelX = float(x) / 16384.0f;
    frame.accelY = float(y) / 16384.0f;
    frame.accelZ = float(z) / 16384.0f;
    frame.gravityX = -frame.accelY;
    frame.gravityY = -frame.accelX;
    const bool enabled = game->needsGyro();
    if (enabled != gyroOn) {
      const Result result = devices::enableGyro(enabled);
      if (result != Result::Ok) return deviceFault(result);
      gyroOn = enabled;
      gyroStarted = sampleTime;
      frame.gyroReady = false;
      frame.gyroX = frame.gyroY = frame.gyroZ = 0;
    }
    if (gyroOn && sampleTime - gyroStarted >= 100) {
      const Result result = devices::readGyro(x,y,z);
      if (result != Result::Ok) return deviceFault(result);
      frame.gyroX = x/131.f;
      frame.gyroY = y/131.f;
      frame.gyroZ = z/131.f;
      frame.gyroReady = true;
    }
  }
  if (!powered()) return;
  const uint32_t now = millis();
  frame.nowMs = now;
  frame.redraw = firstFrame;
  frame.deltaMs = firstFrame ? 0 : now - lastFrame;
  firstFrame = false;
  lastFrame = now;
  const bool wasOn = screen.panelOn;
  if (frame.longPress) speaker.stop();
  game->update(frame, screen);
  speaker.track(game->soundtrack());
  clearButtonEvents();
  if (!battery || !battery->low) warningSent = false;
  const bool warn = battery && battery->low && screen.panelOn && game->allowBatteryBadge();
  if (warn && (!warningSent || now-warningAt >= 60000)) {
    warningSent = true;
    warningAt = now;
  }
  const bool badge = warn && now-warningAt < 2000;
  if (badgeVisible != badge) screen.dirty = true;
  badgeVisible = badge;
  if (busStarted && appliedContrast!=displayPrefs.contrast()) {
    const uint8_t next=displayPrefs.contrast();
    const Result changed=devices::setContrast(next);
    if (changed!=Result::Ok) return deviceFault(changed);
    appliedContrast=next;
  }
  if (busStarted && screen.panelOn != wasOn) {
    const Result toggled = devices::setPanel(screen.panelOn);
    if (toggled != Result::Ok) return deviceFault(toggled);
  }
  if (busStarted && screen.dirty && powered()) {
    batteryArt::Badge overlay;
    if (badge) overlay.draw(screen);
    const Result sent = devices::show(screen.pixels, [] {
      sampleButton();
      speaker.poll();
    });
    if (badge) overlay.restore(screen);
    if (sent != Result::Ok) return deviceFault(sent);
    screen.dirty = false;
#ifdef ARDUINO
    if (screen.panelOn && powered()) trial.frameShown(millis());
#endif
  }
}
}  // namespace

bool powered() {
  return digitalRead(D1) == slideOn && slideChanges == seenChanges;
}

uint32_t powerChangedMs() { return stableSince; }

void led(bool on) {
  digitalWrite(LED_BUILTIN, on ? LOW : HIGH);
}

void start(Game& selected, void (*diagnostic)()) {
  game = &selected;
  runDiagnostic = diagnostic;
  started = false;
  badgeVisible = warningSent = false;
  frame = {};
  frame.wokeFromSlide = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1;
  Serial.begin(115200);  // Never wait for USB enumeration.
#ifdef ARDUINO
  trial.begin(millis());
#endif
  const bool inputOK = rtc_gpio_deinit(slide) == ESP_OK;
  // D1 is strictly an input. Pole B connects the rail to 3V3 in ON and
  // discharges it through 1 kΩ in OFF. Never pull the idle rail high.
  pinMode(D1, KEYCHAIN_LEGACY_WIRING ? INPUT_PULLUP : INPUT_PULLDOWN);
  // Set safe pad states before releasing the holds left by deep sleep.
  if (!isolateBus() || gpio_hold_dis(GPIO_NUM_22) != ESP_OK ||
      gpio_hold_dis(GPIO_NUM_23) != ESP_OK || !inputOK) return fatal();
  attachInterrupt(D1, slideChanged, CHANGE);
  seenChanges = slideChanges;
  sampledOn = digitalRead(D1) == slideOn;
  stableSince = millis();
  state = State::Settling;
}

void tick(Battery* battery) {
  delay(1);  // Yield without a blocking game loop or a wait for the host.
  speaker.poll();
  const uint32_t now = millis();
#ifdef ARDUINO
  trial.poll(now);
  const bool updating=ota::status().busy();
#else
  constexpr bool updating=false;
#endif
  // A monitor opened after USB enumeration can miss startup errors. Answer
  // on demand without starting a transfer, waking modules or restarting play.
  const int command = state != State::Settling && Serial.available() ? Serial.read() : -1;
  if (command == '?') {
    char version[32];
    snprintf(version,sizeof version,"Firmware build %lu",(unsigned long)ota::build);
    Serial.println(version);
#ifdef ARDUINO
    trial.status();
#endif
    if (state == State::Fatal || state == State::Retry) Serial.println(faultMessage);
    else if (powered()) {
      if (state == State::Pause) Serial.print("Low battery pause | Slide OFF and charge");
      else if (!busStarted) Serial.print("Modules disabled");
      else Serial.print(screen.panelOn ? "OLED and motion active" : "OLED off, motion active");
      if (*game->name()) {
        Serial.print(" | ");
        Serial.print(game->name());
      }
      Serial.println(frame.held ? " | D8 pressed" : " | D8 released");
      if (usbHostPresent()) Serial.println("USB host detected");
      if (battery && battery->mv) {
        char reading[48];
        snprintf(reading,sizeof reading,"Battery %u mV | est %d%%",battery->mv,Battery::percent(battery->mv));
        Serial.println(reading);
      }
    }
  }
  if (updating) matched=0;
  if (!updating && command >= 0 && runDiagnostic && state == State::Playing && busStarted && powered() &&
      !(battery && battery->paused)) {
    static constexpr char request[] = "BENCH!";
    matched = command == request[matched] ? matched+1 : 0;
    if (matched == sizeof(request)-1) {
      matched = 0;
      speaker.stop();
      runDiagnostic();
      if (!powered()) return;
      // Preserve the game and its logical clock across a diagnostic session.
      clearButtonEvents();
      rawButton = consumed = frame.held = digitalRead(D8) == LOW;
      tapPending = false;
      buttonSince = millis();
      screen.dirty = firstFrame = true;
      if (devices::setPanel(screen.panelOn) != Result::Ok) return deviceFault(Result::Display);
      return;
    }
  }
  if (state == State::Fatal || state == State::Retry) {
    const uint32_t phase = (now - faultSince) % 2000;
    led(phase < flashes * 200u && phase % 200 < 100);
    if (state == State::Fatal) return;  // Unsafe to sleep. Keep USB available.
  }

  const uint32_t changes = slideChanges;
  const bool on = digitalRead(D1) == slideOn;
  if (changes != seenChanges || on != sampledOn) {
    speaker.stop();
    seenChanges = changes;
    sampledOn = on;
    stableSince = now;
    state = State::Settling;
    pinMode(D8, INPUT);
    pinMode(LED_BUILTIN, INPUT);
    if (!isolateBus()) fatal();
    return;
  }
  if (state == State::Settling) {
    if (now - stableSince < settleMs) return;
    if (!on) {
      if (updating) return;  // Allow the transfer to close before deep sleep.
      return sleepNow();
    }
    pinMode(D8, INPUT_PULLUP);
    pinMode(LED_BUILTIN, OUTPUT);
    rawButton = frame.held = digitalRead(D8) == LOW;
    frame.pressed = frame.released = false;
    buttonSince = now;
    return play();
  }
  if (state == State::Retry) {
    clearButtonEvents();
    sampleButton();
    if (frame.pressed) play();
    return;
  }
  sampleButton();
  if (busStarted && battery && battery->paused) return pauseForCharge(*battery);
  renderFrame(battery);
}

}  // namespace keychain
