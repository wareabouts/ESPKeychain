// Optional, repeatable board measurements. Enter via BENCH! on native USB.
// Separate game instances keep the active scene intact.
#include "Benchmark.h"
#ifdef ARDUINO
#include "Keychain.h"
#include "Devices.h"
#include "Sand.h"
#include "Labyrinth.h"
#include "Racing.h"
#include "Launcher.h"
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <new>
#include <algorithm>

namespace benchmark {
namespace {
using namespace keychain;
using devices::Traffic;
using devices::Result;

// One record per completed update. No USB prints inside timing windows.
struct Sample {
  uint32_t interval, logic, transfer;
  Traffic io;
};
constexpr unsigned capacity = 1024;
volatile uint32_t checksum;
static bool stop;
void checkButton() {
  if (digitalRead(D8)==LOW) stop=true;
}
bool running() {
  checkButton();
  return !stop && powered();
}

struct Suite {
  Sand sand;
  Labyrinth maze;
  Racing racing;
  Screen screen;
  Sample rows[capacity];
  uint32_t ordered[capacity];
  unsigned count = 0;
  unsigned reads = 0, updates = 0;
  Result error = Result::Ok;

  void add(uint32_t total, uint32_t cpu=0, uint32_t oled=0, Traffic io={}) {
    if (count<capacity) rows[count++]={total,cpu,oled,io};
  }
  void report(const char* group, const char* label, uint32_t Sample::*field=&Sample::interval) {
    if (!count) return;
    const bool ns = !strcmp(group,"cpu");
    uint64_t sum=0;
    uint32_t bytes=0, spans=0, slow=0, verySlow=0;
    for (unsigned i=0;i<count;++i) {
      uint32_t v=rows[i].*field;
      ordered[i]=v;
      sum+=v;
      if (field!=&Sample::logic) {
        bytes+=rows[i].io.bytes;
        spans+=rows[i].io.spans;
      }
      slow+=v>(ns?16666666u:16666u);
      verySlow+=v>(ns?33333333u:33333u);
    }
    std::sort(ordered,ordered+count);
    auto p = [&](unsigned n){ return unsigned(ordered[(n*count-1)/100]); };
    Serial.printf("ROW,%s,%s,%s,%u,%.3f,%u,%u,%u,%u,%.2f,%.2f,%u,%u\n",
        group,label,ns?"ns":"us",count,double(sum)/count,p(50),p(95),p(99),p(100),
        double(bytes)/count,double(spans)/count,unsigned(slow),unsigned(verySlow));
    delay(10);
  }

  bool show(Traffic& io) {
    if (!running()) return false;
    error=devices::show(screen.pixels,checkButton,&io);
    if (error==Result::Ok) ++updates;
    return error==Result::Ok && !stop;
  }
  bool tilt(int16_t& x,int16_t& y,int16_t& z) {
    error=devices::readTilt(x,y,z);
    if (error==Result::Ok) ++reads;
    return error==Result::Ok;
  }
  bool sensor() {
    count=0;
    double sum[3]={}, sq[3]={};
    for (int i=0;i<384;++i) {
      delay(3);
      if (!running()) return false;
      int16_t a[3];
      uint32_t t=micros();
      if (!tilt(a[0],a[1],a[2])) return false;
      add(micros()-t);
      for (int j=0;j<3;++j) { sum[j]+=a[j]; sq[j]+=int32_t(a[j])*a[j]; }
    }
    report("sensor","XYZ read");
    for (int j=0;j<3;++j) {
      double mean=sum[j]/count;
      Serial.printf("AXIS,%c,%.3f,%.3f\n",'X'+j,mean/16.384,
                    sqrt(fabs(sq[j]/count-mean*mean))/16.384);
    }
    return true;
  }

  // Make every addressed byte change while preserving average luminance.
  // The synthetic patterns run with panel drive disabled to prevent flicker.
  bool display() {
    if ((error=devices::setPanel(false))!=Result::Ok) return false;
    struct Pattern { const char* label; int w,pages,runs,repeat; };
    const Pattern patterns[]={
      {"Unchanged probe",0,0,0,120},{"One pixel",1,1,1,160},
      {"8 x 8",8,1,1,144},{"16 x 16",16,2,1,120},{"32 x 32",32,4,1,80},
      {"64 x 64",64,8,1,64},{"96 x 96",96,12,1,48},
      {"One page",128,1,1,100},{"Two pages",128,2,1,72},
      {"Four pages",128,4,1,64},{"Five pages",128,5,1,60},{"Eight pages",128,8,1,56},
      {"Full screen",128,16,1,64},{"Thin vertical",1,16,1,96},
      {"16 small patches",8,4,4,80},{"64 small patches",8,16,4,48}
    };
    Traffic io;
    for (auto pattern:patterns) {
      screen.clear();
      if (!show(io)) return false;
      count=0;
      for (int i=0;i<pattern.repeat;++i) {
        delay(1);
        for (int p=0;p<pattern.pages;++p) for(int r=0;r<pattern.runs;++r)
          memset(screen.pixels+128*p+(128/pattern.runs)*r,
                 pattern.w==1 ? (i&1) : (i&1 ? 0x44 : 0x22),pattern.w);
        const uint32_t t=micros();
        if (!show(io)) return false;
        add(micros()-t,0,0,io);
      }
      report("display",pattern.label);
    }
    screen.clear();
    return show(io) && (error=devices::setPanel(true))==Result::Ok;
  }

  // Opaque register use prevents a constant result or dead loop from folding
  // away. Each timed batch uses the same number of dependent operations.
  template<class F> bool kernel(const char* label,unsigned iterations,F body) {
    count=0;
    for (int i=-1;i<64;++i) {
      delay(1);
      if (!running()) return false;
      uint32_t t=micros();
      body(iterations);
      uint32_t elapsed=micros()-t;
      if (i>=0) add((elapsed*1000u+iterations/2)/iterations);
    }
    report("cpu",label);
    return true;
  }

  bool cpu() {
    if (!kernel("Integer multiply-add",24000,[](unsigned n){
      uint32_t x=checksum;
      while(n--) x=x*1664525u+1013904223u;
      checksum=x;
    })) return false;
    if (!kernel("Fixed tilt step",16000,[](unsigned n){
      int32_t v=int32_t(checksum&255),p=0;
      while(n--){v=(v*63>>6)+8; p+=v;}
      checksum=p;
    })) return false;
    if (!kernel("Float tilt step",1500,[](unsigned n){
      float v=float(checksum&255),p=0;
      while(n--){v=v*0.984375f+8.0f; p+=v;}
      checksum=uint32_t(p);
    })) return false;
    if (!kernel("Double tilt step",1200,[](unsigned n){
      double v=double(checksum&255),p=0;
      while(n--){v=v*0.984375+8.; p+=v;}
      checksum=uint32_t(p);
    })) return false;
    if (!kernel("Float square root",900,[](unsigned n){
      float acc=0;
      while(n--) acc+=sqrtf(float(n));
      checksum=uint32_t(acc);
    })) return false;
    if (!kernel("Float sine",600,[](unsigned n){
      float acc=0;
      while(n--) acc+=sinf(float(n)*.01f);
      checksum=uint32_t(acc+600);
    })) return false;
    if (!kernel("Plot one point",8000,[&](unsigned n){
      while(n--) screen.plot(n&127,(n*77)&127);
      checksum=screen.pixels[0];
    })) return false;
    if (!kernel("Clear 2048 bytes",512,[&](unsigned n){
      while(n--){screen.clear(); asm volatile("" ::: "memory");}
    })) return false;
    if (!kernel("Copy 2048 bytes",512,[&](unsigned n){
      while(n--){memcpy(screen.pixels,ordered,sizeof screen.pixels);asm volatile("" ::: "memory");}
    })) return false;
    for (unsigned steps : {1u,2u,4u,8u}) {
      Frame f{};
      f.deltaMs=steps*8;
      sand.begin();
      const char* names[]={"Sand 8 ms","Sand 16 ms","Sand 32 ms","Sand 64 ms"};
      count=0;
      for (unsigned k=0;k<192;++k) {
        delay(1);
        if (!running()) return false;
        f.gravityX=(k*steps/64)%2?.73f:-.73f;
        f.gravityY=(k*steps/64)%2?-.66f:.66f;
        const uint32_t t=micros();
        sand.update(f,screen);
        add((micros()-t)*1000u);
      }
      report("cpu",names[steps==1?0:steps==2?1:steps==4?2:3]);
    }
    return true;
  }

  bool menuTest() {
    // Benchmark switching without flashing the selected row at the viewer.
    if ((error=devices::setPanel(false))!=Result::Ok) return false;
    Launcher::App apps[] = {{sand,"FLOW","TUNE",Launcher::Icon::Flow},
                            {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze}};
    Scores scores;
    Launcher launcher(apps,nullptr,&scores);
    launcher.begin();
    Traffic io;
    uint32_t t=0;
    float tiltX=-.35f, tiltY=-.33f; // Upper left opens Apps.
    enum Event { Tilt, Press, Hold, Release, Tap, Confirm, Back };
    auto step = [&](Event event,uint32_t ms,bool timed=false) {
      Frame f{};
      f.nowMs=t+=ms;
      f.deltaMs=ms;
      f.gravityX=tiltX; f.gravityY=tiltY; f.accelZ=1;
      f.held=event==Press || event==Hold;
      f.pressed=event==Press;
      f.longPress=event==Hold;
      f.tapReleased=event==Tap || event==Back;
      f.released=event==Release || f.tapReleased;
      f.singleTap=event==Confirm;
      f.doubleTap=event==Back;
      screen.dirty=false;
      uint32_t start=micros();
      launcher.update(f,screen);
      if (!screen.dirty) return !timed;
      if (!show(io)) return false;
      if (timed) add(micros()-start,0,0,io);
      delay(2);
      return true;
    };
    auto open = [&](bool timed) {
      if (!step(Press,32) || !step(Hold,holdMs,timed) || !step(Release,50)) return false;
      tiltX=tiltY=0;
      if (!step(Tilt,500) || !step(Tilt,320) || strcmp(launcher.name(),"Menu")) return false;
      tiltX=-.35f; tiltY=-.33f;
      return step(Tilt,130);
    };
    auto tap = [&] { return step(Press,40) && step(Tap,50); };
    if (!step(Tilt,0)) return false;
    // Show the intermediate latch frames, but time only the transition
    // frames. A double tap from Home returns to the active game.
    count=0;
    for(int i=0;i<12;++i) {
      if (!open(true) || !tap() || !step(Press,80) || !step(Back,50,true)
          || strcmp(launcher.name(),"FLOW")) return false;
    }
    report("menu","Center prompt and resume Flow");
    if (!open(false) || !tap() || !step(Confirm,321) || strcmp(launcher.name(),"Apps")) return false;
    count=0;
    for(int i=0;i<32;++i) {
      tiltX=-tiltX;
      if (!step(Tilt,40,true)) return false;
    }
    report("menu","Move highlight");
    tiltX=.4f;
    if (!step(Tilt,80) || !tap() || !step(Confirm,321)) return false;
    tiltX=tiltY=0;
    if (!step(Tilt,500) || !step(Tilt,320) || strcmp(launcher.name(),"LABYRINTH")) return false;
    screen.clear();
    return show(io) && (error=devices::setPanel(true))==Result::Ok;
  }

  enum Mode { Gentle, Across, Vertical, Corner, OtherCorner, Pour, Ball, Fine };
  // Reproduce runtime pacing with real sensor reads. The scripted vector
  // replaces just the sample, keeping the physical XIAO still throughout.
  bool replay(const char* label,Mode mode) {
    bool ball=mode>=Ball;
    bool reverse=mode>=Across && mode<=OtherCorner;
    Game& game=ball?static_cast<Game&>(maze):static_cast<Game&>(sand);
    const float gx[]={0,.995f,.10f,.7071f,.55f,.36f,1,1};
    const float gy[]={.92f,.10f,.995f,.7071f,-.835f,.92f,0,0};
    Traffic io;
    count=0;
    const int turns=reverse?6:ball?4:1;
    game.begin();
    uint32_t total=0;
    for(int turn=0;turn<turns;++turn) {
      int sign=(turn&1)?-1:1;
      Frame f{};
      f.gravityX=sign*gx[mode];
      f.gravityY=sign*gy[mode];
      if (ball) {
        game.begin();
        f.singleTap=true; // skip introduction
        game.update(f,screen);
        if (mode==Fine) game.update(f,screen); // activate precision
        f.singleTap=false;
        if (sign<0) {
          // Start the reverse trial at the far end of Ribbon's first corridor.
          f.gravityX=1;
          f.deltaMs=64;
          for (int i=0;i<48;++i) game.update(f,screen);
          f.gravityX=-1;
        }
      } else {
        f.deltaMs=16;
        for (int i=0;i<84;++i) {
          if (!(i%12)) { delay(1); if (!running()) return false; }
          game.update(f,screen);
        }
      }
      if (!show(io)) return false;
      unsigned duration=reverse?240:0;
      unsigned end=reverse?duration+420:ball?(mode==Fine?1950:850):2750;
      uint32_t start=millis(), last=start, poll=start-8, prior=0;
      while (millis()-start<end) {
        delay(1);
        if (!running()) return false;
        const uint32_t now=millis(), elapsed=now-start;
        if (now-poll>=8) {
          int16_t x,y,z;
          if (!tilt(x,y,z)) return false;
          poll=now;
        }
        f.singleTap=false;
        if (reverse) {
          float scale=elapsed<duration?cosf(3.14159265f*elapsed/duration):-1.f;
          f.gravityX=(mode==Vertical?1:sign*scale)*gx[mode];
          f.gravityY=(mode==Across?1:sign*scale)*gy[mode];
        } else if (mode==Gentle) {
          f.gravityX=.34f*sinf(elapsed*.0045f);
        } else if(mode==Pour) {
          if(last==start || elapsed/680!=(last-start)/680) sand.scatter();
        }
        f.nowMs=millis();
        f.deltaMs=f.nowMs-last;
        last=f.nowMs;
        screen.dirty=false;
        uint32_t a=micros();
        game.update(f,screen);
        uint32_t b=micros();
        if (!screen.dirty) continue;
        if (!show(io)) return false;
        uint32_t c=micros();
        // Only count intervals bounded by two actual pixel writes, never
        // initialization, the idle gap between turns or address-only probes.
        if (io.spans && elapsed>=duration/3) {
          if (prior) add(c-prior,b-a,c-b,io);
          prior=c;
        }
      }
      total+=millis()-start;
    }
    if (!count || count==capacity) return false;
    Serial.printf("WINDOW,%s,%u,%u\n",label,total,unsigned(turns));
    report("game",label);
    report("logic",label,&Sample::logic);
    report("transfer",label,&Sample::transfer);
    return true;
  }

  bool raceTest() {
    // Hold full throttle on Ridge, then steer hard through a skid and
    // into the gravel. Loop pacing includes the sensor, physics and OLED.
    Frame f{};
    racing.begin();
    f.singleTap=true;
    racing.update(f,screen);
    f.singleTap=false;
    f.deltaMs=3000;
    racing.update(f,screen);
    Traffic io{};
    if (!show(io)) return false;
    count=0;
    uint32_t start=millis(),last=start,poll=start,prior=0;
    while (millis()-start<4400) {
      delay(1);
      if (!running()) return false;
      const uint32_t now=millis();
      if (now-poll>=8) {
        int16_t x,y,z;
        if (!tilt(x,y,z)) return false;
        poll=now;
      }
      f.nowMs=now-start;
      f.deltaMs=now-last;
      last=now;
      f.gravityY=-.45f;
      f.gravityX=f.nowMs>=2880 && f.nowMs<3560?.45f:0;
      screen.dirty=false;
      const uint32_t a=micros();
      racing.update(f,screen);
      const uint32_t b=micros();
      if (!screen.dirty) continue;
      if (!show(io)) return false;
      const uint32_t c=micros();
      if (io.spans) {
        if (prior) add(c-prior,b-a,c-b,io);
        prior=c;
      }
    }
    if (!count || count==capacity) return false;
    report("game","Racing");
    report("logic","Racing",&Sample::logic);
    report("transfer","Racing",&Sample::transfer);
    return true;
  }

  bool measure() {
    return running() && raceTest() && sensor() && cpu() && display() && menuTest()
        && replay("Gentle tilt", Gentle) && replay("Left to right", Across)
        && replay("Top to bottom", Vertical) && replay("Corner to corner", Corner)
        && replay("Off-axis diagonal", OtherCorner) && replay("Repeated scatter", Pour)
        && replay("Labyrinth", Ball) && replay("Labyrinth slow", Fine);
  }
};
} // namespace

void run() {
  uint32_t start=millis();
  stop=false;
  Serial.printf("BEGIN,2,%u,%u,%u,%u,%u,%u,%u\n",
    unsigned(ESP.getCpuFreqMHz()),unsigned(Wire.getClock()),unsigned(ESP.getHeapSize()),
    unsigned(ESP.getFreeHeap()),unsigned(ESP.getMaxAllocHeap()),
    unsigned(ESP.getSketchSize()),unsigned(sizeof(Suite)));
  Suite* suite=new(std::nothrow) Suite;
  if(!suite) {
    Serial.println("ABORT,Not enough memory. Restart with the slide ON and retry.");
    return;
  }
  const bool ok=suite->measure();
  const unsigned reads=suite->reads, updates=suite->updates;
  Result error=suite->error;
  delete suite;
  if (!ok) {
    if (stop || !powered()) Serial.println("ABORT,Cancelled. Release D8 and keep the slide ON to retry.");
    else if (error==Result::Motion) Serial.println("ABORT,IMU read failed. Check GY-521 wiring before retrying.");
    else if (error==Result::Display) Serial.println("ABORT,OLED write failed. Check SH1107 wiring before retrying.");
    else Serial.println("ABORT,Unexpected replay state. Restart and retry.");
    return;
  }
  Serial.printf("END,%u,%u,%u,%u,%u,%u\n",unsigned(millis()-start),reads,updates,
                unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),
                unsigned(uxTaskGetStackHighWaterMark(nullptr)));
}
}  // namespace benchmark
#endif
