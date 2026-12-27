// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapChecks.h"

#include "Scripts.h"
#include "game_files.h"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

namespace zg::editor {
namespace {

// The squares where the hero can go from their start: about the same as the game, which also looks
// at the size of the walls.
std::set<std::pair<int, int>> reachable(const MapDocument& document) {
    std::set<std::pair<int, int>> reached;
    const auto hero = document.hero();
    if (!hero) {
        return reached;
    }
    const MapCharacter& start = document.map().characters[*hero];
    std::vector<std::pair<int, int>> left{{start.u, start.v}};
    reached.insert(left.front());
    while (!left.empty()) {
        const auto [u, v] = left.back();
        left.pop_back();
        for (int du = -1; du <= 1; ++du) {
            for (int dv = -1; dv <= 1; ++dv) {
                if (document.accessible(u + du, v + dv) &&
                    reached.insert({u + du, v + dv}).second) {
                    left.emplace_back(u + du, v + dv);
                }
            }
        }
    }
    return reached;
}

class Checker {
  public:
    Checker(const MapDocument& document, const TileCatalog& catalog)
        : document_(document), map_(document.map()), catalog_(catalog) {}

    std::vector<Problem> run() {
        checkCharacters();
        checkObjects();
        checkZones();
        std::ranges::stable_sort(problems_, std::ranges::greater{}, &Problem::serious);
        return std::move(problems_);
    }

  private:
    void add(bool serious, std::string text, std::optional<Layer> layer = {},
             std::size_t item = 0) {
        problems_.push_back({std::move(text), serious, layer, item});
    }

    int withScript(int script) const {
        return static_cast<int>(std::ranges::count(map_.objects, script, &MapObject::script));
    }

    void checkCharacters() {
        if (!document_.hero()) {
            add(false, "Le départ du héros n'est pas choisi : la partie commencera près du coin "
                       "haut de la carte.");
        }
        for (std::size_t i = 0; i < map_.characters.size(); ++i) {
            const MapCharacter& character = map_.characters[i];
            if (!document_.accessible(character.u, character.v)) {
                // The game then puts the hero and the ogres on the nearest free square.
                add(false,
                    catalog_.character(character.kind).name +
                        " : sa case est prise par un décor ou un sol où l'on ne marche pas.",
                    Layer::Characters, i);
            }
        }
    }

    void checkObjects() {
        std::set<int> ids;
        for (std::size_t i = 0; i < map_.objects.size(); ++i) {
            const MapObject& object = map_.objects[i];
            const Tile* tile = catalog_.find(object.tile);
            const std::string name = tile != nullptr ? tile->name : "Objet";
            if (tile == nullptr) {
                add(true, "Un décor inconnu, que le jeu n'affichera pas.", object.layer, i);
                continue;
            }
            if (!document_.inside(object.u, object.v)) {
                add(false, name + " est hors de la carte.", object.layer, i);
            }
            if (object.fixedId() && !ids.insert(object.id).second) {
                add(true,
                    name + " a le même identifiant qu'un autre objet (" +
                        std::to_string(object.id) + ") : son action ne marchera pas.",
                    object.layer, i);
            }
            if (const Script* script = findScript(object.script)) {
                checkScript(i, *script, *tile);
            }
        }
    }

    void checkScript(std::size_t index, const Script& script, const Tile& tile) {
        const MapObject& object = map_.objects[index];
        const std::string what = tile.name + ", « " + script.title + " » : ";
        if (!suits(script, tile.name)) {
            add(true, what + "cette action ne marche qu'avec le décor " + script.tile + ".",
                object.layer, index);
            return;
        }
        if (script.zone == NeedsZone::Yes) {
            const auto zones = document_.zonesOf(index);
            const auto right = [&](std::size_t zone) {
                return script.zoneId == 0 || map_.zones[zone].id == script.zoneId;
            };
            if (zones.empty()) {
                add(true, what + "il lui faut une zone.", object.layer, index);
            } else if (std::ranges::none_of(zones, right)) {
                add(true, what + "une seule zone par carte peut servir à cette action.",
                    object.layer, index);
            }
        }
        if (script.id == kFollowingVase && withScript(kTrappedVase) == 0) {
            add(true, what + "il n'y a pas de « vase piégé » sur la carte.", object.layer, index);
        }
        if ((script.id == kTrappedVase || script.id == kRenegadeVase) &&
            withScript(script.id) > 1) {
            add(false, what + "prévu pour un seul vase par carte.", object.layer, index);
        }
        if (script.id == kOgreTrap) {
            // World/DwarfTable.zfs creates them at (2, 2), (4, 2) and (6, 2), in world units.
            constexpr std::array<std::pair<int, int>, 3> kOgres{{{3, 3}, {6, 3}, {10, 3}}};
            for (const auto& [u, v] : kOgres) {
                if (!document_.accessible(u, v)) {
                    add(false,
                        what + "un ogre arrive sur la case " + std::to_string(u) + ", " +
                            std::to_string(v) + ", où l'on ne peut pas marcher.",
                        object.layer, index);
                }
            }
        }
    }

    void checkZones() {
        const auto reached = reachable(document_);
        std::set<int> ids;
        for (std::size_t i = 0; i < map_.zones.size(); ++i) {
            const GroundZone& zone = map_.zones[i];
            const std::string name = "Zone « " + cp1252ToUtf8(zone.name.str()) + " » : ";
            if (!ids.insert(zone.id).second) {
                add(true, name + "elle a le même identifiant qu'une autre zone.", Layer::Zones, i);
            }
            if (zone.objects.empty()) {
                add(false, name + "aucun décor n'y est relié, elle ne fait rien.", Layer::Zones, i);
            }
            for (const int id : zone.objects) {
                const auto object = document_.objectWithId(id);
                if (!object) {
                    add(true, name + "un décor relié n'existe plus.", Layer::Zones, i);
                } else if (map_.objects[*object].script == 0) {
                    add(false, name + "le décor relié n'a pas d'action.", Layer::Zones, i);
                }
            }
            bool walkable = false;
            bool near = false;
            for (int u = 0; u < map_.width; ++u) {
                for (int v = 0; v < map_.height; ++v) {
                    if (zone.contains(u + 0.5, v + 0.5) && document_.accessible(u, v)) {
                        walkable = true;
                        near = near || reached.contains({u, v});
                    }
                }
            }
            if (!walkable) {
                add(true, name + "on ne peut marcher sur aucune de ses cases.", Layer::Zones, i);
            } else if (!near && document_.hero()) {
                add(false, name + "le héros ne peut pas y aller depuis son départ.", Layer::Zones,
                    i);
            }
        }
    }

    const MapDocument& document_;
    const MapFile& map_;
    const TileCatalog& catalog_;
    std::vector<Problem> problems_;
};

} // namespace

std::vector<Problem> checkMap(const MapDocument& document, const TileCatalog& catalog) {
    return Checker(document, catalog).run();
}

} // namespace zg::editor
