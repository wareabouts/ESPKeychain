#pragma once
#include <stdint.h>
#include "PowerConfig.h"

namespace ota {
// Increase this positive number for every published release. Never reuse one.
#define KEYCHAIN_BUILD 1
#define KEYCHAIN_STR1(x) #x
#define KEYCHAIN_STR(x) KEYCHAIN_STR1(x)
constexpr uint32_t build=KEYCHAIN_BUILD;
static_assert(build>0 && build<=999999);
// The published channel targets the square OLED, switched divider and D7 piezo.
#if !KEYCHAIN_LEGACY_WIRING && KEYCHAIN_BATTERY_DIVIDER
constexpr char releaseTag[]="ESPKeychain-C6-v1/switched/" KEYCHAIN_STR(KEYCHAIN_BUILD);
#else
constexpr char releaseTag[]="ESPKeychain-C6-v1/custom";
#endif
#undef KEYCHAIN_STR
#undef KEYCHAIN_STR1
#if defined(ARDUINO) && !defined(KEYCHAIN_OTA_TEST) && !__has_include("UpdateKey.h")
constexpr bool provisioned=false;
#else
constexpr bool provisioned=true;
#endif
constexpr bool supported=provisioned && !KEYCHAIN_LEGACY_WIRING && KEYCHAIN_BATTERY_DIVIDER;
constexpr const char* profile="switched";
enum class Stage { Idle, Checking, Current, Available, Loading, Verifying, Restarting, Cancelling, Failed };
struct Notes {
  char lines[4][20]{};
};
struct Status {
  Stage stage=Stage::Idle;
  uint32_t version=0, bytes=0, received=0;
  const char* problem="";
  const char* remedy="";
  Notes notes{};
  bool busy() const {
    return stage==Stage::Checking || stage==Stage::Loading || stage==Stage::Verifying ||
           stage==Stage::Restarting || stage==Stage::Cancelling;
  }
};

#if defined(ARDUINO) || defined(KEYCHAIN_OTA_TEST)
Status status();
void check(bool online);
void install(bool online,bool powerOK);
void cancel();
void poll(bool online,bool powerOK);
#endif
} // namespace ota
