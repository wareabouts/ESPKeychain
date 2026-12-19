#pragma once
#include "MenuArt.h"
#include "RaceTracks.h"
#include "Keyboard.h"
#include <nvs.h>

// Each table has an independent, versioned key. A failed read must never
// count as an empty leaderboard. The Arduino core owns NVS initialization.
class Scores {
 public:
  enum class Table { None, Hunter, Orbit, Maze, Racing, Swarm, Dogfight, Gino };
  enum class State { Browse, Delay, Initials, Confirm, Saved, ReadError, WriteError };
  struct Record { uint32_t value; char name[4]; };
  static_assert(sizeof(Record)==8);
  static constexpr unsigned depth = 5, levels = 16;
  static constexpr unsigned swarmPage = 2, flightPage = 3, ginoPage = 4, firstMaze = 5, racingPage = firstMaze+levels/4;
  static constexpr unsigned classicPage = racingPage+raceTracks::count;
  using Screen = keychain::Screen;
  using Frame = keychain::Frame;
  using Score = keychain::Game::Score;

  State state = State::Browse;
  enum class Result { Stay, Menu, Continue };

  unsigned currentPage() const { return page; }

  uint32_t resultAge(uint32_t now) const { return now-started; }

  // Only erase known leaderboards. Sound and screen settings share "arcade".
  static bool clearRecords() {
    nvs_handle_t h;
    if (nvs_open("arcade",NVS_READWRITE,&h)!=ESP_OK) return false;
    bool ok=true;
    for (unsigned i=0; i<=classicPage; ++i) {
      if (i>firstMaze && i<racingPage) continue; // All maze times share one blob.
      const auto err=nvs_erase_key(h,keyFor(i));
      if (err!=ESP_OK && err!=ESP_ERR_NVS_NOT_FOUND) { ok=false; break; }
    }
    ok=ok && nvs_commit(h)==ESP_OK;
    nvs_close(h);
    return ok;
  }

  void browse(unsigned firstPage=0) {
    pending = {};
    page = firstPage <= classicPage ? firstPage : 0;
    load();
  }

  bool offer(Table game, Score score, uint32_t now) {
    if (game==Table::None || !score.value ||
        (game==Table::Maze && score.category>=levels) ||
        (game==Table::Racing && score.category>=raceTracks::count)) return false;
    pending = score;
    page = game==Table::Maze ? firstMaze+score.category/4 :
           game==Table::Racing ? racingPage+score.category : game==Table::Swarm ? swarmPage :
           game==Table::Dogfight ? flightPage : game==Table::Gino ? ginoPage : game==Table::Orbit ? 1 : 0;
    started = now;
    letters = 0;
    locked = tentative = confirmTap = false;
    strcpy(name,"---");
    return load();
  }

  // The game clock is paused in the overlay, including its end-screen delay.
  Result update(const Frame& f, Screen& s) {
    if (f.longPress) return pending.value ? Result::Continue : Result::Menu;
    if (state==State::Delay) {
      // Let the game finish drawing its result. Let the final shot's pending
      // tap expire before accepting any initials.
      if (f.nowMs-started < 900 || f.held || f.released || f.singleTap) return Result::Stay;
      state = State::Initials;
      aim.follow(f,true);
      draw(s);
      return Result::Stay;
    }
    if (state==State::Initials || state==State::Confirm) {
      if (f.doubleTap) {
        // Undo the speculative first half of the gesture before interpreting Back.
        locked=confirmTap=false;
        if (tentative) name[--letters]='-';
        tentative=false;
        if (!letters) return Result::Continue;
        name[--letters]='-';
        state=State::Initials;
        aim.follow(f,true);
      } else {
        if (f.singleTap) {
          tentative=false;
          if (confirmTap) {
            confirmTap=false;
            save();
            draw(s);
            return Result::Stay;
          }
        }
        if (state==State::Confirm) {
          // A delayed single for letter three is never confirmation.
          if (f.tapReleased) confirmTap=true;
          if (!f.redraw) return Result::Stay;
        } else if (f.tapReleased) {
          // Commit on release so the cursor is free on the next sample.
          locked=false;
          if (const char picked=Keyboard::initial(aim)) {
            tentative=true;
            name[letters++]=picked;
            if (letters==3) state=State::Confirm;
          }
        } else if (f.pressed) locked=true;
        else if ((locked || !aim.follow(f)) && !f.redraw) return Result::Stay;
      }
    } else {
      if (f.doubleTap) return pending.value ? Result::Continue : Result::Menu;
      if (f.singleTap) {
        if (state==State::Saved) return Result::Continue;
        if (state==State::WriteError) save();
        else {
          // Cycle within the group so Back always has one parent.
          if (state==State::Browse) {
            if (maze()) page=firstMaze+(page-firstMaze+1)%(levels/4);
            else if (racing()) page=page==classicPage ? racingPage : page+1;
            else page=(page+1)%firstMaze;
          }
          if (!load()) return Result::Continue;
          if (state==State::Delay) { state=State::Initials; aim.follow(f,true); }
        }
      } else if (!f.redraw) return Result::Stay;
    }
    draw(s);
    return Result::Stay;
  }

  void draw(Screen& s) const {
    s.clear();
    if (state==State::Initials) return keyboard(s);
    if (state==State::Confirm) {
      char value[24];
      format(value,sizeof value,pending.value);
      pixel::center(s,12,"CHECK INITIALS");
      pixel::center(s,34,name,4);
      pixel::center(s,70,value);
      pixel::fill(s,12,87,104,16);
      menu::center(s,91,"TAP TO SAVE",1,false);
      pixel::center(s,111,"DOUBLE TO EDIT");
      return;
    }
    if (state==State::ReadError || state==State::WriteError) {
      pixel::center(s,9,racing() ? course() : "SCORES",2);
      pixel::text(s,10,37,state==State::ReadError ? "FLASH READ FAILED" : "SAVE FAILED");
      if (state==State::WriteError) pixel::center(s,55,name,2);
      pixel::text(s,10,81,"TAP TO RETRY");
      pixel::text(s,10,95,"DOUBLE TO CANCEL");
      return;
    }
    const bool saved = state==State::Saved;
    pixel::fill(s,0,0,128,15);
    pixel::text(s,8,4,maze() ? "LABYRINTH" : racing() ? "RACING" : page==flightPage ? "DOGFIGHT" : page==ginoPage ? "GINO" : page==swarmPage ? "SWARM" : page ? "ORBIT" : "HUNTER",1,false);
    if (racing()) pixel::text(s,46,4,course(),1,false);
    char line[24];
    if (saved) pixel::text(s,92,4,"SAVED",1,false);
    else if (page!=classicPage) {
      const unsigned first=maze() ? firstMaze : racing() ? racingPage : 0;
      const unsigned count=maze() ? levels/4 : racing() ? raceTracks::count : firstMaze;
      snprintf(line,sizeof line,"%u/%u",page-first+1,count);
      pixel::text(s,102,4,line,1,false);
    }
    pixel::center(s,20,maze() ? "BOARD   BEST TIME" : racing() ? "RANK    RACE TIME" : "RANK     POINTS");
    for (unsigned i=0; i<(maze() ? 4 : depth); ++i) {
      const unsigned j=maze() ? (page-firstMaze)*4+i : i;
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
  unsigned page=0, rank=0, letters=0;
  menu::Aim aim;
  bool locked=false, tentative=false, confirmTap=false;
  char name[4] = "---";
  bool maze() const { return page>=firstMaze && page<racingPage; }
  bool racing() const { return page>=racingPage; }
  const char* course() const {
    return page==classicPage ? "CLASSIC" : raceTracks::names[page-racingPage];
  }
  const char* key() const { return keyFor(page); }
  static const char* keyFor(unsigned page) {
    static constexpr const char* tracks[]={"ridge1","harbor1","mesa1"};
    static_assert(sizeof tracks/sizeof *tracks==raceTracks::count);
    if (page==classicPage) return "racing1";
    if (page>=racingPage) return tracks[page-racingPage];
    if (page==flightPage) return "flight1";
    if (page==ginoPage) return "gino1";
    return page>=firstMaze ? "maze1" : page==swarmPage ? "swarm1" : page ? "orbit1" : "hunter1";
  }
  bool beats(uint32_t value, uint32_t previous) const {
    return value && (!previous || (racing() ? value<previous : value>previous));
  }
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
      if (!maze() && i && beats(r.value, entries[i-1].value)) return false;
      if (r.value) {
        if (r.name[3]) return false;
        for (int k=0; k<3; ++k) if (r.name[k]<'A' || r.name[k]>'Z') return false;
      }
    }
    return true;
  }

  bool load() {
    bool ok=read();
    // Assisted times are read-only. Skip the archive on a fresh device.
    if (ok && page==classicPage && !entries[0].value) {
      page=racingPage;
      ok=read();
    }
    if (!ok) { state=State::ReadError; return true; }
    if (!pending.value) { state=State::Browse; return true; }
    if (maze()) {
      rank=pending.category;
      if (entries[rank].value && pending.value>=entries[rank].value) return false;
    } else {
      rank=0;
      while (rank<depth && !beats(pending.value,entries[rank].value)) ++rank;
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
    else if (maze() || racing()) snprintf(line,len,"%lu.%03luS",(unsigned long)value/1000,(unsigned long)value%1000);
    else snprintf(line,len,"%lu",(unsigned long)value);
  }

  void keyboard(Screen& s) const {
    char value[24];
    format(value,sizeof value,pending.value);
    menu::metric(s,2,maze() ? "NEW BEST" : racing() ? course() : "TOP FIVE",value);
    pixel::fill(s,0,12,128,1);
    pixel::text(s,3,23,"NAME");
    pixel::text(s,42,21,name,2);
    pixel::fill(s,41+int(letters)*12,38,11,2);
    pixel::fill(s,1,113,126,1);
    pixel::text(s,8,118,Keyboard::initial(aim) ? "TAP LETTER" : "AIM AT KEY");
    pixel::text(s,79,118,letters ? "2X UNDO" : "2X SKIP");
    Keyboard::drawInitials(s,aim,locked);
  }
};
