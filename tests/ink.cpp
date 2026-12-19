#include "Ink.h"
#include "Launcher.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <algorithm>
int main(int argc, char**) {
  for (int i=2;i<126;++i) for (int j=2;j<126;++j) {
    int x=i*256, y=j*256;
    bezel::keepInside(x,y,256,2);
    for (int a=x/256-2;a<=x/256+2;++a) for (int b=y/256-2;b<=y/256+2;++b) {
      const int dx=std::max(0,15-std::min(a,127-a));
      const int dy=std::max(0,15-std::min(b,127-b));
      assert(dx*dx+dy*dy<=225);
    }
  }
  Ink ink;
  keychain::Frame f{};
  keychain::Screen screen;
  if (argc>1) {
    // Tilt a continuous figure-eight, lift the pen, add an underline.
    f.deltaMs=40;
    for (int i=0; i<180; ++i) {
      float angle=i*6.2831853f/116;
      f.gravityX=i<116 ? .55f*std::cos(angle) : i<139 ? -.45f : .51f;
      f.gravityY=i<116 ? .71f*std::cos(angle*2) : i<139 ? .33f : 0;
      f.tapReleased=i==116 || i==139;
      ink.update(f,screen);
      fwrite(screen.pixels,1,sizeof screen.pixels,stdout);
    }
    return 0;
  }
  auto at = [&](int x) { return screen.pixels[8*128+x]&1; };
  f.redraw = true;
  ink.update(f, screen);
  assert(at(64));
  f = {};
  f.gravityX = 1;
  f.deltaMs = 64;
  ink.update(f,screen);
  assert(at(71) && at(65));
  f = {};
  f.tapReleased = true;
  ink.update(f,screen);
  f={}; f.singleTap=true;
  ink.update(f,screen);
  assert(!at(71));
  f = {};
  f.gravityX = 1;
  f.deltaMs = 64;
  ink.update(f,screen);
  assert(!at(75) && at(65));
  f = {};
  f.tapReleased=true; ink.update(f,screen);
  f.doubleTap = true;
  ink.update(f,screen);
  assert(!at(65));
  f = {};
  f.redraw = true;
  screen.clear();
  ink.update(f,screen);
  assert(at(76) && !at(78));
  Ink first, second;
  Launcher::App apps[] = {{first,"FIRST","DRAW"},{second,"SECOND","DRAW"},{ink,"INK","PEN"}};
  Launcher launcher(apps);
  launcher.begin();
  f = {};
  f.gravityX=f.gravityY=-.3f;
  f.longPress = true;
  launcher.update(f,screen);
  f = {};
  f.accelZ=1;
  f.nowMs=500;
  launcher.update(f,screen);
  f.nowMs+=330;
  launcher.update(f,screen);
  f.gravityX=f.gravityY=-.3f;
  f.deltaMs=150;
  launcher.update(f,screen);
  f.singleTap = true;
  launcher.update(f,screen);  // Upper-left tile opens Apps.
  f.singleTap = false;
  f.deltaMs=150;
  f.gravityX=-.16f;
  f.gravityY=.35f;
  launcher.update(f,screen);
  f.singleTap=true;
  launcher.update(f,screen);
  assert(!strcmp(launcher.name(),"Center"));
  f={};
  f.accelZ=1;
  f.nowMs=1330;
  launcher.update(f,screen);
  f.nowMs+=330;
  launcher.update(f,screen);
  assert(!strcmp(launcher.name(),"INK"));
  puts("Ink passed: 3rd app registration, drawing, pen, clear and redraw");
}
