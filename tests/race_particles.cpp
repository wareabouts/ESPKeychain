// Sample the 3D effects through the same callback as the OLED renderer.
#include "RaceParticles.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using race::Kind;
using race::Particles;
constexpr float dt=.016f;

struct Frame {
  int dust=0,smoke=0,sparks=0;
  float x=0,y=0,z=0,dx=0,dy=0,dz=0,life=0;
  explicit Frame(const Particles& pool) {
    pool.draw([&](float px,float py,float pz,float tx,float ty,float tz,Kind kind,float remaining) {
      assert(std::isfinite(px+py+pz+tx+ty+tz) && remaining>0 && remaining<=1);
      if(!size()) {
        x=px;y=py;z=pz;
        dx=tx;dy=ty;dz=tz;
        life=remaining;
      }
      dust+=kind==Kind::Dust;
      smoke+=kind==Kind::Smoke;
      sparks+=kind==Kind::Spark;
    });
  }
  int size() const { return dust+smoke+sparks; }
};

static Frame trail(Particles& pool,float speed,float skid,float gravel) {
  pool.reset();
  for(int i=0;i<60;++i) {
    pool.step(dt);
    pool.tyre(i*dt*speed,3,-2,speed,0,skid,gravel,dt);
  }
  return Frame(pool);
}

int main() {
  Particles pool;
  assert(!Frame(pool).size());
  assert(!trail(pool,30,0,0).size()); // Straight on asphalt.
  assert(!trail(pool,0,1,1).size());  // Stationary on gravel.
  const Frame slow=trail(pool,6,0,1);
  const Frame fast=trail(pool,30,0,1);
  assert(fast.dust>slow.dust && fast.size()==fast.dust);
  const Frame slide=trail(pool,30,1,0);
  assert(slide.smoke>0 && slide.size()==slide.smoke);
  assert(slide.dx<0 && slide.dy<0 && slide.y>3);
  pool.step(dt);
  const Frame rising(pool);
  assert(rising.y>slide.y && rising.x>slide.x && rising.life<slide.life);
  assert(rising.dx>slide.dx); // Smoke loses horizontal speed.
  const Frame repeat=trail(pool,30,1,0);
  assert(slide.smoke==repeat.smoke && slide.x==repeat.x && slide.z==repeat.z);

  pool.reset();
  pool.impact(4,7,2,12,0,0);
  assert(!Frame(pool).size());
  pool.impact(4,7,2,12,0,2);
  const Frame light(pool);
  pool.reset();
  pool.impact(4,7,2,12,0,10);
  const Frame hit(pool);
  assert(hit.sparks>light.sparks && light.sparks>0);
  assert(hit.x==4 && hit.y==7 && hit.z==2 && hit.life==1);
  for(int i=0;i<64;++i)pool.tyre(0,0,0,30,0,1,1,dt);
  pool.step(dt);
  const Frame burst(pool);
  assert(burst.dust && burst.sparks==hit.sparks);
  pool.reset();
  pool.impact(4,7,2,12,0,10);
  pool.step(dt);
  const Frame flying(pool);
  assert(flying.y>hit.y && flying.dy>hit.dy); // Gravity slows the ascent.
  for(int i=0;i<40;++i)pool.step(dt);
  assert(!Frame(pool).size());
  std::printf("Racing effects passed: gravel, smoke, impact, gravity, expiry, repeat (%zu bytes)\n",
              sizeof pool);
}
