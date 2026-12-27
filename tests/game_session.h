// SPDX-License-Identifier: GPL-3.0-or-later
//
// A level running headless: a clock the test moves, a fixed random seed and a simulated keyboard.
#pragma once

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "DIlib.h"
#include "Input.h"
#include "MapLib.h"
#include "PNJLib.h"
#include "PersoLib.h"
#include "SoftwareSurface.h"
#include "WorldSimulation.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <utility>

extern ePeriodeMode PERIODE_MODE; // defined in ZeGameMain.cpp
extern bool DEMO_TOURNANTE;

namespace zg::test {

inline bool hasGameData() {
    return std::filesystem::exists(std::filesystem::path(ZG_ASSETS_DIR) / "ZeGame.ini");
}

#define ZG_NEED_GAME_DATA()                                                                        \
    if (!zg::test::hasGameData()) {                                                                \
        if (std::getenv("ZG_REQUIRE_ASSETS") != nullptr) {                                         \
            FAIL("No game data: run ./scripts/fetch-assets.sh");                                   \
        }                                                                                          \
        SKIP("No game data: run ./scripts/fetch-assets.sh");                                       \
    }

inline void key(SDL_Scancode scancode, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = scancode;
    event.key.down = down;
    zg::input::handleEvent(event);
}

// What decides how a level plays is reset, so that the same keys give the same pictures.
class Session {
public:
    static constexpr int kFrameMs = 30; // 33 frames per second, as the game

    Session(const char* level, unsigned seed, bool characters = true, bool demo = false,
            const std::filesystem::path& data = ZG_ASSETS_DIR) {
        zg::setDataFolder(data);
        zg::input::releaseAll();
        zg::input::bindings() = zg::input::defaultBindings();
        zg::useManualClock(true);
        InitPak_Ini();
        CFG_SCREEN_WIDTH = 640;
        CFG_SCREEN_HEIGHT = 480;
        CFG_AJOUT_PNJ = characters;
        CFG_PERIODE_MODE = PERIODE_JOUR;
        CFG_DEMO_TOURNANTE = demo;
        InitPack_StartGame();
        std::srand(seed); // the game seeds with the date
        LevelName = level;
        InitPack_StartLevel();
        FlipRefresh->RefreshFixed = FALSE; // no waiting between frames
        AFFICH_MODE = LAYER_ALL;
        FRAME_RATE = FALSE;
        FONCTION_HELP = FALSE;
        FONCTION_DEBUG_HERO = FALSE;
        REFRESH_FPS = 33;
        bGameActive = true;
        bGamePause = false;
    }

    ~Session() {
        zg::input::releaseAll();
        ClosePack_EndLevel();
        ClosePack_EndGame();
        CFG_AJOUT_PNJ = false;
        CFG_DEMO_TOURNANTE = false;
        PERIODE_MODE = PERIODE_JOUR;
        AFFICH_MODE = LAYER_ALL;
        FONCTION_DEBUG_HERO = FALSE;
        REFRESH_MODE = REFRESH_FIXED;
        zg::useManualClock(false);
    }

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void run(int frames) {
        for (int i = 0; i < frames; ++i) {
            zg::advanceManualClock(kFrameMs);
            MainLoop();
        }
    }

    void press(SDL_Scancode scancode, int frames, int after = 1) {
        key(scancode, true);
        run(frames);
        key(scancode, false);
        run(after);
    }
};

// Puts the hero in the middle of an open square of New.niv: nothing to walk into within a few
// tiles.
inline void toOpenGround() {
    static const std::pair<int, int> open = [] {
        TMap& walls = *MapNiveau->PrincEtage->LayerDecors;
        constexpr int kHalf = 5;
        for (int u = kHalf; u < MapNiveau->NivWidth - kHalf; ++u) {
            for (int v = kHalf; v < MapNiveau->NivHeight - kHalf; ++v) {
                bool free = true;
                for (int du = -kHalf; du <= kHalf && free; ++du) {
                    for (int dv = -kHalf; dv <= kHalf && free; ++dv) {
                        free = walls.Carte[u + du][v + dv].isAccessible();
                    }
                }
                if (free) {
                    return std::pair{u, v};
                }
            }
        }
        FAIL("No open ground in the map");
        return std::pair{0, 0};
    }();
    // Positions are in the units of the world, SQR_LENGTH per tile.
    Hero->SetPosition((open.first + 0.5) * WorldModel.SQR_LENGTH,
                      (open.second + 0.5) * WorldModel.SQR_LENGTH);
}

} // namespace zg::test
