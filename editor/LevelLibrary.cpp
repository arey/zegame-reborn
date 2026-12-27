// SPDX-License-Identifier: GPL-3.0-or-later
#include "LevelLibrary.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "game_files.h"

#include <algorithm>
#include <fstream>

namespace zg::editor {

static_assert(cNbTypeTiles == std::tuple_size_v<decltype(LevelLibrary::groups)>);

bool LevelLibrary::contains(const Tile& tile) const {
    // Not only in its own group: solnutile2dal is in two of them.
    for (int i = 0; i < cNbTypeTiles; ++i) {
        const bool sameLayer = (i < cIndexDecors) == (tile.group < cIndexDecors);
        if (sameLayer && std::ranges::any_of(groups[static_cast<std::size_t>(i)],
                                             [&](const FixedText<15>& entry) {
                                                 return pakKey(entry.str()) == pakKey(tile.name);
                                             })) {
            return true;
        }
    }
    return false;
}

void LevelLibrary::add(const Tile& tile) {
    if (!contains(tile)) {
        groups[static_cast<std::size_t>(tile.group)].emplace_back().set(tile.name);
    }
}

bool readLibrary(const std::filesystem::path& path, LevelLibrary& library) {
    std::ifstream file(path, std::ios::binary);
    LevelLibrary read;
    int groups = 0;
    int total = 0;
    if (!file || !readBytes(file, read.name.bytes.data(), read.name.bytes.size()) ||
        !readLE(file, groups) || !readLE(file, total) || groups != cNbTypeTiles) {
        return false;
    }
    for (auto& group : read.groups) {
        int count = 0;
        int layer = 0;
        if (!readLE(file, count) || !readLE(file, layer) || count < 0 || count > 10'000) {
            return false;
        }
        for (; count > 0; --count) {
            if (!readBytes(file, group.emplace_back().bytes.data(), 15)) {
                return false;
            }
        }
    }
    library = std::move(read);
    return true;
}

std::string encodeLibrary(const LevelLibrary& library) {
    std::size_t total = 0;
    for (const auto& group : library.groups) {
        total += group.size();
    }
    BinaryWriter writer;
    writer.text(library.name);
    writer.value(cNbTypeTiles);
    writer.value(static_cast<int>(total));
    for (int i = 0; i < cNbTypeTiles; ++i) {
        const auto& group = library.groups[static_cast<std::size_t>(i)];
        writer.value(static_cast<int>(group.size()));
        writer.value(i < cIndexDecors ? Lib_SOLS : Lib_DECORS);
        for (const FixedText<15>& name : group) {
            writer.text(name);
        }
    }
    return writer.data();
}

std::set<int> usedTiles(const MapFile& map) {
    std::set<int> tiles;
    for (const MapObject& object : map.objects) {
        tiles.insert(object.tile);
    }
    return tiles;
}

} // namespace zg::editor
