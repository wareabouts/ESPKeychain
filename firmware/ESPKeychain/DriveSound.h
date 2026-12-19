#pragma once

#include "Keychain.h"

namespace keychain {

// A single sustained pitch, with a brief downward bend for contact.
// Noise is reserved for the other games' effects.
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

  Pulse next(uint32_t now) {
    // Slew gently between revs instead of chopping among competing voices.
    const unsigned dt=now-last;
    last=now;
    if(dt>=400)revs=target;
    else if(dt)revs=(revs*86+target*dt+(86+dt)/2)/(86+dt);
    if(crash) {
      const unsigned duration=50+crash;
      const auto age=now-impactAt;
      if(age<duration) {
        const unsigned tail=duration-age;
        return {178+(barrier?236u:148u)*tail/duration,22+crash*tail/(duration*2),14};
      }
      crash=0;
    }
    if(rub && now-scrapeAt>=90)rub=0;
    if(shifting && now-shiftAt>=76)shifting=false;
    unsigned hz=revs;
    if(shifting) hz=hz*9/10;
    // Gentle vibrato for slip and gravel, always on the same voice.
    const unsigned t=(now/10)%16;
    const unsigned wave=t<8?t:16-t;
    hz+=wave*(squeal*2+stones+rub)/60;
    if(rub && metal)hz+=8;
    return {hz,9+speed/4+gas/7+squeal/13+rub/18,22};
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
