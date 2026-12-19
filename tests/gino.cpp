// Exercise the complete route with tilt and button edges. The driver
// reads locations to line up jumps but never writes the hero's position.
#include "Gino.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

static keychain::Cue lastCue;
struct GinoDriver {
  using View=Gino::View;
  using Cue=keychain::Cue;
  Gino game;
  keychain::Screen screen;
  keychain::Frame f{};
  bool preview=false;
  uint32_t released=0;
  bool pending=false;

  void capture(int frames=1) const {
    if(preview) while(frames-->0) fwrite(screen.pixels,1,sizeof screen.pixels,stdout);
  }
  void tick(float gx=0,bool tap=false,unsigned ms=40) {
    f.nowMs+=ms;
    f.deltaMs=ms;
    f.gravityX=gx;
    f.singleTap=pending && f.nowMs-released>320;
    if(f.singleTap) pending=false;
    f.released=f.tapReleased=tap;
    f.doubleTap=pending && tap;
    if(tap) {
      pending=!pending;
      released=f.nowMs;
    }
    screen.dirty=false;
    game.update(f,screen);
    for(int y=0;y<15;++y) for(int x=0;x<bezel::inset(y);++x)
      for(int u:{x,127-x})for(int v:{y,127-y})
        assert(!(screen.pixels[v/8*128+u]&(1u<<(v%8))));
  }
  void resume() {
    auto saved=screen;
    screen.clear();
    f.redraw=true;
    tick(0,false,0);
    f.redraw=false;
    assert(screen.dirty && !memcmp(saved.pixels,screen.pixels,sizeof screen.pixels));
  }
  void start() {
    f.audio=[](Cue c){lastCue=c;};
    game.begin();
    tick();
    assert(screen.dirty && game.view==View::Title);
    resume();
    capture(30);
    tick(0,true);
    assert(lastCue==Cue::Go && game.hearts==3 && game.sparks==1 && game.view==View::Play);
    resume();
  }
  void practice() {
    start();
    for(int i=0;i<12;++i)tick();
    const int y=game.y;
    tick(.4f,true);
    assert(game.vy<0 && game.y<y && lastCue==Cue::Bounce); // immediate jump
    for(int i=0;i<3;++i)tick(.4f);
    tick(.4f,true);
    assert(!game.sparks && game.blast && lastCue==Cue::Scatter);
    int highest=game.y;
    while(game.ground<0) {
      tick(.4f);
      if(game.y<highest)highest=game.y;
    }
    assert(game.y==y && (y-highest)/game.unit==28);
    const int x=game.x;
    for(int i=0;i<12;++i)tick(-.42f);
    assert(game.x<x && game.facing==-1);
    // A pit costs one heart and restarts at the last ledge. No score farming.
    int falls=0;
    for(int i=0;i<2400 && game.view==View::Play;++i) {
      const int lives=game.hearts;
      tick(.4f,false,8);
      if(game.hearts<lives) {
        assert(lastCue==Cue::Fall);
        ++falls;
        if(game.hearts)assert(game.fallen);
      }
    }
    assert(falls==3 && game.view==View::Lost && !game.hearts);
    assert(game.points==10 && game.takeScore().value==10);
    assert(!game.takeScore().value);
    tick(0,true);
    assert(game.hearts==3 && game.stage==0 && !game.points);
  }
  void combat() {
    start();
    // Wait at the first lip, then jump after stepping into air.
    while(game.ground==0)tick(.4f);
    assert(!game.fallen && game.grace);
    tick(.4f,true);
    assert(game.vy<0);
    while(game.ground<0)tick(.4f);
    assert(game.ground==1);
    // The second jump takes us onto the patrolled island. Use a Spark
    // and verify the beetle disappears before we land.
    while(game.x/game.unit<game.right(1)-8)tick(.4f);
    assert(game.sparks==2 && game.present(2));
    tick(.4f,true);
    for(int i=0;i<5;++i)tick(.4f);
    tick(.4f,true);
    while(game.ground<0)tick(.4f);
    assert(game.ground==2 && !game.present(2) && game.sparks==1);
    assert(game.points>=45 && game.hearts==3 && game.camera>0);
  }
  void journey() {
    start();
    int next=0,second=-1;
    for(int frame=0;frame<3000 && game.view!=View::Won;++frame) {
      assert(game.view!=View::Lost);
      if(game.view==View::Clear) {
        assert(!game.takeScore().value && game.stage==next);
        ++next;
        if(next==1)capture(18);
        for(int j=0;j<10;++j)tick();
        tick(0,true);
        assert(game.stage==next && game.view==View::Play);
        continue;
      }
      const int island=game.ground;
      bool jump=island>=0 && island<game.end && game.x/game.unit>=game.right(island)-7;
      if(jump && game.foe(island+1) && game.sparks)second=frame+7;
      tick(.365f,jump || frame==second);
      if(game.time<270 || (next==0 && (game.time<600 || game.x/game.unit>=411)))capture();
      if(game.time%76==0)resume();
    }
    assert(next==4 && game.view==View::Won && game.points>=750);
    assert(game.takeScore().value==unsigned(game.points));
    resume();
    assert(!game.takeScore().value);
    capture(25);
    tick(0,true);
    assert(game.stage==0 && !game.points && game.hearts==3 && game.view==View::Play);
  }
};
static_assert(sizeof(Gino)<4096);
int main(int argc,char** argv) {
  GinoDriver driver;
  driver.preview=argc==2 && !strcmp(argv[1],"--frames");
  driver.journey();
  GinoDriver{}.practice();
  GinoDriver{}.combat();
  if(!driver.preview) puts("Gino passed: five gates, jumps, sparks, tilt, combat, hearts, retry and scores");
}
