// Build the production Arduino paths against fake OTA, I2C, power and USB.
#define ARDUINO 1
#include "esp_sleep.h"
#include "esp_ota_ops.h"
#include "Update.h"
#include <cstdio>

enum esp_ota_img_states_t { ESP_OTA_IMG_UNDEFINED, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID };
static esp_ota_img_states_t image;
static unsigned confirms, rollbacks, benchmarks;
static bool failConfirm, failRollback, failRead;
static ota::Status transfer;
ota::Status ota::status() { return transfer; }

int esp_ota_get_state_partition(const esp_partition_t* p,esp_ota_img_states_t* out) {
  assert(p==&testSlot);
  *out=image;
  return failRead ? -1 : ESP_OK;
}
int esp_ota_mark_app_valid_cancel_rollback() {
  assert(image==ESP_OTA_IMG_PENDING_VERIFY);
  assert(Wire.tiltReads && Wire.panelOn && Wire.dataBytes>2048);
  ++confirms;
  if (failConfirm) return -1;
  image=ESP_OTA_IMG_VALID;
  return ESP_OK;
}
int esp_ota_mark_app_invalid_rollback_and_reboot() {
  assert(image==ESP_OTA_IMG_PENDING_VERIFY);
  ++rollbacks;
  return failRollback ? -1 : ESP_OK;
}

#include "Devices.cpp"
#include "Keychain.cpp"

struct Demo : keychain::Game {
  void update(const keychain::Frame&,keychain::Screen& s) override {
    s.clear();
    s.plot(42,42);
  }
} demo;

static void boot(esp_ota_img_states_t state,uint32_t now=0) {
  assert(!Wire.running);
  board={};
  Wire={};
  board.now=now;
  board.level[D1]=slideOn;
  board.level[D8]=HIGH;
  image=state;
  confirms=rollbacks=0;
  keychain::start(demo,[]{ ++benchmarks; });
}
static void run(int n) { while (n--) keychain::tick(); }
static void command(const char* text) {
  Serial.log.clear();
  while (*text) { Serial.incoming=*text++; run(1); }
}
static void stop() {
  board.slide(slideOff);
  run(41);
  assert(!Wire.running && board.sleeping);
}

int main() {
  assert(verifyRollbackLater());
  for (auto normal : {ESP_OTA_IMG_UNDEFINED, ESP_OTA_IMG_VALID}) {
    boot(normal);
    run(41);
    board.now+=12000;
    command("?");
    assert(Serial.log.find("Firmware build "+std::to_string(ota::build))!=std::string::npos);
    assert(!confirms && !rollbacks);
    stop();
  }
  boot(ESP_OTA_IMG_PENDING_VERIFY);
  run(40);
  assert(Wire.dataBytes==2048 && !Wire.tiltReads && !confirms);
  run(1);
  assert(confirms==1 && image==ESP_OTA_IMG_VALID);
  board.now+=12000;
  run(8);
  assert(confirms==1 && !rollbacks);
  stop();

  // A successful error notice on the panel is not a working game frame.
  constexpr uint32_t base=UINT32_MAX-1000;
  boot(ESP_OTA_IMG_PENDING_VERIFY,base);
  Wire.id=0x70;
  run(41);
  assert(Wire.dataBytes>2048 && !Wire.running && !confirms);
  board.now=base+11998u;
  run(1);
  assert(!rollbacks);
  run(5);
  assert(rollbacks==1 && !confirms);
  stop();

  boot(ESP_OTA_IMG_PENDING_VERIFY);
  Wire.oled=0;
  run(42);
  assert(!confirms);
  Wire.oled=0x3c;
  board.level[D8]=LOW;
  run(25);
  assert(confirms==1 && !rollbacks);
  stop();

  boot(ESP_OTA_IMG_PENDING_VERIFY);
  failConfirm=failRollback=true;
  run(80);
  assert(confirms==1);
  board.now+=12000;
  command("?");
  assert(rollbacks==1 && Serial.log.find("full sketch over USB")!=std::string::npos);
  stop();
  failConfirm=failRollback=false;

  failRead=true;
  boot(ESP_OTA_IMG_PENDING_VERIFY);
  run(42);
  board.now+=12000;
  command("?");
  assert(Serial.log.find("Boot record unavailable")!=std::string::npos);
  assert(!confirms && !rollbacks);
  failRead=false;
  command("BEN");
  transfer.stage=ota::Stage::Loading;
  command("BENCH!");
  transfer.stage=ota::Stage::Idle;
  command("CH!");
  assert(!benchmarks);
  command("BENCH!");
  assert(benchmarks==1);
  transfer.stage=ota::Stage::Cancelling;
  board.slide(slideOff);
  run(100);
  assert(board.isolated && !board.sleeping);
  transfer.stage=ota::Stage::Idle;
  run(1);
  assert(board.sleeping);
  puts("Trial boot passed: USB, first game frame, retry, timeout, rollback and cancellation");
}
