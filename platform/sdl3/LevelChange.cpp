// SPDX-License-Identifier: GPL-3.0-or-later
#include "LevelChange.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "MapLib.h"
#include "ZeGameMain.h"

namespace zg {

void changeLevel(const char* level) {
    ClosePack_EndLevel();
    LevelName = level;
    InitPack_StartLevel();
    if (bGamePause) {
        ViewMap->AfficheViewCamera(); // the paused game does not draw
    }
}

} // namespace zg
