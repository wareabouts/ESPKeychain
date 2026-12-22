#pragma once
#include <math.h>
#include <stdint.h>

namespace race {
enum class Kind : uint8_t { Dust, Smoke, Spark };

// World-space debris. Separate rings keep a long skid from erasing the
// sparks of an impact, even with all four cars throwing up dust.
class Particles {
  struct Particle {
    float x,y,z,vx,vy,vz;
    float life,decay;
    Kind kind;
  };
  static constexpr unsigned trails=20, sparks=12;
  Particle pool[trails+sparks]{};
  unsigned nextTyre=0, nextSpark=0;
  static constexpr uint32_t seed=0x8c5da179;
  uint32_t state=seed;

  // Only emission advances this stream. Repainting or changing the camera
  // can't affect the next plume or any driver's input.
  float sample() {
    state^=state<<13;
    state^=state>>17;
    state^=state<<5;
    return (state>>16)*(1.f/65536);
  }
  float scatter() { return 2*sample()-1; }

 public:
  void reset() {
    for(auto& p:pool)p.life=0;
    nextTyre=nextSpark=0;
    state=seed;
  }

  // Contact point in metres, velocity in m/s, normalised slip and gravel
  // coverage. Emission density follows distance travelled by this tyre.
  void tyre(float x,float y,float z,float vx,float vz,float skid,float gravel,float dt) {
    if(skid<=0 && gravel<=0)return;
    const float distance=(sqrtf(vx*vx+vz*vz)-1.5f)*dt;
    if(distance<=0)return;
    const float dust=distance*gravel*(1.8f+.45f*skid);
    const float smoke=distance*(1-gravel)*skid*1.4f;
    // Split one random number into three possible outcomes. A value
    // below dust emits grit, the next interval emits smoke, and the rest
    // leave a gap. At most one new particle appears per call.
    const float pick=sample();
    if(pick>=dust+smoke)return;
    const bool loose=pick<dust;
    const float carry=(loose?.22f:.4f)+.2f*sample();
    const float rise=loose?2+1.8f*sample():1+1.2f*sample();
    pool[nextTyre]={x,y+.12f,z,carry*vx+2*scatter(),rise,carry*vz+2*scatter(),
                    1,(loose?2.8f:2.3f)+.8f*sample(),loose?Kind::Dust:Kind::Smoke};
    // Wrap back to slot zero after the last slot. New trails can
    // overwrite old ones without ever growing the pool.
    nextTyre=(nextTyre+1)%trails;
  }

  // Impact strength is the collision impulse per unit mass (m/s).
  void impact(float x,float y,float z,float vx,float vz,float impulse) {
    if(impulse<.5f)return;
    const float strength=impulse<10?impulse:10;
    const float spread=4+.6f*strength;
    const int count=3+int(.9f*strength);
    for(int i=0;i<count;++i) {
      pool[trails+nextSpark]={x,y,z,.35f*vx+spread*scatter(),1.5f+.5f*spread*sample(),
                             .35f*vz+spread*scatter(),1,4+2*sample(),Kind::Spark};
      nextSpark=(nextSpark+1)%sparks;
    }
  }

  // Life starts at 1. A decay of 4 per second gives a quarter-second
  // lifetime. Applying gravity to velocity before moving the particle
  // turns an upward spray of grit into a falling arc.
  void step(float dt) {
    for(auto& p:pool) {
      if(p.life<=0)continue;
      p.life-=p.decay*dt;
      if(p.life<=0)continue;
      if(p.kind==Kind::Smoke) {
        // Smoke rises as its horizontal momentum dissipates.
        p.vx-=p.vx*(3*dt);
        p.vz-=p.vz*(3*dt);
      } else {
        p.vy-=9.81f*dt;
      }
      p.x+=p.vx*dt;
      p.y+=p.vy*dt;
      p.z+=p.vz*dt;
    }
  }

  template<class Draw>
  void draw(Draw&& emit) const {
    for(const auto& p:pool) {
      if(p.life<=0)continue;
      // Tail offset from the head, in metres. Sparks streak farther.
      const float exposure=p.kind==Kind::Spark?.055f:p.kind==Kind::Smoke?.03f:.018f;
      emit(p.x,p.y,p.z,-p.vx*exposure,-p.vy*exposure,-p.vz*exposure,p.kind,p.life);
    }
  }
};
} // namespace race
