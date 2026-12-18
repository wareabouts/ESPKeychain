#pragma once
#include "Pixel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// A banked chase camera. One closed spline drives the minimap, the
// projected road, cornering forces and the three computer-controlled cars.
class Racing final : public keychain::Game {
  using Screen = keychain::Screen;
  enum class View { Title, Play, Pause, Result };
  struct Point { float x, y; };
  struct Rival { float travel, lateral, speed; };
  static constexpr int laps = 3, sections = 13, lapLength = 64*sections;
  static constexpr int finish = laps*lapLength, tickMs = 16, horizon = 54;
  View view;
  Rival rivals[3];
  float travel, speed, lateral, steer, pedal, bank;
  uint32_t elapsed;
  int debt, impact;
  bool repaint;
  uint8_t outline[4][36] = {};

  static float limit(float x, float lo, float hi) {
    return x < lo ? lo : x > hi ? hi : x;
  }
  static float input(float g) {
    float amount = limit((fabsf(g)-.04f)/.34f,0,1);
    return g<0 ? -amount : amount;
  }

  // Coordinates in tens of metres. Interpolate a new knot every 64 m
  // of course progress. Positive Y runs down the little map.
  static Point track(float d) {
    static constexpr Point knots[sections] = {
      {14,3},{21,3},{28,4},{31,10},{27,15},{29,21},{24,26},
      {17,25},{13,20},{7,22},{3,17},{5,10},{8,4}
    };
    const int segment = int(d/64);
    const float t = d/64-segment;
    const int i = segment%sections;
    const Point a=knots[(i+sections-1)%sections], b=knots[i],
                c=knots[(i+1)%sections], e=knots[(i+2)%sections];
    auto curve=[t](float a,float b,float c,float e) {
      return 10*b+5*t*((c-a)+t*((2*a-5*b+4*c-e)+t*(3*(b-c)+e-a)));
    };
    return {curve(a.x,b.x,c.x,e.x),curve(a.y,b.y,c.y,e.y)};
  }

  struct Camera {
    Point origin, right;
    explicit Camera(float d) : origin(track(d)) {
      const Point a=track(d+lapLength-6), b=track(d+6);
      const float dx=b.x-a.x,dy=b.y-a.y;
      const float scale=1/sqrtf(dx*dx+dy*dy);
      // Clockwise rotation in map space gives the driver's right.
      right={-dy*scale,dx*scale};
    }
    float offset(float d) const {
      const Point p=track(d);
      return (p.x-origin.x)*right.x+(p.y-origin.y)*right.y;
    }
  };

  int place() const {
    int rank=1;
    for(const auto& car:rivals)
      if(car.travel>travel || car.travel>=finish) ++rank;
    return rank;
  }

  void race() {
    view=View::Play;
    travel=speed=lateral=steer=pedal=bank=0;
    rivals[0]={19,-2.6f,0};
    rivals[1]={48, 2.6f,0};
    rivals[2]={82, 0,0};
    elapsed=debt=impact=0;
  }

  void step(float wheel) {
    constexpr float dt=tickMs*.001f;
    const Camera camera(travel);
    const float bend=camera.offset(travel+20)*(2.f/400);
    const bool gravel=fabsf(lateral)>4.5f;
    speed=limit(speed+dt*(pedal*(pedal<0?34:20)-1.4f),0,48);
    if(gravel && speed>21) speed-=dt*48;
    steer+=(wheel-steer)*.19f;
    // Turning pushes the car to the outside. Lift or brake on tight bends.
    const float drift=limit(bend*speed*speed*.095f,-8,8);
    // Let the camera lean into steering and sustained cornering, then
    // level out with a short lag when the player straightens or stops.
    const float lean=.135f*steer*limit(speed/18,0,1)+.011f*drift;
    bank+=(lean-bank)*.13f;
    lateral=limit(lateral+dt*(steer*14*limit(speed/14,0,1)-drift),-6.2f,6.2f);
    travel+=dt*speed;
    elapsed+=tickMs;
    if(impact) --impact;

    for(int i=0;i<3;++i) {
      auto& car=rivals[i];
      if(car.travel>=finish) continue;
      const float target=28+3*i;
      car.speed=limit(car.speed+dt*14,0,target);
      car.travel+=car.speed*dt;
      const int phase=(int(car.travel)+52)%208;
      car.lateral=(i==0?-2.6f:i==1?2.6f:0)+(abs(phase-104)-52)*.012f;
      // Slow a rear-end impact and nudge the player toward the open lane.
      const float ahead=distanceTo(car);
      if(!impact && ahead<4 && speed>car.speed &&
         fabsf(lateral-car.lateral)<2.15f) {
        speed=car.speed*.72f;
        lateral=limit(lateral+(lateral<car.lateral?-1.f:1.f),-6.2f,6.2f);
        impact=30;
      }
    }
    if(travel>=finish) {
      travel=finish;
      view=View::Result;
      reportScore(elapsed);
    }
  }

  float distanceTo(const Rival& car) const {
    float ahead=car.travel-travel;
    while(ahead<0) ahead+=lapLength;
    while(ahead>=lapLength) ahead-=lapLength;
    return ahead;
  }

  // Each station is a cross-section of the track in metres. Build the
  // horizontal axes and the elevation curve once, outside the frame loop.
  static constexpr int spacing=4, stations=lapLength/spacing, perKnot=stations/sections;
  struct Station { Point center, right; float height; };
  Station course[stations];

  void buildCourse() {
    static constexpr int heights[sections]={0,1,7,4,-2,2,6,3,5,0,-4,0,4};
    for(int i=0;i<stations;++i) {
      const int knot=i/perKnot;
      const float t=float(i%perKnot)/perKnot;
      const Camera basis(i*spacing);
      const int h=heights[knot], next=heights[(knot+1)%sections];
      course[i]={basis.origin,basis.right,h+(next-h)*t*t*(3-2*t)};
    }
  }

  struct Pixel { int x,y; };
  struct Viewpoint {
    Point origin,right;
    float height,grade,bank,side;

    // Forward depth is the distance along the camera axis. A roadside
    // object and its shadow share the same perspective divide.
    Pixel project(const Station& p,float lane,float up=0) const {
      const float dx=p.center.x+lane*p.right.x-origin.x;
      const float dy=p.center.y+lane*p.right.y-origin.y;
      const float ahead=dx*right.y-dy*right.x;
      const float scale=90.f/(9+limit(ahead,-7,200));
      const float x=(dx*right.x+dy*right.y-side)*scale;
      const float y=(height-p.height+grade*ahead-up)*scale;
      return {int(64.5f+x+bank*(y-55)),int(horizon+.5f+y-bank*x)};
    }
  };

  Viewpoint chase() const {
    const int n=int(travel/spacing);
    const float t=travel/spacing-n;
    const Station& a=course[n%stations];
    const Station& b=course[(n+1)%stations];
    const Station& c=course[(n+stations-1)%stations];
    const Station& d=course[(n+2)%stations];
    const float grade=((b.height-c.height)*(1-t)+(d.height-a.height)*t)/(2*spacing);
    const Camera axis(travel);
    // Look slightly into the next curve. Bank around the car so its
    // bumper stays steady while the landscape rotates around it.
    const float corner=limit(axis.offset(travel+16)/16,-.32f,.32f);
    const float moving=limit(speed/18,0,1);
    const float yaw=corner*.65f+steer*.09f*moving;
    const float scale=1/sqrtf(1+yaw*yaw);
    const Point r=axis.right;
    const Point right={(r.x-yaw*r.y)*scale,(r.y+yaw*r.x)*scale};
    return {axis.origin,right,5.5f+a.height+t*(b.height-a.height),grade,bank,lateral*.75f};
  }

  static void line(Screen& s,Pixel a,Pixel b,bool ink=true) {
    const int dx=abs(b.x-a.x),dy=-abs(b.y-a.y);
    int err=dx+dy;
    for(;;) {
      pixel::dot(s,a.x,a.y,ink);
      if(a.x==b.x && a.y==b.y) return;
      const int e=2*err;
      if(e>=dy) { err+=dy; a.x+=a.x<b.x?1:-1; }
      if(e<=dx) { err+=dx; a.y+=a.y<b.y?1:-1; }
    }
  }

  static void span(Screen& s,int y,int x,int end,bool ink) {
    if(unsigned(y)>=128) return;
    if(x>end) { int tmp=x; x=end; end=tmp; }
    if(x<0) x=0;
    if(end>127) end=127;
    uint8_t* row=s.pixels+(y>>3)*128;
    const uint8_t bit=1u<<(y&7);
    if(ink) for(;x<=end;++x) row[x]|=bit;
    else for(;x<=end;++x) row[x]&=~bit;
  }

  // Scan-convert a strip between consecutive cross-sections. The black
  // road surface masks more distant scenery when the car crests a hill.
  static void triangle(Screen& s,Pixel a,Pixel b,Pixel c,bool ink) {
    auto order=[](Pixel& p, Pixel& q) {
      if(p.y>q.y) { Pixel tmp=p; p=q; q=tmp; }
    };
    order(a,b); order(b,c); order(a,b);
    if(a.y==c.y || a.y>=128 || c.y<0) return;
    auto at=[](Pixel p,Pixel q,int y) {
      return p.x+(y-p.y)*(q.x-p.x)/(q.y-p.y);
    };
    for(int y=a.y<0?0:a.y; y<c.y && y<128; ++y)
      span(s,y,at(a,c,y),y<b.y?at(a,b,y):at(b,c,y),ink);
  }
  static void strip(Screen& s,Pixel a,Pixel b,Pixel c,Pixel d,bool ink) {
    triangle(s,a,b,c,ink);
    triangle(s,c,b,d,ink);
  }

  static void skyline(Screen& s,const Viewpoint& v) {
    // One complete heading turn scrolls exactly one 512 px panorama.
    // Quantize the ridges to reduce traffic on the OLED's shared I2C bus.
    const int heading=int(atan2f(-v.right.x,v.right.y)*(512.f/6.2831853f));
    const int base=horizon+int(90*v.grade);
    constexpr int ridge[]={6,11,16,9,13,7,5,10,8,4,7,12,15,9,18,10};
    for(int x=0;x<128;++x) {
      const int ground=base+int(v.bank*(64-x));
      const int az=(x+heading+int(v.bank*(109-ground))+512)&511;
      const int i=az/16;
      const int h=(ridge[i&15]*(16-az%16)+ridge[(i+1)&15]*(az%16))/16;
      const int top=ground-h;
      const int sun=az-77;
      if(abs(sun)<=11) for(int y=-11;y<11;++y) {
        if(y>=1 && y%3==1)continue;
        if(y*y+sun*sun<=121 && ground-16+y<top-1) s.plot(x,ground-16+y);
      }
      s.plot(x,top);
      if(h>12 && az%16<10) pixel::fill(s,x,top,1,(h-10)/2);
      if((az&3)==0 && h>8) s.plot(x,top+4);
      s.plot(x,ground);
    }
  }

  static void pine(Screen& s,Pixel foot,Pixel top) {
    const int h=foot.y-top.y;
    if(h<3 || top.y>127 || foot.x< -h/2 || foot.x>127+h/2)return;
    line(s,top,foot);
    for(int y=0;y<h*4/5;++y) {
      int x=top.x+(foot.x-top.x)*y/h;
      int r=y/3-(y>h/2?h/16:0);
      span(s,top.y+y,x-r,x+r,true);
      if(r>3 && (y&3)==2) span(s,top.y+y,x,x+r-1,false);
    }
  }

  // A sign on the outside of a tight bend points to its exit.
  static void chevron(Screen& s,Pixel foot,Pixel top,int dir) {
    const int r=(foot.y-top.y)/3;
    if(r<2 || top.x< -r || top.x>=128+r) return;
    line(s,foot,top);
    pixel::fill(s,top.x-r,top.y-r,2*r+1,2*r+1);
    for(int i=1-r;i<r;++i) {
      const int mid=top.x+dir*(r/2-abs(i));
      span(s,top.y+i,mid,mid-dir*(1+r/4),false);
    }
  }

  static void sportsCar(Screen& s,int x,int y,int yaw=0,bool braking=false) {
    using namespace pixel;
    // Offset the roof and front axle in the steering direction. The dark
    // silhouette separates the fenders and rear glass from the lane lines.
    fill(s,x-14,y-9,29,13,false);
    fill(s,x+yaw-11,y-18,23,12,false);
    const int roof=x+yaw;
    // A foreshortened flank and front wheel become visible in a turn.
    if(abs(yaw)>1) {
      const int side=yaw<0?-1:1;
      const int front=roof+side*10,rear=x+side*12;
      strip(s,{rear,y-8},{rear,y},{front,y-12},{front,y-6},true);
      line(s,{rear,y-2},{front,y-8},false);
      fill(s,front-1,y-9,3,5);
      fill(s,front,y-8,1,3,false);
      line(s,{roof+side*6,y-16},{front,y-12});
    }
    span(s,y-16,roof-6,roof+6,true);
    for(int i=0;i<7;++i) {
      const int mid=roof-yaw*i/8, w=7+i/2;
      span(s,y-15+i,mid-w,mid+w,true);
      if(i>0&&i<6) {
        span(s,y-15+i,mid-w+2,mid+w-2,false);
        dot(s,mid+4-i,y-15+i);
      }
    }
    for(int side=-1;side<=1;side+=2) {
      line(s,{roof+side*7,y-15},{x+side*12,y-8});
      fill(s,x+side*11-1,y-6,3,9);
      fill(s,x+side*11-1,y-3,3,2,false);
      fill(s,x+side*11-1,y-1,3,1,false);
      const int lamp=x+side*7;
      fill(s,lamp-2,y-5,4,2);
      if(braking) fill(s,lamp-2,y-6,5,4);
      else fill(s,lamp,y-5,1,2,false);
    }
    fill(s,x-13,y-8,27,2);
    fill(s,x-11,y-1,23,1);
    fill(s,x-2,y-4,5,2);
    fill(s,x-6,y+1,3,1); fill(s,x+4,y+1,3,1);
  }

  static void rivalCar(Screen& s,const Viewpoint& v,const Station& p,float offset) {
    const Pixel a=v.project(p,offset-1.1f),b=v.project(p,offset+1.1f);
    const int x=(a.x+b.x)/2,y=(a.y+b.y)/2;
    const int r=1+abs(b.x-a.x)/2;
    const int angle=int((p.right.y*v.right.x-p.right.x*v.right.y)*r);
    if(x< -2*r || x>=128+2*r || y>135)return;
    using namespace pixel;
    fill(s,x-r-1,y-r-2,2*r+3,r+4,false);
    fill(s,x-r,y-r/2-1,2*r+1,2+r/2);
    fill(s,x+angle-r/2,y-r,2*(r/2)+1,r/2+1);
    if(r>3) {
      fill(s,x+angle-r/2+1,y-r+1,2*(r/2)-1,r/2-1,false);
      fill(s,x-r+1,y-r/2,2,r/3,false);
      fill(s,x+r-2,y-r/2,2,r/3,false);
    }
  }

  void road(Screen& s) const {
    const Viewpoint v=chase();
    skyline(s,v);
    const int here=int(travel/spacing);
    int last=here+1;
    // Stop at a turn that faces back toward the camera.
    while(last<here+32) {
      const Point r=course[last%stations].right;
      if(v.right.x*r.x+v.right.y*r.y<.12f) break;
      ++last;
    }
    const float traffic[]={distanceTo(rivals[0]),distanceTo(rivals[1]),distanceTo(rivals[2])};
    struct Slice { Pixel left,right; };
    auto slice=[&](const Station& p) {
      return Slice{v.project(p,-5.5f),v.project(p,5.5f)};
    };
    auto across=[](Slice edge,int part) {
      return Pixel{edge.left.x+(edge.right.x-edge.left.x)*part/32,
                   edge.left.y+(edge.right.y-edge.left.y)*part/32};
    };
    Slice farEdge=slice(course[last%stations]);
    for(int n=last-1;n>=here-1;--n) {
      const int index=(n+stations)%stations;
      const Station& p=course[index];
      Slice edge=slice(p);
      strip(s,edge.left,edge.right,farEdge.left,farEdge.right,false);
      if(index==0) {
        for(int j=0;j<16;++j) {
          const int a=2*j;
          Pixel l=across(edge,a),r=across(edge,a+2);
          Pixel f=across(farEdge,a),g=across(farEdge,a+2);
          Pixel m={(l.x+f.x)/2,(l.y+f.y)/2},k={(r.x+g.x)/2,(r.y+g.y)/2};
          if(j&1)strip(s,l,r,m,k,true);
          else strip(s,m,k,f,g,true);
        }
      }
      const Point forward=course[(index+3)%stations].right;
      const float turn=p.right.x*forward.y-p.right.y*forward.x;
      for(int side=0;side<2;++side) {
        const Pixel a=side?edge.right:edge.left,b=side?farEdge.right:farEdge.left;
        line(s,a,b);
        const int kerb=side?30:2;
        if(n&1) strip(s,a,across(edge,kerb),b,across(farEdge,kerb),true);
        if((index&3)<2) {
          const int lane=side?21:11;
          line(s,across(edge,lane),across(farEdge,lane));
        }
        const int sign=side?1:-1;
        const int ahead=n-here;
        if(ahead<=13 && !(index%4) && sign*turn<-.24f)
          chevron(s,v.project(p,sign*7),v.project(p,sign*7,2.4f),-sign);
        else if(ahead<=16 && index%8==side*4+2)
          pine(s,v.project(p,sign*9),v.project(p,sign*9,5));
        else if(ahead<=10 && index%3==1) {
          const Pixel foot=v.project(p,sign*6.2f),tip=v.project(p,sign*6.2f,1.15f);
          line(s,foot,tip);
          if(foot.y-tip.y>4)pixel::fill(s,tip.x-1,tip.y,3,2);
        }
      }
      for(int i=0;i<3;++i) {
        const float d=travel+traffic[i];
        if(rivals[i].travel>=finish || d<n*spacing || d>=(n+1)*spacing)continue;
        const Camera axis(d);
        const Station car={axis.origin,axis.right,
          p.height+(d/spacing-n)*(course[(index+1)%stations].height-p.height)};
        rivalCar(s,v,car,rivals[i].lateral);
      }
      farEdge=edge;
    }
    const int x=64+int(lateral*2.5f);
    sportsCar(s,x,109,int(steer*9),pedal<0);
    if(impact || (fabsf(lateral)>4.5f && speed>5)) {
      for(int i=0;i<14;++i) {
        const int dx=(i*17+int(travel))%13;
        s.plot(x+(i%2?1:-1)*(6+dx),112+(i*9+int(travel))%15);
      }
    }
  }

  // Cache the outline in OLED pages. Offset the rival dots across the
  // course so side-by-side cars remain distinct even on this tiny map.
  void buildMap() {
    for(int d=0;d<lapLength;d+=4) {
      Point p=track(d);
      int x=int(.5f+p.x/10), y=int(.5f+p.y/10);
      outline[y/8][x]|=1u<<(y%8);
    }
  }
  void map(Screen& s) const {
    using namespace pixel;
    for(int i=0;i<4;++i)
      memcpy(s.pixels+i*128+92,outline[i],sizeof outline[i]);
    for(const auto& car:rivals) {
      const Camera marker(car.travel);
      const int x=int(92+marker.origin.x/10+marker.right.x*car.lateral*.7f);
      const int y=int(marker.origin.y/10+marker.right.y*car.lateral*.7f);
      fill(s,x-1,y-1,4,4,false);
      fill(s,x,y,2,2);
    }
    Point p=track(travel);
    const int x=int(92.5f+p.x/10),y=int(.5f+p.y/10);
    for(int i=-2;i<=2;++i) {
      fill(s,x+i,y-2+abs(i),1,5-2*abs(i),false);
      s.plot(x+i,y+2-abs(i));
      s.plot(x+i,y-2+abs(i));
    }
  }

  static void timeText(char* out,size_t size,uint32_t ms) {
    snprintf(out,size,"%02u:%02u.%02u",unsigned(ms/60000),unsigned(ms/1000%60),unsigned(ms/10%100));
  }
  void hud(Screen& s) const {
    using namespace pixel;
    char label[24];
    fill(s,0,0,92,23,false);
    snprintf(label,sizeof label,"LAP %d/%d",int(travel)/lapLength+1,laps);
    text(s,2,2,label);
    snprintf(label,sizeof label,"POS %d/4",place());
    text(s,2,14,label);
    snprintf(label,sizeof label,"%03d KMH",int(speed*3.6f));
    text(s,47,2,label);
    snprintf(label,sizeof label,"%02u:%02u",unsigned(elapsed/60000),unsigned(elapsed/1000%60));
    text(s,59,14,label);
    map(s);
    fill(s,92,107,36,21,false);
    text(s,94,109,"G"); text(s,94,119,"B");
    for(int i=0;i<2;++i) {
      const int y=110+10*i;
      const int amount=int(22*limit(i?-pedal:pedal,0,1)+.5f);
      fill(s,101,y-2,25,1); fill(s,101,y+6,25,1);
      fill(s,101,y-2,1,9); fill(s,126,y-2,1,9);
      fill(s,103,y,amount,5);
    }
  }

  void draw(Screen& s) const {
    using namespace pixel;
    s.clear();
    if(view==View::Play || view==View::Pause) {
      road(s);
      hud(s);
      if(view==View::Pause) {
        fill(s,8,40,112,47,false);
        fill(s,10,42,108,17);
        center(s,44,"PAUSED",2,false);
        center(s,64,"TAP TO RESUME");
        center(s,76,"DOUBLE TO RESTART");
      }
      return;
    }
    const bool title=view==View::Title;
    fill(s,2,2,124,21);
    center(s,6,title?"RACING":"FINISH!",2,false);
    if(title) {
      skyline(s,{{0,0},{0,1},0,0,0,0});
      sportsCar(s,64,51);
      center(s,61,"TILT TO STEER");
      center(s,73,"FORWARD - GAS");
      center(s,85,"BACK - BRAKE");
      center(s,97,"TAP TO PAUSE");
    } else {
      char label[24];
      snprintf(label,sizeof label,"POS %d/4",place());
      center(s,36,label,2);
      timeText(label,sizeof label,elapsed);
      center(s,61,label,2);
      center(s,86,"3 LAPS COMPLETE");
    }
    fill(s,16,109,96,15);
    center(s,113,title?"TAP TO RACE":"TAP TO RETRY",1,false);
  }

 public:
  const char* name() const override { return "Racing"; }
  void begin() override {
    buildCourse();
    buildMap();
    race();
    view=View::Title;
    repaint=true;
  }
  void update(const keychain::Frame& f, Screen& s) override {
    if(f.tapReleased || f.doubleTap) {
      if(view==View::Title || view==View::Result || f.doubleTap) race();
      else view=view==View::Play?View::Pause:View::Play;
      repaint=true;
    } else if(view==View::Play) {
      // Bound catch-up work after an unusually slow frame. Keep all of
      // its time on the race clock so a stall cannot improve a record.
      const uint32_t advance=f.deltaMs<160 ? f.deltaMs : 160;
      elapsed+=f.deltaMs-advance;
      debt+=int(advance);
      if(debt>=tickMs) {
        pedal=input(-f.gravityY);
        const float wheel=input(f.gravityX);
        while(debt>=tickMs && view==View::Play) {
          debt-=tickMs;
          step(wheel);
        }
        repaint=true;
      }
    }
    if(repaint || f.redraw) draw(s);
    repaint=false;
  }
};
