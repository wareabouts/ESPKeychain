#pragma once
#include "MenuArt.h"

class FlowPanel {
  menu::Aim aim;
  bool active=false, locked=false;
  float slopeX=0,slopeY=0;
  // Keep separate settings for a pile and a pool across transformations.
  struct Material { unsigned amount=3, resistance=1; };
  Material presets[2];

  unsigned pick() const {
    if (aim.y>=87) return aim.x<64 ? 8 : 9;
    return (aim.y<56 ? 0 : 4)+unsigned(aim.x)/32;
  }

  void draw(keychain::Screen& s,bool liquid) const {
    using namespace menu;
    const auto& m=presets[liquid];
    const unsigned focus=pick();
    s.clear();
    icon(s,Icon::Flow,19,11,true);
    bold(s,31,8,"FLOW");
    text(s,81,8,liquid ? "WATER" : "SAND");
    fill(s,6,22,116,1);
    const char* sand[]={"256","512","768","1024"};
    const char* water[]={"48","96","144","192"};
    const char* drag[]={"LOW","MED","HIGH","MAX"};
    for (unsigned row=0;row<2;++row) {
      const int y=row ? 59 : 28;
      bold(s,7,y,row ? (liquid ? "VISCOSITY" : "FRICTION") : "PARTICLES");
      const char* value=row ? drag[m.resistance] : (liquid ? water : sand)[m.amount];
      text(s,122-int(strlen(value))*6,y,value);
      for (unsigned i=0;i<4;++i) {
        const int x=32*int(i)+3;
        const bool selected=i<=(row ? m.resistance : m.amount);
        if (selected) fill(s,x+3,y+14,20,8);
        else frame(s,x+3,y+14,20,8);
        if (focus==row*4+i) {
          frame(s,x,y+11,26,14);
          if (locked) frame(s,x+1,y+12,24,12);
        }
      }
    }
    for (unsigned i=0;i<2;++i) {
      const bool hot=focus==8+i;
      const int x=i ? 94 : 34;
      card(s,{x-29,88,58,23},hot,locked);
      centerAt(s,x,96,i ? "RESUME" : liquid ? "SPLASH" : "SCATTER",!hot || locked);
    }
    fill(s,43,117,4,4);
    fill(s,50,117,4,4);
    text(s,60,116,"BACK");
    crosshair(s,bound(aim.x,8,119),bound(aim.y,29,105),locked,6);
  }

 public:
  enum Result { Playing, Paused, Resume, Toss };
  unsigned amount(bool liquid) const { return presets[liquid].amount+1; }
  unsigned resistance(bool liquid) const { return presets[liquid].resistance; }
  void restoreTilt(keychain::Frame& f) const {
    f.gravityX=slopeX;
    f.gravityY=slopeY;
  }

  Result update(const keychain::Frame& f,keychain::Screen& s,bool liquid) {
    if (!active) {
      if (!f.singleTap) return Playing;
      active=true;
      locked=false;
      slopeX=f.gravityX;
      slopeY=f.gravityY;
      aim.follow(f,true);
    } else if (f.doubleTap) {
      active=false;
      return Resume;
    } else if (f.singleTap) {
      const unsigned hit=pick();
      locked=false;
      if (hit>=8) {
        active=false;
        return hit==8 ? Toss : Resume;
      }
      auto& m=presets[liquid];
      if (hit<4) m.amount=hit;
      else m.resistance=hit-4;
      f.play(keychain::Cue::Tick);
    } else if (f.redraw) {
      locked=false;
      aim.follow(f,true);
    } else if (f.pressed) locked=true;
    else if (locked || !aim.follow(f)) return Paused;
    draw(s,liquid);
    return Paused;
  }
};
