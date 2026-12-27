// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every tile of the game, read from the archive: what the original editor kept in its universal
// library (.LiD).
#pragma once

#include "MapFile.h"

#include <string>
#include <string_view>
#include <vector>

namespace zg::editor {

struct Tile {
    // A diamond of the ground covered by the tile. The first one is the main one, at (0, 0).
    struct Square {
        int u = 0;
        int v = 0;
        bool accessible = true;
    };

    int number = 0;
    std::string name; // of its .dec and .bmp files
    int group = 0;    // index in cTypeTileName: sNatur, sArchi, Inter, dNatur, Objet...
    std::vector<Square> squares;

    Layer layer() const;
};

class TileCatalog {
  public:
    // False when the archive is missing or damaged: error says why.
    bool load(std::string& error);

    const std::vector<Tile>& tiles() const { return tiles_; } // by group, then by name
    const Tile* find(int number) const;
    const Tile* find(std::string_view name) const; // whatever the case

  private:
    std::vector<Tile> tiles_;
};

} // namespace zg::editor
