#pragma once
#include "Pixel.h"
#include "Bezel.h"
#include <stdio.h>

// Gino carries a spark across the sky islands. Positions describe the
// middle of his feet. A ledge supports them only on a downward crossing.
// Read update() for the controls, step() for one physics tick and
// playfield() for the picture. Keeping those jobs separate lets Gino
// take several short physics steps before the next screen refresh.
class Gino final : public keychain::Game {
  friend struct GinoDriver;
  using Frame=keychain::Frame;
  using Screen=keychain::Screen;
  using Cue=keychain::Cue;
  enum class View { Title, Play, Clear, Lost, Won };
  enum Feature { Gem, Spark, Beetle, Wasp, Lift, Gate };
  struct Island {
    uint8_t gap, width, top;
    Feature feature;
  };
  struct Stage { const char* name; Island route[16]; };
  // Gaps precede each island. The fifth crossing combines the moving
  // docks, low-flying wasps and short run-ups from the earlier courses.
  static constexpr Stage stages[]={
    {"SKY MEADOW", {
      {0,74,103,Spark},{10,53,94,Gem},{12,78,100,Beetle},{14,45,88,Gem},
      {12,61,78,Beetle},{16,38,92,Gem},{12,62,100,Gate}
    }},
    {"WIND FARM", {
      {0,60,100,Spark},{14,62,85,Beetle},{12,34,73,Gem},{17,75,94,Wasp},
      {12,52,104,Spark},{14,36,87,Gem},{15,63,75,Beetle},{19,55,90,Gate}
    }},
    {"RAIN DOCKS", {
      {0,62,104,Spark},{14,43,92,Lift},{16,60,84,Beetle},{15,40,74,Gem},
      {22,37,90,Lift},{16,76,96,Wasp},{14,40,96,Spark},{17,38,85,Lift},
      {15,59,78,Beetle},{20,57,96,Gate}
    }},
    {"SUN SPIRES", {
      {0,56,105,Gem},{16,32,90,Gem},{15,68,77,Wasp},{22,53,99,Spark},
      {13,35,85,Gem},{17,60,70,Beetle},{23,36,82,Gem},{19,71,97,Wasp},
      {18,32,99,Gem},{15,61,87,Beetle},{18,54,78,Gate}
    }},
    {"MOON GATE", {
      {0,60,99,Spark},{16,57,87,Beetle},{18,34,80,Lift},{21,31,92,Gem},
      {18,73,104,Wasp},{17,35,90,Gem},{16,54,75,Beetle},{24,33,94,Lift},
      {20,41,101,Spark},{17,70,88,Wasp},{18,32,77,Gem},{25,34,95,Lift},
      {15,60,86,Beetle},{18,54,74,Gate}
    }}
  };
  static constexpr int stageCount=sizeof stages/sizeof *stages;
  // Fixed-point movement keeps fractions between ticks. One pixel is
  // 128 units, so a velocity of 64 moves half a pixel every 10 ms.
  // Platforms and the camera use whole pixels. Divide by unit to draw.
  static constexpr int unit=128, tickMs=10;
  struct Point { int x,y; };
  View view=View::Title;
  int stage=0, hearts=3, sparks=1, points=0;
  int left[16]{}, end=0;
  int x=0,y=0,vx=0,vy=0,facing=1,camera=0,ground=0,checkpoint=0;
  int grace=0,queued=0,invulnerable=0,fallen=0;
  int blast=0,dust=0;
  Point origin{}, puff{};
  uint32_t taken=0, time=0, run=0;
  unsigned debt=0;
  bool first=true, waitForUp=false, joinedTap=false;

  static int limit(int n,int a,int b) { return n<a?a:n>b?b:n; }
  static int mag(int n) { return n<0?-n:n; }
  // Fold time into a repeating climb and descent. Varying the time
  // divisor changes speed, and adding an offset staggers the lifts.
  static int wave(unsigned t,int amplitude) {
    return amplitude-mag(int(t%(4*amplitude))-2*amplitude);
  }
  const Island& island(int i) const { return stages[stage].route[i]; }
  int right(int i) const { return left[i]+island(i).width; }
  int middle(int i) const { return left[i]+island(i).width/2; }
  int surface(int i) const {
    return island(i).top + (island(i).feature==Lift ? wave(time/6+i*9,6) : 0);
  }
  // This checks horizontal overlap only. Allow the center of Gino's
  // feet a few pixels past either edge before he loses his footing.
  bool on(int i) const { return x>=(left[i]-3)*unit && x<=(right(i)+2)*unit; }
  bool present(int i) const { return !(taken & (1u<<i)); }
  bool foe(int i) const {
    return island(i).feature==Beetle || island(i).feature==Wasp;
  }
  // Enemies patrol in local coordinates. Render and contact tests use
  // the same phase, including after a menu pause.
  Point object(int i) const {
    const int mx=middle(i), top=surface(i);
    if(foe(i)) {
      const bool flying=island(i).feature==Wasp;
      return {mx+wave(time/(flying?3:5)+i*7,island(i).width/2-10),
              top-(flying ? 18+wave(time/5,5) : 5)};
    }
    return {mx,top-12+wave(time/10+i*2,2)};
  }

  void place(int at) {
    ground=at;
    x=(at ? middle(at) : 14)*unit;
    y=surface(at)*unit;
    facing=1;
    grace=8;
    vx=vy=fallen=queued=dust=blast=0;
    camera=limit(x/unit-44,0,right(end)-128);
  }
  void startStage() {
    time=run=debt=taken=0;
    left[0]=checkpoint=invulnerable=0;
    // Build absolute world positions once, from left to right. Gate
    // marks the end, so each route needs one within its array bounds.
    // Changing one island's width shifts every later island with it.
    for(end=0;island(end).feature!=Gate;++end)
      left[end+1]=right(end)+island(end+1).gap;
    place(0);
    view=View::Play;
    joinedTap=true;  // A quick jump after Start is not an item use.
  }
  void result(View next,const Frame& f) {
    view=next;
    waitForUp=f.held;
    if(next==View::Lost || next==View::Won) reportScore(points);
    f.play(next==View::Lost ? Cue::Fall : Cue::Finish);
  }
  void hurt(const Frame& f,bool pit) {
    if(!hearts || (!pit && invulnerable)) return;
    if(!--hearts) return result(View::Lost,f);
    invulnerable=140;
    queued=grace=0;
    ground=-1;
    if(pit) {
      fallen=45;
      f.play(Cue::Fall);
    } else {
      vy=-142;
      vx=-facing*112;
      f.play(Cue::Bump);
    }
  }
  void burst(const Frame& f) {
    if(!sparks || blast) return;
    --sparks;
    blast=24;
    origin={x/unit,y/unit-8};
    f.play(Cue::Scatter);
  }
  void touch(int i,const Frame& f,int oldY) {
    const auto kind=island(i).feature;
    const Point p=object(i);
    const int dx=mag(p.x-x/unit),dy=mag(p.y-(y/unit-7));
    if(kind==Gate) {
      if(ground==i && x/unit>=p.x) {
        points+=150;
        if(stage==stageCount-1) points+=100*hearts;
        result(stage==stageCount-1 ? View::Won : View::Clear,f);
      }
      return;
    }
    if(foe(i)) {
      // The shock wave expands from the spot where the spark fired,
      // even as Gino runs away. Compare squared distances to test the
      // circle without taking a square root for every enemy.
      const int ax=p.x-origin.x,ay=p.y-origin.y;
      const int r=(25-blast)*4;
      if(blast && ax*ax+ay*ay<=r*r) {
        points+=25;
      } else if(dx<=8 && dy<=10) {
        // Check the previous foot height too. Overlapping a foe while
        // rising or running into its side costs a heart. Arriving from
        // above while descending gives the bounce below.
        if(vy<0 || oldY/unit>p.y+1) return hurt(f,false);
        // Spring off the enemy. A stomp doesn't use an item.
        points+=25;
        vy=-170;
        ground=-1;
        grace=0;
        f.play(Cue::Squish);
      } else return;
    } else {
      if(dx>7 || dy>12) return;
      if(kind==Spark && sparks<3) ++sparks;
      points+=10;
      f.play(kind==Spark ? Cue::Hit : Cue::Tick);
    }
    puff=p;
    dust=16;
    taken|=1u<<i;
  }

  // The cap is 70 px/s. An ordinary jump travels up to 43 px and
  // rises 29 px. Buffer early taps and allow 80 ms after leaving a lip.
  void step(const Frame& f,int desired) {
    ++time;
    if(invulnerable) --invulnerable;
    if(fallen) {
      if(!--fallen) place(checkpoint);
      return;
    }
    if(dust)--dust;
    if(blast)--blast;
    // Ride a moving platform by matching its current height. grace
    // counts down after stepping off, while queued remembers a jump
    // pressed just before landing. Either can forgive a near miss.
    if(ground>=0) { y=surface(ground)*unit; grace=8; }
    else if(grace)--grace;
    if(queued) {
      --queued;
      if(grace) {
        queued=grace=0;
        vy=-247;
        ground=-1;
        f.play(Cue::Bounce);
      }
    }

    // Tilt sets a target speed. Close the gap by a limited amount
    // each tick, so reversing takes longer in the air than on land.
    const int accel=ground>=0 ? 13 : 8;
    vx+=limit(desired-vx,-accel,accel);
    x=limit(x+vx,9*unit,(right(end)-9)*unit);
    if(desired) facing=desired>0 ? 1 : -1;
    if(ground>=0 && !on(ground)) ground=-1;
    const int oldY=y;
    if(ground<0) {
      // Y grows downward. A negative launch speed first carries Gino
      // up, then gravity adds 8 each tick until he falls. Limiting the
      // downward speed keeps each fall step under three pixels.
      vy=limit(vy+8,-247,300);
      y+=vy;
      for(int i=0;i<=end;++i) if(on(i)) {
        const int top=surface(i)*unit;
        // The feet can skip over the exact platform height in one tick.
        // Look for a crossing from above, allowing a lift one pixel of
        // motion. Upward jumps can pass straight through the ledge.
        const int slop=island(i).feature==Lift ? unit : 0;
        if(vy>=0 && oldY<=top+slop && y>=top) {
          y=top;
          vy=0;
          ground=i;
          if(i>checkpoint) {
            checkpoint=i;
            points+=5;
          }
          break;
        }
      }
      if(y>141*unit) return hurt(f,true);
    } else run+=mag(vx);
    // Keep the left edge stable when backtracking. Look ahead when moving right.
    // Clamp the camera into a window around Gino. While his screen
    // X stays between 34 and 50 the camera can stay still. The second
    // clamp stops the view from scrolling past either end of the map.
    camera=limit(camera,x/unit-50,x/unit-34);
    camera=limit(camera,0,right(end)-128);
    for(int i=0;i<=end && view==View::Play;++i)
      if(present(i))touch(i,f,oldY);
  }

  // In the sprite rows, space shows the scene, a dot is a dark cutout
  // and # lights a pixel. The bandana and boots move separately.
  static void row(Screen& s,int x,int y,const char* bits,int direction=1,int scale=1) {
    // A negative direction walks across the screen from right to left.
    // That lets both facings share the same drawing.
    for(;*bits;++bits,x+=direction*scale) if(*bits!=' ')
      pixel::fill(s,x,y,scale,scale,*bits=='#');
  }

  static void runner(Screen& s,int cx,int feet,int dir,int pose,int scale=1) {
    static constexpr const char* coat[]={
      "    .##..##.##.",
      "    .########. ",
      "   .#........#.",
      "  .###########.",
      "  .##..###.#.#.",
      " .##..#.##.#.#.",
      " .#.#..#######.",
      ".##.#...###..  ",
      ".#.#..#####.##.",
      ".##..#.#.##.##.",
      ".#..##.#..##.  ",
      "   ...#####.   "
    };
    static constexpr const char* shoes[][3]={
      {"     .##.##.  ","     .##.##.  ","     .##.###. "},
      {"    .##..###. ","  .###.  .##. ","  .##.   .###."},
      {"     .####.   ","      .##.    ","      .###.   "},
      {"   .###..##.  ","   .##. .##.  ","   ...  .###. "},
      {"      .##.##. ","    .###. ... ","    .##.      "}
    };
    auto line=[&](int x,int y,const char* bits) {
      row(s,cx+x*dir*scale,feet+(y-15)*scale,bits,dir,scale);
    };
    // Dark surround keeps moving hills and windmill spokes off the runner.
    pixel::fill(s,cx-8*scale,feet-15*scale,16*scale,12*scale,false);
    pixel::fill(s,cx-6*scale,feet-16*scale,12*scale,16*scale,false);
    for(int j=0;j<12;++j) line(-8,j,coat[j]);
    for(int j=0;j<3;++j) line(-8,12+j,shoes[pose][j]);
    line(-11,3,"...#.##");
    if(pose==2 || pose==4) {
      line(-11,2,".###.#");
      line(-11,1," ##.");
    } else {
      line(-11,4,".###.#");
      line(-11,5," ##.");
    }
  }

  static void bolt(Screen& s,int x,int y) {
    static constexpr const char* bits[]={
      "   ##","  ## "," ### ","#####","  ## "," ##  "," #   "
    };
    for(int j=0;j<7;++j) row(s,x-2,y+j-3,bits[j]);
  }
  void objectArt(Screen& s,int i) const {
    using namespace pixel;
    const Point p=object(i);
    // The camera stores the world X of the screen's left edge. An object
    // at world X 200 appears at pixel 50 when the camera reaches 150.
    // Leave a little room offscreen so a partly visible sprite still draws.
    const int cx=p.x-camera, cy=p.y;
    if(cx<-15 || cx>142)return;
    const auto kind=island(i).feature;
    if(kind==Gate) {
      const int top=surface(i)-29;
      // The exit is an arched doorway with a pulsing arrow.
      for(int j=0;j<29;++j) {
        int w=j<4 ? 5+j : 9;
        fill(s,cx-w,top+j,2*w+1,1,j<3);
        for(int side=-1;side<=1;side+=2)
          fill(s,cx+side*(w-1)-1,top+j,3,1,j!=10 && j!=25);
      }
      for(int j=-3;j<=3;++j)
        fill(s,cx-mag(j)+1+wave(time/10,1),top+15+j,2,1);
      fill(s,cx-11,top+27,23,2);
    } else if(foe(i)) {
      // Two white shells and a dark visor. Wasps have animated wings.
      const bool fly=kind==Wasp;
      const bool lift=(time/(fly?7:12))&1;
      fill(s,cx-7,cy-4,15,9,false);
      if(fly) {
        for(int d=-1;d<=1;d+=2) for(int j=0;j<4;++j)
          fill(s,cx+(5+j)*d,cy-2+(lift?-j:j),1,3);
      } else {
        for(int j=-1;j<=1;++j)
          fill(s,cx+4*j+(lift?0:-2),cy+4,3,1);
      }
      row(s,cx-6,cy-4,"   #######");
      row(s,cx-6,cy-3,"  ###.##.##");
      row(s,cx-6,cy-2," ###########");
      row(s,cx-6,cy-1," #..#...#..#");
      row(s,cx-6,cy  ," #..##.##..#");
      row(s,cx-6,cy+1," ##.......##");
      row(s,cx-6,cy+2,fly?" ###########":"####.###.####");
      row(s,cx-6,cy+3,"   #######");
    } else if(kind==Spark) {
      fill(s,cx-5,cy-6,11,13,false);
      fill(s,cx-3,cy-6,7,1);
      fill(s,cx-3,cy+6,7,1);
      fill(s,cx-5,cy-4,1,9);
      fill(s,cx+5,cy-4,1,9);
      bolt(s,cx,cy);
    } else {
      for(int j=-4;j<=4;++j) {
        int w=4-mag(j);
        fill(s,cx-w-1,cy+j,2*w+3,1,false);
        dot(s,cx-w,cy+j);
        dot(s,cx+w,cy+j);
        if(w>1) dot(s,cx-1,cy+j);
      }
      if(time/12%3==0) {
        fill(s,cx+3,cy-5,3,1);
        fill(s,cx+4,cy-6,1,3);
      }
    }
  }

  void scenery(Screen& s) const {
    using namespace pixel;
    // Distant skyline scrolls a quarter as fast as the islands.
    int sun=101-camera/14;
    for(int j=-9;j<=9;++j) {
      int w=9;
      while(w*w+j*j>86)--w;
      if(stage==4) {
        fill(s,sun-w,35+j,2*w+1,1);
        if(mag(j)<8) fill(s,sun-w+4,35+j,2*w+1,1,false);
      } else if(j<1 || j%3) fill(s,sun-w,35+j,2*w+1,1);
    }
    for(int i=0;i<25;++i) {
      const int x=(160+i*67-camera/6)%160, y=19+i*17%43;
      if(stage==2) {
        for(int j=0;j<3;++j) dot(s,x+j/2,y+(int(time/2)+i*3)%32+j);
      } else if(stage==4) {
        dot(s,x,y);
        if((time/30+i)%9==0) { fill(s,x-1,y,3,1);fill(s,x,y-1,1,3); }
      } else if(i<3) {
        fill(s,x,y,19,1);
        fill(s,x+5,y-3,7,1);
        fill(s,x+3,y-2,1,2);
        fill(s,x+13,y-2,1,2);
        fill(s,x+18,y+3,6,1);
      }
    }
    for(int x=0;x<128;++x) {
      const int local=x+camera/4;
      int y=62+wave(local/2,10)+wave(local/3,6);
      if(stage==3) y=59+wave(local/16,2)*7;
      dot(s,x,y);
      if(local%4==0) dot(s,x,y+3);
      if(local%8==4) dot(s,x,y+7);
    }
    for(int i=0;i<6;++i) {
      const int x=i*82+23-camera/2;
      if(x<-20 || x>147)continue;
      const int y=39+(i%3)*6;
      if(stage==1) {
        for(int j=3;j<27;++j) {
          fill(s,x-j/7-1,y+j,2*j/7+3,1,false);
          dot(s,x-j/7-1,y+j);
          dot(s,x+j/7+1,y+j);
        }
        for(int k=0;k<4;++k) {
          const int phase=time/6+k*16;
          for(int j=2;j<=14;++j) {
            const int u=wave(phase,16)*j/16, v=wave(phase+16,16)*j/16;
            const int width=j>7?2:1;
            fill(s,x+u,y+v,width,width);
          }
        }
        fill(s,x-1,y-1,3,3);
      } else if(stage==2 || stage==3) {
        fill(s,x-4,y+2,9,24);
        fill(s,x-3,y+3,7,23,false);
        fill(s,x-5,y,11,1);
        fill(s,x-6,y+2,13,1);
        if(stage==2) {
          fill(s,x-2,y-6,5,6);
          fill(s,x-1,y-5,3,4,false);
          fill(s,x-3,y-6,7,1);
          fill(s,x-2,y+7,5,2);
        } else for(int j=-2;j<=2;j+=2) fill(s,x+j,y+5,1,19);
      } else if(stage==0) {
        for(int k=0;k<3;++k) {
          const int cx=x+k*7,top=y+7-k%2*6;
          for(int j=0;j<12;++j) {
            int w=j/3;
            dot(s,cx-w,top+j); dot(s,cx+w,top+j);
          }
          fill(s,cx-3,top+12,7,1);
          fill(s,cx,top+13,1,4);
        }
      }
    }
  }

  void ledge(Screen& s,int i) const {
    using namespace pixel;
    const int x=left[i]-camera, w=island(i).width, y=surface(i);
    if(x>=128 || x+w<=0) return;
    fill(s,x,y,w,3);
    fill(s,x+1,y+3,w-2,6,false);
    fill(s,x+1,y+3,1,4);
    fill(s,x+w-2,y+3,1,4);
    const bool lift=island(i).feature==Lift;
    fill(s,x+2,y+7,w-4,1);
    if(lift) {
      for(int u=5;u<w-5;u+=5)
        for(int j=-1;j<=1;++j) dot(s,x+u+j,y+4+mag(j));
      for(int d=-1;d<=1;d+=2)
        fill(s,x+w/2+d*7,y+9,1,(time/4)%5+1);
    } else {
      for(int u=4;u<w-3;u+=6) {
        fill(s,x+u,y+3,2,1+(u+i)%4);
        if(stage==0 || stage==4) dot(s,x+u+2,y+9+(u+i)%3);
      }
      if(stage>0 && stage<4)
        for(int side=0;side<2;++side) {
          const int leg=x+(side?w-9:6);
          fill(s,leg,y+8,1,115-y);
          fill(s,leg+3,y+8,1,115-y);
        }
    }
  }

  void hud(Screen& s) const {
    using namespace pixel;
    char label[24];
    for(int i=0;i<hearts;++i) {
      int u=9+i*9;
      row(s,u,4,".##.##.");
      row(s,u,5,"#######");
      for(int j=0;j<4;++j)fill(s,u+j,6+j,7-j*2,1);
    }
    snprintf(label,sizeof label,"%d/%d",stage+1,stageCount);
    text(s,40,3,label);
    bolt(s,67,6);
    snprintf(label,sizeof label,"%d",sparks);
    text(s,73,3,label);
    snprintf(label,sizeof label,"%05d",points);
    text(s,90,3,label);
    fill(s,7,13,114,1);
    fill(s,7,12,114*checkpoint/end,3);
  }

  void playfield(Screen& s) const {
    using namespace pixel;
    scenery(s);
    for(int i=0;i<=end;++i) {
      ledge(s,i);
      if(present(i)) objectArt(s,i);
    }
    if(!fallen && (!invulnerable || time%8<5)) {
      // Use distance traveled on the ground to cycle the three running
      // poses. Five pixels always buy one stride frame, even at low speed.
      int pose=ground<0 ? 4 : mag(vx)<10 ? 0 : 1+(run/unit/5)%3;
      runner(s,x/unit-camera,y/unit,facing,pose);
    }
    if(dust) for(int d=-1;d<=1;d+=2) for(int j=-1;j<=1;++j) {
      const int r=17-dust;
      fill(s,puff.x-camera+r*d,puff.y+r*j-r/2,2,2);
    }
    if(blast) {
      const int r=(25-blast)*4;
      for(int j=-r;j<=r;j+=2) {
        const int v=r-mag(j)*2/5;
        if(v<mag(j)) continue;
        for(int d=-1;d<=1;d+=2) {
          dot(s,origin.x-camera+v*d,origin.y+j);
          dot(s,origin.x-camera+j,origin.y+v*d);
        }
      }
    }
    if(fallen) {
      fill(s,16,54,96,19,false);
      center(s,60,"BACK TO LEDGE");
    }
    fill(s,0,0,128,16,false);
    hud(s);
    // Only a falling character or effect can reach the lower corners.
    for(int y=113;y<128;++y) {
      const int edge=bezel::inset(y);
      fill(s,0,y,edge,1,false);
      fill(s,128-edge,y,edge,1,false);
    }
  }

  void card(Screen& s) const {
    using namespace pixel;
    if(view==View::Title) {
      center(s,7,"GINO",3);
      runner(s,62,79,1,4,3);
      for(int side=-1;side<=1;side+=2) {
        bolt(s,64+side*38,52);
        fill(s,61+side*43,63,7,1);
        fill(s,63+side*47,68,4,1);
      }
      pixel::text(s,7,84,"TILT TO RUN");
      pixel::text(s,7,96,"TAP JUMP / 2X SPARK");
    } else {
      char label[24];
      const bool lost=view==View::Lost;
      center(s,9,lost?"GAME OVER":view==View::Won?"HOME!":"CLEAR!",2);
      center(s,33,stages[stage].name);
      snprintf(label,sizeof label,"%d PTS",points);
      center(s,49,label,2);
      if(view==View::Clear) {
        center(s,78,"NEXT");
        center(s,91,stages[stage+1].name);
      } else center(s,85,lost?"OUT OF HEARTS":"ALL FIVE GATES");
    }
    fill(s,17,109,94,14);
    center(s,113,view==View::Title?"TAP TO START":view==View::Clear?"TAP TO CROSS":"TAP TO RETRY",1,false);
  }

 public:
  const char* name() const override { return "GINO"; }
  void begin() override { view=View::Title; first=true; waitForUp=false; }
  void update(const Frame& f,Screen& s) override {
    bool draw=first || f.redraw;
    first=false;
    if(waitForUp) {
      if(!f.held)waitForUp=false;
    } else if(view==View::Play) {
      if(f.singleTap)joinedTap=false;
      if(f.tapReleased && !fallen) {
        // The first release starts a jump immediately. A quick second
        // release adds the spark in midair instead of delaying takeoff.
        if(f.doubleTap && !joinedTap) burst(f);
        else queued=13;
        joinedTap=false;
        draw=true;
      }
      const float g=f.gravityX;
      // A small dead zone filters hand tremor. Subtract its width before
      // scaling the tilt so motion starts smoothly at the threshold.
      const int desired=g<-.045f || g>.045f ?
        limit(int((g+(g<0?.045f:-.045f))*300),-90,90) : 0;
      debt+=f.deltaMs<120 ? f.deltaMs : 120;
      // Limit presentation to 50 Hz without slowing the fixed-step clock.
      // For 27 ms of debt, simulate twice and keep 7 ms. This keeps
      // gravity and jump timing consistent across uneven display updates.
      if(debt>=2*tickMs) {
        draw=true;
        while(debt>=tickMs && view==View::Play) {
          debt-=tickMs;
          step(f,desired);
        }
      }
    } else if(f.tapReleased) {
      if(view==View::Clear) {
        ++stage;
        if(hearts<3)++hearts;
        if(sparks<3)++sparks;
      } else {
        stage=points=0;
        hearts=3;
        sparks=1;
      }
      startStage();
      f.play(Cue::Go);
      draw=true;
    }
    if(!draw)return;
    s.clear();
    if(view==View::Play) playfield(s);
    else card(s);
  }
};
