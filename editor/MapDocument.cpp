// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapDocument.h"

#include "LevelLibrary.h"
#include "game_files.h"

#include <algorithm>
#include <functional>
#include <set>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace zg::editor {
namespace {

constexpr std::size_t kMaxUndo = 100;
constexpr std::size_t kMaxUndoObjects = 1'000'000; // of all the maps kept: some 150 MB
constexpr const char* kBadName =
    "Le nom de la carte doit avoir 1 à 14 caractères : lettres sans accent, chiffres, - et _.";

std::string utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

bool validMapName(std::string_view name) {
    return !name.empty() && name.size() <= 14 && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '-' || c == '_';
    });
}

bool MapDocument::create(std::string_view name, int width, int height, std::string& error) {
    if (!validMapName(name)) {
        error = kBadName;
        return false;
    }
    if (width < 1 || width > kMaxMapSide || height < 1 || height > kMaxMapSide) {
        error = "Les dimensions vont de 1 à " + std::to_string(kMaxMapSide) + " cases.";
        return false;
    }
    MapFile map;
    map.name.set(name);
    map.library.set(name);
    map.width = width;
    map.height = height;
    replace(std::move(map));
    return true;
}

bool MapDocument::open(const fs::path& path, std::string& error) {
    MapFile map;
    if (!readMap(path, map, error)) {
        return false;
    }
    map.characters = readCharacters(path);
    const std::string file = utf8(path.filename());
    if (map.characters.empty() && isGameMap(file)) {
        map.characters = gameCharacters(file);
    }
    std::erase_if(map.characters, [&](const MapCharacter& character) {
        return character.u < 0 || character.v < 0 || character.u >= map.width ||
               character.v >= map.height;
    });
    replace(std::move(map));
    return true;
}

bool MapDocument::save(const fs::path& path, std::string& error) {
    MapFile map = map_;
    if (!write(map, path, error)) {
        return false;
    }
    map_ = map;
    saved_ = std::move(map);
    return true;
}

bool MapDocument::saveCopy(const fs::path& path, std::string& error) const {
    MapFile map = map_;
    return write(map, path, error);
}

// Puts in the map the names that depend on its file.
bool MapDocument::write(MapFile& map, const fs::path& path, std::string& error) const {
    const std::string name = utf8(path.stem());
    if (!validMapName(name)) {
        error = kBadName;
        return false;
    }
    if (pakKey(map.name.str()) != pakKey(name)) {
        map.name.set(name);
    }

    std::vector<const Tile*> tiles;
    for (const int number : usedTiles(map)) {
        // A tile the catalog does not know is left alone: the game ignores its objects.
        if (const Tile* tile = catalog_.find(number)) {
            tiles.push_back(tile);
        }
    }
    const fs::path folder = path.parent_path().empty() ? fs::path(".") : path.parent_path();
    LevelLibrary library;
    const bool complete =
        readLibrary(findFileIn(folder, map.library.str() + ".LiL"), library) &&
        std::ranges::all_of(tiles, [&](const Tile* tile) { return library.contains(*tile); });
    if (!complete) {
        // Another map may use the library that has this name: it only grows.
        fs::path file = findFileIn(folder, name + ".LiL");
        library = {};
        if (file.empty()) {
            file = folder / (name + ".LiL");
        } else if (!readLibrary(file, library)) {
            error = "Le fichier " + utf8(file.filename()) +
                    " est illisible : la carte n'a pas été enregistrée.";
            return false;
        }
        library.name.set(utf8(file.stem()));
        for (const Tile* tile : tiles) {
            library.add(*tile);
        }
        if (!writeFile(file, encodeLibrary(library))) {
            error = "La liste des décors de la carte n'a pas pu être enregistrée.";
            return false;
        }
        map.library.set(library.name.str());
    }
    fs::path characters = findFileIn(folder, name + ".ini");
    if (characters.empty()) {
        characters = folder / (name + ".ini");
    }
    if (!writeFile(characters, encodeCharacters(map.characters))) {
        error = "Les personnages de la carte n'ont pas pu être enregistrés.";
        return false;
    }
    if (!writeFile(path, encodeMap(map))) {
        error = "La carte n'a pas pu être enregistrée.";
        return false;
    }
    return true;
}

bool MapDocument::inside(int u, int v) const {
    return u >= 0 && v >= 0 && u < map_.width && v < map_.height;
}

const MapDocument::Square& MapDocument::square(Layer layer, int u, int v) const {
    const std::vector<Square>& squares = layer == Layer::Ground ? ground_ : scenery_;
    return squares[static_cast<std::size_t>(v) * static_cast<std::size_t>(map_.width) +
                   static_cast<std::size_t>(u)];
}

Placement MapDocument::placement(const Tile& tile, int u, int v) const {
    return placement(tile, tile.layer(), u, v);
}

Placement MapDocument::placement(const Tile& tile, Layer layer, int u, int v) const {
    bool overlaps = false;
    for (const Tile::Square& part : tile.squares) {
        if (!inside(u + part.u, v + part.v)) {
            return Placement::Outside;
        }
        overlaps = overlaps || square(layer, u + part.u, v + part.v).object >= 0;
    }
    if (square(layer, u, v).main) {
        return Placement::Occupied;
    }
    return overlaps ? Placement::Overlaps : Placement::Free;
}

bool MapDocument::place(const Tile& tile, int u, int v, PlaceMode mode) {
    const Placement result = placement(tile, u, v);
    if (result == Placement::Outside || (result != Placement::Free && mode == PlaceMode::Free) ||
        (result == Placement::Occupied && mode == PlaceMode::Overlap)) {
        return false;
    }
    remember();
    if (result != Placement::Free && mode == PlaceMode::Replace) {
        std::set<int, std::greater<>> touched; // the last ones first: the others keep their rank
        for (const Tile::Square& part : tile.squares) {
            touched.insert(square(tile.layer(), u + part.u, v + part.v).object);
        }
        touched.erase(-1);
        for (const int object : touched) {
            map_.objects.erase(map_.objects.begin() + object);
        }
        updateSquares();
    }
    MapObject& object = map_.objects.emplace_back();
    object.tile = tile.number;
    object.u = u;
    object.v = v;
    object.layer = tile.layer();
    cover(map_.objects.size() - 1);
    return true;
}

bool MapDocument::move(std::size_t object, int u, int v, bool overlap) {
    if (object >= map_.objects.size()) {
        return false;
    }
    const MapObject before = map_.objects[object];
    const Tile* tile = catalog_.find(before.tile);
    if (tile == nullptr || (before.u == u && before.v == v)) {
        return false;
    }
    // Judged without the object itself, which may overlap its old place.
    MapFile original = map_;
    map_.objects[object].tile = -1;
    updateSquares();
    // Not tile->layer(): a few objects of the original maps are ground tiles among the scenery.
    const Placement result = placement(*tile, before.layer, u, v);
    map_ = std::move(original);
    const bool allowed = result == Placement::Free || (overlap && result == Placement::Overlaps);
    if (allowed) {
        remember();
        map_.objects[object].u = u;
        map_.objects[object].v = v;
    }
    updateSquares();
    return allowed;
}

int MapDocument::fill(const Tile& tile) {
    const bool alone = !inStroke_;
    if (alone) {
        beginStroke();
    }
    int placed = 0;
    for (int v = 0; v < map_.height; ++v) {
        for (int u = 0; u < map_.width; ++u) {
            placed += place(tile, u, v) ? 1 : 0;
        }
    }
    if (alone) {
        endStroke();
    }
    return placed;
}

void MapDocument::remove(std::size_t object) {
    if (object >= map_.objects.size()) {
        return;
    }
    remember();
    map_.objects.erase(map_.objects.begin() + static_cast<std::ptrdiff_t>(object));
    updateSquares();
}

std::optional<std::size_t> MapDocument::objectAt(Layer layer, int u, int v) const {
    if (!inside(u, v) || square(layer, u, v).object < 0) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(square(layer, u, v).object);
}

bool MapDocument::isMain(Layer layer, int u, int v) const {
    return inside(u, v) && square(layer, u, v).main;
}

bool MapDocument::accessible(int u, int v) const {
    return inside(u, v) && square(Layer::Ground, u, v).accessible &&
           square(Layer::Scenery, u, v).accessible;
}

bool MapDocument::placeCharacter(CharacterKind kind, int u, int v) {
    if (kind == CharacterKind::Hero && hero()) {
        return moveCharacter(*hero(), u, v);
    }
    if (!accessible(u, v) || characterAt(u, v)) {
        return false;
    }
    remember();
    map_.characters.push_back({kind, u, v});
    ++revision_;
    return true;
}

bool MapDocument::moveCharacter(std::size_t character, int u, int v) {
    if (character >= map_.characters.size() || !accessible(u, v) || characterAt(u, v)) {
        return false;
    }
    remember();
    map_.characters[character].u = u;
    map_.characters[character].v = v;
    ++revision_;
    return true;
}

void MapDocument::removeCharacter(std::size_t character) {
    if (character >= map_.characters.size()) {
        return;
    }
    remember();
    map_.characters.erase(map_.characters.begin() + static_cast<std::ptrdiff_t>(character));
    ++revision_;
}

std::optional<std::size_t> MapDocument::characterAt(int u, int v) const {
    const auto found = std::ranges::find_if(map_.characters, [&](const MapCharacter& character) {
        return character.u == u && character.v == v;
    });
    return found == map_.characters.end()
               ? std::nullopt
               : std::optional(static_cast<std::size_t>(found - map_.characters.begin()));
}

std::optional<std::size_t> MapDocument::hero() const {
    const auto found = std::ranges::find(map_.characters, CharacterKind::Hero, &MapCharacter::kind);
    return found == map_.characters.end()
               ? std::nullopt
               : std::optional(static_cast<std::size_t>(found - map_.characters.begin()));
}

void MapDocument::beginStroke() {
    inStroke_ = true;
    strokeRemembered_ = false;
}

void MapDocument::endStroke() {
    inStroke_ = false;
}

void MapDocument::undo() {
    restore(undo_, redo_);
}

void MapDocument::redo() {
    restore(redo_, undo_);
}

void MapDocument::replace(MapFile map) {
    map_ = std::move(map);
    saved_ = map_;
    undo_.clear();
    redo_.clear();
    inStroke_ = false;
    updateSquares();
}

// Called before each change. A map weighs some 200 KB: keeping whole ones is simple and enough.
void MapDocument::remember() {
    if (inStroke_ && strokeRemembered_) {
        return;
    }
    strokeRemembered_ = inStroke_;
    redo_.clear();
    undo_.push_back(map_);
    std::size_t objects = 0;
    for (const MapFile& map : undo_) {
        objects += map.objects.size();
    }
    while (undo_.size() > 1 && (undo_.size() > kMaxUndo || objects > kMaxUndoObjects)) {
        objects -= undo_.front().objects.size();
        undo_.pop_front();
    }
}

void MapDocument::restore(std::deque<MapFile>& from, std::deque<MapFile>& to) {
    if (from.empty()) {
        return;
    }
    inStroke_ = false;
    to.push_back(std::move(map_));
    map_ = std::move(from.back());
    from.pop_back();
    updateSquares();
}

// Same order and same rules as LoadMapNiveau (engine/MapLib.cpp): the main square of an object
// always wins over the other squares.
void MapDocument::cover(std::size_t index) {
    ++revision_;
    const MapObject& object = map_.objects[index];
    const Tile* tile = catalog_.find(object.tile);
    if (tile == nullptr) {
        return;
    }
    std::vector<Square>& squares = object.layer == Layer::Ground ? ground_ : scenery_;
    for (std::size_t i = 0; i < tile->squares.size(); ++i) {
        const int u = object.u + tile->squares[i].u;
        const int v = object.v + tile->squares[i].v;
        if (!inside(u, v)) {
            continue;
        }
        Square& square =
            squares[static_cast<std::size_t>(v) * static_cast<std::size_t>(map_.width) +
                    static_cast<std::size_t>(u)];
        if (i == 0 || !square.main) {
            square = {static_cast<int>(index), i == 0, tile->squares[i].accessible};
        }
    }
}

void MapDocument::updateSquares() {
    ++revision_;
    const std::size_t count =
        static_cast<std::size_t>(map_.width) * static_cast<std::size_t>(map_.height);
    ground_.assign(count, {});
    scenery_.assign(count, {});
    for (std::size_t i = 0; i < map_.objects.size(); ++i) {
        cover(i);
    }
}

} // namespace zg::editor
