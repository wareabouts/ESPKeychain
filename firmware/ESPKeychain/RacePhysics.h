#pragma once
#include "RaceTracks.h"
#include "RaceDynamics.h"

// The ground plane is X,Z. Positions and velocity are in metres and m/s.
// The racing line is used for lap timing, road contact and computer drivers.
namespace race {
struct Station {
  Vec center,forward;
  float height, distance, length, entry;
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

  // A Catmull-Rom spline draws a smooth road through a few landmarks.
  // As t runs from 0 to 1 the point moves from b to c. Neighbours a and
  // d set the entry and exit directions, so adjacent sections join smoothly.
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
    // Equal steps in the curve parameter can cover different distances.
    // Measure each stretch in metres so lap progress and braking distances
    // agree even when two landmarks are much farther apart than usual.
    length=0;
    for(int i=0;i<count;++i) {
      auto& p=points[i];
      p.forward=(at(i+1).center-at(i-1).center).unit();
      p.distance=length;
      p.length=(at(i+1).center-p.center).length();
      length+=p.length;
    }
    // A braking plan for the three computer drivers, in m/s. Tight
    // corners bound entry speed. Propagate limits back onto the straight.
    for(int i=0;i<count;++i) {
      const auto& a=at(i-2);
      const auto& b=at(i+2);
      const float curvature=fabsf(a.forward.right().dot(b.forward))/(b.center-a.center).length();
      points[i].entry=12/fmaxf(curvature,.012f);
    }
    // Keep squared speeds until the last pass. Over distance d, braking
    // at 10 m/s^2 removes 2 * 10 * d from speed squared. Walking backwards
    // twice lets a tight bend just after the start affect the previous
    // lap's final straight as well.
    for(int i=count*2-1;i>=0;--i) {
      auto& p=points[i%count];
      p.entry=fminf(p.entry,at(i+1).entry+2*10*p.length);
    }
    for(auto& p:points)p.entry=sqrtf(p.entry);
  }

  // Search locally so a tight switchback cannot skip a checkpoint.
  Contact locate(Vec pos,int nearIndex) const {
    Contact hit{};
    float best=1e10f;
    for(int n=nearIndex-2;n<=nearIndex+2;++n) {
      const auto& a=at(n);
      const auto& b=at(n+1);
      const Vec edge=b.center-a.center;
      // Project the car onto this short straight. Clamp the result to
      // its endpoints, so the nearest point stays on this stretch. The
      // remaining offset gives both distance to the road and which side
      // of the centreline the car is on.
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

struct Heat {
  static constexpr unsigned tick=16, laps=3;
  static constexpr float dt=tick*.001f;
  static constexpr float grid[4]={-1.35f,-4.05f,1.35f,4.05f};
  Track track{};
  Particles effects;
  Car cars[4];
  uint32_t elapsed;
  unsigned rank;

  // Keep the loudest player contact per step. Closing speed drives the
  // impact. Relative sliding speed along the contact drives a scrape,
  // even when it is too gentle to spawn visible sparks.
  struct ContactSound {
    float crash, scrape;
    bool rail;
    void record(float closing,float sliding,bool barrier) {
      const float strength=clamp((closing-.8f)/12,0,1);
      const float rub=clamp(fabsf(sliding)/18,0,1);
      if(strength>crash || (!crash && rub>scrape))rail=barrier;
      crash=fmaxf(crash,strength);
      scrape=fmaxf(scrape,rub);
    }
  } sound{};

  void reset(unsigned id) {
    if(track.id!=id || !track.length) track.build(id);
    elapsed=0;rank=1;effects.reset();
    sound={};
    for(int i=0;i<4;++i) {
      auto& c=cars[i];
      c={};
      c.heading=track.at(0).forward;
      c.position=track.at(0).center+c.heading.right()*grid[i];
      c.road=track.locate(c.position,0);
    }
  }

  void relocate(Car& c,Vec next) {
    auto hit=track.locate(next,c.road.index);
    // Resolve normal momentum at the barrier, retaining a grazing car's
    // tangent velocity. Friction limits rubbing the barrier round a bend.
    constexpr float limit=rail-.85f;
    // Project again if the correction crossed a segment boundary.
    for(int i=0;i<3 && fabsf(hit.side)>limit;++i) {
      const Vec edge=(track.at(hit.index+1).center-track.at(hit.index).center).unit();
      const Vec normal=edge.right()*(hit.side>0?1.f:-1.f);
      next=next-normal*(fabsf(hit.side)-limit+.001f);
      hit=track.locate(next,hit.index);
      const float closing=c.velocity.dot(normal);
      if(closing>0) {
        if(&c==cars)sound.record(closing,c.velocity.dot(edge),true);
        const float impulse=1.18f*closing;
        const float scrape=clamp(c.velocity.dot(edge),-.94f*impulse,.94f*impulse);
        const Vec change=normal*impulse+edge*scrape;
        c.velocity=c.velocity-change;
        // Contact is near bumper height. Most of the impulse stays in
        // translation. Gravel can exert a much longer lever at the tyres.
        c.rollRate-=.045f*change.dot(c.heading.right())/Car::rollInertia;
        if(closing>1) {
          c.impacts=8;
          const Vec point=next+normal*.86f;
          effects.impact(point.x,hit.height+.55f,point.z,c.velocity.x,c.velocity.z,impulse);
        }
      }
    }
    // Crossing the finish resets the local distance to zero. Choose
    // the short change round the loop, so going from metre 499 to 1
    // on a 500 m circuit adds 2 metres. Reversing subtracts 2.
    float d=hit.distance-c.road.distance;
    if(d>track.length*.5f)d-=track.length;
    if(d< -track.length*.5f)d+=track.length;
    c.travel+=d;
    c.position=next;
    c.road=hit;
  }

  // Explicit trackside recovery, only when stranded. Return to the same
  // distance along the course, out of the path of the racing line.
  void tow(Car& c) {
    if(!c.towable())return;
    const auto& a=track.at(c.road.index);
    const Vec tangent=(track.at(c.road.index+1).center-a.center).unit();
    const Vec center=a.center+tangent*(c.road.distance-a.distance);
    const float travel=c.travel;
    const int index=c.road.index;
    const float offset=c.road.side<0?-3.6f:3.6f;
    // Prefer the nearest shoulder unless a rival occupies it.
    Vec spot=center;
    float best=-1;
    for(float lane:{offset,-offset,0.f}) {
      const Vec candidate=center+tangent.right()*lane;
      float clearance=10; // squared distance used by bump()
      for(const auto& other:cars) {
        if(&other==&c || other.finished)continue;
        const Vec gap=other.position-candidate;
        clearance=fminf(clearance,gap.dot(gap));
      }
      if(clearance>best) { best=clearance;spot=candidate; }
      if(best>=10)break;
    }
    c={};
    c.position=spot;
    c.road=track.locate(c.position,index);
    c.travel=travel;
    c.heading=tangent;
  }

  void computer(int i,float& wheel,float& pedal) const {
    const auto& c=cars[i];
    const int n=c.road.index;
    // Aim three road samples ahead to anticipate the bend. Each rival
    // keeps a different lane offset. The target's sideways component
    // sets which way to steer, and the braking plan sets the pedal.
    const auto& ahead=track.at(n+3);
    const float lane=grid[i]*.58f;
    const Vec aim=ahead.center+ahead.forward.right()*lane-c.position;
    const float speed=c.speed();
    const float demand=2*(2*Car::axle)*c.heading.right().dot(aim)/fmaxf(1,aim.dot(aim));
    wheel=clamp(demand*(1+.0016f*speed*speed)/.49f*1.25f,-1,1);
    const float desired=fminf(19+2*i,track.at(n+1).entry*(.81f+.06f*i));
    pedal=clamp((desired-speed)*.35f,-1,.86f);
  }

  void drive(Car& c,float wheel,float throttle) {
    dynamics::integrate(c,track.at(c.road.index).forward,wheel,throttle,dt,effects);
    relocate(c,c.position+c.velocity*dt);
    const bool stuck=c.tipped() || fabsf(c.road.side)>6 ||
                     c.heading.dot(track.at(c.road.index).forward)<0;
    if(stuck && c.velocity.dot(c.velocity)<2.25f && fabsf(c.rollRate)<1) {
      if(c.stranded<200)++c.stranded;
    } else c.stranded=0;
  }

  // Oriented rectangles inset from the rendered 2.15 x 3.3 m cars. Test
  // both pairs of local axes and separate on the least-overlapping axis.
  bool bump(Car& a,Car& b) {
    const Vec diff=b.position-a.position;
    if(diff.dot(diff)>10 || fabsf(a.height-b.height)>1.32f || a.finished || b.finished)return false;
    const Vec axes[]={a.heading,a.heading.right(),b.heading,b.heading.right()};
    float overlap=10;
    Vec normal{};
    // Imagine the shadows of both boxes on a line. Any gap proves the
    // cars miss. If every pair of shadows overlaps, use the shallowest
    // overlap to push them apart with as little movement as possible.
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
    // A glancing impact applies an equal and opposite impulse at the
    // contact point. Offset hits exchange both translation and yaw.
    const Vec arm=(b.position-a.position)*.5f;
    const Vec tangent=arm.right();
    const float torque=tangent.dot(normal);
    const float closing=(a.velocity-b.velocity).dot(normal)+(a.yawRate+b.yawRate)*torque;
    if(&a==cars || &b==cars) {
      const Vec slip=a.velocity-b.velocity+tangent*(a.yawRate+b.yawRate);
      sound.record(closing,slip.dot(normal.right()),false);
    }
    if(closing>0) {
      // An off-centre hit also sets the cars spinning. The larger the
      // lever arm across the collision normal, the smaller the impulse
      // needed to separate the two contact points.
      const float j=1.28f*closing/(2+2*torque*torque/Car::yawInertia);
      const Vec impulse=normal*j;
      a.velocity=a.velocity-impulse;
      b.velocity=b.velocity+impulse;
      a.yawRate-=torque*j/Car::yawInertia;
      b.yawRate-=torque*j/Car::yawInertia;
      if(closing>1) {
        a.impacts=b.impacts=8;
        const Vec point=a.position+arm, v=(a.velocity+b.velocity)*.5f;
        effects.impact(point.x,a.road.height+.58f,point.z,v.x,v.z,j);
      }
    }
    return true;
  }

  void step(float wheel,float pedal) {
    sound={};
    elapsed+=tick;
    effects.step(dt);
    // Car zero consumes the player's controls first. Each rival then
    // supplies its own pair of controls to the same driving physics.
    // Move all cars before checking each distinct pair once.
    for(int i=0;i<4;++i) {
      if(cars[i].finished)continue;
      if(i) {
        if(cars[i].stranded>=125)tow(cars[i]);
        computer(i,wheel,pedal);
      }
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
