#pragma once
#include "MenuArt.h"
#include "Bezel.h"

// Monochrome interpretations of the six LED Panel effects. The tiles
// run the same animations in small viewports. No extra frame buffers.
class ScreenShow final : public keychain::Game {
  friend struct ScreenDriver;
  using Screen=keychain::Screen;
  enum Effect { Plasma, Waves, Cube, Rain, Lava, Fireworks, Gallery };
  static constexpr const char* labels[]={"PLASMA","WAVES","CUBE","RAIN","LAVA","FIREWORKS"};
  menu::Aim aim;
  Effect mode=Gallery;
  bool fresh=true, locked=false;
  uint32_t elapsed=0;

  // Each effect draws from its own (0, 0). Clip before adding the tile
  // offset so a spark at the edge of one preview cannot spill into the next.
  struct Canvas {
    Screen& s;
    int left,top,w,h;
    void plot(int x,int y) const {
      if (unsigned(x)<unsigned(w) && unsigned(y)<unsigned(h))
        s.plot(left+x,top+y);
    }
    void spark(int x,int y,int r) const {
      plot(x,y);
      for (int d=1;d<=r;++d) {
        plot(x-d,y); plot(x+d,y); plot(x,y-d); plot(x,y+d);
      }
    }
  };

  // Fixed-point sine, one turn per 256 units. All phases are periodic,
  // so even very long sessions cost exactly the same to render.
  static int wave(int phase) {
    static constexpr uint8_t quarter[]={
      0,3,6,9,12,16,19,22,25,28,31,34,37,40,43,46,49,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,90,92,94,96,98,100,102,104,106,107,109,111,112,113,115,116,117,118,120,121,122,122,123,124,125,125,126,126,126,127,127,127,127
    };
    // Mirror the first quarter to trace the entire positive half of the wave.
    // Bit 7 flips its sign for the second half. Adding 64 gives a cosine.
    const int i=unsigned(phase)&127;
    const int v=quarter[i<=64 ? i : 128-i];
    return (unsigned(phase)&128) ? -v : v;
  }

  static int square(int n) { return n*n; }
  static int magnitude(int n) { return n<0 ? -n : n; }

  // Radius in half-pixel units and reciprocal field strength by squared
  // distance. Generated at compile time and read directly from flash.
  struct Fields {
    uint16_t radius[2048]{};
    uint16_t mass[2048]{};
    constexpr Fields() {
      int r=0;
      for (int i=0;i<2048;++i) {
        while ((r+1)*(r+1)<=i*64+32) ++r;
        radius[i]=r;
        mass[i]=65536/(16*i+64);
      }
    }
  };

  static void contours(Canvas c,Effect effect,int t) {
    static constexpr Fields field{};
    static constexpr uint8_t bayer[]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    int cx[7],cy[7],dy[7];
    const int step=c.w<128 ? 2 : 1;
    for (int i=0;i<7;++i) {
      cx[i]=64+wave(41*i+t*(1+i%3))*(i<2 ? 39 : 55)/128;
      cy[i]=64+wave(83*i-t*(3-i%3))*(i<2 ? 32 : 54)/128;
    }
    for (int row=0;row<c.h;++row) {
      const int y=64+(row-c.h/2)*step;
      // Distance squared is dx*dx + dy*dy. Every pixel on this row shares
      // the same vertical distance to each moving source, so do that part once.
      for (int i=0;i<7;++i) dy[i]=square(y-cy[i]);
      const int a=wave(4*y-2*t);
      const int warp=wave(2*y+2*t)/2;
      for (int col=0;col<c.w;++col) {
        const int x=64+(col-c.w/2)*step;
        // One OLED pixel can only be on or off. Repeat a 4 by 4 grid of
        // thresholds so a stronger field lights more dots and looks brighter.
        const int d=bayer[(row&3)*4+(col&3)];
        bool light;
        if (effect==Plasma) {
          // Three flowing sheets with bright contour lines between bands.
          int v=magnitude(a+wave(3*x+t+warp)+wave(3*x-2*y-3*t));
          light=v<10 || (v>44 && v<134 && v>44+d*5) || (v>186 && v<200) || v>230+d*6;
        } else if (effect==Waves) {
          const int p=field.radius[(dy[0]+square(x-cx[0]))>>4];
          const int q=field.radius[(dy[1]+square(x-cx[1]))>>4];
          // Sample two ripples by distance from their centers. Where two
          // crests meet the sum brightens. A trough can cancel a crest.
          const int v=wave(6*p-8*t)+wave(6*q-8*t);
          light=v>72+d*7 || v<-224;
        } else {
          int v=0;
          for (int i=0;i<7;++i) v+=field.mass[(dy[i]+square(x-cx[i]))>>4];
          // A bright meniscus and a less reflective middle leave small
          // bright cores drifting through the merged drops.
          light=(v>=285 && v<337) || (v>397 && v>417+14*d) || (v>192+d*6 && v<257);
        }
        if (light) c.plot(col,row);
      }
    }
  }

  // Hash the column or burst number instead of relying on a game RNG.
  static uint32_t noise(uint32_t n) {
    n=(n^0x7912a54bu)*0x45d9f3bu;
    n^=n>>16;
    n*=0x45d9f3bu;
    return n^(n>>16);
  }

  static void rain(Canvas c,int t) {
    for (int x=1;x<c.w;x+=4) {
      const uint32_t seed=noise(x);
      const int tail=c.h/4+int(seed%(c.h/2));
      const int head=int((seed/256+t*(2+seed%4))%(c.h+tail));
      for (int j=0;j<tail;j+=5) {
        const int y=head-j;
        if (y<0 || y>=c.h+4) continue;
        const uint32_t glyph=noise(seed+j+t/5);
        if (int(glyph%tail)<j/2) continue;
        for (int k=0;k<12;++k) {
          if (j==0 || (glyph&(1u<<(k+6))))
            c.plot(x+k%3,y-k/3);
        }
      }
    }
  }

  struct Point { int x,y,z; };
  // Bresenham's line algorithm carries the rounding error to the next
  // pixel. A weight of zero skips two of every five steps for a dashed edge.
  static void edge(Canvas c,Point a,Point b,int weight) {
    int dx=magnitude(b.x-a.x),dy=-magnitude(b.y-a.y);
    int err=dx+dy,step=0;
    for (;;) {
      if (weight || step%5<3) {
        c.plot(a.x,a.y);
        if (weight==2) c.plot(a.x+(dx<-dy),a.y+(dx>=-dy));
      }
      if (a.x==b.x && a.y==b.y) break;
      const int d=2*err;
      if (d>=dy) { err+=dy; a.x+=a.x<b.x ? 1 : -1; }
      if (d<=dx) { err+=dx; a.y+=a.y<b.y ? 1 : -1; }
      ++step;
    }
  }

  static void cube(Canvas c,int t) {
    const int sa=wave(2*t+31),ca=wave(2*t+95),sb=wave(3*t+15),cb=wave(3*t+79);
    Point v[8];
    for (int i=0;i<8;++i) {
      // Three bits choose the signs of x, y and z. Counting from 0 to 7
      // visits all eight corners without storing a separate model.
      const int x=i&1 ? 1 : -1,y=i&2 ? 1 : -1,z=i&4 ? 1 : -1;
      // Rotate in the horizontal plane first, then tip the result up or down.
      // The wave table uses 128 units per unit length, hence the rescaling.
      const int u=ca*x+sa*z,w=ca*z-sa*x;
      const int up=y*cb-w*sb/128,depth=y*sb+w*cb/128;
      // Perspective shrinks distant points by dividing by camera distance.
      // 740 keeps even the nearest corner in front of the camera.
      const int scale=740+depth;
      v[i]={c.w/2+u*c.h*3/(scale*2),c.h/2+up*c.h*3/(scale*2),depth};
    }
    for (int i=0;i<8;++i) {
      // Flip one set bit to find a neighbor along one axis. Only the
      // higher numbered endpoint draws each edge. Dash the distant ones.
      for (int bit=1;bit<8;bit*=2) if (i&bit) {
        const Point other=v[i^bit];
        edge(c,v[i],other,v[i].z+other.z>96 ? 0 : c.h==128 ? 2 : 1);
      }
      if (c.h==128 && v[i].z<0) c.spark(v[i].x,v[i].y,2);
    }
  }

  static void fireworks(Canvas c,int t) {
    // Three staggered shells, each with a rising comet, two rings of
    // sparks, short fading trails and a gravitational fall.
    for (int i=0;i<3;++i) {
      const int clock=t+22+20*i,age=clock%60-15;
      const uint32_t seed=noise(clock/60*3+i);
      const int x=c.w/6+int(seed%(2*c.w/3));
      const int y=c.h/6+int((seed>>8)%(c.h/3));
      if (age<0) {
        const int head=y+square(age)*c.h/210;
        c.spark(x,head,1);
        for (int j=2;j<15;j+=2) c.plot(x+j%3-1,head+j);
        continue;
      }
      if (age<3) c.spark(x,y,4-age);
      for (int k=0;k<36;++k) {
        const uint32_t particle=noise(seed+k);
        if (age>24+int(particle%21)) continue;
        const int angle=k*7+int(seed&255);
        const int speed=7+int(particle%5)+(k%2)*5;
        const int trail=age<17 ? 5 : age<30 ? 3 : 1;
        Point head{};
        for (int j=0;j<trail && j<=age;++j) {
          // Rewind the same flight by j ticks to draw a tail without saving
          // old frames. The radius grows more slowly over time while the
          // a*a term pulls the spark down faster each tick.
          const int a=age-j;
          const int r=(84-a)*a*speed*c.h/65536;
          const int dx=wave(angle)*r/128,dy=wave(angle+64)*r/128;
          const Point next={x+dx,y+dy+a*a*c.h/3456,0};
          if (j==0) {
            const bool bright=c.h==128 && (particle+t)%6==0;
            c.spark(next.x,next.y,bright ? 1+int(age<15) : 0);
          } else edge(c,head,next,1);
          head=next;
        }
      }
    }
    if (c.h==128) {
      // Reflect the sky in short, broken bands on the water below.
      // Sampling rows above the horizon avoids an extra image buffer.
      for (int y=104;y<128;++y) {
        const int source=100-4*(y-104);
        const int drift=wave(6*t+y*63)/22;
        pixel::fill(c.s,0,y,128,1,false);
        for (int x=0;x<128;++x) {
          if (c.s.pixels[source/8*128+x]&(1u<<(source&7)))
            for (int j=-2;j<=2;++j) c.plot(x+drift+j,y);
        }
      }
    }
  }

  static void render(Canvas c,Effect e,int t) {
    switch (e) {
      case Cube: cube(c,t); break;
      case Rain: rain(c,t); break;
      case Fireworks: fireworks(c,t); break;
      default: contours(c,e,t); break;
    }
  }

  Effect focus() const {
    return Effect((aim.y<46 ? 0 : aim.y<79 ? 2 : 4)+(aim.x>=64));
  }

  void gallery(Screen& s,int t) const {
    using namespace menu;
    bold(s,43,4,"SCREEN");
    for (int i=0;i<Gallery;++i) {
      const int x=2+63*(i%2),y=14+33*(i/2);
      const bool hot=i==focus();
      card(s,{x,y,61,31},hot,locked);
      if (hot) fill(s,x+3,y+3,55,16,false);
      render({s,x+3,y+3,55,16},Effect(i),t);
      centerAt(s,x+31,y+21,labels[i],!hot || locked);
    }
    gestures(s,"NEXT",nullptr);
    crosshair(s,bound(aim.x,6,121),bound(aim.y,18,105),locked,6);
  }

 public:
  const char* name() const override { return "SCREEN"; }
  void begin() override {
    mode=Gallery;
    fresh=true;
    locked=false;
    elapsed=0;
    aim={};
  }
  void update(const keychain::Frame& f,Screen& s) override {
    const uint32_t prior=elapsed/60;
    elapsed+=f.deltaMs;
    bool paint=fresh || f.redraw || prior!=elapsed/60;
    if (f.doubleTap) {
      mode=Gallery;
      locked=false;
      fresh=paint=true;
    } else if (f.singleTap) {
      mode=mode==Gallery ? focus() : Effect((mode+1)%Gallery);
      locked=false;
      paint=true;
    }
    if (mode==Gallery) {
      if (fresh || f.redraw) locked=false;
      if (!locked && aim.follow(f,fresh || f.redraw)) paint=true;
      // Freeze the highlighted tile on button down. Tiny wrist movements
      // while waiting for a confirmed tap should leave that choice alone.
      if (f.pressed) locked=paint=true;
    }
    fresh=false;
    if (!paint) return;
    s.clear();
    const int t=int(elapsed/60);
    if (mode==Gallery) gallery(s,t);
    else render({s,0,0,128,128},mode,t);
    for (int y=0;y<128;++y) {
      const int cut=bezel::inset(y);
      if (!cut) continue;
      pixel::fill(s,0,y,cut,1,false);
      pixel::fill(s,128-cut,y,cut,1,false);
    }
  }
};
