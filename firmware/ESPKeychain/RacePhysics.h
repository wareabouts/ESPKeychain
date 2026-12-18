#pragma once
#include "RaceTracks.h"
#include <math.h>
#include <stdint.h>

// The ground plane is X,Z. Positions and velocity are in metres and m/s.
// The racing line is used for lap timing, road contact and computer drivers.
namespace race {
inline float clamp(float v,float lo,float hi) { return v<lo?lo:v>hi?hi:v; }
struct Vec {
  float x,z;
  Vec operator+(Vec b) const { return {x+b.x,z+b.z}; }
  Vec operator-(Vec b) const { return {x-b.x,z-b.z}; }
  Vec operator*(float k) const { return {x*k,z*k}; }
  float dot(Vec b) const { return x*b.x+z*b.z; }
  Vec right() const { return {-z,x}; }
  float length() const { return sqrtf(dot(*this)); }
  Vec unit() const { return *this*(1.f/length()); }
};

struct Station {
  Vec center,forward;
  float height, distance, length;
};
struct Contact {
  int index;
  float distance, side, height, grade;
};

struct Track {
  static constexpr int knots=16, samples=12, count=knots*samples;
  Station points[count];
  float length;
  unsigned id;

  static Vec knot(unsigned map,int i) {
    // One unit on the small map is nine metres. All three opening straights
    // have a level, eastbound grid between knots 15 and 1.
    static constexpr Vec paths[raceTracks::count][knots]={
      {{16,5},{22,5},{28,6},{31,11},{27,15},{29,21},{24,26},{18,25},
       {14,20},{9,23},{4,21},{3,16},{7,13},{4,9},{6,5},{11,5}},
      {{16,5},{22,5},{29,5},{31,10},{31,18},{29,25},{23,25},{21,20},
       {23,15},{17,13},{14,18},{12,25},{5,24},{4,17},{5,7},{10,5}},
      {{16,5},{22,5},{29,7},{28,13},{21,12},{19,17},{28,19},{31,24},
       {25,27},{16,26},{11,21},{4,22},{4,16},{10,13},{6,7},{10,5}}
    };
    return paths[map][(i+knots)%knots];
  }

  static Vec curve(unsigned map,int i,float t) {
    const Vec a=knot(map,i-1),b=knot(map,i),c=knot(map,i+1),d=knot(map,i+2);
    return b+((c-a)+((a*2-b*5+c*4-d)+((b-c)*3+d-a)*t)*t)*(.5f*t);
  }

  const Station& at(int n) const { return points[(n+count)%count]; }

  void build(unsigned map) {
    static constexpr int heights[raceTracks::count][knots]={
      {0,0,6,9,4,0,5,3,-2,-6,-3,3,6,1,-2,0},
      {0,0,0,1,2,1,0,0,3,5,2,0,0,0,0,0},
      {0,0,-4,-1,6,9,4,1,6,10,7,-1,-5,1,3,0}
    };
    id=map;
    for(int i=0;i<count;++i) {
      const int j=i/samples;
      const float t=float(i%samples)/samples;
      const int h=heights[id][j];
      points[i].center=curve(id,j,t)*9;
      points[i].height=h+(heights[id][(j+1)%knots]-h)*t*t*(3-2*t);
    }
    length=0;
    for(int i=0;i<count;++i) {
      auto& p=points[i];
      p.forward=(at(i+1).center-at(i-1).center).unit();
      p.distance=length;
      p.length=(at(i+1).center-p.center).length();
      length+=p.length;
    }
  }

  // Search locally so a tight switchback cannot skip a checkpoint.
  Contact locate(Vec pos,int nearIndex) const {
    Contact hit{};
    float best=1e10f;
    for(int n=nearIndex-2;n<=nearIndex+2;++n) {
      const auto& a=at(n);
      const auto& b=at(n+1);
      const Vec edge=b.center-a.center;
      const float t=clamp((pos-a.center).dot(edge)/(a.length*a.length),0,1);
      const Vec delta=pos-(a.center+edge*t);
      const float dist=delta.dot(delta);
      if(dist>=best)continue;
      best=dist;
      hit={(n+count)%count,a.distance+t*a.length,delta.dot(edge.right())/a.length,
           a.height+t*(b.height-a.height),(b.height-a.height)/a.length};
    }
    return hit;
  }
};

struct Car {
  Vec position, heading, velocity;
  Contact road;
  float travel, steer, roll, rollRate, lift;
  float bounce, verticalSpeed;
  int impacts;
  bool stopped, rolling, finished, braking;
  float speed() const { return velocity.dot(heading); }
  // Height of the centre of the body as it pivots around the outside
  // tyres. The suspension absorbs smaller leans before wheel lift.
  float support() const {
    return .68f*fabsf(cosf(roll))+(rolling?1.08f:.50f)*fabsf(sinf(roll));
  }
};

struct Heat {
  static constexpr unsigned tick=16, laps=3;
  static constexpr float dt=tick*.001f;
  static constexpr float grid[4]={-1.35f,-4.05f,1.35f,4.05f};
  Track track{};
  Car cars[4];
  uint32_t elapsed;
  unsigned rank;

  void reset(unsigned id) {
    if(track.id!=id || !track.length) track.build(id);
    elapsed=0;rank=1;
    for(int i=0;i<4;++i) {
      auto& c=cars[i];
      c={};
      c.heading=track.at(0).forward;
      c.position=track.at(0).center+c.heading.right()*grid[i];
      c.road=track.locate(c.position,0);
    }
  }

  void relocate(Car& c,Vec next) const {
    const auto hit=track.locate(next,c.road.index);
    // A barrier stops outward motion completely. Sliding a car along the
    // rail would carry a driver around the lap without any steering input.
    if(fabsf(hit.side)>7.0f && fabsf(hit.side)>=fabsf(c.road.side)) {
      c.velocity={};
      c.stopped=true;
      return;
    }
    float d=hit.distance-c.road.distance;
    if(d>track.length*.5f)d-=track.length;
    if(d< -track.length*.5f)d+=track.length;
    c.travel+=d;
    c.position=next;
    c.road=hit;
    c.stopped=false;
  }

  // Only computer drivers use pursuit. Aim at a point ahead in the
  // driver's lane and slow down before entering the tightest corners.
  void computer(int i,float& wheel,float& pedal) const {
    const auto& c=cars[i];
    const int n=c.road.index;
    const auto& ahead=track.at(n+3);
    const auto& farther=track.at(n+6);
    const float lane=grid[i]*.7f;
    const Vec aim=(ahead.center+ahead.forward.right()*lane-c.position).unit();
    const float bend=fabsf(track.at(n).forward.right().dot(farther.forward));
    const float desired=(19+i*2)-(6+i)*bend;
    wheel=clamp(c.heading.right().dot(aim)*3.8f,-1,1);
    pedal=clamp((desired-c.speed())*.35f,-1,.84f);
  }

  void drive(Car& c,float wheel,float throttle) {
    float speed=clamp(c.speed(),0,36);
    c.braking=throttle<-.05f;
    if(c.impacts>0)--c.impacts;
    const bool grass=fabsf(c.road.side)>5.2f;
    const bool wasRolling=c.rolling;
    const float before=wasRolling?c.support():.68f;
    c.steer+=(wheel-c.steer)*.2f;
    if(!c.rolling) {
      // At low speed the wheels can pivot away from a barrier. With the
      // wheel centred, the heading is independent of every track tangent.
      const float yaw=c.steer*(c.stopped || grass ? 1.9f :
          clamp(speed*.13f,0,1)*(2.05f-.020f*speed));
      if(yaw!=0) c.heading=(c.heading+c.heading.right()*(yaw*dt)).unit();
      const Vec side=c.heading.right();
      const float slip=c.velocity.dot(side)*(grass?.86f:.77f);
      const float slope=c.road.grade*c.heading.dot(track.at(c.road.index).forward);
      const float thrust=throttle*(throttle>0?13.f:26.f);
      speed=clamp(speed+dt*(thrust-1.2f-.002f*speed*speed-7*slope-
                            (grass && speed>7?29.f:0)),0,36);
      c.velocity=c.heading*speed+side*slip;

      // Sprung body roll followed by wheel lift. The integrated load must
      // persist, so a quick correction or a slow hairpin won't flip a car.
      const float load=yaw*speed;
      const float excess=fabsf(load)-37;
      c.lift=clamp(c.lift+dt*(excess>0?excess: -15),0,4);
      c.rollRate+=dt*(load*.48f-88*c.roll-14*c.rollRate);
      c.roll+=dt*c.rollRate;
      if(c.lift>2.5f) {
        c.rolling=true;
        c.rollRate=load>0?7.8f:-7.8f;
        c.verticalSpeed=4.5f;
      }
    } else {
      // Tumble about the outer tyres. Friction bleeds momentum until the
      // wheels land. Steering resumes in the original direction of travel.
      c.velocity=c.velocity*.966f;
      c.rollRate*=.995f;
      c.roll+=dt*c.rollRate;
      if(fabsf(c.roll)>=6.2831853f) {
        c.rolling=false;
        c.roll=c.rollRate=c.lift=0;
        c.steer=0;
      }
    }
    // Wheel lift launches the body. While airborne the centre falls under
    // gravity. A tyre, door or the roof can strike the road and rebound.
    if(c.rolling || wasRolling || c.bounce>0 || c.verticalSpeed!=0) {
      c.verticalSpeed-=9.81f*dt;
      const float support=c.rolling?c.support():.68f;
      c.bounce+=before-support+c.verticalSpeed*dt;
      if(c.bounce<=0) {
        c.bounce=0;
        c.verticalSpeed=c.verticalSpeed< -1 ? -.25f*c.verticalSpeed : 0;
      }
    }
    relocate(c,c.position+c.velocity*dt);
  }

  // Oriented rectangles inset from the rendered 2.15 x 3.3 m cars. Test
  // both pairs of local axes and separate on the least-overlapping axis.
  bool bump(Car& a,Car& b) {
    const Vec diff=b.position-a.position;
    if(diff.dot(diff)>10 || a.finished || b.finished)return false;
    const Vec axes[]={a.heading,a.heading.right(),b.heading,b.heading.right()};
    float overlap=10;
    Vec normal{};
    for(Vec axis:axes) {
      const float along=fabsf(axes[0].dot(axis))+fabsf(axes[2].dot(axis));
      const float across=fabsf(axes[1].dot(axis))+fabsf(axes[3].dot(axis));
      const float gap=diff.dot(axis);
      const float depth=1.28f*along+.76f*across-fabsf(gap);
      if(depth<=0)return false;
      if(depth<overlap) { overlap=depth; normal=gap<0?axis*(-1):axis; }
    }
    const Vec separation=normal*(.5f*overlap+.002f);
    relocate(a,a.position-separation);
    relocate(b,b.position+separation);
    const float closing=(a.velocity-b.velocity).dot(normal);
    if(closing>0) {
      const Vec impulse=normal*(closing*.64f);
      a.velocity=a.velocity-impulse;
      b.velocity=b.velocity+impulse;
      if(closing>1) a.impacts=b.impacts=8;
    }
    return true;
  }

  void step(float wheel,float pedal) {
    elapsed+=tick;
    for(int i=0;i<4;++i) {
      if(cars[i].finished)continue;
      if(i) computer(i,wheel,pedal);
      drive(cars[i],wheel,pedal);
    }
    for(int i=0;i<4;++i)
      for(int j=i+1;j<4;++j)bump(cars[i],cars[j]);
    rank=1;
    for(int i=0;i<4;++i) {
      auto& c=cars[i];
      if(c.travel>=laps*track.length)c.finished=true;
      if(i && (c.finished || c.travel>cars[0].travel))++rank;
    }
  }
};
} // namespace race
