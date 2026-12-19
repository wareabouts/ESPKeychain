#pragma once
#include "Pixel.h"
#include <math.h>

// A soft membrane with a pressure term and 24 independently colliding points.
// Everything advances in fixed 8 ms steps. Shape forces sum to zero so the
// drop can float freely, even in the middle of a big oscillation.
class Jelly final : public keychain::Game {
  using Screen = keychain::Screen;
  struct Vec {
    float x,y;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator*(float k) const { return {x*k,y*k}; }
  };
  static constexpr unsigned n=24;
  static constexpr Vec rest[n] = {
    {21.00f,0.00f},{20.28f,5.44f},{18.19f,10.50f},{14.85f,14.85f},
    {10.50f,18.19f},{5.44f,20.28f},{0.00f,21.00f},{-5.44f,20.28f},
    {-10.50f,18.19f},{-14.85f,14.85f},{-18.19f,10.50f},{-20.28f,5.44f},
    {-21.00f,0.00f},{-20.28f,-5.44f},{-18.19f,-10.50f},{-14.85f,-14.85f},
    {-10.50f,-18.19f},{-5.44f,-20.28f},{0.00f,-21.00f},{5.44f,-20.28f},
    {10.50f,-18.19f},{14.85f,-14.85f},{18.19f,-10.50f},{20.28f,-5.44f}
  };
  static float clip(float t,float bound) { return t<-bound ? -bound : t>bound ? bound : t; }
  static float pull(float g) {
    return g>-.04f && g<.04f ? 0.f : clip(g,1.f)*.092f;
  }

  // Measure the speed of the entire drop into the wall. Ripples on the
  // edge of a resting membrane should neither chatter nor start a split.
  struct Impact {
    float speed=0;
    Vec inward{};
    void hit(float& x,float& v,float motion,Vec axis) {
      if (x>=0 && x<=127) return;
      const float sign=x<0 ? 1.f : -1.f;
      if (-sign*motion>speed) {
        speed=-sign*motion;
        inward=axis*sign;
      }
      x=x<0 ? 0 : 127;
      if (v*sign<0) v*=-.24f;
    }
  };

  struct Drop {
    Vec p[n], velocity[n];
    Vec center, drift;
    float scale;

    void measure() {
      Vec sum{},speed{};
      for (unsigned i=0;i<n;++i) {
        sum=sum+p[i];
        speed=speed+velocity[i];
      }
      center=sum*(1.f/n);
      drift=speed*(1.f/n);
    }

    // Stretch along the chosen axis and flatten across it by the inverse
    // amount. Move the whole shape inside the walls without clipping it.
    void place(Vec pos,Vec speed,float size,Vec axis,float stretch) {
      scale=size;
      float w=0,h=0;
      for (unsigned i=0;i<n;++i) {
        const float along=rest[i].x*axis.x+rest[i].y*axis.y;
        p[i]=(rest[i]+axis*(along*(stretch*stretch-1)))*(size/stretch);
        if (p[i].x>w) w=p[i].x;
        if (p[i].y>h) h=p[i].y;
        velocity[i]=speed;
      }
      center={63.5f+clip(pos.x-63.5f,63.5f-w),63.5f+clip(pos.y-63.5f,63.5f-h)};
      drift=speed;
      for (auto& point:p) point=point+center;
    }

    void step(Vec gravity,Impact& impact) {
      float area=0;
      for (unsigned i=0;i<n;++i) {
        const Vec a=p[i], b=p[(i+1)%n];
        area+=a.x*b.y-b.x*a.y;
      }
      // Twice the area of the relaxed 24-gon. Pressure preserves volume
      // while the weaker radial springs let the rim spread along a wall.
      const float pressure=clip(1-area/(2739.34f*scale*scale),.65f)*.115f;
      const Vec push=drift*.986f + gravity;
      for (unsigned i=0;i<n;++i) {
        const Vec offset=rest[i]*scale;
        const Vec shape=offset-(p[i]-center);
        const Vec prev=p[(i+n-1)%n], next=p[(i+1)%n];
        const Vec bend=prev+next-p[i]*2.f+offset*.06815f;
        const Vec normal={next.y-prev.y,prev.x-next.x};
        velocity[i]=push+(velocity[i]-drift)*.94f+shape*.013f+bend*.16f+(normal+offset*.48f)*pressure;
      }
      for (unsigned i=0;i<n;++i) {
        auto& v=velocity[i];
        p[i]=p[i]+v;
        impact.hit(p[i].x,v.x,push.x,{1,0});
        impact.hit(p[i].y,v.y,push.y,{0,1});
      }
      measure();
    }

    void bounce() {
      const Vec kick={(64-center.x)*.047f,center.y>48 ? -2.55f : 2.55f};
      for (unsigned i=0;i<n;++i)
        velocity[i]=velocity[i]*.25f+kick+Vec{rest[i].x*.054f,-rest[i].y*.054f}*scale;
      measure();
    }
  } a,b;

  // Contact and rendering share the same scanlines so a tall, squashed
  // drop can touch its twin at the tip even when their centers are far apart.
  struct Outline {
    uint8_t left[128],right[128]{};
    int top=127,bottom=0;
    explicit Outline(const Drop& d) {
      memset(left,128,sizeof left);
      for (unsigned i=0; i<n; ++i) {
        Vec u=d.p[i], v=d.p[(i+1)%n];
        if (u.y>v.y) { const auto t=u; u=v; v=t; }
        const int start=int(u.y+.5f), end=int(v.y+.5f);
        if (start<top) top=start;
        if (end>bottom) bottom=end;
        const float slope=(v.x-u.x)/(end==start ? 1 : end-start);
        for (int j=start;j<=end;++j) {
          const int x=int(u.x+slope*(j-start)+.5f);
          if (x<left[j]) left[j]=x;
          if (x>right[j]) right[j]=x;
        }
      }
    }

    bool touches(const Outline& other) const {
      if (bottom+1<other.top || top>other.bottom+1) return false;
      for (int y=top;y<=bottom;++y)
        for (int j=y-1;j<=y+1;++j)
          if (j>=other.top && j<=other.bottom &&
              right[y]+1>=other.left[j] && left[y]<=other.right[j]+1) return true;
      return false;
    }

    void draw(Screen& s) const {
      for (int y=top;y<=bottom;++y) {
        const int l=left[y], r=right[y];
        pixel::fill(s,l,y,r-l+1,1);
        // A stippled rim and curved reflection follow the surface.
        for (int x=l+2;x<=r-2;++x)
          if (((x^y)&1) && (r-x<5 || bottom-y<5) && y<bottom-1) pixel::dot(s,x,y,false);
        if (y>top+3 && y<top+10 && r-l>15) pixel::fill(s,l+4,y,2,1,false);
      }
    }
  };

  unsigned debt=0, quiet=0;
  bool divided=false;
  Impact compression;

  void split(Impact impact) {
    const Vec normal=impact.inward, tangent={-normal.y,normal.x};
    Vec pos=a.center;
    if (normal.x) pos.y=63.5f+clip(pos.y-63.5f,27.f);
    else pos.x=63.5f+clip(pos.x-63.5f,27.f);
    const Vec speed=tangent*(a.drift.x*tangent.x+a.drift.y*tangent.y)+normal*(impact.speed*.23f);
    const Vec kick=tangent*(impact.speed*.53f);
    // Radius divided by sqrt(2) gives each new membrane half the area.
    a.place(pos-tangent*18.f,speed-kick,.707107f,tangent,1.13f);
    b.place(pos+tangent*18.f,speed+kick,.707107f,tangent,1.13f);
    divided=true;
  }

  void merge() {
    const Vec axis=b.center-a.center;
    const float length=sqrtf(axis.x*axis.x+axis.y*axis.y);
    a.place((a.center+b.center)*.5f,(a.drift+b.drift)*.5f,1.f,
            length>0 ? axis*(1.f/length) : Vec{1,0},1.36f);
    divided=false;
  }

  void step(Vec gravity,const keychain::Frame& f) {
    using keychain::Cue;
    if (quiet) quiet-=8;
    Impact impact;
    a.step(gravity,impact);
    if (divided) {
      b.step(gravity,impact);
      const Vec gap=b.center-a.center;
      if (gap.x*gap.x+gap.y*gap.y<64*64 && Outline(a).touches(Outline(b))) {
        merge();
        f.play(Cue::Merge);
        quiet=240;
        return;
      }
    } else {
      // A hard slam can break the membrane when the center has pressed
      // inside half the resting radius. A glancing blow just rebounds.
      if (impact.speed>2.65f && impact.speed>compression.speed) compression=impact;
      if (compression.speed) {
        const Vec normal=compression.inward;
        const float distance=63.5f+(a.center.x-63.5f)*normal.x+(a.center.y-63.5f)*normal.y;
        if (distance<=10.5f) {
          split(compression);
          compression={};
          f.play(Cue::Split);
          quiet=200;
          return;
        }
        if (a.drift.x*normal.x+a.drift.y*normal.y>=0) compression={};
        else return;
      }
    }
    if (!quiet && impact.speed>.6f) {
      f.play(impact.speed<1.35f ? Cue::Soft : Cue::Squish);
      quiet=240;
    }
  }

  void render(Screen& s) const {
    s.clear();
    for (int j=0;j<25;++j) {
      const int x=(17+j*53)%126+1, y=(31+j*29+j*j*7)%126+1;
      s.plot(x,y);
      if (j%7==0) {
        pixel::fill(s,x-1,y,3,1);
        pixel::fill(s,x,y-1,1,3);
      }
    }
    Outline(a).draw(s);
    if (divided) Outline(b).draw(s);
  }

 public:
  void begin() override {
    a.place({64,64},{},1.f,{1,0},1.f);
    compression={};
    debt=quiet=0;
    divided=false;
  }

  void update(const keychain::Frame& f,Screen& s) override {
    if (f.doubleTap) begin();
    if (f.singleTap) {
      compression={};
      a.bounce();
      if (divided) b.bounce();
      f.play(keychain::Cue::Bounce);
      quiet=160;
    }
    debt+=f.deltaMs>80 ? 80 : f.deltaMs;
    if (debt<16 && !f.redraw && !f.singleTap && !f.doubleTap) return;
    const Vec gravity={pull(f.gravityX),pull(f.gravityY)};
    while (debt>=8) {
      step(gravity,f);
      debt-=8;
    }
    render(s);
  }
};
