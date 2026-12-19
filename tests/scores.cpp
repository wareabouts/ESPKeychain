#include "Launcher.h"
#include <cmath>
#include <cassert>
#include <cstdio>

using Table=Scores::Table;
using State=Scores::State;
using Result=Scores::Result;
using Frame=keychain::Frame;
using Screen=keychain::Screen;
static Screen s;
static bool preview;
static void capture(int n=1) {
  if (preview) while (n--) fwrite(s.pixels,1,sizeof s.pixels,stdout);
}
static Scores::Record saved(const char* key,int i=0) {
  Scores::Record r{};
  const auto& bytes=fakeNvs::flash.at(key);
  assert((i+1)*sizeof r<=bytes.size());
  memcpy(&r,&bytes[i*sizeof r],sizeof r);
  return r;
}

struct Run {
  Scores scores;
  Frame f{};
  Run() { f.nowMs=UINT32_MAX-170; }
  void tilt(char c) {
    const char* rows[]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
    for (int i=0;i<3;++i) if (auto* key=strchr(rows[i],c)) {
      f.gravityX=(128*(key-rows[i]+.5f)/strlen(rows[i])-64)/125.f;
      f.gravityY=(58+21*i-64)/125.f;
    }
  }
  Result step(unsigned ms=34) {
    f.nowMs+=ms;
    f.deltaMs=ms;
    auto result=scores.update(f,s);
    f.singleTap=f.tapReleased=f.doubleTap=f.pressed=false;
    return result;
  }
  Result tap() {
    f.tapReleased=true;
    step(60);
    f.singleTap=true;
    return step(330);
  }
  Result back() {
    f.tapReleased=true;
    step();
    f.doubleTap=f.tapReleased=true;
    return step(80);
  }
  bool offer(Table id,uint32_t value,uint8_t level=0) {
    if (!scores.offer(id,{value,level},f.nowMs)) return false;
    f.singleTap=true; // Late confirmation of the shot that ended the game.
    step(330);
    step(600);
    return true;
  }
  void initials(const char* chars) {
    for (;*chars;++chars) {
      tilt(*chars);
      for (int i=0;i<12;++i) step(16);
      assert(tap()==Result::Stay);
    }
    if (scores.state==State::Confirm) assert(tap()==Result::Stay);
  }
};

void checkKeys() {
  // Verify all 26 letter keys and latching across a change in tilt.
  for (char c='A'; c<='Z'; ++c) {
    fakeNvs::flash.clear();
    Run r;
    assert(r.offer(Table::Hunter,1270));
    assert(r.scores.state==State::Initials);
    r.tilt(c);
    for (int i=0;i<12;++i) r.step(16);
    r.f.pressed=true;
    r.step();
    r.tilt('F');
    r.tap();
    r.initials("Z");
    assert(r.back()==Result::Stay);
    r.initials("AB");
    assert(r.scores.state==State::Saved);
    const auto a=saved("hunter1");
    assert(a.value==1270 && a.name[0]==c && !strcmp(a.name+1,"AB"));
    assert(r.tap()==Result::Continue);
  }
  Run r;
  assert(r.offer(Table::Orbit,70));
  assert(r.back()==Result::Continue && !fakeNvs::flash.count("orbit1"));
}

void checkReview() {
  fakeNvs::flash.clear();
  Run r;
  r.tilt('A');
  assert(r.offer(Table::Swarm,720));
  r.f.tapReleased=true;
  r.step(30);
  const auto before=s;
  r.tilt('P');
  r.step(40);
  assert(memcmp(before.pixels,s.pixels,sizeof s.pixels)); // No 320 ms freeze.
  r.f.singleTap=true; r.step(300);
  r.initials("B");
  r.tilt('C'); r.step(500); r.tap();
  assert(r.scores.state==State::Confirm && fakeNvs::flash.empty());
  assert(r.back()==Result::Stay && r.scores.state==State::Initials);
  r.initials("D");
  assert(!strcmp(saved("swarm1").name,"ABD"));
  Run flight, runner;
  assert(flight.offer(Table::Dogfight,200));
  flight.initials("ACE");
  assert(runner.offer(Table::Gino,800));
  runner.initials("RUN");
  assert(saved("flight1").value==200 && saved("gino1").value==800);
  assert(saved("swarm1").value==720);
}

void checkFlash() {
  fakeNvs::flash.clear();
  fakeNvs::writes=0;
  for (int points : {100,250,400,180,320,360}) {
    Run r;
    assert(r.offer(Table::Hunter,points));
    r.initials("INK");
  }
  Run r;
  assert(!r.offer(Table::Hunter,180));
  assert(!r.offer(Table::Orbit,0));
  assert(fakeNvs::writes==6);
  int i=0;
  for (unsigned points : {400,360,320,250,180})
    assert(saved("hunter1",i++).value==points);
  for (uint8_t j=0;j<16;++j) {
    Run m;
    assert(m.offer(Table::Maze,2000+j,j));
    m.initials("MAZ");
    assert(!m.offer(Table::Maze,2100,j));
  }
  assert(!r.offer(Table::Maze,10,16));
  assert(r.offer(Table::Maze,1847,0));
  r.initials("WIN");
  for (int j=0;j<16;++j) assert(saved("maze1",j).value==unsigned(j?2000+j:1847));
  assert(saved("hunter1").value==400);
  // Race times rank from fastest to slowest, independently of points and mazes.
  for (int ms : {46240,50720,41320,42760,70120,55560}) {
    Run race;
    assert(race.offer(Table::Racing,ms));
    race.initials("CAR");
    assert(race.scores.state==State::Saved);
  }
  assert(!r.offer(Table::Racing,56000));
  assert(!r.offer(Table::Racing,0));
  i=0;
  for (unsigned ms : {41320,42760,46240,50720,55560})
    assert(saved("ridge1",i++).value==ms);
  assert(saved("maze1").value==1847 && saved("hunter1").value==400);
  assert(r.offer(Table::Orbit,600));
  r.initials("ORB");
  fakeNvs::failRead=true;
  assert(r.offer(Table::Orbit,700));
  assert(r.scores.state==State::ReadError);
  fakeNvs::failRead=false;
  r.tap();
  assert(r.scores.state==State::Initials);
  fakeNvs::failWrite=true;
  r.initials("TRY");
  assert(r.scores.state==State::WriteError && saved("orbit1").value==600);
  fakeNvs::failWrite=false;
  r.tap();
  assert(r.scores.state==State::Saved && saved("orbit1",1).value==600);
  assert(!strcmp(saved("orbit1").name,"TRY"));
  fakeNvs::flash["orbit1"].resize(7);
  assert(r.offer(Table::Orbit,990));
  assert(r.scores.state==State::ReadError && r.back()==Result::Continue);
  assert(fakeNvs::flash["orbit1"].size()==7);
}

void checkCourses() {
  fakeNvs::flash.clear();
  Run r;
  assert(!r.offer(Table::Racing,100,3)); // Classic can't accept new times.
  assert(!r.offer(Table::Racing,100,255));
  const char* keys[]={"ridge1","harbor1","mesa1"};
  for (uint8_t i=0;i<raceTracks::count;++i) {
    assert(r.offer(Table::Racing,40000+i,i));
    assert(r.scores.currentPage()==Scores::racingPage+i);
    r.initials("CAR");
    assert(r.scores.state==State::Saved);
  }
  assert(!fakeNvs::flash.count("racing1"));
  r.scores.browse(Scores::racingPage);
  for (unsigned i=0;i<raceTracks::count;++i) {
    assert(saved(keys[i]).value==40000+i && !saved(keys[i],1).value);
    assert(r.scores.currentPage()==Scores::racingPage+i);
    r.tap();
  }
  assert(r.scores.currentPage()==Scores::racingPage);

  // Seed a complete table in the previous build's format.
  const auto classic=fakeNvs::flash.at("ridge1");
  fakeNvs::flash["racing1"]=classic;
  assert(r.offer(Table::Racing,36000,0));
  r.initials("NEW");
  assert(saved("ridge1").value==36000);
  const int writes=fakeNvs::writes;
  r.scores.browse(Scores::classicPage-1);
  fakeNvs::failRead=true;
  r.tap();
  assert(r.scores.state==State::ReadError);
  fakeNvs::failRead=false;
  r.tap();
  assert(r.scores.state==State::Browse && r.scores.currentPage()==Scores::classicPage);
  r.tap();
  assert(r.scores.currentPage()==Scores::racingPage && r.back()==Result::Menu);
  assert(fakeNvs::writes==writes && fakeNvs::flash.at("racing1")==classic);
}

void checkLauncher() {
  fakeNvs::flash.clear();
  struct Scorer : keychain::Game {
    int updates=0;
    void update(const Frame& in,Screen&) override {
      if (++updates==1) reportScore(400);
      else assert(in.scoreClosed && in.redraw && !in.deltaMs && !in.singleTap && !in.tapReleased);
    }
  } app;
  Scores scores;
  Launcher::App apps[]={{app,"SHOOT","FIRE",menu::Icon::Target,Table::Hunter}};
  Launcher launcher(apps,nullptr,&scores);
  launcher.begin();
  Frame f{};
  auto tick=[&](unsigned ms) {
    f.nowMs+=ms;
    f.deltaMs=ms;
    launcher.update(f,s);
    f.singleTap=f.tapReleased=false;
  };
  tick(0);
  f.gravityX=-.455f; f.gravityY=.12f; // A on the second row.
  tick(950);
  assert(!strcmp(launcher.name(),"Scores"));
  for (unsigned j=0;j<5;++j) {
    f.tapReleased=true;
    tick(40);
    f.singleTap=true;
    tick(321);
  }
  assert(!strcmp(launcher.name(),"SHOOT") && app.updates==2);
  assert(!strcmp(saved("hunter1").name,"AAA"));
  app.updates=0;
  launcher.begin();
  tick(0); tick(950);
  f.tapReleased=true; tick(40);
  f.tapReleased=f.doubleTap=true; tick(40);
  assert(!strcmp(launcher.name(),"SHOOT") && app.updates==2);
  assert(!saved("hunter1",1).value);
}

int main(int argc,char**) {
  if (argc==1) {
    checkKeys();
    checkReview();
    checkFlash();
    checkCourses();
    checkLauncher();
    puts("Scores passed: 26 keys, undo, cancel, points, 16 mazes, three circuits, Classic, pause, persistence and retry");
    return 0;
  }
  preview=true;
  Run r;
  r.tilt('A');
  r.offer(Table::Hunter,680);
  capture(5);
  for (char c : {'I','N','K'}) {
    r.tilt(c);
    for (int i=0;i<5;++i) { r.step();capture(); }
    r.tap();
    capture(c=='K'?12:4);
  }
  r.tap(); capture(12);
}
