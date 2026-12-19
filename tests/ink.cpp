#include "Ink.h"
#include "Launcher.h"
#include <cassert>
#include <cstdio>
#include <cmath>
int main(int argc, char**) {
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
      f.singleTap=i==116 || i==139;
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
  f.singleTap = true;
  ink.update(f,screen);
  assert(!at(71));
  f = {};
  f.gravityX = 1;
  f.deltaMs = 64;
  ink.update(f,screen);
  assert(!at(75) && at(65));
  f = {};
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
  f.nowMs=500;
  launcher.update(f,screen);
  f.nowMs+=330;
  launcher.update(f,screen);
  assert(!strcmp(launcher.name(),"INK"));
  puts("Ink passed: 3rd app registration, drawing, pen, clear and redraw");
}
