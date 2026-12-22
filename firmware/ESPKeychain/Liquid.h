#pragma once
#include "Keychain.h"

// Both materials use the same 2 px cells at the rounded case opening.
namespace flow {
inline int inset(int y) {
  static constexpr int edge[8]={8,4,3,2,1,1,1,1};
  const int row=y<32 ? y : 63-y;
  return row<8 ? edge[row] : 0;
}
inline void clear(bool (&filled)[4096]) {
  memset(filled,0,sizeof filled);
  // Mark the hidden cells as solid once, outside the hot grain loop.
  for (int y=0;y<64;++y)
    for (int x=0;x<inset(y);++x)
      filled[y*64+x]=filled[y*64+63-x]=true;
}
}

// The Flow app calls update() below when you switch from sand to water.
// Each step predicts where the water will move, separates crowded parcels
// and uses the corrected positions to get their new speeds.
// Position-based liquid. Each moving parcel pushes against its neighbours.
// The display shows a smooth surface where their density fields overlap.
class Liquid {
  int count = 192;
  static constexpr int unit = 64;  // 1/64 pixel positions and speeds per step
  static constexpr int stepMs = 12;
  static constexpr int margin = 5*unit/2, limit = 128*unit-margin;
  struct Parcel {
    int16_t x,y,vx,vy,oldX,oldY;
    uint16_t density;
    uint8_t next;
  };
  Parcel water[192];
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
  static void contain(Parcel& p) {
    p.x=clip(p.x);
    p.y=clip(p.y);
    // Slide along the tangent to each corner, allowing for the drop radius.
    const int right=128*unit-p.x, bottom=128*unit-p.y;
    const int dx=p.x<right ? p.x : right, dy=p.y<bottom ? p.y : bottom;
    const int push=(13*unit-dx-dy)/2;
    if (push>0) {
      p.x+=p.x<right ? push : -push;
      p.y+=p.y<bottom ? push : -push;
    }
  }
  static int symmetric(int x) { return (x+512-(x<0)) >> 10; }

  // A first pass measures local density with a radial kernel. The second
  // pass shares the pressure between each pair, conserving their centre.
  // 340 is the target contribution of neighbours in an eight-pixel radius.
  enum Pass { Measure, Push };
  template<Pass pass> static void relax(Parcel& a, Parcel& b,int viscosity) {
    int x=a.x-b.x, y=a.y-b.y;
    if (!x && !y) x=unit;
    const int r2=(x*x+y*y)>>10;  // squared half-pixel distance
    if (r2>=256) return;
    // At 8 pixels the squared distance in half-pixel units reaches
    // 16 x 16. Closer pairs contribute more strongly to the local density.
    const int w=256-r2;
    if (pass==Measure) {
      const int density=(w*w)>>8;
      a.density+=density; b.density+=density;
      return;
    }
    // Mix tangential velocities most strongly between close neighbours.
    // Shifting the two previous positions transfers equal momentum.
    // Later we set velocity to position minus old position. Moving
    // a.oldX forward reduces a's next horizontal velocity by that amount.
    const int mix=(w*viscosity)>>6;
    const int vx=symmetric((a.vx-b.vx)*mix), vy=symmetric((a.vy-b.vy)*mix);
    a.oldX+=vx; b.oldX-=vx;
    a.oldY+=vy; b.oldY-=vy;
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

  template<Pass pass> void neighbours(int viscosity) {
    memset(head,0,sizeof head);
    for (int n=0;n<count;++n) {
      Parcel& a=water[n];
      // The interaction radius equals the bin width. Search only this
      // bin and its eight neighbors. Testing every possible pair of
      // 192 parcels would cost 18,336 checks on every pass.
      const int bin=(1+a.y/(8*unit))*18+1+a.x/(8*unit);
      // Insert after testing, so each pair acts exactly once per pass.
      for (int row=bin-18;row<=bin+18;row+=18)
        for (int j=row-1;j<=row+1;++j)
          for (int k=head[j];k;k=water[k-1].next) relax<pass>(a,water[k-1],viscosity);
      a.next=head[bin];
      head[bin]=n+1;
    }
  }

  static int speed(int v) { return v < -350 ? -350 : v > 350 ? 350 : v; }
  static int force(float g) {
    return g<-.035f ? -2+int(g*13) : g>.035f ? 2+int(g*13) : 0;
  }

  void step(const keychain::Frame& f, int ax, int ay,unsigned viscosity) {
    // Thicker settings mix nearby velocities more strongly (shear)
    // and retain less speed from one step to the next (drag / 64).
    static constexpr int shear[]={2,11,23,35};
    static constexpr int drag[]={63,62,59,54};
    const int damping=(!ax && !ay) ? 49 : drag[viscosity];
    int impacts=0;
    for (int i=0;i<count;++i) {
      auto& p=water[i];
      p.density=0;
      p.oldX=p.x;
      p.oldY=p.y;
      // Keep inertia through a change of tilt, including a full inversion.
      const int vx=(p.vx*damping)/64+ax, vy=(p.vy*damping)/64+ay;
      p.x+=vx;
      p.y+=vy;
      contain(p);
      if ((p.x!=p.oldX+vx && vx*vx>96*96) ||
          (p.y!=p.oldY+vy && vy*vy>96*96)) ++impacts;
    }
    // Everyone needs a density before either partner can compute
    // pressure. A second pass distributes the resulting corrections.
    neighbours<Measure>(0);
    neighbours<Push>(shear[viscosity]);
    int energy=0;
    for (int i=0;i<count;++i) {
      auto& p=water[i];
      contain(p);
      // The displacement over this fixed 12 ms interval already includes
      // contact with walls and other parcels. Carry it into the next step.
      p.vx=speed(p.x-p.oldX);
      p.vy=speed(p.y-p.oldY);
      // Pressure can launch the pool back up on a hard impact. Dissipate
      // part of that recoil while preserving motion along the wall.
      if (impacts>=3 && p.vx*ax<0) p.vx=p.vx*3/4;
      if (impacts>=3 && p.vy*ay<0) p.vy=p.vy*3/4;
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
    // Two thresholds keep the sound from restarting when the pool's
    // speed hovers near the point where a slosh begins.
    if (energy>count*32*32) moving=true;
    if (energy<count*12*12) moving=false;
  }

  // Fan a narrow jet up from the middle of the current pool.
  void splash(int ax,int ay) {
    if (!ax && !ay) ay=1;
    int x=0,y=0;
    for (int i=0;i<count;++i) { x+=water[i].x; y+=water[i].y; }
    x/=count; y/=count;
    const int mx=(ax<0 ? -ax : ax), my=(ay<0 ? -ay : ay);
    const int norm=mx>my ? mx+my*3/8 : my+mx*3/8;
    for (int i=0;i<count;++i) {
      auto& p=water[i];
      // Project the offset from the pool center onto the direction
      // across gravity. The jet stays strongest near its center line,
      // even when the device is held sideways.
      const int side=((p.x-x)*ay-(p.y-y)*ax)/norm;
      const int lift=465-(side<0 ? -side : side)/3;
      if (lift<=0) continue;
      p.vx=speed(p.vx/3+(-ax*lift+ay*side/24)/norm);
      p.vy=speed(p.vy/3+(-ay*lift-ax*side/24)/norm);
    }
  }

  const uint8_t* sample(int x,int y) const { return field+(y+3)*stride+x+3; }

  // Build an image separately from the pressure calculations. Spread
  // each parcel's contribution across a small patch of the field.
  // Overlapping patches make a continuous pool on the one-bit screen.
  void draw(keychain::Screen& screen) {
    memset(field,0,sizeof field);
    for (int i=0;i<count;++i) {
      const auto& p=water[i];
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
      const int start=flow::inset(y);
      for (int x=start;x<64-start;++x) {
        const auto* q=sample(x,y);
        const int a=q[0], b=q[1], c=q[stride], d=q[stride+1];
        if (!(a|b|c|d)) continue;
        // Use four samples to shade a 2 x 2 pixel block. Comparing
        // a + c to 16 tests whether their average reaches 8. The upper
        // cutoff leaves alternating pixels dark inside deep water.
        const int left=(a>=8) | ((a+c>=16 && a+c<46)<<1);
        const int right=(a+b>=16 && a+b<46) | ((a+b+c+d>=32)<<1);
        dst[2*x]|=left<<shift;
        dst[2*x+1]|=right<<shift;
      }
    }
  }

 public:
  void resize(int amount) {
    if (amount==count) return;
    if (amount<count) {
      for (int i=0;i<amount;++i) water[i]=water[i*count/amount];
    } else {
      for (int i=count;i<amount;++i) {
        water[i]=water[i%count];
        water[i].x+=(i%2 ? 2 : -2)*unit;
        water[i].y+=(i/count%2 ? 2 : -2)*unit;
        contain(water[i]);
      }
    }
    count=amount;
    still=0;
  }

  template<typename Grain>
  void melt(const Grain (&grains)[1024],int sandCount,int amount) {
    count=amount;
    for (int i=0;i<count;++i) {
      // Sample grains across the full array. Sand uses 256 units per
      // two pixels and water uses 64 per pixel. Halving the coordinates
      // preserves their visible positions when changing materials.
      const auto& p=grains[i*sandCount/count];
      water[i]={int16_t(clip(p.x/2)),int16_t(clip(p.y/2)),0,0,0,0,0,0};
      contain(water[i]);
    }
    moving=false;
    debt=still=0;
    silence=240;
  }

  // Freeze the most densely filled cells of the last visible frame.
  template<typename Grain>
  void freeze(Grain (&grains)[1024],bool (&filled)[4096],int target) const {
    // Count cells at each density, then work from dense to sparse
    // until we can place the requested number of grains. Only take
    // enough tied cells at the cutoff to finish the pile.
    uint16_t histogram[256]={};
    for (int y=0;y<64;++y)
      for (int x=flow::inset(y);x<64-flow::inset(y);++x) ++histogram[*sample(x,y)];
    int cut=255, left=target, n=0;
    while (cut>0 && left>histogram[cut]) left-=histogram[cut--];
    auto add=[&](int x,int y) {
      if (n==target || unsigned(x)>=64 || unsigned(y)>=64 || filled[y*64+x]) return;
      filled[y*64+x]=true;
      grains[n++]={uint16_t(x*256+128),uint16_t(y*256+128),0,0};
    };
    flow::clear(filled);
    for (int y=0;y<64;++y)
      for (int x=flow::inset(y);x<64-flow::inset(y);++x) {
        const int density=*sample(x,y);
        if (density>cut || (density && density==cut && left-- > 0)) add(x,y);
      }
    // A small or mid-crash pool may occupy too few cells. Grow
    // from its current boundary until every grain has a distinct home.
    for (int i=0;n<target && i<n;++i) {
      const int x=grains[i].x/256, y=grains[i].y/256;
      add(x-1,y); add(x+1,y); add(x,y-1); add(x,y+1);
    }
  }

  void update(const keychain::Frame& f,keychain::Screen& screen,unsigned viscosity) {
    int ax=force(f.gravityX), ay=force(f.gravityY);
    if (ax!=lastX || ay!=lastY || f.singleTap) still=0;
    lastX=ax;
    lastY=ay;
    // After 16 quiet steps the surface can rest. Keep the particle
    // positions so a menu redraw restores the same pool.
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
      step(f,ax,ay,viscosity);
      debt-=stepMs;
      if (still>=16) { debt=0; break; }
    }
    draw(screen);
  }
};
