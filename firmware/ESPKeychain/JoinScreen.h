#pragma once
#include "Keyboard.h"
#include "MenuArt.h"
#include "SavedNetworks.h"

// A typed key stays private to the form until the player chooses Save after
// connecting. A recalled key lives here only for the call to joinWifi.
class JoinScreen {
  using Wifi=MenuServices::Wifi;
  using Status=MenuServices::Status;
  using Screen=keychain::Screen;
  using Aim=menu::Aim;
  enum class Step { Saved, Name, Password, Link, Offer, Replace, Confirm, Forget };
  Step step=Step::Name;
  Keyboard keyboard;
  SavedNetworks saved;
  static constexpr unsigned count=SavedNetworks::count;
  unsigned chosen=count;
  char network[33]{}, key[64]{};
  const char* error="";

  void field(bool secret) {
    step=secret ? Step::Password : Step::Name;
    error="";
    keyboard.reset(secret);
  }

  void list() {
    clear();
    if (saved.refresh()) step=Step::Saved;
    else field(false);
  }

  void recall(MenuServices& services,unsigned slot) {
    saved.read(slot,&key);
    const char* name=saved.slots[slot].name;
    if (!*name || (*network && strcmp(name,network))) return list();
    chosen=slot;
    strcpy(network,name);
    services.joinWifi(network,key);
    wifiqr::erase(key,sizeof key);
    step=Step::Link;
  }

  static constexpr int bottom=88;
  static unsigned row(const Aim& aim) {
    return aim.y>=bottom ? count : unsigned(menu::bound((aim.y-16)/24,0,count-1));
  }

  void pick(MenuServices& services,const Aim& aim) {
    const bool replacing=step==Step::Replace;
    const unsigned index=row(aim);
    if (index==count) {
      if (replacing) step=Step::Offer;
      else field(false);
      return;
    }
    auto& slot=saved.slots[index];
    if (slot.empty()) return;
    if (!replacing && aim.x>=104) {
      chosen=index;
      step=Step::Forget;
    } else if (slot.failed) {
      saved.refresh();
    } else if (replacing) {
      chosen=index;
      step=Step::Confirm;
    } else recall(services,index);
  }

  bool save() {
    if (step==Step::Offer) {
      saved.refresh();
      chosen=saved.destination(network);
      if (chosen==count) {
        step=Step::Replace;
        return false;
      }
    }
    if (!SavedNetworks::save(chosen,network,key)) {
      error="SAVE FAILED / RETRY";
      return false;
    }
    clear();
    return true;
  }

  static void nameLines(Screen& s,int y,const char* name) {
    Keyboard::line(s,4,y,name,20);
    if (strlen(name)>20) Keyboard::line(s,4,y+10,name+20,12);
  }

  static void choices(Screen& s,const Aim& aim,bool pressed,const char* left,const char* right) {
    const bool hit=aim.y>=bottom;
    for (int i=0;i<2;++i) {
      const bool hot=hit && i==(aim.x>=64);
      menu::card(s,{1+64*i,bottom,62,23},hot,pressed);
      menu::centerAt(s,32+64*i,96,i ? right : left,!hot || pressed);
    }
    menu::gridFooter(s,hit ? (aim.x>=64 ? right : left) : "AIM BELOW");
    menu::crosshair(s,aim.x,aim.y,pressed);
  }

  void drawList(Screen& s,const Aim& aim,bool pressed,const Status& info) const {
    const bool replacing=step==Step::Replace;
    pixel::text(s,8,3,replacing ? "REPLACE" : "SAVED WI-FI");
    menu::battery(s,info);
    const unsigned focus=row(aim);
    const bool remove=!replacing && aim.x>=104;
    const char* action="CHOOSE";
    for (unsigned i=0;i<count;++i) {
      const auto& slot=saved.slots[i];
      const int y=16+24*int(i);
      if (slot.empty()) {
        pixel::text(s,5,y+8,"-");
        continue;
      }
      const bool hot=i==focus && !remove;
      menu::card(s,{1,y,replacing ? 126 : 102,22},hot,pressed);
      const bool ink=!hot || pressed;
      if (slot.failed) pixel::text(s,5,y+8,"READ FAILED",1,ink);
      else {
        const bool wrap=strlen(slot.name)>16;
        for (int j=0;slot.name[j];++j)
          typefont::glyph(s,5+6*(j%16),y+(wrap ? 3+9*(j/16) : 8),slot.name[j],1,ink);
      }
      if (!replacing) {
        const bool del=remove && i==focus;
        menu::card(s,{105,y,22,22},del,pressed);
        pixel::text(s,114,y+8,"X",1,!del || pressed);
      }
      if (i==focus) action=remove ? "FORGET" : slot.failed ? "RETRY" : replacing ? "REPLACE" : "JOIN";
    }
    const char* label=replacing ? "CANCEL" : "+ NEW NETWORK";
    menu::card(s,{1,bottom,126,23},focus==count,pressed);
    pixel::text(s,6,96,label,1,focus!=count || pressed);
    menu::gridFooter(s,focus==count ? (replacing ? "CANCEL" : "NEW") : action);
    menu::crosshair(s,aim.x,aim.y,pressed);
  }

  void drawPrompt(Screen& s,const Aim& aim,bool pressed) const {
    if (step==Step::Offer) {
      nameLines(s,18,network);
      pixel::text(s,4,40,"SAVE ON DEVICE ONLY");
      pixel::text(s,4,51,"PASSWORD WILL BE");
      pixel::text(s,4,62,"UNENCRYPTED");
      const auto dest=saved.destination(network);
      const bool update=dest<count && !saved.slots[dest].empty();
      pixel::text(s,4,76,error);
      return choices(s,aim,pressed,*error ? "RETRY" : update ? "UPDATE" : "SAVE","SKIP");
    }
    const bool remove=step==Step::Forget;
    pixel::text(s,4,18,remove ? "FORGET NETWORK" : "REPLACE NETWORK");
    const auto& old=saved.slots[chosen];
    nameLines(s,30,old.failed ? "UNREADABLE SLOT" : old.name);
    if (!remove) {
      pixel::text(s,4,51,"WITH");
      nameLines(s,61,network);
    }
    if (*error) pixel::text(s,4,remove ? 64 : 79,error);
    choices(s,aim,pressed,*error ? "RETRY" : remove ? "FORGET" : "REPLACE","CANCEL");
  }

 public:
  bool editing() const { return step==Step::Name || step==Step::Password; }

  void clear() {
    wifiqr::erase(network,sizeof network);
    wifiqr::erase(key,sizeof key);
    saved.clear();
    chosen=count;
    error="";
    step=Step::Name;
  }

  void begin(bool details) {
    if (!details) return list();
    clear();
    step=Step::Link;
  }

  // True returns to the Wi-Fi tiles.
  bool back(MenuServices& services) {
    error="";
    if (step==Step::Password) { field(false); return false; }
    if (step==Step::Confirm) { step=Step::Replace; return false; }
    if (step==Step::Replace) { step=Step::Offer; return false; }
    if (step==Step::Forget) { list(); return false; }
    if (step==Step::Link && services.status().wifi==Wifi::Connecting) services.setWifi(false);
    if (step==Step::Name || (step==Step::Link && chosen<count && services.status().wifi!=Wifi::Connected)) {
      list();
      if (step==Step::Saved) return false;
    }
    clear();
    return true;
  }

  bool select(MenuServices& services,const Aim& aim) {
    if (step==Step::Saved || step==Step::Replace) {
      pick(services,aim);
      return false;
    }
    if (step==Step::Offer || step==Step::Confirm || step==Step::Forget) {
      if (aim.y<bottom) return false;
      if (aim.x>=64) return back(services);
      if (step!=Step::Forget) return save();
      if (SavedNetworks::forget(chosen)) list();
      else error="FORGET FAILED";
      return false;
    }
    if (step==Step::Link) {
      const auto state=services.status().wifi;
      if (state==Wifi::JoinError) {
        if (chosen<count) {
          if (aim.y<bottom) return false;
          if (aim.x<64) { recall(services,chosen); return false; }
          chosen=count; // Edit starts with an empty password, never the saved one.
        }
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

  void draw(Screen& s,const Aim& aim,bool pressed,const Status& info) {
    if (editing()) return keyboard.draw(s,aim.x,aim.y,pressed,step==Step::Name?network:key,error);
    const bool online=info.wifi==Wifi::Connected, busy=info.wifi==Wifi::Connecting;
    // Don't move Save under a pending tap on Cancel.
    if (step==Step::Link && online && *key && !pressed) step=Step::Offer;
    if (step==Step::Saved || step==Step::Replace) return drawList(s,aim,pressed,info);
    if (step==Step::Offer) {
      pixel::text(s,8,3,online ? "CONNECTED" : "LINK LOST");
      menu::battery(s,info);
    } else menu::header(s,info);
    if (step!=Step::Link) return drawPrompt(s,aim,pressed);
    pixel::fill(s,1,15,126,15);
    pixel::text(s,4,19,online ? "CONNECTED" : busy ? "JOINING WI-FI" : "JOIN FAILED",1,false);
    nameLines(s,41,*info.ssid ? info.ssid : network);
    pixel::fill(s,4,66,120,1);
    if (online) {
      pixel::text(s,4,76,"IP ADDRESS");
      pixel::text(s,4,92,info.ip);
    } else if (busy) {
      menu::radio(s,51,78,true,2);
    } else {
      pixel::text(s,4,76,*info.wifiHint ? info.wifiHint : "CHECK WI-FI");
      if (info.wifi==Wifi::JoinError && chosen<count) return choices(s,aim,pressed,"RETRY","EDIT");
      pixel::text(s,4,93,info.wifi==Wifi::JoinError ? "TAP TO EDIT" : "BACK TO WI-FI");
    }
    menu::gridFooter(s,online ? "DONE" : busy ? "CANCEL" : info.wifi==Wifi::JoinError ? "EDIT" : "CLOSE");
  }
};
