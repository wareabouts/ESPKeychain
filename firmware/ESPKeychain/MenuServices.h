#pragma once
#include "Keychain.h"
#include "Update.h"

// Values in a snapshot must stay valid until the next service call. Reading a
// snapshot never enables a radio. A battery voltage of zero means unavailable.
struct MenuServices {
  // Ready hosts the local QR hotspot. Connected has a station IPv4 address.
  enum class Wifi { Off, Starting, Ready, Error, StopError, Connecting, Connected, JoinError };
  struct Status {
    Wifi wifi = Wifi::Off;
    unsigned clients = 0, batteryMv = 0, cpuMHz = 0, freeKiB = 0, uptimeSec = 0;
    const char* ssid = "";
    const char* ip = "";
    const char* password = ""; // Generated hotspot key only.
    const char* wifiHint = ""; // Recovery action on a failed join.
    // The running app slot and shared NVS entries have different units.
    // Zero capacity means that measurement is unavailable.
    unsigned sketchBytes = 0, slotBytes = 0, nvsUsed = 0, nvsTotal = 0;
    unsigned volume = 0;  // 0 off, 1 low, 2 medium, 3 high
    bool usbHost = false;
    unsigned brightness = 3;
    bool brightnessUnsaved = false;
    bool music = true;
    bool soundFault = false, volumeUnsaved = false;
  };
  virtual Status status() const = 0;
  virtual void setWifi(bool on) = 0;
  virtual void joinWifi(const char*, const char*) {}
  virtual ota::Status updateStatus() const { return {}; }
  virtual void checkUpdate() {}
  virtual void installUpdate() {}
  virtual void cancelUpdate() {}
  virtual void setVolume(unsigned) {}
  virtual void setBrightness(unsigned) {}
  virtual void setMusic(bool) {}
  virtual void drawQR(keychain::Screen& screen) const = 0;
  virtual ~MenuServices() = default;
};
