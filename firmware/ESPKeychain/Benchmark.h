#pragma once

namespace benchmark {
// Installed on the XIAO only. No benchmark runs at boot.
#ifdef ARDUINO
void run();
#else
constexpr void (*run)() = nullptr;
#endif
}
