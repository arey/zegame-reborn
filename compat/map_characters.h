// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the hero starts and who else lives on a map. The original wrote it in its code and in a
// script, for its own maps: a .niv file says nothing about it. The maps of the player have it in a
// text file next to them, MaCarte.ini for MaCarte.niv, written by the editor:
//
//   [Personnages]
//   Heros=12,30
//   Ogre=5,6
//
// The numbers are a square of the map.
#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace zg {

enum class CharacterKind { Hero, Ogre, Monk, Dwarf, Woodcutter, Renegade };

inline constexpr std::array kCharacterKinds{CharacterKind::Hero,       CharacterKind::Ogre,
                                            CharacterKind::Monk,       CharacterKind::Dwarf,
                                            CharacterKind::Woodcutter, CharacterKind::Renegade};

struct MapCharacter {
    CharacterKind kind = CharacterKind::Hero;
    int u = 0;
    int v = 0;

    bool operator==(const MapCharacter&) const = default;
};

// The text of the file. What is not understood is ignored, as well as a second hero.
std::vector<MapCharacter> decodeCharacters(std::string_view text);
std::string encodeCharacters(const std::vector<MapCharacter>& characters);

// Those of the file next to a .niv. None when there is no such file.
std::vector<MapCharacter> readCharacters(const std::filesystem::path& map);

// Those that the game puts on its own maps, whatever their size.
std::vector<MapCharacter> gameCharacters(std::string_view level);

// "New.niv", "Milia.niv" and "big.niv", whatever the case.
bool isGameMap(std::string_view level);

// For the start of a level. False on the maps of the game: the original code does everything.
bool levelHasOwnCharacters();
// Puts the hero on their square, and creates the others when asked for. The map must be loaded.
void placeCharacters(bool others);

} // namespace zg
