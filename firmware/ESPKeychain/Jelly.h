#pragma once
#include "Pixel.h"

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
  Vec p[n], velocity[n];
  Vec center{}, drift{};
  unsigned debt=0, blink=0, squishDelay=0;

  static float clip(float t,float bound) { return t<-bound ? -bound : t>bound ? bound : t; }
  static float pull(float g) {
    return g>-.04f && g<.04f ? 0.f : clip(g,1.f)*.092f;
  }
  static bool wall(float& x,float& v) {
    if (x>=0 && x<=127) return false;
    const bool hard = x<0 ? v < -1.3f : v > 1.3f;
    if (x<0) { x=0; if (v<0) v*=-.24f; }
    else { x=127; if (v>0) v*=-.24f; }
    return hard;
  }
  void measure() {
    Vec sum{},speed{};
    for (unsigned i=0;i<n;++i) {
      sum=sum+p[i];
      speed=speed+velocity[i];
    }
    center=sum*(1.f/n);
    drift=speed*(1.f/n);
  }
  bool step(Vec gravity) {
    float area=0;
    for (unsigned i=0;i<n;++i) {
      const Vec a=p[i], b=p[(i+1)%n];
      area+=a.x*b.y-b.x*a.y;
    }
    // Twice the rest area of a regular 24-gon with a 21 px radius.
    const float pressure=clip(1-area/2739.34f,.65f)*.115f;
    const Vec push=drift*.986f + gravity;
    for (unsigned i=0;i<n;++i) {
      const Vec shape=rest[i]-(p[i]-center);
      const Vec prev=p[(i+n-1)%n], next=p[(i+1)%n];
      const Vec bend=prev+next-p[i]*2.f+rest[i]*.06815f;
      // Area gradient along the local normal. Blend with a radial spring
      // so the rim recovers even when adjacent points hit the same corner.
      const Vec normal={next.y-prev.y,prev.x-next.x};
      velocity[i]=push+(velocity[i]-drift)*.926f+shape*.026f+bend*.215f+(normal+rest[i]*.48f)*pressure;
    }
    bool impact=false;
    for (unsigned i=0;i<n;++i) {
      auto& v=velocity[i];
      p[i]=p[i]+v;
      impact |= wall(p[i].x,v.x);
      impact |= wall(p[i].y,v.y);
    }
    measure();
    return impact;
  }

  void bounce() {
    // Kick away from the nearest walls and launch a travelling ripple.
    const Vec kick={(64-center.x)*.047f,center.y>48 ? -2.55f : 2.55f};
    for (unsigned i=0;i<n;++i)
      velocity[i]=velocity[i]*.25f+kick+Vec{rest[i].x*.054f,-rest[i].y*.054f};
    measure();
    blink=9;
  }

  void render(Screen& s, const keychain::Frame& f) const {
    s.clear();
    for (int j=0;j<25;++j) {
      const int x=(17+j*53)%126+1, y=(31+j*29+j*j*7)%126+1;
      s.plot(x,y);
      if (j%7==0) {
        pixel::fill(s,x-1,y,3,1);
        pixel::fill(s,x,y-1,1,3);
      }
    }
    int left[128],right[128];
    for (int j=0;j<128;++j) { left[j]=128; right[j]=-1; }
    int top=127,bottom=0;
    for (unsigned i=0; i<n; ++i) {
      Vec a=p[i], b=p[(i+1)%n];
      if (a.y>b.y) { const auto t=a; a=b; b=t; }
      const int start=int(a.y+.5f), end=int(b.y+.5f);
      if (start<top) top=start;
      if (end>bottom) bottom=end;
      const float slope=(b.x-a.x)/(end==start ? 1 : end-start);
      for (int j=start;j<=end;++j) {
        const int x=int(a.x+slope*(j-start)+.5f);
        if (x<left[j]) left[j]=x;
        if (x>right[j]) right[j]=x;
      }
    }
    for (int y=top;y<=bottom;++y) {
      const int l=left[y], r=right[y];
      pixel::fill(s,l,y,r-l+1,1);
      // A stippled rim follows the deforming silhouette.
      for (int x=l+2;x<=r-2;++x)
        if (((x^y)&1) && (r-x<5 || bottom-y<5) && y<bottom-1) pixel::dot(s,x,y,false);
      if (y>top+3 && y<top+10 && r-l>15) pixel::fill(s,l+4,y,2,1,false);
    }
    const int mid=(top+bottom)/2;
    const int cx=(left[mid]+right[mid])/2+int(clip(f.gravityX*5,3));
    const int cy=mid+int(clip(f.gravityY*4,2));
    const bool closed=blink || f.nowMs%3400>=3290;
    for (int side=-1; side<=1; side+=2) {
      const int x=cx+side*6;
      if (closed) pixel::fill(s,x-2,cy,5,1,false);
      else {
        pixel::fill(s,x-1,cy-3,3,5,false);
        s.plot(x-1,cy-2);
      }
    }
    pixel::fill(s,cx-1,cy+4,3,1,false);
    pixel::dot(s,cx-2,cy+3,false);
    pixel::dot(s,cx+2,cy+3,false);
  }

 public:
  void begin() override {
    for (unsigned i=0;i<n;++i) {
      p[i]=Vec{64,64}+rest[i];
      velocity[i]={};
    }
    debt=blink=squishDelay=0;
    measure();
  }
  void update(const keychain::Frame& f,Screen& s) override {
    if (f.doubleTap) begin();
    if (f.singleTap) {
      bounce();
      f.play(keychain::Cue::Bounce);
      squishDelay=160;
    }
    debt+=f.deltaMs>80 ? 80 : f.deltaMs;
    if (debt<16 && !f.redraw && !f.singleTap && !f.doubleTap) return;
    while (debt>=8) {
      // Treat a wave of contact across the membrane as one impact.
      if (squishDelay) squishDelay-=8;
      if (step({pull(f.gravityX),pull(f.gravityY)}) && !squishDelay) {
        f.play(keychain::Cue::Squish);
        squishDelay=240;
      }
      if (blink) --blink;
      debt-=8;
    }
    render(s,f);
  }
};
