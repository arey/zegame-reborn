// SPDX-License-Identifier: GPL-3.0-or-later
//
// Long plays of the three levels. They check little by themselves: they are there to be run
// with AddressSanitizer and UndefinedBehaviorSanitizer (presets *-asan).
#include "game_session.h"

#include "MapZone.h"
#include "ScreenResize.h"
#include "WorldSimulation.h"

#include <array>
#include <random>

using zg::test::key;
using zg::test::Session;

namespace {

constexpr std::array kLevels{"New.niv", "Milia.niv", "big.niv"};

// Every key that changes the game, but Escape, which ends it.
constexpr std::array kKeys{
    SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN,   SDL_SCANCODE_LEFT,   SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_KP_1,   SDL_SCANCODE_KP_3,   SDL_SCANCODE_KP_7,   SDL_SCANCODE_KP_9,
    SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LCTRL,  SDL_SCANCODE_SPACE,  SDL_SCANCODE_Z,
    SDL_SCANCODE_LALT,   SDL_SCANCODE_1,      SDL_SCANCODE_2,      SDL_SCANCODE_3,
    SDL_SCANCODE_K,      SDL_SCANCODE_X,      SDL_SCANCODE_F4,     SDL_SCANCODE_F8,
    SDL_SCANCODE_F12,
};

// The first accessible tile, walking away from a point given in world units, as the zones are.
std::pair<int, int> freeTileNear(double x, double y) {
    TMap& walls = *MapNiveau->PrincEtage->LayerDecors;
    const int u0 = static_cast<int>(x / WorldModel.SQR_LENGTH);
    const int v0 = static_cast<int>(y / WorldModel.SQR_LENGTH);
    for (int radius = 0; radius < MapNiveau->NivWidth; ++radius) {
        for (int u = u0 - radius; u <= u0 + radius; ++u) {
            for (int v = v0 - radius; v <= v0 + radius; ++v) {
                if (u > 0 && v > 0 && u < MapNiveau->NivWidth - 1 &&
                    v < MapNiveau->NivHeight - 1 && walls.Carte[u][v].isAccessible()) {
                    return {u, v};
                }
            }
        }
    }
    FAIL("No free tile near the zone");
    return {};
}

} // namespace

TEST_CASE("A player pressing anything survives the three levels", "[gameplay][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : kLevels) {
        CAPTURE(level);
        Session session(level, 1);
        std::mt19937 random(2);
        for (int step = 0; step < 250; ++step) {
            // Directions are held longer and pressed more often than the rest.
            const auto first = kKeys[random() % 8];
            const auto second = kKeys[random() % kKeys.size()];
            key(first, true);
            key(second, true);
            session.run(2 + static_cast<int>(random() % 20));
            key(second, false);
            if (random() % 3 != 0) {
                key(first, false);
            }
            session.run(1);
        }
        CHECK(bGameActive);
    }
}

TEST_CASE("Every zone of the maps can be stepped on and searched", "[gameplay][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : kLevels) {
        CAPTURE(level);
        Session session(level, 3);
        session.run(5);
        std::vector<int> zones;
        for (const auto& [id, zone] : MapNiveau->pMapZoneList->GetMapZonesMap()) {
            zones.push_back(id);
        }
        for (const int id : zones) {
            MapZone* zone = MapNiveau->pMapZoneList->GetZone(id);
            CAPTURE(id);
            // A tile of the zone the hero can stand on: some zones start inside a wall.
            const auto [x, y] = freeTileNear(zone->GetOrigineX(), zone->GetOrigineY());
            Hero->SetPosition((x + 0.5) * WorldModel.SQR_LENGTH, (y + 0.5) * WorldModel.SQR_LENGTH);
            session.run(20);
            session.press(SDL_SCANCODE_SPACE, 3, 40);
            session.press(SDL_SCANCODE_LCTRL, 20, 10);
            for (const auto arrow : {SDL_SCANCODE_UP, SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN,
                                     SDL_SCANCODE_LEFT}) {
                session.press(arrow, 10);
            }
        }
        CHECK(bGameActive);
    }
}

TEST_CASE("The demo plays on its own, day and night", "[gameplay][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : kLevels) {
        CAPTURE(level);
        Session session(level, 4, true, true);
        session.run(600);
        PERIODE_MODE = PERIODE_JOUR_NUIT;
        for (const auto hour : {TD3DSpecialEffect::HOUR_NIGHT, TD3DSpecialEffect::HOUR_FOG,
                                TD3DSpecialEffect::HOUR_DAY}) {
            D3D_SE->SetState(hour);
            session.run(150);
        }
        CHECK(bGameActive);
    }
}

TEST_CASE("The picture changes size while the game runs", "[gameplay][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : kLevels) {
        CAPTURE(level);
        Session session(level, 5);
        key(SDL_SCANCODE_DOWN, true);
        key(SDL_SCANCODE_RIGHT, true);
        for (const auto& [width, height] :
             {std::pair{854, 480}, {960, 540}, {1296, 540}, {720, 540}, {640, 480}}) {
            zg::resizeScreen(width, height);
            session.run(40);
        }
        CHECK(SCREEN_WIDTH == 640);
    }
}
