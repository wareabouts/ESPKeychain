#pragma once
#include "Aim.h"
#include <stdio.h>

// SWARM. The lantern keeper travels through a scrolling field. Coordinates
// are relative to the keeper, in 1/64 pixels. One physics step takes 20 ms.
class Swarm final : public keychain::Game {
  friend struct SwarmDriver;
  using Frame=keychain::Frame;
  using Screen=keychain::Screen;
  using Cue=keychain::Cue;
  static constexpr int unit=64, wave=1800, pool=48;
  enum class View { Title, Field, Choose, Clear, Lost, Won };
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
  static constexpr int bossHP[]={60,140,240};
  struct Vec {
    int x,y;
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    int squared() const { return x*x+y*y; }
    bool within(int px) const { return squared()<=px*px*unit*unit; }
    Vec withSpeed(int speed) const {
      // Octagonal approximation to length, keeping all hot loops integer.
      const int a=x<0?-x:x, b=y<0?-y:y;
      const int len=a>b ? a+b*3/8 : b+a*3/8;
      return len ? Vec{x*speed/len,y*speed/len} : Vec{};
    }
  };
  struct Enemy {
    Vec pos, velocity;
    int hp, age, flash, stun;
    Kind kind;
    bool boss() const { return kind>=Stag; }
    int size() const { return boss()?8:kind==Shell || kind==Nest?5:kind==Sprout?2:3; }
  } foes[pool];
  struct Missile { Vec pos,velocity; int life,damage,last,pierce; } darts[32],seeds[28];
  struct Gem { Vec pos; int value; } gems[56];
  struct Dust { Vec pos,speed; int life; } debris[32];
  uint32_t randomState=1;
  View view=View::Title;
  int room,age,level,xp,hp,hurt,charge,pulse,shots,zap,arc,spawn,regain;
  int kills,points,debt,slot,gem,loot[itemCount],options[3];
  Vec trail,bolt;
  bool refresh=true,locked=false,waitForUp=false;
  menu::Aim aim;

  int roll(unsigned n) {
    randomState=randomState*1664525u+1013904223u;
    return int((randomState>>16)*n>>16);
  }
  static int limit(int n,int lo,int hi) { return n<lo?lo:n>hi?hi:n; }
  static int x(Vec p) { return 64+p.x/unit; }
  static int y(Vec p) { return 64+p.y/unit; }
  static Vec radial(int i,int radius) {
    static constexpr int q[]={0,25,49,71,90,106,118,126,128};
    auto sine=[](int t) {
      int a=t&15;
      return (t&16?-1:1)*q[a<=8?a:16-a];
    };
    return {sine(i+8)*radius/128,sine(i)*radius/128};
  }
  int hearts() const { return 5+loot[Heart]; }
  int cost() const { return level*3+1; }
  int cooldown() const { return 210-loot[Clock]*42; }
  Vec blade(int i) const { return radial(age/2+32*i/loot[Moon],unit*15); }

  void stage() {
    view=View::Field;
    for(auto& a:foes)a={};
    for(auto& a:gems)a={};
    for(auto& a:debris)a={};
    for(auto& a:darts)a={};
    for(auto& a:seeds)a={};
    slot=gem=age=hurt=charge=pulse=shots=zap=arc=spawn=regain=debt=0;
    trail={};
    hp=limit(hp+2,1,hearts());
  }

  // Slot zero belongs to the boss. The rest of the pool is recycled
  // without allowing hidden enemies to consume the entire spawn budget.
  void add(Kind type,Vec pos) {
    static constexpr int life[]={1,2,6,3,4,4,1};
    for (int i=1;i<pool;++i) if (!foes[i].hp) {
      foes[i]={pos,{},life[type]+(room==2 && type!=Sprout),roll(40),0,0,type};
      return;
    }
  }

  void arrive() {
    if (age==wave) {
      foes[0]={{0,-40*unit},{},bossHP[room],0,0,0,Kind(Stag+room)};
      return;
    }
    if (spawn) { --spawn; return; }
    static constexpr Kind waves[][8]={
      {Mite,Mite,Wing,Mite,Shell,Mite,Wing,Archer},
      {Wing,Lancer,Mite,Archer,Shell,Wing,Lancer,Mite},
      {Nest,Mite,Wing,Shell,Lancer,Nest,Archer,Wing}
    };
    const bool rush=age%450<95;
    const int face=roll(32);
    const int pack=rush?3:1;
    for (int k=0;k<pack;++k) {
      const int types=age<350?4:8;
      add(rush?Mite:waves[room][roll(types)],radial(face+k*2,(65+roll(12))*unit));
    }
    spawn=age>wave?31:limit(23-room*4-age/136,7,24);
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
    ++kills;
    const int worth=a.boss()?50:a.kind==Shell || a.kind==Nest?3:a.kind==Mite || a.kind==Sprout?1:2;
    // Reward a fast guardian kill. Infinite waves during boss fights
    // still give experience, but cannot be farmed for leaderboard points.
    if (age<wave || a.boss()) points+=worth*10;
    spray(a.pos);
    if (a.boss()) return;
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
    int speed=(speeds[a.kind]+room*3)*(10-loot[Frost])/10;
    Vec velocity=Vec{}-a.pos.withSpeed(speed);
    if(a.stun) {
      --a.stun;
      velocity=a.velocity;
    } else {
      switch (a.kind) {
        case Wing: {
          const int side=(a.age/21+id)%2?1:-1;
          velocity=velocity+Vec{side*velocity.y,-side*velocity.x};
          break;
        }
        case Archer:
          if (a.pos.within(39)) velocity={};
          if (a.age%118==0 && a.pos.within(52)) spit(a.pos,Vec{}-a.pos.withSpeed(47));
          break;
        case Lancer: case Wraith: {
          const int phase=a.age%(a.boss()?103:134);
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
    xp-=cost();
    ++level;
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
    } else hp=hearts();
    view=View::Field;
    locked=false;
    debt=0;
  }

  void step(Vec move,const Frame& f) {
    ++age;
    if (hurt)--hurt;
    if (pulse)--pulse;
    if (charge)--charge;
    if (loot[Bloom] && ++regain>=750-160*loot[Bloom]) {
      regain=0;
      if (hp<hearts()) ++hp;
    }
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
    arrive();
    fire();
    missiles(move,f);
    for(int i=0;i<pool;++i) if(foes[i].hp)hunt(foes[i],i,f);
    if (!hp || (age>=wave && !foes[0].hp)) {
      if (hp) points+=500+hp*50+limit(750-(age-wave),0,750);
      if (!hp || room==2) {
        view=hp?View::Won:View::Lost;
        reportScore(points);
      } else view=View::Clear;
      f.play(hp?Cue::Finish:Cue::Fall);
    } else if (xp>=cost()) {
      choose();
      waitForUp=f.held;
      f.play(Cue::Merge);
    } else if (age==wave) f.play(Cue::Go);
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

  void hud(Screen& s) const {
    char buf[24];
    memset(s.pixels,0,128);
    memset(s.pixels+128*15,0,128);
    pixel::fill(s,0,8,128,7,false);
    pixel::fill(s,0,113,128,7,false);
    sprite(s,12,7,11);
    for(int i=0;i<hearts();++i) {
      pixel::fill(s,19+i*5,5,4,5);
      if(i>=hp)pixel::fill(s,20+i*5,6,2,3,false);
    }
    if (age<wave) snprintf(buf,sizeof buf,"%02dS",(wave-age+49)/50);
    else strcpy(buf,"BOSS");
    pixel::text(s,62,4,buf);
    sprite(s,93,7,12);
    if(charge) bar(s,99,5,21,cooldown()-charge,cooldown());
    else pixel::fill(s,99,5,21,5);
    if (foes[0].hp) {
      pixel::text(s,9,117,bosses[room]);
      bar(s,49,118,70,foes[0].hp,bossHP[room]);
    } else {
      snprintf(buf,sizeof buf,"LV%d",level);
      pixel::text(s,9,117,buf);
      bar(s,35,118,37,limit(xp,0,cost()),cost());
      snprintf(buf,sizeof buf,"%d",points);
      pixel::text(s,120-6*strlen(buf),117,buf);
    }
    if(age<60) {
      snprintf(buf,sizeof buf,"%d/3 %s",room+1,places[room]);
      pixel::fill(s,32,17,64,11);
      pixel::center(s,19,buf,1,false);
    }
  }

  void field(Screen& s) const {
    // Stable ground marks give a sense of direction even between waves.
    for(int i=0;i<19;++i) {
      int u=(71*i+128-trail.x/unit)&127;
      int v=(23*i+9*i*i+128-trail.y/unit)&127;
      s.plot(u,v);
      if(i%3==0) {
        if(room==0) {
          s.plot(u-1,v-1); s.plot(u,v-2); s.plot(u+1,v-1); s.plot(u+2,v-2);
        } else if(room==1) {
          pixel::fill(s,u+2,v,4,1); s.plot(u+5,v-1); s.plot(u+6,v-2);
        } else {
          s.plot(u+1,v-1); s.plot(u+4,v); s.plot(u+5,v+1);
          s.plot(u+4,v+3); s.plot(u,v+3);
        }
      }
    }
    for(const auto& g:gems) if(g.value) {
      int u=x(g.pos),v=y(g.pos);
      s.plot(u-1,v); s.plot(u+1,v); s.plot(u,v-1); s.plot(u,v+1);
      if(g.value>1) { s.plot(u,v-2); s.plot(u,v+2); }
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
      else strcpy(buf,"TONIC");
      if(chosen) pixel::text(s,10,y+10,">",1,false);
      pixel::text(s,23,y+5,buf,1,!chosen);
      pixel::text(s,23,y+17,k>=0?items[k].tip:"HEAL TO FULL",1,!chosen);
    }
    pixel::center(s,116,"TILT + TAP TO PICK");
  }

  static void button(Screen& s,const char* label) {
    pixel::fill(s,13,105,102,16);
    pixel::center(s,110,label,1,false);
  }

  void card(Screen& s) const {
    if(view==View::Title) {
      pixel::center(s,9,"SWARM",2);
      sprite(s,15,16,Mite,2); sprite(s,112,16,Mite,2);
      keeper(s,60,46,3);
      sprite(s,20,41,Wing); sprite(s,108,50,Wing);
      sprite(s,37,51,13); sprite(s,90,39,13);
      pixel::center(s,64,"TILT TO MOVE");
      pixel::center(s,76,"AUTO FIRE! TAP PULSE");
      pixel::center(s,88,"GEMS LEVEL YOU UP");
      button(s,"TAP TO START");
      return;
    }
    char buf[32];
    pixel::center(s,9,view==View::Clear?"CLEAR":view==View::Won?"VICTORY":"FALLEN",2);
    if(view==View::Lost) sprite(s,64,42,int(Stag)+room,3);
    else keeper(s,60,42,3);
    snprintf(buf,sizeof buf,"%s / LEVEL %d",places[room],level);
    pixel::center(s,60,buf);
    snprintf(buf,sizeof buf,"%d KILLS",kills);
    pixel::center(s,72,buf);
    snprintf(buf,sizeof buf,"%d PTS",points);
    pixel::center(s,85,buf,2);
    if(view==View::Clear) {
      snprintf(buf,sizeof buf,"TAP FOR %s",places[room+1]);
      button(s,buf);
    } else button(s,"TAP TO RETRY");
  }

public:
  const char* name() const override { return "SWARM"; }
  keychain::Song soundtrack() const override {
    return view==View::Field ? keychain::Song::Starfield : keychain::Song::Silent;
  }
  void begin() override { view=View::Title; waitForUp=false; refresh=true; }
  void update(const Frame& f,Screen& s) override {
    bool draw=refresh || f.redraw;
    refresh=false;
    if(waitForUp) {
      if(!f.held) waitForUp=false;
    } else if(view==View::Field) {
      if(f.tapReleased && !charge) { discharge(f); draw=true; }
      debt+=f.deltaMs>160?160:f.deltaMs;
      if (debt>=20) {
        draw=true;
        Vec velocity={int(f.gravityX*160),int(f.gravityY*160)};
        int speed=54+loot[Boots]*10;
        if(velocity.squared()<49) velocity={};
        else if(velocity.squared()>speed*speed) velocity=velocity.withSpeed(speed);
        while(debt>=20 && view==View::Field) {
          debt-=20;
          step(velocity,f);
        }
      }
    } else if(view==View::Choose) {
      if(f.redraw) locked=false;
      if(f.pressed) locked=true;
      if(!locked && aim.follow(f)) draw=true;
      if(f.tapReleased) {
        equip();
        f.play(Cue::Tick);
        draw=true;
      }
    } else if(f.tapReleased) {
      if(view==View::Clear) ++room;
      else {
        room=xp=points=kills=0;
        level=1;
        memset(loot,0,sizeof loot);
        hp=hearts();
        randomState^=f.nowMs;
      }
      stage();
      f.play(Cue::Go);
      draw=true;
    }
    if(!draw) return;
    s.clear();
    if(view==View::Field) field(s);
    else if(view==View::Choose) choices(s);
    else card(s);
  }
};
