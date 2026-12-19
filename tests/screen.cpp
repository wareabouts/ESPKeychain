#include "ScreenShow.h"
#include <cassert>
#include <cstdio>

struct ScreenDriver {
  ScreenShow game;
  keychain::Screen panel;
  keychain::Frame f{};
  bool preview=false;

  void tick(uint32_t ms=60) {
    panel.dirty=false;
    f.nowMs+=ms;
    f.deltaMs=ms;
    game.update(f,panel);
    f.pressed=f.released=f.singleTap=f.doubleTap=f.redraw=false;
    int count=0;
    for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
      if (panel.pixels[(y/8)*128+x]&(1<<(y%8))) {
        assert(x>=bezel::inset(y) && x<128-bezel::inset(y));
        ++count;
      }
    }
    assert(count>60 && count<15500);
    if (preview && ms==60) fwrite(panel.pixels,1,sizeof panel.pixels,stdout);
  }
  void resume() {
    auto before=panel;
    panel.clear();
    f.redraw=true;
    tick(0);
    assert(panel.dirty && !memcmp(panel.pixels,before.pixels,sizeof panel.pixels));
  }
  void aimAt(int i) {
    f.gravityX=i%2 ? .24f : -.24f;
    f.gravityY=(i/2-1)*.26f;
    for (int j=0;j<4;++j) tick();
  }
  void run() {
    using Show=ScreenShow;
    f.audio=[](keychain::Cue){ assert(false); };
    game.begin();
    assert(game.soundtrack()==keychain::Song::Silent);
    aimAt(0);
    assert(game.mode==Show::Gallery);
    resume();
    f.pressed=true; tick();
    f.released=true; tick();
    aimAt(3);  // Move during the wait for the second click. Selection is held.
    tick();
    f.singleTap=true;
    for (int i=0;i<Show::Gallery;++i) {
      tick();
      assert(game.mode==i && panel.dirty);
      resume();
      auto first=panel;
      const int frames=preview ? 48 : 480;
      for (int j=1;j<frames;++j) tick();
      assert(memcmp(panel.pixels,first.pixels,sizeof panel.pixels));
      resume();
      f.singleTap=true;
    }
    tick();
    assert(game.mode==Show::Plasma);
    f.doubleTap=true; tick();
    assert(game.mode==Show::Gallery);
    aimAt(0);
    preview=false;
    for (int i=0;i<Show::Gallery;++i) {
      aimAt(i);
      f.singleTap=true; tick();
      assert(game.mode==i);
      tick(1); assert(!panel.dirty);
      tick(59); assert(panel.dirty);
      tick(0xffff0000u);
      resume();
      f.doubleTap=true; tick();
      assert(game.mode==Show::Gallery);
    }
  }
};

int main(int argc,char** argv) {
  ScreenDriver driver;
  driver.preview=argc==2 && !strcmp(argv[1],"--frames");
  driver.run();
  if (argc==1) printf("Screen: six animated effects, tilt selection, tap lock, cycling and resume passed (%zu B)\n",sizeof(ScreenShow));
}
