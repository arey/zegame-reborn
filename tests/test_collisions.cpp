// SPDX-License-Identifier: GPL-3.0-or-later
//
// The hero slides round the small scenery that collides as a circle: stones and mushrooms.
#include "game_session.h"

#include <algorithm>
#include <cmath>

using zg::test::key;
using zg::test::Session;

namespace {

// The eight directions of the screen, as peDirection numbers them: west, then anticlockwise.
constexpr int kStepX[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
constexpr int kStepY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

struct Walk {
    bool passed;     // the hero went past the stone
    double sideways; // pixels away from the straight line, positive on the right of the hero
    double closest;  // distance from the feet to the centre of the stone
};

// Walks towards the stone of New.niv that stands alone, `side` pixels off its centre.
Walk walkTowardsStone(int direction, int side) {
    Session session("New.niv", 2, false);
    const DecorsObjet& stone = *MapNiveau->PrincEtage->LayerDecors->Carte[69][79].ptrObjet;
    const TileDecors& tile = *stone.DecTileObj;
    REQUIRE(tile.CircleCollision);
    const double x = (stone.PosU - stone.PosV) * ISO_WIDTH_HALF + tile.CircleCenterX -
                     tile.DecorsCornerX - tile.TrapPrincX;
    const double y = (stone.PosU + stone.PosV) * ISO_HEIGHT_HALF + tile.CircleCenterY -
                     tile.DecorsCornerY - tile.TrapPrincY;

    // A diagonal of the keyboard follows the side of a tile.
    const bool diagonal = kStepX[direction] != 0 && kStepY[direction] != 0;
    double dx = kStepX[direction] * (diagonal ? ISO_WIDTH_HALF : 1);
    double dy = kStepY[direction] * (diagonal ? ISO_HEIGHT_HALF : 1);
    const double length = std::hypot(dx, dy);
    dx /= length;
    dy /= length;

    const double startX = x - dx * 45 - dy * side;
    const double startY = y - dy * 45 + dx * side;
    const double u = (startX / ISO_WIDTH_HALF + startY / ISO_HEIGHT_HALF) / 2;
    const double v = (startY / ISO_HEIGHT_HALF - startX / ISO_WIDTH_HALF) / 2;
    Hero->SetPosition(u * WorldModel.SQR_LENGTH, v * WorldModel.SQR_LENGTH);
    Hero->peDirection = direction;
    session.run(1);

    if (dx != 0) {
        key(dx > 0 ? SDL_SCANCODE_RIGHT : SDL_SCANCODE_LEFT, true);
    }
    if (dy != 0) {
        key(dy > 0 ? SDL_SCANCODE_DOWN : SDL_SCANCODE_UP, true);
    }
    double closest = 1000;
    for (int i = 0; i < 40; ++i) {
        session.run(1);
        closest = std::min(closest, std::hypot(Hero->peX - x, Hero->peY - y));
    }
    const double ahead = (Hero->peX - x) * dx + (Hero->peY - y) * dy;
    const double sideways = (Hero->peY - startY) * dx - (Hero->peX - startX) * dy;
    return {ahead > 30, sideways, closest};
}

} // namespace

TEST_CASE("The hero slides round a stone on both sides", "[collisions][assets]") {
    ZG_NEED_GAME_DATA();
    for (int direction = 0; direction < 8; ++direction) {
        CAPTURE(direction);
        bool left = false, right = false, stopped = false;
        for (int side = -20; side <= 20; side += 4) {
            CAPTURE(side);
            const Walk walk = walkTowardsStone(direction, side);
            if (!walk.passed) {
                stopped = true; // straight at the stone
                continue;
            }
            CHECK(walk.closest > 8); // never across the stone
            left = left || walk.sideways < -5;
            right = right || walk.sideways > 5;
        }
        CHECK(left);
        CHECK(right);
        CHECK(stopped);
    }
}
