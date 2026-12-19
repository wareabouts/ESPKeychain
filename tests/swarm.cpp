// A full clear using only tilt and taps, plus focused combat checks.
#include "Swarm.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

static keychain::Cue lastCue;

struct SwarmDriver {
  using View=Swarm::View;
  using Cue=keychain::Cue;
  Swarm game{};
  keychain::Screen s;
  keychain::Frame f{};
  bool preview=false;

  void capture(int frames=1) const {
    if(preview) for(int i=0;i<frames;++i) fwrite(s.pixels,1,sizeof s.pixels,stdout);
  }

  void tick(float x=0,float y=0,bool tap=false,unsigned ms=40) {
    f.deltaMs=ms;
    f.nowMs+=ms;
    f.gravityX=x;
    f.gravityY=y;
    f.released=f.tapReleased=tap;
    s.dirty=false;
    game.update(f,s);
    // The case covers a 15 px radius at each corner.
    for(int u=0;u<15;++u) for(int v=0;v<15;++v) {
      if((15-u)*(15-u)+(15-v)*(15-v)<=225) continue;
      for(int i:{u,127-u}) for(int j:{v,127-v})
        assert(!(s.pixels[j/8*128+i]&(1<<(j%8))));
    }
  }

  void resume() {
    auto before=s;
    s.clear();
    f.redraw=true;
    tick(f.gravityX,f.gravityY,false,0);
    f.redraw=false;
    assert(s.dirty && !memcmp(s.pixels,before.pixels,sizeof s.pixels));
  }

  void start() {
    f.audio=[](Cue cue){ lastCue=cue; };
    game.begin();
    tick(0,0,false,0);
    assert(s.dirty && game.view==View::Title);
    capture(25);
    tick(0,0,false,0);
    assert(!s.dirty);
    resume();
    tick(0,0,true);
    assert(game.view==View::Field && game.hp==5 && game.level==1);
    assert(lastCue==Cue::Go && game.soundtrack()==keychain::Song::Starfield);
    resume();
  }

  // Pick one of the upgrades actually offered. Keep hitting harder and
  // gathering gems, switching to a heal if the keeper is in trouble.
  void pick(bool show) {
    assert(game.view==View::Choose);
    const int priority[]={8,6,5,5,9,7,3,4,6,game.hp<=2?9:4,1,2,9,5};
    static_assert(sizeof priority/sizeof *priority==Swarm::itemCount);
    int target=0;
    for(int i=0;i<3;++i) {
      int k=game.options[i];
      assert(k>=0 && k<Swarm::itemCount && game.loot[k]<Swarm::items[k].limit);
      if(priority[k]>priority[game.options[target]]) target=i;
      for(int j=0;j<i;++j) assert(k!=game.options[j]);
    }
    const int item=game.options[target],was=game.loot[item],then=game.age;
    if(show)capture(10);
    for(int i=0;i<3;++i) tick(0,(target-1)*.28f);
    resume();
    if(show)capture(24);
    // Press on the highlighted card. A jolt on release cannot move focus.
    f.pressed=f.held=true;
    tick(0,-.4f);
    f.pressed=f.held=false;
    tick(0,.4f,true);
    assert(game.view==View::Field && game.age==then && game.loot[item]==was+1);
    assert(lastCue==Cue::Tick);
  }

  void journey() {
    start();
    int guardians=0,stages=0;
    bool shown=false;
    for(int i=0;i<5000;++i) {
      if(game.view==View::Won) break;
      assert(game.view!=View::Lost);
      if(game.view==View::Clear) {
        resume();
        assert(game.room==stages && !game.takeScore().value && lastCue==Cue::Finish);
        if(!stages) capture(24);
        int oldLevel=game.level, hp=game.hp;
        tick(0,0,true);
        ++stages;
        assert(game.room==stages && game.hp>=hp && game.level==oldLevel && game.age==0);
        continue;
      }
      if(game.view==View::Choose) {
        pick(!shown);
        shown=true;
        continue;
      }
      if(game.foes[0].hp) {
        assert(game.foes[0].kind==Swarm::Stag+game.room && game.age>=Swarm::wave);
        guardians|=1<<game.room;
      }
      int close=0;
      for(const auto& enemy:game.foes) if(enemy.hp && enemy.pos.within(36))++close;
      bool pulse=!game.charge && (close>=3 || (game.foes[0].hp && game.foes[0].pos.within(36)));
      tick(.20f*std::cos(.05f*i),.20f*std::sin(.05f*i),pulse);
      if(game.view==View::Field) {
        if(game.room==0 && (game.age<=90 || (game.age>=1490 && game.age<1590)))capture();
        if(game.age>=Swarm::wave && game.age<Swarm::wave+80)capture();
      }
    }
    assert(game.view==View::Won && game.room==2 && stages==2 && guardians==7);
    assert(game.level>=10 && game.kills>300 && lastCue==Cue::Finish);
    assert(game.points>0 && game.takeScore().value==unsigned(game.points));
    resume();
    capture(30);
    assert(!game.takeScore().value);
    tick(0,0,true);
    assert(game.view==View::Field && !game.points && !game.kills && game.room==0);
    for(int rank:game.loot)assert(!rank);
  }

  void combat() {
    start();
    game.add(Swarm::Nest,{54*64,0});
    game.hit(game.foes[1],4);
    assert(game.foes[1].kind==Swarm::Sprout && game.foes[2].kind==Swarm::Sprout);
    game.add(Swarm::Mite,{12*64,0});
    game.spit({-13*64,0},{40,0});
    tick(0,0,true);
    assert(game.charge==game.cooldown()-2 && game.pulse && lastCue==Cue::Scatter);
    assert(game.kills==2 && !game.seeds[0].life);
    tick(0,0,true);
    assert(game.charge==game.cooldown()-4);
    game.stage();
    game.loot[Swarm::Needle]=2;
    for(int i=1;i<=4;++i)game.add(Swarm::Mite,{64*10*i,0});
    game.spawn=100;
    tick(0,0,false,280);
    assert(game.age==8);  // bounded catch-up, even after a long frame
    tick(0,0,false,140);
    assert(!game.foes[1].hp && !game.foes[2].hp && !game.foes[3].hp && game.foes[4].hp);
    game.stage();
    game.xp=game.cost();
    f.held=true;
    tick();
    assert(game.view==View::Choose);
    f.held=false;
    tick(0,0,true);
    assert(game.view==View::Choose);  // don't spend a tap started in combat
    pick(false);
    game.stage();
    game.hp=1;
    game.spit({0,0},{0,0});
    tick();
    assert(game.view==View::Lost && lastCue==Cue::Fall);
    assert(game.takeScore().value==unsigned(game.points) && game.points>0);
    resume();
    tick();
    assert(!game.takeScore().value);
  }

  void relics() {
    start();
    int seen=0;
    for(int i=0;i<100;++i) {
      game.xp=game.cost();
      game.choose();
      for(int k:game.options) {
        assert(k>=0 && k<Swarm::itemCount);
        seen|=1<<k;
      }
    }
    assert(seen==(1<<Swarm::itemCount)-1);
    for(int k=0;k<Swarm::itemCount;++k) game.loot[k]=Swarm::items[k].limit;
    game.xp=game.cost();
    game.choose();
    for(int k:game.options)assert(k==-1);
    game.hp=1;
    tick(0,0,true);
    assert(game.hp==game.hearts());
  }
};

static_assert(sizeof(Swarm)<24*1024);
int main(int argc,char** argv) {
  SwarmDriver driver;
  driver.preview=argc==2 && !strcmp(argv[1],"--frames");
  driver.journey();
  SwarmDriver{}.combat();
  SwarmDriver{}.relics();
}
