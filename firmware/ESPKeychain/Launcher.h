#pragma once
#include "MenuArt.h"

// The sketch owns both the registered app array and the app instances.
// Holding D8 belongs to the launcher. A release following a hold cannot
// trigger a second action as a new screen appears.
class Launcher final : public keychain::Game {
 public:
  using Icon = menu::Icon;
  struct App {
    keychain::Game& game;
    const char* title;
    const char* action;
    Icon icon = Icon::App;
    bool started = false;
    uint32_t elapsed = 0;
  };

  template<size_t N> explicit Launcher(App (&list)[N], MenuServices* services = nullptr)
      : apps(list), count(N), services(services) {
    static_assert(N > 0, "The launcher needs at least one app");
  }

  const char* name() const override {
    if (view == View::Play) return apps[active].title;
    if (cursor < count) return "Games";
    return cursor == count ? "Wi-Fi" : "Diagnostics";
  }

  void begin() override {
    active = cursor = 0;
    view = View::Play;
    ignoreUntilUp = false;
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

    if (view == View::Play) {
      if (f.longPress) {
        cursor = active;
        screen.panelOn = true;
        return open(View::Tabs, f, screen);
      }
    } else {
      if (f.pressed || f.released || f.redraw) lastAction = f.nowMs;
      const uint32_t idle = f.nowMs - lastAction;
      const bool timeout = !f.held && idle >= (view == View::Tabs ? 30000u : 120000u);
      if (timeout || (f.doubleTap && view == View::Tabs)) {
        resume(f, screen);
      } else if (f.doubleTap) {
        return open(View::Tabs, f, screen);
      } else if (view == View::Tabs && f.longPress && cursor < count) {
        active = cursor;
        resume(f, screen);
      } else {
        return navigate(f,screen);
      }
    }

    auto& app = apps[active];
    app.elapsed += f.deltaMs;
    f.nowMs = app.elapsed;
    app.game.update(f, screen);
  }

 private:
  enum class View { Play, Tabs, QR, Credentials, Test };
  using Wifi = MenuServices::Wifi;
  using Status = MenuServices::Status;
  App* const apps;
  const unsigned count;
  MenuServices* const services;
  unsigned active = 0, cursor = 0, probe = 0;
  View view = View::Play;
  bool ignoreUntilUp = false;
  uint32_t lastAction = 0, lastPaint = 0;
  unsigned progress = 0;

  Status status() const { return services ? services->status() : Status{}; }

  void startApp() {
    if (!apps[active].started) {
      apps[active].game.begin();
      apps[active].started = true;
    }
  }

  void resume(keychain::Frame& f, keychain::Screen& screen) {
    startApp();
    view = View::Play;
    ignoreUntilUp = f.held;
    const float gx = f.gravityX, gy = f.gravityY;
    f = {};
    f.gravityX = gx;
    f.gravityY = gy;
    f.redraw = true;
    screen.clear();
  }

  void open(View next, const keychain::Frame& f, keychain::Screen& screen) {
    view = next;
    ignoreUntilUp = f.held;
    lastAction = f.nowMs;
    progress = 0;
    paint(f, screen, status());
  }

  void navigate(const keychain::Frame& f, keychain::Screen& screen) {
    if (f.longPress) {
      if (view == View::Tabs && cursor > count) {
        probe = 0;
        return open(View::Test, f, screen);
      }
      if (view == View::Tabs && services) {
        const Wifi wifi = status().wifi;
        if (wifi == Wifi::StopError) {
          services->setWifi(false);
          return open(View::Tabs, f, screen);
        }
        if (wifi == Wifi::Off || wifi == Wifi::Error) services->setWifi(true);
        return open(View::QR, f, screen);
      }
      if (view == View::Credentials) {
        services->setWifi(false);
        return open(View::Tabs, f, screen);
      }
    }
    // Updating the cursor immediately permits tap-then-hold. Defer detail
    // changes until singleTap, so double-tap never exposes the password.
    if (view == View::Tabs && f.tapReleased) {
      cursor = (cursor+1) % (count+2);
      return open(View::Tabs, f, screen);
    }
    if (f.singleTap && view != View::Tabs) {
      if (view == View::Test) {
        probe = (probe+1) % menu::probeCount;
        return open(View::Test, f, screen);
      }
      return open(view == View::QR ? View::Credentials : View::QR, f, screen);
    }

    const bool canHold = view == View::Tabs || view == View::Credentials;
    unsigned amount = 0;
    if (canHold && f.held) {
      const uint32_t held = f.nowMs-lastAction;
      amount = held >= keychain::holdMs ? 124 : unsigned(held*124/keychain::holdMs);
    }
    const unsigned interval = view == View::Test && !probe ? 50 : 500;
    const bool timed = f.nowMs-lastPaint >= interval;
    if (amount == progress && !f.redraw && !timed) return;
    progress = amount;
    const auto info = status();
    // A QR code stays still while scanning. Redraw only after a panel reset
    // or remove it immediately if the network has stopped.
    if (view == View::QR && info.wifi == Wifi::Ready && !f.redraw) {
      lastPaint = f.nowMs;
      return;
    }
    paint(f,screen,info);
  }

  void paint(const keychain::Frame& f, keychain::Screen& screen, const Status& info) {
    lastPaint = f.nowMs;
    screen.clear();
    if ((view == View::QR || view == View::Credentials) && info.wifi != Wifi::Ready)
      view = View::Tabs;
    if (view == View::QR) return services->drawQR(screen);

    menu::header(screen, info);
    if (view == View::Test) {
      menu::diagnostics(screen, probe, f, info);
    } else if (view == View::Credentials) {
      menu::credentials(screen, info);
    } else {
      menu::tabs(screen, cursor < count ? 0 : cursor == count ? 1 : 2);
      if (cursor < count) {
        const unsigned first = cursor - cursor%2;
        for (unsigned i=first; i<count && i<first+2; ++i) {
          const App& app = apps[i];
          menu::row(screen, i-first, app.icon, app.title, app.action, i==cursor);
        }
        menu::gestures(screen, "NEXT", "SELECT");
      } else if (cursor == count) {
        menu::connect(screen, info, services != nullptr);
      } else {
        menu::tests(screen, info);
      }
    }
    if (progress) pixel::fill(screen, 2, 108, progress, 2);
  }
};
