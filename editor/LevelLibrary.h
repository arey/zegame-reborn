// SPDX-License-Identifier: GPL-3.0-or-later
//
// The .LiL file of a map: the tiles the game loads with it. The author of a map had to fill it by
// hand in the original editor; here it follows from the objects of the map.
#pragma once

#include "MapFile.h"
#include "TileCatalog.h"

#include <array>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace zg::editor {

struct LevelLibrary {
    FixedText<15> name;
    std::array<std::vector<FixedText<15>>, 7> groups; // in the order of cTypeTileName

    bool contains(const Tile& tile) const;
    void add(const Tile& tile); // nothing when it is already there
};

bool readLibrary(const std::filesystem::path& path, LevelLibrary& library);
std::string encodeLibrary(const LevelLibrary& library);

// Numbers of the tiles the map uses.
std::set<int> usedTiles(const MapFile& map);

} // namespace zg::editor
