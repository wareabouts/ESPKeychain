#pragma once
#include "Pixel.h"
#include "Bezel.h"
#include <math.h>
#include <stdio.h>

// A chase camera follows the biplane. One metre = one world unit.
// +Y points up, +Z north. Rebase positions on the player every 20 ms
// to keep even very long flights within single-precision range.
class Dogfight final : public keychain::Game {
  friend struct DogfightDriver;
  using Screen=keychain::Screen;
  using Frame=keychain::Frame;
  using Cue=keychain::Cue;
  enum class View { Title, Fly, Result };
  static constexpr int fleet=4, tickMs=20;
  static constexpr float dt=.02f, pi=3.14159265f;
  struct Vec {
    float x,y,z;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(float s) const { return {x*s,y*s,z*s}; }
    float dot(Vec b) const { return x*b.x+y*b.y+z*b.z; }
    float lengthSquared() const { return dot(*this); }
  };
  // Imagine three arrows fixed to the plane. Yaw swings the nose left
  // or right, pitch lifts or lowers it, and bank rotates the other two
  // arrows around it. Their lengths stay 1 and they meet at right angles.
  struct Basis {
    Vec right,up,nose;
    Basis(float yaw,float pitch,float bank) {
      const float cy=cosf(yaw),sy=sinf(yaw),cp=cosf(pitch),sp=sinf(pitch);
      const Vec wing{cy,0,-sy},normal{-sy*sp,cp,-cy*sp};
      nose={sy*cp,sp,cy*cp};
      const float c=cosf(bank),s=sinf(bank);
      right=wing*c-normal*s;
      up=normal*c+wing*s;
    }
    // A dot product with a unit arrow measures distance along it.
    // For example, local(p).z tells us how far ahead p lies. To go
    // back, world() adds the three arrows scaled by those distances.
    Vec local(Vec p) const { return {p.dot(right),p.dot(up),p.dot(nose)}; }
    Vec world(float x,float y,float z) const { return right*x+up*y+nose*z; }
  };
  struct Bandit {
    Vec pos,velocity;
    float yaw,pitch,bank,hand;
    int life, cooldown, charge, escape;
  };
  struct Tracer { Vec pos,velocity; int life; };
  struct Burst { Vec pos,velocity; int life; };
  struct Point { int x,y; };

  View view=View::Title;
  bool refresh=true;
  uint32_t ticks=0,debt=0;
  int hull=3,kills=0,volley=0,kick=0,hit=0,damage=0,impact=0,spawn=0;
  float altitude=42,east=0,north=0,yaw=0,pitch=0,bank=0;
  // These arrays cap the memory used in a busy fight. A life of zero
  // marks a free slot. Bullets count down, while a live enemy counts
  // up so its pilot can time the opening manoeuvre.
  Bandit foes[fleet]{};
  Tracer rounds[16]{},incoming[8]{};
  Burst fireballs[4]{};
  static float bound(float n,float lo,float hi) {return n<lo?lo:n>hi?hi:n;}
  static int smaller(int a,int b) {return a<b?a:b;}
  static int larger(int a,int b) {return a>b?a:b;}
  static float wrap(float n) {
    return n>pi ? n-2*pi : n<-pi ? n+2*pi : n;
  }
  static float axis(float n) {
    return copysignf(bound((fabsf(n)-.035f)*3.f,0,1),n);
  }

  int squadron() const {
    return 1+(kills>=1 || ticks>=500)+(kills>=5 || ticks>=1750)+(kills>=10 || ticks>=3500);
  }

  void wave() {
    for (auto& a:foes) if (!a.life && a.cooldown) --a.cooldown;
    if (spawn) { --spawn; return; }
    const Basis level(yaw,0,0);
    for (int i=0;i<squadron();++i) if(!foes[i].life && !foes[i].cooldown) {
      Bandit& a=foes[i];
      a={};
      const int index=(kills*3+2*i+int(ticks/170))%6;
      static constexpr float side[]={-10,42,-39,27,-51,31};
      static constexpr float height[]={3,18,-22,-11,16,22};
      a.pos=level.world(side[index],bound(altitude+height[index],18,87)-altitude,62+index*5);
      a.hand=side[index]<0 ? 1.f : -1.f;
      a.yaw=wrap(yaw+a.hand*(kills||ticks?1.15f:.12f));
      a.life=1;
      a.cooldown=kills || ticks ? 65 : 150;
      spawn=32;
      break;
    }
  }

  void start() {
    hull=3;
    ticks=debt=0;
    kills=volley=kick=hit=damage=impact=spawn=0;
    altitude=42; east=north=yaw=pitch=bank=0;
    for (auto& a:foes) a={};
    for (auto& p:rounds) p={};
    for (auto& p:incoming) p={};
    for (auto& p:fireballs) p={};
    view=View::Fly;
    wave();
  }

  void wound(const Frame& f) {
    if (damage || !hull) return;
    --hull;
    damage=85;
    f.play(Cue::Bump);
    if (!hull) impact=22;
  }

  // AI flies a break turn after each close pass, climbs or dives to
  // intercept, then commits to a short lead before firing.
  void pursue(Bandit& a,const Vec playerSpeed,const Frame& f) {
    const float distance=sqrtf(a.pos.lengthSquared());
    if (distance>160) { a.life=0; return; }
    ++a.life;
    if (distance<5) {
      wound(f);
      a.life=0;
      return;
    }
    if (a.cooldown) --a.cooldown;
    if (distance<20 && !a.escape) {
      a.hand=-a.hand;
      a.escape=92;
      a.charge=0;
    }
    // Estimate how many seconds a shot at 85 m/s will take to arrive.
    // The player starts at our origin. Advance them by that much time,
    // then subtract the enemy position to aim from the enemy's nose.
    const Vec target=playerSpeed*(distance/85)-a.pos;
    const float c=cosf(a.yaw),s=sinf(a.yaw);
    // Measure the aim along the enemy's right and forward directions.
    // A target directly behind can have almost zero sideways error.
    // The sign of ahead tells us to keep turning in that case.
    const float cross=(target.x*c-target.z*s)/distance;
    const float ahead=(target.x*s+target.z*c)/distance;
    float wheel=ahead<0 ? (cross<0?-1.f:1.f) : bound(cross*2.5f,-1,1);
    float slope=bound(target.y/distance,-.42f,.42f);
    if (a.escape) {
      --a.escape;
      wheel=a.escape>45 ? a.hand*.36f : a.hand*.9f;
      slope=.25f*a.hand;
    } else if (a.life<70) {
      // First pass across the sight gives the player time to line up.
      wheel=.12f*a.hand;
      slope=.08f*a.hand;
    }
    const float h=altitude+a.pos.y;
    if (h<17) slope=.3f;
    if (h>88) slope=-.3f;
    a.bank+=(wheel*.85f-a.bank)*.105f;
    a.yaw=wrap(a.yaw+a.bank*.022f);
    a.pitch+=(slope-a.pitch)*.088f;
    const Vec nose=Basis(a.yaw,a.pitch,0).nose;
    a.velocity=nose*(15.f+smaller(kills,14)*.32f);
    if (a.charge) {
      if (!--a.charge) {
        for (auto& p:incoming) if (!p.life) {
          // The enemy's shot has a finite flight time. Bank or change
          // altitude after the warning to move out of the firing line.
          p={a.pos,nose*85.f,90};
          break;
        }
        a.cooldown=135-smaller(65,kills*3);
      }
    } else if (!a.cooldown && !a.escape && distance<120 && distance>30 &&
               target.dot(nose)>.985f*sqrtf(target.lengthSquared())) a.charge=18;
    // All positions here are relative to the player. If both planes
    // fly north at 20 m/s their separation should stay exactly the same.
    a.pos=a.pos+(a.velocity-playerSpeed)*dt;
  }

  // Swept sphere in the target's moving frame, so a fast tracer cannot
  // tunnel through the wing between two fixed physics steps.
  static bool crosses(Vec end,Vec delta,float radius) {
    // Trace the step backwards from end to end - delta. The dot product
    // finds the closest point to the target centre. Clamp to this step
    // so a hit on a future extension of the line cannot count early.
    // The tiny denominator offset also handles zero relative motion.
    const float t=bound(end.dot(delta)/(delta.lengthSquared()+.00001f),0,1);
    return (end-delta*t).lengthSquared()<=radius*radius;
  }

  void shoot(Vec nose,const Frame& f) {
    if (!volley) return;
    // One tap sets volley to 9. Fire on 9, 5 and 1, spacing the three
    // shots four physics ticks (80 ms) apart even on a slow display.
    if (volley%4==1) {
      for (auto& p:rounds) if (!p.life) {
        p={nose*3,nose*186,55};
        break;
      }
      kick=3;
      if (volley==9) f.play(Cue::Shoot);
    }
    --volley;
  }

  void physics(const Frame& f) {
    ++ticks;
    if (damage) --damage;
    if (hit) --hit;
    if (kick) --kick;
    // Bank produces heading rate. Pulling back raises the nose.
    // Ease 19% of the way to the requested bank each tick. Holding a
    // tilt keeps changing yaw. Levelling the device stops the turn while
    // preserving the new heading.
    bank+=(axis(f.gravityX)*.93f-bank)*.19f;
    yaw=wrap(yaw+bank*.037f);
    pitch=bound(pitch-axis(f.gravityY)*.018f,-.65f,.65f);
    // Blend into level flight at the floor and ceiling of the airspace.
    pitch=bound(pitch,-(altitude-12)*.055f,(94-altitude)*.055f);
    const Vec nose=Basis(yaw,pitch,0).nose;
    const Vec playerSpeed=nose*23;
    altitude+=playerSpeed.y*dt;
    east+=playerSpeed.x*dt;
    north+=playerSpeed.z*dt;
    if (east>=256) east-=256;
    if (north>=256) north-=256;
    if (east<0) east+=256;
    if (north<0) north+=256;
    wave();
    shoot(nose,f);
    for (auto& b:fireballs) if (b.life) {
      --b.life;
      b.pos=b.pos+(b.velocity-playerSpeed)*dt;
      b.velocity.y-=.32f;
    }
    for (auto& a:foes) if (a.life) pursue(a,playerSpeed,f);
    for (auto& p:rounds) if (p.life) {
      --p.life;
      p.pos=p.pos+(p.velocity-playerSpeed)*dt;
      // Subtracting the enemy position gives the shot's offset from
      // that enemy. Both positions moved with the player, so the player
      // velocity cancels when we compute the relative step.
      for (auto& a:foes) if (a.life && crosses(p.pos-a.pos,(p.velocity-a.velocity)*dt,4.7f)) {
        p.life=0;
        fireballs[kills%4]={a.pos,a.velocity,33};
        a.life=0;
        ++kills;
        hit=19;
        a.cooldown=100;
        f.play(Cue::Hit);
        break;
      }
    }
    for (auto& p:incoming) if (p.life) {
      --p.life;
      const Vec shift=(p.velocity-playerSpeed)*dt;
      p.pos=p.pos+shift;
      if (crosses(p.pos,shift,4.5f)) {
        p.life=0;
        wound(f);
      }
    }
  }

  // Render in camera coordinates. Positive pitch lifts the horizon's
  // screen Y. Banking right tilts the landscape counterclockwise.
  static Point project(Vec v) {
    // Perspective makes a wing twice as far away half as wide.
    // 76 is the focal length in pixels. Subtract vertical displacement
    // because a higher world point belongs on a smaller screen row.
    const float zoom=76.f/v.z;
    return {int(64.5f+v.x*zoom),int(54.5f-v.y*zoom)};
  }
  // After local() rotates the scene, put the eye 5.6 m above and
  // 13 m behind the player. The plane's centre now has positive depth.
  static Vec camera(Vec p) { return {p.x,p.y-5.6f,p.z+13.f}; }

  // Screen clipping bounds work for scenery passing close to the camera.
  static void line(Screen& s,Point a,Point b,bool ink=true,int width=0) {
    if (larger(a.x,b.x)<-width || smaller(a.x,b.x)>127+width ||
        larger(a.y,b.y)<-width || smaller(a.y,b.y)>127+width) return;
    const int dx=larger(b.x-a.x,a.x-b.x),dy=larger(b.y-a.y,a.y-b.y);
    const int sx=b.x>=a.x?1:-1,sy=b.y>=a.y?1:-1;
    const int span=larger(dx,dy);
    int first=0,last=span;
    if(dx>=dy) {
      first=larger(first,sx>0?-width-a.x:a.x-127-width);
      last=smaller(last,sx>0?127+width-a.x:a.x+width);
    } else {
      first=larger(first,sy>0?-width-a.y:a.y-127-width);
      last=smaller(last,sy>0?127+width-a.y:a.y+width);
    }
    const int count=larger(span,1);
    for(int j=first;j<=last;++j) {
      const int x=a.x+sx*((dx*j+span/2)/count);
      const int y=a.y+sy*((dy*j+span/2)/count);
      if(width) pixel::fill(s,x-width,y-width,2*width+1,2*width+1,ink);
      else pixel::dot(s,x,y,ink);
    }
  }
  static void segment(Screen& s,Vec a,Vec b) {
    // Only project the part of the line at least 6 m in front of the
    // eye. If it crosses that plane, interpolate a new endpoint at z=6.
    // This keeps scenery from flipping across the screen as we pass it.
    if(a.z<6 && b.z<6) return;
    if(a.z<6) a=a+(b-a)*((6-a.z)/(b.z-a.z));
    if(b.z<6) b=b+(a-b)*((6-b.z)/(a.z-b.z));
    line(s,project(a),project(b));
  }

  // A 32-direction unit circle shared by the scenery and explosions.
  static float ring(int i) {
    static constexpr int8_t sine[]={0,25,49,71,90,106,117,125,127,125,117,106,90,71,49,25};
    return sine[i&15]*((i&16)?-1.f/127:1.f/127);
  }

  void terrain(Screen& s,const Basis& cam) const {
    // Two rings of angular peaks. Scattered streaks above the ridge
    // form high clouds, distinctly separated from the flying enemies.
    Vec prev{};
    for(int i=0;i<=32;++i) {
      const int k=i%32;
      const float x=ring(i),z=ring(i+8);
      const float height=48+float((k*113+37*k*k)%75);
      const Vec summit=camera(cam.local({x*630,height-altitude,z*630}));
      if(i) segment(s,prev,summit);
      prev=summit;
      if(summit.z>330 && k%2) {
        const Vec cloud=cam.local({x*340,142+float((k*39)%83)-altitude,z*340});
        const Point p=project(cloud);
        const int scale=1+(k%3==0);
        pixel::fill(s,p.x-6,p.y,16,scale);
        pixel::fill(s,p.x-2,p.y-2,7,3);
        pixel::fill(s,p.x-9,p.y+3,6,1);
      }
    }
    // Tiled farmland and a dashed runway on the moving ground plane.
    const int col=int(east/32),row=int(north/32);
    const Vec stepX=cam.local({32,0,0}),stepZ=cam.local({0,0,32});
    // Start one row in camera space, then add stepX for each cell.
    // Rotating the spacing vector once saves rotating every tile centre.
    for(int j=row-6;j<=row+6;++j) {
      Vec cell=camera(cam.local({float((col-6)*32)-east,-altitude,float(j*32)-north}));
      for(int i=col-6;i<=col+6;++i,cell=cell+stepX) {
        if(cell.z<-24 || cell.z>200 || fabsf(cell.x)>cell.z+42 ||
           fabsf(cell.y)>cell.z+42) continue;
        if ((i&7)==0) {
          segment(s,cell,cell+stepZ);
          const Vec offset=stepX*.45f;
          segment(s,cell+offset,cell+stepZ+offset);
          segment(s,cell+offset*.5f,cell+offset*.5f+stepZ*.38f);
        } else {
          const unsigned tile=(i&7)+8*(j&7);
          if(tile%3==0) {
            segment(s,cell,cell+stepX*.9f);
            segment(s,cell,cell+stepZ*.9f);
          }
          if(cell.z<15) continue;
          const Point p=project(cell);
          if(tile%5==0 && cell.z<106) {
            // A grove of conifers.
            const int h=int(355/cell.z);
            for(int l=-2;l<=2;l+=2) {
              const int x=p.x+l*h/2;
              for(int y=0;y<h;++y) {
                int w=y/4;
                pixel::fill(s,x-w,p.y+y-h+(l?2:0),w*2+1,1);
              }
            }
          } else {
            s.plot(p.x,p.y);
            if(cell.z<85) s.plot(p.x+2,p.y+1);
          }
        }
      }
    }
  }

  // Build both wings, struts, fuselage, fin and tailplane from body
  // coordinates. A dark outline keeps each silhouette distinct in a dive.
  void plane(Screen& s,const Basis& cam,Vec center,const Basis& body,bool ours) const {
    const Vec origin=camera(cam.local(center));
    if(origin.z<8) return;
    const Point focus=project(origin);
    if(!ours && (focus.x<-28 || focus.x>156 || focus.y<-28 || focus.y>156)) return;
    // Turn the three body arrows into camera directions once. Every
    // call to at() can then place a part by its distance along each
    // arrow. For example, at(0,0,3) is 3 m ahead of this plane's centre.
    const Vec wing=cam.local(body.right),up=cam.local(body.up),nose=cam.local(body.nose);
    auto at=[&](float x,float y,float z) {
      return project(origin+wing*x+up*y+nose*z);
    };
    const bool big=ours || origin.z<30;
    const int w=ours?1:0;
    const Point tip=at(0,.1f,2.9f),tail=at(0,.35f,-3.5f);
    if(ours) {
      // Propeller and small wheels below the lower wing.
      const float phase=float(ticks%17)*1.1f;
      const float dx=1.45f*cosf(phase),dy=1.45f*sinf(phase);
      line(s,at(dx,dy,3),at(-dx,-dy,3));
      for (int i=-1;i<=1;i+=2) {
        const auto hub=at(i*.93f,-1.6f,.9f);
        line(s,hub,at(i*.54f,-.38f,.74f));
        pixel::fill(s,hub.x-1,hub.y-1,3,4);
      }
    }
    struct Stroke { Point a,b; int width; };
    Stroke parts[9];
    int n=0;
    for(int i=0;i<2;++i) {
      const float height=i?-.48f:1.12f;
      const float width=i?4.05f:4.75f;
      parts[n++]={at(-width,height,1),at(width,height,1),w};
    }
    if(big) {
      for(int side=-1;side<=1;side+=2)
        for(int j=2;j<=3;++j) {
          const float x=side*(j+.28f);
          parts[n++]={at(x,-.48f,1),at(x,1.12f,1),0};
        }
    }
    parts[n++]={tip,tail,ours?2:big?1:0};
    parts[n++]={at(-1.53f,.21f,-3),at(1.53f,.21f,-3),w};
    parts[n++]={tail,at(0,1.34f,-3.2f),w};
    for(int i=0;i<n;++i) line(s,parts[i].a,parts[i].b,false,parts[i].width+1);
    for(int i=0;i<n;++i) line(s,parts[i].a,parts[i].b,true,parts[i].width);
    if(ours) {
      const Point head=at(0,.67f,-.76f);
      pixel::fill(s,head.x-2,head.y-2,5,5,false);
      pixel::fill(s,head.x-1,head.y-1,3,3);
      for(int side=-1;side<=1;side+=2) {
        const auto p=at(side*3.84f,1.12f,1);
        pixel::dot(s,p.x,p.y,false);
        if(kick) {
          const auto flare=at(side*1.55f,.45f,2.7f);
          pixel::fill(s,flare.x-1,flare.y-1,3,3);
          pixel::fill(s,flare.x,flare.y-4,1,8);
        }
      }
    }
  }

  static void bracket(Screen& s,Point p,int r,bool warning) {
    for (int side=-1;side<=1;side+=2) {
      const int x=p.x+r*side;
      pixel::fill(s,x-1,p.y-5,3,11,false);
      pixel::fill(s,x,p.y-4,1,9);
      for(int j=-1;j<=1;j+=2) {
        pixel::dot(s,x-side,p.y+4*j);
        pixel::dot(s,x-2*side,p.y+4*j);
      }
    }
    if(warning) {
      pixel::fill(s,p.x-4,p.y-16,9,10,false);
      pixel::text(s,p.x-2,p.y-15,"!");
    }
  }

  void effects(Screen& s,const Basis& cam) const {
    for(const auto& p:rounds) if(p.life) {
      const Vec pos=camera(cam.local(p.pos));
      if(pos.z<7) continue;
      const Vec tail=pos-cam.local(p.velocity)*.04f;
      if(tail.z>4) segment(s,tail,pos);
    }
    for(const auto& p:incoming) if(p.life) {
      const Vec pos=camera(cam.local(p.pos));
      if(pos.z<3) continue;
      const Point a=project(pos);
      const int r=pos.z<40?3:2;
      pixel::fill(s,a.x-r,a.y-r,2*r+1,2*r+1,false);
      for(int i=-r;i<=r;++i) {
        s.plot(a.x+i,a.y+r-(i<0?-i:i));
        s.plot(a.x+i,a.y-r+(i<0?-i:i));
      }
      s.plot(a.x,a.y);
    }
    for(const auto& b:fireballs) if (b.life) {
      const Vec pos=camera(cam.local(b.pos));
      if (pos.z<8) continue;
      const auto middle=project(pos);
      const int age=33-b.life;
      for(int i=0;i<16;++i) {
        const float radius=float(age+2)*(14+i*19%27)/pos.z;
        const float x=ring(i*13+8)*radius,y=ring(i*13)*radius+age*age/125.f;
        const int r=age<10 ? 2 : age<21 ? 1 : 0;
        pixel::fill(s,middle.x+int(x)-r,middle.y+int(y)-r,2*r+1,2*r+1);
      }
    }
  }

  static void pointer(Screen& s,Vec relative) {
    // For a contact astern, show the shortest horizontal turn first.
    float x=relative.x,y=-relative.y;
    if(relative.z<=0) x=copysignf(fabsf(x)-relative.z+.01f,x);
    const float size=fabsf(x)+fabsf(y);
    if(size<.01f) return;
    x/=size; y/=size;
    // Extend a ray toward the enemy. The smaller scale reaches a side
    // or a top/bottom edge first and keeps the arrow inside the display.
    const float k=fminf(56/(fabsf(x)+.001f),(y<0?42:58)/(fabsf(y)+.001f));
    int u=64+int(k*x),v=60+int(k*y);
    // Follow the perimeter around the radar and the case corners.
    if(u>83 && v<44) {
      if(u-83<44-v) u=83;
      else v=44;
    }
    if(v>111) u=int(bound(float(u),12,115));
    const float m=5.f/sqrtf(x*x+y*y);
    const Point tip={u+int(x*m),v+int(y*m)};
    pixel::fill(s,u-5,v-5,11,11,false);
    for(int sign=-1;sign<=1;sign+=2)
      line(s,tip,{u+int((-x*.37f+y*sign*.65f)*m),v+int((-y*.37f-x*sign*.65f)*m)});
    line(s,tip,{u-int(x*m),v-int(y*m)});
  }

  // Heading-up radar. An enemy pip gets a caret above or below it once
  // its altitude differs by more than five metres.
  static Point contact(Vec relative) {
    const float d=sqrtf(relative.x*relative.x+relative.z*relative.z);
    const float scale=bound(d*.115f,6,10)/(d+.001f);
    return {106+int(roundf(relative.x*scale)),21-int(roundf(relative.z*scale))};
  }
  void radar(Screen& s) const {
    const Basis level(yaw,0,0);
    for(int i=-18;i<=18;++i) for(int j=-18;j<=18;++j) {
      const int r=i*i+j*j;
      if(r<=324) pixel::dot(s,106+i,21+j,r>=242 && r<273);
    }
    line(s,{104,22},{106,18});
    line(s,{106,18},{108,22});
    for(auto& a:foes) if(a.life) {
      // Use yaw alone for this overhead view. Banking the plane then
      // leaves the radar level, with straight ahead at the top.
      const auto q=contact(level.local(a.pos));
      pixel::fill(s,q.x-1,q.y-1,3,3);
      const int sign=a.pos.y>5 ? -1 : a.pos.y<-5 ? 1 : 0;
      if(sign) {
        s.plot(q.x-1,q.y+sign*3);
        s.plot(q.x,q.y+sign*4);
        s.plot(q.x+1,q.y+sign*3);
      }
    }
  }

  void hud(Screen& s) const {
    char label[16];
    pixel::fill(s,0,0,81,14,false);
    // Three remaining hull marks and points.
    for(int i=0;i<3;++i) {
      const int x=12+10*i;
      if (i>=hull) {
        pixel::fill(s,x-2,6,5,1);
        continue;
      }
      pixel::fill(s,x-2,3,2,1);
      pixel::fill(s,x+1,3,2,1);
      for(int k=0;k<5;++k) {
        const int r=smaller(3,4-k);
        pixel::fill(s,x-r,4+k,2*r+1,1);
      }
    }
    snprintf(label,sizeof label,"%05d",kills*100);
    pixel::text(s,43,3,label);
    radar(s);
    // A broken sight leaves the actual target visible underneath.
    for(int side=-1;side<=1;side+=2) {
      for(int axis=0;axis<2;++axis) {
        const int x=64+(axis ? side*6:0), y=60+(axis?0:side*6);
        pixel::fill(s,x-(axis?2:1),y-(axis?1:2),axis?5:3,axis?3:5,false);
        pixel::fill(s,x-(axis?1:0),y-(axis?0:1),axis?3:1,axis?1:3);
      }
    }
    s.plot(64,60);
    if(damage>56 && damage%10<7) {
      for (int x=0;x<128;++x) {
        s.pixels[128*7+x]^=0x66;
        s.pixels[128*9+x]^=0x88;
      }
    }
    bool underFire=false;
    for(const auto& a:foes) underFire|=a.life && a.charge;
    for(const auto& p:incoming) {
      if (!p.life) continue;
      const Vec closing=p.velocity-Basis(yaw,pitch,0).nose*23;
      underFire|=p.pos.dot(closing)<0 && p.pos.lengthSquared()<100*100;
    }
    if(hit || damage>53 || underFire) {
      pixel::fill(s,39,112,50,11);
      pixel::center(s,114,damage>53?"HIT!":underFire?"DODGE!":"+100",1,false);
    }
  }

  void fly(Screen& s) const {
    // Follow less than half of the roll with the camera. This lets us
    // see both the wing tilt against the screen and the horizon turning.
    const Basis cam(yaw,pitch,bank*.47f);
    terrain(s,cam);
    for(auto& a:foes) if(a.life) {
      const Vec v=camera(cam.local(a.pos));
      if(v.z<=8) continue;
      const Point p=project(v);
      plane(s,cam,a.pos,Basis(a.yaw,a.pitch,a.bank),false);
      bracket(s,p,smaller(24,4+int(365/v.z)),a.charge>0);
    }
    effects(s,cam);
    plane(s,cam,{},Basis(yaw,pitch,bank),true);
    for(auto& a:foes) if(a.life) {
      const Vec relative=cam.local(a.pos),q=camera(relative);
      if(q.z>8) {
        const Point p=project(q);
        if(p.x>=8 && p.x<=119 && p.y>=18 && p.y<=116 &&
           !(p.x>=85 && p.y<43) && !(p.y>76 && p.y<110 && p.x>38 && p.x<90)) continue;
      }
      pointer(s,relative);
    }
    hud(s);
  }

  void card(Screen& s) const {
    const bool title=view==View::Title;
    pixel::center(s,7,"DOGFIGHT",2);
    if(title) {
      const Basis cam(0,.12f,-.14f);
      for(int side=-1;side<=1;side+=2) {
        for(int i=0;i<3;++i) {
          const int x=64+side*(36+6*i);
          pixel::fill(s,x-7,41+(i-1)*8-side*5,14-3*i,1);
        }
      }
      plane(s,cam,cam.up*6.2f-cam.nose*1.8f,Basis(-.42f,.16f,-.46f),true);
      pixel::text(s,9,72,"TILT TO TURN");
      pixel::text(s,9,82,"PULL BACK TO CLIMB");
      pixel::text(s,9,92,"TAP TO FIRE");
    } else {
      char text[24];
      pixel::center(s,33,"SHOT DOWN");
      snprintf(text,sizeof text,"%d PTS",kills*100);
      pixel::center(s,50,text,2);
      snprintf(text,sizeof text,"%d PLANES",kills);
      pixel::center(s,78,text);
      snprintf(text,sizeof text,"%lu SEC AIRBORNE",(unsigned long)(ticks/50));
      pixel::center(s,90,text);
    }
    pixel::fill(s,14,105,100,15);
    pixel::center(s,109,title?"TAP TO START":"TAP TO RETRY",1,false);
  }

 public:
  const char* name() const override { return "DOGFIGHT"; }
  void begin() override { view=View::Title; refresh=true; kick=0; ticks=0; }
  void update(const Frame& f,Screen& s) override {
    bool draw=refresh || f.redraw;
    refresh=false;
    if(view!=View::Fly) {
      if(f.tapReleased) {
        start();
        f.play(Cue::Go);
        draw=true;
      }
    } else {
      if(f.tapReleased && !impact) volley=9;
      // The display can take a different time to draw each frame. Spend
      // elapsed time in 20 ms steps and keep the remainder for next time.
      // Starting with 47 ms gives two updates and 7 ms left. Limit catch-up
      // after a stall, then draw just once after all the steps.
      debt+=f.deltaMs<160 ? f.deltaMs : 160;
      while(debt>=tickMs) {
        debt-=tickMs;
        draw=true;
        if(impact) {
          if(!--impact) {
            view=View::Result;
            f.play(Cue::Fall);
            if(kills) reportScore(kills*100);
            break;
          }
          --damage;
        } else physics(f);
      }
    }
    if(!draw) return;
    s.clear();
    if(view==View::Fly) fly(s);
    else card(s);
    for(int y=0;y<15;++y)
      for(int x=0;x<bezel::inset(y);++x) {
        pixel::dot(s,x,y,false); pixel::dot(s,127-x,y,false);
        pixel::dot(s,x,127-y,false); pixel::dot(s,127-x,127-y,false);
      }
  }
};
