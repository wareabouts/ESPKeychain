#pragma once
#include "MenuArt.h"
#include "Release.h"

// The worker owns the transfer. Keep D8, power monitoring and the screen
// responsive while it runs. Only a visible offer can arm an install.
class UpdatePanel {
  using Wifi=MenuServices::Wifi;
  using Stage=ota::Stage;
  using Frame=keychain::Frame;
  using Screen=keychain::Screen;
  Stage shown=Stage::Idle;
  uint32_t offer=0, pressedAt=0, painted=0;
  bool holding=false, leaving=false;

  static bool host(Wifi w) {
    return w==Wifi::Ready || w==Wifi::Starting || w==Wifi::StopError;
  }

  static void banner(Screen& s,const char* message) {
    pixel::fill(s,1,14,126,13);
    pixel::text(s,7,17,message,1,false);
  }

  static void version(Screen& s,int y,uint32_t number) {
    char line[24];
    snprintf(line,sizeof line,"BUILD %lu",(unsigned long)number);
    pixel::text(s,7,y,line);
  }

  static void releaseInfo(Screen& s,const ota::Status& job) {
    const bool available=job.stage==Stage::Available;
    banner(s,available ? "UPDATE READY" : "UP TO DATE");
    char line[24];
    if (available) {
      const char* format=job.version<100 ? "B%lu > B%lu" : "%lu>%lu";
      snprintf(line,sizeof line,format,(unsigned long)ota::build,(unsigned long)job.version);
      pixel::text(s,7,31,line);
    } else version(s,31,ota::build);
    snprintf(line,sizeof line,job.version<1000 ? "%lu KIB" : "%luK",
             (unsigned long)((job.bytes+1023)/1024));
    pixel::text(s,122-6*int(strlen(line)),31,line);
    int y=43;
    for (const auto& note:job.notes.lines) {
      pixel::text(s,7,y,note);
      y+=10;
    }
  }

  static void busyPanel(Screen& s,const ota::Status& job,uint32_t now) {
    const bool loading=job.stage==Stage::Loading, checking=job.stage==Stage::Checking;
    const bool restarting=job.stage==Stage::Restarting, stopping=job.stage==Stage::Cancelling;
    banner(s,checking ? "CHECKING GITHUB" : loading ? "DOWNLOADING" : restarting ? "RESTARTING" :
             stopping ? "CANCELLING" : "VERIFYING");
    version(s,34,job.version ? job.version : ota::build);
    if (loading && job.bytes) {
      const unsigned pct=job.received>=job.bytes ? 100 : unsigned(100ull*job.received/job.bytes);
      char line[8];
      snprintf(line,sizeof line,"%u%%",pct);
      pixel::text(s,7,49,line,3);
      menu::frame(s,7,78,114,11);
      pixel::fill(s,9,80,110*pct/100,7);
    } else {
      const int phase=int(now/80%40);
      pixel::fill(s,12,67,104,1);
      menu::icon(s,menu::Icon::Update,24+4*(phase<20 ? phase : 40-phase),59,true);
    }
    pixel::text(s,7,97,"KEEP SLIDE ON");
    if (!restarting && !stopping) {
      pixel::fill(s,1,113,126,1);
      pixel::fill(s,8,119,5,5);
      pixel::fill(s,14,119,5,5);
      pixel::text(s,22,118,"CANCEL");
    }
  }

  void draw(Screen& s,const ota::Status& job,const MenuServices::Status& info,uint32_t now) {
    painted=now;
    shown=job.stage;
    offer=job.stage==Stage::Available && info.wifi==Wifi::Connected &&
          ota::adequatePower(info.batteryMv,info.usbHost) ? job.version : 0;
    s.clear();
    menu::bold(s,8,3,"UPDATE");
    menu::radio(s,65,2,menu::onAir(info.wifi),1);
    menu::battery(s,info);
    if (job.busy()) return busyPanel(s,job,now);
    if (!ota::supported) {
      banner(s,ota::provisioned ? "CUSTOM WIRING" : "NO RELEASE KEY");
      version(s,34,ota::build);
      pixel::text(s,7,60,"UPDATE OVER USB");
      pixel::text(s,7,74,ota::provisioned ? "KEEP PIN SETTINGS" : "RESTORE UPDATEKEY.H");
      return menu::gestures(s,nullptr,nullptr);
    }
    if (job.stage==Stage::Failed && !host(info.wifi) && info.wifi!=Wifi::Connecting) {
      banner(s,"UPDATE FAILED");
      version(s,34,ota::build);
      pixel::text(s,7,60,job.problem);
      pixel::text(s,7,74,job.remedy);
      return menu::gridFooter(s,info.wifi==Wifi::Connected ? "RETRY" : "JOIN");
    }
    if (info.wifi!=Wifi::Connected) {
      banner(s,"GITHUB UPDATES");
      version(s,34,ota::build);
      menu::radio(s,51,55,false,2);
      if (host(info.wifi)) {
        pixel::text(s,7,83,"STOP HOST TO JOIN");
        pixel::text(s,7,96,"AN ONLINE NETWORK");
        return menu::gridFooter(s,"STOP HOST");
      }
      const bool joining=info.wifi==Wifi::Connecting;
      pixel::text(s,7,83,joining ? "JOINING WI-FI" : "JOIN WI-FI FIRST");
      pixel::text(s,7,96,"INTERNET REQUIRED");
      if (joining) return menu::gestures(s,nullptr,nullptr);
      return menu::gridFooter(s,"JOIN");
    }
    const bool current=job.stage==Stage::Current;
    if (job.stage==Stage::Available || (current && job.version==ota::build)) {
      releaseInfo(s,job);
      if (current) {
        pixel::text(s,7,96,"GITHUB CHECKED");
        return menu::gridFooter(s,"RECHECK");
      }
      pixel::text(s,7,84,"RESTART ENDS RUNS");
      pixel::fill(s,3,94,122,13);
      pixel::text(s,7,97,offer ? "HOLD TO INSTALL" : info.batteryMv ? "CHARGE FIRST" :
                  "CONNECT USB TO PC",1,false);
      if (holding) {
        const uint32_t held=now-pressedAt;
        pixel::fill(s,3,108,held>=keychain::holdMs ? 122 : 122*held/keychain::holdMs,3);
      }
      return menu::gestures(s,nullptr,nullptr);
    }
    banner(s,current ? "UP TO DATE" : "GITHUB UPDATES");
    version(s,34,ota::build);
    menu::icon(s,menu::Icon::Update,64,67,true);
    pixel::text(s,7,91,current ? "GITHUB CHECKED" : "CONNECTED");
    menu::gridFooter(s,current ? "RECHECK" : "CHECK");
  }

 public:
  enum class Action { Stay, Back, Join };

  void begin(MenuServices& services,Screen& s,uint32_t now) {
    holding=leaving=false;
    const auto info=services.status();
    if (ota::supported && info.wifi==Wifi::Connected) services.checkUpdate();
    draw(s,services.updateStatus(),info,now);
  }

  Action update(MenuServices& services,const Frame& f,Screen& s,uint32_t& lastAction) {
    auto job=services.updateStatus();
    if (job.busy() || job.stage!=shown) lastAction=f.nowMs;
    if (leaving && !job.busy()) return Action::Back;
    const uint32_t interval=holding ? 45 : job.busy() ? 125 : 500;
    if (!f.redraw && !f.pressed && !f.released && !f.longPress && !f.singleTap && !f.doubleTap &&
        job.stage==shown && f.nowMs-painted<interval) return Action::Stay;
    const auto info=services.status();
    const auto link=info.wifi;
    const bool ready=link==Wifi::Connected && job.stage==Stage::Available &&
                     job.version==offer && offer>ota::build &&
                     ota::adequatePower(info.batteryMv,info.usbHost);
    if (!ready || !f.held || f.redraw) holding=false;
    if (f.doubleTap) {
      if (!job.busy()) return Action::Back;
      if (job.stage!=Stage::Restarting && job.stage!=Stage::Cancelling) {
        services.cancelUpdate();
        leaving=true;
      }
    } else if (!job.busy() && ota::supported) {
      if (ready && f.pressed) { holding=true; pressedAt=f.nowMs; }
      if (holding && f.longPress && f.held) {
        holding=false;
        services.installUpdate();
      } else if (f.singleTap) {
        if (host(link)) services.setWifi(false);
        else if (link==Wifi::Connected) {
          if (job.stage!=Stage::Available) services.checkUpdate();
        } else if (link!=Wifi::Connecting) return Action::Join;
      }
    }
    draw(s,services.updateStatus(),services.status(),f.nowMs);
    return Action::Stay;
  }
};
