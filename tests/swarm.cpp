// Simulate endless runs with tilt and taps. Exercise milestones, storage and combat.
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

  void start(int room=0) {
    f.audio=[](Cue cue){ lastCue=cue; };
    game.begin();
    tick(0,0,false,0);
    assert(s.dirty && game.view==View::Title);
    if(!room)capture(25);
    tick(0,0,false,0);
    assert(!s.dirty);
    resume();
    for(int i=0;i<room;++i) {
      tick(0,.26f);
      tick();
    }
    assert(game.room==room);
    if(room)capture(22);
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
    const int item=game.options[target],was=game.loot[item];
    const auto then=game.age;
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

  void doubleTap() {
    tick(0,0,true);
    f.doubleTap=true;
    tick(0,0,true);
    f.doubleTap=false;
  }
  void confirm() {
    tick(0,0,true);
    f.singleTap=true;
    tick(0,0,false,330);
    f.singleTap=false;
  }
  void journey(int room) {
    start(room);
    int guardians=0;
    bool shown=false;
    const unsigned goal=room==0?60:120;
    for(int i=0;game.age<(goal+4)*50 && i<5000;++i) {
      if(game.view==View::Lost) break;
      if(game.view==View::Choose) {
        pick(!shown && room==0);
        shown=true;
        continue;
      }
      assert(game.view==View::Field && game.room==room && !game.takeScore().value);
      bool closeBoss=false;
      int close=0;
      for(const auto& enemy:game.foes) if(enemy.hp) {
        if(enemy.boss()) {
          guardians|=1<<(enemy.kind-Swarm::Stag);
          if(enemy.pos.within(36)) closeBoss=true;
        }
        if(enemy.pos.within(36))++close;
      }
      const bool pulse=!game.charge && (close>=3 || closeBoss);
      tick(.20f*std::cos(.05f*i),.20f*std::sin(.05f*i),pulse);
      if(game.view==View::Field) {
        if(room==0 && (game.age<=90 || (game.age>=1250 && game.age<1330)))capture();
        if(game.age>=Swarm::wave && game.age<Swarm::wave+80)capture();
        if(!room && game.banner && game.age<goal*50+65)capture();
      }
    }
    assert(game.age>goal*50 && game.hp && game.room==room);
    assert((room==0 ? guardians==3 : guardians==7) && game.kills>80);
    assert(game.unlocked==(room==0?1:2) && !game.unsaved);
    if(game.view==View::Choose) pick(false);
    doubleTap();
    assert(game.view==View::Paused && game.soundtrack()==keychain::Song::Silent);
    resume();
    const auto then=game.age;
    confirm();
    assert(game.view==View::Field && game.age==then);
    doubleTap();
    assert(game.view==View::Paused);
    doubleTap();
    assert(game.view==View::Lost && game.points>0);
    assert(game.takeScore().value==unsigned(game.points));
    resume();
    assert(!game.takeScore().value);
    tick(0,0,true);
    assert(game.view==View::Title && game.room==room);
    tick(0,0,true);
    assert(game.view==View::Field && !game.points && !game.kills && game.room==room);
    for(int rank:game.loot)assert(!rank);
  }

  void combat() {
    start();
    game.add(Swarm::Nest,{54*64,0});
    game.hit(game.foes[Swarm::bossSlots],4);
    auto* mobs=game.foes+Swarm::bossSlots;
    assert(mobs[0].kind==Swarm::Sprout && mobs[1].kind==Swarm::Sprout);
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
    assert(!mobs[0].hp && !mobs[1].hp && !mobs[2].hp && mobs[3].hp);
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

  void progression() {
    f.audio=[](Cue cue){ lastCue=cue; };
    const auto prior=fakeNvs::writes;
    fakeNvs::flash.clear();
    fakeNvs::flash["swarm1"]={45,23,65}; // Preserve identically named score table.
    game.begin();
    tick();
    tick(0,.25f);
    assert(game.room==1);
    tick(0,0,true);
    assert(game.view==View::Title && lastCue==Cue::Bump);
    tick(0,-.25f);
    tick(0,0,true);
    assert(game.view==View::Field && game.room==0);
    // Failed write keeps the new arena usable immediately in RAM. Retrying
    // when leaving the run must not create a second score or lower a record.
    fakeNvs::failWrite=true;
    game.age=Swarm::goal[0]-2;
    tick(0,0,false,20);
    assert(!game.unlocked);
    tick(0,0,false,20);
    assert(game.unlocked==1 && game.unsaved && game.view==View::Field);
    assert(fakeNvs::writes==prior && !fakeNvs::flash.count("progress/swarm1"));
    game.hp=0;
    tick();
    tick(0,0,true);
    assert(game.view==View::SaveError && game.unlocked==1);
    doubleTap();
    assert(game.view==View::Title && game.unlocked==1);
    tick(0,.3f);
    tick(0,0,true);
    assert(game.room==1 && game.view==View::Field);
    game.hp=0;
    tick();
    tick(0,0,true);
    assert(game.view==View::SaveError && game.unsaved);
    fakeNvs::failWrite=false;
    confirm();
    assert(game.view==View::Title && !game.unsaved && fakeNvs::writes==prior+1);
    assert(fakeNvs::flash.at("progress/swarm1")[0]==1);
    game.begin();
    assert(game.unlocked==1);
    fakeNvs::failOpen=true;
    game.begin();
    assert(game.view==View::SaveError && !game.unlocked);
    fakeNvs::failOpen=false;
    fakeNvs::failRead=true;
    confirm();
    assert(game.view==View::SaveError);
    doubleTap();
    tick(0,0,true);
    assert(game.view==View::Field);
    fakeNvs::failRead=false;
    fakeNvs::flash["progress/swarm1"]={2};
    game.age=Swarm::goal[0]-1;
    tick();
    assert(game.unlocked==2 && !game.unsaved && fakeNvs::writes==prior+1);
    // The launcher handles deletion. The callback also resets the active run.
    fakeNvs::flash.erase("progress/swarm1");
    game.resetProgress();
    tick();
    assert(game.room==0 && !game.unlocked && game.view==View::Title);
    assert(!game.takeScore().value && fakeNvs::writes==prior+1);
    assert((fakeNvs::flash.at("swarm1")==std::vector<uint8_t>{45,23,65}));
  }

  void longRun() {
    start();
    // Overlapping bosses share three slots without despawning the first.
    for(int i=0;i<4;++i) {
      game.nextBoss=1;
      tick(0,0,false,20);
      assert(game.threat==i+1);
      for(int k=0;k<=i && k<Swarm::bossSlots;++k)
        assert(game.foes[k].hp && game.foes[k].kind==Swarm::Stag+k);
    }
    for(int i=0;i<Swarm::bossSlots;++i) game.hit(game.foes[i],1000);
    assert(game.view==View::Field && game.kills==Swarm::bossSlots);
    // Stress the time counters, bounded stat fields and score formatting.
    game.stage();
    game.age=UINT32_MAX-1;
    game.nextBoss=1;
    game.threat=20;
    game.kills=game.points=Swarm::scoreLimit-1;
    game.level=999;
    game.xp=0;
    f.nowMs=UINT32_MAX-1;
    tick();
    assert(game.age>UINT32_MAX && game.foes[0].hp && game.threat==20);
    game.foes[0].age=UINT32_MAX;
    tick();
    assert(game.foes[0].age==1);
    game.hit(game.foes[0],10000);
    game.award(1000);
    assert(game.kills==Swarm::scoreLimit && game.points==Swarm::scoreLimit);
    game.xp=game.cost();
    tick();
    assert(game.level==999 && game.view==View::Choose);
    tick(0,0,true);
    game.hp=0;
    tick();
    assert(game.view==View::Lost && game.takeScore().value==Swarm::scoreLimit);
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
    tick(0,-.35f,false,100);
    tick(0,-.35f,true);
    assert(game.hp==game.hearts());
  }
};

static_assert(sizeof(Swarm)<24*1024);
int main(int argc,char** argv) {
  for(int room=0;room<3;++room) {
    SwarmDriver driver;
    driver.preview=argc==2 && !strcmp(argv[1],"--frames");
    driver.journey(room);
  }
  assert(fakeNvs::writes==2);
  SwarmDriver{}.combat();
  SwarmDriver{}.longRun();
  SwarmDriver{}.progression();
  SwarmDriver{}.relics();
  if(argc==1) puts("Swarm passed: endless stages, overlapping bosses, persistence, retry, reset and long runs");
}
