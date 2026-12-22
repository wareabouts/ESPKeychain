#pragma once
#include "Aim.h"
#include <nvs.h>
#include <stdio.h>

// SWARM. The lantern keeper travels through a scrolling field. Coordinates
// are relative to the keeper, in 1/64 pixels. One physics step takes 20 ms.
// Start at update() for the controls, then follow one step() through
// spawning, automatic fire and enemy steering. field() draws the result.
// Only time spent in the field counts toward the next boss or unlock.
class Swarm final : public keychain::Game {
  friend struct SwarmDriver;
  using Frame=keychain::Frame;
  using Screen=keychain::Screen;
  using Cue=keychain::Cue;
  // At 50 steps per second, 30 * 50 is a 30-second boss interval.
  // The fixed arrays below put an upper bound on memory use even when
  // a player survives for hours.
  static constexpr int unit=64, pool=48, bossSlots=3, wave=30*50;
  static constexpr int goal[]={60*50,120*50}; // Ticks to unlock the next arena.
  static constexpr int scoreLimit=999999999;
  enum class View { Title, Field, Choose, Paused, Lost, SaveError };
  enum Kind { Mite, Wing, Shell, Archer, Lancer, Nest, Sprout, Stag, Wraith, Queen };
  enum Item { Flint, Volley, Wind, Needle, Moon, Storm, Frost, Coil,
              Magnet, Heart, Boots, Thorns, Bloom, Clock, itemCount };
  struct Relic { const char* name; const char* tip; int limit; };
  static constexpr Relic items[]={
    {"FLINT", "+1 SHOT DAMAGE", 3}, {"VOLLEY", "+1 AUTO SHOT", 2},
    {"WIND", "FASTER SHOTS", 3}, {"NEEDLE", "PIERCE +1 FOE", 2},
    {"MOON", "ORBITING BLADE", 3}, {"STORM", "LIGHTNING BOLT", 3},
    {"FROST", "SLOW ALL FOES", 2}, {"COIL", "BIGGER PULSE", 2},
    {"MAGNET", "DRAW MORE GEMS", 3}, {"HEART", "+1 HP AND HEAL", 3},
    {"BOOTS", "MOVE FASTER", 2}, {"THORNS", "HIT BACK HARD", 2},
    {"BLOOM", "REGAIN HP", 2}, {"CLOCK", "CHARGE FASTER", 3}
  };
  static_assert(sizeof items/sizeof *items==itemCount);
  static constexpr const char* places[]={"GROVE","RUINS","HIVE"};
  static constexpr const char* bosses[]={"STAG","WRAITH","QUEEN"};
  struct Vec {
    int x,y;
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    int squared() const { return x*x+y*y; }
    // For a circular hit test, compare two squared lengths in the same
    // units. Multiplying by unit twice converts pixels squared to the
    // smaller units used by x and y. No square root is needed.
    bool within(int px) const { return squared()<=px*px*unit*unit; }
    Vec withSpeed(int speed) const {
      // Octagonal approximation to length, keeping all hot loops integer.
      const int a=x<0?-x:x, b=y<0?-y:y;
      const int len=a>b ? a+b*3/8 : b+a*3/8;
      // Scale both components by the same factor to keep the direction.
      // An enemy at the origin has no direction, so leave it still.
      return len ? Vec{x*speed/len,y*speed/len} : Vec{};
    }
  };
  struct Enemy {
    Vec pos, velocity;
    int hp;
    uint32_t age;
    int flash, stun;
    Kind kind;
    bool boss() const { return kind>=Stag; }
    int size() const { return boss()?8:kind==Shell || kind==Nest?5:kind==Sprout?2:3; }
  } foes[pool];
  struct Missile { Vec pos,velocity; int life,damage,last,pierce; } darts[32],seeds[28];
  struct Gem { Vec pos; int value; } gems[56];
  struct Dust { Vec pos,speed; int life; } debris[32];
  uint32_t randomState=1;
  View view=View::Title;
  int room=0,level,xp,hp,hurt,charge,pulse,shots,zap,arc,spawn,regain;
  uint8_t unlocked=0;
  bool unsaved=false;
  int lean=0;
  uint32_t leanSince=0;
  uint64_t age;
  int threat,nextBoss,bossType,bossLife[bossSlots],banner;
  int kills,points,debt,slot,gem,loot[itemCount],options[3];
  Vec trail,bolt;
  bool refresh=true,locked=false,waitForUp=false,fieldTap=false;
  menu::Aim aim;

  int roll(unsigned n) {
    randomState=randomState*1664525u+1013904223u;
    return int((randomState>>16)*n>>16);
  }
  static int limit(int n,int lo,int hi) { return n<lo?lo:n>hi?hi:n; }
  // The keeper always draws at (64,64). A relative X of 128 means
  // two pixels to the right, which lands at display column 66.
  static int x(Vec p) { return 64+p.x/unit; }
  static int y(Vec p) { return 64+p.y/unit; }
  // Divide a circle into 32 directions. Reflect a quarter of a sine
  // wave to fill the rest, then offset X by eight steps for cosine.
  // Spawns, orbiting blades and particle sprays all use this helper.
  static Vec radial(int i,int radius) {
    static constexpr int q[]={0,25,49,71,90,106,118,126,128};
    auto sine=[](int t) {
      int a=t&15;
      return (t&16?-1:1)*q[a<=8?a:16-a];
    };
    return {sine(i+8)*radius/128,sine(i)*radius/128};
  }
  // Read before writing so a transient storage fault never replaces a
  // later unlock with a new player's first milestone. Keep RAM progress.
  bool syncProgress() {
    nvs_handle_t h;
    uint8_t found=0;
    auto err=nvs_open("progress",NVS_READONLY,&h);
    if(err==ESP_OK) {
      err=nvs_get_u8(h,"swarm1",&found);
      nvs_close(h);
    }
    if((err!=ESP_OK && err!=ESP_ERR_NVS_NOT_FOUND) || found>2) return false;
    if(found>=unlocked) {
      unlocked=found;
      return true;
    }
    if(nvs_open("progress",NVS_READWRITE,&h)!=ESP_OK) return false;
    const bool saved=nvs_set_u8(h,"swarm1",unlocked)==ESP_OK && nvs_commit(h)==ESP_OK;
    nvs_close(h);
    return saved;
  }

  void title() {
    view=unsaved ? View::SaveError : View::Title;
    lean=0;
    locked=waitForUp=false;
    refresh=true;
  }

  // A nudge changes rows. The player can relax to neutral before tapping.
  bool selectStage(const Frame& f) {
    const int dir=f.gravityY<-.17f ? -1 : f.gravityY>.17f ? 1 : 0;
    if(f.gravityY>-.1f && f.gravityY<.1f) lean=0;
    if(!dir || (dir==lean && f.nowMs-leanSince<480)) return false;
    lean=dir;
    leanSince=f.nowMs;
    const int selected=limit(room+dir,0,2);
    if(selected==room) return false;
    room=selected;
    f.play(Cue::Tick);
    return true;
  }

  int hearts() const { return 5+loot[Heart]; }
  int cost() const { return limit(level*3+1,4,112); }
  void award(int bonus) { points=limit(points+bonus,0,scoreLimit); }
  int cooldown() const { return 210-loot[Clock]*42; }
  Vec blade(int i) const { return radial(int(age/2%32)+32*i/loot[Moon],unit*15); }

  void stage() {
    view=View::Field;
    for(auto& a:foes)a={};
    for(auto& a:gems)a={};
    for(auto& a:debris)a={};
    for(auto& a:darts)a={};
    for(auto& a:seeds)a={};
    slot=gem=age=hurt=charge=pulse=shots=zap=arc=spawn=regain=debt=threat=0;
    nextBoss=wave;
    fieldTap=false;
    bossType=room;
    banner=0;
    trail={};
    hp=limit(hp+2,1,hearts());
  }

  // Reserve three slots for overlapping bosses. The rest are recycled
  // without allowing hidden enemies to consume the entire spawn budget.
  void add(Kind type,Vec pos) {
    static constexpr int life[]={1,2,6,3,4,4,1};
    for (int i=bossSlots;i<pool;++i) if (!foes[i].hp) {
      const int extra=type==Sprout ? 0 : (room==2 && threat>0) + threat/2;
      foes[i]={pos,{},life[type]+extra,uint32_t(roll(40)),0,0,type};
      return;
    }
  }

  // Cycle through all three bosses in each arena. If every boss slot is
  // still occupied, keep the current bosses alive and the pressure rising.
  void arrive(const Frame& f) {
    if (--nextBoss==0) {
      nextBoss=wave;
      if(threat<20) ++threat;
      for(int i=0;i<bossSlots;++i) if(!foes[i].hp) {
        bossLife[i]=65+room*20+(threat-1)*45;
        foes[i]={radial(roll(32),42*unit),{},bossLife[i],0,0,0,Kind(Stag+bossType)};
        bossType=(bossType+1)%3;
        break;
      }
      f.play(Cue::Go);
    }
    if (spawn) { --spawn; return; }
    static constexpr Kind waves[][8]={
      {Mite,Mite,Wing,Mite,Wing,Wing,Shell,Archer},
      {Wing,Lancer,Mite,Archer,Shell,Wing,Lancer,Mite},
      {Mite,Mite,Wing,Wing,Lancer,Nest,Archer,Shell}
    };
    // Each nine-second cycle starts with 95 ticks of grouped spawns.
    // During ordinary spawns, widen the choice of enemy types as the
    // run progresses by sampling more entries in the current arena's row.
    const bool rush=age%450<95;
    const int face=roll(32);
    const int pack=rush ? 3+threat/5 : 1;
    for (int k=0;k<pack;++k) {
      const int types=age<450 ? 4 : age<700 ? 6 : 8;
      add(rush?Mite:waves[room][roll(types)],radial(face+k*2,(65+roll(12))*unit));
    }
    // Short breathers after the boss arrives, then rebuild the crowd.
    const int ramp=age>=165*12 ? 12 : int(age/165);
    spawn=limit(24-room*2-ramp-threat,5,24);
    if(threat && nextBoss>wave-180) spawn+=7;
  }

  void spray(Vec pos) {
    for(int i=0;i<6;++i) {
      debris[slot]={pos,radial(roll(32),22+roll(65)),7+roll(6)};
      slot=(slot+1)%32;
    }
  }

  void hit(Enemy& a,int power) {
    if (!a.hp) return;
    a.flash=4;
    if (a.hp>power) { a.hp-=power; return; }
    a.hp=0;
    if(kills<scoreLimit) ++kills;
    // Score rewards the kill immediately. Ordinary enemies drop the
    // experience as a gem, so collecting an upgrade takes movement too.
    // A boss grants experience directly and can restore health.
    const int worth=a.boss()?50:a.kind==Shell || a.kind==Nest?3:a.kind==Mite || a.kind==Sprout?1:2;
    award(worth*10);
    spray(a.pos);
    if (a.boss()) {
      xp+=12;
      if(hp>0) hp=limit(hp+2,1,hearts());
      return;
    }
    // Cache the location before add() reuses a dead enemy's slot.
    const Vec p=a.pos;
    gems[gem]={p,worth};
    gem=(gem+1)%56;
    if (a.kind==Nest) {
      add(Sprout,p+Vec{256,0});
      add(Sprout,p-Vec{256,0});
    }
  }

  void wound(const Frame& f) {
    if (hurt || !hp) return;
    --hp;
    hurt=54;
    f.play(Cue::Bump);
    for(auto& a:foes) if(a.hp && a.pos.within(15+loot[Thorns]*7)) {
      if (!a.boss()) {
        a.stun=11;
        a.velocity=a.pos.withSpeed(118);
      }
      if (loot[Thorns]) hit(a,4*loot[Thorns]);
    }
  }

  void discharge(const Frame& f) {
    if (charge) return;
    pulse=13;
    charge=cooldown();
    f.play(Cue::Scatter);
    const int reach=36+12*loot[Coil];
    // The pulse clears every hostile shot right away. Only enemies
    // inside its reach take damage. The expanding ring in field() is
    // visual feedback for this single hit.
    for(auto& seed:seeds) seed.life=0;
    for(auto& a:foes) if(a.hp && a.pos.within(reach+a.size())) {
      if (!a.boss()) { a.stun=11; a.velocity=a.pos.withSpeed(138); }
      hit(a,4+3*loot[Coil]);
    }
  }

  void spit(Vec pos,Vec speed) {
    for(auto& m:seeds) if(!m.life) {
      m={pos,speed,168,0,0,0};
      return;
    }
  }

  void hunt(Enemy& a,int id,const Frame& f) {
    ++a.age;
    if(a.flash)--a.flash;
    if(!a.boss() && !a.pos.within(95)) {
      a.pos=radial(roll(32),72*unit);
      a.stun=0;
    }
    static constexpr int speeds[]={16,25,11,15,14,12,29,19,21,16};
    int speed=(speeds[a.kind]+room*3+threat*2)*(10-loot[Frost])/10;
    // A foe's position points from the keeper to the foe. Reverse
    // that direction to chase, then let each kind modify the pursuit.
    Vec velocity=Vec{}-a.pos.withSpeed(speed);
    if(a.stun) {
      --a.stun;
      velocity=a.velocity;
    } else {
      switch (a.kind) {
        case Wing: {
          const int side=(a.age/21+id)%2?1:-1;
          // Swapping components and negating one turns a vector 90 degrees.
          // Adding that sideways motion on alternating sides gives a zigzag.
          velocity=velocity+Vec{side*velocity.y,-side*velocity.x};
          break;
        }
        case Archer:
          if (a.pos.within(39)) velocity={};
          if (a.age%118==0 && a.pos.within(52)) spit(a.pos,Vec{}-a.pos.withSpeed(47));
          break;
        case Lancer: case Wraith: {
          const int phase=a.age%(a.boss()?103:134);
          // Pause to signal the dash, then commit to the direction on
          // tick 62. Holding that velocity lets the player dodge sideways.
          if (phase==62) a.velocity=Vec{}-a.pos.withSpeed(a.boss()?124:102);
          if (phase>=48 && phase<62) velocity={};
          if (phase>=62 && phase<81) velocity=a.velocity;
          break;
        }
        case Queen: case Stag:
          if (a.pos.within(33)) velocity={velocity.y,-velocity.x};
          if (a.age%94==0)
            for (int i=0;i<32;i+=4) spit(a.pos,radial(i+a.age/32,38));
          if (a.kind==Queen && a.age%125==0)
            for (int i=0;i<32;i+=8) add(Wing,a.pos+radial(i,9*unit));
          break;
        default: break;
      }
    }
    a.pos=a.pos+velocity;
    if(a.boss() && !a.pos.within(48)) a.pos=a.pos.withSpeed(48*unit);
    // Separate nearby bodies so a cluster reads as a crowd.
    // Only visit lower indices so each pair is checked once. Nudge
    // the current foe a quarter pixel away. If both centers coincide,
    // choose a direction explicitly or they would stay stuck together.
    for (int j=0;j<id;++j) if(foes[j].hp) {
      const Vec d=a.pos-foes[j].pos;
      if (d.within(a.size()+foes[j].size()))
        a.pos=a.pos+(d.squared()?d.withSpeed(16):Vec{16,0});
    }
    for(int k=0;k<loot[Moon];++k)
      if(!a.flash && (a.pos-blade(k)).within(3+a.size())) hit(a,2);
    if (a.hp && a.pos.within(4+a.size())) wound(f);
  }

  void fire() {
    if (shots) --shots;
    if (zap) --zap;
    if (arc) --arc;
    if (shots && (!loot[Storm] || zap)) return;
    // Both weapons can share one nearest-enemy search when ready.
    // Squared distance preserves the ordering and sets a 72-pixel range.
    int first=-1, best=72*72*unit*unit;
    for(int j=0;j<pool;++j) if(foes[j].hp) {
      const int range=foes[j].pos.squared();
      if (range<best) { best=range; first=j; }
    }
    if (first<0) return;
    if (!shots) {
      shots=15-2*loot[Wind];
      // Additional darts sweep a narrow fan either side of centre.
      const Vec v=foes[first].pos.withSpeed(154);
      int left=loot[Volley]+1;
      for(auto& m:darts) if(!m.life) {
        --left;
        const int side=left==2?-1:left;
        m={{},v+Vec{-side*v.y/4,side*v.x/4},36,2+loot[Flint],-1,loot[Needle]};
        if (!left) break;
      }
    }
    if (!zap && loot[Storm]) {
      zap=68-10*loot[Storm];
      arc=6;
      bolt=foes[first].pos;
      hit(foes[first],4+loot[Storm]);
    }
  }

  void missiles(Vec move,const Frame& f) {
    for(auto& m:darts) if(m.life) {
      --m.life;
      m.pos=m.pos+m.velocity-move;
      for(int i=0;i<pool;++i) {
        auto& a=foes[i];
        // A piercing dart may spend several ticks inside the same
        // body. Remember its last hit so it can travel through that
        // enemy before spending another hit on the next one.
        if (a.hp && m.last!=i && (a.pos-m.pos).within(a.size()+2)) {
          hit(a,m.damage);
          m.last=i;
          if (!m.pierce) { m.life=0; break; }
          --m.pierce;
        }
      }
    }
    for(auto& m:seeds) if(m.life) {
      --m.life;
      m.pos=m.pos+m.velocity-move;
      if(m.pos.within(6)) { m.life=0; wound(f); }
    }
  }

  void choose() {
    view=View::Choose;
    fieldTap=false;
    // Pay the current level's price before raising it. Any extra
    // experience carries over toward the following upgrade.
    xp-=cost();
    if(level<999) ++level;
    locked=false;
    aim={};
    // Always offer a weapon and a utility when both pools have stock.
    for(int i=0;i<3;++i) {
      const int start=i==0 ? 0 : i==1 ? 6 : 0;
      const int count=i==0 ? 6 : itemCount-start;
      const int seed=start+roll(count);
      options[i]=-1;
      for(int j=0;j<count+itemCount;++j) {
        const int k=j<count ? start+(seed-start+j)%count : j-count;
        if (loot[k]>=items[k].limit || (i && options[0]==k) || (i==2 && options[1]==k)) continue;
        options[i]=k;
        break;
      }
    }
  }

  void equip() {
    const int item=options[aim.y<49?0:aim.y<80?1:2];
    if(item>=0) {
      ++loot[item];
      if(item==Heart) hp=limit(hp+3,1,hearts());
      if(item==Clock) charge=limit(charge,0,cooldown());
    } else {
      // Spent upgrade pools still offer three different single-use rewards.
      if(aim.y<49) hp=hearts();
      else if(aim.y<80) {
        charge=0;
        for(auto& seed:seeds) seed.life=0;
        for(auto& a:foes) if(a.hp) hit(a,10);
      } else award(1000);
    }
    view=View::Field;
    locked=false;
    debt=0;
  }

  void step(Vec move,const Frame& f) {
    ++age;
    if(banner) --banner;
    if (hurt)--hurt;
    if (pulse)--pulse;
    if (charge)--charge;
    if (loot[Bloom] && ++regain>=750-160*loot[Bloom]) {
      regain=0;
      if (hp<hearts()) ++hp;
    }
    // Keep the player at the origin by subtracting movement from
    // everything else. Move right one pixel and a stationary gem slides
    // left one pixel. Only the repeating floor needs a wrapped offset.
    trail.x=(trail.x+move.x+128*unit)%(128*unit);
    trail.y=(trail.y+move.y+128*unit)%(128*unit);
    for(auto& a:foes)if(a.hp)a.pos=a.pos-move;
    for(auto& g:gems) if(g.value) {
      g.pos=g.pos-move;
      if(!g.pos.within(115))g.value=0;
      else if(g.pos.within(7)) { xp+=g.value; g.value=0; }
      else if(g.pos.within(17+loot[Magnet]*9)) g.pos=g.pos-g.pos.withSpeed(158);
    }
    for(auto& d:debris)if(d.life) {
      d.pos=d.pos+d.speed-move;
      --d.life;
    }
    // Order matters. Darts can kill a foe before hunt() tests contact
    // with the keeper. Check for defeat before offering a level-up.
    arrive(f);
    fire();
    missiles(move,f);
    for(int i=0;i<pool;++i) if(foes[i].hp)hunt(foes[i],i,f);
    if(!hp) return finish(f);
    if(unlocked==room && room<2 && age>=uint32_t(goal[room])) {
      ++unlocked;
      unsaved=!syncProgress();
      banner=110;
      f.play(Cue::Finish);
    }
    if (xp>=cost()) {
      choose();
      waitForUp=f.held;
      f.play(Cue::Merge);
    }
  }

  void finish(const Frame& f) {
    view=View::Lost;
    reportScore(points);
    f.play(hp ? Cue::Finish : Cue::Fall);
    waitForUp=f.held;
  }

  // Seven rows per glyph. The three guardians render at double size.
  static void sprite(Screen& s,int cx,int cy,int which,int scale=1,bool lit=false) {
    static constexpr uint8_t glyph[][7]={
      {34,20,62,107,62,85,34},    // Mite
      {65,99,119,107,62,20,8},    // Wing
      {28,62,127,65,107,62,20},   // Shell
      {8,28,62,34,42,34,119},     // Archer
      {8,28,54,99,54,28,8},       // Lancer
      {28,34,93,85,93,34,28},     // Nest
      {0,0,28,20,28,0,0},         // Sprout
      {65,99,54,62,42,62,20},     // Stag
      {28,62,127,73,127,62,85},   // Wraith
      {73,127,62,107,62,107,20},  // Queen
      {6,12,30,127,85,62,54},     // Keeper
      {54,127,127,127,62,28,8},   // Heart
      {6,12,24,62,12,24,48},      // Lightning
      {8,20,34,73,34,20,8}        // Gem
    };
    // Each row packs seven pixels into one byte. Start with bit 6
    // on the left. A row of 34 (0100010 in binary) lights two pixels.
    // At scale 2, each lit pixel becomes a 2 by 2 block.
    for(int i=0;i<7;++i) for(int j=0;j<7;++j)
      if(glyph[which][j]&(64>>i))
        pixel::fill(s,cx+i*scale-scale*7/2,cy+j*scale-scale*7/2,scale,scale);
    if(lit)pixel::fill(s,cx-2*scale,cy-2*scale,5*scale,5*scale);
  }

  static void keeper(Screen& s,int cx,int cy,int scale,bool blink=false) {
    sprite(s,cx,cy,10,scale,blink);
    int staff=cx+5*scale;
    pixel::fill(s,staff,cy-scale,scale,5*scale);
    pixel::fill(s,staff,cy-3*scale,scale,scale);
    pixel::fill(s,staff-scale,cy-2*scale,scale,scale);
    pixel::fill(s,staff+scale,cy-2*scale,scale,scale);
  }

  static void bar(Screen& s,int left,int top,int w,int part,int total) {
    pixel::fill(s,left,top,w,5);
    pixel::fill(s,left+1,top+1,w-2,3,false);
    pixel::fill(s,left+2,top+2,(w-4)*part/total,1);
  }

  void clockText(char* buf,size_t capacity) const {
    const unsigned seconds=age>=9999u*3600*50 ? 9999u*3600 : unsigned(age/50);
    if(seconds<6000) snprintf(buf,capacity,"%02u:%02u",seconds/60,seconds%60);
    else if(seconds<360000) snprintf(buf,capacity,"%02uH%02u",seconds/3600,seconds/60%60);
    else snprintf(buf,capacity,"%uH",seconds/3600);
  }

  void hud(Screen& s) const {
    char buf[24];
    memset(s.pixels,0,128);
    memset(s.pixels+128*15,0,128);
    pixel::fill(s,0,8,128,7,false);
    pixel::fill(s,0,113,128,7,false);
    sprite(s,12,7,11);
    for(int i=0;i<hearts();++i) {
      pixel::fill(s,18+i*4,5,3,5);
      if(i>=hp)pixel::fill(s,19+i*4,6,1,3,false);
    }
    clockText(buf,sizeof buf);
    pixel::text(s,54,4,buf);
    sprite(s,93,7,12);
    if(charge) bar(s,99,5,21,cooldown()-charge,cooldown());
    else pixel::fill(s,99,5,21,5);
    int boss=-1,total=0;
    for(int i=0;i<bossSlots;++i) if(foes[i].hp) {
      if(boss<0) boss=i;
      ++total;
    }
    if (boss>=0) {
      pixel::text(s,9,117,bosses[foes[boss].kind-Stag]);
      if (total>1) {
        snprintf(buf,sizeof buf,"+%d",total-1);
        pixel::text(s,47,117,buf);
      }
      bar(s,62,118,57,foes[boss].hp,bossLife[boss]);
    } else {
      snprintf(buf,sizeof buf,"LV%d",level);
      pixel::text(s,9,117,buf);
      bar(s,41,118,33,limit(xp,0,cost()),cost());
      if(points>9999999) snprintf(buf,sizeof buf,"%dK",points/1000);
      else snprintf(buf,sizeof buf,"%d",points);
      pixel::text(s,120-6*int(strlen(buf)),117,buf);
    }
    if(age<110 || banner) {
      if(banner) snprintf(buf,sizeof buf,"%s %s",places[unlocked],unsaved?"UNSAVED":"UNLOCKED");
      else snprintf(buf,sizeof buf,"%s",age<50 ? places[room] : "TAP FOR PULSE");
      const int w=6*int(strlen(buf))+12;
      pixel::fill(s,64-w/2,17,w,11);
      pixel::center(s,19,buf,1,false);
    }
  }

  void field(Screen& s) const {
    // A handful of pinpoints show movement. Leave a clear dark margin
    // around each five-pixel diamond so loot stands out from the floor.
    for(int i=0;i<6;++i)
      s.plot((71*i+128-trail.x/unit)&127,(23*i+9*i*i+128-trail.y/unit)&127);
    for(const auto& g:gems) if(g.value) {
      const int u=x(g.pos),v=y(g.pos);
      pixel::fill(s,u-2,v-2,5,5,false);
      for(int i=-2;i<=2;++i) {
        int d=2-(i<0?-i:i);
        s.plot(u+i,v-d);
        s.plot(u+i,v+d);
      }
      if(g.value>1) s.plot(u,v);
    }
    if(pulse) {
      const int radius=(14-pulse)*(36+12*loot[Coil])/13;
      for(int i=0;i<32;++i) {
        Vec p=radial(i,radius*unit);
        pixel::fill(s,x(p),y(p),2,2);
      }
    }
    for(const auto& d:debris) if(d.life) s.plot(x(d.pos),y(d.pos));
    for(const auto& a:foes) if(a.hp) {
      const int u=x(a.pos),v=y(a.pos);
      sprite(s,u,v,a.kind,a.boss()?2:1,a.flash>1);
      if(a.kind==Lancer || a.kind==Wraith) {
        int period=a.age%(a.boss()?103:134);
        if(period>=48 && period<62) pixel::text(s,u-2,v-a.size()-8,"!");
      }
    }
    for(const auto& m:darts) if(m.life) pixel::fill(s,x(m.pos),y(m.pos),2,2);
    for(const auto& m:seeds) if(m.life) {
      pixel::fill(s,x(m.pos)-1,y(m.pos)-1,3,3);
      pixel::dot(s,x(m.pos),y(m.pos),false);
    }
    if(arc) {
      for(int i=0;i<=64;++i)
        s.plot(64+bolt.x*i/4096+i%7/2-1,64+bolt.y*i/4096);
    }
    for(int k=0;k<loot[Moon];++k) {
      const Vec p=blade(k);
      sprite(s,x(p),y(p),13);
    }
    pixel::fill(s,60,60,9,9,false);
    keeper(s,64,64,1,hurt && hurt%8<4);
    if(hurt>43) {
      pixel::fill(s,0,15,128,2); pixel::fill(s,0,111,128,2);
      pixel::fill(s,0,15,2,98); pixel::fill(s,126,15,2,98);
    }
    hud(s);
  }

  void choices(Screen& s) const {
    char buf[24];
    snprintf(buf,sizeof buf,"LEVEL %d",level);
    pixel::center(s,6,buf);
    for(int i=0;i<3;++i) {
      const int y=18+31*i, k=options[i];
      const bool chosen=i==(aim.y<49?0:aim.y<80?1:2);
      pixel::fill(s,4,y,120,29);
      if(!chosen) pixel::fill(s,5,y+1,118,27,false);
      if(k>=0) snprintf(buf,sizeof buf,"%s +%d",items[k].name,loot[k]+1);
      else strcpy(buf,i==0 ? "TONIC" : i==1 ? "NOVA" : "TREASURE");
      if(chosen) pixel::text(s,10,y+10,">",1,false);
      pixel::text(s,23,y+5,buf,1,!chosen);
      const char* tip=k>=0?items[k].tip:i==0?"HEAL TO FULL":i==1?"BLAST ALL FOES":"+1000 POINTS";
      pixel::text(s,23,y+17,tip,1,!chosen);
    }
    pixel::text(s,10,116,"TILT + TAP TO PICK");
  }

  static void button(Screen& s,const char* label) {
    pixel::fill(s,13,105,102,16);
    pixel::center(s,110,label,1,false);
  }

  void stages(Screen& s) const {
    using namespace pixel;
    center(s,5,"SWARM",2);
    sprite(s,15,12,Mite,2);
    sprite(s,112,12,Mite,2);
    for(int i=0;i<3;++i) {
      const int y=24+24*i;
      const bool chosen=i==room,open=i<=unlocked;
      fill(s,5,y,118,21);
      if(!chosen) fill(s,6,y+1,116,19,false);
      const bool ink=!chosen;
      text(s,29,y+7,places[i],1,ink);
      if(chosen) text(s,10,y+7,">",1,false);
      // Centered castle towers, pine tree or honeycomb as arena insignia.
      for(int j=0;j<11;++j) {
        static constexpr uint16_t terrain[][11]={
          {32,112,248,112,248,508,248,508,1022,32,32},
          {1365,1365,2047,1022,1022,1022,910,910,910,910,2047},
          {112,136,136,886,1161,1161,886,136,136,112,0}
        };
        for(int k=0;k<11;++k) if(terrain[i][j]&(1<<k))
          dot(s,16+k,y+5+j,ink);
      }
      if(open) text(s,85,y+7,chosen?"START":"OPEN",1,ink);
      else {
        fill(s,78,y+8,7,6,ink);
        fill(s,79,y+5,5,4,ink);
        fill(s,80,y+6,3,2,!ink);
        text(s,90,y+7,i==1?"1:00":"2:00",1,ink);
      }
    }
    if(room>unlocked) {
      pixel::text(s,10,102,room==1?"SURVIVE 1:00":"SURVIVE 2:00");
      pixel::text(s,10,115,room==1?"IN GROVE":"IN RUINS");
    } else {
      pixel::text(s,10,102,"TILT UP OR DOWN");
      pixel::text(s,10,115,"TAP TO START");
    }
  }

  void card(Screen& s) const {
    if(view==View::Title) return stages(s);
    if(view==View::SaveError) {
      pixel::center(s,10,"PROGRESS",2);
      pixel::text(s,10,35,unlocked?"UNLOCK NOT SAVED":"STAGES NOT LOADED");
      pixel::text(s,10,54,"TAP TO RETRY");
      pixel::text(s,10,79,"OR DOUBLE TAP");
      pixel::text(s,10,92,"TO PLAY USING");
      pixel::text(s,10,105,"CURRENT UNLOCKS");
      return;
    }
    const bool paused=view==View::Paused;
    pixel::center(s,8,paused?"PAUSED":hp?"SURVIVED":"FALLEN",2);
    if(hp) keeper(s,60,39,3);
    else sprite(s,64,39,int(Stag)+room,3);
    char buf[32],time[16];
    clockText(time,sizeof time);
    snprintf(buf,sizeof buf,"%s  %s",places[room],time);
    pixel::center(s,56,buf);
    if(kills>9999999) snprintf(buf,sizeof buf,"LV%d  %dK KILLS",level,kills/1000);
    else snprintf(buf,sizeof buf,"LV%d  %d KILLS",level,kills);
    pixel::center(s,69,buf);
    snprintf(buf,sizeof buf,"%d PTS",points);
    pixel::center(s,82,buf,points>999999?1:2);
    if(paused) {
      pixel::text(s,10,103,"TAP TO RESUME");
      pixel::text(s,10,116,"2X TO END RUN");
    } else button(s,unsaved?"TAP TO RETRY SAVE":"TAP FOR STAGES");
  }

public:
  const char* name() const override { return "SWARM"; }
  keychain::Song soundtrack() const override {
    return view==View::Field ? keychain::Song::Starfield : keychain::Song::Silent;
  }
  void resetProgress() override {
    unlocked=room=0;
    unsaved=false;
    takeScore();
    title();
  }
  void begin() override {
    resetProgress();
    unsaved=!syncProgress();
    title();
  }
  void update(const Frame& f,Screen& s) override {
    bool draw=refresh || f.redraw;
    refresh=false;
    if(waitForUp) {
      if(!f.held) waitForUp=false;
    } else if(view==View::Title) {
      if(f.redraw) locked=false;
      if(f.pressed) locked=true;
      if(!locked && selectStage(f)) draw=true;
      if(f.tapReleased) {
        locked=false;
        if(room<=unlocked) {
          xp=points=kills=0;
          level=1;
          memset(loot,0,sizeof loot);
          hp=hearts();
          randomState^=f.nowMs;
          stage();
          f.play(Cue::Go);
        } else f.play(Cue::Bump);
        draw=true;
      }
    } else if(view==View::Field) {
      // A tap to start a stage or choose an upgrade isn't half a pause.
      if(f.doubleTap && fieldTap) {
        fieldTap=false;
        view=View::Paused;
        draw=true;
      } else {
        if(f.tapReleased) {
          fieldTap=!f.doubleTap;
          if(!charge) { discharge(f); draw=true; }
        }
        // Accumulate elapsed milliseconds and spend them in 20 ms
        // steps. Keep the remainder. Stop stepping as soon as a level-up
        // or defeat changes the view, then draw the new view once.
        debt+=f.deltaMs>160?160:f.deltaMs;
        if (debt>=20) {
          draw=true;
          Vec velocity={int(f.gravityX*160),int(f.gravityY*160)};
          int speed=54+loot[Boots]*10;
          // Ignore tiny tilts, then cap the length of the whole vector.
          // Capping each axis alone would let diagonal movement run faster.
          if(velocity.squared()<49) velocity={};
          else if(velocity.squared()>speed*speed) velocity=velocity.withSpeed(speed);
          while(debt>=20 && view==View::Field) {
            debt-=20;
            step(velocity,f);
          }
        }
      }
    } else if(view==View::Choose) {
      if(f.redraw) locked=false;
      // Lock the highlighted row on press so moving the device while
      // releasing the button cannot accidentally equip another item.
      if(f.pressed) locked=true;
      if(!locked && aim.follow(f)) draw=true;
      if(f.tapReleased) {
        equip();
        f.play(Cue::Tick);
        draw=true;
      }
    } else if(view==View::Paused) {
      if(f.doubleTap) { finish(f); draw=true; }
      else if(f.singleTap) { view=View::Field; draw=true; }
    } else if(view==View::SaveError) {
      if(f.doubleTap || f.singleTap) {
        if(f.singleTap) unsaved=!syncProgress();
        if(f.doubleTap || !unsaved) view=View::Title;
        else f.play(Cue::Bump);
        draw=true;
      }
    } else if(f.tapReleased) {
      if(unsaved) unsaved=!syncProgress();
      title();
      draw=true;
    }
    if(!draw) return;
    s.clear();
    if(view==View::Field) field(s);
    else if(view==View::Choose) choices(s);
    else card(s);
  }
};
