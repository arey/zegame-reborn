// SPDX-License-Identifier: GPL-3.0-or-later
#include "LevelChange.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "MapLib.h"
#include "PersoLib.h"
#include "WorldSimulation.h"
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

void startAt(int u, int v) {
    Hero->SetPosition((u + 0.5) * WorldModel.SQR_LENGTH, (v + 0.5) * WorldModel.SQR_LENGTH);
    ViewMap->OldScreenX = ViewMap->ScreenX = Hero->peX - ViewMap->ScreenViewX / 2;
    ViewMap->OldScreenY = ViewMap->ScreenY = Hero->peY - ViewMap->ScreenViewY / 2;
    ViewMap->NewCamera = TRUE;
}

} // namespace zg
