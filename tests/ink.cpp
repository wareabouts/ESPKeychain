#include "../examples/Ink.h"
#include "Launcher.h"
#include <cassert>
#include <cstdio>
int main() {
  Ink ink;
  keychain::Frame f{};
  keychain::Screen screen;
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
  f.longPress = true;
  launcher.update(f,screen);
  f = {};
  launcher.update(f,screen);
  f.tapReleased = true;
  launcher.update(f,screen);
  launcher.update(f,screen);
  f = {};
  f.longPress = true;
  launcher.update(f,screen);
  assert(!strcmp(launcher.name(),"INK"));
  puts("Ink passed: 3rd app registration, drawing, pen, clear and redraw");
}
