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
    const float angle=6.28318530718f*(c-'A')/26;
    f.gravityX=.6f*std::sin(angle);
    f.gravityY=-.6f*std::cos(angle);
  }
  Result step(unsigned ms=34) {
    f.nowMs+=ms;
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
      step();
      assert(tap()==Result::Stay);
    }
  }
};

void checkWheel() {
  // Verify all 26 radial sectors and latching across a change in tilt.
  for (char c='A'; c<='Z'; ++c) {
    fakeNvs::flash.clear();
    Run r;
    assert(r.offer(Table::Hunter,1270));
    assert(r.scores.state==State::Initials);
    r.tilt(c);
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
  assert(r.back()==Result::Menu && !fakeNvs::flash.count("orbit1"));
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
  assert(r.scores.state==State::ReadError && r.back()==Result::Menu);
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
      else assert(in.redraw && !in.deltaMs && !in.singleTap && !in.tapReleased);
    }
  } app;
  Scores scores;
  Launcher::App apps[]={{app,"SHOOT","FIRE",menu::Icon::Target,Table::Hunter}};
  Launcher launcher(apps,nullptr,&scores);
  launcher.begin();
  Frame f{};
  auto tick=[&](unsigned ms) {
    f.nowMs+=ms;
    launcher.update(f,s);
    f.singleTap=f.tapReleased=false;
  };
  tick(0);
  tick(950);
  assert(!strcmp(launcher.name(),"Scores"));
  for (unsigned j=0;j<4;++j) {
    f.tapReleased=true;
    tick(40);
    f.singleTap=true;
    tick(321);
  }
  assert(!strcmp(launcher.name(),"SHOOT") && app.updates==2);
  assert(!strcmp(saved("hunter1").name,"AAA"));
}

int main(int argc,char**) {
  if (argc==1) {
    checkWheel();
    checkFlash();
    checkCourses();
    checkLauncher();
    puts("Scores passed: 26 sectors, undo, cancel, points, 16 mazes, three circuits, Classic, pause, persistence and retry");
    return 0;
  }
  preview=true;
  Run r;
  r.tilt('A');
  r.offer(Table::Hunter,680);
  capture(5);
  for (int i=1;i<=16;++i) {
    r.tilt('A'+(i<=13 ? i : 26-i));
    r.step();
    capture();
    if (i==8 || i==13 || i==16) {
      r.tap();
      capture(i==16 ? 12 : 5);
      if (i==16) break;
    }
  }
}
