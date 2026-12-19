// Host tests drive the production state machine through its hardware boundaries.
#include "SleepCheck.h"
#include "Console.h"
#include "Devices.h"
#include "Sand.h"
#include "Launcher.h"
#include "esp_sleep.h"
#include <cmath>
#include <cstdio>

// Exercise the default sketch entry points as well as the instrumented game.
void setup();
void loop();

void testSketch() {
  board.level[D1] = slideOn;
  board.level[D8] = HIGH;
  board.now = UINT32_MAX - 24;  // Settle interval crosses millis() rollover.
  setup();
  for (int i = 0; i < 41; ++i) loop();
  assert(Wire.running && Wire.dataBytes > 2048 && Serial.log.empty());
  Serial.incoming = '?';
  loop();
  assert(Serial.log.find("OLED and motion active") != std::string::npos);
  assert(Serial.log.find("Firmware build ") != std::string::npos);
  const int first = Wire.dataBytes;
  assert(Wire.tiltReads == 1);
  for (int i = 0; i < 80; ++i) loop();
  assert(Wire.tiltReads == 11);  // Once per 8 ms, including when frames are cheap.
  assert(Wire.dataBytes > first);  // Tilt animates the OLED.
  auto tap = [] {
    board.level[D8] = LOW;
    for (int i = 0; i < 45; ++i) loop();
    board.level[D8] = HIGH;
    for (int i = 0; i < 65; ++i) loop();
  };
  assert(Wire.panelOn && Wire.panelCommands == 2);
  tap();
  assert(Wire.panelOn);
  tap();
  assert(Wire.panelOn && Wire.panelCommands == 2);
  const int before = Wire.dataBytes, samples = Wire.tiltReads;
  Serial.incoming = '?';
  for (int i = 0; i < 400; ++i) loop();
  assert(Serial.log.find("OLED off") == std::string::npos);
  assert(Wire.dataBytes > before && Wire.tiltReads > samples && Wire.panelOn);
  tap();
  tap();
  assert(Wire.panelOn && Wire.panelCommands == 2 && Wire.starts == 1);
  // Exercise the actual sketch's selected games and the USB status line.
  auto hold = [] {
    board.level[D8] = LOW;
    for (int i = 0; i < 800; ++i) loop();
    board.level[D8] = HIGH;
    Wire.tilt(0,0);
    for (int i = 0; i < 840; ++i) loop();
  };
  auto status = [](const char* name) {
    Serial.log.clear();
    Serial.incoming = '?';
    loop();
    if (Serial.log.find(name)==std::string::npos) fprintf(stderr,"Expected %s, got %s",name,Serial.log.c_str());
    assert(Serial.log.find(name) != std::string::npos);
  };
  auto pick=[&](int i,int n) {
    const auto cell=menu::Grid{unsigned(n),0}.rect(i);
    Wire.tilt((cell.x+cell.w/2-64)/125.f,(cell.y+cell.h/2-64)/125.f);
    for (int j=0;j<125;++j) loop();
    tap();
    for (int j=0;j<390;++j) loop();
  };
  status("FLOW");
  constexpr const char* titles[]={"LABYRINTH","INK","JELLY","HUNTER","ORBIT","RACING","SWARM","DOGFIGHT","GINO","SCREEN"};
  int previous=0;
  for (int index : {1,2,3,4,5,7,8,9,10,6}) {
    const auto title=titles[index-1];
    hold();
    status("Menu");
    pick(0,5);
    status("Apps");
    if (previous/8!=index/8) pick(8,9);
    pick(index%8,9);
    previous=index;
    status("Center");
    Wire.tilt(0,0);
    for (int j=0;j<805;++j) loop();
    status(title);
  }
  // With Racing open, sweep straight to the right and keep
  // leaning. Inspect the highlighted card in the simulated SH1107 RAM.
  auto courseCard=[](int selected) {
    for(int i=0;i<3;++i) {
      const int x=5+42*i,y=43;
      assert(((Wire.ram[(y/8)*128+x]>>(y%8))&1)==(i==selected));
    }
  };
  courseCard(0);
  Wire.tilt(0,0); // Release the rightward tilt used to enter Racing.
  for(int i=0;i<20;++i)loop();
  Wire.tilt(.29f,.75f);
  for(int i=0;i<140;++i)loop();
  courseCard(1);
  for(int i=0;i<520;++i)loop();
  courseCard(2);
  Wire.tilt(0,.82f);
  for(int i=0;i<100;++i)loop();
  courseCard(2);
  Wire.tilt(0,0);
  for (int i=0;i<40;++i) loop();
  tap();
  for(int i=0;i<380;++i)loop();
  tap(); tap(); // Back from the countdown preserves Mesa.
  courseCard(2);
  Wire.tilt(-.65f,.65f);
  for(int i=0;i<50;++i)loop();
  courseCard(0);
  hold();
  Wire.tilt(0,0);
  pick(1,5);
  status("Best");
  pick(3,7); // Racing times
  status("Scores");
  tap(); tap();
  status("Best");
  tap(); tap();
  status("Menu");
  pick(2,5);
  status("Wi-Fi");
  pick(menu::updateTile,menu::wifiCount);
  status("Update"); // Offline. No network checks or writes.
  tap(); tap();
  status("Wi-Fi");
  tap(); tap();
  status("Menu");
  pick(3,5);
  status("Settings");
  assert(!Wire.gyroOn && !Wire.gyroReads);
  pick(1,menu::settingsCount); // Accelerometer
  assert(!Wire.gyroOn && !Wire.gyroReads);
  tap(); tap();
  pick(2,menu::settingsCount); // Gyroscope
  for (int i=0;i<120;++i) loop();
  assert(Wire.gyroOn && Wire.gyroReads);
  tap(); tap();
  assert(!Wire.gyroOn);
  assert(Wire.contrast==128);
  pick(3,menu::settingsCount);
  status("Brightness");
  Wire.tilt(-.38f,-.08f);
  for (int i=0;i<160;++i) loop();
  tap();
  for (int i=0;i<350;++i) loop();
  assert(Wire.contrast==10 && fakeNvs::flash["light"][0]==0);
  tap(); tap();
  pick(8,9); // More
  pick(0,9);
  assert(!pwm.attached);
  status("Sound");
  Wire.tilt(-.13f,-.12f);
  for (int i=0;i<180;++i) loop();
  tap();
  for (int i=0;i<350;++i) loop();
  assert(pwm.attached && pwm.duty && fakeNvs::flash["volume"][0]==1);
  board.slide(slideOff);
  for (int i = 0; i < 41; ++i) loop();
  assert(board.sleeping && board.isolated && !pwm.attached && !pwm.duty);
}

struct TestGame final : keychain::Game {
  bool gyro = false;
  bool needsGyro() const override { return gyro; }
  int starts = 0, frames = 0;
  int singles = 0, doubles = 0, holds = 0;
  keychain::Frame last{};
  void begin() override { ++starts; }
  void update(const keychain::Frame& frame, keychain::Screen& screen) override {
    ++frames;
    if (frame.singleTap) ++singles;
    if (frame.longPress) ++holds;
    if (frame.doubleTap) {
      ++doubles;
      screen.panelOn = !screen.panelOn;
    }
    last = frame;
    assert(last.gravityX == -Wire.ay/16384.f && last.gravityY == -Wire.ax/16384.f);
    screen.clear();
    for (int x = 0; x < 128; ++x) screen.plot(x, frames % 8);
  }
};

void boot(keychain::Game& game, int slide, bool wake = false) {
  board = {};
  Wire = {};
  board.wake = wake;
  if (wake) board.holds = busPins;
  board.level[D1] = slide;
  board.level[D8] = HIGH;
  keychain::start(game);
  assert(board.mode[D1] == slideMode && board.isolated && !board.holds);
}

void ticks(int count = 1) {
  while (count--) {
    assert(!board.sleeping);
    keychain::tick();
  }
}

void settleOff() {
  ticks(39);
  assert(!board.armed && !board.sleeping);
  ticks();
  assert(board.sleeping);
}

void testPowerAndInput() {
  TestGame game;
  boot(game, slideOff);
  settleOff();
  assert(!Wire.starts && !game.starts);
  boot(game, slideOn, true);
  ticks(39);
  assert(!Wire.starts);
  ticks(2);
  assert(game.starts == 1 && game.last.wokeFromSlide && !game.last.deltaMs);
  assert(Wire.dataBytes == 2048 + 128);
  assert(game.last.accelX==.25f && game.last.accelY==-.5f &&
         game.last.accelZ==.828125f && !game.last.gyroReady);
  game.gyro=true;
  ticks(50);
  assert(Wire.gyroOn && !game.last.gyroReady);
  ticks(80);
  assert(game.last.gyroReady && game.last.gyroX==1 &&
         game.last.gyroY==-2 && game.last.gyroZ==100);
  game.gyro=false;
  ticks(10);
  assert(!Wire.gyroOn && !game.last.gyroReady && game.last.gyroX==0);

  board.level[D8] = LOW;
  ticks(8);
  board.level[D8] = HIGH;
  ticks(8);
  assert(!game.last.held && !game.last.released);
  board.level[D8] = LOW;
  ticks(15);
  assert(!game.last.held);
  ticks();
  assert(game.last.held && game.last.pressed);
  ticks();
  assert(game.last.held && !game.last.pressed);
  board.level[D8] = HIGH;
  ticks(16);
  assert(game.last.released && !game.last.held);
  ticks();
  assert(!game.last.released);

  // Both edges happen between ticks. Preserve the game but restart both devices.
  const int before = game.frames;
  board.slide(slideOff);
  board.slide(slideOn);
  assert(!keychain::powered());
  ticks(40);
  assert(Wire.ends == 1 && board.isolated && game.frames == before);
  ticks(2);
  assert(Wire.starts == 2 && game.starts == 1 && game.frames == before + 1);
  assert(game.last.deltaMs == 0);

  Wire.cutAfter = 1;  // This game changes a single page, sent in one transfer.
  ticks();
  assert(!keychain::powered() && !Wire.cutAfter && Serial.log.empty());
  ticks();
  assert(Wire.ends == 2 && board.isolated);
  settleOff();
}

void testSwitchedDivider() {
  SleepCheck diagnostic;
  Console console;
  boot(diagnostic, slideOn, true);
  adcReading = 1850;
  adcReads = 0;
  ticks(99);
  assert(!console.status().batteryMv && !adcReads);
  ticks();
  if (KEYCHAIN_BATTERY_DIVIDER) {
    assert(console.status().batteryMv == 3700 && adcReads == 16);
    board.slide(slideOff);
    board.slide(slideOn);  // Both edges between two frames.
    assert(!console.status().batteryMv && adcReads == 16);
    adcReading = 2025;
    ticks(100);  // 99 ms since the transition was processed.
    assert(!console.status().batteryMv && adcReads == 16);
    ticks();
    assert(console.status().batteryMv == 4050 && adcReads == 32);
    ticks(5000);
    cutAdcAt = adcReads + 4;
    assert(!console.status().batteryMv && adcReads == cutAdcAt);
    cutAdcAt = 0;
  } else {
    assert(!console.status().batteryMv && !adcReads);
    board.slide(slideOff);
  }
  assert(!keychain::powered());
  ticks();
  settleOff();
  assert(board.isolated && !Wire.starts);
}

void testBatteryPause() {
  // A static drawing catches both stale overlays and edits to app memory.
  struct Drawing : keychain::Game {
    int frames=0, starts=0;
    void begin() override { ++starts; }
    void update(const keychain::Frame& f,keychain::Screen& s) override {
      if (!frames) {
        s.clear();
        s.plot(64,6);
      }
      assert(s.pixels[64]==64 && !f.singleTap && !f.doubleTap && !f.longPress);
      ++frames;
    }
  } game;
  boot(game,slideOn);
  Battery b;
  auto tick=[&] { keychain::tick(&b); };
  auto next=[&](unsigned mv) {
    board.now+=5000;
    b.sample(mv);
    tick();
  };
  auto tap=[&] {
    board.level[D8]=LOW;
    tick();
    board.now+=20;
    tick();
    board.level[D8]=HIGH;
    tick();
    board.now+=20;
    tick();
  };
  ticks(40);
  board.now=UINT32_MAX-11000;
  next(3600);
  uint8_t original[2048];
  memcpy(original,Wire.ram,sizeof original);
  next(3590);
  assert(memcmp(original,Wire.ram,sizeof original)!=0);
  board.now+=2000;
  tick();
  assert(!memcmp(original,Wire.ram,sizeof original)); // Expired across wrap.
  next(3490);
  const int frames=game.frames,reads=Wire.tiltReads;
  next(3480);
  assert(b.paused && Wire.panelOn && Wire.motionAsleep && !pwm.attached);
  Serial.incoming='?';
  tick();
  assert(Serial.log.find("3480 mV | est 5%")!=std::string::npos);
  next(3800);
  next(3800);
  assert(!Wire.panelOn && !board.sleeping);
  tap();
  assert(Wire.panelOn && b.paused);
  next(0);
  for(int i=0;i<7;++i) next(3800);
  assert(b.ready() && b.paused && !Wire.panelOn && Wire.tiltReads==reads);
  tap(); // First press wakes the dark panel without firing into the game.
  assert(b.paused && Wire.panelOn && game.frames==frames);
  tap();
  assert(!b.paused && !Wire.motionAsleep && game.starts==1 && game.frames>frames);
  assert(!memcmp(original,Wire.ram,sizeof original));
  board.now+=400;
  tick();
  next(3450);
  next(3450);
  board.slide(slideOff);
  tick();
  settleOff();
  assert(board.sleeping && board.isolated);
}

void checkFault(int flashes, const char* reason) {
  assert(board.isolated && !Wire.running && Serial.log.find(reason) != std::string::npos);
  assert(board.mode[LED_BUILTIN] == OUTPUT);
  for (int ms = 1; ms < 2000; ++ms) {
    ticks();
    const bool on = ms < 200 * flashes && ms % 200 < 100;
    assert(digitalRead(LED_BUILTIN) == (on ? LOW : HIGH));
  }
  ticks();
  assert(digitalRead(LED_BUILTIN) == LOW);
}

void retry() {
  board.level[D8] = HIGH;
  ticks(16);
  int attempts = Wire.starts;
  board.level[D8] = LOW;
  ticks(15);
  assert(Wire.starts == attempts);
  ticks();
  assert(Wire.starts == attempts + 1);
}

// First tick detects the raw edge. Fifteen more ticks debounce it.
void button(int level) {
  board.level[D8] = level;
  ticks(16);
}

void tapButton() {
  button(LOW);
  button(HIGH);
}

void testGestures() {
  TestGame game;
  boot(game, slideOn);
  ticks(41);
  board.now = UINT32_MAX - 100;
  tapButton();
  assert(game.last.tapReleased && !game.last.singleTap);
  ticks(320);  // The entire window starts at release and crosses rollover.
  assert(!game.singles && !game.doubles);
  ticks();
  assert(game.singles == 1 && game.last.singleTap && !game.last.tapReleased);

  // The second press lands exactly on the deadline. Wait for its release
  // before deciding whether it's a double-tap or a hold.
  tapButton();
  ticks(320-16);
  button(LOW);
  ticks(350);
  assert(game.singles == 1 && !game.doubles && Wire.panelOn);
  button(HIGH);
  assert(game.last.doubleTap && !game.last.singleTap);
  ticks(321);
  assert(game.singles == 1 && game.doubles == 1 && !Wire.panelOn);

  // A release one tick before the hold threshold is still a tap.
  button(LOW);
  ticks(699-16);
  button(HIGH);
  assert(game.last.tapReleased && !game.holds);
  ticks(321);
  assert(game.singles == 2);

  // The second press of a pair becomes a hold. Its debounced release lands
  // on the threshold and must suppress both pending gestures.
  board.now = UINT32_MAX - 400;
  tapButton();
  button(LOW);
  ticks(700-16);
  button(HIGH);
  assert(game.last.longPress && !game.last.tapReleased && game.holds == 1);
  ticks(321);
  assert(game.singles == 2 && game.doubles == 1 && !Wire.panelOn);

  // A sensor fault must unblank the recovery instructions. Retry is immediate.
  tapButton();
  Wire.mpu = 0;
  ticks(8);
  assert(Wire.panelOn && !Wire.running);
  Wire.mpu = 0x68;
  retry();
  ticks(900);
  button(HIGH);
  ticks(321);
  assert(game.starts == 1 && game.holds == 1 && game.singles == 2 && game.doubles == 1);
  tapButton();
  board.slide(slideOff);
  board.slide(slideOn);
  ticks(450);
  assert(game.singles == 2 && Wire.panelOn);
  board.slide(slideOff);
  ticks();
  settleOff();
}

// Drive the real button debouncer, launcher and display with two observable
// games. Pausing must stop both callbacks and the game's logical clock.
void testLauncher() {
  TestGame sand, maze;
  Launcher::App apps[] = {{sand,"FLOW","SCATTER",Launcher::Icon::Flow},
                            {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze}};
  Launcher games(apps);
  boot(games, slideOn);
  board.level[D8] = LOW;  // Held through boot must not immediately enter Games.
  ticks(950);
  button(HIGH);
  ticks(321);
  assert(!strcmp(games.name(), "FLOW") && sand.starts == 1 && !maze.starts);
  assert(!sand.holds && !sand.singles && !sand.doubles);

  auto openMenu = [&](TestGame& current) {
    button(LOW);
    ticks(699);
    const int pausedFrames = current.frames;
    const uint32_t pausedTime = current.last.nowMs;
    ticks();
    assert(!strcmp(games.name(), "Center") && Wire.panelOn);
    ticks(850);  // A continuing hold must not select the highlighted game.
    Wire.tilt(0,0);
    button(HIGH);
    ticks(810);
    assert(!strcmp(games.name(), "Menu") && current.frames == pausedFrames);
    return pausedTime;
  };
  auto checkResume = [](const TestGame& game, uint32_t pausedTime) {
    const auto& f = game.last;
    assert(game.starts == 1 && f.redraw && f.deltaMs == 0 && f.nowMs == pausedTime);
    assert(!f.held && !f.pressed && !f.released && !f.tapReleased);
    assert(!f.singleTap && !f.doubleTap && !f.longPress);
  };

  // Opening the menu must restore a blanked panel. No extra tap on release.
  tapButton();
  tapButton();
  assert(sand.doubles == 1 && !Wire.panelOn);
  const uint32_t sandTime = openMenu(sand);
  const int sandFrames = sand.frames;
  auto choose = [](float x,float y) {
    Wire.tilt(x,y);
    ticks(120);
    tapButton();
    ticks(321);
  };
  choose(-.36f,-.3f);
  assert(!strcmp(games.name(), "Apps"));
  Wire.tilt(.4f,0);
  ticks(120);
  tapButton();
  Wire.tilt(-.36f,-.3f); // Changing tilt after the press cannot change the choice.
  ticks(320);
  assert(!maze.starts && !strcmp(games.name(),"Apps"));
  ticks();
  assert(!strcmp(games.name(),"Center") && maze.frames==0);
  Wire.tilt(0,0);
  ticks(800);
  assert(!strcmp(games.name(), "LABYRINTH") && maze.frames == 1);
  checkResume(maze,0);
  assert(!maze.singles && !maze.doubles && !maze.holds);
  tapButton();
  ticks(321);
  assert(maze.singles == 1);

  // Back climbs one level. Neither half of the double tap reaches the game.
  const uint32_t mazeTime = openMenu(maze);
  choose(-.36f,-.3f);
  assert(!strcmp(games.name(),"Apps"));
  tapButton();
  tapButton();
  assert(!strcmp(games.name(),"Menu"));
  tapButton();
  tapButton();
  assert(!strcmp(games.name(), "LABYRINTH"));
  checkResume(maze, mazeTime);
  ticks(321);
  assert(maze.singles == 1 && !maze.doubles && !maze.holds && Wire.panelOn);
  assert(sand.frames == sandFrames);

  // Returning resumes the exact clock and consumes all menu input.
  openMenu(maze);
  choose(-.36f,-.3f);
  choose(-.36f,-.3f);
  Wire.tilt(0,0);
  ticks(800);
  assert(!strcmp(games.name(), "FLOW"));
  checkResume(sand, sandTime);
  assert(!sand.singles && sand.doubles == 1 && !sand.holds && Wire.panelOn);
  board.slide(slideOff);
  ticks();
  settleOff();
}

void testMenuTimeoutAndRetry() {
  TestGame sand, maze;
  Launcher::App apps[] = {{sand,"FLOW","SCATTER",Launcher::Icon::Flow},
                            {maze,"LABYRINTH","PRECISION",Launcher::Icon::Maze}};
  Launcher games(apps);
  boot(games, slideOn);
  board.now = UINT32_MAX - 1500;
  ticks(41);
  button(LOW);
  ticks(700);
  ticks(30001); // A continuing press is not idle time.
  assert(!strcmp(games.name(), "Center"));
  Wire.tilt(0,0);
  button(HIGH);
  ticks(320);
  const uint32_t pausedTime = sand.last.nowMs;
  // Leaving the launcher untouched should resume the paused app.
  ticks(29999);
  assert(!strcmp(games.name(), "Menu"));
  ticks();
  assert(!strcmp(games.name(), "FLOW") && !maze.starts);
  assert(sand.last.redraw && !sand.last.deltaMs && sand.last.nowMs == pausedTime);
  assert(!sand.singles && !sand.doubles && !sand.holds);

  button(LOW);
  ticks(700);
  button(HIGH);
  ticks(800);
  Wire.tilt(-.36f,-.3f);
  ticks(120);
  tapButton();
  ticks(321);
  uint8_t selected[sizeof Wire.ram];
  memcpy(selected, Wire.ram, sizeof selected);
  Wire.mpu = 0;
  ticks(8);
  assert(!Wire.running && memcmp(selected, Wire.ram, sizeof selected));
  Wire.mpu = 0x68;
  retry();
  ticks(800);  // Holding the retry press must not launch a game.
  button(HIGH);
  ticks(321);
  assert(!strcmp(games.name(), "Apps") && !maze.starts);
  assert(!memcmp(selected, Wire.ram, sizeof selected));
  board.slide(slideOff);
  ticks();
  settleOff();  // The power switch remains authoritative inside Games.
}

void testRecovery() {
  TestGame game;
  boot(game, slideOn);
  Wire.startFails = true;
  ticks(40);
  checkFault(1, "I2C failed");
  Wire.startFails = false;
  Wire.oled = 0;
  retry();
  checkFault(2, "OLED failed");
  Serial.log.clear();
  Serial.incoming = '?';
  ticks();
  assert(Serial.log.find("OLED failed") != std::string::npos && board.isolated);
  Wire.oled = 0x3d;
  Wire.mpu = 0;
  retry();
  assert(Wire.dataBytes > 2048);  // IMU recovery notice on the working OLED.
  checkFault(3, "IMU failed");
  Wire.mpu = 0x69;
  Wire.id = 0xff;
  retry();
  checkFault(4, "Unexpected sensor ID");
  assert(!game.starts && Wire.ends == 4);
  Wire.id = 0x68;
  retry();
  ticks();
  assert(game.starts == 1 && game.frames == 1 && Wire.running && !game.last.wokeFromSlide);
  // An OLED disconnected during play should recover without resetting the game.
  Wire.oled = 0;
  Serial.log.clear();
  ticks();
  checkFault(2, "OLED failed");
  Wire.oled = 0x3c;
  retry();
  ticks();
  assert(game.starts == 1 && game.frames == 3 && game.last.deltaMs == 0);
  board.slide(slideOff);
  ticks();
  settleOff();
}

void testDiagnostics() {
  SleepCheck diagnostic;
  boot(diagnostic, slideOn, true);
  ticks(500);
  assert(digitalRead(LED_BUILTIN) == LOW);
  board.level[D8] = LOW;
  ticks(500);
  assert(Serial.log.find("Awake via D1 | D8 pressed") != std::string::npos);
  assert(!Wire.starts && board.isolated);
  board.armFails = true;
  board.slide(slideOff);
  ticks(41);
  checkFault(5, "Power setup failed");
  assert(!board.sleeping && !board.armed);
}

void testDisplay() {
  TestGame game;
  boot(game, slideOn);
  ticks(40);
  keychain::Screen pixels;
  keychain::Frame input{};
  input.deltaMs = 40;
  Sand sand;
  sand.begin();
  Wire.transfers = Wire.busBytes = 0;
  const int gx[] = {0,1,0,-1}, gy[] = {1,0,-1,0};
  for (int i = 0; i < 96; ++i) {
    input.gravityX = 0.94f * gx[(i / 12) % 4];
    input.gravityY = 0.94f * gy[(i / 12) % 4];
    if (i%24==0) sand.scatter();
    sand.update(input, pixels);
    assert(devices::show(pixels.pixels) == devices::Result::Ok);
    assert(memcmp(Wire.ram, pixels.pixels, sizeof Wire.ram) == 0);
  }
  std::printf("Sand replay: %d OLED transactions, %d bytes over 96 frames\n",
              Wire.transfers, Wire.busBytes);
  memset(pixels.pixels, 0xff, sizeof pixels.pixels);
  assert(devices::show(pixels.pixels) == devices::Result::Ok);
  Wire.transfers = Wire.busBytes = 0;
  pixels.clear();
  assert(devices::show(pixels.pixels) == devices::Result::Ok);
  assert(memcmp(Wire.ram, pixels.pixels, sizeof Wire.ram) == 0);
  std::printf("Full frame: %d transactions, %d bytes\n", Wire.transfers, Wire.busBytes);
  std::fflush(stdout);
  assert(Wire.transfers == 16);
  Wire.transfers = Wire.dataBytes = 0;
  pixels.plot(0, 127);
  pixels.plot(4, 127);
  pixels.plot(127, 127);
  assert(devices::show(pixels.pixels) == devices::Result::Ok);
  assert(Wire.transfers == 2 && Wire.dataBytes == 6);
  assert(memcmp(Wire.ram, pixels.pixels, sizeof Wire.ram) == 0);
  Wire.transfers = 0;
  assert(devices::show(pixels.pixels) == devices::Result::Ok);
  assert(!Wire.transfers);
  board.slide(slideOff);
  ticks();
  settleOff();
}

// Repeated 180-degree turns with a small tilt across the direction of fall.
// Count address, commands and pixel data through the actual SH1107 driver.
void testFlipTransfers() {
  TestGame game;
  boot(game, slideOn);
  ticks(40);
  int peak = 0;
  for (bool horizontal : {false, true}) {
    Sand sand;
    sand.begin();
    keychain::Screen pixels;
    keychain::Frame input{};
    input.deltaMs = 24;
    for (int flip = 0; flip < 5; ++flip) {
      const float major = flip % 2 ? -0.995f : 0.995f;
      input.gravityX = horizontal ? major : 0.1f;
      input.gravityY = horizontal ? 0.1f : major;
      for (int i = 0; i < 70; ++i) {
        input.nowMs += input.deltaMs;
        sand.update(input, pixels);
        Wire.busBytes = 0;
        assert(devices::show(pixels.pixels) == devices::Result::Ok);
        assert(!memcmp(Wire.ram, pixels.pixels, sizeof Wire.ram));
        if (flip && Wire.busBytes > peak) peak = Wire.busBytes;
      }
    }
  }
  std::printf("Flip peak: %d bus bytes per frame\n", peak);
  std::fflush(stdout);
  assert(peak < 740);  // 16.65 ms of wire time before host overhead at 400 kHz.

  // Rotate through flat from a corner in 240 or 480 ms. Try both diagonals
  // and imperfect alignments so a fast axis-only path cannot pass this test.
  for (int duration : {240, 480}) {
    int worst = 0;
    for (float offset : {0.f, .10f, .25f}) for (int sign : {-1, 1}) {
      Sand sand;
      sand.begin();
      keychain::Screen pixels;
      keychain::Frame input{};
      input.deltaMs = 16;
      const double angle = .7853981633974483 + offset;
      for (int turn = 0; turn < 5; ++turn) {
        bool crossed = false;
        const int direction = turn % 2 ? -1 : 1;
        for (int t = 0; t < 1480; t += 16) {
          const double g = direction * (turn && t < duration ?
              -std::cos(3.141592653589793 * t / duration) : 1);
          input.gravityX = g * std::cos(angle);
          input.gravityY = sign * g * std::sin(angle);
          input.nowMs += input.deltaMs;
          sand.update(input, pixels);
          Wire.busBytes = 0;
          assert(devices::show(pixels.pixels) == devices::Result::Ok);
          assert(!memcmp(Wire.ram, pixels.pixels, sizeof Wire.ram));
          if (turn && t >= duration/3 && t < duration+540 && Wire.busBytes > worst)
            worst = Wire.busBytes;
          if (t == duration + 480) {
            int count = 0, x = 0, y = 0;
            for (int j = 0; j < 64; ++j) for (int i = 0; i < 64; ++i) {
              if (!(Wire.ram[j/4*128 + 2*i] & (1u << (2*(j%4))))) continue;
              ++count;
              x += i;
              y += j;
            }
            assert(count == 1024);
            crossed = direction * ((x/1024. - 31.5)*std::cos(angle) +
                       sign * (y/1024. - 31.5)*std::sin(angle)) >= 17;
          }
        }
        assert(crossed);
      }
    }
    std::printf("Diagonal peak over %d ms turns: %d bus bytes per frame\n", duration, worst);
    assert(worst < 1050);
  }
}

int main() {
  testSketch();
  testPowerAndInput();
  testSwitchedDivider();
  testBatteryPause();
  testRecovery();
  testGestures();
  testLauncher();
  testMenuTimeoutAndRetry();
  testDiagnostics();
  testDisplay();
  testFlipTransfers();
  std::puts("Runtime passed: power, gestures, launcher, I2C interruption, retry, LED and sleep");
}
