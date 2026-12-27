// SPDX-License-Identifier: GPL-3.0-or-later
#include "map_characters.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "GameObjectList.h"
#include "LevelChange.h"
#include "MapLib.h"
#include "PNJLib.h"
#include "PersoLib.h"
#include "WorldSimulation.h"
#include "game_files.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

namespace zg {
namespace {

struct Kind {
    CharacterKind kind;
    const char* key; // in the file
    int model;       // see IDPersosPatron.id
    int script;      // see GameScripts.id
};

constexpr std::array kKinds{
    Kind{CharacterKind::Hero, "Heros", 0, 0},
    Kind{CharacterKind::Ogre, "Ogre", 1, 14}, // OgreKiSeBallade
    Kind{CharacterKind::Monk, "Moine", 3, 0},
    Kind{CharacterKind::Dwarf, "Nain", 4, 8},           // DwarfUnWorker
    Kind{CharacterKind::Woodcutter, "Bucheron", 4, 13}, // DwarfWoodman
    Kind{CharacterKind::Renegade, "Renegat", 2, 0},
};

constexpr double kSquare = 0.60; // WorldModel.SQR_LENGTH, which is only set by the game
constexpr std::pair<double, double> kDefaultStart{5, 4.5}; // of the original, in world units

std::string_view trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    return first == std::string_view::npos
               ? std::string_view{}
               : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::optional<int> number(std::string_view text) {
    text = trimmed(text);
    int value = 0;
    const char* end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    return error == std::errc() && stop == end && !text.empty() ? std::optional(value)
                                                                : std::nullopt;
}

MapCharacter atPosition(CharacterKind kind, double x, double y) {
    return {kind, static_cast<int>(std::floor(x / kSquare)),
            static_cast<int>(std::floor(y / kSquare))};
}

bool insideMap(int u, int v) {
    return u >= 0 && v >= 0 && u < MapNiveau->NivWidth && v < MapNiveau->NivHeight;
}

// Someone who walks would be stuck in a wall: the nearest free square, if any.
void freeSquare(int& u, int& v) {
    TMap& walls = *MapNiveau->PrincEtage->LayerDecors;
    const int wantedU = u;
    const int wantedV = v;
    double nearest = -1;
    for (int i = 0; i < MapNiveau->NivWidth; ++i) {
        for (int j = 0; j < MapNiveau->NivHeight; ++j) {
            const double distance = std::hypot(i - wantedU, j - wantedV);
            if ((nearest < 0 || distance < nearest) && walls.Carte[i][j].isAccessible()) {
                nearest = distance;
                u = i;
                v = j;
            }
        }
    }
}

void setSquare(Personnage& character, int u, int v) {
    character.SetPosition((u + 0.5) * WorldModel.SQR_LENGTH, (v + 0.5) * WorldModel.SQR_LENGTH);
}

} // namespace

std::vector<MapCharacter> decodeCharacters(std::string_view text) {
    std::vector<MapCharacter> characters;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const std::size_t equals = line.find('=');
        const std::size_t comma = line.find(',');
        if (equals == std::string_view::npos || comma == std::string_view::npos || comma < equals) {
            continue;
        }
        const std::string key = pakKey(trimmed(line.substr(0, equals)));
        const auto kind = std::ranges::find_if(
            kKinds, [&](const Kind& known) { return pakKey(known.key) == key; });
        const auto u = number(line.substr(equals + 1, comma - equals - 1));
        const auto v = number(line.substr(comma + 1));
        if (kind == kKinds.end() || !u || !v ||
            (kind->kind == CharacterKind::Hero &&
             std::ranges::count(characters, CharacterKind::Hero, &MapCharacter::kind) > 0)) {
            continue;
        }
        characters.push_back({kind->kind, *u, *v});
    }
    return characters;
}

std::string encodeCharacters(const std::vector<MapCharacter>& characters) {
    std::string text = "; Départ du héros et personnages de la carte : case u,v\n[Personnages]\n";
    for (const MapCharacter& character : characters) {
        text += std::string(std::ranges::find(kKinds, character.kind, &Kind::kind)->key) + "=" +
                std::to_string(character.u) + "," + std::to_string(character.v) + "\n";
    }
    return text;
}

std::vector<MapCharacter> readCharacters(const std::filesystem::path& map) {
    const std::u8string name = map.stem().u8string();
    const std::filesystem::path path =
        findFileIn(map.parent_path(), std::string(name.begin(), name.end()) + ".ini");
    if (path.empty()) {
        return {};
    }
    std::ifstream file(path, std::ios::binary);
    return decodeCharacters(std::string(std::istreambuf_iterator<char>(file), {}));
}

// See InitPack_StartLevel() in engine/ZeGameMain.cpp and World/NewLevelScenario.zfs.
std::vector<MapCharacter> gameCharacters(std::string_view level) {
    const bool isNew = pakKey(level) == "new.niv";
    return {isNew ? atPosition(CharacterKind::Hero, 32, 36)
                  : atPosition(CharacterKind::Hero, kDefaultStart.first, kDefaultStart.second),
            atPosition(CharacterKind::Ogre, 6, 7),
            atPosition(CharacterKind::Ogre, 16, 5),
            atPosition(CharacterKind::Dwarf, 24.54, 37.77),
            atPosition(CharacterKind::Monk, 41.6, 39),
            atPosition(CharacterKind::Woodcutter, 28.5, 33.55)};
}

bool isGameMap(std::string_view level) {
    return std::ranges::any_of(kLevels,
                               [&](const char* known) { return pakKey(known) == pakKey(level); });
}

bool levelHasOwnCharacters() {
    return !isGameMap(static_cast<const char*>(LevelName));
}

void placeCharacters(bool others) {
    const std::string level = static_cast<const char*>(LevelName);
    MapCharacter hero = atPosition(CharacterKind::Hero, kDefaultStart.first, kDefaultStart.second);
    for (MapCharacter character : readCharacters(findDataFile("Levels/" + level))) {
        if (!insideMap(character.u, character.v)) {
            continue;
        }
        if (character.kind == CharacterKind::Hero) {
            hero = character;
            continue;
        }
        if (!others) {
            continue;
        }
        const Kind& kind = *std::ranges::find(kKinds, character.kind, &Kind::kind);
        if (character.kind == CharacterKind::Ogre) {
            freeSquare(character.u, character.v);
        }
        auto* created = new PersoPNJ(kind.model); // the list of the objects deletes it
        setSquare(*created, character.u, character.v);
        if (kind.script != 0) {
            created->SetScriptID(kind.script);
        }
        LGP.AddPerso(created);
        GOList->AddGameObject(created);
    }
    hero.u = std::clamp(hero.u, 0, MapNiveau->NivWidth - 1);
    hero.v = std::clamp(hero.v, 0, MapNiveau->NivHeight - 1);
    freeSquare(hero.u, hero.v);
    setSquare(*Hero, hero.u, hero.v);
}

} // namespace zg
