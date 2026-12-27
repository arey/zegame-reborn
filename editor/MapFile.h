// SPDX-License-Identifier: GPL-3.0-or-later
//
// A map as it is in its .niv file, apart from the engine: nothing is lost between reading and
// writing, not even the objects placed outside of the map. Its characters are in another file.
#pragma once

#include "BinaryWriter.h"
#include "map_characters.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace zg::editor {

inline constexpr float kMapVersion = 2.5F; // the version the game reads and the editor writes
inline constexpr int kMaxMapSide = 500;
inline constexpr double kSquareSide = 0.60; // of a square, in the units of the world

// The characters are never in the .niv, and the zones are apart from its objects.
enum class Layer { Ground = 1, Scenery = 2, Characters = 3, Zones = 4 };

struct MapObject {
    int tile = 0; // number of the tile
    int u = 0;    // square of the main diamond of the tile
    int v = 0;
    int floor = 1; // the game only knows the main one
    Layer layer = Layer::Ground;
    // What the scripts know of the object (GameObject.h). The game numbers those without an ID.
    int id = 0;
    int type = 2;  // GAMEOBJECT_DECORS
    int style = 2; // GAMEOBJECT_ANY; 1 (GAMEOBJECT_FIXED) when the ID was chosen: see fixedId()
    std::vector<int> states;
    std::vector<int> memory;
    int script = 0;

    bool fixedId() const { return style == 1; }
    bool operator==(const MapObject&) const = default;
};

// An area of the ground that triggers scripts, in the units of the world (0.60 per square).
struct GroundZone {
    enum class Shape { Rectangle = 1, Circle = 2 };

    Shape shape = Shape::Rectangle;
    int id = 0;
    FixedText<64> name;
    std::vector<int> objects; // IDs of the objects told when someone walks in
    // Rectangle: x, y, width, height, the last two possibly negative. Circle: x, y, radius.
    std::array<double, 4> geometry{};

    // In squares. Same rules as the game (engine/MapZone.cpp).
    bool contains(double u, double v) const;
    double centreU() const;
    double centreV() const;

    bool operator==(const GroundZone&) const = default;
};

struct MapFile {
    FixedText<15> name;
    int number = 0;
    int width = 0;
    int height = 0;
    FixedText<15> library; // the .LiL file with the tiles to load, without its extension
    int floors = 1;
    std::vector<MapObject> objects; // the oldest first
    std::vector<GroundZone> zones;
    std::vector<MapCharacter> characters; // not in the .niv: see map_characters.h

    bool operator==(const MapFile&) const = default;
};

// False when the file is not a map the game can play: error says why, and map is unchanged.
bool readMap(const std::filesystem::path& path, MapFile& map, std::string& error);

// The content of the .niv file.
std::string encodeMap(const MapFile& map);

} // namespace zg::editor
