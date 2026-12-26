// SPDX-License-Identifier: GPL-3.0-or-later
//
// Loads all the real data of ZeGame v1.75 with the engine's own code.
// Skipped without the data, unless ZG_REQUIRE_ASSETS is set (continuous integration).
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "FileManager.h"
#include "FileVirtual.h"
#include "GestFile.h"
#include "IDMap.h"
#include "INILib.h"
#include "ImDecors2.h"
#include "ImageFile.h"
#include "MapLib.h"
#include "MapZone.h"
#include "PersoLib.h"
#include "ScnScript.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

const char* const kArchives[] = {"PakAnims.zgp", "PakGui.zgp", "PakSound.zgp", "PakTiles.zgp",
                                 "PakWorld.zgp"};

void useRealData() {
    const fs::path assets = ZG_ASSETS_DIR;
    if (!fs::exists(assets / "ZeGame.ini")) {
        if (std::getenv("ZG_REQUIRE_ASSETS") != nullptr) {
            FAIL("No game data: run ./scripts/fetch-assets.sh");
        }
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(assets);
    // The settings of the player running the tests must not change the results.
    zg::setConfigFolder(assets);
}

struct FileCloser {
    void operator()(TFileVirtual* file) const { fcloseFV(file); }
};
using GameFile = std::unique_ptr<TFileVirtual, FileCloser>;

GameFile open(const std::string& name) {
    return GameFile(fopenFV(const_cast<char*>(name.c_str())));
}

class OpenedArchives {
  public:
    OpenedArchives() {
        useRealData();
        InitGame_FileManager();
    }
    ~OpenedArchives() { CloseGame_FileManager(); }
    OpenedArchives(const OpenedArchives&) = delete;
    OpenedArchives& operator=(const OpenedArchives&) = delete;

    // Names of all the packed files with this extension.
    std::vector<std::string> files(const std::string& extension) const {
        std::vector<std::string> names;
        for (const char* archive : kArchives) {
            TPakFile pak;
            REQUIRE(pak.OpenPakFile(const_cast<char*>(archive)));
            for (const sZgfFile& file : pak.GetZgfFiles()) {
                if (zg::pakKey(file.sZgfName).ends_with(extension)) {
                    names.emplace_back(file.sZgfName);
                }
            }
        }
        return names;
    }
};

std::string withExtension(const std::string& name, const char* extension) {
    return name.substr(0, name.rfind('.')) + extension;
}

std::unique_ptr<TStdImage> loadImage(const std::string& name) {
    const GameFile file = open(name);
    return std::unique_ptr<TStdImage>(file ? TImageLoader().LoadAnyImage(file.get()) : nullptr);
}

} // namespace

TEST_CASE("The five archives open and all their files are readable", "[assets]") {
    useRealData();
    std::map<std::string, int> extensions;
    std::vector<char> data;
    for (const char* archive : kArchives) {
        INFO(archive);
        TPakFile pak;
        REQUIRE(pak.OpenPakFile(const_cast<char*>(archive)));
        for (const sZgfFile& file : pak.GetZgfFiles()) {
            INFO(file.sZgfName);
            REQUIRE(pak.ReadZgfFile(file, data));
            ++extensions[fs::path(zg::pakKey(file.sZgfName)).extension().string()];
        }
    }
    const std::map<std::string, int> expected = {
        {".bmp", 142}, {".dec", 103}, {".id", 16},  {".ina", 11}, {".ini", 1},
        {".mdl", 9},   {".mp3", 18},  {".spi", 31}, {".wav", 14}, {".zfs", 20}};
    CHECK(extensions == expected);
}

TEST_CASE("ZeGame.ini gives all the archives to the file manager", "[assets]") {
    const OpenedArchives archives;
    CHECK(FileManager->GetLookPreference() != FILEMANAGER_SEARCH_NONE);
    CHECK(open("loading.bmp") != nullptr); // PakGui.zgp is on the last line, without end of line
    CHECK(open("WORLD/locokifume.ZFS") != nullptr);
    CHECK(open("World\\Missing.zfs") == nullptr);
}

TEST_CASE("Every bitmap is decoded", "[assets]") {
    const OpenedArchives archives;
    for (const std::string& name : archives.files(".bmp")) {
        INFO(name);
        const auto image = loadImage(name);
        REQUIRE(image != nullptr);
        CHECK(image->GetWidth() > 0);
        CHECK(image->GetHeight() > 0);
    }
}

// These tiles do not have the size of their bitmap: the drawing code must clip them.
const std::set<std::string> kResizedTiles = {
    "tiles/decors/darchi/alambik3.dec", "tiles/decors/dnatur/chene.dec",
    "tiles/decors/mur/grotmur2.dec",    "tiles/decors/mur/grotmur3.dec",
    "tiles/decors/mur/grotmur4.dec",    "tiles/decors/mur/murref2.dec",
    "tiles/sols/snatur/solnutile1.dec", "tiles/sols/snatur/solnutile2.dec"};

TEST_CASE("Every tile matches its file layout and its bitmap", "[assets]") {
    const OpenedArchives archives;
    std::set<int> numbers;
    for (const std::string& name : archives.files(".dec")) {
        INFO(name);
        TileDecors tile;
        const std::string relative = name.substr(std::string("Tiles\\").size());
        LoadTileDecors(&tile, const_cast<char*>(relative.c_str()));

        // 72 bytes per trapezoid: the Borland size, not the 76 bytes of Visual C++.
        constexpr int kFixedPart = 150;
        const GameFile file = open(name);
        REQUIRE(file != nullptr);
        CHECK(file->size() == kFixedPart + 72 * tile.NbTrapeze);
        CHECK(tile.NbTrapeze >= 1);
        numbers.insert(tile.DecorsNum);

        const auto image = loadImage(withExtension(name, ".bmp"));
        REQUIRE(image != nullptr);
        const bool sameSize = tile.Width == image->GetWidth() && tile.Height == image->GetHeight();
        CHECK(sameSize == !kResizedTiles.contains(zg::pakKey(name)));
    }
    // Two numbers are used twice (1028 and 3002): the engine keeps the first tile it finds.
    CHECK(numbers.size() == 101);
}

TEST_CASE("Every sprite is inside its bitmap", "[assets]") {
    const OpenedArchives archives;
    for (const std::string& name : archives.files(".spi")) {
        INFO(name);
        const GameFile file = open(name);
        REQUIRE(file != nullptr);
        FrInfo frame;
        REQUIRE(ReadFrInfo(*file, frame));
        // HeroJmpEpe1.spi announces 128 sprites but stops after 112: the others are empty.
        const int stored = name.ends_with("HeroJmpEpe1.spi") ? 112 : frame.NbSprites;
        CHECK(file->size() == 32 + 28 * stored);
        const auto image = loadImage(withExtension(name, ".bmp"));
        REQUIRE(image != nullptr);
        for (int i = 0; i < frame.NbSprites; ++i) {
            SprInfo sprite;
            REQUIRE(ReadSprInfo(*file, sprite) == (i < stored));
            CHECK(sprite.CoordX >= 0);
            CHECK(sprite.CoordY >= 0);
            CHECK(sprite.CoordX + sprite.Width <= image->GetWidth());
            CHECK(sprite.CoordY + sprite.Height <= image->GetHeight());
        }
        CHECK(file->eof());
    }
}

TEST_CASE("Every identifier file is loaded", "[assets]") {
    const OpenedArchives archives;
    for (const std::string& name : archives.files(".id")) {
        INFO(name);
        std::IDMap ids;
        ids.LireFileID(name.c_str());
        CHECK_FALSE(ids.MapID.empty());
        for (const auto& [key, number] : ids.MapID) {
            INFO(LPCSTR(key));
            CHECK(key.GetLength() > 0);
        }
    }
}

TEST_CASE("Every script is found and has the name of its file", "[assets]") {
    const OpenedArchives archives;
    for (const std::string& name : archives.files(".zfs")) {
        INFO(name);
        TINILib ini(const_cast<char*>(name.c_str()), true);
        char value[512] = "";
        ini.GetStringProfile(const_cast<char*>("HEADER"), const_cast<char*>("ScriptName"), value);
        // CochonKiMange.zfs is an empty file in the original game.
        const std::string expected = fs::path(zg::normalizePath(name)).stem().string();
        CHECK(std::string(value) == (expected == "CochonKiMange" ? "" : expected));
    }
}

TEST_CASE("Every sound of the game exists", "[assets]") {
    const OpenedArchives archives;
    std::IDMap ids;
    ids.LireFileID("Sound\\SoundEffect.id");
    TINILib ini(const_cast<char*>("Sound\\SoundFiles.ini"), true);
    // Wrong names in SoundFiles.ini: these two sounds were already silent in the original game.
    const std::set<std::string> silent = {"NATURAL_WIND_GUSHING_1", "SWORD_RUN_THROUGH_5"};
    for (const auto& [key, number] : ids.MapID) {
        INFO(LPCSTR(key));
        char sound[512] = "";
        ini.GetStringProfile(const_cast<char*>("Sounds"), const_cast<char*>(LPCSTR(key)), sound);
        const bool found = open(std::string(cPathSounds) + sound) != nullptr;
        CHECK(found == !silent.contains(LPCSTR(key)));
    }
}

TEST_CASE("The game loads its characters, scripts and three maps", "[assets]") {
    useRealData();
    InitPack_StartGame();

    int lines = 0;
    for (const auto& [name, id] : GameScripts->GetScriptMap()->MapID) {
        INFO(LPCSTR(name));
        TScript* script = GameScripts->GetScript(id);
        REQUIRE(script != nullptr);
        for (int trigger = 0; trigger < SCN_TRIGGER_MAX; ++trigger) {
            lines += script->GetNbScriptLines(trigger);
        }
    }
    // 45 in the files. VaseKiSeBrise.zfs lacks a closing brace: the original also ignored its line.
    // The engine adds two to VaseKiSeBrise3, for the vases that only the trap could break.
    // It also adds the death of the hero, one time in three, to RobotDesNains3.
    CHECK(lines == 44 + 2 + 1);

    struct Level {
        const char* file;
        int width, height, objects, zones;
    };
    // Counted in the files, independently from the engine.
    const Level levels[] = {{"New.niv", 100, 100, 1142, 4},
                            {"Milia.niv", 50, 38, 223, 1},
                            {"big.niv", 100, 100, 1488, 0}};
    for (const Level& level : levels) {
        INFO(level.file);
        LevelName = level.file;
        InitPack_StartLevel();
        // Sprites described by the .mdl files, all of them known from the .ina and .spi files.
        CHECK(STLModelePersos[HERO1]->NbSprites == 1024);
        CHECK(STLModelePersos[OGRE1]->NbSprites == 352);
        CHECK(STLModelePersos[NAINRENEGAT1]->NbSprites == 61);
        CHECK(STLModelePersos[MOINE1]->NbSprites == 18);
        CHECK(STLModelePersos[NAIN1]->NbSprites == 50);
        REQUIRE(MapNiveau != nullptr);
        CHECK(MapNiveau->NivWidth == level.width);
        CHECK(MapNiveau->NivHeight == level.height);
        CHECK(DOLib->NbTileObj == level.objects);
        int zones = 0;
        for (MapZone* zone = MapNiveau->pMapZoneList->GetFirstZone(); zone != nullptr;
             zone = MapNiveau->pMapZoneList->GetNextZone(zone->GetID())) {
            ++zones;
        }
        CHECK(zones == level.zones);
        ClosePack_EndLevel();
    }
    ClosePack_EndGame();
}
