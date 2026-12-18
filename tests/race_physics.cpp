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
  assert(player.stopped && player.travel>10 && player.travel<heat.track.length/4);
  const auto barrier=player.position;
  while (heat.elapsed<240000) {
    heat.step(0,1);
    assert((player.position-barrier).length()<.05f);
    assert((player.heading-start.forward).length()<.001f);
  }
  assert(!player.finished && heat.rank==4);
  for (int i=1;i<4;++i)
    assert(heat.cars[i].finished && heat.cars[i].travel>=Heat::laps*heat.track.length);

  // Reset on the same course. Steer explicitly with a test driver aiming
  // three segments ahead at moderate speed. A clean race must be winnable.
  heat.reset(course);
  assert(!heat.elapsed && !player.stopped && !player.travel);
  while (!player.finished && heat.elapsed<240000) {
    const auto& target=heat.track.at(player.road.index+3);
    const Vec aim=(target.center-player.position).unit();
    const float wheel=race::clamp(4*aim.dot(player.heading.right()),-1,1);
    const float pedal=race::clamp(.4f*(25-player.speed()),-1,1);
    heat.step(wheel,pedal);
  }
  assert(player.finished && heat.rank==1);
}

static void checkTurning(unsigned course,int direction) {
  Heat heat;
  heat.reset(course);
  auto& c=heat.cars[0];
  const Vec right=c.heading.right();

  // Identical sharp turn, two entry speeds.
  c.velocity=c.heading*10;
  for (unsigned ms=0;ms<800;ms+=Heat::tick) {
    heat.drive(c,direction,1);
    assert(!c.rolling);
  }
  assert(c.heading.dot(right)*direction>.5f);
  heat.reset(course);
  c.velocity=c.heading*36;
  for (unsigned ms=0;ms<800 && !c.rolling;ms+=Heat::tick)
    heat.drive(c,direction,1);
  assert(c.rolling && c.roll*direction>0 && c.rollRate*direction>0);
  bool inverted=false;
  for (unsigned ms=0;ms<2000 && c.rolling;ms+=Heat::tick) {
    heat.drive(c,0,0);
    if (c.roll*direction>3.14f) inverted=true;
  }
  assert(inverted && !c.rolling && !c.roll && !c.rollRate && !c.lift);
  assert(c.speed()<10);
  for (unsigned ms=0;ms<600;ms+=Heat::tick) heat.drive(c,-direction,1);
  assert(c.heading.dot(right)*direction<0 && c.speed()>1);
}

static void checkContact() {
  Heat heat;
  heat.reset(0);
  auto& a=heat.cars[0];
  auto& b=heat.cars[1];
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
  assert((a.position-beforeA.position).dot(b.heading)<0);
  assert((b.position-beforeB.position).dot(b.heading)>0);
  assert(a.speed()<beforeA.speed() && b.speed()>beforeB.speed());
  assert((a.velocity+b.velocity-beforeA.velocity-beforeB.velocity).length()<.001f);
  assert(!heat.bump(a,b));
}

int main() {
  for (unsigned course=0;course<raceTracks::count;++course) {
    checkGridAndThrottle(course);
    checkTurning(course,-1);
    checkTurning(course,1);
  }
  checkContact();
  puts("Race physics passed: grid, manual steering, three-lap races, rollovers, recovery and angled impacts");
}
