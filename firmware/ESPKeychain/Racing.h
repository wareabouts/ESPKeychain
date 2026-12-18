#pragma once
#include "Pixel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// A fixed-height chase camera. One closed spline drives the minimap, the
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
  float travel, speed, lateral, steer, pedal;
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
    travel=speed=lateral=steer=pedal=0;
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

  static void mountains(Screen& s) {
    // Striped setting sun and a snow line. Keep the distant pixels still
    // so the display driver can skip them as the road moves.
    for(int y=-10;y<=10;++y) {
      if(y>0 && y%3==1) continue;
      for(int x=-10;x<=10;++x) if(x*x+y*y<=100) s.plot(74+x,38+y);
    }
    constexpr int ridge[]={41,38,31,39,35,42,48,41,45,46,42,39,43,36,41,35,42};
    for(int x=0;x<128;++x) {
      int i=x/8;
      int y=(ridge[i]*(8-x%8)+ridge[i+1]*(x%8))/8;
      pixel::fill(s,x,y,1,horizon-y,false);
      s.plot(x,y);
      if(y<40 && x%8<5) pixel::fill(s,x,y,1,1+(40-y)/2);
      if(y<44 && (x&3)==0) s.plot(x,y+5);
    }
    pixel::fill(s,0,horizon-1,128,1);
  }

  static void pine(Screen& s,int x,int y,int h) {
    pixel::fill(s,x,y-h,1,h);
    for(int i=0;i<h-2;++i) {
      int r=i/4-(i>h/2?1:0);
      pixel::fill(s,x-r,y-h+i,2*r+1,1);
    }
  }

  static void sportsCar(Screen& s,int x,int y,bool braking=false) {
    using namespace pixel;
    // Roof, rear glass, wing, tail lamps, bumper and tires.
    fill(s,x-13,y-9,27,12,false);
    fill(s,x-8,y-14,17,6,false);
    fill(s,x-6,y-13,13,1);
    for(int i=0;i<4;++i) {
      s.plot(x-6-i,y-12+i); s.plot(x+6+i,y-12+i);
      s.plot(x+3-i,y-12+i);
    }
    fill(s,x-12,y-8,25,2);
    fill(s,x-11,y-6,2,7); fill(s,x+10,y-6,2,7);
    fill(s,x-9,y-1,19,1);
    fill(s,x-3,y-4,7,2);
    for(int side=-1;side<=1;side+=2) {
      int lamp=x+side*7;
      fill(s,lamp-1,y-5,3,2);
      if(braking) fill(s,lamp-2,y-5,5,3);
      fill(s,x+side*9-1,y+1,3,1);
    }
  }

  void road(Screen& s) const {
    using namespace pixel;
    const Camera camera(travel);
    // A row's distance is reciprocal in screen height below the horizon.
    // Reuse the same row projection for the passing scenery and traffic.
    int center[128]={};
    int previous=0, lastX=0;
    for(int y=horizon+4;y<128;++y) {
      const int size=y-horizon;
      const float d=travel+495.f/size-9;
      const int section=int(d+lapLength);
      int x=64+int((camera.offset(d+lapLength)-lateral*.75f)*size/5.5f);
      center[y]=x;
      const int kerb=1+size/11;
      for(int side=-1;side<=1;side+=2) {
        const int edge=x+side*size;
        // Join distant kerbs across rows even at the tightest hairpins.
        int dx=y==horizon+4 ? 0 : x-lastX+side;
        fill(s,dx<0?edge:edge-dx,y,1+abs(dx),1);
        if((section/5)&1) fill(s,edge-kerb/2,y,kerb,1);
        if(size>8 && (section/10)&1) fill(s,x+side*size/3,y,1+size/34,1);
        if(size>11 && section/13!=previous) {
          const int tree=x+side*(size*3/2+3);
          if(tree>-8 && tree<136) pine(s,tree,y,size*2/3);
        }
      }
      if(section%lapLength<2) {
        const int tile=1+size/7;
        for(int i=-7;i<7;++i)
          if((i+section)&1) fill(s,x+i*tile,y,tile,1);
      }
      previous=section/13;
      lastX=x;
    }

    // Farther cars are painted first, including lapped traffic.
    int row[3]={};
    for(int i=0;i<3;++i) {
      if(rivals[i].travel>=finish) continue;
      const float gap=distanceTo(rivals[i]);
      if(gap<120) row[i]=horizon+int(495/(gap+9));
    }
    for(int y=horizon+4;y<128;++y) for(int i=0;i<3;++i) {
      if(row[i]!=y) continue;
      const int size=y-horizon,r=1+size/5;
      const int x=center[y]+int(rivals[i].lateral*size/5.5f);
      fill(s,x-r-1,y-r-2,2*r+3,r+4,false);
      fill(s,x-r,y-r/2-1,2*r+1,2+r/2);
      fill(s,x-r/2,y-r,2*(r/2)+1,r/2+1);
      if(r>3) {
        fill(s,x-r/2+1,y-r+1,2*(r/2)-1,r/2-1,false);
        fill(s,x-r+1,y-r/2,2,r/3,false);
        fill(s,x+r-2,y-r/2,2,r/3,false);
      }
    }
    const int x=64+int(lateral*2.5f);
    sportsCar(s,x,109,pedal<0);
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
      mountains(s);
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
      mountains(s);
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
