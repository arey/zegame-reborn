// SPDX-License-Identifier: GPL-3.0-or-later
#include "TileCatalog.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "ImDecors2.h"
#include "PakFile.h"
#include "game_files.h"

#include <algorithm>
#include <sstream>
#include <tuple>

namespace zg::editor {
namespace {

constexpr std::string_view kSuffix = ".dec";

// "Tiles/Sols/sNatur/herb1.dec": index of sNatur, or -1 when the file is not a tile of the maps.
int groupOf(const std::string& key) {
    for (int group = 0; group < cNbTypeTiles; ++group) {
        const std::string kind = group < cIndexDecors ? "Sols/" : "Decors/";
        if (key.starts_with(pakKey("Tiles/" + kind + cTypeTileName[group] + "/"))) {
            return group;
        }
    }
    return -1;
}

// The start of a .dec file: see LoadTileDecors in engine/ImDecors2.cpp.
bool readTile(const std::vector<char>& data, Tile& tile) {
    std::istringstream file(std::string(data.begin(), data.end()));
    float version = 0;
    char name[MaxChar];
    int count = 0;
    bool ok = readLE(file, version) && readLE(file, tile.number) && readText(file, name);
    skipBytes(file, 4 + 4 + 4 + 1); // width, height, transparent colour and its index
    ok = ok && readLE(file, count) && count >= 1 && count <= 10'000;
    skipBytes(file, 4 + 4); // pixel of the main diamond
    for (int i = 0; ok && i < count; ++i) {
        Tile::Square square;
        int accessible = 0;
        ok = readLE(file, square.u) && readLE(file, square.v);
        skipBytes(file, 4 + 1 + 3); // height, kind of ground, alignment
        ok = ok && readLE(file, accessible);
        skipBytes(file, 1 + 2 + 1 + 4 * 4 + 8 * 4); // collision, slice to draw, reserved
        square.accessible = accessible != 0;
        if (i == 0) { // the game does not look at its offset
            square.u = square.v = 0;
        }
        tile.squares.push_back(square);
    }
    return ok && file.good();
}

} // namespace

Layer Tile::layer() const {
    return group < cIndexDecors ? Layer::Ground : Layer::Scenery;
}

bool TileCatalog::load(std::string& error) {
    char archive[] = "PakTiles.zgp";
    TPakFile pak;
    if (findDataFile(archive).empty() || !pak.OpenPakFile(archive)) {
        error = "L'archive des décors (PakTiles.zgp) est introuvable ou illisible.";
        return false;
    }
    std::vector<Tile> tiles;
    std::vector<char> data;
    for (const sZgfFile& file : pak.GetZgfFiles()) {
        const std::string key = pakKey(file.sZgfName);
        const int group = groupOf(key);
        if (group < 0 || !key.ends_with(kSuffix)) {
            continue;
        }
        const std::string path = normalizePath(file.sZgfName);
        Tile tile;
        tile.group = group;
        tile.name = path.substr(path.rfind('/') + 1);
        tile.name.resize(tile.name.size() - kSuffix.size());
        // A draft of facadeest, with the same number. No map library lists it.
        if (pakKey(tile.name) == "facadebug") {
            continue;
        }
        if (!pak.ReadZgfFile(file, data) || !readTile(data, tile)) {
            error = "Le décor " + tile.name + " est illisible.";
            return false;
        }
        tiles.push_back(std::move(tile));
    }
    std::ranges::sort(tiles, [](const Tile& a, const Tile& b) {
        return std::tuple(a.group, pakKey(a.name)) < std::tuple(b.group, pakKey(b.name));
    });
    // solnutile2dal is in sNatur and in sArchi: a map only knows its number, and the game takes
    // the first one.
    tiles_.clear();
    for (Tile& tile : tiles) {
        if (find(tile.number) == nullptr) {
            tiles_.push_back(std::move(tile));
        }
    }
    return true;
}

const Tile* TileCatalog::find(int number) const {
    const auto found = std::ranges::find(tiles_, number, &Tile::number);
    return found == tiles_.end() ? nullptr : &*found;
}

const Tile* TileCatalog::find(std::string_view name) const {
    const std::string key = pakKey(name);
    const auto found =
        std::ranges::find_if(tiles_, [&](const Tile& tile) { return pakKey(tile.name) == key; });
    return found == tiles_.end() ? nullptr : &*found;
}

} // namespace zg::editor
