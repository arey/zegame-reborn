// SPDX-License-Identifier: GPL-3.0-or-later
//
// The software renderer: every blit and effect on small surfaces, then real frames of the game,
// saved as pictures in the build directory. The frames are skipped without the game data.
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "DDLibAsm.h"
#include "IDMap.h"
#include "ImageFile.h"
#include "ImageUtil.h"
#include "MapLib.h"
#include "PersoLib.h"
#include "PixelOps.h"
#include "SoftwareSurface.h"
#include "SpritesLib.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

extern ePeriodeMode PERIODE_MODE; // engine/ZeGameMain.cpp

namespace {

constexpr DWORD kMagenta = DDLIB_COLOR_TRANSPARENT;
constexpr DWORD kShadow = DDLIB_COLOR_TRANSLUENT;
constexpr DWORD kRed = 0xFF0000;
constexpr DWORD kGreen = 0x00FF00;
constexpr DWORD kGrey = 0x808080;

std::unique_ptr<DDSurface> makeSurface(int width, int height, DWORD color = 0) {
    auto surface = std::make_unique<DDSurface>(width, height);
    surface->AllocateMemory(static_cast<LPDIRECTDRAW4*>(nullptr), SYSTEM_MEMORY);
    surface->Fill(color);
    return surface;
}

// A row of pixels.
std::unique_ptr<DDSurface> makeRow(std::initializer_list<DWORD> colors, int height = 1) {
    auto surface = makeSurface(static_cast<int>(colors.size()), height);
    int x = 0;
    for (const DWORD color : colors) {
        for (int y = 0; y < height; ++y) {
            surface->PutPixel(x, y, color);
        }
        ++x;
    }
    return surface;
}

// A sprite covering a whole frame.
struct TestSprite {
    SpriteFrame frame;
    SpriteTile tile;

    TestSprite(std::initializer_list<DWORD> colors, int height)
        : frame(static_cast<int>(colors.size()), height) {
        const int width = static_cast<int>(colors.size());
        frame.AllocateMemory(static_cast<LPDIRECTDRAW4*>(nullptr), SYSTEM_MEMORY);
        int x = 0;
        for (const DWORD color : colors) {
            for (int y = 0; y < height; ++y) {
                frame.PutPixel(x, y, color);
            }
            ++x;
        }
        tile.pFrame = &frame;
        tile.Width = width;
        tile.Height = height;
        tile.SrcRect = {0, 0, width, height};
        tile.cfRGB = kMagenta;
        tile.coRGB = kShadow;
    }
};

// A screen with its back buffer, for the effects that draw on it.
struct TestScreen {
    TD3DScreen screen;

    TestScreen(int width, int height) : screen((setSize(width, height), nullptr)) {
        DS = &screen;
        screen.InitDDraw();
        screen.InitD3D();
    }
    ~TestScreen() { DS = nullptr; }
    TestScreen(const TestScreen&) = delete;
    TestScreen& operator=(const TestScreen&) = delete;

    DDSurface& back() { return *screen.pDDSBack; }

    static void setSize(int width, int height) {
        SCREEN_WIDTH = width;
        SCREEN_HEIGHT = height;
    }
};

} // namespace

TEST_CASE("Bitmaps become XRGB8888 surfaces, bounded to both sizes", "[render]") {
    TImage8b image(2, 2);
    auto* palette = static_cast<DWORD*>(image.GetPalAddr());
    palette[0] = 0xAB123456; // the fourth byte of a BMP palette is not a colour
    palette[1] = 0x00FF00FF;
    auto* indexes = static_cast<BYTE*>(image.GetDataAddr());
    indexes[0] = 0;
    indexes[1] = 1;
    indexes[2] = 1;
    indexes[3] = 0;

    const auto wider = makeSurface(3, 1);
    CopyImage2Surface32b(&image, wider->pDDSurf);
    CHECK(wider->GetPixel(0, 0) == 0x123456);
    CHECK(wider->GetPixel(1, 0) == kMagenta);
    CHECK(wider->GetPixel(2, 0) == kMagenta); // not covered by the picture
}

TEST_CASE("Colour keys keep the precision of the original 16-bit screen", "[render]") {
    CHECK(zg::sameColor(0xFF00FF, 0xF800F8));
    CHECK(zg::sameColor(0xF903FA, 0xFF00FF));
    CHECK_FALSE(zg::sameColor(0xF004FF, 0xFF00FF));
}

TEST_CASE("Blits copy, skip the colour key and clip", "[render]") {
    const auto source = makeRow({kRed, kMagenta, kGreen});
    source->ColorKey(kMagenta, kMagenta);
    const auto target = makeSurface(3, 1, kGrey);

    SECTION("Draw skips the key") {
        source->Draw(target.get());
        CHECK(target->GetPixel(0, 0) == kRed);
        CHECK(target->GetPixel(1, 0) == kGrey);
        CHECK(target->GetPixel(2, 0) == kGreen);
    }
    SECTION("DrawNoKey and DrawFast copy every pixel") {
        source->DrawNoKey(target.get());
        CHECK(target->GetPixel(1, 0) == kMagenta);
        target->Fill(kGrey);
        source->DrawFast(target.get(), 0, 0);
        CHECK(target->GetPixel(1, 0) == kMagenta);
    }
    SECTION("DrawFastCK clips on the left") {
        source->DrawFastCK(target.get(), -2, 0);
        CHECK(target->GetPixel(0, 0) == kGreen);
        CHECK(target->GetPixel(1, 0) == kGrey);
    }
    SECTION("Draw clips on the right") {
        source->DestRect = {2, 0, 5, 1};
        source->Draw(target.get());
        CHECK(target->GetPixel(1, 0) == kGrey);
        CHECK(target->GetPixel(2, 0) == kRed);
    }
    SECTION("A larger destination stretches the source") {
        const auto wide = makeSurface(6, 1, kGrey);
        source->DestRect = {0, 0, 6, 1};
        source->Draw(wide.get());
        CHECK(wide->GetPixel(1, 0) == kRed);
        CHECK(wide->GetPixel(2, 0) == kGrey);
        CHECK(wide->GetPixel(5, 0) == kGreen);
    }
}

TEST_CASE("Sprite shadows halve the background", "[render]") {
    TestSprite sprite({kRed, kMagenta, kShadow}, 3);
    const auto target = makeSurface(3, 4, kGrey);

    SpriteDrawShadowClip(0, 0, target.get(), &sprite.tile);
    CHECK(target->GetPixel(0, 0) == kRed);
    CHECK(target->GetPixel(1, 0) == kGrey);
    CHECK(target->GetPixel(2, 0) == 0x404040);
    CHECK(target->GetPixel(0, 1) == kRed);
    CHECK(target->GetPixel(0, 2) == kGrey); // the original never draws the last visible row

    target->Fill(kGrey);
    SpriteDrawShadowClip(0, -1, target.get(), &sprite.tile);
    CHECK(target->GetPixel(0, 0) == kRed);
    CHECK(target->GetPixel(0, 1) == kGrey);
}

TEST_CASE("Scenery shadows use the rectangles set by the map", "[render]") {
    const auto tile = makeRow({kRed, kMagenta, kShadow, kGreen}, 2);
    const auto target = makeSurface(3, 2, kGrey);
    tile->SrcRect = {1, 0, 4, 2};
    tile->DestRect = {0, 0, 3, 2};

    SpriteDrawShadowClip(target.get(), tile.get());

    CHECK(target->GetPixel(0, 1) == kGrey);
    CHECK(target->GetPixel(1, 1) == 0x404040);
    CHECK(target->GetPixel(2, 1) == kGreen);
}

TEST_CASE("The night filter halves red and green", "[render]") {
    TestScreen test(2, 1);
    test.back().PutPixel(0, 0, 0xC86432);
    NightFilter();
    CHECK(test.back().GetPixel(0, 0) == 0x643232);
}

TEST_CASE("Software translucency mixes the sprite with the background", "[render]") {
    TestSprite sprite({kRed, kMagenta}, 1);
    const auto target = makeSurface(2, 1, 0x0000FF);

    SpriteDrawTransluenceClip(0, 0, target.get(), &sprite.tile, 170);

    CHECK(target->GetPixel(0, 0) == 0xA90054);
    CHECK(target->GetPixel(1, 0) == 0x0000FF);
}

TEST_CASE("Direct3D blending modes", "[render]") {
    CHECK(zg::alphaBlendPixel(0xFFFFFF, 0x000000, 170) == 0xAAAAAA);
    CHECK(zg::alphaBlendPixel(0x123456, 0x654321, 255) == 0x123456);
    CHECK(zg::alphaBlendPixel(0x123456, 0x654321, 0) == 0x654321);
    CHECK(zg::additivePixel(0x80FF10, 0x900110) == 0xFFFF20);
    CHECK(zg::modulatePixel(0x804020, 0xFFFFFF) == 0x804020);
}

TEST_CASE("3D sprites are blended with the alpha of their colour", "[render]") {
    TestScreen test(3, 1);
    TestSprite sprite({0xFFFFFF, kMagenta}, 1);
    sprite.frame.ColorKey(kMagenta, kMagenta);
    Sprite3DTile tile;
    tile.Width = 2;
    tile.Height = 1;
    tile.Create3DSprite(test.screen.Get3DDevice(), 0xAAFFFFFF, 0, 0, 0, 1, 1, sprite.frame);
    test.back().Fill(0);

    test.screen.InitRenderScene3D();
    test.screen.Set3DRenderState(true, false, false);
    tile.SpriteRender(1, 0);
    test.screen.CloseRenderScene3D();

    CHECK(test.back().GetPixel(0, 0) == 0);
    CHECK(test.back().GetPixel(1, 0) == 0xAAAAAA);
    CHECK(test.back().GetPixel(2, 0) == 0);

    // Alpha test: nearly transparent texels are dropped.
    test.back().Fill(0);
    test.screen.Set3DRenderState(false, true, false);
    tile.SetVertexColor(0, 0x07FFFFFF, 0x07FFFFFF);
    tile.SpriteRender(1, 0);
    CHECK(test.back().GetPixel(1, 0) == 0);
}

TEST_CASE("The night of the special effects tints the whole screen", "[render]") {
    TestScreen test(2, 2);
    TD3DSpecialEffect effect;
    effect.CreateFilter(0x60000060, 0, 0, 0, 2, 2, test.screen.Get3DDevice());
    test.back().Fill(0xFFFFFF);

    effect.SetState(TD3DSpecialEffect::HOUR_DAY);
    effect.RenderFilter(true);
    CHECK(test.back().GetPixel(1, 1) == 0xFFFFFF);

    effect.SetState(TD3DSpecialEffect::HOUR_NIGHT);
    effect.RenderFilter(true);
    CHECK(test.back().GetPixel(1, 1) == 0x9F9FC3);
}

// ------------------------------------------------------------------ real frames

namespace {

struct FrameStats {
    int lit = 0;     // pixels that are not black
    int magenta = 0; // colour keys left on the screen
};

FrameStats saveFrame(const std::string& name) {
    DDSurface& back = *DS->pDDSBack;
    FrameStats stats;
    for (int y = 0; y < back.PixHeight; ++y) {
        for (int x = 0; x < back.PixWidth; ++x) {
            const DWORD pixel = back.GetPixel(x, y);
            stats.lit += pixel != 0 ? 1 : 0;
            stats.magenta += zg::sameColor(pixel, kMagenta) ? 1 : 0;
        }
    }
    fs::create_directories(ZG_RENDER_DIR);
    zg::SoftwareSurface& pixels = *zg::surfaceOf(&back);
    SDL_Surface* picture =
        SDL_CreateSurfaceFrom(pixels.width(), pixels.height(), SDL_PIXELFORMAT_XRGB8888,
                              pixels.row(0), static_cast<int>(pixels.width() * sizeof(uint32_t)));
    REQUIRE(picture != nullptr);
    CHECK(SDL_SaveBMP(picture, (std::string(ZG_RENDER_DIR) + "/" + name + ".bmp").c_str()));
    SDL_DestroySurface(picture);
    return stats;
}

} // namespace

TEST_CASE("The game draws frames of New.niv", "[render][assets]") {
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
    InitPack_StartGame();
    LevelName = "New.niv";
    InitPack_StartLevel();
    bGameActive = true;
    FlipRefresh->RefreshFixed = FALSE; // no waiting between frames
    FRAME_RATE = FALSE;
    PERIODE_MODE = PERIODE_JOUR;

    const auto draw = [](int frames) {
        for (int i = 0; i < frames; ++i) {
            MainLoop();
        }
    };
    const int screen = SCREEN_WIDTH * SCREEN_HEIGHT;
    REQUIRE(screen > 0);

    draw(3);
    const FrameStats day = saveFrame("new_niv");
    CHECK(day.lit > screen / 2);
    CHECK(day.magenta == 0);

    // The smoke of the locomotive is the only Direct3D sprite of the game. A script starts it, so
    // the test plays it directly.
    CString smoke = "FUMEELOCO1";
    REQUIRE(IDAnimation->IsCle(smoke));
    std::vector<DWORD> before;
    const auto pixels = [] {
        const zg::SoftwareSurface& back = *zg::surfaceOf(DS->pDDSBack);
        return std::vector<DWORD>(back.row(0), back.row(0) + back.width() * back.height());
    };
    before = pixels();
    D3DS->Set3DRenderState(true, false, false);
    STGL->PlayAnim(IDAnimation->NumID(smoke), 6, 200, 100);
    CHECK(pixels() != before);
    CHECK(saveFrame("new_niv_smoke").magenta == 0);

    PERIODE_MODE = PERIODE_JOUR_NUIT;
    D3D_SE->SetState(TD3DSpecialEffect::HOUR_NIGHT);
    draw(1);
    CHECK(saveFrame("new_niv_night").magenta == 0);

    ClosePack_EndLevel();
    ClosePack_EndGame();
}
