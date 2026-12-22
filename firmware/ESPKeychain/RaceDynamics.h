#pragma once
#include "RaceParticles.h"
#include <initializer_list>

namespace race {
// Widths from the centreline. A tyre can dig into the runoff well
// before a car touches the rail, especially on a fast sideways entry.
constexpr float asphalt=5.4f, rail=10.1f;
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

struct Contact {
  int index;
  float distance, side, height, grade;
};

struct Car {
  // Right and up are the axes of the roll plane. Positive roll lifts
  // the right wheels. Height is the centre of mass above local ground.
  static constexpr float cg=.40f, halfTrack=.93f, axle=1.10f;
  static constexpr float yawInertia=1.38f, rollInertia=.57f; // moments per kg
  Vec position,heading,velocity;
  Contact road;
  float travel,steer,yawRate,roll,rollRate,height=cg,verticalSpeed;
  float longitudinal,cornering,skid,roadNoise; // Loaded tyre gravel fraction, negative in the air.
  int impacts,stranded;
  bool finished,braking;
  // Heading is a unit arrow along the nose. Project world velocity
  // onto that arrow and its perpendicular to separate forward and
  // sideways motion. In a drift the nose and velocity point apart.
  float speed() const { return velocity.dot(heading); }
  float sideways() const { return velocity.dot(heading.right()); }
  bool tipped() const { return fabsf(roll)>1.1f; }
  bool towable() const { return stranded>=40; }
};

namespace dynamics {
// All forces are per unit mass. Keep the body's linear momentum in
// world coordinates. Steering changes only the front wheel orientation.
constexpr float gravity=9.81f;
struct Wheel {
  float x,y,load,gravel;  // offset from CG, suspension reaction, soil coverage
};
inline float soil(float offset) {
  // Packed shoulder at the white line, progressively looser gravel
  // toward the barrier. Each tyre samples its own depth in the runoff.
  const float t=clamp((fabsf(offset)-asphalt)/2.4f,0,1);
  return t*t*(3-2*t);
}
inline Wheel suspension(const Car& c,float side,float co,float si,float across) {
  // The springs carry the car at rest with 4 cm of compression.
  constexpr float radius=Car::cg+.04f, stiffness=gravity/.08f;
  // Rotate the wheel around the centre of mass by the current roll.
  // Travel measures how far the fully extended tyre would poke through
  // the road. The spring pushes up by that compression times stiffness.
  // The damper resists the wheel's vertical speed to settle each bounce.
  const float x=side*co+radius*si,y=side*si-radius*co;
  const float travel=-(c.height+y), speed=c.verticalSpeed+x*c.rollRate;
  const float load=travel>0?fmaxf(0,stiffness*travel-11*speed):0;
  return {x,y,load,soil(c.road.side+x*across)};
}

struct Tyre { float forward,side,skid; };
inline Tyre axle(float along,float lateral,float steering,float load,float gravel,
                 float drive,float brake,float dt) {
  if(load<=0)return {};
  // Rotate velocity into the steered wheel's frame. The wheel rolls
  // along its tread but tries to resist sideways motion (scrub). The
  // 5 m/s floor keeps tiny sideways speeds from dominating near a stop.
  const float co=1/sqrtf(1+steering*steering),si=steering*co;
  const float speed=along*co+lateral*si;
  const float scrub=lateral*co-along*si;
  const float slip=scrub/fmaxf(5,fabsf(speed));
  // A tyre has a shared budget for cornering and acceleration. A sliding
  // contact loses some grip. Brake impulses cannot reverse the wheel.
  const float slide=clamp((fabsf(slip)-.12f)*2.8f,0,1);
  const float grip=load*(1.55f-.56f*gravel)*(1-.16f*slide);
  const float braking=clamp(.45f*speed/dt,-brake,brake);
  // Scale both components together. Prioritising the brakes can leave
  // only a backwards force on a steered wheel and produce opposite yaw.
  const float thrust=drive-braking;
  const float side=-slip*load*12;
  // Think of grip as the radius of a circle. If the requested force
  // falls outside, shrink it to the rim. Hard acceleration now leaves
  // less grip to turn and a car can slide wide under power.
  const float demand2=thrust*thrust+side*side;
  const float scale=demand2>grip*grip?grip/sqrtf(demand2):1;
  const float skid=clamp((fabsf(scrub)-1.6f)*.25f,0,1)*clamp(fabsf(slip)*6,0,1);
  return {(co*thrust-si*side)*scale,(si*thrust+co*side)*scale,skid};
}

struct Forces {
  float along,side,up,yaw,roll;
  // The velocity at a low contact includes rotation about the CG. Loose
  // soil piling against the sidewall opposes that motion. Its moment can
  // unload the inside wheels. Never remove more than the slip impulse.
  void plough(const Car& c,const Wheel& w,float lateral,float dt) {
    if(w.gravel<=0 || w.load<=0)return;
    const float v=lateral-w.y*c.rollRate;
    // The leading sidewall cuts fresh soil. The other tyre follows in
    // disturbed gravel and loses resistance as its suspension unloads.
    const float pressure=(v*w.x>0?1.f:.3f)*clamp(w.load/(.5f*gravity),0,1);
    const float drag=fminf(.19f*fabsf(v)*pressure,
                          .48f/(dt*(1+w.y*w.y/Car::rollInertia)));
    const float force=-w.gravel*drag*v;
    side+=force;
    roll-=force*w.y;
  }

  // The roof and side panels can land, scrape, and push back against
  // the road even when neither tyre touches it.
  void body(const Car& c,float x,float y,float alongV,float sideV,float dt) {
    const float depth=-c.height-y;
    if(depth<=0)return;
    const float normal=fmaxf(0,480*depth-22*(c.verticalSpeed+x*c.rollRate));
    // Average the sliding speed over the front and back of the panel.
    // A car spinning on its roof also loses angular momentum to friction.
    const float forward=alongV-x*c.yawRate, slip=sideV-y*c.rollRate;
    const float spin=Car::axle*c.yawRate;
    const float drag=fminf(.20f/dt,.68f*normal/sqrtf(.3f+forward*forward+slip*slip+spin*spin));
    up+=normal;
    roll+=normal*x+slip*drag*y;
    side-=slip*drag;
    along-=forward*drag;
    yaw+=(x*forward-Car::axle*spin)*drag;
  }
};

inline void integrate(Car& c,Vec tangent,float wheel,float pedal,float dt,Particles& effects) {
  c.steer+=(wheel-c.steer)*.2f;
  c.braking=pedal<-.05f;
  if(c.impacts>0)--c.impacts;
  const float speed=c.speed(),lateral=c.sideways();
  const float alignment=c.heading.dot(tangent);
  const float co=cosf(c.roll),si=sinf(c.roll);
  const Wheel left=suspension(c,-Car::halfTrack,co,si,alignment);
  const Wheel right=suspension(c,Car::halfTrack,co,si,alignment);
  // Use left and right contacts to work out how the body leans.
  // Their combined support sets how much grip the front and rear
  // axles share. A car in the air gets no steering force.
  const float load=left.load+right.load;
  const float airSpeed=speed*speed;
  Forces force{0,0,-gravity-.010f*airSpeed*co*co,0,left.x*left.load+right.x*right.load};
  force.up+=load;
  c.skid=0;
  c.roadNoise=-1;
  if(load>0) {
    // Resolve both axles about the centre of mass. The rear wheels carry
    // more drive torque, and braking shifts normal load toward the nose.
    const float gravel=(left.gravel*left.load+right.gravel*right.load)/load;
    c.roadNoise=gravel;
    const float transfer=clamp(.006f*c.longitudinal,-.12f,.12f);
    const float engine=fmaxf(0,pedal)*clamp((39-speed)*1.3f,0,12);
    const float brake=fmaxf(0,-pedal)*23;
    const float steer=c.steer*(.49f/(1+.0016f*airSpeed));
    const float offset=(left.y*left.load+right.y*right.load)/load;
    // Turning moves the nose sideways one way and the tail the other.
    // Angular speed times distance from the centre gives the extra
    // sideways speed that each axle sees.
    const float contact=lateral-offset*c.rollRate;
    const float spin=Car::axle*c.yawRate;
    const auto front=axle(speed,contact+spin,steer,load*(.5f-transfer),gravel,
                          .36f*engine,.57f*brake,dt);
    const auto rear=axle(speed,contact-spin,0,load*(.5f+transfer),gravel,
                         .64f*engine,.43f*brake,dt);
    const float resistance=load*(.04f+.12f*gravel)+gravel*.010f*airSpeed;
    force.along=front.forward+rear.forward;
    force.along-=clamp(speed/dt+force.along,-resistance,resistance);
    // Both sideways forces move the car. Their difference turns it
    // because they act on opposite ends. Their sum also rolls the body
    // because the road pushes below the centre of mass.
    force.side=front.side+rear.side;
    force.yaw=(front.side-rear.side)*Car::axle;
    force.roll-=offset*force.side;
    force.plough(c,left,lateral,dt);
    force.plough(c,right,lateral,dt);
    c.skid=fmaxf(front.skid*.7f,rear.skid);
    if(c.skid>0 || gravel>0) {
      const Vec rearPos=c.position-c.heading*Car::axle;
      for(const Wheel& w:{left,right}) {
        if(w.load<=0)continue;
        const Vec p=rearPos+c.heading.right()*w.x;
        const float y=c.road.height+c.road.grade*(p-c.position).dot(tangent);
        effects.tyre(p.x,y,p.z,c.velocity.x,c.velocity.z,c.skid,w.gravel,dt);
      }
    }
  }
  if(co<.98f) {
    for(int sign=-1;sign<=1;sign+=2) {
      const float roof=sign*.62f,door=sign*1.02f;
      force.body(c,roof*co-.95f*si,roof*si+.95f*co,speed,lateral,dt);
      force.body(c,door*co+.12f*si,door*si-.12f*co,speed,lateral,dt);
    }
  }
  // Integrate velocities, then pose. There is no rollover state machine.
  // The same moments act on a leaning, sliding or inverted chassis.
  c.longitudinal+=(force.along-c.longitudinal)*.18f;
  c.cornering+=(force.side-c.cornering)*.12f;
  const float drag=.003f*c.velocity.length();
  // Turn the forward and sideways forces back into map directions
  // before updating the velocity. Heat::drive() uses that new velocity
  // to move the car and resolve contact with the rails.
  const Vec accel=c.heading*force.along+c.heading.right()*force.side
                  -c.velocity*drag-tangent*(gravity*c.road.grade);
  c.velocity=c.velocity+accel*dt;
  c.yawRate+=dt*(force.yaw/Car::yawInertia-.68f*c.yawRate);
  // For a small turn, move the nose a little along its right arrow.
  // Normalising keeps repeated turns from lengthening the heading.
  c.heading=(c.heading+c.heading.right()*(dt*c.yawRate)).unit();
  c.verticalSpeed+=dt*force.up;
  c.height+=dt*c.verticalSpeed;
  c.rollRate+=dt*(force.roll/Car::rollInertia-.25f*c.rollRate);
  c.roll+=dt*c.rollRate;
  if(c.roll>3.14159265f)c.roll-=6.2831853f;
  if(c.roll< -3.14159265f)c.roll+=6.2831853f;
}
} // namespace dynamics
} // namespace race
