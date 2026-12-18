// Select XIAO_ESP32C6, enable USB CDC On Boot and slide ON before uploading.
#include "Keychain.h"
#include "Sand.h"
#include "Labyrinth.h"
#include "Launcher.h"
#include "Console.h"
#include "Benchmark.h"
#include "SleepCheck.h"

Sand sand;
Labyrinth maze;
Console services;

// The first entry starts on boot. Add your app here. See docs/apps.md.
Launcher::App apps[] = {
  {sand, "SAND", "SCATTER", Launcher::Icon::Sand},
  {maze, "LABYRINTH", "PRECISION", Launcher::Icon::Maze},
};
Launcher game(apps, &services);

void setup() {
  keychain::start(game, benchmark::run);
}

void loop() {
  services.poll();
  keychain::tick();
}
