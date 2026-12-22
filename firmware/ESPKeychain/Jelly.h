#pragma once
#include "Pixel.h"
#include "Bezel.h"

// Cohesive gel. Material points keep their mass, position and momentum
// throughout play. A neck can thin, tear and heal anywhere in the drop.
class Jelly final : public keychain::Game {
  using Screen = keychain::Screen;
  // Track 37 moving points, each with 128 units per screen pixel.
  // The soft outline is drawn from their combined influence in render().
  static constexpr int count=37, unit=128, stepMs=8;
  struct Point { int x,y,vx,vy; };
  Point p[count];
  unsigned debt=0;
  int impactDelay=0, changeDelay=0, groups=1, measured=1, settled=0;
  int root[count];

  static int clamp(int x,int r) { return x<-r ? -r : x>r ? r : x; }
  static int force(float g) {
    return g>-.04f && g<.04f ? 0 : clamp(int(g*12)+(g<0 ? -1 : 1),12);
  }

  // Connected points share a root index. Following the links finds
  // that root. Shortening the chain on each visit speeds up later lookups.
  int group(int i) {
    while (i!=root[i]) {
      root[i]=root[root[i]];
      i=root[i];
    }
    return i;
  }

  // Each pair has a repulsive core, a short elastic attraction and a
  // velocity-dependent damping term. Apply equal, opposite impulses.
  struct Cluster { int x,y,vx,vy,size; };
  int springs(Cluster* clusters) {
    int fx[count]{},fy[count]{};
    // Start each step with every point on its own. Join pairs less
    // than 12 pixels apart. A stretched neck can lose its last link,
    // and pieces that touch can join again on a later step.
    int connected=count;
    for (int i=0;i<count;++i) {
      const auto& a=p[i];
      root[i]=i;
      // Visit each pair once. Store the impulses until every pair has
      // seen the same starting velocities, so the loop order stays fair.
      for (int j=0;j<i;++j) {
        const auto& b=p[j];
        int dx=b.x-a.x, dy=b.y-a.y;
        const int d=(dx*dx+dy*dy)/(unit*unit);
        if (d>=176) continue;
        if (!dx && !dy) dx=unit;
        if (d<144) {
          const int u=group(i),v=group(j);
          if (u!=v) { root[u]=v; --connected; }
        }
        // d is squared distance in pixels. The spring pushes points apart
        // below 7 pixels. Its pull weakens as d approaches 176, so a pair
        // can break free. Damping slows their relative motion.
        const int spring=d<49 ? (d-49)*6 : (d-49)*(176-d)/512;
        const int damping=d<75 ? 9 : 9*(176-d)/101;
        const int x=(dx*spring+(b.vx-a.vx)*damping)/1024;
        const int y=(dy*spring+(b.vy-a.vy)*damping)/1024;
        fx[i]+=x; fx[j]-=x;
        fy[i]+=y; fy[j]-=y;
      }
    }
    // Approximate surface tension by pulling each connected part toward
    // its own center of mass. Disconnected fragments coast independently.
    for (int i=0;i<count;++i) {
      root[i]=group(i);
      auto& c=clusters[root[i]];
      c.x+=p[i].x; c.y+=p[i].y;
      c.vx+=p[i].vx; c.vy+=p[i].vy;
      ++c.size;
    }
    for (int i=0;i<count;++i) {
      const auto& c=clusters[root[i]];
      p[i].vx+=fx[i]+(c.x/c.size-p[i].x)/96;
      p[i].vy+=fy[i]+(c.y/c.size-p[i].y)/96;
    }
    return connected;
  }

  static int wall(int& x,int& v,int drift) {
    constexpr int margin=3*unit, end=127*unit-margin;
    x+=v;
    if (x>=margin && x<=end) return 0;
    x=x<margin ? margin : end;
    // Return only a tenth of the speed in the opposite direction.
    // The trailing points keep moving, compressing the gel against the wall.
    v=-v/10;
    return x==margin ? -drift : drift;
  }

  void step(int ax,int ay,const keychain::Frame& f) {
    using keychain::Cue;
    Cluster clusters[count]{};
    const int pieces=springs(clusters);
    int hit=0;
    for (int i=0;i<count;++i) {
      auto& a=p[i];
      const auto& c=clusters[root[i]];
      a.vx=clamp(a.vx*63/64+ax,5*unit);
      a.vy=clamp(a.vy*63/64+ay,5*unit);
      // Choose the impact sound using the whole piece's average speed.
      // An individual point can be moving fast simply from wobbling.
      const int x=wall(a.x,a.vx,c.vx/c.size), y=wall(a.y,a.vy,c.vy/c.size);
      bezel::keepInside(a.x,a.y,unit,3);
      if (x>hit) hit=x;
      if (y>hit) hit=y;
    }
    if (impactDelay>0) impactDelay-=stepMs;
    if (changeDelay>0) changeDelay-=stepMs;
    // Only sound sustained separations. A stretching filament can briefly
    // slip outside the interaction radius and spring right back.
    if (measured!=pieces) { measured=pieces; settled=0; }
    else if (settled<4) ++settled;
    if (pieces!=groups && changeDelay<=0 && settled==4) {
      f.play(pieces>groups ? Cue::Split : Cue::Merge);
      groups=pieces;
      changeDelay=160;
      impactDelay=200;
    } else if (hit>unit*2/3 && impactDelay<=0) {
      f.play(hit<unit*3/2 ? Cue::Soft : Cue::Squish);
      impactDelay=240;
    }
  }

  void bounce() {
    for (auto& a:p) {
      a.vx=a.vx/4+(64*unit-a.x)/22;
      a.vy=a.vy/4+(a.y>48*unit ? -320 : 320);
    }
  }

  // Rasterize a smooth density contour one scanline at a time. The same
  // surface covers every connected lobe and pinches apart as it stretches.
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
    // Keep only two rows of density values. A full 128 x 128 grid
    // of 32-bit integers would occupy 64 KB.
    int previous[128]{}, row[128];
    for (int y=0;y<128;++y) {
      memset(row,0,sizeof row);
      for (auto& a:p) {
        const int dy=(a.y-y*unit)/16;
        if (dy<=-80 || dy>=80) continue;
        const int x=a.x/unit;
        for (int j=x-10;j<=x+10;++j) {
          if (unsigned(j)>=128) continue;
          const int dx=(a.x-j*unit)/16;
          // A point contributes most at its center and fades to zero
          // 10 pixels away. Here dx and dy use eight units per pixel.
          const int density=(6400-dy*dy-dx*dx)/32;
          if (density>0) row[j]+=density*density;
        }
      }
      const int inset=bezel::inset(y);
      for (int x=inset;x<128-inset;++x) {
        if (row[x]>=18000) {
          // Compare density above and to the left with density here.
          // This estimates the surface slope for a moving highlight
          // without tracking a separate outline as the jelly splits.
          const int shade=previous[x]-row[x]+(x ? row[x-1]-row[x] : 0);
          const bool rim=row[x]>25500 && row[x]<68000;
          const bool glint=shade<-14500 && row[x]>44800 && row[x]<57000;
          pixel::dot(s,x,y,!glint && !(rim && shade>5200 && ((x+y)&1)));
        }
      }
      memcpy(previous,row,sizeof row);
    }
  }

 public:
  void begin() override {
    // Hexagonal packing, with subpixel offsets so a perfectly straight
    // impact doesn't force a symmetrical response from the whole lattice.
    int i=0;
    for (int row=-3;row<=3;++row)
      for (int col=-3;col<=3;++col) {
        if (col+row<-3 || col+row>3) continue;
        p[i]={64*unit+col*832+row*416+(i*53%91)-45,64*unit+row*720+(i*43%87)-43,0,0};
        ++i;
      }
    debt=impactDelay=changeDelay=settled=0;
    groups=measured=1;
  }

  void update(const keychain::Frame& f,Screen& s) override {
    if (f.doubleTap) begin();
    if (f.singleTap) {
      bounce();
      f.play(keychain::Cue::Bounce);
      impactDelay=160;
    }
    // Normally collect at least 16 ms before drawing. Two short
    // 8 ms spring steps keep contacts responsive even if a display
    // frame takes longer. Draw once after catching up.
    debt+=f.deltaMs>80 ? 80 : f.deltaMs;
    if (debt<16 && !f.redraw && !f.singleTap && !f.doubleTap) return;
    const int ax=force(f.gravityX), ay=force(f.gravityY);
    while (debt>=stepMs) {
      step(ax,ay,f);
      debt-=stepMs;
    }
    render(s);
  }
};
