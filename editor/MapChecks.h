// SPDX-License-Identifier: GPL-3.0-or-later
//
// What would not work in the game, or not as expected, told before playing.
#pragma once

#include "MapDocument.h"
#include "TileCatalog.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace zg::editor {

struct Problem {
    std::string text;
    bool serious = false; // something will not work; otherwise it may be on purpose
    // Where to look, if somewhere: the index among the objects, the characters or the zones.
    std::optional<Layer> layer;
    std::size_t item = 0;
};

// The serious ones first.
std::vector<Problem> checkMap(const MapDocument& document, const TileCatalog& catalog);

} // namespace zg::editor
