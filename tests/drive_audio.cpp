#include "Sound.h"
#include "RacePhysics.h"
#include <cstdio>

namespace keychain {
bool powered() { return board.level[D1]==slideOn; }
}
using namespace keychain;

// Count what actually reaches the PWM pin, sampling at the rate of
// a full-width display page transfer.
struct Trace {
  unsigned changes=0, high=0, energy=0, peak=0, previous=0;
  unsigned base=0, samples=0;
  unsigned rumble() const { assert(samples); return base/samples; }
  void sample(unsigned ms) {
    for(unsigned i=0;i<ms;i+=3) {
      speaker.poll();
      if (pwm.duty) {
        assert(pwm.attached && pwm.hz>=170 && pwm.hz<4000);
        changes+=pwm.hz!=previous;
        previous=pwm.hz;
        if(pwm.hz<650) { base+=pwm.hz; ++samples; }
        high+=pwm.hz>1100;
        energy+=pwm.duty;
        if(pwm.duty>peak)peak=pwm.duty;
      }
      board.now+=3;
    }
  }
};

static Trace listen(Motor m) {
  speaker.drive(m);
  Trace{}.sample(270);
  Trace trace;
  trace.sample(1200);
  return trace;
}

static void driving() {
  speaker.setVolume(3);
  speaker.stop();
  Motor m{};
  m.active=true;
  const auto idle=listen(m);
  assert(idle.changes<4 && !idle.high && idle.previous<230);
  m.pedal=1;
  const auto rev=listen(m);
  assert(rev.energy>idle.energy && rev.rumble()>320);
  m.pedal=0;
  m.speed=11;
  assert(listen(m).rumble()>500);
  m.speed=12;
  assert(listen(m).rumble()<480); // First upshift.
  m.speed=24;
  const auto asphalt=listen(m);
  m.gravel=1;
  const auto rough=listen(m);
  assert(!rough.high && rough.changes>asphalt.changes && rough.peak<35);
  m.gravel=0;
  m.pedal=-1;
  const auto brakes=listen(m);
  assert(!brakes.high && brakes.peak<40 && brakes.energy>asphalt.energy);
  m.speed=0;
  assert(!listen(m).high); // No squealing at rest.
  m.speed=25;
  m.pedal=0;
  m.skid=1;
  const auto skid=listen(m);
  assert(!skid.high && skid.changes>30 && skid.peak<40);
  m.skid=0;
  m.rail=true;
  m.crash=1;
  speaker.drive(m);
  Trace impact;
  impact.sample(120);
  assert(impact.peak>45 && impact.peak<=72 && impact.changes>=6 && !impact.high);
  m.crash=0;
  speaker.drive(m);
  Trace{}.sample(200);
  m.scrape=1;
  Trace scrape;
  for(int i=0;i<12;++i) {
    speaker.drive(m);
    scrape.sample(72);
  }
  assert(!scrape.high && scrape.changes>12 && scrape.peak<40);
  speaker.drive({});
  assert(!pwm.attached && !pwm.duty);
  speaker.drive(m);
  speaker.play(Cue::Tick);
  Trace{}.sample(30);
  assert(pwm.hz==880);
  Trace{}.sample(120);
  assert(pwm.duty && pwm.hz!=880);
  board.level[D1]=slideOff;
  speaker.poll();
  assert(!pwm.attached && !pwm.duty);
  board.level[D1]=slideOn;
}

static void contact() {
  race::Heat heat{};
  heat.reset(0);
  auto& a=heat.cars[0];
  auto& b=heat.cars[1];
  b.position=a.position+a.heading.right()*1.5f;
  a.velocity=a.heading*20+a.heading.right()*3;
  assert(heat.bump(a,b));
  const auto gentle=heat.sound;
  assert(gentle.crash>0 && gentle.scrape>.9f && !gentle.rail);
  heat.reset(0);
  b.position=a.position+a.heading*2.5f;
  a.velocity=a.heading*24;
  assert(heat.bump(a,b));
  assert(heat.sound.crash>gentle.crash && heat.sound.scrape<.01f && !heat.sound.rail);
  heat.reset(0);
  heat.cars[2].position=b.position+b.heading*2.5f;
  b.velocity=b.heading*24;
  assert(heat.bump(b,heat.cars[2]));
  assert(!heat.sound.crash && !heat.sound.scrape);
}

int main() {
  board.level[D1]=slideOn;
  board.now=UINT32_MAX-600;
  speaker.begin();
  driving();
  contact();
  for(Cue cue:{Cue::Blast,Cue::Splash,Cue::Slosh}) {
    board.now=UINT32_MAX-31;
    speaker.play(cue);
    Trace t;
    t.sample(205);
    assert(t.changes>15 && !pwm.duty);
  }
  speaker.track(Song::Gallery);
  speaker.poll();
  speaker.play(Cue::Blast);
  Trace{}.sample(340);
  assert(pwm.hz==659); // Music resumed on the third beat.
  speaker.stop();
  speaker.setVolume(1);
  speaker.play(Cue::Blast);
  Trace quiet;
  quiet.sample(110);
  assert(quiet.peak==5);
  speaker.setVolume(0);
  assert(!pwm.duty && !pwm.attached);
  Motor m{};
  m.active=true;
  assert(!listen(m).energy && !pwm.attached);
  puts("Drive audio passed: revs, shift, tyres, brake, skid, collision strength, scrape, bursts and mute");
}
