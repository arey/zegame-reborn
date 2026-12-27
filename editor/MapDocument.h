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

    // Writes the .niv, and the .LiL when the current one does not list every tile of the map.
    bool save(const std::filesystem::path& path, std::string& error);

    const MapFile& map() const { return map_; }

    Placement placement(const Tile& tile, int u, int v) const;
    // True when the tile was placed. The new object is the last one of the map.
    bool place(const Tile& tile, int u, int v, bool overlap = false);
    void remove(std::size_t object);
    // The object that covers the square, as the game sees it.
    std::optional<std::size_t> objectAt(Layer layer, int u, int v) const;

    // What is done between the two is undone at once: a stroke of the brush.
    void beginStroke();
    void endStroke();
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo();
    void redo();

    // True when the map differs from its file.
    bool modified() const { return !(map_ == saved_); }

  private:
    struct Square {
        int object = -1;
        bool main = false;
    };

    bool inside(int u, int v) const;
    const Square& square(Layer layer, int u, int v) const;
    void replace(MapFile map);
    void remember();
    void restore(std::deque<MapFile>& from, std::deque<MapFile>& to);
    void cover(std::size_t object);
    void updateSquares();

    const TileCatalog& catalog_;
    MapFile map_;
    MapFile saved_;
    std::vector<Square> ground_;
    std::vector<Square> scenery_;
    std::deque<MapFile> undo_;
    std::deque<MapFile> redo_;
    bool inStroke_ = false;
    bool strokeRemembered_ = false;
};

// A map is named after its file. The game keeps 14 characters, and its files are looked for on
// three systems: letters without accents, digits, - and _.
bool validMapName(std::string_view name);

} // namespace zg::editor
