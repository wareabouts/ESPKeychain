#pragma once
#include "Keyboard.h"
#include "MenuArt.h"
#include "WifiQr.h"

// The form is private to the join flow. Keep it on an unsuccessful attempt
// so the player can correct a single character, then wipe on success or exit.
class JoinScreen {
  using Wifi=MenuServices::Wifi;
  using Status=MenuServices::Status;
  enum class Step { Name, Password, Link };
  Step step=Step::Name;
  Keyboard keyboard;
  char network[33]{}, key[64]{};
  const char* error="";

  void field(bool secret) {
    step=secret ? Step::Password : Step::Name;
    error="";
    keyboard.reset(secret);
  }

 public:
  bool editing() const { return step!=Step::Link; }
  void clear() {
    wifiqr::erase(network,sizeof network);
    wifiqr::erase(key,sizeof key);
    error="";
  }
  void begin(bool details) {
    clear();
    if (details) step=Step::Link;
    else field(false);
  }

  // True returns to the Wi-Fi tiles.
  bool back(MenuServices& services) {
    if (step==Step::Password) { field(false); return false; }
    if (step==Step::Link && services.status().wifi==Wifi::Connecting) services.setWifi(false);
    clear();
    return true;
  }

  bool select(MenuServices& services, const menu::Aim& aim) {
    if (step==Step::Link) {
      const auto state=services.status().wifi;
      if (state==Wifi::JoinError) {
        field(*network);
        return false;
      }
      return back(services);
    }
    error="";
    const bool secret=step==Step::Password;
    if (keyboard.press(aim.x,aim.y,secret ? key : network)==Keyboard::Result::Edit) return false;
    if (!secret) {
      if (!*network) error="ENTER NETWORK NAME";
      else field(true);
    } else if (strlen(key)<8) {
      error="PASSWORD 8-63 CHARS";
    } else {
      services.joinWifi(network,key);
      step=Step::Link;
    }
    return false;
  }

  void draw(keychain::Screen& s,const menu::Aim& aim,bool pressed,const Status& info) {
    if (editing()) return keyboard.draw(s,aim.x,aim.y,pressed,step==Step::Name?network:key,error);
    const bool online=info.wifi==Wifi::Connected, busy=info.wifi==Wifi::Connecting;
    if (online) clear();
    menu::header(s,info);
    pixel::fill(s,1,15,126,15);
    menu::center(s,19,online ? "CONNECTED" : busy ? "JOINING WI-FI" : "JOIN FAILED",1,false);
    const char* ssid=*info.ssid ? info.ssid : network;
    if (*ssid) {
      Keyboard::line(s,4,41,ssid,20);
      if (strlen(ssid)>20) Keyboard::line(s,4,51,ssid+20,12);
    }
    pixel::fill(s,4,66,120,1);
    if (online) {
      menu::center(s,76,"IP ADDRESS");
      menu::center(s,92,info.ip);
    } else if (busy) {
      menu::radio(s,51,78,true,2);
    } else {
      menu::center(s,76,*info.wifiHint ? info.wifiHint : "CHECK WI-FI");
      menu::center(s,93,info.wifi==Wifi::JoinError ? "TAP TO EDIT" : "BACK TO WI-FI");
    }
    menu::gridFooter(s,online ? "DONE" : busy ? "CANCEL" : info.wifi==Wifi::JoinError ? "EDIT" : "CLOSE");
  }
};
