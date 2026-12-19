// Exercise the complete game with simulated button gestures and accelerometer
// samples. The preview is recorded from the exact 128 x 128 OLED buffer.
#include "Racing.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using keychain::Screen;
using keychain::Cue;
static unsigned ticks,starts,finishes;
static keychain::Motor motor{};
static bool skid,gravel,barrier,scrape;
static void telemetry(keychain::Motor m) {
  motor=m;
  skid|=m.skid>.6f;
  gravel|=m.gravel>.2f;
  barrier|=m.rail && m.crash>0;
  scrape|=m.scrape>0;
}
static void listen(Cue c) {
  ticks+=c==Cue::Tick;
  starts+=c==Cue::Go;
  finishes+=c==Cue::Finish;
}

static bool same(const Screen& a,const Screen& b) {
  return !memcmp(a.pixels,b.pixels,sizeof a.pixels);
}
struct RacingDriver {
  Racing game;
  Screen s;
  keychain::Frame f{};
  RacingDriver() {
    game.begin();
    f.nowMs=UINT32_MAX-1000;
    step(-.5f,0,0); // entering from the upper-left icon must not pick Mesa
    assert(s.dirty && !game.course);
    step(0,0);
    assert(!s.dirty);
  }
  void step(float x=0,float y=0,unsigned ms=40) {
    s.dirty=false;
    f.deltaMs=ms;
    f.nowMs+=ms;
    f.gravityX=x;f.gravityY=y;
    game.update(f,s);
    f.redraw=f.singleTap=f.doubleTap=f.pressed=f.tapReleased=false;
  }
  void tap(bool twice=false) {
    f.singleTap=!twice;
    f.doubleTap=twice;
    step(0,0,0);
  }
  void pose(float pitch,float turn=0,unsigned ms=40,int normal=1) {
    constexpr float rad=3.14159265f/180;
    f.accelZ=normal*cosf(pitch*rad);
    step(sinf(pitch*rad)*sinf(turn*rad),sinf(pitch*rad)*cosf(turn*rad),ms);
  }
  void redraw() {
    const auto before=s;
    s.clear();
    f.redraw=true;
    step(0,0,0);
    assert(s.dirty && same(s,before));
  }
  void select(unsigned id) {
    if(id)step(.3f);
    if(id==2)step(.3f,0,600);
    step();
    assert(game.course==id);
    tap();
    assert(game.view==Racing::View::Countdown);
    assert(game.heat.track.id==id);
  }
  void start(unsigned id=0) {
    select(id);
    step(0,-.5f,3000);
    assert(game.view==Racing::View::Play && game.heat.elapsed==0);
    assert(game.soundtrack()==keychain::Song::Silent);
  }
  int pedal(int y) const {
    int n=0;
    for(int x=96;x<118;++x)n+=(s.pixels[y/8*128+x]>>(y%8))&1;
    return n;
  }
  static float tilt(float value) {
    return value==0?0:copysignf(.04f+.34f*fabsf(value),value);
  }
  // Only the host test has a driver for the player's car.
  void drive(float pace=1.02f) {
    const auto& c=game.heat.cars[0];
    const auto& ahead=game.heat.track.at(c.road.index+3);
    const auto delta=ahead.center-c.position;
    const float v=c.speed();
    const float aim=delta.dot(c.heading.right())/delta.dot(delta);
    const float wheel=5.5f*aim*(1+.0016f*v*v)/.49f;
    const float desired=fminf(29,pace*game.heat.track.at(c.road.index+1).entry);
    step(tilt(race::clamp(wheel,-1,1)), -tilt(race::clamp(.35f*(desired-v),-1,1)));
  }
  void controls() {
    f.audio=listen;
    f.motor=telemetry;
    assert(game.centerOnPress());
    const auto ridge=s;
    step(.4f);
    assert(!same(s,ridge) && game.course==1);
    step(.4f,0,120);
    assert(game.course==1);
    step();
    step(-.4f);
    assert(game.course==0 && same(s,ridge));
    step();
    f.pressed=true;
    step(-.4f);
    f.tapReleased=true;
    step(-.4f);
    select(0);
    assert(!game.centerOnPress() && motor.active);
    step(0,-.4f,999);
    assert(motor.pedal==1 && !motor.speed);
    const auto three=s;
    step(0,-.4f,1);
    const auto two=s;
    step(0,-.4f,1000);
    assert(!same(s,two) && !same(three,two));
    step(.35f,-.4f,999);
    assert(game.countdown==1);
    for(auto& car:game.heat.cars)assert(car.travel==0 && car.speed()==0);
    step(0,-.4f,1);
    assert(game.view==Racing::View::Play && !game.heat.elapsed);
    assert(ticks==3 && starts==1);
    const auto grid=s;
    for(int i=0;i<40;++i)step(0,-.5f);
    assert(motor.pedal==1 && motor.speed>10);
    assert(pedal(110)==22 && !pedal(120));
    bool moved=false;
    for(int i=0;i<4;++i)
      moved|=memcmp(grid.pixels+(i+1)*128+92,s.pixels+(i+1)*128+92,36)!=0;
    assert(moved);
    redraw();
    for(int i=0;i<30;++i)step(0,.5f);
    assert(motor.pedal==-1 && motor.speed<.1f);
    assert(game.heat.cars[0].speed()<.1f && !pedal(110) && pedal(120)==22);
    tap();
    assert(!motor.active);
    const auto paused=s;
    const auto time=game.heat.elapsed;
    step(.5f,-.5f,5000);
    assert(same(paused,s) && time==game.heat.elapsed);
    redraw();
    tap(true);
    assert(!motor.active);
    assert(same(s,ridge));
    start();
    step(0,-.5f,400);
    assert(game.heat.elapsed==400 && game.heat.cars[0].travel<.3f);
  }
  void coursePicker() {
    const auto ridge=s;
    step(-.65f);
    assert(!game.course && same(s,ridge)); // No wrap to Mesa.
    step(.27f); // Sweep straight across, without a centred sample.
    assert(game.course==1);
    step(.27f,0,240);
    const auto scrolling=s;
    step(.04f);
    assert(game.course==1 && !same(s,scrolling));
    const auto harbor=s;
    step(-.08f,0,900);
    assert(game.course==1 && same(s,harbor));
    step(-.36f);
    assert(!game.course);
    f.nowMs=UINT32_MAX-200;
    step(.28f);
    step(.28f,0,460);
    assert(game.course==1);
    step(.28f,0,80);
    assert(game.course==2);
    const auto mesa=s;
    step(.85f,0,2000);
    assert(game.course==2 && same(s,mesa) && !s.dirty);
    step(-.65f);
    assert(!game.course && same(s,ridge));
    step(.2f);
    step(.6f);
    assert(game.course==2 && same(s,mesa));
    // The Apps gesture on resume should not take Mesa away.
    f.redraw=true;
    step(-.55f);
    step(-.55f,0,1000);
    assert(game.course==2);
    pose(70);
    assert(same(s,mesa));
    f.pressed=true;
    pose(70);
    f.tapReleased=true;
    pose(60,-35);
    f.singleTap=true;
    pose(55,-35,320);
    assert(game.heat.track.id==2 && game.view==Racing::View::Countdown);
    pose(70);
    assert(!pedal(110) && !pedal(120));
    tap(true);
    step(-.25f);
    step(-.25f,0,600);
    assert(!game.course && same(s,ridge));
    // A press just before a repeat keeps the highlighted middle course.
    step(.25f);
    step(.25f,0,460);
    f.pressed=true;
    step(.25f);
    f.tapReleased=true;
    step(.55f,0,80);
    f.singleTap=true;
    step(.65f,0,320);
    assert(game.heat.track.id==1 && game.view==Racing::View::Countdown);
  }
  void wheelControls(int normal,int dir) {
    f.pressed=true;
    pose(70,0,40,normal);
    f.tapReleased=true;
    pose(60,25,40,normal);
    f.singleTap=true;
    pose(45,0,320,normal);
    assert(game.view==Racing::View::Countdown && game.course==0);
    pose(70,0,3000,normal);
    assert(!pedal(110) && !pedal(120));
    for(int i=0;i<32;++i)pose(45,0,40,normal);
    const auto& car=game.heat.cars[0];
    assert(pedal(110)==22 && car.speed()>10);
    // Full steering-wheel turns at neutral must not feed the throttle.
    for(int i=0;i<6;++i)pose(70,dir*30,40,normal);
    assert(car.steer*dir>.9f && car.yawRate*dir>.1f);
    assert(!pedal(110) && !pedal(120));
    tap();
    pose(25,0,500,normal);
    tap();
    pose(70,0,40,normal);
    assert(!pedal(110) && !pedal(120));
    // Full brakes can take the screen through vertical.
    pose(95,0,40,normal);
    assert(!pedal(110) && pedal(120)==22);
  }
  void relativeTilt() {
    // An upright launch may have a raw Z axis of zero. With a relative
    // pose, the game should use the supplied axes without re-zeroing.
    f.relativeTilt=true;
    f.accelZ=0;
    start();
    for(int i=0;i<30;++i)step(0,-.4f);
    assert(pedal(110)==22 && game.heat.cars[0].speed()>10);
    step(-.5f,0,140);
    assert(game.heat.cars[0].steer<-.75f && !pedal(110) && !pedal(120));
    step(0,.4f);
    assert(pedal(120)==22);
  }
  void skid(bool record=false) {
    // The old scripted flip replay should now skid and stay upright.
    if(!record) {
      ::skid=gravel=barrier=scrape=false;
      f.motor=telemetry;
    }
    start();
    bool smoke=false,dust=false,spark=false;
    for(int frame=0;frame<160;++frame) {
      step(frame>=72 && frame<89?.45f:0,-.45f);
      assert(!game.heat.cars[0].tipped());
      game.heat.effects.draw([&](float,float,float,float,float,float,race::Kind kind,float) {
        smoke|=kind==race::Kind::Smoke;
        dust|=kind==race::Kind::Dust;
        spark|=kind==race::Kind::Spark;
      });
      if(record)emit();
      if(frame==84 || frame==101)redraw();
    }
    assert(smoke && dust && spark);
    if(!record)assert(::skid && gravel && barrier && scrape);
    const auto& car=game.heat.cars[0];
    assert(car.towable());
    const float distance=car.travel;
    const auto ms=game.heat.elapsed;
    tap();
    assert(!car.towable() && game.view==Racing::View::Play);
    assert(car.travel==distance && game.heat.elapsed==ms);
  }
  void trip(bool record=false) {
    // A much later turn starts with the outside tyres already in gravel.
    // Steering and gas are released before the body tips.
    start();
    bool entered=false,slid=false,tipped=false;
    for(int frame=0;frame<245;++frame) {
      step(frame>=105 && frame<117?.45f:0,frame<117?-.45f:0);
      const auto& car=game.heat.cars[0];
      entered|=fabsf(car.road.side)>race::asphalt;
      slid|=entered && fabsf(car.sideways())>5;
      if(car.tipped()) {
        assert(frame>117 && slid);
        tipped=true;
      }
      if(record && frame>=84)emit();
    }
    const auto& car=game.heat.cars[0];
    assert(tipped && car.towable() && fabsf(car.yawRate)<.05f);
    tap();
    assert(!car.tipped() && !car.towable());
    for(int i=0;i<30;++i) {
      step(0,-.4f);
      if(record)emit();
    }
    assert(car.speed()>5);
  }
  void camera() {
    RacingDriver other;
    start();
    other.start();
    for(int i=0;i<35;++i) {
      const float steer=i<30?0:.45f;
      step(-steer,-.5f);
      other.step(steer,-.5f);
    }
    assert(!same(s,other.s));
    assert(!memcmp(s.pixels,other.s.pixels,128*2));
    assert(pedal(110)==22 && other.pedal(110)==22);
    // Swap the draw order of two cars directly ahead in the same lane.
    game.heat.reset(0);
    auto& heat=game.heat;
    auto& a=heat.cars[1];
    auto& b=heat.cars[2];
    a.position=heat.cars[0].position+a.heading*5;
    b.position=heat.cars[0].position+b.heading*10;
    Screen frontFirst,backFirst;
    game.renderer.draw(frontFirst,heat);
    const auto temp=a;
    a=b;
    b=temp;
    game.renderer.draw(backFirst,heat);
    assert(same(frontFirst,backFirst));
  }
  unsigned finish(unsigned id,bool pause) {
    f.audio=listen;
    f.motor=telemetry;
    const unsigned previous=finishes;
    start(id);
    assert(!game.lapsDone && !game.splitAt && !game.lastLap);
    unsigned laps=0;
    uint32_t previousSplit=0;
    for(unsigned i=0;i<6000;++i) {
      if(i==100 && pause) {
        tap();step(1,0,3000);tap();
      }
      drive();
      if(game.lapsDone!=laps) {
        ++laps;
        assert(game.lapsDone==laps);
        assert(game.splitAt==previousSplit+game.lastLap && game.lastLap>10000);
        assert(game.heat.elapsed-game.splitAt<40);
        previousSplit=game.splitAt;
        // Non-final splits are in the bottom left, clear of the pedals.
        const bool final=laps==race::Heat::laps;
        Screen expected=s;
        game.split(expected,final?25:4,final?74:108);
        assert(same(expected,s));
      }
      const auto score=game.takeScore();
      if(score.value) {
        assert(!motor.active && game.centerOnPress());
        assert(game.heat.cars[0].finished && score.value==game.heat.elapsed);
        assert(finishes==previous+1);
        assert(score.category==id && game.heat.rank==1);
        assert(laps==race::Heat::laps && score.value==previousSplit);
        redraw();
        const Screen result=s;
        if(pause) {
          game.celebrate(s,480);  // Qualifying time, in the delay before initials.
          assert(!same(result,s));
          redraw();
          f.scoreClosed=true;
          step();
          f.scoreClosed=false;
        } else {
          step(0,0,480); // Outside the top five, the game owns every frame.
          assert(!same(result,s));
          step(0,0,1500);
        }
        step();
        assert(!s.dirty && game.heat.elapsed==score.value);
        assert(!game.takeScore().value);
        f.pressed=true;
        pose(55);
        f.singleTap=true;
        pose(20);
        assert(game.countdown==3000 && game.heat.track.id==id);
        pose(55);
        assert(!pedal(110) && !pedal(120));
        pose(30);
        assert(pedal(110)==22 && !pedal(120));
        return score.value;
      }
    }
    assert(false && "Three laps did not finish");
    return 0;
  }
  void recordFinish() {
    // Cut to the first split and then the final approach, using the same
    // controller as the full heat. Keep the OLED timing within each clip.
    start(2);
    for(int i=0;i<6000 && game.view==Racing::View::Play;++i) {
      drive();
      const float laps=game.heat.cars[0].travel/game.heat.track.length;
      if((laps>.93f && laps<1.06f) || laps>2.93f)emit();
    }
    assert(game.view==Racing::View::Result);
    for(int i=0;i<55;++i) { step();emit(); }
  }
  void emit() const { fwrite(s.pixels,1,sizeof s.pixels,stdout); }
};

static void preview() {
  RacingDriver d;
  d.skid(true);
  d.tap(true);
  d.trip(true);
  d.tap(true);
  // A single lean scrolls all the way to Mesa. Straighten before tapping.
  for(int i=0;i<56;++i) {
    d.step(i>=13 && i<35?.3f:0);
    d.emit();
  }
  d.f.pressed=true;
  d.step();
  d.emit();
  d.f.tapReleased=true;
  for(int i=0;i<8;++i) { d.step();d.emit(); }
  d.tap();
  for(int i=0;i<340;++i) {
    if(i<75)d.step(0,-.42f);
    else d.drive(1.12f);
    d.emit();
  }
  RacingDriver().recordFinish();
}
int main(int argc,char**) {
  if(argc>1)preview();
  else {
    RacingDriver().coursePicker();
    RacingDriver().controls();
    RacingDriver().relativeTilt();
    for(int normal:{-1,1})for(int dir:{-1,1})RacingDriver().wheelControls(normal,dir);
    RacingDriver().camera();
    RacingDriver().skid();
    RacingDriver().trip();
    for(unsigned i=0;i<raceTracks::count;++i) {
      const auto t=RacingDriver().finish(i,false);
      assert(t==RacingDriver().finish(i,true));
    }
    puts("Racing passed: controls, skid, gravel rollover, recovery and three timed races");
  }
}
