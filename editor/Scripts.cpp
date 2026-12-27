// SPDX-License-Identifier: GPL-3.0-or-later
#include "Scripts.h"

#include "game_files.h"

#include <algorithm>
#include <array>

namespace zg::editor {
namespace {

constexpr std::array kScripts{
    Script{3, "Vase à l'ogre", "Se brise quand le héros le frappe ou l'utilise. Un ogre en sort.",
           "bocal1"},
    Script{kRenegadeVase, "Vase au renégat",
           "Se brise, et un nain renégat en sort. Frappé de nouveau, il se reconstruit.", "bocal1"},
    Script{kTrappedVase, "Vase piégé",
           "Se brise, un ogre en sort, et tous les « vases qui suivent » se brisent aussi.",
           "bocal1"},
    Script{kFollowingVase, "Vase qui suit",
           "Se brise en même temps que le vase piégé de la carte. Un ogre en sort.", "bocal1"},
    Script{4, "Robot de garde",
           "Donne des coups quand quelqu'un est dans sa zone. Frappé, il se casse.", "robot",
           NeedsZone::Yes},
    Script{16, "Robot qui riposte",
           "Rend les coups du héros. Il se casse une fois sur six environ.", "robot"},
    Script{17, "Robot invincible", "Rend les coups du héros, et le tue une fois sur trois environ.",
           "robot"},
    Script{1, "Locomotive qui fume", "Lâche de la fumée de temps en temps.", "loco"},
    Script{kOgreTrap, "Piège aux trois ogres",
           "Quand quelqu'un entre dans la zone, trois ogres arrivent du coin haut de la carte. Une "
           "seule fois.",
           "", NeedsZone::Yes},
    Script{7, "Met les nains au travail",
           "Les personnages « Nain » travaillent tant que le héros est dans la zone.", "",
           NeedsZone::Yes, 100},
    Script{11, "Cercle de renégats",
           "Quand le héros entre dans la zone, huit nains renégats surgissent autour du décor. Une "
           "seule fois.",
           "", NeedsZone::Yes, 103},
    Script{10003, "Bourrasques", "Le vent souffle par moments quand quelqu'un est dans la zone.",
           "", NeedsZone::Yes},
};

} // namespace

std::span<const Script> scripts() {
    return kScripts;
}

const Script* findScript(int id) {
    const auto found = std::ranges::find(kScripts, id, &Script::id);
    return found == kScripts.end() ? nullptr : &*found;
}

bool suits(const Script& script, std::string_view tile) {
    return *script.tile == '\0' || pakKey(script.tile) == pakKey(tile);
}

bool isZoneOfScript(int zoneId) {
    return zoneId != 0 && std::ranges::count(kScripts, zoneId, &Script::zoneId) > 0;
}

} // namespace zg::editor
