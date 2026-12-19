#pragma once
#include "Battery.h"
#include "MenuServices.h"
#include "PowerConfig.h"
#include "Aim.h"
#include "Pixel.h"
#include <stdio.h>

// A 128 x 128, one-bit layout. The square, bar and two squares follow
// OpenRig's button legend for tap, hold and double-tap respectively.
namespace menu {
using pixel::dot;
using pixel::fill;
using pixel::text;
using keychain::Screen;
using Status = MenuServices::Status;
using Wifi = MenuServices::Wifi;
enum class Icon { App, Flow, Maze, Pen, Jelly, Target, Ship, Car, Apps, Cup, Signal, Gear, Qr, Info, Stop,
                  Tilt, Accel, Gyro, Oled, Battery, Chip, Radios, Storage, Swarm, Plane, Runner, Show, Reset, Update, Font, Sound };
enum class Page { Home, Apps, Best, Boards, Wifi, Settings };

inline void center(Screen& s, int y, const char* word, int size=1, bool ink=true) {
  pixel::center(s,y,word,size,ink);
}

inline void bold(Screen& s, int x, int y, const char* word, bool ink=true) {
  for (int i=0; word[i] && x+6 <= 128; ++i, x+=7) {
    const char ch[] = {word[i],0};
    text(s,x,y,ch,1,ink);
    text(s,x+1,y,ch,1,ink);
  }
}

inline void frame(Screen& s, int x, int y, int w, int h) {
  fill(s,x+1,y,w-2,1);
  fill(s,x+1,y+h-1,w-2,1);
  fill(s,x,y+1,1,h-2);
  fill(s,x+w-1,y+1,1,h-2);
}

inline void gestures(Screen& s, const char* tap, const char* hold) {
  fill(s,1,112,126,1);
  if (tap) {
    const int x=hold ? 8 : 16;
    fill(s,x,119,5,5);
    text(s,x+7,118,tap);
  }
  if (hold) {
    const int w=7+6*int(strlen(tap));
    const int mid = w+1+(90-w-14-int(strlen(hold))*6)/2;
    fill(s,mid,119,12,5);
    text(s,mid+14,118,hold);
  }
  const int back=hold ? 84 : tap ? 75 : 45;
  fill(s,back,119,5,5);
  fill(s,back+6,119,5,5);
  text(s,back+13,118,"BACK");
}

inline void radio(Screen& s, int x, int y, bool on, int scale) {
  static constexpr uint16_t bits[] = {
    0x03f8,0x0ffe,0x1803,0,0x01f0,0x060c,0x0404,0,0x00e0,0x0040
  };
  for (int j=0; j<10; ++j)
    for (int i=0; i<13; ++i) {
      const int slash = i+j-11;
      bool set = bits[j] & (1u << i);
      if (!on && slash >= -1 && slash <= 1) set = slash == 0;
      if (set) fill(s,x+i*scale,y+j*scale,scale,scale);
    }
}

inline void battery(Screen& s, const Status& info) {
  frame(s,80,1,15,11);
  fill(s,95,4,2,5);
  if (info.usbHost) {
    // Two prongs, plug body and cord. A data host cannot report cell charge.
    fill(s,85,3,1,2); fill(s,89,3,1,2);
    fill(s,84,5,7,2); fill(s,85,7,5,1); fill(s,87,8,1,2);
  }
  if (info.batteryMv) {
    const int pct = Battery::percent(info.batteryMv);
    char value[12];
    snprintf(value,sizeof value,"%d%%",pct);
    text(s,122-6*int(strlen(value)),3,value);
    if (!info.usbHost) fill(s,82,3,(pct*11+99)/100,7);
  } else {
    // Unknown voltage gets a dash and an explicit N/A, never an empty gauge.
    if (!info.usbHost) fill(s,85,6,5,1);
    text(s,103,3,"N/A");
  }
}

inline bool onAir(Wifi state) {
  return state==Wifi::Ready || state==Wifi::Connecting || state==Wifi::Connected || state==Wifi::StopError;
}

inline int bound(int x,int a,int b) { return x<a ? a : x>b ? b : x; }

inline void centerAt(Screen& s,int x,int y,const char* label,bool ink) {
  text(s,x-int(strlen(label))*3,y,label,1,ink);
}

inline void header(Screen& s, const Status& info) {
  bold(s,8,3,"KEYCHAIN");
  radio(s,65,2,onAir(info.wifi),1);
  battery(s,info);
}

constexpr unsigned gyroProbe = 2, storageProbe = 7, probeCount = 8, boardPages = 4;
constexpr unsigned updateTile = 4, wifiCount = updateTile+1;
// Sound is a control, so skip it when tapping NEXT through diagnostics.
constexpr unsigned soundPage = probeCount, progressPage = soundPage+1,
                   scoresPage = progressPage+1, fontPage = scoresPage+1, settingsCount = fontPage+1;

// Hit testing and painting must agree on every tile.
constexpr unsigned countFor(Page page, unsigned appCount, bool hasScores) {
  switch (page) {
    case Page::Home: return hasScores ? 5 : 4;
    case Page::Apps: return appCount;
    case Page::Best: return 7;
    case Page::Wifi: return wifiCount;
    case Page::Boards: return boardPages;
    case Page::Settings: return settingsCount;
  }
  return 0;
}

// Each icon occupies thirteen rows, with the leftmost pixel in bit 12.
inline void icon(Screen& s, Icon which, int x, int y, bool ink) {
  static constexpr uint16_t rows[][13] = {
    {0x1fff,0x1fff,0x0c06,0x0df6,0x06ec,0x0358,0x01b0,0x0358,0x060c,0x0c46,0x0df6,0x1fff,0x1fff}, // Sand
    {0x1fff,0x1fff,0x18c3,0x1adb,0x18db,0x1edb,0x1edb,0x181b,0x1bfb,0x1bfb,0x180b,0x1fff,0x1fff}, // Maze
    {0x000c,0x001e,0x0037,0x007b,0x00de,0x018c,0x0318,0x0630,0x0c60,0x0ec0,0x0b80,0x1f3f,0x1c3f}, // Pen
    {0x0000,0x00f8,0x03fe,0x07fe,0x0cff,0x0dff,0x1dff,0x1fff,0x1fff,0x0ffe,0x0ffe,0x07fc,0x0000}, // Jelly
    {0x0040,0x01f0,0x075c,0x0444,0x0c06,0x0842,0x1eef,0x0842,0x0c06,0x0444,0x075c,0x01f0,0x0040}, // Target
    {0x0040,0x00e0,0x00e0,0x01f0,0x01b0,0x07bc,0x17fd,0x1fff,0x1df7,0x1111,0x064c,0x064c,0x0040}, // Ship
    {0x0000,0x03f8,0x060c,0x0404,0x1c07,0x0ffe,0x1fff,0x1399,0x1fff,0x0ffe,0x0c06,0x0c06,0x0000}, // Car
    {0x0f1e,0x1f3e,0x1f3e,0x1f3e,0x1e3c,0x0000,0x0000,0x0f1e,0x1f3e,0x1f3e,0x1f3e,0x1e3c,0x0000}, // Apps
    {0x07fc,0x07fc,0x1dfd,0x15fd,0x17fd,0x1bfb,0x0ffe,0x01f0,0x00e0,0x00e0,0x01f0,0x07fc,0x07fc}, // Cup
    {0x0000,0x03f8,0x0ffe,0x1c07,0x13f9,0x07fc,0x0c06,0x01f0,0x03b8,0x0000,0x00e0,0x00e0,0x0000}, // Signal
    {0x00e0,0x0ce6,0x0ffe,0x07fc,0x071c,0x1e0f,0x1e0f,0x1e0f,0x071c,0x07fc,0x0ffe,0x0ce6,0x00e0}, // Gear
    {0x1f3e,0x1122,0x152a,0x1122,0x1f3e,0x0000,0x0d76,0x0041,0x1f57,0x1138,0x156b,0x110e,0x1f72}, // Qr
    {0x01f0,0x071c,0x0ce6,0x08e2,0x1803,0x11e1,0x11e1,0x10e1,0x18e3,0x09f2,0x0c06,0x071c,0x01f0}, // Info
    {0x0040,0x0040,0x064c,0x0c46,0x0c46,0x1843,0x1843,0x1803,0x0c06,0x0e0e,0x07fc,0x01f0,0x0000}, // Stop
    {0x0000,0x0700,0x0f80,0x0f80,0x0f80,0x0700,0x1800,0x1e00,0x0780,0x01e0,0x0078,0x001e,0x0007}, // Tilt
    {0x0400,0x0e00,0x1f00,0x0400,0x0404,0x051c,0x05b4,0x04e4,0x0404,0x0402,0x07ff,0x0002,0x0004}, // Accel
    {0x0000,0x01f9,0x07ff,0x0e0f,0x0c1f,0x1800,0x18e3,0x00e3,0x1f03,0x1e0e,0x1ffc,0x13f0,0x0000}, // Gyro
    {0x1fff,0x1001,0x1665,0x1665,0x1199,0x1199,0x1665,0x1665,0x1199,0x1199,0x1001,0x1fff,0x0000}, // Oled
    {0x0000,0x0000,0x1ffc,0x1004,0x16df,0x16dd,0x16dd,0x16dd,0x16df,0x1004,0x1ffc,0x0000,0x0000}, // Battery
    {0x0248,0x0248,0x07fc,0x1c07,0x05f4,0x05f4,0x1df7,0x05f4,0x05f4,0x1c07,0x07fc,0x0248,0x0248}, // Chip
    {0x0208,0x0404,0x0912,0x0a0a,0x1249,0x12e9,0x1249,0x0a4a,0x0952,0x04e4,0x02a8,0x01b0,0x0110}, // Radios
    {0x00fc,0x01aa,0x03aa,0x07aa,0x0ffe,0x0ffe,0x0c06,0x0c06,0x0df6,0x0c06,0x0c06,0x0ffe,0x07fc}, // Storage
    {0x1041,0x0882,0x01f0,0x07fc,0x0ffe,0x0bfa,0x1df7,0x0ffe,0x0f1e,0x05d4,0x0822,0x0140,0x1001}, // Swarm
    {0x0040,0x00e0,0x00e0,0x01f0,0x07fc,0x1fff,0x1fff,0x08e2,0x00e0,0x00e0,0x03f8,0x03f8,0x0040}, // Plane
    {0x0000,0x00f0,0x01f8,0x0ff8,0x0314,0x0df8,0x03e2,0x077e,0x0b80,0x07e0,0x1c70,0x0038,0x0000}, // Runner
    {0x0000,0x0ffe,0x1001,0x1841,0x14e1,0x11f1,0x10e5,0x1043,0x1001,0x0ffe,0x00e0,0x03f8,0x0000}, // Show
    {0x0000,0x01f0,0x0e1c,0x0c06,0x0f02,0x0003,0x0003,0x1803,0x0c06,0x060c,0x03f8,0x0000,0x0000}, // Reset
    {0x00e0,0x00e0,0x00e0,0x00e0,0x0ffe,0x07fc,0x03f8,0x11f1,0x10e1,0x1041,0x1001,0x1fff,0x0ffe}, // Update
    {0x0000,0x0038,0x0038,0x006c,0x006c,0x00c6,0x00fe,0x00fe,0x1d83,0x1583,0x1d83,0x0000,0x0000}, // Font
    {0x0044,0x00c2,0x01d2,0x03c9,0x1fc9,0x1fc9,0x1fc9,0x1fc9,0x1fc9,0x03c9,0x01d2,0x00c2,0x0044}, // Sound
  };
  static_assert(sizeof rows / sizeof rows[0] == unsigned(Icon::Sound));
  if (which==Icon::App) return;
  const auto& glyph = rows[unsigned(which)-1];
  for (int j=0; j<13; ++j)
    for (int i=0; i<13; ++i)
      if (glyph[j] & (1u << (12-i))) dot(s,x+i-6,y+j-6,ink);
}

// Use the size of the running firmware and its own partition. Keep the
// percentage below 100 while any bytes are still available.
inline int programPercent(const Status& info) {
  if (!info.sketchBytes || info.sketchBytes>info.slotBytes) return -1;
  return int(100ull*info.sketchBytes/info.slotBytes);
}

inline const char* volumeName(unsigned level) {
  static constexpr const char* names[]={"OFF","LOW","MED","HIGH"};
  return level<4 ? names[level] : "N/A";
}

// Menu cards share their hit boxes with the layout. Larger app registries
// get an eighth app plus a More tile on each page. Fill app rows left to right.
struct Rect { int x,y,w,h; };
struct Grid {
  unsigned count, page;
  unsigned pages() const { return count>9 ? (count+7)/8 : 1; }
  unsigned start() const { return page*8; }
  unsigned size() const {
    if (count<=9) return count;
    return (count-start()>8 ? 8 : count-start())+1;
  }
  unsigned index(unsigned i) const {
    if (i>=size()) return count+1;
    return count>9 && i==size()-1 ? count : start()+i;
  }
  unsigned rows() const { return count>9 ? 3 : size()<=2 ? 1 : size()<=4 ? 2 : 3; }
  unsigned columns(unsigned row) const {
    if (count>9) return 3;
    if (size()==5) return row<2 ? 2 : 1;
    if (count>9 || size()>=7) return row<2 ? 3 : size()-6;
    return size()/rows()+(row<size()%rows());
  }
  int top(unsigned row) const {
    if (count<=9 && size()==5) return 14+(row==3 ? 98 : 39*int(row));
    return 14+98*int(row)/int(rows());
  }
  Rect rect(unsigned i) const {
    if (count>9 && i==size()-1) i=8; // Fixed page switch, even on a sparse page.
    unsigned row=0;
    while (i>=columns(row)) { i-=columns(row); ++row; }
    if (count>9 || size()>=7)
      return {2+int(i)*42,top(row)+1,40,30};
    const int n=int(columns(row)), x=int(i)*128/n;
    return {x+1,top(row)+1,(int(i)+1)*128/n-x-2,top(row+1)-top(row)-2};
  }
  unsigned pick(const Aim& aim) const {
    unsigned row=0, i=0;
    while (row+1<rows() && aim.y>=top(row+1)) i+=columns(row++);
    if (count>9 || size()>=7) {
      const unsigned col=unsigned(bound((aim.x-1)/42,0,2));
      if (count>9) {
        const unsigned cell=i+col;
        return cell==8 ? size()-1 : cell<size()-1 ? cell : size();
      }
      return col<columns(row) ? i+col : size();
    }
    return i+(unsigned(aim.x+1)*columns(row)-1)/128;
  }
};

inline void card(Screen& s, Rect box, bool active, bool pressed) {
  const auto [x,y,w,h]=box;
  for (int j=0;j<h;++j) {
    int d=j<h-1-j ? j : h-1-j;
    const int cut=d==0 ? 3 : d==1 ? 1 : 0;
    if (active || !d) fill(s,x+cut,y+j,w-2*cut,1);
    else {
      fill(s,x+cut,y+j,d==1 ? 2 : 1,1);
      fill(s,x+w-cut-(d==1 ? 2 : 1),y+j,d==1 ? 2 : 1,1);
    }
  }
  if (active && pressed) fill(s,x+2,y+2,w-4,h-4,false);
}

struct Choice { Icon icon; const char* name; };
inline const char* wifiState(Wifi state) {
  switch (state) {
    case Wifi::Ready: return "HOSTING";
    case Wifi::Connecting: return "JOINING";
    case Wifi::Connected: return "CONNECTED";
    case Wifi::Starting: return "STARTING";
    case Wifi::StopError: return "STILL ON";
    case Wifi::Error: return "HOST ERROR";
    case Wifi::JoinError: return "JOIN ERROR";
    default: return "OFF";
  }
}

inline const char* wifiAction(Wifi state, unsigned selected, bool available) {
  if (!available) return "DISABLED";
  if (state==Wifi::StopError) return selected==3 ? "RETRY STOP" : "USE STOP";
  if (state==Wifi::Error && selected==0) return "RETRY HOST";
  if (state==Wifi::JoinError && selected==1) return "RETRY JOIN";
  const bool hosting=state==Wifi::Ready;
  const bool client=state==Wifi::Connected || state==Wifi::Connecting;
  if (selected==updateTile) return !ota::supported ? "USB ONLY" : hosting ? "STOP FIRST" :
      state==Wifi::Connected ? "CHECK NOW" : "NEED WI-FI";
  if (selected==0) return hosting ? "QR CODE" : client ? "STOP FIRST" : "START AP";
  if (selected==1) return hosting ? "STOP FIRST" : client ? "STATUS" : "JOIN WI-FI";
  if (selected==2) return hosting ? "KEY + IP" : client ? "STATUS" : "OFFLINE";
  return hosting || client ? "DISCONNECT" : "OFFLINE";
}

inline void gridFooter(Screen& s,const char* label) {
  fill(s,1,113,126,1);
  fill(s,8,119,5,5);
  text(s,15,118,label);
  fill(s,84,119,5,5);
  fill(s,90,119,5,5);
  text(s,97,118,"BACK");
}

template<class App>
void tiles(Screen& s,Page page,Grid grid,const Aim& aim,const Status& info,
           const App* apps,bool hasScores,bool available,bool pressed) {
  static constexpr Choice home[]={
    {Icon::Apps,"APPS"},{Icon::Cup,"BEST"},{Icon::Signal,"WI-FI"},
    {Icon::Gear,"SETTINGS"},{Icon::Sound,"SOUND"}
  };
  static constexpr Choice best[]={
    {Icon::Target,"HUNTER"},{Icon::Ship,"ORBIT"},{Icon::Maze,"LABYRINTH"},{Icon::Car,"RACING"},{Icon::Swarm,"SWARM"},
    {Icon::Plane,"DOGFIGHT"},{Icon::Runner,"GINO"}
  };
  static constexpr Choice boards[]={
    {Icon::Maze,"01-04"},{Icon::Maze,"05-08"},{Icon::Maze,"09-12"},{Icon::Maze,"13-16"}
  };
  static constexpr Choice wifi[]={
    {Icon::Qr,"HOST"},{Icon::Signal,"JOIN"},{Icon::Info,"DETAILS"},{Icon::Stop,"STOP"},
    {Icon::Update,"UPDATE"}
  };
  static constexpr Choice settings[]={
    {Icon::Tilt,"TILT"},{Icon::Accel,"ACCEL"},{Icon::Gyro,"GYRO"},
    {Icon::Oled,"OLED"},{Icon::Battery,"POWER"},{Icon::Chip,"SYSTEM"},
    {Icon::Radios,"RADIOS"},{Icon::Storage,"SPACE"},{Icon::Sound,"SOUND"},
    {Icon::Reset,"RUNS"},{Icon::Reset,"SCORES"},{Icon::Font,"FONT"}
  };
  static_assert(sizeof settings/sizeof settings[0]==settingsCount);
  static_assert(sizeof wifi/sizeof wifi[0]==wifiCount);
  static_assert(sizeof boards/sizeof boards[0]==boardPages);
  const Choice* items=nullptr;
  const char* title="MENU";
  const char* action="OPEN";
  char note[24];
  const unsigned hot=grid.pick(aim), selected=grid.index(hot);
  const int used=programPercent(info);
  switch (page) {
    case Page::Home: items=home; break;
    case Page::Apps:
      title="APPS";
      action=selected>grid.count?"AIM AT APP":"NEXT PAGE";
      break;
    case Page::Best: title="BEST"; items=best; break;
    case Page::Boards: title="MAZES"; items=boards; break;
    case Page::Wifi: title="WI-FI"; items=wifi; action=wifiAction(info.wifi,selected,available); break;
    case Page::Settings:
      title="SETTINGS"; items=settings;
      if (selected==progressPage) action="RESET RUNS";
      if (selected==scoresPage) action="RESET BEST";
      if (selected==3) action="BRIGHTNESS";
      if (selected==storageProbe && used>=0) {
        snprintf(note,sizeof note,"STORAGE %d%%",used);
        action=note;
      }
      break;
  }
  if (selected>grid.count) action="AIM AT TILE";
  if (selected==grid.count) action=grid.page+1==grid.pages()?"FIRST PAGE":"NEXT PAGE";
  if (page==Page::Apps && used>=0) {
    text(s,8,2,title);
    char usage[12];
    snprintf(usage,sizeof usage,"%d%%",used);
    text(s,59-6*int(strlen(usage)),2,usage);
    fill(s,8,11,51*used/100,1);
    for(int i=8;i<=58;i+=5) dot(s,i,11);
  } else bold(s,8,3,title);
  if (onAir(info.wifi)) radio(s,65,2,true,1);
  battery(s,info);

  for (unsigned i=0; i<grid.size(); ++i) {
    const unsigned item=grid.index(i);
    const Rect box=grid.rect(i);
    const int cx=box.x+box.w/2, cy=box.y+box.h/2;
    const bool active=i==hot, ink=!active || pressed;
    card(s,box,active,pressed);
    if (page==Page::Wifi && item==updateTile) {
      icon(s,Icon::Update,12,cy,ink);
      text(s,23,cy-3,"FIRMWARE UPDATE",1,ink);
      continue;
    }
    const bool shortcut=page==Page::Home && item==grid.count-1;
    if (page==Page::Best && box.h<26) {
      icon(s,items[item].icon,cx-25,cy,ink);
      centerAt(s,cx+6,cy-3,items[item].name,ink);
      continue;
    }
    if (shortcut && box.w>80) {
      char line[24];
      snprintf(line,sizeof line,"VOL %s MUSIC %s",volumeName(info.volume),info.music ? "ON" : "OFF");
      icon(s,Icon::Sound,11,cy,ink);
      text(s,21,cy-3,line,1,ink);
      if (active) action="SOUND";
      continue;
    }
    if (item==grid.count) {
      char number[16];
      snprintf(number,sizeof number,"%u/%u",grid.page+1,grid.pages());
      centerAt(s,cx,cy-10,number,ink);
      centerAt(s,cx,cy+3,grid.page+1==grid.pages()?"< TOP":"MORE >",ink);
      continue;
    }
    const Choice c=page==Page::Apps ? Choice{apps[item].icon,apps[item].title} :
                   items[item+(page==Page::Home && !hasScores && item>0)];
    const int iy=cy-5;
    if (c.icon!=Icon::App) icon(s,c.icon,cx,iy,ink);
    else {
      const char initial[]={c.name[0],0};
      text(s,cx-5,iy-6,initial,2,ink);
    }
    char label[20];
    const unsigned maxChars=(box.w-2)/6;
    const char* name=c.name;
    if (strlen(name)>maxChars) {
      if (c.icon==Icon::Maze && !strcmp(name,"LABYRINTH")) name="MAZE";
      else if (c.icon==Icon::Plane && !strcmp(name,"DOGFIGHT")) {
        // A condensed seven-pixel wordmark fits all eight letters on a 40px tile.
        static constexpr uint8_t flight[]={
          127,65,65,62,0, 62,65,65,62,0, 62,65,73,121,0, 127,9,9,1,0,
          127,0, 62,65,73,121,0, 127,8,8,127,0, 1,127,1
        };
        for (unsigned x=0;x<sizeof flight;++x)
          for (int y=0;y<7;++y)
            if (flight[x]&(1<<y)) dot(s,cx-18+int(x),cy+5+y,ink);
        name="";
      }
      else {
        snprintf(label,sizeof label,"%.*s",int(maxChars),name);
        name=label;
      }
    }
    centerAt(s,cx,cy+5,name,ink);
    if (!active) continue;
    if (page==Page::Apps) {
      if (strlen(c.name)>6) snprintf(note,sizeof note,"%.11s",c.name);
      else snprintf(note,sizeof note,"PLAY %.8s",c.name);
      action=note;
    } else if (c.icon==Icon::Sound) {
      action=!available ? "DISABLED" : info.soundFault ? "D7 ERROR" :
             info.volumeUnsaved ? "NOT SAVED" : volumeName(info.volume);
    } else if (page==Page::Home && c.icon==Icon::Signal) action=wifiState(info.wifi);
  }
  gridFooter(s,action);
  crosshair(s,bound(aim.x,8,119),bound(aim.y,22,103),pressed,7);
}

inline void credentials(Screen& s, const Status& info) {
  fill(s,1,15,126,15);
  char label[32];
  snprintf(label,sizeof label,"WI-FI ON / %u JOINED",info.clients);
  center(s,19,label,1,false);
  text(s,3,37,"NETWORK");
  bold(s,3,48,info.ssid);
  text(s,3,64,"PASSWORD");
  bold(s,3,75,info.password);
  text(s,3,94,"IP");
  text(s,24,94,info.ip);
  gestures(s,"QR","STOP");
}

inline void metric(Screen& s, int y, const char* key, const char* value) {
  text(s,y<9 ? 8 : 3,y,key);
  text(s,(y<9 ? 120 : 125)-6*int(strlen(value)),y,value);
}

inline void tilt(Screen& s, const keychain::Frame& f) {
  frame(s,3,38,63,63);
  for (int i=-24; i<=24; i+=4) {
    dot(s,34+i,69);
    dot(s,34,69+i);
  }
  frame(s,28,63,13,13);
  const int x=int(f.gravityX*1000), y=int(f.gravityY*1000);
  auto offset = [](int mg) { return mg>1000 ? 26 : mg < -1000 ? -26 : mg*26/1000; };
  const int px=34+offset(x), py=69+offset(y);
  fill(s,px-3,py-2,7,5);
  fill(s,px-2,py-3,5,7);
  dot(s,px,py,false);
  text(s,74,43,"X AXIS");
  text(s,74,74,"Y AXIS");
  auto reading = [&](int row, int mg) {
    const int magnitude = mg<0 ? -mg : mg;
    char value[18];
    snprintf(value,sizeof value,"%c%d.%03dG",mg<0 ? '-' : '+',magnitude/1000,magnitude%1000);
    bold(s,74,row,value);
  };
  reading(56,x);
  reading(87,y);
}

inline void pattern(Screen& s) {
  // Four static, one-pixel patterns make stuck rows and columns easier to spot.
  frame(s,0,34,128,73);
  for (int j=0; j<32; ++j)
    for (int i=0; i<60; ++i) {
      if (i & 1) s.plot(3+i,37+j);
      if (j & 1) s.plot(65+i,37+j);
      if ((i+j) & 1) s.plot(3+i,72+j);
      if ((i+j) % 6 < 3) s.plot(65+i,72+j);
    }
}

// X and Y share the same reticle on both live sensor pages. The narrow
// strip is a separate bipolar Z gauge. Values use native GY-521 axes.
inline void axes(Screen& s, const keychain::Frame& f, bool gyro) {
  if (gyro && !f.gyroReady) {
    pixel::text(s,6,58,"GYRO WAKING");
    pixel::text(s,6,76,"TURN TO TEST");
    return;
  }
  const float v[] = {gyro ? f.gyroX : f.accelX, gyro ? f.gyroY : f.accelY,
                     gyro ? f.gyroZ : f.accelZ};
  auto pos = [&](float value) {
    const int p = int(value*(gyro ? .2f : 24.f));
    return p > 24 ? 24 : p < -24 ? -24 : p;
  };
  frame(s,2,36,57,57);
  for (int i=-24; i<=24; i+=4) {
    dot(s,30+i,64);
    dot(s,30,64+i);
  }
  const int x=30+pos(v[0]), y=64-pos(v[1]);
  fill(s,x-3,y-2,7,5);
  fill(s,x-2,y-3,5,7);
  dot(s,x,y,false);
  fill(s,65,40,1,49);
  fill(s,62,64,7,1);
  fill(s,62,63-pos(v[2]),7,3);
  center(s,99,gyro ? "DEGREES / SECOND" : "ACCELERATION / G");
  for(int i=0;i<3;++i) {
    char line[16];
    int n=int(v[i]*(gyro ? 10 : 1000));
    const char sign=n<0 ? '-' : '+';
    if (n<0) n=-n;
    snprintf(line,sizeof line,gyro ? "%c %c%d.%d" : "%c %c%d.%03d",
             'X'+i,sign,n/(gyro ? 10 : 1000),n%(gyro ? 10 : 1000));
    text(s,77,40+i*21,line);
  }
}

inline void storage(Screen& s, const Status& info) {
  const int used=programPercent(info);
  char value[28];
  if (used>=0) {
    snprintf(value,sizeof value,"%d%% USED",used);
    metric(s,36,"FIRMWARE",value);
    frame(s,3,47,122,11);
    fill(s,5,49,int(118ull*info.sketchBytes/info.slotBytes),7);
    snprintf(value,sizeof value,"%u/%u KIB",1+(info.sketchBytes-1)/1024,info.slotBytes/1024);
    metric(s,64,"SLOT",value);
    snprintf(value,sizeof value,"%u KIB",(info.slotBytes-info.sketchBytes)/1024);
    metric(s,78,"FREE",value);
  } else {
    metric(s,36,"FIRMWARE","N/A");
    pixel::text(s,6,55,"CHECK APP PARTITION");
    pixel::text(s,6,71,"AUTO RETRY 1S");
  }
  fill(s,3,90,122,1);
  if (info.nvsTotal) {
    snprintf(value,sizeof value,"%u/%u",info.nvsUsed,info.nvsTotal);
    metric(s,97,"NVS ENTRIES",value);
  } else metric(s,97,"NVS N/A","RETRYING");
}

inline unsigned barIndex(const Aim& aim,unsigned n) {
  return unsigned(bound(aim.x,0,127))*n/128;
}
inline unsigned soundPick(const Aim& aim) {
  return aim.y<77 ? barIndex(aim,4) : aim.x<64 ? 4 : 5;
}

// Filled bars show the saved level. A separate outline tracks the sight.
inline void bars(Screen& s,unsigned count,unsigned current,unsigned focus,bool pressed) {
  const bool sound=count==4;
  const int base=sound ? 68 : 79;
  for (unsigned i=0;i<count;++i) {
    const int x=(128*i+count-1)/count, end=(128*(i+1)+count-1)/count;
    const int width=end-x-12, left=x+6;
    const bool hot=i==focus;
    if (hot) {
      frame(s,x+1,16,end-x-2,base-9);
      if (pressed) frame(s,x+3,18,end-x-6,base-13);
    }
    if (sound && !i) {
      // A crossed speaker occupies the mute end of the scale.
      if (!current) fill(s,5,base-19,22,20);
      for (int j=0;j<6;++j) fill(s,8+j,base-10-j/2,1,4+j,current!=0);
      for (int j=0;j<7;++j) {
        dot(s,16+j,base-12+j,current!=0);
        dot(s,16+j,base-6-j,current!=0);
      }
    } else {
      const int h=sound ? 14*int(i) : 9+10*int(i);
      if (i<=current) fill(s,left,base-h,width,h);
      else frame(s,left,base-h,width,h);
    }
  }
}

inline void soundPanel(Screen& s,const Status& info,bool available,const Aim& aim,bool pressed) {
  const unsigned focused=soundPick(aim);
  bold(s,8,3,"SOUND");
  text(s,45,3,volumeName(info.volume));
  battery(s,info);
  bars(s,4,info.volume,focused,pressed);
  for(unsigned i=4;i<6;++i) {
    const Rect box={i==4?1:65,78,62,33};
    const int x=box.x+box.w/2, y=box.y+box.h/2;
    const bool hot=i==focused, ink=!hot || pressed;
    card(s,box,hot,pressed);
    if(i==4) {
      fill(s,x-4,y-11,10,2,ink);
      for(int j=-4;j<=4;j+=8) {
        fill(s,x+j,y-10,2,10,ink);
        fill(s,x+j-3,y-2,5,3,ink);
      }
    } else icon(s,Icon::Sound,x,y-5,ink);
    centerAt(s,x,y+5,i==4 ? (info.music?"MUSIC ON":"MUSIC OFF") : "TEST",ink);
  }
  const char* levels[]={"MUTE ALL","SET LOW","SET MED","SET HIGH"};
  const char* hint=focused<4 ? levels[focused] :
                   focused==4 ? (info.music ? "MUSIC OFF" : "MUSIC ON") :
                   info.volume ? "TEST" : "SET VOLUME";
  gridFooter(s,!available?"DISABLED":info.soundFault?"D7 RETRY":
               info.volumeUnsaved?"RETRY SAVE":hint);
  crosshair(s,bound(aim.x,8,119),bound(aim.y,22,103),pressed,7);
}

inline void lightPanel(Screen& s,const Status& info,const Aim& aim,bool pressed) {
  const unsigned focused=aim.y>=89 ? 5 : barIndex(aim,5);
  bold(s,8,3,"BRIGHTNESS");
  battery(s,info);
  bars(s,5,info.brightness,focused,pressed);
  card(s,{1,89,126,22},focused==5,pressed);
  centerAt(s,64,97,"TEST PATTERN",focused!=5 || pressed);
  char hint[16];
  snprintf(hint,sizeof hint,"SET LEVEL %u",focused+1);
  gridFooter(s,info.brightnessUnsaved ? "RETRY SAVE" : focused==5 ? "OLED TEST" : hint);
  crosshair(s,bound(aim.x,8,119),bound(aim.y,22,103),pressed,7);
}

inline void diagnostics(Screen& s, unsigned probe, const keychain::Frame& f, const Status& info) {
  static constexpr const char* names[probeCount] = {"LIVE TILT","ACCELEROMETER","GYROSCOPE","OLED CHECK","POWER","SYSTEM","RADIOS","STORAGE"};
  char value[28];
  fill(s,1,15,126,15);
  bold(s,5,19,names[probe],false);
  snprintf(value,sizeof value,"%u/%u",probe+1,probeCount);
  text(s,105,19,value,1,false);
  switch (probe) {
    case 0: tilt(s,f); break;
    case 1: axes(s,f,false); break;
    case gyroProbe: axes(s,f,true); break;
    case 3: pattern(s); break;
    case 4:
      if (info.batteryMv) {
        snprintf(value,sizeof value,"%u MV",info.batteryMv);
        pixel::text(s,6,42,value,2);
        snprintf(value,sizeof value,"ESTIMATE %d%%",Battery::percent(info.batteryMv));
        pixel::text(s,6,68,value);
        pixel::text(s,6,84,info.usbHost?"USB HOST LINK":"NO USB DATA LINK");
        pixel::text(s,6,98,"RED LED FOR CHARGE");
      } else {
#if KEYCHAIN_BATTERY_DIVIDER
        pixel::text(s,6,42,"NO READING",2);
        pixel::text(s,6,68,"CHECK D0 DIVIDER");
        pixel::text(s,6,86,"AUTO RETRY 5S");
#else
        pixel::text(s,6,42,"DISABLED",2);
        pixel::text(s,6,68,"D0 DIVIDER REQUIRED");
        pixel::text(s,6,86,"SEE POWERCONFIG.H");
#endif
      }
      break;
    case 5:
      center(s,39,"XIAO ESP32-C6");
      snprintf(value,sizeof value,"%u MHZ",info.cpuMHz);
      metric(s,56,"CPU",info.cpuMHz ? value : "N/A");
      snprintf(value,sizeof value,"%u KIB",info.freeKiB);
      metric(s,74,"FREE HEAP",info.cpuMHz ? value : "N/A");
      snprintf(value,sizeof value,"%u:%02u:%02u",info.uptimeSec/3600,
               info.uptimeSec/60%60,info.uptimeSec%60);
      metric(s,92,"UPTIME",info.cpuMHz ? value : "N/A");
      break;
    case 6:
      metric(s,40,"WI-FI",wifiState(info.wifi));
      metric(s,55,"BLUETOOTH LE","UNUSED");
      metric(s,70,"MATTER","UNUSED");
      fill(s,3,85,122,1);
      center(s,94,*info.ip ? info.ip : "2.4 GHZ");
      break;
    case storageProbe: storage(s,info); break;
  }
  gestures(s,"NEXT",nullptr);
}
}  // namespace menu
