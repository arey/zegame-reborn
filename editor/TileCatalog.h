// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every tile of the game, read from the archive: what the original editor kept in its universal
// library (.LiD).
#pragma once

#include "MapFile.h"

#include <cstdint>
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
        // The vertical slice of the picture drawn with this square, when the hero can be in front
        // of a part of the tile and behind another.
        bool slice = false;
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
    };

    int number = 0;
    std::string name; // of its .dec and .bmp files
    // Index in cTypeTileName: sNatur, sArchi, Inter, dNatur, Objet... -1 for a character, whose
    // number is its CharacterKind.
    int group = 0;
    std::vector<Square> squares;
    // Pixel of the picture on the top corner of the main diamond.
    int originX = 0;
    int originY = 0;
    bool whole = true; // drawn at once, not in slices
    // The picture, in ARGB8888. The shadows are half-transparent black.
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;

    Layer layer() const;
};

class TileCatalog {
  public:
    // False when an archive is missing or damaged: error says why.
    bool load(std::string& error);

    const std::vector<Tile>& tiles() const { return tiles_; } // by group, then by name
    // The hero and the others, in the order of CharacterKind: one square, and the picture they have
    // when the game starts.
    const std::vector<Tile>& characters() const { return characters_; }
    const Tile& character(CharacterKind kind) const {
        return characters_[static_cast<std::size_t>(kind)];
    }
    const Tile* find(int number) const;
    const Tile* find(std::string_view name) const; // whatever the case

  private:
    bool loadCharacters(std::string& error);

    std::vector<Tile> tiles_;
    std::vector<Tile> characters_;
};

} // namespace zg::editor
