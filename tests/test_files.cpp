// SPDX-License-Identifier: GPL-3.0-or-later
//
// Binary readers, paths and text files. These tests need no game data.
#include "FileVirtual.h"
#include "INILib.h"
#include "PakFile.h"
#include "binary_reader.h"
#include "game_files.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace {

std::istringstream bytes(std::initializer_list<int> values) {
    std::string text;
    for (const int value : values) {
        text += static_cast<char>(value);
    }
    return std::istringstream(text);
}

// A game folder of its own, removed at the end of the test.
class TemporaryGame {
  public:
    TemporaryGame()
        : previousData_(zg::dataFolder()), previousConfig_(zg::configFolder()),
          root_(fs::temp_directory_path() / fs::path("zegame-tests-files")) {
        fs::remove_all(root_);
        fs::create_directories(data());
        fs::create_directories(config());
        zg::setDataFolder(data());
        zg::setConfigFolder(config());
    }
    ~TemporaryGame() {
        zg::setDataFolder(previousData_);
        zg::setConfigFolder(previousConfig_);
        std::error_code error;
        fs::remove_all(root_, error);
    }
    TemporaryGame(const TemporaryGame&) = delete;
    TemporaryGame& operator=(const TemporaryGame&) = delete;

    fs::path data() const { return root_ / "data"; }
    fs::path config() const { return root_ / "config"; }

    static void write(const fs::path& path, std::string_view text) {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

  private:
    fs::path previousData_, previousConfig_, root_;
};

} // namespace

TEST_CASE("Values are read as little-endian") {
    auto file = bytes({0x78, 0x56, 0x34, 0x12, 0xFE, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x80, 0x3F,
                       2,    0x34, 0x12, 0,    0,    0,    0,    0,    0,    0xF0, 0x3F});
    std::uint32_t u32 = 0;
    std::int32_t i32 = 0;
    float f32 = 0;
    bool flag = false;
    std::uint16_t u16 = 0;
    double f64 = 0;
    CHECK(zg::readLE(file, u32));
    CHECK(u32 == 0x12345678);
    CHECK(zg::readLE(file, i32));
    CHECK(i32 == -2);
    CHECK(zg::readLE(file, f32));
    CHECK(f32 == 1.0f);
    CHECK(zg::readLE(file, flag));
    CHECK(flag); // any byte but zero, without the undefined behaviour of a raw copy
    CHECK(zg::readLE(file, u16));
    CHECK(u16 == 0x1234);
    CHECK(zg::readLE(file, f64));
    CHECK(f64 == 1.0);
}

TEST_CASE("Reading past the end gives zero and an error") {
    auto file = bytes({1, 2});
    int value = 42;
    CHECK_FALSE(zg::readLE(file, value));
    CHECK(value == 0);
}

TEST_CASE("Text fields always have a terminator") {
    auto file = bytes({'a', 'b', 'c', 'd'});
    char text[4];
    CHECK(zg::readText(file, text));
    CHECK(std::string(text) == "abc");
}

TEST_CASE("Virtual files never read outside of their part of the archive") {
    unsigned char archive[] = "xx\x01\x02\x03\x04\x05yy";
    TRamFileVirtual file(archive, 2, 5);
    CHECK(file.read32() == 0x04030201);
    CHECK_FALSE(file.fail());
    CHECK(file.read16() == 0); // one byte left
    CHECK(file.fail());
    CHECK(file.eof());
}

TEST_CASE("Text lines end with LF whatever the file uses") {
    unsigned char text[] = "one\r\n\r\ntwo\nlast";
    TRamFileVirtual file(text, 0, sizeof(text) - 1);
    char line[64];
    std::string lines;
    while (fgetsFV(line, sizeof(line), &file) != nullptr) {
        lines += line;
    }
    CHECK(lines == "one\n\ntwo\nlast\n");
}

TEST_CASE("Windows paths become portable") {
    CHECK(zg::normalizePath("World\\Loco.zfs") == "World/Loco.zfs");
    CHECK(zg::normalizePath(".\\Tiles\\\\Sols/a.dec") == "Tiles/Sols/a.dec");
    CHECK(zg::normalizePath("/tmp/Game\\x") == "/tmp/Game/x");
    CHECK(zg::normalizePath("") == "");
    CHECK(zg::pakKey("Tiles\\SOLS\\A.dec") == zg::pakKey("tiles/sols/a.DEC"));
}

TEST_CASE("Files are found whatever their case") {
    const TemporaryGame game;
    game.write(game.data() / "Levels" / "new.niv", "level");
    CHECK(fs::equivalent(zg::findDataFile("levels\\New.NIV"), game.data() / "Levels" / "new.niv"));
    CHECK(zg::findDataFile("Levels\\other.niv").empty());
    CHECK(zg::findDataFile("Levels").empty()); // a folder is not a file
    CHECK(zg::findDataFile("").empty());

    std::FILE* file = zg::openDataFile("LEVELS\\new.niv");
    REQUIRE(file != nullptr);
    std::fclose(file);
    CHECK(zg::openDataFile("Levels\\other.niv") == nullptr);
}

TEST_CASE("The player's settings replace the original ones") {
    const TemporaryGame game;
    char value[512] = "";
    game.write(game.data() / "ZeGame.ini", "[Audio]\r\nSFX = Yes\r\n");
    TINILib(const_cast<char*>("ZeGame.ini"))
        .GetStringProfile(const_cast<char*>("Audio"), const_cast<char*>("SFX"), value);
    CHECK(std::string(value) == "Yes");
    game.write(game.config() / "zegame.ini", "[Audio]\nSFX = No");
    TINILib(const_cast<char*>("ZeGame.ini"))
        .GetStringProfile(const_cast<char*>("Audio"), const_cast<char*>("SFX"), value);
    CHECK(std::string(value) == "No"); // also the last line, without an end of line
}

TEST_CASE("Texts are converted from CP1252 to UTF-8") {
    CHECK(zg::cp1252ToUtf8("d\xE9"
                           "cor") == "décor");
    CHECK(zg::cp1252ToUtf8("\x80 \x9C") == "€ œ");

    char text[] = "[Texte]\r\nNom = Ma\xEEtre \x9Cuvre\r\n";
    TINILib ini(text, static_cast<int>(sizeof(text) - 1));
    char value[512] = "";
    ini.GetStringProfile(const_cast<char*>("Texte"), const_cast<char*>("Nom"), value);
    CHECK(std::string(value) == "Maître œuvre");
}

TEST_CASE("Damaged archives are refused") {
    const TemporaryGame game;
    const auto open = [](const char* name) {
        TPakFile pak;
        return pak.OpenPakFile(const_cast<char*>(name));
    };
    CHECK_FALSE(open("missing.zgp"));
    game.write(game.data() / "short.zgp", "ZGP");
    CHECK_FALSE(open("short.zgp"));

    // One uncrypted entry of 4 bytes at offset 164.
    const auto le32 = [](int value) {
        std::string text;
        for (int i = 0; i < 4; ++i) {
            text += static_cast<char>((value >> (8 * i)) & 0xFF);
        }
        return text;
    };
    const auto archive = [&](int size) {
        std::string name = "World\\a.zfs";
        name.resize(ZGP_FILE_MAX_CHAR);
        return std::string("ZGP\0\0\0\x80\x3F", 8) + le32(0) + le32(168) + le32(164) + le32(1) +
               name + le32(size) + le32(164) + le32(1) + "data";
    };
    game.write(game.data() / "good.zgp", archive(4));
    CHECK(open("GOOD.zgp"));
    game.write(game.data() / "overflow.zgp", archive(5));
    CHECK_FALSE(open("overflow.zgp"));
}
