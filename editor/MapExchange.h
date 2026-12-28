// SPDX-License-Identifier: GPL-3.0-or-later
//
// Maps that come from another player, or leave for them.
#pragma once

#include "MapDocument.h"
#include "TileCatalog.h"

#include <filesystem>
#include <string>
#include <vector>

namespace zg::editor {

struct ImportedMaps {
    std::vector<std::string> names;   // as they are now called
    std::vector<std::string> refused; // the files that are not maps, and why
};

// Copies the maps of a folder among those of the player. None is replaced: a map whose name is
// taken, or that the game would not accept, gets another one.
ImportedMaps importMaps(const TileCatalog& catalog, const std::filesystem::path& from,
                        const std::filesystem::path& to);

// Writes the three files of the map, as it is now, in a folder that is emptied first.
bool exportMap(const MapDocument& document, const std::string& name,
               const std::filesystem::path& folder, std::string& error);

} // namespace zg::editor
