// SPDX-License-Identifier: GPL-3.0-or-later
//
// What to draw of a map, in the order of the game (TViewMap and TYBuffer in engine/MapLib.cpp).
// Coordinates are pixels of the map at its natural size: the top corner of square (0, 0) is at
// (0, 0), and x is negative on the left of it.
#pragma once

#include "MapDocument.h"
#include "TileCatalog.h"

#include <vector>

namespace zg::editor {

struct Point {
    double x = 0;
    double y = 0;
};

// Top corner of a square. Whole numbers are the corners, and the rest is inside of the squares.
Point toPixels(double u, double v);
Point toSquares(double x, double y);

// A picture or a part of it.
struct Sprite {
    const Tile* tile = nullptr;
    int object = -1;    // index in the objects of the map, if it is one
    int character = -1; // index in its characters, if it is one
    int x = 0;          // where its top left corner goes
    int y = 0;
    int left = 0; // the part of the picture
    int top = 0;
    int width = 0;
    int height = 0;
};

struct Scene {
    std::vector<Sprite> ground;
    std::vector<Sprite> scenery;
};

Scene buildScene(const MapDocument& document, const TileCatalog& catalog);

// The whole picture of a tile placed on a square.
Sprite spriteOf(const Tile& tile, int u, int v);

} // namespace zg::editor
