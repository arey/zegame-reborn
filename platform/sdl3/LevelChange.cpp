// SPDX-License-Identifier: GPL-3.0-or-later
#include "LevelChange.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "MapLib.h"
#include "PersoLib.h"
#include "WorldSimulation.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <algorithm>
#include <system_error>

namespace fs = std::filesystem;

namespace zg {

std::vector<LevelFile> levelsIn(const fs::path& folder) {
    std::vector<LevelFile> levels;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder, error)) {
        const std::u8string stem = entry.path().stem().u8string();
        const std::u8string extension = entry.path().extension().u8string();
        const std::string name(stem.begin(), stem.end());
        if (pakKey(std::string(extension.begin(), extension.end())) == ".niv" &&
            !name.starts_with('_')) {
            levels.push_back({name, entry.path()});
        }
    }
    std::ranges::sort(levels, {}, [](const LevelFile& level) { return pakKey(level.name); });
    return levels;
}

void changeLevel(const char* level) {
    ClosePack_EndLevel();
    LevelName = level;
    InitPack_StartLevel();
    if (bGamePause) {
        ViewMap->AfficheViewCamera(); // the paused game does not draw
    }
}

void startAt(int u, int v) {
    Hero->SetPosition((u + 0.5) * WorldModel.SQR_LENGTH, (v + 0.5) * WorldModel.SQR_LENGTH);
    ViewMap->OldScreenX = ViewMap->ScreenX = Hero->peX - ViewMap->ScreenViewX / 2;
    ViewMap->OldScreenY = ViewMap->ScreenY = Hero->peY - ViewMap->ScreenViewY / 2;
    ViewMap->NewCamera = TRUE;
}

} // namespace zg
