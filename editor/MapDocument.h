// SPDX-License-Identifier: GPL-3.0-or-later
//
// The map being edited: what can be done to it, and undone.
#pragma once

#include "MapFile.h"
#include "TileCatalog.h"

#include <cstddef>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zg::editor {

enum class PlaceMode {
    Free,    // only where nothing is
    Overlap, // may cover a part of another object
    Replace, // first removes the objects of the same layer it would touch
};

// The rules of the original editor (TMapView::FormClick).
enum class Placement {
    Free,
    Overlaps, // covers a part of another object: allowed when asked for
    Occupied, // the square is the main one of another object
    Outside,  // a part of the tile would be outside of the map
};

class MapDocument {
  public:
    // The catalog must outlive the document.
    explicit MapDocument(const TileCatalog& catalog) : catalog_(catalog) {}

    // Both replace the current map, and forget what could be undone. False: nothing changed.
    bool create(std::string_view name, int width, int height, std::string& error);
    bool open(const std::filesystem::path& path, std::string& error);

    // Writes the .niv, the .ini with the characters, and the .LiL when the current one does not
    // list every tile of the map.
    bool save(const std::filesystem::path& path, std::string& error);
    // Same, but the document stays as it is: neither renamed nor marked as saved.
    bool saveCopy(const std::filesystem::path& path, std::string& error) const;

    const MapFile& map() const { return map_; }

    Placement placement(const Tile& tile, int u, int v) const;
    // True when the tile was placed. The new object is the last one of the map.
    bool place(const Tile& tile, int u, int v, PlaceMode mode = PlaceMode::Free);
    // Keeps the ID and the script of the object, and its rank in the map.
    bool move(std::size_t object, int u, int v, bool overlap = false);
    void remove(std::size_t object);
    // Places the tile wherever nothing is. Returns how many times.
    int fill(const Tile& tile);
    // The object that covers the square, as the game sees it.
    std::optional<std::size_t> objectAt(Layer layer, int u, int v) const;
    // True when the square is the main one of the object that covers it.
    bool isMain(Layer layer, int u, int v) const;
    bool inside(int u, int v) const;
    // True when the hero can walk there.
    bool accessible(int u, int v) const;

    // The hero, at most once, and the others: one for each square, where one can walk. False:
    // nothing changed. Placing the hero moves them.
    bool placeCharacter(CharacterKind kind, int u, int v);
    bool moveCharacter(std::size_t character, int u, int v);
    void removeCharacter(std::size_t character);
    std::optional<std::size_t> characterAt(int u, int v) const;
    std::optional<std::size_t> hero() const;

    // The zones, and what they trigger. The IDs, by which the game knows them, are chosen here.
    // Returns the index of the new zone, the last one.
    std::size_t addZone(GroundZone zone);
    // Its shape, its place and its name: the ID and the objects stay the same.
    void changeZone(std::size_t zone, const GroundZone& to);
    void removeZone(std::size_t zone);
    // The smallest one over this point, in squares.
    std::optional<std::size_t> zoneAt(double u, double v) const;
    // The object is told when someone walks in the zone. False: it already is.
    bool link(std::size_t zone, std::size_t object);
    void unlink(std::size_t zone, int objectId);
    // What the object does: see Scripts.h. 0: nothing.
    void setScript(std::size_t object, int script);
    std::optional<std::size_t> objectWithId(int id) const; // chosen, not given by the game
    std::vector<std::size_t> zonesOf(std::size_t object) const;

    // What is done between the two is undone at once: a stroke of the brush.
    void beginStroke();
    void endStroke();
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo();
    void redo();

    // True when the map differs from its file.
    bool modified() const { return !(map_ == saved_); }
    // Another value after each change: what is drawn from the map must be computed again.
    unsigned revision() const { return revision_; }

  private:
    struct Square {
        int object = -1;
        bool main = false;
        bool accessible = true;
    };

    bool write(MapFile& map, const std::filesystem::path& path, std::string& error) const;
    Placement placement(const Tile& tile, Layer layer, int u, int v) const;
    const Square& square(Layer layer, int u, int v) const;
    void replace(MapFile map);
    void remember();
    void restore(std::deque<MapFile>& from, std::deque<MapFile>& to);
    void cover(std::size_t object);
    void erase(std::size_t object);
    void adoptZoneIds();
    void updateSquares();

    const TileCatalog& catalog_;
    MapFile map_;
    MapFile saved_;
    std::vector<Square> ground_;
    std::vector<Square> scenery_;
    std::deque<MapFile> undo_;
    std::deque<MapFile> redo_;
    unsigned revision_ = 0;
    bool inStroke_ = false;
    bool strokeRemembered_ = false;
};

// A map is named after its file. The game keeps 14 characters, and its files are looked for on
// three systems: letters without accents, digits, - and _.
bool validMapName(std::string_view name);

} // namespace zg::editor
