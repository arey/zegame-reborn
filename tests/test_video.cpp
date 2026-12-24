// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window: size of the picture, presentation, and changing the size of a running game.
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "MapLib.h"
#include "ScreenResize.h"
#include "SoftwareSurface.h"
#include "Video.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using zg::video::frameSize;
using zg::video::presentationRect;
using zg::video::Ratio;
using zg::video::Size;

TEST_CASE("The picture is as wide as the window", "[video]") {
    CHECK(frameSize(1280, 720, 480, Ratio::Auto) == Size{854, 480});
    CHECK(frameSize(1920, 1080, 540, Ratio::Auto) == Size{960, 540});
    CHECK(frameSize(1440, 900, 480, Ratio::Auto) == Size{768, 480});
    CHECK(frameSize(500, 900, 480, Ratio::Auto) == Size{640, 480});   // never below 4:3
    CHECK(frameSize(3000, 600, 480, Ratio::Auto) == Size{1152, 480}); // nor above 12:5
    CHECK(frameSize(0, 0, 480, Ratio::Auto) == Size{640, 480});
    CHECK(frameSize(1920, 1080, 480, Ratio::Classic) == Size{640, 480});
    CHECK(frameSize(1920, 1080, 540, Ratio::Classic) == Size{720, 540});
}

TEST_CASE("The picture keeps its proportions in the window", "[video]") {
    const auto check = [](const SDL_FRect& rect, float x, float y, float w, float h) {
        CHECK(rect.x == x);
        CHECK(rect.y == y);
        CHECK(rect.w == w);
        CHECK(rect.h == h);
    };
    check(presentationRect(1920, 1080, {640, 480}), 240, 0, 1440, 1080);
    check(presentationRect(800, 1000, {640, 480}), 0, 200, 800, 600);
    check(presentationRect(1280, 720, {854, 480}), 0, 0, 1280, 720); // no hairline
}

TEST_CASE("The window shows the frame and its gamma", "[video]") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    zg::video::WindowOptions options;
    options.hidden = true;
    options.ratio = Ratio::Classic;
    REQUIRE(zg::video::open(options));
    auto* frame = new zg::SoftwareSurface(640, 480);
    frame->fill(0x204080);

    const auto shown = [frame] {
        zg::video::draw(*frame);
        SDL_Surface* picture = SDL_RenderReadPixels(zg::video::renderer(), nullptr);
        REQUIRE(picture != nullptr);
        Uint8 r = 0, g = 0, b = 0, a = 0;
        REQUIRE(SDL_ReadSurfacePixel(picture, picture->w / 2, picture->h / 2, &r, &g, &b, &a));
        SDL_DestroySurface(picture);
        return (r << 16) | (g << 8) | b;
    };
    CHECK(shown() == 0x204080);

    uint16_t same[256];
    uint16_t doubled[256];
    for (int i = 0; i < 256; ++i) {
        same[i] = static_cast<uint16_t>(i * 256);
        doubled[i] = static_cast<uint16_t>(std::min(i * 512, 65535));
    }
    zg::video::setGamma(doubled, same, same);
    CHECK(shown() == 0x404080);
    zg::video::setGamma(same, same, same);
    CHECK(shown() == 0x204080);

    frame->Release();
    zg::video::close();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

namespace {

// Draws the scene without moving anything. The game draws the ground in blocks of half a screen
// (CALCUL_TAB); DOUBLE_BUFFERING_SM draws it in one piece.
std::vector<uint32_t> cameraView(eBlitMode mode) {
    ViewMap->BlitMode = mode;
    ViewMap->NewCamera = TRUE;
    ViewMap->AfficheViewCamera();
    const zg::SoftwareSurface& back = *zg::surfaceOf(DS->pDDSBack);
    return {back.row(0), back.row(0) + static_cast<size_t>(back.width()) * back.height()};
}

// Number of pixels of the narrow picture that the wide one shows differently at its centre.
int differences(const std::vector<uint32_t>& wide, Size wideSize,
                const std::vector<uint32_t>& narrow, Size narrowSize) {
    const int left = (wideSize.width - narrowSize.width) / 2;
    const int top = (wideSize.height - narrowSize.height) / 2;
    int count = 0;
    for (int y = 0; y < narrowSize.height; ++y) {
        for (int x = 0; x < narrowSize.width; ++x) {
            count += wide[static_cast<size_t>(top + y) * wideSize.width + left + x] !=
                             narrow[static_cast<size_t>(y) * narrowSize.width + x]
                         ? 1
                         : 0;
        }
    }
    return count;
}

// Pixels that are not black in the columns [from, to).
int lit(const std::vector<uint32_t>& picture, Size size, int from, int to) {
    int count = 0;
    for (int y = 0; y < size.height; ++y) {
        for (int x = from; x < to; ++x) {
            count += picture[static_cast<size_t>(y) * size.width + x] != 0 ? 1 : 0;
        }
    }
    return count;
}

} // namespace

TEST_CASE("A wider screen shows more of the map around the same picture", "[video][assets]") {
    const fs::path assets = ZG_ASSETS_DIR;
    if (!fs::exists(assets / "ZeGame.ini")) {
        if (std::getenv("ZG_REQUIRE_ASSETS") != nullptr) {
            FAIL("No game data: run ./scripts/fetch-assets.sh");
        }
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(assets);
    zg::setConfigFolder(assets);
    InitPak_Ini();
    CFG_AJOUT_PNJ = true;

    for (const char* level : {"New.niv", "Milia.niv", "big.niv"}) {
        CAPTURE(level);
        CFG_SCREEN_WIDTH = 640;
        CFG_SCREEN_HEIGHT = 480;
        InitPack_StartGame();
        LevelName = level;
        InitPack_StartLevel();
        bGameActive = true;
        FlipRefresh->RefreshFixed = FALSE;
        MainLoop();

        const Size classic{640, 480};
        for (const Size wide : {Size{854, 480}, Size{960, 540}, Size{1152, 480}}) {
            CAPTURE(wide.width, wide.height);
            // Taken again each time: the scene moves with the game.
            const auto exactBefore = cameraView(DOUBLE_BUFFERING_SM);
            const auto before = cameraView(BLIT_MODE);
            zg::resizeScreen(wide.width, wide.height);
            REQUIRE(DS->pDDSBack->PixWidth == wide.width);
            const auto exact = cameraView(DOUBLE_BUFFERING_SM);
            CHECK(differences(exact, wide, exactBefore, classic) == 0);
            // Where ground tiles overlap, their order depends on the blocks, so a few pixels
            // follow the screen size, as in the original's video modes.
            const auto view = cameraView(BLIT_MODE);
            CHECK(differences(view, wide, before, classic) < classic.width * classic.height / 500);
            // The map goes on beyond the old edges.
            const int side = (wide.width - classic.width) / 2;
            CHECK(lit(view, wide, 0, side) + lit(view, wide, wide.width - side, wide.width) > 0);
            MainLoop(); // the game keeps running after the change
            zg::resizeScreen(classic.width, classic.height);
        }

        ClosePack_EndLevel();
        ClosePack_EndGame();
    }
}
