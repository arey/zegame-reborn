// SPDX-License-Identifier: GPL-3.0-or-later
#include "TileCatalog.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "ImDecors2.h"
#include "PakFile.h"
#include "PixelOps.h"
#include "game_files.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <tuple>

namespace zg::editor {
namespace {

constexpr std::string_view kSuffix = ".dec";

// "Tiles/Sols/sNatur/herb1.dec": index of sNatur, or -1 when the file is not a tile of the maps.
int groupOf(const std::string& key) {
    for (int group = 0; group < cNbTypeTiles; ++group) {
        const std::string kind = group < cIndexDecors ? "Sols/" : "Decors/";
        if (key.starts_with(pakKey("Tiles/" + kind + cTypeTileName[group] + "/"))) {
            return group;
        }
    }
    return -1;
}

// The game draws the fences and the long walls in slices, whatever their file says.
void cutInSlices(Tile& tile) {
    TileDecors cut;
    cut.Width = tile.width;
    cut.Height = tile.height;
    cut.TrapPrincX = tile.originX;
    cut.TotalDraw = tile.whole;
    cut.NbTrapeze = static_cast<int>(tile.squares.size());
    cut.TrapezTab = new Trapeze[tile.squares.size()];
    for (std::size_t i = 0; i < tile.squares.size(); ++i) {
        const Tile::Square& square = tile.squares[i];
        cut.TrapezTab[i] = {};
        cut.TrapezTab[i].TrapU = square.u;
        cut.TrapezTab[i].TrapV = square.v;
        cut.TrapezTab[i].DrawTrapezekey = square.slice;
        cut.TrapezTab[i].lamX1 = square.left;
        cut.TrapezTab[i].lamY1 = square.top;
        cut.TrapezTab[i].lamX2 = square.right;
        cut.TrapezTab[i].lamY2 = square.bottom;
    }
    DecoupeEnLamelles(&cut);
    tile.whole = cut.TotalDraw;
    for (std::size_t i = 0; i < tile.squares.size(); ++i) {
        const Trapeze& square = cut.TrapezTab[i];
        tile.squares[i].slice = square.DrawTrapezekey;
        tile.squares[i].left = square.lamX1;
        tile.squares[i].top = square.lamY1;
        tile.squares[i].right = square.lamX2;
        tile.squares[i].bottom = square.lamY2;
    }
}

// The start of a .dec file: see LoadTileDecors in engine/ImDecors2.cpp.
bool readTile(const std::vector<char>& data, Tile& tile, bool& shadow) {
    std::istringstream file(std::string(data.begin(), data.end()));
    float version = 0;
    char name[MaxChar];
    int count = 0;
    bool ok = readLE(file, version) && readLE(file, tile.number) && readText(file, name);
    ok = ok && readLE(file, tile.width) && readLE(file, tile.height) && tile.width > 0 &&
         tile.height > 0 && tile.width <= 4096 && tile.height <= 4096;
    skipBytes(file, 4 + 1); // transparent colour and its index
    ok = ok && readLE(file, count) && count >= 1 && count <= 10'000;
    ok = ok && readLE(file, tile.originX) && readLE(file, tile.originY);
    for (int i = 0; ok && i < count; ++i) {
        Tile::Square square;
        int accessible = 0;
        ok = readLE(file, square.u) && readLE(file, square.v);
        skipBytes(file, 4 + 1 + 3); // height, kind of ground, alignment
        ok = ok && readLE(file, accessible);
        skipBytes(file, 1); // collision
        ok = ok && readLE(file, square.slice);
        skipBytes(file, 2); // alignment
        ok = ok && readLE(file, square.left) && readLE(file, square.top) &&
             readLE(file, square.right) && readLE(file, square.bottom);
        skipBytes(file, 8 * 4); // reserved
        square.accessible = accessible != 0;
        if (i == 0) { // the game does not look at its offset
            square.u = square.v = 0;
        }
        tile.squares.push_back(square);
    }
    skipBytes(file, 4 + 4); // place of the picture in the original editor
    ok = ok && readLE(file, tile.whole);
    skipBytes(file, 1 + 4 * 3); // circle for the collisions
    int drawing = 0;
    ok = ok && readLE(file, drawing);
    shadow = (drawing & TILEDECORS_DRAW_SHADOW) != 0;
    if (ok) {
        cutInSlices(tile);
    }
    return ok;
}

// The part of the picture that starts at (left, top).
bool readPicture(const std::vector<char>& data, Tile& tile, bool shadow, int left = 0,
                 int top = 0) {
    SDL_Surface* bitmap = SDL_LoadBMP_IO(SDL_IOFromConstMem(data.data(), data.size()), true);
    SDL_Surface* picture =
        bitmap != nullptr ? SDL_ConvertSurface(bitmap, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    SDL_DestroySurface(bitmap);
    if (picture == nullptr) {
        return false;
    }
    // A few bitmaps do not have the size told by their .dec: the game draws the common part.
    tile.pixels.assign(static_cast<std::size_t>(tile.width) * static_cast<std::size_t>(tile.height),
                       0);
    for (int y = 0; y < std::min(tile.height, picture->h - top); ++y) {
        const auto* line = reinterpret_cast<const std::uint32_t*>(
            static_cast<const std::uint8_t*>(picture->pixels) + (y + top) * picture->pitch);
        for (int x = 0; x < std::min(tile.width, picture->w - left); ++x) {
            const std::uint32_t colour = line[left + x];
            std::uint32_t pixel = colour | 0xFF000000;
            if (sameColor(colour, DDLIB_COLOR_TRANSPARENT)) {
                pixel = 0;
            } else if (shadow && sameColor(colour, DDLIB_COLOR_TRANSLUENT)) {
                pixel = 0x80000000;
            }
            tile.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(tile.width) +
                        static_cast<std::size_t>(x)] = pixel;
        }
    }
    SDL_DestroySurface(picture);
    return true;
}

// The first picture of each kind in the game, and its point on the ground (from the .mdl). The
// woodcutter with their axe, to tell them from the other dwarf.
struct Pose {
    const char* name;
    const char* file;
    int sprite; // rank in the file
    int footX;
    int footY;
};
constexpr std::array<Pose, kCharacterKinds.size()> kPoses{{
    {"Héros", "Persos/Hero/HeroStd1", 32, 16, 65},
    {"Ogre", "Persos/Ogre/OgrePlg1", 16, 30, 66},
    {"Moine", "Persos/Moine/MoineStd1", 0, 42, 63},
    {"Nain", "Persos/Nain/NainWrk1", 0, 23, 41},
    {"Bûcheron", "Persos/Nain/NainFit1", 0, 41, 42},
    {"Renégat", "Persos/NainReneg/NnRgDed1", 0, 30, 47},
}};

// The place of a sprite in its picture: see ReadFrInfo and ReadSprInfo in engine/DDSprites.cpp.
bool readSprite(const std::vector<char>& data, int rank, Tile& tile, int& left, int& top) {
    std::istringstream file(std::string(data.begin(), data.end()));
    FrInfo info;
    bool ok =
        readText(file, info.Description) && readLE(file, info.NbSprites) && rank < info.NbSprites;
    skipBytes(file, 4 * 4 + rank * 7 * 4); // colours, then the sprites before
    int number = 0;
    ok = ok && readLE(file, number) && readLE(file, tile.width) && readLE(file, tile.height) &&
         readLE(file, left) && readLE(file, top);
    return ok && left >= 0 && top >= 0 && tile.width > 0 && tile.height > 0 && tile.width <= 4096 &&
           tile.height <= 4096;
}

} // namespace

Layer Tile::layer() const {
    if (group < 0) {
        return Layer::Characters;
    }
    return group < cIndexDecors ? Layer::Ground : Layer::Scenery;
}

bool TileCatalog::load(std::string& error) {
    char archive[] = "PakTiles.zgp";
    TPakFile pak;
    if (findDataFile(archive).empty() || !pak.OpenPakFile(archive)) {
        error = "L'archive des décors (PakTiles.zgp) est introuvable ou illisible.";
        return false;
    }
    std::vector<Tile> tiles;
    std::vector<char> data;
    for (const sZgfFile& file : pak.GetZgfFiles()) {
        const std::string key = pakKey(file.sZgfName);
        const int group = groupOf(key);
        if (group < 0 || !key.ends_with(kSuffix)) {
            continue;
        }
        const std::string path = normalizePath(file.sZgfName);
        Tile tile;
        tile.group = group;
        tile.name = path.substr(path.rfind('/') + 1);
        tile.name.resize(tile.name.size() - kSuffix.size());
        // A draft of facadeest, with the same number. No map library lists it.
        if (pakKey(tile.name) == "facadebug") {
            continue;
        }
        bool shadow = false;
        const auto picture = std::ranges::find_if(pak.GetZgfFiles(), [&](const sZgfFile& other) {
            return pakKey(other.sZgfName) == key.substr(0, key.size() - kSuffix.size()) + ".bmp";
        });
        if (!pak.ReadZgfFile(file, data) || !readTile(data, tile, shadow) ||
            picture == pak.GetZgfFiles().end() || !pak.ReadZgfFile(*picture, data) ||
            !readPicture(data, tile, shadow)) {
            error = "Le décor " + tile.name + " est illisible.";
            return false;
        }
        tiles.push_back(std::move(tile));
    }
    std::ranges::sort(tiles, [](const Tile& a, const Tile& b) {
        return std::tuple(a.group, pakKey(a.name)) < std::tuple(b.group, pakKey(b.name));
    });
    // solnutile2dal is in sNatur and in sArchi: a map only knows its number, and the game takes
    // the first one.
    tiles_.clear();
    for (Tile& tile : tiles) {
        if (find(tile.number) == nullptr) {
            tiles_.push_back(std::move(tile));
        }
    }
    return loadCharacters(error);
}

bool TileCatalog::loadCharacters(std::string& error) {
    char archive[] = "PakAnims.zgp";
    TPakFile pak;
    if (findDataFile(archive).empty() || !pak.OpenPakFile(archive)) {
        error = "L'archive des personnages (PakAnims.zgp) est introuvable ou illisible.";
        return false;
    }
    std::vector<char> data;
    const auto read = [&](const std::string& name) {
        const auto file = std::ranges::find_if(pak.GetZgfFiles(), [&](const sZgfFile& other) {
            return pakKey(other.sZgfName) == pakKey(name);
        });
        return file != pak.GetZgfFiles().end() && pak.ReadZgfFile(*file, data);
    };
    characters_.clear();
    for (std::size_t i = 0; i < kPoses.size(); ++i) {
        const Pose& pose = kPoses[i];
        Tile tile;
        tile.number = static_cast<int>(i);
        tile.name = pose.name;
        tile.group = -1;
        tile.squares.emplace_back();
        // The feet are in the middle of the square.
        tile.originX = pose.footX;
        tile.originY = pose.footY - ISO_HEIGHT_HALF;
        int left = 0;
        int top = 0;
        const std::string file = pose.file;
        if (!read(file + ".spi") || !readSprite(data, pose.sprite, tile, left, top) ||
            !read(file + ".bmp") || !readPicture(data, tile, true, left, top)) {
            error = "Le personnage " + tile.name + " est illisible.";
            return false;
        }
        characters_.push_back(std::move(tile));
    }
    return true;
}

const Tile* TileCatalog::find(int number) const {
    const auto found = std::ranges::find(tiles_, number, &Tile::number);
    return found == tiles_.end() ? nullptr : &*found;
}

const Tile* TileCatalog::find(std::string_view name) const {
    const std::string key = pakKey(name);
    const auto found =
        std::ranges::find_if(tiles_, [&](const Tile& tile) { return pakKey(tile.name) == key; });
    return found == tiles_.end() ? nullptr : &*found;
}

} // namespace zg::editor
