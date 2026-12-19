#include "Sound.h"
#include "Sand.h"
#include "Jelly.h"
#include "Labyrinth.h"
#include "Ink.h"
#include "Hunter.h"
#include "Orbit.h"
#include <cstdio>
namespace keychain {
bool powered() { return board.level[D1] == slideOn; }
}

// Exercise the same callback every game uses on the device. Racing has
// its own full race audio checks in racing.cpp.
static unsigned sounds;
static keychain::Cue last;
static void feedback() {
  using keychain::Cue;
  keychain::Frame f{};
  keychain::Screen screen;
  f.audio = [](Cue c) { ++sounds; last=c; };
  auto move=[&](keychain::Game& app, float x, float y, int frames, int taps=0) {
    sounds=0;
    f.gravityX=x;
    f.gravityY=y;
    f.deltaMs=16;
    for(int i=0;i<frames;++i) {
      f.nowMs+=16;
      f.singleTap=f.tapReleased=i==0 && taps==1;
      f.doubleTap=i==0 && taps==2;
      app.update(f,screen);
    }
    return sounds;
  };
  Sand sand;
  sand.begin();
  assert(!move(sand,0,1,120));
  assert(move(sand,0,-1,240)==1 && last==Cue::Pour);
  assert(move(sand,.7f,.7f,160)==1 && last==Cue::Pour);
  assert(move(sand,-.7f,-.7f,1,2) && last==Cue::Slosh && screen.panelOn);
  assert(move(sand,-.7f,-.7f,1,2) && last==Cue::Scatter && screen.panelOn);
  assert(!move(sand,0,1,1,1)); // Open Flow settings.
  move(sand,-.25f,.32f,20);
  assert(move(sand,-.25f,.32f,1,1)==1 && last==Cue::Scatter);

  Jelly jelly;
  jelly.begin();
  assert(!move(jelly,0,0,60));
  assert(move(jelly,1,0,240)==1 && last==Cue::Squish);
  assert(move(jelly,0,0,1,1)==1 && last==Cue::Bounce);

  Labyrinth maze;
  maze.begin();
  move(maze,0,0,1,1); // Begin rolling.
  assert(move(maze,-1,0,120)==1 && last==Cue::Clack);
  assert(move(maze,0,1,120)==2 && last==Cue::Clack);
  assert(move(maze,0,0,1,1)==1 && last==Cue::Tick);
  auto roll=[&](bool slow) {
    Labyrinth run;
    run.begin();
    move(run,0,0,1,1);
    if (slow) move(run,0,0,1,1);
    const auto ticks = move(run,1,0,44);
    assert(ticks && last==Cue::Roll);
    return ticks;
  };
  assert(roll(false) > roll(true));

  Ink ink;
  assert(move(ink,0,0,1,1)==1 && last==Cue::PenUp);
  assert(move(ink,0,0,1,1)==1 && last==Cue::PenDown);
  assert(move(ink,0,0,1,2)==1 && last==Cue::Scatter);

  Hunter hunter;
  hunter.begin();
  assert(hunter.soundtrack()==keychain::Song::Silent);
  move(hunter,0,0,1,1);
  assert(hunter.soundtrack()==keychain::Song::Gallery);
  assert(move(hunter,0,0,1,1)==1 && last==Cue::Blast);
  assert(move(hunter,0,0,3800)==1 && last==Cue::Finish);
  assert(hunter.soundtrack()==keychain::Song::Silent);
  Orbit orbit;
  orbit.begin();
  move(orbit,0,0,1,1);
  assert(orbit.soundtrack()==keychain::Song::Starfield);
  assert(move(orbit,0,0,1,1)==1 && last==Cue::Shoot);
}

int main() {
  using keychain::Cue;
  feedback();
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
  using keychain::Song;
  board.now=UINT32_MAX-100;
  speaker.track(Song::Starfield);
  speaker.poll();
  assert(pwm.hz==330 && pwm.duty && pwm.duty<medium+1);
  speaker.play(Cue::Finish);
  board.now+=85;
  speaker.poll();
  assert(pwm.hz==1319);
  board.now+=90;
  speaker.poll();
  assert(pwm.hz==2093);
  board.now+=170;
  speaker.poll();
  assert(!pwm.duty);
  board.now+=159;
  speaker.poll();
  assert(pwm.hz==784 && pwm.duty);
  speaker.track(Song::Silent);
  assert(!pwm.attached);
  speaker.track(Song::Gallery);
  speaker.poll();
  assert(pwm.hz==523 && pwm.duty);
  speaker.setMusic(false);
  assert(!pwm.attached && !speaker.musicEnabled());
  speaker.begin();
  speaker.track(Song::Gallery);
  speaker.poll();
  assert(!pwm.attached && !speaker.musicEnabled() && speaker.volume()==3);
  speaker.play(Cue::Shoot);
  assert(pwm.hz==2637 && pwm.duty);
  speaker.stop();
  speaker.setMusic(true);
  speaker.begin();
  assert(speaker.musicEnabled());

  for (auto cue:{Cue::Go, Cue::Tick, Cue::Bump, Cue::Skid, Cue::Finish, Cue::Fall,
                 Cue::Shoot, Cue::Hit, Cue::Scatter, Cue::Bounce, Cue::PenUp, Cue::PenDown,
                 Cue::Pour, Cue::Squish, Cue::Clack, Cue::Roll, Cue::Slosh, Cue::Splash,
                 Cue::Blast, Cue::Soft, Cue::Split, Cue::Merge}) {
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
