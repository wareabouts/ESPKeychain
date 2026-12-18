#pragma once
#include "Battery.h"
#include "MenuServices.h"
#include "PowerConfig.h"
#include "TiltRing.h"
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
enum class Icon { App, Sand, Maze, Pen, Jelly, Target, Ship, Car, Apps, Cup, Signal, Gear, Qr, Info, Stop,
                  Tilt, Accel, Gyro, Oled, Battery, Chip, Radios, Storage, Sound };
enum class Ring { Home, Apps, Best, Boards, Wifi, Settings };

inline void center(Screen& s, int y, const char* word, int size=1, bool ink=true) {
  text(s, (128-(int(strlen(word))*6-1)*size)/2, y, word, size, ink);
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
    const int x=hold ? 1 : 16;
    fill(s,x,119,5,5);
    text(s,x+7,118,tap);
  }
  if (hold) {
    const int w=7+6*int(strlen(tap));
    const int mid = w+1+(90-w-14-int(strlen(hold))*6)/2;
    fill(s,mid,119,12,5);
    text(s,mid+14,118,hold);
  }
  const int back=hold ? 91 : tap ? 75 : 45;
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
  frame(s,81,2,13,9);
  fill(s,94,4,2,5);
  if (info.batteryMv) {
    const int pct = Battery::percent(info.batteryMv);
    char value[12];
    snprintf(value,sizeof value,"%d%%",pct);
    text(s,128-6*int(strlen(value)),3,value);
    fill(s,83,4,(pct*9+99)/100,5);
  } else {
    // Unknown voltage gets a dash and an explicit N/A, never an empty gauge.
    fill(s,85,6,5,1);
    text(s,103,3,"N/A");
  }
}

inline void header(Screen& s, const Status& info) {
  bold(s,1,3,"KEYCHAIN");
  radio(s,63,2,info.wifi == Wifi::Ready || info.wifi == Wifi::StopError,1);
  battery(s,info);
}

constexpr unsigned gyroProbe = 2, storageProbe = 7, probeCount = 8, boardPages = 4;
// Sound is a control, so skip it when tapping NEXT through diagnostics.
constexpr unsigned soundPage = probeCount, settingsCount = probeCount+1;

// Hit testing and painting must divide the circle into identical sectors.
constexpr unsigned countFor(Ring ring, unsigned appCount, bool hasScores) {
  switch (ring) {
    case Ring::Home: return hasScores ? 4 : 3;
    case Ring::Apps: return appCount;
    case Ring::Best: return 4;
    case Ring::Wifi: return 3;
    case Ring::Boards: return boardPages;
    case Ring::Settings: return settingsCount;
  }
  return 0;
}

// Each icon occupies thirteen rows, with the leftmost pixel in bit 12.
inline void icon(Screen& s, Icon which, int x, int y, bool ink) {
  static constexpr uint16_t rows[][13] = {
    {0x1fff,0x1fff,0x0c06,0x0df6,0x06ec,0x0358,0x01b0,0x0358,0x060c,0x0c46,0x0df6,0x1fff,0x1fff}, // Sand
    {0x1fff,0x1fff,0x18c3,0x1adb,0x18db,0x1edb,0x1edb,0x181b,0x1bfb,0x1bfb,0x180b,0x1fff,0x1fff}, // Maze
    {0x000c,0x001e,0x0037,0x007b,0x00de,0x018c,0x0318,0x0630,0x0c60,0x0ec0,0x0b80,0x1f3f,0x1c3f}, // Pen
    {0x0000,0x00f8,0x03fe,0x07fe,0x0cff,0x0dff,0x1d77,0x1f77,0x1fff,0x0f9e,0x0ffe,0x07fc,0x0000}, // Jelly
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
    {0x0044,0x00c2,0x01d2,0x03c9,0x1fc9,0x1fc9,0x1fc9,0x1fc9,0x1fc9,0x03c9,0x01d2,0x00c2,0x0044}, // Sound
  };
  static_assert(sizeof rows / sizeof rows[0] == unsigned(Icon::Sound));
  if (which==Icon::App) return;
  const auto& glyph = rows[unsigned(which)-1];
  for (int j=0; j<13; ++j)
    for (int i=0; i<13; ++i)
      if (glyph[j] & (1u << (12-i))) dot(s,x+i-6,y+j-6,ink);
}

// Fill a rounded tile under the glyph, clearing the orbit behind it.
inline void tile(Screen& s, int x, int y, int r, bool ink) {
  for (int j=-r; j<=r; ++j) {
    const int d = r-abs(j);
    const int half = r - (d==0 ? 4 : d==1 ? 2 : d<4 ? 1 : 0);
    fill(s,x-half,y+j,2*half+1,1,ink);
  }
}

// Slightly wider across the face, leaving the corners for voltage and title.
// Walk the flatter part of each quadrant in x, then the steeper part in y.
constexpr int radiusX=51;
inline void orbit(Screen& s, int radiusY) {
  auto arc = [&](int a,int b,bool swap) {
    int y=b;
    for (int x=0; x<=a; ++x) {
      while (y>0 && (2*y-1)*(2*y-1)*a*a > 4*b*b*(a*a-x*x)) --y;
      for (int i=-1; i<=1; i+=2) for (int j=-1; j<=1; j+=2)
        dot(s,64+i*(swap ? y : x),56+j*(swap ? x : y));
      if (b*b*x>=a*a*y) break;
    }
  };
  arc(radiusX,radiusY,false);
  arc(radiusY,radiusX,true);
}

inline int radial(int d, int r) {
  return (d*r+(d<0 ? -500 : 500))/1000;
}

inline void pointer(Screen& s, int x0,int y0,int dx,int dy,int inset) {
  const int x=x0-radial(dx,inset), y=y0-radial(dy,inset);
  for (int j=-6; j<=6; ++j) for (int i=-6; i<=6; ++i) {
    const int along=i*dx+j*dy, across=j*dx-i*dy;
    if (along>=-250 && along+abs(across)<=5100) dot(s,x+i,y+j);
  }
}

// The caption area stays inside the smallest radius of the pointer. Long
// custom app names and hints get two lines, with a word break when possible.
inline void caption(Screen& s, const char* word, int y, bool primary) {
  const int n=int(strlen(word));
  if (n>9) {
    int at=n/2;
    for (int i=1; i<n; ++i) if (word[i]==' ' && i<=8 && n-i-1<=8) at=i;
    char first[9] = {};
    if (at>8) at=8;
    memcpy(first,word,at);
    center(s,y-7,first);
    center(s,y+1,word+at+(word[at]==' '));
  } else if (primary && n<=4) {
    center(s,y-6,word,2);
  } else if (primary && n<=8) {
    bold(s,64-(7*n)/2,y-3,word);
  } else {
    center(s,y-3,word);
  }
}

struct Choice { Icon icon; const char* name; const char* hint; };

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

// A null action hides the tap legend. The hint explains how to proceed.
inline const char* wifiAction(Wifi state, bool available, unsigned selected, const char*& hint) {
  if (!available || state==Wifi::Starting) {
    hint=available ? "STARTING" : "DISABLED";
    return nullptr;
  }
  if (state==Wifi::Ready) return selected==2 ? "STOP" : "OPEN";
  if (state==Wifi::StopError) {
    hint=selected==2 ? "STILL ON" : "USE STOP";
    return selected==2 ? "RETRY" : nullptr;
  }
  if (selected==0) {
    hint=state==Wifi::Error ? "AP ERROR" : "START AP";
    return state==Wifi::Error ? "RETRY" : "START";
  }
  hint=selected==1 ? "USE JOIN" : "AP OFF";
  return nullptr;
}

// All menus start at 12 o'clock and advance clockwise, just like initials.
// App names and icons come from the launcher registry, including user apps.
template<class App>
void dial(Screen& s, Ring ring, unsigned selected, const Status& info, const App* apps,
          unsigned appCount, bool hasScores=true, bool servicesAvailable=true, bool pressed=false) {
  static constexpr Choice home[] = {
    {Icon::Apps,"APPS","TILT/TAP"}, {Icon::Cup,"BEST","RECORDS"},
    {Icon::Signal,"WI-FI","HOTSPOT"}, {Icon::Gear,"SETTINGS","CONTROLS"}
  };
  static constexpr Choice best[] = {
    {Icon::Target,"HUNTER","TOP FIVE"}, {Icon::Ship,"ORBIT","TOP FIVE"},
    {Icon::Maze,"LABYRINTH","TIMES"}, {Icon::Car,"RACING","TIMES"}
  };
  static constexpr Choice boards[] = {
    {Icon::App,"1-4","BOARDS"}, {Icon::App,"5-8","BOARDS"},
    {Icon::App,"9-12","BOARDS"}, {Icon::App,"13-16","BOARDS"}
  };
  static constexpr Choice wifi[] = {
    {Icon::Qr,"JOIN","QR CODE"}, {Icon::Info,"DETAILS","KEY + IP"}, {Icon::Stop,"STOP","HOTSPOT"}
  };
  static constexpr Choice settings[] = {
    {Icon::Tilt,"TILT","LIVE"}, {Icon::Accel,"ACCEL","G FORCE"}, {Icon::Gyro,"GYRO","DEG/SEC"},
    {Icon::Oled,"OLED","PIXELS"}, {Icon::Battery,"POWER","BATTERY"}, {Icon::Chip,"SYSTEM","XIAO"},
    {Icon::Radios,"RADIOS","STATUS"}, {Icon::Storage,"STORAGE","FIRMWARE"},
    {Icon::Sound,"SOUND","VOLUME"}
  };
  static_assert(sizeof settings/sizeof settings[0] == settingsCount);
  static_assert(sizeof boards/sizeof boards[0] == boardPages);
  static_assert(sizeof best/sizeof best[0] == countFor(Ring::Best,0,true));

  const Choice* choices = nullptr;
  const char* heading = "MENU";
  const char* action = "OPEN";
  const unsigned count = countFor(ring,appCount,hasScores);
  if (selected>=count) return;
  switch (ring) {
    case Ring::Home: choices=home; break;
    case Ring::Apps: heading="APPS"; action="PLAY"; break;
    case Ring::Best: choices=best; heading="BEST"; break;
    case Ring::Boards: choices=boards; heading="MAZE"; break;
    case Ring::Wifi: choices=wifi; heading="WI-FI"; break;
    case Ring::Settings: choices=settings; heading="SETTINGS"; break;
  }
  const bool radioOn = info.wifi==Wifi::Ready || info.wifi==Wifi::StopError;
  char usage[12];
  const int used=programPercent(info);
  if (ring==Ring::Apps && used>=0) {
    text(s,1,1,heading);
    snprintf(usage,sizeof usage,"%d%%",used);
    text(s,53-6*int(strlen(usage)),1,usage);
    fill(s,1,9,51*used/100,2);
    for (int x=1;x<=51;x+=5) dot(s,x,10);
  } else if (ring==Ring::Settings) text(s,1,3,heading);
  else bold(s,1,3,heading);
  if (radioOn) radio(s,58,116,true,1);
  battery(s,info);
  // Beyond nine apps use dots so that adjacent icons never collide.
  const bool compact=count>9;
  const int radiusY=compact ? 40 : 44;
  orbit(s,radiusY);
  Choice current{};
  for (unsigned i=0; i<count; ++i) {
    const bool active = i==selected;
    const bool skip = ring==Ring::Home && !hasScores && i>0;
    const Choice item = choices ? choices[i+skip] : Choice{apps[i].icon,apps[i].title,apps[i].action};
    const int dx=TiltRing::x(i,count), dy=TiltRing::y(i,count);
    const int x=64+radial(dx,radiusX), y=56+radial(dy,radiusY);
    if (compact) {
      fill(s,x-4,y-4,9,9,false);
      if (active) tile(s,x,y,4,true);
      fill(s,x-1,y-1,3,3,!active || !pressed);
    } else {
      tile(s,x,y,active ? 11 : 9,false);
      if (active) {
        tile(s,x,y,10,true);
        if (pressed) tile(s,x,y,8,false);
      }
      const bool ink=!active || pressed;
      if (item.icon==Icon::App) {
        if (ring==Ring::Boards) {
          const char* starts[]={"01","05","09","13"};
          text(s,x-5,y-3,starts[i],1,ink);
        } else {
          const char letter[]={item.name[0],0};
          text(s,x-5,y-6,letter,2,ink);
        }
      } else icon(s,item.icon,x,y,ink);
    }
    if (active) {
      current=item;
      pointer(s,x,y,dx,dy,compact ? 13 : 18);
    }
  }
  if (ring==Ring::Home && current.icon==Icon::Signal)
    current.hint=!servicesAvailable ? "DISABLED" : radioOn ? "AP ON" : "AP OFF";
  if (ring==Ring::Wifi)
    action=wifiAction(info.wifi,servicesAvailable,selected,current.hint);
  if (ring==Ring::Settings && selected==storageProbe && used>=0) {
    snprintf(usage,sizeof usage,"%d%% USED",used);
    current.hint=usage;
  }
  if (ring==Ring::Settings && selected==soundPage)
    current.hint=!servicesAvailable ? "DISABLED" : info.soundFault ? "D7 ERROR" :
                 info.volumeUnsaved ? "NOT SAVED" : volumeName(info.volume);
  caption(s,current.name,48,true);
  caption(s,current.hint,64,false);
  gestures(s,action,nullptr);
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
  text(s,3,y,key);
  text(s,125-6*int(strlen(value)),y,value);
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
    center(s,58,"GYRO WAKING");
    center(s,76,"TURN TO TEST");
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
    center(s,55,"CHECK APP PARTITION");
    center(s,71,"AUTO RETRY 1S");
  }
  fill(s,3,90,122,1);
  if (info.nvsTotal) {
    snprintf(value,sizeof value,"%u/%u",info.nvsUsed,info.nvsTotal);
    metric(s,97,"NVS ENTRIES",value);
  } else metric(s,97,"NVS N/A","RETRYING");
}

inline void soundPanel(Screen& s, const Status& info, bool available) {
  fill(s,1,15,126,15);
  bold(s,5,19,"GAME SOUND",false);
  icon(s,Icon::Sound,115,22,false);
  if (!available) {
    center(s,62,"AUDIO DISABLED");
    return gestures(s,nullptr,nullptr);
  }
  center(s,36,volumeName(info.volume),2);
  for (unsigned i=0;i<9;++i) {
    const int x=6+i*13,h=6+i*2;
    if (i<info.volume*3) fill(s,x,79-h,11,h);
    else frame(s,x,79-h,11,h);
  }
  if (info.soundFault || info.volumeUnsaved) {
    center(s,85,info.soundFault ? (info.volumeUnsaved ? "D7 + SAVE ERROR" : "D7 AUDIO ERROR")
                                : "VOLUME NOT SAVED");
    center(s,99,"HOLD TO RETRY");
    return gestures(s,"VOL","RETRY");
  }
  char next[20];
  snprintf(next,sizeof next,"TAP FOR %s",volumeName((info.volume+1)%4));
  center(s,91,next);
  gestures(s,"VOL",info.volume ? "TEST" : nullptr);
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
        center(s,42,value,2);
        snprintf(value,sizeof value,"ESTIMATE %d%%",Battery::percent(info.batteryMv));
        center(s,68,value);
        center(s,88,"USB CAN READ HIGH");
      } else {
#if KEYCHAIN_BATTERY_DIVIDER
        center(s,42,"NO READING",2);
        center(s,68,"CHECK D0 DIVIDER");
        center(s,86,"AUTO RETRY 5S");
#else
        center(s,42,"DISABLED",2);
        center(s,68,"D0 DIVIDER REQUIRED");
        center(s,86,"SEE POWERCONFIG.H");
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
      metric(s,40,"WI-FI AP",info.wifi == Wifi::Ready ? "ON" :
          info.wifi == Wifi::StopError ? "STILL ON" : info.wifi == Wifi::Error ? "ERROR" : "OFF");
      metric(s,55,"BLUETOOTH LE","UNUSED");
      metric(s,70,"MATTER","UNUSED");
      fill(s,3,85,122,1);
      center(s,94,"AP ONLY");
      break;
    case storageProbe: storage(s,info); break;
  }
  gestures(s,"NEXT",nullptr);
}
}  // namespace menu
