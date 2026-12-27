// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window of the map editor: menus, palette, map and mouse.
#pragma once

#include "MapCanvas.h"
#include "MapDocument.h"
#include "MapScene.h"
#include "TileCatalog.h"

#include <SDL3/SDL.h>

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

struct ImVec2;

namespace zg::editor {

enum class Tool { Select, Place, Erase };

class EditorWindow {
  public:
    // All three must outlive the editor.
    EditorWindow(SDL_Window* window, SDL_Renderer* renderer, const TileCatalog& catalog);
    ~EditorWindow();
    EditorWindow(const EditorWindow&) = delete;
    EditorWindow& operator=(const EditorWindow&) = delete;

    void handleEvent(const SDL_Event& event);
    void frame(); // draws everything, ready for SDL_RenderPresent
    bool finished() const { return finished_; }

    void open(const std::filesystem::path& path); // without asking what to do with the changes

    // For the tests.
    const MapDocument& document() const { return document_; }
    const std::string& message() const { return message_; }
    void choose(Tool tool, const Tile* tile = nullptr);
    void look(double u, double v, double zoom);    // the square in the middle of the map
    SDL_FPoint onScreen(double u, double v) const; // in points
    // Writes a copy of the map for the game, and what the game must be started with.
    bool prepareTest(std::vector<std::string>& arguments);

  private:
    enum class Dialog { None, New, Open, SaveAs, Unsaved, Help };
    struct Square {
        int u = 0;
        int v = 0;
        bool operator==(const Square&) const = default;
    };
    struct MapEntry {
        std::string name;
        std::filesystem::path path;
    };

    void drawMenus();
    void drawTools();
    void drawPalette();
    void drawTiles(Layer layer);
    void drawProperties();
    void drawStatus();
    void drawMap();
    void drawOverlays();
    void drawDialogs();
    void drawNew();
    void drawOpen();
    void drawSaveAs();
    void drawUnsaved();
    void shortcuts();

    void useMouse(bool hovered);
    void apply(Square square, bool dragging);
    void placeAt(Square square, bool dragging);
    std::optional<std::size_t> objectUnderMouse() const;
    void zoomAt(SDL_FPoint point, double zoom);
    void centre();
    Point mapPoint(SDL_FPoint screen) const; // pixel of the map
    ImVec2 screenPoint(double u, double v) const;

    void show(Dialog dialog);
    void ifSaved(std::function<void()> action); // asks first when there are changes
    void afterLoading(const std::filesystem::path& path);
    void listMaps();
    bool save();
    bool saveTo(const std::filesystem::path& path);
    void removeSelection();
    void undo();
    void redo();
    void tryMap();
    std::optional<Square> startSquare() const;
    void tell(std::string message) { message_ = std::move(message); }

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    const TileCatalog& catalog_;
    MapDocument document_;
    std::filesystem::path path_; // empty for a new map or one of the game
    MapCanvas canvas_;
    Scene scene_;
    unsigned sceneRevision_ = 0;

    // The part of the window for the map, in points, and what it shows.
    SDL_FRect area_{0, 0, 1, 1};
    Point corner_; // pixel of the map at the top left
    double zoom_ = 1;
    double pinch_ = 1; // gesture on a trackpad since the last frame
    bool centring_ = true;

    Tool tool_ = Tool::Select;
    Layer layer_ = Layer::Scenery;
    std::array<const Tile*, 2> tiles_{}; // chosen for the ground, then for the scenery
    bool showGround_ = true;
    bool showScenery_ = true;
    bool showGrid_ = false;
    bool showBlocked_ = false;
    bool replaceGround_ = true;
    std::array<char, 32> filter_{};

    std::optional<std::size_t> selected_;
    std::optional<Square> pressed_; // where the button of the mouse went down
    Square last_;                   // last square of the stroke
    Square mouse_;
    bool mouseOnMap_ = false;

    Dialog dialog_ = Dialog::None;
    bool dialogOpening_ = false;
    std::string dialogError_;
    std::array<char, 32> name_{};
    int newWidth_ = 60;
    int newHeight_ = 60;
    bool newGrass_ = true;
    bool overwrite_ = false; // the name is taken: the button now says "Remplacer"
    std::vector<MapEntry> ownMaps_;
    std::vector<MapEntry> gameMaps_;
    std::function<void()> afterSaving_;

    std::string message_;
    std::string title_;
    SDL_Process* game_ = nullptr;
    bool finished_ = false;
};

} // namespace zg::editor
