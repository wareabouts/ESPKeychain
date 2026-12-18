#pragma once
#include "Scores.h"
#include "TiltRing.h"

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

  const char* name() const override {
    if (view==View::Play) return apps[active].title;
    if (view==View::Entry || view==View::Browse) return "Scores";
    switch (ring) {
      case Ring::Home: return "Menu";
      case Ring::Apps: return "Apps";
      case Ring::Best: return "Best";
      case Ring::Boards: return "Boards";
      case Ring::Wifi: return "Wi-Fi";
      case Ring::Settings: return "Settings";
    }
    return "";
  }

  void begin() override {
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
    if (view==View::Play) {
      if (f.longPress) return openRing(Ring::Home,0,f,screen);
    } else {
      if (f.held || f.released || f.redraw || f.singleTap) lastAction=f.nowMs;
      const uint32_t timeout = view==View::Dial ? 30000u : 120000u;
      // Never time out in the middle of signing a score or retrying a save.
      if (view!=View::Entry && f.nowMs-lastAction>=timeout) {
        resume(f,screen);
      } else if (view==View::Entry || view==View::Browse) {
        const auto result=scores->update(f,screen);
        if (result==Scores::Result::Stay) return;
        if (result==Scores::Result::Menu) {
          if (view==View::Entry) return openRing(Ring::Apps,active,f,screen);
          const unsigned page=scores->currentPage();
          if (page>=Scores::racingPage) return openRing(Ring::Best,3,f,screen);
          if (page<Scores::firstMaze) return openRing(Ring::Best,page,f,screen);
          return openRing(Ring::Boards,page-Scores::firstMaze,f,screen);
        }
        resume(f,screen);
      } else if (f.doubleTap) {
        if (view!=View::Dial) return openRing(ring,selected,f,screen);
        if (ring==Ring::Boards) return openRing(Ring::Best,2,f,screen);
        if (ring!=Ring::Home) return openRing(Ring::Home,homeIndex(),f,screen);
        resume(f,screen);
      } else if (view==View::Dial) {
        if (!f.singleTap) return point(f,screen);
        pending=false;
        if (ring!=Ring::Apps) return select(f,screen);
        active=selected;
        resume(f,screen);
      } else {
        return detail(f,screen);
      }
    }

    auto& app = apps[active];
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
  enum class View { Play, Dial, QR, Credentials, Test, Sound, Browse, Entry };
  using Ring = menu::Ring;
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
  Ring ring = Ring::Home;
  bool ignoreUntilUp = false, pending = false;
  uint32_t lastAction = 0, lastPaint = 0;

  Status status() const { return services ? services->status() : Status{}; }
  unsigned homeCount() const { return menu::countFor(Ring::Home,count,scores!=nullptr); }
  unsigned homeIndex() const {
    if (ring==Ring::Apps) return 0;
    if (ring==Ring::Best) return 1;
    return homeCount()-(ring==Ring::Wifi ? 2 : 1);
  }
  unsigned size() const {
    static_assert(Scores::levels == 4*menu::boardPages, "Update the maze record ring");
    return menu::countFor(ring,count,scores!=nullptr);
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

  void openRing(Ring next, unsigned initial, const Frame& f, Screen& screen) {
    ring=next;
    view=View::Dial;
    screen.panelOn=true;
    selected=TiltRing::point(f,initial,size());
    pending=false;
    ignoreUntilUp=f.held;
    lastAction=f.nowMs;
    paint(f,screen);
  }

  void point(const Frame& f, Screen& screen) {
    const unsigned was=selected;
    const bool locked=pending;
    // Latch the visible selection on press. The second tap goes back without
    // ever starting an app, enabling the radio or showing the password.
    if (f.redraw || f.longPress) pending=false;
    else if (f.pressed || f.tapReleased) pending=true;
    if (!pending && !f.held) selected=TiltRing::point(f,selected,size());
    if (was!=selected) lastAction=f.nowMs;
    if (was!=selected || locked!=pending || f.redraw || f.nowMs-lastPaint>=500)
      paint(f,screen);
  }

  void select(const Frame& f, Screen& screen) {
    switch (ring) {
      case Ring::Home:
        if (!selected) return openRing(Ring::Apps,active,f,screen);
        if (scores && selected==1) return openRing(Ring::Best,0,f,screen);
        return openRing(selected==homeCount()-2 ? Ring::Wifi : Ring::Settings,0,f,screen);
      case Ring::Apps: return;  // Handled by resume() in update.
      case Ring::Best:
        if (selected==2) return openRing(Ring::Boards,0,f,screen);
        [[fallthrough]];
      case Ring::Boards:
        scores->browse(ring==Ring::Boards ? selected+Scores::firstMaze :
                       selected==3 ? Scores::racingPage : selected);
        view=View::Browse;
        return scores->draw(screen);
      case Ring::Settings:
        view=selected==menu::soundPage ? View::Sound : View::Test;
        break;
      case Ring::Wifi:
        if (services) {
          const Wifi state=status().wifi;
          if (!selected) {
            if (state==Wifi::Off || state==Wifi::Error) services->setWifi(true);
            if (status().wifi==Wifi::Ready) view=View::QR;
          } else if (selected==1 && state==Wifi::Ready) {
            view=View::Credentials;
          } else if (selected==2 && (state==Wifi::Ready || state==Wifi::StopError)) {
            services->setWifi(false);
          }
        }
        break;
    }
    paint(f,screen);
  }

  void detail(const Frame& f, Screen& screen) {
    if (view==View::Sound && (f.singleTap || f.longPress)) {
      if (!services) return;
      const auto info=status();
      if (f.singleTap) services->setVolume((info.volume+1)%4);
      else if (info.volume || info.soundFault || info.volumeUnsaved)
        services->setVolume(info.volume); // Hear the current level or retry it.
      return paint(f,screen);
    }
    if (view==View::Credentials && f.longPress) {
      services->setWifi(false);
      return openRing(Ring::Wifi,2,f,screen);
    }
    if (f.singleTap) {
      if (view==View::Test) selected=(selected+1)%menu::probeCount;
      else {
        view=view==View::QR ? View::Credentials : View::QR;
        selected=view==View::QR ? 0 : 1;
      }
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
      view=View::Dial;
    screen.clear();
    if (view==View::QR) return services->drawQR(screen);
    if (view==View::Dial)
      return menu::dial(screen,ring,selected,info,apps,count,scores!=nullptr,services!=nullptr,pending);
    menu::header(screen,info);
    if (view==View::Test) menu::diagnostics(screen,selected,f,info);
    else if (view==View::Sound) menu::soundPanel(screen,info,services!=nullptr);
    else menu::credentials(screen,info);
  }
};
