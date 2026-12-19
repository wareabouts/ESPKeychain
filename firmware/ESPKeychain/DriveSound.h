#pragma once

#include "Keychain.h"

namespace keychain {

// The piezo has one PWM voice. Interleave a few cycles of exhaust,
// tyre noise and metal at a time between OLED writes. Only the physics
// update uses floats. The faster sound loop uses integers throughout.
struct Pulse {
  unsigned hz, strength, ms; // Strength is relative to full volume (128).
};

class DriveSound {
  uint32_t seed=0xc1a4f37u, last=0, impactAt=0, scrapeAt=0, shiftAt=0;
  unsigned gear=0, revs=200, target=200, gas=0, speed=0, stones=0, squeal=0;
  unsigned crash=0, rub=0;
  bool barrier=false, metal=false, shifting=false;
  unsigned random(unsigned range) {
    seed^=seed<<13;
    seed^=seed>>17;
    seed^=seed<<5;
    return (seed>>16)*range>>16;
  }

 public:
  bool active=false;
  void drive(Motor m,uint32_t now) {
    if(!active) {
      last=now;
      gear=crash=rub=0;
      revs=200;
      active=true;
      shifting=false;
    }
    // Automatic upshifts with a little hysteresis. The virtual gears
    // affect only the sound. Gas also revs the engine on the start grid.
    static constexpr unsigned shift[]={12,21,31};
    static constexpr unsigned ratio[]={30,17,12,9};
    const unsigned was=gear;
    while(gear<3 && m.speed>=shift[gear])++gear;
    while(gear && m.speed<shift[gear-1]-2)--gear;
    if(gear>was && m.pedal>0) {shifting=true;shiftAt=now;}
    speed=unsigned(m.speed>40?40:m.speed);
    gas=m.pedal>0?unsigned(100*m.pedal):0;
    target=187+unsigned(m.speed*ratio[gear])+gas*(speed<5?160-20*speed:60)/100;
    stones=unsigned(100*m.gravel);
    const float brake=m.pedal<0?-m.pedal:0;
    const float slip=brake>m.skid?brake:m.skid;
    squeal=unsigned(100*slip*(m.speed<4?m.speed*.25f:1));
    if(m.crash>0 && (now-impactAt>80 || m.crash*100>crash)) {
      crash=1+unsigned(99*m.crash);
      barrier=m.rail;
      impactAt=now;
    }
    if(m.scrape>.03f) {
      rub=unsigned(100*m.scrape);
      metal=m.rail;
      scrapeAt=now;
    }
  }

  bool contact() const { return crash || rub; }

  Pulse next(uint32_t now) {
    // Follow shifts smoothly, independent of frame rate. Keep the motor
    // turning under an impact so the pitch is right when it returns.
    const auto dt=now-last;
    last=now;
    if(dt) {
      if(dt>=100)revs=target;
      else revs=(revs*32+target*dt+16)/(32+dt);
    }
    if(crash) {
      const auto age=now-impactAt;
      const unsigned length=48+crash*2;
      if(age>=length)crash=0;
      else {
        const unsigned envelope=(length-age)*(40+crash*88/100)/length;
        if(age<15)return {180+random(250),envelope,5};
        if(barrier && random(3)==0)return {1660+random(1320),envelope,3};
        return {200+random(200+envelope*13),envelope,2};
      }
    }
    // Rubbing a rail hisses higher than two cars brushing sides.
    if(rub && now-scrapeAt>=90)rub=0;
    if(rub && random(100)<25+rub/2)
      return {(metal?1170u:410u)+random(1700),20+rub,2};
    if(squeal && random(100)<squeal/2) {
      const unsigned wobble=((now>>2)&31);
      return {825+speed*16+4*(wobble<16?wobble:31-wobble)+random(100),10+squeal/2,4};
    }
    // More wheel speed gives more frequent tread noise. The loaded
    // fraction of the tyres on gravel adds irregular, louder strikes.
    if(speed && random(100)<speed+stones/3) {
      if(random(100)<stones)return {400+random(2050),20+random(35+speed),2};
      return {650+speed*12+random(620),4+speed/2,2};
    }
    // Lift briefly between gears to separate each run up through the revs.
    if(shifting && now-shiftAt>=66)shifting=false;
    if(shifting)return {180+random(34),18,8};
    const unsigned bark=15+speed+gas/2;
    if(revs>380 && random(100)<gas/4)return {revs/2+random(15),bark+14,8};
    if(random(100)<gas/8)return {2*revs+random(42),bark*3/4,4};
    return {revs-8+random(17),bark-random(bark/3),7};
  }

  // Noise bursts for the other games share the independent sound RNG.
  // Physics and target positions are identical even with the piezo muted.
  Pulse burst(Cue cue,unsigned age) {
    if(cue==Cue::Blast) {
      if(age<12)return {1730+random(1950),128,2};
      if(age<36)return {187+random(218),128,4};
      if(age>=144)return {};
      const unsigned tail=144-age;
      return {175+random(60+tail*11),tail,2};
    }
    if(cue==Cue::Splash) {
      if(age>=185)return {};
      const unsigned tail=185-age;
      return {460+random(200+tail*13),tail*2/3,3};
    }
    if(age>=145)return {};
    const unsigned crest=age<72?age:145-age;
    return {315+crest*6+random(380),10+crest,4};
  }
};
} // namespace keychain
