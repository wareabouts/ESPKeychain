#pragma once
#include "Scores.h"
#include "PlayAngle.h"
#include "JoinScreen.h"
#include "UpdatePanel.h"
#include "FontPanel.h"

// The sketch owns the app list and each game's state. Menu navigation and
// recording scores pause the app's clock, including the button's tap window.
class Launcher final : public keychain::Game {
 public:
  using Icon = menu::Icon;
  struct App {
    keychain::Game& game;
    const char* title;
    const char* action;
    Icon icon = Icon::App;
    Scores::Table table = Scores::Table::None;
    bool started = false;
    uint32_t elapsed = 0;
  };

  template<size_t N> explicit Launcher(App (&list)[N], MenuServices* services = nullptr, Scores* scores = nullptr)
      : apps(list), count(N), services(services), scores(scores) {
    static_assert(N > 0, "The launcher needs at least one app");
  }

  bool needsGyro() const override {
    return view==View::Test ? selected==menu::gyroProbe :
           view==View::Play && apps[active].game.needsGyro();
  }

  bool allowBatteryBadge() const override { return view==View::Play; }

  keychain::Song soundtrack() const override {
    return view==View::Play ? apps[active].game.soundtrack() : keychain::Song::Silent;
  }

  const char* name() const override {
    if (view==View::Update) return "Update";
    if (view==View::Reset) return "Reset";
    if (view==View::Center) return "Center";
    if (view==View::Light) return "Brightness";
    if (view==View::Sound) return "Sound";
    if (view==View::Font) return "Font";
    if (view==View::Play) return apps[active].title;
    if (view==View::Entry || view==View::Browse) return "Scores";
    switch (page) {
      case Page::Home: return "Menu";
      case Page::Apps: return "Apps";
      case Page::Best: return "Best";
      case Page::Boards: return "Boards";
      case Page::Wifi: return "Wi-Fi";
      case Page::Settings: return "Settings";
    }
    return "";
  }

  void begin() override {
    fontPanel.load();
    angle=menuAngle={};
    join.clear();
    active = selected = 0;
    view = View::Play;
    ignoreUntilUp = pending = false;
    for (unsigned i=0; i<count; ++i) {
      apps[i].started = false;
      apps[i].elapsed = 0;
    }
    startApp();
  }

  void update(const keychain::Frame& frame, keychain::Screen& screen) override {
    auto f = frame;
    if (ignoreUntilUp) {
      lastAction = f.nowMs;
      ignoreUntilUp = f.held;
      f.held = f.pressed = f.released = f.tapReleased = false;
      f.singleTap = f.doubleTap = f.longPress = false;
    }
    if (view==View::Play && f.longPress) {
      screen.panelOn=true;
      ignoreUntilUp=f.held;
      return beginCenter(true,frame,screen);
    }
    if (view==View::Center) {
      if (f.doubleTap || f.longPress) {
        if (!centeringMenu) {
          menuAngle.apply(f);
          return openGrid(Page::Apps,f,screen);
        }
      } else {
        if (ignoreUntilUp || !center(f,screen)) return;
        if (centeringMenu) {
          menuAngle.apply(f);
          return openGrid(Page::Home,f,screen);
        }
        active=nextApp;
      }
      resume(f,screen);
    }
    if (view!=View::Play) {
      (view==View::Entry ? angle : menuAngle).apply(f);
      if (f.held || f.released || f.redraw || f.singleTap) lastAction=f.nowMs;
      const uint32_t timeout = view==View::Tiles ? 30000u : 120000u;
      if (view==View::Update) {
        const auto action=updater.update(*services,f,screen,lastAction);
        if (action==UpdatePanel::Action::Back) return openGrid(Page::Wifi,f,screen);
        if (action==UpdatePanel::Action::Join) {
          view=View::Join;
          join.begin(false);
          return paint(f,screen);
        }
        if (f.nowMs-lastAction<timeout) return;
      }
      // Never time out in the middle of signing a score or retrying a save.
      if (view!=View::Entry && f.nowMs-lastAction>=timeout) {
        if (view==View::Join) join.clear();
        resume(f,screen);
      } else if (view==View::Entry || view==View::Browse) {
        if (view==View::Entry && scores->state==Scores::State::Delay)
          apps[active].game.celebrate(screen,scores->resultAge(f.nowMs));
        const auto result=scores->update(f,screen);
        if (result==Scores::Result::Stay) return;
        if (result==Scores::Result::Menu) {
          const auto board=scores->currentPage();
          return openGrid(board>=Scores::firstMaze && board<Scores::racingPage ?
                           Page::Boards : Page::Best,f,screen);
        }
        f.scoreClosed=view==View::Entry;
        resume(f,screen);
      } else if (view==View::Reset) {
        return resetAction(f,screen);
      } else if (f.doubleTap) {
        pending=false;
        if (view==View::Join && !join.back(*services)) return paint(f,screen);
        if (view!=View::Tiles) return openGrid(page,f,screen);
        if (page==Page::Boards) return openGrid(Page::Best,f,screen);
        if (page!=Page::Home) return openGrid(Page::Home,f,screen);
        resume(f,screen);
      } else if (view==View::Tiles || view==View::Font || view==View::Sound || view==View::Light || view==View::Join) {
        if (!f.singleTap) return point(f,screen);
        pending=false;
        if (view!=View::Tiles || page!=Page::Apps) return select(f,screen);
        const auto grid=layout();
        const unsigned choice=grid.index(grid.pick(aim));
        if (choice==count) return select(f,screen);
        if (choice>count) return;
        nextApp=choice;
        return beginCenter(false,frame,screen);
      } else return detail(f,screen);
    }

    auto& app = apps[active];
    // A resumed app gets its own reference, even on the first frame back.
    f.gravityX=frame.gravityX;
    f.gravityY=frame.gravityY;
    f.relativeTilt=false;
    if (app.game.centerOnPress()) {
      if (f.pressed) centerPress=PlayAngle::Vector(f);
      if (f.singleTap) angle.set(centerPress);
    }
    angle.apply(f,app.icon==Icon::Car);
    app.elapsed += f.deltaMs;
    f.nowMs = app.elapsed;
    app.game.update(f, screen);
    const auto score = app.game.takeScore();
    if (score.value && scores && scores->offer(app.table,score,frame.nowMs)) {
      screen.panelOn = true;
      view = View::Entry;
      if (scores->state==Scores::State::ReadError) scores->draw(screen);
    }
  }

 private:
  enum class View { Play, Center, Tiles, Light, Join, Update, QR, Credentials, Test, Sound, Font, Reset, Browse, Entry };
  using Page = menu::Page;
  using Wifi = MenuServices::Wifi;
  using Status = MenuServices::Status;
  using Frame = keychain::Frame;
  using Screen = keychain::Screen;
  App* const apps;
  const unsigned count;
  MenuServices* const services;
  Scores* const scores;
  unsigned active = 0, selected = 0;
  View view = View::Play;
  Page page = Page::Home;
  bool ignoreUntilUp = false, pending = false;
  uint32_t lastAction = 0, lastPaint = 0;

  Status status() const { return services ? services->status() : Status{}; }
  menu::Aim aim;
  JoinScreen join;
  UpdatePanel updater;
  FontPanel fontPanel;
  PlayAngle angle, menuAngle;
  bool centeringMenu=false;
  PlayAngle::Vector centerPress;
  Centering centering;
  unsigned nextApp=0;

  void beginCenter(bool home, const Frame& f, Screen& screen) {
    view=View::Center;
    centeringMenu=home;
    centerPress={};
    pending=false;
    centering.begin(f.nowMs);
    // The selecting gesture belongs to the old screen.
    auto prompt=f;
    prompt.pressed=prompt.singleTap=false;
    center(prompt,screen);
  }

  bool center(const Frame& f, Screen& screen) {
    auto& reference=centeringMenu ? menuAngle : angle;
    if (f.pressed) { centerPress=PlayAngle::Vector(f); pending=true; }
    if (f.singleTap) {
      pending=false;
      if (reference.set(centerPress)) return true;
    }
    if (!pending && !f.held && centering.sample(f,reference)) return true;
    const int step=centering.samples ? int((f.nowMs-centering.since)/16) : 0;
    if (step==centering.progress && !f.redraw) return false;
    centering.progress=step;
    screen.clear();
    pixel::fill(screen,0,0,128,15);
    menu::center(screen,4,centeringMenu ? "MENU" : apps[nextApp].title,1,false);
    menu::icon(screen,centeringMenu ? Icon::Apps : apps[nextApp].icon,64,30,true);
    menu::center(screen,46,"HOLD STILL",2);
    menu::center(screen,69,"AT YOUR PLAY ANGLE");
    menu::frame(screen,13,87,102,10);
    pixel::fill(screen,15,89,menu::bound(step*5,0,98),6);
    menu::gestures(screen,"SET",nullptr);
    return false;
  }
  int lastX=64, lastY=64;
  unsigned sheet=0;
  enum class ResetState { Ask, Retry, Done };
  ResetState resetState=ResetState::Ask;

  bool resetRuns() {
    nvs_handle_t h;
    if (nvs_open("progress",NVS_READWRITE,&h)!=ESP_OK) return false;
    const auto err=nvs_erase_key(h,"swarm1");
    const bool ok=(err==ESP_OK || err==ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h)==ESP_OK;
    nvs_close(h);
    if (!ok) return false;
    for (unsigned i=0;i<count;++i) {
      auto& app=apps[i];
      if (app.table==Scores::Table::None || !app.started) continue;
      app.game.takeScore();
      app.game.resetProgress();
      app.elapsed=0;
      app.started=false;
    }
    return true;
  }

  void resetAction(const Frame& f, Screen& screen) {
    if (f.singleTap || f.doubleTap) return openGrid(Page::Settings,f,screen);
    if (f.pressed) pending=true; // Require a new press on the confirmation screen.
    if (f.released) pending=false;
    if (f.longPress && pending && resetState!=ResetState::Done) {
      pending=false;
      ignoreUntilUp=true;
      const bool ok=selected==menu::scoresPage ? Scores::clearRecords() : resetRuns();
      resetState=ok ? ResetState::Done : ResetState::Retry;
    } else if (!f.redraw) return;
    paint(f,screen);
  }

  void resetPanel(Screen& screen) const {
    const bool records=selected==menu::scoresPage;
    const bool done=resetState==ResetState::Done;
    const bool failed=resetState==ResetState::Retry;
    menu::icon(screen,records ? Icon::Cup : Icon::Reset,64,12,true);
    menu::center(screen,25,records ? "SCORES" : "RUNS",2);
    pixel::text(screen,5,48,done ? "RESET COMPLETE" : failed ? "RESET INCOMPLETE" : "ERASE FOR ALL GAMES?");
    pixel::text(screen,5,61,records ? "POINTS AND TIMES" : "RUNS AND UNLOCKS");
    pixel::text(screen,5,74,records ? "KEEP GAME PROGRESS" : "KEEP HIGH SCORES");
    if (!done) {
      pixel::fill(screen,9,89,110,15);
      menu::center(screen,93,failed ? "HOLD TO RETRY" : "HOLD TO ERASE",1,false);
    }
    menu::center(screen,113,done ? "TAP TO RETURN" : "TAP TO CANCEL");
  }
  menu::Grid layout() const {
    static_assert(Scores::levels == 4*menu::boardPages, "Update the maze record tiles");
    return {menu::countFor(page,count,scores!=nullptr),sheet};
  }

  void startApp() {
    if (!apps[active].started) {
      apps[active].game.begin();
      apps[active].started = true;
    }
  }

  void resume(Frame& f, Screen& screen) {
    startApp();
    view = View::Play;
    pending=false;
    ignoreUntilUp = f.held;
    f.deltaMs=0;
    f.held=f.released=f.pressed=f.singleTap=f.doubleTap=false;
    f.longPress=f.tapReleased=f.wokeFromSlide=false;
    f.redraw = true;
    screen.clear();
  }

  void openGrid(Page next, const Frame& f, Screen& screen) {
    if (page!=next || next!=Page::Settings) sheet=next==Page::Apps && count>9 ? active/8 : 0;
    page=next;
    view=View::Tiles;
    screen.panelOn=true;
    pending=false;
    ignoreUntilUp=f.held;
    lastAction=f.nowMs;
    aim.follow(f,true);
    paint(f,screen);
  }

  void point(const Frame& f, Screen& screen) {
    const bool locked=pending;
    // Keep the visible target from button down through the double-tap window.
    if (f.redraw || f.longPress) pending=false;
    else if (f.pressed || f.tapReleased) pending=true;
    const bool changed=!pending && !f.held && aim.follow(f);
    if (changed) {
      const int dx=aim.x-lastX, dy=aim.y-lastY;
      if (dx*dx+dy*dy>16) {
        lastX=aim.x; lastY=aim.y;
        lastAction=f.nowMs;
      }
    }
    if (changed || locked!=pending || f.redraw || f.nowMs-lastPaint>=500) paint(f,screen);
  }

  void selectWifi(const Frame& f, Screen& screen) {
    if (!services) return;
    if (selected==menu::updateTile) {
      view=View::Update;
      return updater.begin(*services,screen,f.nowMs);
    }
    const auto state=status().wifi;
    const bool host=state==Wifi::Ready;
    const bool client=state==Wifi::Connecting || state==Wifi::Connected;
    if (selected==3) {
      if (state!=Wifi::Off) services->setWifi(false);
    } else if (state!=Wifi::StopError) {
      if (selected==0 && !client) {
        if (!host) services->setWifi(true);
        if (status().wifi==Wifi::Ready) view=View::QR;
      } else if (selected==2 && host) view=View::Credentials;
      else if (!host && (selected==1 || (selected==2 && client))) {
        view=View::Join;
        join.begin(client);
      }
    }
    paint(f,screen);
  }

  void select(Frame& f, Screen& screen) {
    if (view==View::Light) {
      if (aim.y>=89) { view=View::Test; selected=3; }
      else if (services) services->setBrightness(menu::barIndex(aim,5));
      return paint(f,screen);
    }
    if (view==View::Font) {
      fontPanel.apply(aim);
      return paint(f,screen);
    }
    if (view==View::Sound) {
      if (services) {
        const unsigned option=menu::soundPick(aim);
        const auto info=status();
        if (option<4) services->setVolume(option);
        else if (option==4) services->setMusic(!info.music);
        else {
          if (info.volumeUnsaved) services->setMusic(info.music);
          services->setVolume(info.volume);
        }
      }
      return paint(f,screen);
    }
    if (view==View::Join) {
      if (join.select(*services,aim)) return openGrid(Page::Wifi,f,screen);
      return paint(f,screen);
    }
    const auto grid=layout();
    selected=grid.index(grid.pick(aim));
    if (selected>grid.count) return paint(f,screen);
    if (selected==grid.count) {
      sheet=(sheet+1)%grid.pages();
      return paint(f,screen);
    }
    switch (page) {
      case Page::Home:
        if (!selected) return openGrid(Page::Apps,f,screen);
        if (scores && selected==1) return openGrid(Page::Best,f,screen);
        if (selected==grid.count-1) view=View::Sound;
        else return openGrid(selected==grid.count-3 ? Page::Wifi : Page::Settings,f,screen);
        break;
      case Page::Apps:
        // Real apps are handled by update().
        break;
      case Page::Best:
        if (selected==2) return openGrid(Page::Boards,f,screen);
        [[fallthrough]];
      case Page::Boards:
        scores->browse(page==Page::Boards ? selected+Scores::firstMaze :
                       selected==3 ? Scores::racingPage : selected>=4 ? Scores::swarmPage+selected-4 : selected);
        view=View::Browse;
        return scores->draw(screen);
      case Page::Settings:
        if (selected==menu::progressPage || selected==menu::scoresPage) {
          view=View::Reset;
          resetState=ResetState::Ask;
          break;
        }
        if (selected==menu::fontPage) view=View::Font;
        else view=selected==menu::soundPage ? View::Sound : selected==3 ? View::Light : View::Test;
        break;
      case Page::Wifi: return selectWifi(f,screen);
    }
    paint(f,screen);
  }

  void detail(const Frame& f, Screen& screen) {
    if (view==View::Credentials && f.longPress) {
      services->setWifi(false);
      return openGrid(Page::Wifi,f,screen);
    }
    if (f.singleTap) {
      if (view==View::Test) selected=(selected+1)%menu::probeCount;
      else view=view==View::QR ? View::Credentials : View::QR;
    } else if (!f.redraw) {
      const uint32_t interval=view==View::Test && selected<=menu::gyroProbe ? 50 : 500;
      if (f.nowMs-lastPaint<interval) return;
      if (view==View::QR && status().wifi==Wifi::Ready) {
        lastPaint=f.nowMs;
        return; // Keep the QR code still while scanning.
      }
    }
    paint(f,screen);
  }

  void paint(const Frame& f, Screen& screen) {
    lastPaint=f.nowMs;
    const auto info=status();
    if ((view==View::QR || view==View::Credentials) && info.wifi!=Wifi::Ready)
      view=View::Tiles;
    screen.clear();
    if (view==View::Reset) return resetPanel(screen);
    if (view==View::QR) return services->drawQR(screen);
    if (view==View::Tiles)
      return menu::tiles(screen,page,layout(),aim,info,apps,scores!=nullptr,services!=nullptr,pending);
    if (view==View::Join) return join.draw(screen,aim,pending,info);
    if (view==View::Light) return menu::lightPanel(screen,info,aim,pending);
    if (view==View::Font) return fontPanel.draw(screen,info,aim,pending);
    if (view==View::Sound) return menu::soundPanel(screen,info,services!=nullptr,aim,pending);
    menu::header(screen,info);
    if (view==View::Test) menu::diagnostics(screen,selected,f,info);
    else menu::credentials(screen,info);
  }
};
