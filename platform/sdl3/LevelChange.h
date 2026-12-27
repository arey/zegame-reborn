// SPDX-License-Identifier: GPL-3.0-or-later
//
// Leaves a level for another one while the game runs. The original could only choose its level
// before starting, in ZeGame.ini.
#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace zg {

// The maps of the game data. The engine compares "New.niv" with its case, to place the hero.
inline constexpr std::array<const char*, 3> kLevels{"New.niv", "Milia.niv", "big.niv"};

struct LevelFile {
    std::string name; // without its extension
    std::filesystem::path path;
};
// The maps of a folder, by name. Those in "_" are left out: the editor uses them for its trials.
std::vector<LevelFile> levelsIn(const std::filesystem::path& folder);

// Starts 'level' afresh: hero, characters and objects. To be called between two frames, once
// the engine has started a level.
void changeLevel(const char* level);

// Puts the hero in the middle of a square, which must be in the map, and the camera on them.
void startAt(int u, int v);

} // namespace zg
