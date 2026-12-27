// SPDX-License-Identifier: GPL-3.0-or-later
//
// The core of the map editor: files, tiles, changes and undo.
#include "game_session.h"

#include "LevelLibrary.h"
#include "MapDocument.h"
#include "TileCatalog.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace zg::editor;

namespace {

const fs::path kLevels = fs::path(ZG_ASSETS_DIR) / "Levels";

std::string content(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

// An empty folder, removed at the end. The tests may run side by side: each has its own.
struct Folder {
    fs::path path;

    explicit Folder(const char* name)
        : path(fs::path(ZG_RENDER_DIR).parent_path() / "editor" / name) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~Folder() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;
};

const TileCatalog& gameTiles() {
    static const TileCatalog catalog = [] {
        zg::setDataFolder(ZG_ASSETS_DIR);
        TileCatalog tiles;
        std::string error;
        const bool loaded = tiles.load(error);
        INFO(error);
        REQUIRE(loaded);
        return tiles;
    }();
    return catalog;
}

const Tile& tile(std::string_view name) {
    const Tile* found = gameTiles().find(name);
    REQUIRE(found != nullptr);
    return *found;
}

// A piece of scenery covering several squares.
const Tile& wideTile() {
    const auto& tiles = gameTiles().tiles();
    const auto found = std::ranges::find_if(tiles, [](const Tile& tile) {
        return tile.layer() == Layer::Scenery && tile.squares.size() > 1;
    });
    REQUIRE(found != tiles.end());
    return *found;
}

} // namespace

TEST_CASE("The maps of the game are written back as they were read", "[editor]") {
    ZG_NEED_GAME_DATA();
    for (const char* name : {"new.niv", "Milia.niv", "big.niv"}) {
        INFO(name);
        MapFile map;
        std::string error;
        REQUIRE(readMap(kLevels / name, map, error));
        const std::string original = content(kLevels / name);
        const std::string written = encodeMap(map);
        if (std::string_view(name) != "big.niv") {
            CHECK(written == original);
            continue;
        }
        // In version 2.2, before the zones: only their count is added.
        CHECK(written.size() == original.size() + 4);
        CHECK(written.substr(4, original.size() - 4) == original.substr(4));
        CHECK(written.ends_with(std::string(4, '\0')));
    }
}

TEST_CASE("The tile lists of the game are written back as they were read", "[editor]") {
    ZG_NEED_GAME_DATA();
    for (const char* name : {"new.LiL", "Milia.LiL", "big.LiL"}) {
        INFO(name);
        LevelLibrary library;
        REQUIRE(readLibrary(kLevels / name, library));
        // The original editor miscounted the total, which the game does not use: 102 for 94.
        std::string original = content(kLevels / name);
        std::string written = encodeLibrary(library);
        original.replace(19, 4, 4, '\0');
        written.replace(19, 4, 4, '\0');
        CHECK((written == original));
        for (const auto& group : library.groups) {
            for (const auto& entry : group) {
                INFO(entry.str());
                CHECK(gameTiles().find(entry.str()) != nullptr);
            }
        }
    }
}

TEST_CASE("Damaged maps are refused", "[editor]") {
    Folder folder("damaged");
    const fs::path file = folder.path / "test.niv";
    MapFile map;
    map.name.set("test");
    map.width = map.height = 10;
    map.objects.resize(3);
    map.objects[1].states = {1, 2, 3};
    map.zones.resize(1);
    map.zones[0].geometry = {1, 2, -3, 4};
    const std::string data = encodeMap(map);

    MapFile read;
    std::string error;
    REQUIRE(writeFile(file, data));
    REQUIRE(readMap(file, read, error));
    CHECK(read == map);

    for (std::size_t size = 0; size < data.size(); ++size) {
        REQUIRE(writeFile(file, data.substr(0, size)));
        REQUIRE_FALSE(readMap(file, read, error));
        REQUIRE_FALSE(error.empty());
    }
    CHECK(read == map); // unchanged by the failures

    map.width = 100'000;
    REQUIRE(writeFile(file, encodeMap(map)));
    CHECK_FALSE(readMap(file, read, error));
    CHECK_FALSE(readMap(folder.path / "missing.niv", read, error));
}

TEST_CASE("The catalog describes the tiles as the game does", "[editor]") {
    ZG_NEED_GAME_DATA();
    CHECK(gameTiles().tiles().size() > 90);
    zg::test::Session session("New.niv", 1, false);
    int compared = 0;
    for (int group = 0; group < cNbTypeTiles; ++group) {
        for (TileDecors* loaded = DULib->TileMiniLibList[group]; loaded != nullptr;
             loaded = loaded->Suiv) {
            INFO(loaded->Nom);
            const Tile* known = gameTiles().find(loaded->DecorsNum);
            REQUIRE(known != nullptr);
            REQUIRE(known->squares.size() == static_cast<std::size_t>(loaded->NbTrapeze));
            for (std::size_t i = 0; i < known->squares.size(); ++i) {
                const auto& square = known->squares[i];
                const auto& expected = loaded->TrapezTab[i];
                CHECK((i == 0 || (square.u == expected.TrapU && square.v == expected.TrapV)));
                CHECK(square.accessible == (expected.Accessible != 0));
            }
            ++compared;
        }
    }
    CHECK(compared > 90);
}

TEST_CASE("Each square belongs to the same object as in the game", "[editor]") {
    ZG_NEED_GAME_DATA();
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.open(kLevels / "new.niv", error));
    zg::test::Session session("New.niv", 1, false);
    int different = 0;
    int covered = 0;
    for (const Layer layer : {Layer::Ground, Layer::Scenery}) {
        TMap& squares = layer == Layer::Ground ? *MapNiveau->PrincEtage->LayerSols
                                               : *MapNiveau->PrincEtage->LayerDecors;
        for (int u = 0; u < document.map().width; ++u) {
            for (int v = 0; v < document.map().height; ++v) {
                const DecorsObjet* expected = squares.Carte[u][v].ptrObjet;
                const auto found = document.objectAt(layer, u, v);
                if (!found || expected == nullptr) {
                    different += found.has_value() != (expected != nullptr) ? 1 : 0;
                    continue;
                }
                const MapObject& object = document.map().objects[*found];
                ++covered;
                different += object.tile != expected->DecTileObj->DecorsNum ||
                                     object.u != expected->PosU || object.v != expected->PosV
                                 ? 1
                                 : 0;
            }
        }
    }
    CHECK(different == 0);
    CHECK(covered > 1000);
}

TEST_CASE("Objects follow the placement rules of the original editor", "[editor]") {
    ZG_NEED_GAME_DATA();
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.create("test", 20, 20, error));
    const Tile& wide = wideTile();
    const Tile& ground = tile("solherblo");

    REQUIRE(document.place(wide, 10, 10));
    CHECK(document.placement(wide, 10, 10) == Placement::Occupied);
    CHECK_FALSE(document.place(wide, 10, 10, true));
    for (const Tile::Square& square : wide.squares) {
        CHECK(document.objectAt(Layer::Scenery, 10 + square.u, 10 + square.v) == 0);
    }
    // Next to it, one object covers a part of the other: only when asked for.
    const int u = 10 + wide.squares[1].u;
    const int v = 10 + wide.squares[1].v;
    CHECK(document.placement(wide, u, v) == Placement::Overlaps);
    CHECK_FALSE(document.place(wide, u, v));
    CHECK(document.place(wide, u, v, true));
    // Ground and scenery do not get in the way of each other.
    CHECK(document.placement(ground, 10, 10) == Placement::Free);
    // On one of the edges, a part of the object sticks out.
    CHECK((document.placement(wide, 0, 0) == Placement::Outside ||
           document.placement(wide, 19, 19) == Placement::Outside));
    CHECK(document.placement(ground, 20, 0) == Placement::Outside);
    CHECK(document.placement(ground, 0, -1) == Placement::Outside);
    CHECK_FALSE(document.objectAt(Layer::Ground, 20, 0).has_value());

    // What the removed object covered goes back to the one below.
    document.remove(1);
    CHECK(document.objectAt(Layer::Scenery, u, v) == 0);
    document.remove(0);
    CHECK_FALSE(document.objectAt(Layer::Scenery, 10, 10).has_value());
    document.remove(0); // nothing left
    CHECK(document.map().objects.empty());
}

TEST_CASE("Every change can be undone and done again", "[editor]") {
    ZG_NEED_GAME_DATA();
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.open(kLevels / "new.niv", error));
    const MapFile before = document.map();
    CHECK_FALSE(document.modified());
    CHECK_FALSE(document.canUndo());

    document.remove(100);
    const MapFile removed = document.map();
    // A stroke of the brush is undone at once.
    const Tile& ground = tile("solherblo");
    document.beginStroke();
    int placed = 0;
    for (int u = 0; u < before.width; ++u) {
        placed += document.place(ground, u, 0) ? 1 : 0;
        if (const auto object = document.objectAt(Layer::Ground, u, 1)) {
            document.remove(*object);
            ++placed;
        }
    }
    document.endStroke();
    REQUIRE(placed > 1);
    const MapFile painted = document.map();

    CHECK(document.modified());
    document.undo();
    CHECK(document.map() == removed);
    document.undo();
    CHECK(document.map() == before);
    CHECK_FALSE(document.modified());
    CHECK_FALSE(document.canUndo());
    document.undo(); // nothing left
    document.redo();
    document.redo();
    CHECK(document.map() == painted);
    CHECK_FALSE(document.canRedo());

    // A new change forgets what was undone.
    document.undo();
    document.remove(0);
    CHECK_FALSE(document.canRedo());
}

TEST_CASE("A saved map lists the tiles it needs", "[editor]") {
    ZG_NEED_GAME_DATA();
    Folder folder("tiles");
    for (const char* name : {"new", "Milia"}) {
        for (const char* extension : {".niv", ".LiL"}) {
            const std::string file = std::string(name) + extension;
            fs::copy_file(kLevels / file, folder.path / file);
        }
    }
    MapDocument document(gameTiles());
    std::string error;
    const fs::path file = folder.path / "Milia.niv";
    REQUIRE(document.open(file, error));

    // Nothing changed: both files stay the same.
    REQUIRE(document.save(file, error));
    CHECK(content(file) == content(kLevels / "Milia.niv"));
    CHECK(content(folder.path / "Milia.LiL") == content(kLevels / "Milia.LiL"));

    // A tile the current list does not have: the map gets its own.
    LevelLibrary library;
    REQUIRE(readLibrary(folder.path / "new.LiL", library));
    const auto& tiles = gameTiles().tiles();
    const auto missing =
        std::ranges::find_if(tiles, [&](const Tile& tile) { return !library.contains(tile); });
    REQUIRE(missing != tiles.end());
    bool placed = false;
    for (int u = 0; u < document.map().width && !placed; ++u) {
        for (int v = 0; v < document.map().height && !placed; ++v) {
            placed = document.place(*missing, u, v);
        }
    }
    REQUIRE(placed);
    REQUIRE(document.save(folder.path / "copie.niv", error));
    CHECK_FALSE(document.modified());
    CHECK(document.map().library.str() == "copie");
    CHECK(document.map().name.str() == "copie");
    REQUIRE(readLibrary(folder.path / "copie.LiL", library));
    for (const int number : usedTiles(document.map())) {
        CHECK(library.contains(*gameTiles().find(number)));
    }
    // The lists of the other maps are left alone.
    CHECK(content(folder.path / "new.LiL") == content(kLevels / "new.LiL"));
    CHECK(content(folder.path / "Milia.LiL") == content(kLevels / "Milia.LiL"));

    CHECK_FALSE(document.save(folder.path / "un nom bien trop long.niv", error));
    CHECK_FALSE(document.save(folder.path / "missing" / "copie.niv", error));
}

TEST_CASE("The game plays a map made by the editor", "[editor]") {
    ZG_NEED_GAME_DATA();
    Folder folder("play");
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.create("Essai", 40, 40, error));
    document.beginStroke();
    for (int u = 0; u < 40; ++u) {
        for (int v = 0; v < 40; ++v) {
            document.place(tile("solherblo"), u, v);
        }
    }
    document.endStroke();
    const Tile& wide = wideTile();
    REQUIRE(document.place(wide, 20, 20));
    REQUIRE(document.save(folder.path / "Essai.niv", error));

    // The game only looks in its own folder for now: it gets a copy of its data.
    const fs::path data = folder.path / "data";
    fs::create_directories(data / "Levels");
    for (const auto& entry : fs::directory_iterator(ZG_ASSETS_DIR)) {
        if (entry.is_regular_file()) {
            fs::copy_file(entry.path(), data / entry.path().filename());
        }
    }
    fs::copy_file(folder.path / "Essai.niv", data / "Levels" / "Essai.niv");
    fs::copy_file(folder.path / "Essai.LiL", data / "Levels" / "Essai.LiL");
    {
        zg::test::Session session("Essai.niv", 1, false, false, data);
        CHECK(MapNiveau->NivWidth == 40);
        int objects = 0;
        for (DecorsObjet* object = DOLib->DecorsObjList; object != nullptr; object = object->Suiv) {
            ++objects;
        }
        CHECK(objects == static_cast<int>(document.map().objects.size()));
        for (const Tile::Square& square : wide.squares) {
            auto& loaded = MapNiveau->PrincEtage->LayerDecors->Carte[20 + square.u][20 + square.v];
            CHECK(loaded.isAccessible() == square.accessible);
        }
        session.run(5);
    }
    zg::setDataFolder(ZG_ASSETS_DIR);
}
