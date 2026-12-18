#pragma once
#include "MenuServices.h"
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
enum class Icon { App, Sand, Maze, Pen, Jelly, Target, Ship };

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
  const int w=7+6*int(strlen(tap));
  const int x=hold ? 1 : 16;
  fill(s,x,119,5,5);
  text(s,x+7,118,tap);
  if (hold) {
    const int mid = w+1+(90-w-14-int(strlen(hold))*6)/2;
    fill(s,mid,119,12,5);
    text(s,mid+14,118,hold);
  }
  const int back=hold ? 91 : 75;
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

inline void header(Screen& s, const Status& info) {
  bold(s,1,3,"KEYCHAIN");
  radio(s,63,2,info.wifi == Wifi::Ready || info.wifi == Wifi::StopError,1);
  frame(s,81,2,13,9);
  fill(s,94,4,2,5);
  if (info.batteryMv) {
    const unsigned cv = (info.batteryMv+5)/10;
    char value[12];
    snprintf(value,sizeof value,"%u.%02uV",cv/100,cv%100);
    text(s,99,3,value);
    fill(s,84,6,7,1);
    fill(s,87,4,1,5);
  } else {
    // Unknown voltage gets a dash and an explicit N/A, never an empty gauge.
    fill(s,85,6,5,1);
    text(s,103,3,"N/A");
  }
}

inline void tabs(Screen& s, int active, bool hasScores) {
  if (hasScores) {
    static constexpr const char* names[] = {"APPS","BEST","WIFI","TESTS"};
    for (int i=0; i<4; ++i) {
      const int x=i*32;
      fill(s,x,28,31,1);
      if (i==active) {
        fill(s,x,17,31,12);
        fill(s,x+2,15,27,2);
      }
      text(s,x+(i==3 ? 1 : 4),19,names[i],1,i!=active);
    }
    return;
  }
  static constexpr const char* names[] = {"APPS","WI-FI","TESTS"};
  for (int i=0; i<3; ++i) {
    const int x = 1+i*43;
    if (i==active) {
      fill(s,x,17,40,12);
      fill(s,x+2,15,36,2);
    } else {
      fill(s,x,28,40,1);
    }
    text(s,x+(i==0 ? 8 : 5),19,names[i],1,i!=active);
  }
}

inline void icon(Screen& s, Icon which, int x, int y, bool ink) {
  if (which == Icon::Sand) {
    fill(s,x,y,22,2,ink);
    fill(s,x,y+22,22,2,ink);
    for (int j=0; j<20; ++j) {
      int inset = j < 10 ? j-2 : 17-j;
      if (inset < 0) inset = 0;
      fill(s,x+2+inset,y+j+2,2,1,ink);
      fill(s,x+18-inset,y+j+2,2,1,ink);
    }
    for (int j=0; j<4; ++j) {
      fill(s,x+6+j,y+6+j,10-2*j,1,ink);
      fill(s,x+5+j,y+21-j,12-2*j,1,ink);
    }
    fill(s,x+10,y+12,2,2,ink);
    dot(s,x+10,y+16,ink);
  } else if (which == Icon::Maze) {
    fill(s,x,y,24,2,ink);
    fill(s,x,y+22,24,2,ink);
    fill(s,x,y,2,24,ink);
    fill(s,x+22,y,2,24,ink);
    fill(s,x+8,y,2,16,ink);
    fill(s,x+15,y+8,2,16,ink);
    fill(s,x+3,y+4,4,2,ink);
    fill(s,x+4,y+3,2,4,ink);
    fill(s,x+18,y+17,3,3,ink);
  } else if (which == Icon::Pen) {
    for (int i=0; i<15; ++i) {
      fill(s,x+15-i,y+i+1,3,3,ink);
      fill(s,x+19-i,y+i+5,3,3,ink);
    }
    for (int i=0; i<5; ++i) {
      fill(s,x+16+i,y+1+i,3,3,ink);
      fill(s,x+12+i,y+5+i,2,2,ink);
      fill(s,x+1,y+16+i,5-i,1,ink);
    }
    fill(s,x,y+22,22,2,ink);
  } else if (which == Icon::Jelly) {
    for (int j=-9; j<=9; ++j)
      for (int i=-11; i<=11; ++i)
        if (i*i*81 + j*j*121 <= 9801) dot(s,x+11+i,y+13+j,ink);
    fill(s,x+6,y+8,4,2,!ink);
    fill(s,x+4,y+10,2,2,!ink);
    fill(s,x+9,y+13,2,3,!ink);
    fill(s,x+16,y+13,2,3,!ink);
    fill(s,x+12,y+17,3,1,!ink);
  } else if (which == Icon::Target) {
    for (int j=-11; j<=11; ++j) for (int i=-11; i<=11; ++i) {
      const int r2=i*i+j*j;
      if ((r2>=56 && r2<=90) || r2<=5 || ((!i || !j) && r2>=25))
        dot(s,x+11+i,y+11+j,ink);
    }
  } else if (which == Icon::Ship) {
    for (int i=0; i<11; ++i) {
      const int top=i<4 ? i*2 : i>8 ? 9 : i+5;
      fill(s,x+11-i,y+top,1,18-top,ink);
      fill(s,x+11+i,y+top,1,18-top,ink);
    }
    fill(s,x+10,y+7,3,5,!ink);
    fill(s,x+7,y+19,2,3,ink);
    fill(s,x+14,y+19,2,3,ink);
    fill(s,x+11,y+20,1,4,ink);
  } else {
    for (int j=0; j<=12; j+=12)
      for (int i=0; i<=12; i+=12) fill(s,x+1+i,y+1+j,9,9,ink);
  }
}

inline void row(Screen& s, int index, Icon art, const char* title,
                const char* action, bool selected) {
  const int y=33+index*38;
  if (selected) {
    fill(s,1,y+2,126,31);
    fill(s,3,y,122,35);
  }
  icon(s,art,7,y+5,!selected);
  bold(s,37,y+7,title,!selected);
  fill(s,37,y+22,5,5,!selected);
  text(s,45,y+21,action,1,!selected);
  if (selected) text(s,118,y+14,">",1,false);
}

inline void connect(Screen& s, const Status& info, bool available) {
  const bool ready = info.wifi == Wifi::Ready;
  const bool failed = info.wifi == Wifi::Error;
  const bool starting = info.wifi == Wifi::Starting;
  const bool stillOn = info.wifi == Wifi::StopError;
  radio(s,8,42,ready || stillOn,2);
  bold(s,44,40,"HOTSPOT");
  const char* state = !available ? "UNAVAILABLE" : stillOn ? "STILL ON" :
      failed ? "ERROR" : ready ? "ON" : starting ? "STARTING" : "OFF";
  text(s,44,54,state);
  fill(s,3,70,122,1);
  const char* action = nullptr;
  if (stillOn) {
    center(s,79,"CANNOT STOP WI-FI");
    center(s,94,"HOLD TO STOP");
    action = "STOP";
  } else if (ready) {
    char count[22];
    snprintf(count,sizeof count,"%u JOINED",info.clients);
    center(s,79,info.ssid);
    center(s,94,count);
    action = "QR";
  } else if (failed) {
    center(s,79,"WI-FI UNAVAILABLE");
    center(s,94,"HOLD TO RETRY");
    action = "RETRY";
  } else if (!available || starting) {
    center(s,85,starting ? "PLEASE WAIT" : "RADIO DISABLED");
  } else {
    center(s,79,"HOLD FOR JOIN CODE");
    center(s,94,"NO INTERNET ACCESS");
    action = "START";
  }
  gestures(s,"NEXT",action);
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

inline void tests(Screen& s, const Status& info) {
  // A miniature logic analyzer trace.
  frame(s,4,38,31,25);
  for (int i=0; i<26; ++i) {
    const int start = i==7 || i==12 || i==18 ? 43 : i<7 ? 55 : i<12 ? 43 : i<18 ? 55 : 43;
    fill(s,7+i,start,1,(i==7 || i==12 || i==18) ? 13 : 1);
  }
  bold(s,42,40,"DIAGNOSTICS");
  if (info.cpuMHz) {
    char clock[22];
    snprintf(clock,sizeof clock,"%u MHZ",info.cpuMHz);
    text(s,42,54,clock);
  } else {
    text(s,42,54,"XIAO ESP32-C6");
  }
  fill(s,3,70,122,1);
  center(s,79,"TILT / ACCEL / GYRO");
  center(s,94,"OLED / POWER / MORE");
  gestures(s,"NEXT","OPEN");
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

constexpr unsigned gyroProbe = 2, probeCount = 7;
inline void diagnostics(Screen& s, unsigned probe, const keychain::Frame& f, const Status& info) {
  static constexpr const char* names[probeCount] = {"LIVE TILT","ACCELEROMETER","GYROSCOPE","OLED CHECK","POWER","SYSTEM","RADIOS"};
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
        center(s,69,"BATTERY VOLTAGE");
        center(s,88,"D0 INPUT");
      } else {
        center(s,42,"NO GAUGE",2);
        center(s,68,"NO BATTERY READING");
        center(s,86,"D0 DIVIDER REQUIRED");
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
  }
  gestures(s,"NEXT",nullptr);
}
}  // namespace menu
