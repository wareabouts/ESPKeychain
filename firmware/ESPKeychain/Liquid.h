#pragma once
#include "Keychain.h"

// Position-based liquid. Each moving parcel pushes against its neighbours.
// The display shows a smooth surface where their density fields overlap.
class Liquid {
  static constexpr int count = 192;
  static constexpr int unit = 64;  // 1/64 pixel positions and speeds per step
  static constexpr int stepMs = 12;
  static constexpr int margin = 5*unit/2, limit = 128*unit-margin;
  struct Parcel {
    int16_t x,y,vx,vy,oldX,oldY;
    uint16_t density;
    uint8_t next;
  };
  Parcel water[count];
  // Eight-pixel bins with an empty border to simplify neighbour visits.
  uint8_t head[18*18];
  // Sample every other pixel. Padding accepts the entire density kernel
  // even for particles right up against a wall.
  static constexpr int stride = 72;
  uint8_t field[stride*stride];
  int debt = 0, silence = 0;
  bool moving = false;
  int lastX = 0, lastY = 0, still = 0;

  static int clip(int x) { return x<margin ? margin : x>limit ? limit : x; }
  static int symmetric(int x) { return (x+512-(x<0)) >> 10; }

  // A first pass measures local density with a radial kernel. The second
  // pass shares the pressure between each pair, conserving their centre.
  // 340 is the target contribution of neighbours in an eight-pixel radius.
  enum Pass { Measure, Push };
  template<Pass pass> static void relax(Parcel& a, Parcel& b) {
    int x=a.x-b.x, y=a.y-b.y;
    if (!x && !y) x=unit;
    const int r2=(x*x+y*y)>>10;  // squared half-pixel distance
    if (r2>=256) return;
    const int w=256-r2;
    if (pass==Measure) {
      const int density=(w*w)>>8;
      a.density+=density; b.density+=density;
      return;
    }
    // Small negative pressure keeps airborne drops together. A stiffer
    // response at short range prevents clumping during a wall impact.
    const int pressure=a.density+b.density-2*340;
    const int limited=pressure < -48 ? -48 : pressure>760 ? 760 : pressure;
    const int weight=((limited*w)>>10) + (r2<76 ? (76-r2)*3 : 0);
    x=symmetric(x*weight);
    y=symmetric(y*weight);
    a.x+=x; b.x-=x;
    a.y+=y; b.y-=y;
  }

  template<Pass pass> void neighbours() {
    memset(head,0,sizeof head);
    for (int n=0;n<count;++n) {
      Parcel& a=water[n];
      const int bin=(1+a.y/(8*unit))*18+1+a.x/(8*unit);
      // Insert after testing, so each pair acts exactly once per pass.
      for (int row=bin-18;row<=bin+18;row+=18)
        for (int j=row-1;j<=row+1;++j)
          for (int k=head[j];k;k=water[k-1].next) relax<pass>(a,water[k-1]);
      a.next=head[bin];
      head[bin]=n+1;
    }
  }

  static int speed(int v) { return v < -260 ? -260 : v > 260 ? 260 : v; }
  static int force(float g) {
    return g<-.035f ? -1+int(g*6) : g>.035f ? 1+int(g*6) : 0;
  }

  void step(const keychain::Frame& f, int ax, int ay) {
    int impacts=0;
    for (auto& p:water) {
      p.density=0;
      p.oldX=p.x;
      p.oldY=p.y;
      // Keep inertia through a change of tilt, including a full inversion.
      const int vx=(p.vx*63)/64+ax, vy=(p.vy*63)/64+ay;
      p.x=clip(p.x+vx);
      p.y=clip(p.y+vy);
      if ((p.x!=p.oldX+vx && vx*vx>96*96) ||
          (p.y!=p.oldY+vy && vy*vy>96*96)) ++impacts;
    }
    neighbours<Measure>();
    neighbours<Push>();
    int energy=0;
    for (auto& p:water) {
      p.x=clip(p.x);
      p.y=clip(p.y);
      p.vx=speed(p.x-p.oldX);
      p.vy=speed(p.y-p.oldY);
      energy+=p.vx*p.vx+p.vy*p.vy;
    }
    // Stop tiny pressure corrections from shivering the resting surface.
    still=energy<count*4*4 ? still+1 : 0;
    if (silence>0) silence-=stepMs;
    if (impacts>=3 && silence<=0) {
      f.play(keychain::Cue::Splash);
      silence=270;
    } else if (!moving && energy>count*32*32 && silence<=0) {
      f.play(keychain::Cue::Slosh);
      silence=125;
    }
    if (energy>count*32*32) moving=true;
    if (energy<count*12*12) moving=false;
  }

  // Fan a narrow jet up from the middle of the current pool.
  void splash(int ax,int ay) {
    if (!ax && !ay) ay=1;
    int x=0,y=0;
    for (const auto& p:water) { x+=p.x; y+=p.y; }
    x/=count; y/=count;
    const int mx=(ax<0 ? -ax : ax), my=(ay<0 ? -ay : ay);
    const int norm=mx>my ? mx+my*3/8 : my+mx*3/8;
    for (auto& p:water) {
      const int side=((p.x-x)*ay-(p.y-y)*ax)/norm;
      const int lift=390-(side<0 ? -side : side)/3;
      if (lift<=0) continue;
      p.vx=speed(p.vx/3+(-ax*lift+ay*side/24)/norm);
      p.vy=speed(p.vy/3+(-ay*lift-ax*side/24)/norm);
    }
  }

  const uint8_t* sample(int x,int y) const { return field+(y+3)*stride+x+3; }

  void draw(keychain::Screen& screen) {
    memset(field,0,sizeof field);
    for (const auto& p:water) {
      const int x=p.x/(2*unit), y=p.y/(2*unit);
      const int fx=(p.x%128)/8, fy=(p.y%128)/8;
      for (int dy=-2;dy<=3;++dy) {
        uint8_t* row=field+(y+dy+3)*stride+x+3;
        const int v=dy*16-fy;
        const int span=2048-v*v;
        for (int dx=-2;dx<=3;++dx) {
          const int u=dx*16-fx, d=span-u*u;
          if (d>0 && row[dx]<224) row[dx]+=(d*d)>>17;
        }
      }
    }
    // Bilinear surface with a bright lip and a quiet, dithered interior.
    // Pixels deep inside the pool stay unchanged during circulation.
    screen.clear();
    for (int y=0;y<64;++y) {
      auto* dst=screen.pixels+(y/4)*128;
      const int shift=2*(y%4);
      for (int x=0;x<64;++x) {
        const auto* q=sample(x,y);
        const int a=q[0], b=q[1], c=q[stride], d=q[stride+1];
        if (!(a|b|c|d)) continue;
        const int left=(a>=8) | ((a+c>=16 && a+c<46)<<1);
        const int right=(a+b>=16 && a+b<46) | ((a+b+c+d>=32)<<1);
        dst[2*x]|=left<<shift;
        dst[2*x+1]|=right<<shift;
      }
    }
  }

 public:
  template<typename Grain>
  void melt(const Grain (&grains)[1024]) {
    for (int i=0;i<count;++i) {
      const auto& p=grains[i*1024/count];
      water[i]={int16_t(clip(p.x/2)),int16_t(clip(p.y/2)),0,0,0,0,0,0};
    }
    moving=false;
    debt=still=0;
    silence=240;
  }

  // Freeze the most densely filled 1,024 cells of the last visible frame.
  template<typename Grain>
  void freeze(Grain (&grains)[1024], bool (&filled)[4096]) const {
    uint16_t histogram[256]={};
    for (int y=0;y<64;++y)
      for (int x=0;x<64;++x) ++histogram[*sample(x,y)];
    int cut=255, left=1024, n=0;
    while (cut>0 && left>histogram[cut]) left-=histogram[cut--];
    auto add=[&](int x,int y) {
      if (n==1024 || unsigned(x)>=64 || unsigned(y)>=64 || filled[y*64+x]) return;
      filled[y*64+x]=true;
      grains[n++]={uint16_t(x*256+128),uint16_t(y*256+128),0,0};
    };
    memset(filled,0,sizeof filled);
    for (int y=0;y<64;++y)
      for (int x=0;x<64;++x) {
        const int density=*sample(x,y);
        if (density>cut || (density && density==cut && left-- > 0)) add(x,y);
      }
    // A mid-crash pool can briefly occupy fewer than 1,024 cells. Grow
    // from its current boundary until every grain has a distinct home.
    for (int i=0;n<1024 && i<n;++i) {
      const int x=grains[i].x/256, y=grains[i].y/256;
      add(x-1,y); add(x+1,y); add(x,y-1); add(x,y+1);
    }
  }

  void update(const keychain::Frame& f,keychain::Screen& screen) {
    int ax=force(f.gravityX), ay=force(f.gravityY);
    // A unit of force alone cannot overcome integer drag.
    if (ax*ax+ay*ay<4) { ax*=2; ay*=2; }
    if (ax!=lastX || ay!=lastY || f.singleTap) still=0;
    lastX=ax;
    lastY=ay;
    if (still>=16) {
      if (f.redraw) draw(screen);
      return;
    }
    debt+=f.deltaMs<96 ? int(f.deltaMs) : 96;
    if (f.singleTap) {
      splash(ax,ay);
      f.play(keychain::Cue::Splash);
      silence=220;
    }
    if (debt<stepMs && !f.doubleTap && !f.redraw) return;
    while (debt>=stepMs) {
      step(f,ax,ay);
      debt-=stepMs;
      if (still>=16) { debt=0; break; }
    }
    draw(screen);
  }
};
