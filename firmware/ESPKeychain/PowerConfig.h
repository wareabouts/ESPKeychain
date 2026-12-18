#pragma once

// Match the switch BEFORE uploading. See docs/hardware.md.
// 0  Switched divider. D1 reads the OLED and GY-521 rail (HIGH in ON).
// 1  Original wiring. The switch grounds D1 in ON. No sensing by default.
#ifndef KEYCHAIN_LEGACY_WIRING
#define KEYCHAIN_LEGACY_WIRING 0
#endif

// Override with 1 for an original board fitted with a permanent divider.
// Use 0 for a switched-rail board whose divider is not yet installed.
// D0 must only see the midpoint of two equal resistors. Never raw BAT+.
#ifndef KEYCHAIN_BATTERY_DIVIDER
#define KEYCHAIN_BATTERY_DIVIDER (!KEYCHAIN_LEGACY_WIRING)
#endif

static_assert(KEYCHAIN_LEGACY_WIRING == 0 || KEYCHAIN_LEGACY_WIRING == 1,
              "Set KEYCHAIN_LEGACY_WIRING to 0 or 1");
static_assert(KEYCHAIN_BATTERY_DIVIDER == 0 || KEYCHAIN_BATTERY_DIVIDER == 1,
              "Set KEYCHAIN_BATTERY_DIVIDER to 0 or 1");
