#pragma once
#include "RaceRenderer.h"
#include <stdio.h>

// To follow one frame, start at update() below. advance() feeds tilt
// into Heat::step() in RacePhysics.h. RaceDynamics.h computes the motion,
// then RaceRenderer.h draws the scene from the new car positions.
class Racing final : public keychain::Game {
  friend struct RacingDriver; // Host test driver supplies tilt through update().
  using Screen=keychain::Screen;
  enum class View { Courses, Countdown, Play, Pause, Result };
  View view;
  race::Heat heat;
  race::Renderer renderer;
  uint32_t countdown,debt;
  unsigned lapsDone;
  uint32_t splitAt,lastLap,confettiMs;
  static constexpr uint32_t confettiDuration=1650;
  float pedal,neutralY,neutralZ;
  uint8_t course,scroll;
  int8_t lean;
  uint32_t leanStart;
  bool repaint,locked,wheelPose;
  uint8_t outline[4][36];

  static float input(float g) {
    // Ignore the first 0.04 g of hand tremor. Map the next 0.34 g to the
    // full range, then restore the sign for left/right or brake/throttle.
    const float amount=race::clamp((fabsf(g)-.04f)/.34f,0,1);
    return g<0?-amount:amount;
  }

  float downhill(const keychain::Frame& f) const {
    // Turning an upright screen like a steering wheel moves some of
    // its downhill reading into X. Keep that twist out of the pedals.
    if(!wheelPose)return f.gravityY;
    const float r2=f.gravityX*f.gravityX+f.gravityY*f.gravityY;
    return copysignf(sqrtf(r2),f.gravityY);
  }
  void setNeutral(const keychain::Frame& f) {
    locked=true;
    if(f.relativeTilt)return; // The launcher captured the complete pose.
    wheelPose=fabsf(f.gravityY)>.45f;
    const float y=downhill(f),z=f.accelZ;
    const float length=sqrtf(y*y+z*z);
    // Use the normal axis as well as Y so a small pitch change still
    // has full effect at steep angles. Accept either sensor orientation.
    const float scale=length>.1f?(z<-.05f?-1.f:1.f)/length:0;
    neutralY=y*scale;
    neutralZ=scale?z*scale:1;
  }

  void grid() {
    locked=false;
    heat.reset(course);
    // The course stays fixed on the minimap. Cache its outline once
    // in the OLED's byte layout so map() only has to copy it and add
    // the four moving markers. Each byte holds eight vertical pixels.
    memset(outline,0,sizeof outline);
    for(auto& point:heat.track.points) {
      const int x=int(point.center.x/9+.5f),y=int(point.center.z/9+.5f);
      outline[y/8][x]|=1u<<(y%8);
    }
    pedal=0;
    debt=0;
    lapsDone=splitAt=lastLap=confettiMs=0;
    countdown=3000;
    view=View::Countdown;
    repaint=true;
  }
  // Ignore the tilt that selected Racing in Apps or returned from the race.
  // Reversing direction always works, even if no sample landed at centre.
  void resetPicker(float x) {
    locked=false;
    lean=x>.12f?1:x<-.12f?-1:0;
    scroll=0;
  }
  bool atEdge() const {
    return lean<0 ? course==0 : course==raceTracks::count-1;
  }
  void choose(const keychain::Frame& f) {
    const float x=f.gravityX,amount=fabsf(x);
    const int dir=x>0?1:-1;
    if(amount<.12f || dir!=lean) {
      if(lean && !atEdge())repaint=true;
      lean=scroll=0;
    }
    if(!lean && amount>=.18f) {
      lean=dir;
      if(atEdge())return;
      course+=dir;
      repaint=true;
      // A small nudge advances one card. Start the repeat indicator only
      // if there's another card in this direction.
      if(!atEdge()) {
        leanStart=f.nowMs;
        scroll=1;
      }
    }
    if(!scroll)return;
    constexpr unsigned holdMs=520;
    const uint32_t elapsed=f.nowMs-leanStart;
    if(amount>=.50f || elapsed>=holdMs) {
      course=lean>0?raceTracks::count-1:0;
      scroll=0;
      repaint=true;
    } else {
      const unsigned length=1+elapsed*12/holdMs;
      if(length!=scroll)repaint=true;
      scroll=length;
    }
  }
  void advance(const keychain::Frame& f,keychain::Motor& motor) {
    uint32_t ms=f.deltaMs;
    // Sine of the pitch difference, with the same dead zone as steering.
    const float throttle=input(f.relativeTilt ? -f.gravityY : neutralY*f.accelZ-neutralZ*downhill(f));
    if(view==View::Countdown) {
      const auto previous=countdown;
      countdown=ms<countdown?countdown-ms:0;
      repaint=!countdown || (previous-1)/1000!=(countdown-1)/1000 ||
              int(pedal*22)!=int(throttle*22);
      pedal=throttle;
      if(countdown) {
        if((previous-1)/1000!=(countdown-1)/1000)f.play(keychain::Cue::Tick);
        return;
      }
      f.play(keychain::Cue::Go);
      view=View::Play;
      // If this frame crossed GO, only its remaining milliseconds count
      // toward driving. The countdown itself adds no distance or lap time.
      ms-=previous;
      repaint=true;
    }
    // A long stall counts against the race time. Limit physics catch-up
    // work so a single stall can't overload every following frame.
    if(ms>160) { heat.elapsed+=ms-160;ms=160; }
    // Each tick advances the cars by 16 ms. Saving the leftover time
    // keeps handling consistent across display rates. For example, a
    // 35 ms frame with no previous debt runs two ticks and carries 3 ms.
    debt+=ms;
    const float wheel=input(f.gravityX);
    while(debt>=race::Heat::tick) {
      debt-=race::Heat::tick;
      pedal=throttle;
      heat.step(wheel,pedal);
      // Count the first forward crossing only. Reversing over the stripe
      // and crossing it again cannot replace a split with a shorter time.
      if(heat.cars[0].travel>=(lapsDone+1)*heat.track.length) {
        ++lapsDone;
        lastLap=heat.elapsed-splitAt;
        splitAt=heat.elapsed;
      }
      // Several 16 ms physics steps may share an OLED frame. Don't
      // lose a short impact, or repeat one during a zero-step frame.
      const auto& hit=heat.sound;
      if(hit.crash>motor.crash || (!motor.crash && hit.scrape>motor.scrape))
        motor.rail=hit.rail;
      motor.crash=fmaxf(hit.crash,motor.crash);
      motor.scrape=fmaxf(hit.scrape,motor.scrape);
      repaint=true;
      if(heat.cars[0].finished) {
        view=View::Result;
        f.play(keychain::Cue::Finish);
        reportScore(heat.elapsed,course);
        return;
      }
    }
  }

  void engine(const keychain::Frame& f,keychain::Motor m) const {
    if(!f.motor)return;
    if(view!=View::Play && view!=View::Countdown)return f.motor({});
    const auto& c=heat.cars[0];
    m.active=true;
    m.speed=c.velocity.length();
    m.pedal=pedal;
    m.skid=c.skid;
    if(c.roadNoise>=0)m.gravel=c.roadNoise;
    else {
      if(c.tipped() && c.height<1.08f)m.scrape=fmaxf(m.scrape,race::clamp(m.speed/12,0,1));
      m.speed=0; // No rolling noise when both wheels are clear.
    }
    f.motor(m);
  }

  void courses(Screen& s) const {
    using namespace pixel;
    fill(s,2,2,124,21);
    center(s,6,"RACING",2,false);
    for(int x=5;x<122;x+=5)
      for(int y=0;y<3;++y) {
        if(x>20 && x<105)continue;
        fill(s,x,5+y*5,5,5,(x/5+y)%2==0);
      }
    const bool inheritedTilt=lean && !scroll && !atEdge();
    center(s,29,locked?"COURSE LOCKED":inheritedTilt?"CENTER OR REVERSE":"HOLD TILT TO SCROLL");
    for(unsigned map=0;map<raceTracks::count;++map) {
      const int x=3+42*map;
      const bool selected=course==map;
      fill(s,x,41,38,32);
      if(!selected)fill(s,x+1,42,36,30,false);
      for(int i=0;i<race::Track::knots;++i)
        for(int j=0;j<16;++j) {
          const auto p=race::Track::curve(map,i,j/16.f);
          fill(s,x+1+int(p.x),41+int(p.z),2,2,!selected);
        }
    }
    center(s,79,raceTracks::names[course],2);
    if(!locked) {
      if(course>0)text(s,7,82,"<");
      if(course<raceTracks::count-1)text(s,116,82,">");
      if(scroll)fill(s,lean>0?116-scroll:12,85,scroll,2);
    }
    center(s,98,"FWD GAS / BACK BRAKE");
    fill(s,18,110,92,16);
    center(s,114,locked?"ANGLE SET":"TAP AT NEUTRAL",1,false);
  }
  void map(Screen& s) const {
    using namespace pixel;
    for(int i=0;i<4;++i)memcpy(s.pixels+(i+1)*128+92,outline[i],sizeof outline[i]);
    for(int i=3;i>=0;--i) {
      const auto& car=heat.cars[i];
      const int x=int(92.5f+car.position.x/9),y=int(8.5f+car.position.z/9);
      if(i) {
        fill(s,x-1,y-1,4,4,false);
        fill(s,x,y,2,2);
      } else {
        for(int j=-2;j<=2;++j) {
          fill(s,x+j,y-2+abs(j),1,5-2*abs(j),false);
          s.plot(x+j,y+2-abs(j));
          s.plot(x+j,y-2+abs(j));
        }
      }
    }
  }
  void hud(Screen& s) const {
    using namespace pixel;
    char label[24];
    const auto& car=heat.cars[0];
    const auto time=heat.elapsed;
    fill(s,0,0,92,23,false);
    snprintf(label,sizeof label,"LAP %u/%u",lapsDone+1,race::Heat::laps);
    text(s,8,3,label);
    snprintf(label,sizeof label,"POS %u/4",heat.rank);
    text(s,2,14,label);
    snprintf(label,sizeof label,"%3dKMH",int(car.velocity.length()*3.6f));
    text(s,55,3,label);
    snprintf(label,sizeof label,"%02u:%02u",unsigned(time/60000),unsigned(time/1000%60));
    text(s,59,14,label);
    map(s);
    fill(s,85,105,43,23,false);
    text(s,87,107,"G");text(s,87,117,"B");
    for(int i=0;i<2;++i) {
      const int y=108+10*i;
      const int amount=int(22*race::clamp(i?-pedal:pedal,0,1)+.5f);
      fill(s,94,y-2,25,1);fill(s,94,y+6,25,1);
      fill(s,94,y-2,1,9);fill(s,119,y-2,1,9);
      fill(s,96,y,amount,5);
    }
    if(view==View::Pause) {
      fill(s,5,40,118,47,false);
      fill(s,7,42,114,17);
      center(s,44,"PAUSED",2,false);
      pixel::text(s,10,64,"TAP TO RESUME");
      pixel::text(s,10,76,"DOUBLE FOR COURSES");
    } else if(view==View::Countdown || time<560) {
      char word[2]={char('1'+(countdown?countdown-1:0)/1000),0};
      const int w=countdown?25:42;
      fill(s,64-w/2,36,w,29,false);
      fill(s,65-w/2,37,w-2,27);
      center(s,40,countdown?word:"GO",3,false);
      if(countdown) {
        fill(s,53,69,23,11,false);
        center(s,71,"YOU");
        for(int i=0;i<5;++i)fill(s,60+i,81+i,9-2*i,1);
      }
    } else {
      const auto& road=heat.track.at(car.road.index);
      const char* message=nullptr;
      if(car.towable())message="TAP TO TOW";
      else if(car.tipped())message="ROLL!";
      else if(car.impacts)message="BUMP!";
      else if(fabsf(car.road.side)>6 && car.speed()<1) {
        const float steer=car.heading.right().dot(road.center+road.forward*12-car.position);
        message=steer>0?"TURN RIGHT >":"< TURN LEFT";
      } else if(car.heading.dot(road.forward)<-.1f)message="WRONG WAY";
      if(message) {
        fill(s,1,115,80,12);
        text(s,8,117,message,1,false);
      } else if(lapsDone && time-splitAt<2250) {
        split(s,4,108);
      }
    }
  }
  void split(Screen& s,int x,int y) const {
    char label[32];
    snprintf(label,sizeof label,"L%u %02u:%02u.%02u",lapsDone,unsigned(lastLap/60000),
             unsigned(lastLap/1000%60),unsigned(lastLap/10%100));
    pixel::fill(s,x,y,78,13,false);
    pixel::fill(s,x+1,y+1,76,11);
    pixel::text(s,x+6,y+3,label,1,false);
  }
  // Side fountains. Reconstruct each fleck from elapsed time, so no particle
  // pool or simulation steps are needed while the score overlay owns input.
  void confetti(Screen& s) const {
    if(confettiMs>=confettiDuration)return;
    for(int i=0;i<68;++i) {
      const int age=int(confettiMs)+70-i*7;
      if(age<0)continue;
      const int v=278+(i*47)%162;
      const int y=105+age*(age-v*3)/3500;
      const int flutter=abs(((age/27+i)&7)-4);
      const int offset=3+age*(2+(i*17)%42)/1000+flutter;
      const int x=i&1?126-offset:offset;
      // Leave each line of text and the retry button legible.
      const int margin=y<35?40:y<54?18:y<72?12:y<87?21:y<97?18:y<108?6:12;
      if(y<25 || y>120 || offset>margin)continue;
      pixel::fill(s,x,y,flutter<2?1:3,flutter>2?1:3);
    }
  }
  void draw(Screen& s) {
    using namespace pixel;
    s.clear();
    if(view==View::Courses)return courses(s);
    if(view==View::Result) {
      char label[24];
      fill(s,2,2,124,21);
      center(s,6,"FINISH!",2,false);
      center(s,27,raceTracks::names[course]);
      snprintf(label,sizeof label,"POS %u/4",heat.rank);
      center(s,39,label,2);
      const auto ms=heat.elapsed;
      snprintf(label,sizeof label,"%02u:%02u.%02u",unsigned(ms/60000),unsigned(ms/1000%60),unsigned(ms/10%100));
      center(s,57,label,2);
      split(s,25,74);
      pixel::text(s,10,90,"SET YOUR ANGLE");
      pixel::text(s,10,100,"DOUBLE FOR COURSES");
      fill(s,16,109,96,15);
      center(s,113,"TAP TO RETRY",1,false);
      confetti(s);
      return;
    }
    // The track and cars share a 3D depth buffer. Draw the 2D map and
    // instruments last so a passing car can never cover them.
    renderer.draw(s,heat);
    hud(s);
  }

 public:
  const char* name() const override { return "Racing"; }
  bool centerOnPress() const override { return view==View::Courses || view==View::Result; }
  void begin() override {
    view=View::Courses;
    course=0;
    resetPicker(0);
    repaint=true;
  }
  void celebrate(Screen& s,uint32_t elapsed) override {
    if(view!=View::Result || confettiMs>=confettiDuration)return;
    confettiMs=elapsed;
    draw(s);
  }
  void update(const keychain::Frame& f,Screen& s) override {
    keychain::Motor motor{};
    if(f.doubleTap) {
      view=View::Courses;
      resetPicker(f.gravityX);
      repaint=true;
    } else if(view==View::Courses || view==View::Result) {
      if(f.redraw)resetPicker(f.gravityX); // A menu hold consumed the release.
      if(view==View::Result && confettiMs<confettiDuration) {
        confettiMs=f.scoreClosed?confettiDuration:confettiMs+f.deltaMs;
        repaint=true;
      }
      // Freeze the starting angle and course on button down. The player
      // can lean on the gas while the double-tap window is still open.
      if(f.pressed || (!locked && (f.tapReleased || f.singleTap))) {
        setNeutral(f);
        if(view==View::Courses)repaint=true;
      }
      if(f.singleTap) {
        grid();
        f.play(keychain::Cue::Tick);
      }
      else if(view==View::Courses && !locked)choose(f);
    } else if(f.singleTap && view!=View::Countdown) {
      if(view==View::Play && heat.cars[0].towable())heat.tow(heat.cars[0]);
      else view=view==View::Play?View::Pause:View::Play;
      repaint=true;
    } else if(view==View::Play || view==View::Countdown)advance(f,motor);
    engine(f,motor);
    // A paused race can keep the last picture. The launcher requests
    // a fresh one after its own menu has borrowed the same screen.
    if(repaint || f.redraw)draw(s);
    repaint=false;
  }
};
