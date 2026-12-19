#include "Dogfight.h"
#include <cassert>
#include <initializer_list>

static keychain::Cue heard;
#include <cmath>
#include <cstdio>

struct DogfightDriver {
  using View=Dogfight::View;
  using Vec=Dogfight::Vec;
  using Basis=Dogfight::Basis;
  using Cue=keychain::Cue;
  Dogfight game;
  keychain::Frame f{};
  keychain::Screen s;
  bool preview=false;

  void tick(float x=0,float y=0,bool tap=false,unsigned ms=40) {
    f.deltaMs=ms;
    f.nowMs+=ms;
    f.gravityX=x; f.gravityY=y;
    f.released=f.tapReleased=tap;
    s.dirty=false;
    game.update(f,s);
    for(int u=0;u<15;++u) for(int v=0;v<15;++v) {
      if((15-u)*(15-u)+(15-v)*(15-v)<=225) continue;
      for(int i:{u,127-u}) for(int j:{v,127-v})
        assert(!(s.pixels[j/8*128+i]&(1<<(j%8))));
    }
  }

  void capture(int n=1) {
    if(preview) while(n--) fwrite(s.pixels,1,sizeof s.pixels,stdout);
  }
  void resume() {
    auto before=s;
    s.clear();
    f.redraw=true;
    tick(0,0,false,0);
    f.redraw=false;
    assert(s.dirty && !memcmp(s.pixels,before.pixels,sizeof s.pixels));
  }

  void start() {
    f.audio=[](Cue c){ heard=c; };
    game.begin();
    tick();
    assert(game.view==View::Title && s.dirty);
    capture(22);
    resume();
    tick();
    assert(!s.dirty);
    tick(0,0,true);
    assert(game.view==View::Fly && game.hull==3 && game.foes[0].life && heard==Cue::Go);
    resume();
  }

  // Pilot the same bank and pitch controls available to a real player.
  void play() {
    start();
    int reload=0;
    for(int i=0;i<500 && game.view==View::Fly;++i) {
      const Basis b(game.yaw,0,0);
      float best=-10,steer=0,climb=-game.pitch*2;
      for(auto& a:game.foes) if(a.life) {
        const float d=sqrtf(a.pos.lengthSquared());
        const auto v=b.local(a.pos+a.velocity*(d/186));
        const float score=v.z/d-d/600;
        if (score<=best) continue;
        best=score;
        const float turn=atan2f(v.x,v.z);
        steer=Dogfight::wrap(turn-game.bank*.15f)*1.8f;
        const float target=atan2f(v.y,sqrtf(v.x*v.x+v.z*v.z));
        climb=(target-game.pitch)*1.6f;
      }
      bool shoot=best>.45f && fabsf(steer)<.135f && fabsf(climb)<.105f && !reload && i>10;
      tick(steer,-climb,shoot);
      if(shoot) reload=8;
      if(reload) --reload;
      if(i%97==0)resume();
      if(i<360) capture();
      assert(game.altitude>=12 && game.altitude<=94);
    }
    assert(game.kills>10 && game.squadron()==4 && !game.takeScore().value);
    // An unattended plane remains in flight and enemies can shoot it down.
    for(int i=0;i<2000 && game.view==View::Fly;++i) tick();
    assert(game.view==View::Result && !game.hull && heard==Cue::Fall);
    assert(game.takeScore().value==uint32_t(game.kills)*100);
    resume();
    tick();
    assert(!game.takeScore().value);
    tick(0,0,true);
    assert(game.view==View::Fly && game.hull==3 && !game.kills);
  }

  void controls() {
    start();
    tick(0,0,true,20);
    assert(heard==Cue::Shoot && game.rounds[0].life && game.rounds[0].velocity.z>180);
    tick(0,0,false,160);
    assert(game.rounds[2].life && !game.rounds[3].life);
    // The barrel is fixed to the heading. Already-fired rounds stay straight.
    tick(.31f,-.35f,false,160);
    assert(game.north>0 && game.yaw>0 && game.pitch>0 && game.altitude>42);
    assert(game.rounds[0].velocity.x==0 && game.rounds[0].velocity.y==0);
    tick(0,0,true,20);
    assert(game.rounds[3].velocity.x>0 && game.rounds[3].velocity.y>0);
    for(int i=0;i<20;++i)tick(-.32f,.34f);
    assert(game.yaw<0 && game.pitch<0 && game.altitude<42);
    for(int i=0;i<1800;++i) {
      if(game.view==View::Result) tick(0,0,true);
      tick(.38f,i%320<160 ? .39f : -.36f,i%19==0,57);
      assert(game.altitude>=12 && game.altitude<=94 && fabsf(game.yaw)<=3.142f);
    }
    assert(Dogfight::crosses({3,0,0},{9,0,0},1));
    assert(!Dogfight::crosses({3,2,0},{9,0,0},1));
  }

  bool lit(int x,int y) const {
    return s.pixels[x+128*(y/8)]&(1u<<(y%8));
  }

  void instruments() {
    start();
    // Check both caret orientations and the lack of a level-flight caret.
    auto& a=game.foes[0];
    for(int dy : {-12,0,12}) {
      a.pos={80.f,float(dy),0};
      const auto pip=Dogfight::contact(a.pos);
      s.clear(); game.radar(s);
      assert(pip.x>106 && pip.y==21 && lit(pip.x,pip.y));
      assert(lit(pip.x,pip.y-4)==(dy>0));
      assert(lit(pip.x,pip.y+4)==(dy<0));
    }
    // The rear contact requires a turn even when directly astern.
    for(int sign : {-1,1}) {
      s.clear();
      Dogfight::pointer(s,{100.f*sign,0,-35});
      assert(lit(64+55*sign,60) && !lit(64-55*sign,60));
      s.clear();
      Dogfight::pointer(s,{0,50.f*sign,35});
      assert(lit(64,sign<0 ? 117 : 19));
    }
  }
};
static_assert(sizeof(Dogfight)<12*1024);
int main(int argc,char** argv) {
  DogfightDriver pilot;
  pilot.preview=argc==2 && !strcmp(argv[1],"--frames");
  pilot.play();
  DogfightDriver{}.controls();
  DogfightDriver{}.instruments();
  if(!pilot.preview)puts("Dogfight passed: 3D pursuit, burst fire, damage, scores, restart, bearings and radar");
}
