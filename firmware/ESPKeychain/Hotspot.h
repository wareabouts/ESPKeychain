#pragma once
#include "Keychain.h"

// Synchronous calls from the main loop. Only start() may enable the radio.
namespace hotspot {
bool start();
bool stop();
bool active();
unsigned clients();
const char* ssid();
const char* password();
const char* ip();
void draw(keychain::Screen& screen);
}  // namespace hotspot
