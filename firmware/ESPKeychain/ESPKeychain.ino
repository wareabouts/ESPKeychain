// Match PowerConfig.h to the switch first. Default D1 HIGH in ON, legacy LOW in ON.
// Select XIAO_ESP32C6, enable USB CDC On Boot and slide ON before uploading.
#include "Keychain.h"
#include "Sand.h"
#include "Labyrinth.h"
#include "Ink.h"
#include "Jelly.h"
#include "Hunter.h"
#include "Orbit.h"
#include "Racing.h"
#include "Swarm.h"
#include "Dogfight.h"
#include "Gino.h"
#include "ScreenShow.h"
#include "Launcher.h"
#include "Console.h"
#include "Benchmark.h"
#include "SleepCheck.h"

Sand sand;
Labyrinth maze;
Ink ink;
Jelly jelly;
Hunter hunter;
Orbit orbit;
Racing racing;
Swarm swarm;
Dogfight dogfight;
Gino gino;
ScreenShow screenShow;
Console services;
Scores records;

// The first entry starts on boot. Add your app here. See docs/apps.md.
Launcher::App apps[] = {
  {sand, "FLOW", "TUNE", Launcher::Icon::Flow},
  {maze, "LABYRINTH", "PRECISION", Launcher::Icon::Maze, Scores::Table::Maze},
  {ink, "INK", "PEN", Launcher::Icon::Pen},
  {jelly, "JELLY", "BOUNCE", Launcher::Icon::Jelly},
  {hunter, "HUNTER", "FIRE", Launcher::Icon::Target, Scores::Table::Hunter},
  {orbit, "ORBIT", "FIRE", Launcher::Icon::Ship, Scores::Table::Orbit},
  {racing, "RACING", "PAUSE", Launcher::Icon::Car, Scores::Table::Racing},
  {swarm, "SWARM", "PULSE", Launcher::Icon::Swarm, Scores::Table::Swarm},
  {dogfight, "DOGFIGHT", "FIRE", Launcher::Icon::Plane, Scores::Table::Dogfight},
  {gino, "GINO", "JUMP", Launcher::Icon::Runner, Scores::Table::Gino},
  {screenShow, "SCREEN", "NEXT", Launcher::Icon::Show},
};
Launcher game(apps, &services, &records);

void setup() {
  keychain::start(game, benchmark::run);
}

void loop() {
  services.poll();
  keychain::tick(&services.battery());
}
