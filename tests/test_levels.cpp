// SPDX-License-Identifier: GPL-3.0-or-later
//
// Changing of map from the menu, without restarting the game.
#include "LevelChange.h"
#include "game_session.h"

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

using zg::test::Session;

namespace {

std::vector<std::uint32_t> picture() {
    const zg::SoftwareSurface& back = *zg::surfaceOf(DS->pDDSBack);
    std::vector<std::uint32_t> pixels;
    for (int y = 0; y < back.height(); ++y) {
        for (int x = 0; x < back.width(); ++x) {
            pixels.push_back(back.row(y)[x] & 0x00FFFFFF);
        }
    }
    return pixels;
}

} // namespace

TEST_CASE("A map chosen while playing looks and plays as after a start", "[levels][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* from : zg::kLevels) {
        for (const char* to : zg::kLevels) {
            CAPTURE(from, to);
            std::vector<std::uint32_t> expected;
            {
                Session fresh(to, 2, false);
                fresh.run(5);
                expected = picture();
            }
            Session session(from, 2, false);
            // Walk away from the start point, so that the camera has moved.
            session.press(SDL_SCANCODE_DOWN, 40);
            session.press(SDL_SCANCODE_RIGHT, 40);
            std::srand(2);
            zg::changeLevel(to);
            FlipRefresh->RefreshFixed = FALSE;
            session.run(5);
            CHECK((picture() == expected));
            CHECK(std::string(static_cast<const char*>(LevelName)) == to);
        }
    }
}

TEST_CASE("The maps can be changed again and again, with their characters", "[levels][assets]") {
    ZG_NEED_GAME_DATA();
    Session session(zg::kLevels[0], 6);
    for (int i = 1; i <= 9; ++i) {
        const char* level = zg::kLevels[i % zg::kLevels.size()];
        CAPTURE(i, level);
        zg::changeLevel(level);
        FlipRefresh->RefreshFixed = FALSE;
        session.press(SDL_SCANCODE_DOWN, 30, 10);
        session.press(SDL_SCANCODE_LCTRL, 20, 10);
        session.press(SDL_SCANCODE_SPACE, 3, 30);
        CHECK(bGameActive);
    }
}
