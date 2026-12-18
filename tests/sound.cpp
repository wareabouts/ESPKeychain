#include "Sound.h"
#include <cstdio>
namespace keychain {
bool powered() { return board.level[D1] == slideOn; }
}
int main() {
  using keychain::Cue;
  auto& speaker=keychain::speaker;
  board.level[D1]=slideOn;
  speaker.begin();
  assert(!speaker.volume() && !speaker.saveFailed());
  speaker.play(Cue::Go);
  assert(!pwm.attached && !fakeNvs::writes);

  board.now=UINT32_MAX-40;
  speaker.setVolume(1);
  const unsigned low=pwm.duty;
  assert(low && pwm.hz==1047 && fakeNvs::writes==1);
  board.now+=85;
  speaker.poll();
  assert(pwm.hz==1568 && pwm.duty==low);
  board.now+=110;
  speaker.poll();
  assert(!pwm.duty);
  speaker.setVolume(1);
  assert(fakeNvs::writes==1 && pwm.duty==low); // Hold to replay, no flash wear.
  speaker.setVolume(2);
  const unsigned medium=pwm.duty;
  assert(medium>low);
  speaker.setVolume(3);
  assert(pwm.duty>medium);
  speaker.begin();
  assert(speaker.volume()==3 && !pwm.attached);

  for (auto cue:{Cue::Go, Cue::Tick, Cue::Bump, Cue::Skid, Cue::Finish, Cue::Fall,
                 Cue::Shoot, Cue::Hit, Cue::Scatter, Cue::Bounce, Cue::PenUp, Cue::PenDown}) {
    speaker.play(cue);
    assert(pwm.duty && pwm.hz>0);
    for(int i=0;i<400;++i) { ++board.now; speaker.poll(); }
    assert(!pwm.duty);
  }
  speaker.play(Cue::Finish);
  speaker.setVolume(0);
  assert(!pwm.attached && !pwm.duty);
  pwm.fail=true;
  speaker.setVolume(2);
  assert(speaker.failed() && !pwm.attached);
  pwm.fail=false;
  speaker.setVolume(2);
  assert(!speaker.failed() && pwm.duty==medium);
  fakeNvs::failWrite=true;
  speaker.setVolume(1);
  assert(speaker.saveFailed() && pwm.duty==low);
  fakeNvs::failWrite=false;
  speaker.setVolume(1);
  assert(!speaker.saveFailed() && fakeNvs::flash["volume"][0]==1);
  board.level[D1]=slideOff;
  speaker.poll();
  assert(!pwm.attached && !pwm.duty);
  speaker.play(Cue::Go);
  assert(!pwm.attached);
  fakeNvs::flash["volume"][0]=255;
  speaker.begin();
  assert(speaker.saveFailed() && !speaker.volume());
  puts("Sound passed: volume, all cues, mute, replay, power, timer wrap, save and retry");
}
