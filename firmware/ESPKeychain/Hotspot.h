#pragma once
#include "Keychain.h"

// One radio, either a QR hotspot or a station. Only start() and join()
// enable it. Call stop() before switching modes.
namespace hotspot {
bool start();
// Return a short error on setup failure, nullptr when joining asynchronously.
const char* join(const char* ssid, const char* password);
enum class Link { Searching, WaitingIP, Online, NoNetwork, BadKey, Security, Failed };
Link link();
bool stop();
bool active();
unsigned clients();
const char* ssid();
const char* password();
const char* ip();
void draw(keychain::Screen& screen);
}  // namespace hotspot
