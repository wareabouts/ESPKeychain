#pragma once
#include "Keychain.h"

// Values in a snapshot must stay valid until the next service call. Reading a
// snapshot never enables a radio. A battery voltage of zero means unavailable.
struct MenuServices {
  enum class Wifi { Off, Starting, Ready, Error, StopError };
  struct Status {
    Wifi wifi = Wifi::Off;
    unsigned clients = 0, batteryMv = 0, cpuMHz = 0, freeKiB = 0, uptimeSec = 0;
    const char* ssid = "";
    const char* ip = "";
    const char* password = "";
    // The running app slot and shared NVS entries have different units.
    // Zero capacity means that measurement is unavailable.
    unsigned sketchBytes = 0, slotBytes = 0, nvsUsed = 0, nvsTotal = 0;
    unsigned volume = 0;  // 0 off, 1 low, 2 medium, 3 high
    bool soundFault = false, volumeUnsaved = false;
  };
  virtual Status status() const = 0;
  virtual void setWifi(bool on) = 0;
  virtual void setVolume(unsigned) {}
  virtual void drawQR(keychain::Screen& screen) const = 0;
  virtual ~MenuServices() = default;
};
