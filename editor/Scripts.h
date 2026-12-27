// SPDX-License-Identifier: GPL-3.0-or-later
//
// The scripts of the game (GameScripts.id in PakWorld.zgp) that a piece of scenery can have, and
// what each one needs to work.
#pragma once

#include <span>
#include <string_view>

namespace zg::editor {

enum class NeedsZone { No, Yes };

struct Script {
    int id;
    const char* title;
    const char* help;
    const char* tile; // the only one that has its animations; empty when any will do
    NeedsZone zone = NeedsZone::No;
    int zoneId = 0; // the script only looks at the zone that has this ID (GameZones.id)
};

std::span<const Script> scripts();
const Script* findScript(int id); // nullptr when the editor does not know what it does

bool suits(const Script& script, std::string_view tile);
// True for the zones that a script names.
bool isZoneOfScript(int zoneId);

// The ones the checks speak of.
inline constexpr int kRenegadeVase = 5;
inline constexpr int kOgreTrap = 6;
inline constexpr int kTrappedVase = 10;
inline constexpr int kFollowingVase = 15;

} // namespace zg::editor
