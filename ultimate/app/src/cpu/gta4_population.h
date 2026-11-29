#pragma once
#include <string>
// Theft4-NX (U41, docs/switch-port/22 section 27): GTA IV's population density multipliers scaled by live keys.
namespace theft4::population {

// Once a frame (t4_bench.cpp's OnGameFrame): the game's last requested multipliers times t4_density_*.
void OnGameFrame();
// "traffic 1.00 -> 0.50, ..." (the game's request -> what it reads), or why the keys are off.
std::string Describe();

}  // namespace theft4::population
