#pragma once
#include "MenuArt.h"
#include <nvs.h>

// Each table has an independent, versioned key. A failed read must never
// count as an empty leaderboard. The Arduino core owns NVS initialization.
class Scores {
 public:
  enum class Table { None, Hunter, Orbit, Maze };
  enum class State { Browse, Delay, Initials, Saved, ReadError, WriteError };
  struct Record { uint32_t value; char name[4]; };
  static_assert(sizeof(Record)==8);
  static constexpr unsigned depth = 5, levels = 16;
  using Screen = keychain::Screen;
  using Frame = keychain::Frame;
  using Score = keychain::Game::Score;

  State state = State::Browse;
  enum class Result { Stay, Menu, Continue };

  void browse() {
    pending = {};
    page = 0;
    load();
  }

  bool offer(Table game, Score score, uint32_t now) {
    if (game==Table::None || !score.value ||
        (game==Table::Maze && score.category>=levels)) return false;
    pending = score;
    page = game==Table::Maze ? 2+score.category/4 : game==Table::Orbit ? 1 : 0;
    started = now;
    selected = letters = 0;
    chosen = -1;
    strcpy(name,"---");
    return load();
  }

  // The game clock is paused in the overlay, including its end-screen delay.
  Result update(const Frame& f, Screen& s) {
    if (f.longPress) return Result::Menu;
    if (state==State::Delay) {
      // Let the game finish drawing its result. Let the final shot's pending
      // tap expire before accepting any initials.
      if (f.nowMs-started < 900 || f.held || f.released || f.singleTap) return Result::Stay;
      state = State::Initials;
      point(f);
      draw(s);
      return Result::Stay;
    }
    if (state==State::Initials) {
      const unsigned old = selected;
      if (f.doubleTap) {
        chosen = -1;
        if (!letters) return Result::Menu;
        name[--letters]='-';
      } else {
        if (chosen<0) point(f);
        if (f.pressed || (f.tapReleased && chosen<0)) chosen=int(selected);
        if (f.singleTap && chosen>=0) {
          name[letters++]=char('A'+chosen);
          chosen=-1;
          if (letters==3) save();
        } else if (!f.redraw && old==selected && !f.pressed && !f.tapReleased) {
          return Result::Stay;
        }
      }
    } else {
      if (f.doubleTap) return Result::Menu;
      if (f.singleTap) {
        if (state==State::Saved) return Result::Continue;
        if (state==State::WriteError) save();
        else {
          if (state==State::Browse) page=(page+1)%(2+levels/4);
          if (!load()) return Result::Continue;
          if (state==State::Delay) state=State::Initials;
        }
      } else if (!f.redraw) return Result::Stay;
    }
    draw(s);
    return Result::Stay;
  }

  void draw(Screen& s) const {
    s.clear();
    if (state==State::Initials) return wheel(s);
    if (state==State::ReadError || state==State::WriteError) {
      pixel::center(s,9,"SCORES",2);
      pixel::center(s,37,state==State::ReadError ? "FLASH READ FAILED" : "SAVE FAILED");
      if (state==State::WriteError) pixel::center(s,55,name,2);
      pixel::center(s,81,"TAP TO RETRY");
      pixel::center(s,95,"DOUBLE TO CANCEL");
      return;
    }
    const bool saved = state==State::Saved;
    pixel::fill(s,0,0,128,15);
    pixel::text(s,4,4,maze() ? "LABYRINTH" : page ? "ORBIT" : "HUNTER",1,false);
    char line[24];
    snprintf(line,sizeof line,"%u/6",page+1);
    pixel::text(s,saved ? 93 : 106,4,saved ? "SAVED" : line,1,false);
    pixel::center(s,20,maze() ? "BOARD   BEST TIME" : "RANK     POINTS");
    for (unsigned i=0; i<(maze() ? 4 : depth); ++i) {
      const unsigned j=maze() ? (page-2)*4+i : i;
      const auto& r=entries[j];
      const int y=36+int(i)*(maze() ? 19 : 15);
      bool ink = !saved || j!=rank;
      if (!ink) pixel::fill(s,1,y-3,126,13);
      snprintf(line,sizeof line,"%02u",j+1);
      pixel::text(s,5,y,line,1,ink);
      menu::bold(s,25,y,r.value ? r.name : "---",ink);
      format(line,sizeof line,r.value);
      pixel::text(s,124-6*int(strlen(line)),y,line,1,ink);
    }
    menu::gestures(s,saved ? "PLAY" : "NEXT",nullptr);
  }

 private:
  Record entries[levels]{};
  Score pending{};
  uint32_t started = 0;
  unsigned page=0, rank=0, selected=0, letters=0;
  int chosen=-1;
  char name[4] = "---";
  bool maze() const { return page>=2; }
  const char* key() const { return maze() ? "maze1" : page ? "orbit1" : "hunter1"; }
  size_t bytes() const { return sizeof(Record)*(maze() ? levels : depth); }

  bool read() {
    memset(entries,0,sizeof entries);
    nvs_handle_t handle;
    auto err=nvs_open("arcade",NVS_READONLY,&handle);
    if (err==ESP_ERR_NVS_NOT_FOUND) return true;
    if (err!=ESP_OK) return false;
    size_t n=bytes();
    err=nvs_get_blob(handle,key(),entries,&n);
    nvs_close(handle);
    if (err==ESP_ERR_NVS_NOT_FOUND) return true;
    if (err!=ESP_OK || n!=bytes()) return false;
    for (unsigned i=0; i<(maze() ? levels : depth); ++i) {
      const auto& r=entries[i];
      if (!maze() && i && entries[i-1].value<r.value) return false;
      if (r.value) {
        if (r.name[3]) return false;
        for (int k=0; k<3; ++k) if (r.name[k]<'A' || r.name[k]>'Z') return false;
      }
    }
    return true;
  }

  bool load() {
    if (!read()) { state=State::ReadError; return true; }
    if (!pending.value) { state=State::Browse; return true; }
    if (maze()) {
      rank=pending.category;
      if (entries[rank].value && pending.value>=entries[rank].value) return false;
    } else {
      rank=0;
      while (rank<depth && pending.value<=entries[rank].value) ++rank;
      if (rank==depth) return false;
    }
    state=State::Delay;
    return true;
  }

  void save() {
    // Prepare once so a failed commit can be retried without inserting twice.
    if (state!=State::WriteError) {
      if (!maze()) for (unsigned i=depth-1; i>rank; --i) entries[i]=entries[i-1];
      entries[rank].value=pending.value;
      memcpy(entries[rank].name,name,4);
    }
    state=State::WriteError;
    nvs_handle_t handle;
    if (nvs_open("arcade",NVS_READWRITE,&handle)!=ESP_OK) return;
    if (nvs_set_blob(handle,key(),entries,bytes())==ESP_OK && nvs_commit(handle)==ESP_OK)
      state=State::Saved;
    nvs_close(handle);
  }

  void format(char* line,size_t len,uint32_t value) const {
    if (!value) snprintf(line,len,"---");
    else if (maze()) snprintf(line,len,"%lu.%03luS",(unsigned long)value/1000,(unsigned long)value%1000);
    else snprintf(line,len,"%lu",(unsigned long)value);
  }

  // Unit vectors scaled by 1000, clockwise from twelve o'clock.
  struct Direction { int16_t x,y; };
  static constexpr Direction ring[26] = {
    {0,-1000},{239,-971},{465,-885},{663,-749},{823,-568},{935,-355},
    {993,-121},{993,121},{935,355},{823,568},{663,749},{465,885},
    {239,971},{0,1000},{-239,971},{-465,885},{-663,749},{-823,568},
    {-935,355},{-993,121},{-993,-121},{-935,-355},{-823,-568},{-663,-749},
    {-465,-885},{-239,-971}
  };

  void point(const Frame& f) {
    const int x=int(f.gravityX*1000), y=int(f.gravityY*1000);
    if (x*x+y*y<120*120) return; // Keep the last choice while resting flat.
    auto alignment = [&](unsigned i) { return x*ring[i].x+y*ring[i].y; };
    int best=alignment(selected)+8*((x<0 ? -x : x)+(y<0 ? -y : y));
    for (unsigned i=0; i<26; ++i) {
      int score=alignment(i);
      if (score>best) { selected=i; best=score; }
    }
  }

  void wheel(Screen& s) const {
    auto at = [](int d,int r){ return 64+(d*r+(d<0 ? -500 : 500))/1000; };
    for (unsigned i=0; i<26; ++i) {
      const int x=at(ring[i].x,57), y=at(ring[i].y,57);
      const char glyph[] = {char('A'+i),0};
      if (i==selected) pixel::fill(s,x-4,y-5,9,11);
      pixel::text(s,x-2,y-3,glyph,1,i!=selected);
    }
    const auto d=ring[selected];
    // Rasterize in the arrow's local coordinates to avoid holes on diagonals.
    const int ax=at(d.x,45), ay=at(d.y,45);
    for (int y=ay-8; y<=ay+8; ++y) for (int x=ax-8; x<=ax+8; ++x) {
      const int along=(x-64)*d.x+(y-64)*d.y;
      const int cross=(x-64)*d.y-(y-64)*d.x;
      const int half=along<44000 ? 1100 : (51500-along)*2/3;
      if (along>=39700 && along<=51100 && cross>=-half && cross<=half) s.plot(x,y);
    }
    char value[24];
    format(value,sizeof value,pending.value);
    pixel::center(s,37,maze() ? "NEW BEST" : "TOP FIVE");
    pixel::center(s,47,value);
    pixel::center(s,60,name,2);
    pixel::fill(s,47+letters*12,58,11,17);
    const char preview[] = {char('A'+selected),0};
    pixel::text(s,47+letters*12,60,preview,2,false);
    pixel::center(s,79,chosen>=0 ? "PICKED" : "TILT + TAP");
    pixel::center(s,89,letters ? "2X UNDO" : "2X EXIT");
  }
};
