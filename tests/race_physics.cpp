// Run the fixed-step car model directly, with no screen or wall clock.
#include "RacePhysics.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using race::Heat;
using race::Vec;

static void checkGridAndThrottle(unsigned course) {
  Heat heat;
  heat.reset(course);
  const auto& start=heat.track.at(0);
  assert(!heat.elapsed && heat.track.length>0);
  for (int i=0;i<4;++i) {
    auto& c=heat.cars[i];
    assert(!c.finished && !c.travel && !c.velocity.length());
    assert(std::abs((c.position-start.center).dot(start.forward))<.001f);
    assert(c.heading.dot(start.forward)>.999f);
    for (int j=0;j<i;++j) assert(!heat.bump(c,heat.cars[j]));
  }

  // Keep the accelerator down long enough for every rival to finish.
  // The player must hit the first barrier and stay there without steering.
  auto& player=heat.cars[0];
  while (heat.elapsed<10000) heat.step(0,1);
  assert(player.towable() && player.travel>10 && player.travel<heat.track.length/4);
  while (heat.elapsed<240000) {
    heat.step(0,1);
    assert(player.travel<heat.track.length/4);
  }
  assert(!player.finished && heat.rank==4);
  for (int i=1;i<4;++i)
    assert(heat.cars[i].finished && heat.cars[i].travel>=Heat::laps*heat.track.length);

  // A tow must be requested and cannot advance the lap or restart time.
  const float travel=player.travel;
  const auto elapsed=heat.elapsed;
  heat.tow(player);
  assert(!player.towable() && player.travel==travel && heat.elapsed==elapsed);
  assert(fabsf(player.road.side)<race::asphalt);
  heat.reset(course);
  assert(!heat.elapsed && !player.towable() && !player.travel);
}

static void checkTurning(int direction) {
  Heat h;
  h.reset(0);
  auto& c=h.cars[0];
  const Vec right=c.heading.right();
  c.velocity=c.heading*20;
  for(int i=0;i<160;++i)h.drive(c,direction,-1);
  // Braking must not reverse the steering torque.
  assert(c.heading.dot(right)*direction>.4f && c.velocity.length()<.1f);

  // Flat paved test pad. The chassis turns before momentum follows.
  h.reset(0);
  c.velocity=c.heading*30;
  for(int i=0;i<30;++i)
    race::dynamics::integrate(c,c.heading,direction,1,h.dt,h.effects);
  assert(c.yawRate*direction>.5f && c.sideways()*direction< -2);
  assert(c.skid>.5f && !c.tipped());
  auto coasting=c;
  for(int i=0;i<12;++i) {
    race::dynamics::integrate(c,c.heading,-.8f*direction,0,h.dt,h.effects);
    race::dynamics::integrate(coasting,coasting.heading,0,0,h.dt,h.effects);
  }
  assert(fabsf(c.sideways())<fabsf(coasting.sideways()));
  assert(c.yawRate*direction<0);

  // Full lock is never a command to flip. Keep all the tyres on asphalt.
  for(float speed:{12.f,24.f,36.f}) {
    h.reset(0);
    c.velocity=c.heading*speed;
    for(int i=0;i<280;++i) {
      race::dynamics::integrate(c,c.heading,direction,1,h.dt,h.effects);
      assert(fabsf(c.roll)<.25f && std::isfinite(c.speed()));
    }
  }
}

static void checkTrips(int direction) {
  Heat h;
  // Straddling the paint should cost little speed. Run the same coast
  // on the centreline and deep in the gravel for 608 ms at 22 m/s.
  auto retention=[&](float offset) {
    h.reset(0);
    auto& c=h.cars[0];
    c.road.side=offset*direction;
    c.velocity={22,0};
    for(int i=0;i<38;++i)
      race::dynamics::integrate(c,c.heading,0,0,h.dt,h.effects);
    return c.speed()/22;
  };
  const float paved=retention(0),edge=retention(race::asphalt),deep=retention(9);
  assert(paved>edge && edge>.9f && edge-deep>.08f && deep>.75f);

  // Same initial momentum on two flat test surfaces, controls released.
  // Only the gravel contact should lift the inside wheels high enough.
  auto coast=[&](float offset,float lateral) {
    h.reset(0);
    auto& c=h.cars[0];
    c.road.side=offset*direction;
    c.velocity={22,lateral*direction};
    float peak=0;
    for(int i=0;i<300;++i) {
      race::dynamics::integrate(c,c.heading,0,0,h.dt,h.effects);
      peak=fmaxf(peak,fabsf(c.roll));
    }
    return peak;
  };
  assert(coast(0,18)<.2f);
  assert(coast(race::asphalt,15)<.2f);
  assert(coast(9,12)<.3f);
  assert(coast(9,15)>1.5f && h.cars[0].tipped());
  assert(coast(9,18)>3 && fabsf(h.cars[0].roll)>3);
  assert(coast(9,22)>3 && !h.cars[0].tipped());

  // On the actual circuit a broadside slide can catch in the runoff and
  // strand the car on its door. It must stay there until towed.
  h.reset(0);
  auto& c=h.cars[0];
  c.position=h.track.at(0).center+Vec{0,direction*4.f};
  c.road=h.track.locate(c.position,0);
  c.velocity={22,direction*18.f};
  for(int i=0;i<340;++i)h.drive(c,0,0);
  assert(c.towable() && c.roll*direction< -1.5f);
  const float at=c.travel;
  h.tow(c);
  assert(c.travel==at && !c.tipped() && !c.towable());
  for(int i=0;i<50;++i)h.drive(c,0,1);
  assert(c.travel>at+1);
}

static void checkContact() {
  Heat heat;
  heat.reset(0);
  auto& a=heat.cars[0];
  auto& b=heat.cars[1];
  // A rival is occupying the near recovery lane. Use the clear far one.
  heat.cars[3].finished=true;
  a.stranded=40;
  heat.tow(a);
  assert(a.road.side>3 && !heat.bump(a,b) && !heat.bump(a,heat.cars[2]));
  heat.reset(0);
  a.heading=b.heading={1,0};
  // Bodywork overlaps visually, but the smaller hitboxes still clear.
  heat.relocate(b,a.position+Vec{0,1.60f});
  assert(!heat.bump(a,b));
  heat.relocate(b,a.position+Vec{2.65f,0});
  assert(!heat.bump(a,b));

  // At 45 degrees the rectangles overlap on both of A's axes. Only B's
  // forward axis distinguishes the close pass from a corner impact.
  b.heading=Vec{1,1}.unit();
  heat.relocate(b,a.position+Vec{2.4f,1.8f});
  assert(!heat.bump(a,b));
  heat.relocate(b,a.position+Vec{2.2f,1.5f});
  a.velocity=a.heading*16;
  b.velocity=b.heading*4;
  const auto beforeA=a, beforeB=b;
  assert(heat.bump(a,b));
  assert(a.impacts && b.impacts);
  assert(fabsf(a.yawRate)>.01f && fabsf(b.yawRate)>.01f);
  int sparks=0;
  heat.effects.draw([&](float,float,float,float,float,float,race::Kind kind,float) {
    if(kind==race::Kind::Spark)++sparks;
  });
  assert(sparks>0);
  assert((a.position-beforeA.position).dot(b.heading)<0);
  assert((b.position-beforeB.position).dot(b.heading)>0);
  assert(a.speed()<beforeA.speed() && b.speed()>beforeB.speed());
  assert((a.velocity+b.velocity-beforeA.velocity-beforeB.velocity).length()<.001f);
  assert(!heat.bump(a,b));
}

// Deliberately overdrive the opening straight in both directions. Report
// incidence over a repeatable input grid, independent of display speed.
static void checkRunoff() {
  Heat h;
  for(int speed:{22,26,30,34,37}) {
    int runs=0,tips=0,beforeRail=0;
    for(int direction:{-1,1})for(int lock=2;lock<=10;++lock)
      for(int duration=10;duration<=85;duration+=5)for(int pedal=-1;pedal<=1;++pedal) {
        ++runs;
        h.reset(0);
        auto& c=h.cars[0];
        c.velocity=c.heading*float(speed);
        bool gravel=false,rail=false;
        for(int i=0;i<180;++i) {
          const float alignment=c.heading.dot(h.track.at(c.road.index).forward);
          for(float x:{-c.halfTrack,c.halfTrack}) {
            const auto w=race::dynamics::suspension(c,x,cosf(c.roll),sinf(c.roll),alignment);
            if(w.gravel>0 && w.load>0)gravel=true;
          }
          h.drive(c,i<duration?direction*lock*.1f:0,i<duration?pedal:0);
          rail|=c.impacts>0;
          if(c.tipped()) {
            assert(gravel);
            ++tips;
            if(!rail)++beforeRail;
            break;
          }
        }
      }
    if(speed<=30)assert(!tips);
    if(speed==34)assert(tips<runs/16);
    if(speed>=34)assert(beforeRail>0);
    printf("Ridge %d m/s: %d of %d tipped, %d before a rail impact\n",speed,tips,runs,beforeRail);
  }
}

int main() {
  for (unsigned course=0;course<raceTracks::count;++course) {
    checkGridAndThrottle(course);
  }
  for(int direction:{-1,1}) {
    checkTurning(direction);
    checkTrips(direction);
  }
  checkContact();
  checkRunoff();
  puts("Race physics passed: grid, steering, braking, countersteering, surface trips, tow and impacts");
}
