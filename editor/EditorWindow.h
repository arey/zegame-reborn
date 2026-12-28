// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window of the map editor: menus, palette, map and mouse.
#pragma once

#include "LevelChange.h"
#include "MapCanvas.h"
#include "MapChecks.h"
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
    bool modified() const { return document_.modified(); }

    void open(const std::filesystem::path& path); // without asking what to do with the changes
    // Adds the maps of the folder to those of the player, and opens the only one.
    void importFrom(const std::filesystem::path& folder);

    // For the tests.
    const MapDocument& document() const { return document_; }
    const std::string& message() const { return message_; }
    void choose(Tool tool, const Tile* tile = nullptr);
    void chooseLayer(Layer layer);
    void chooseShape(GroundZone::Shape shape) { shape_ = shape; }
    std::optional<std::size_t> selected() const { return selected_; }
    void look(double u, double v, double zoom);    // the square in the middle of the map
    SDL_FPoint onScreen(double u, double v) const; // in points
    // Writes a copy of the map for the game, and what the game must be started with. The hero
    // starts on their square, or in the middle of the view when asked for or when they have none.
    bool prepareTest(std::vector<std::string>& arguments, bool here = false);

  private:
    enum class Dialog { None, New, Open, SaveAs, Unsaved, Checks, Help };
    struct Square {
        int u = 0;
        int v = 0;
        bool operator==(const Square&) const = default;
    };

    void drawMenus();
    void drawTools();
    void drawPalette();
    void drawTiles(Layer layer);
    bool drawTile(const Tile& tile, bool chosen); // true when clicked
    void drawCharacters();
    void drawZones();
    void drawProperties();
    void drawObject();
    void drawZone();
    void drawMapSummary();
    float propertiesHeight() const;
    void drawStatus();
    void drawMap();
    void drawOverlays();
    void drawZoneShapes();
    void drawShape(const GroundZone& zone, unsigned line, unsigned inside, float thickness);
    void drawDialogs();
    void drawNew();
    void drawOpen();
    void drawSaveAs();
    void drawUnsaved();
    void drawChecks();
    void shortcuts();

    void useMouse(bool hovered);
    void useZones(bool clicked);
    std::optional<GroundZone> draft() const;                  // what releasing the button would do
    std::vector<Point> handles(const GroundZone& zone) const; // in squares
    void drawZoneFor(std::size_t object);                     // the next zone drawn is linked to it
    void linkUnderMouse();
    void go(Layer layer, std::size_t item); // shows and selects it
    const std::vector<Problem>& problems();
    void apply(Square square, bool dragging);
    void placeAt(Square square, bool dragging);
    // Objects or characters: what is chosen with layer_, and what the tools touch.
    const Tile* brush() const {
        return layer_ == Layer::Zones ? nullptr : tiles_[static_cast<std::size_t>(layer_) - 1];
    }
    const Tile* tileOf(std::size_t item) const;
    Square squareOf(std::size_t item) const;
    void removeItem(std::size_t item);
    std::optional<std::size_t> itemUnderMouse(Layer layer) const;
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
#ifdef __EMSCRIPTEN__
    void download();
#endif
    void removeSelection();
    void undo();
    void redo();
    void tryMap(bool here = false);
    void startTest(bool here);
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
    char zoomKey_ = 0; // +, -, 1 or 0, pressed since the last frame
    double pinch_ = 1; // gesture on a trackpad since the last frame
    bool centring_ = true;

    Tool tool_ = Tool::Select;
    Layer layer_ = Layer::Scenery;
    std::array<const Tile*, 3> tiles_{}; // chosen in each layer
    bool showGround_ = true;
    bool showScenery_ = true;
    bool showCharacters_ = true;
    bool showZones_ = true;
    bool showGrid_ = false;
    bool showBlocked_ = false;
    bool replaceGround_ = true;
    std::array<char, 32> filter_{};

    std::optional<std::size_t> selected_; // index in the objects, the characters or the zones
    std::optional<Square> pressed_;       // where the button of the mouse went down
    Square last_;                         // last square of the stroke
    Square mouse_;
    bool mouseOnMap_ = false;
    Point spot_; // the mouse, in squares

    GroundZone::Shape shape_ = GroundZone::Shape::Rectangle; // of the next zone
    std::optional<std::size_t> handle_;                      // the one being dragged
    std::optional<std::size_t> linkTo_; // the object that waits for its zone to be drawn
    bool linking_ = false;              // the next click links an object to the selected zone
    std::array<char, 128> zoneName_{};
    std::optional<std::size_t> namedZone_; // the one zoneName_ is of

    std::vector<Problem> problems_;
    std::optional<unsigned> problemsRevision_;
    std::optional<bool> testing_; // the test that waits for the answer about them: here or not

    Dialog dialog_ = Dialog::None;
    bool dialogOpening_ = false;
    std::string dialogError_;
    std::array<char, 32> name_{};
    int newWidth_ = 60;
    int newHeight_ = 60;
    bool newGrass_ = true;
    bool overwrite_ = false; // the name is taken: the button now says "Remplacer"
    std::vector<LevelFile> ownMaps_;
    std::vector<LevelFile> gameMaps_;
    std::function<void()> afterSaving_;

    std::string message_;
    std::string title_;
    SDL_Process* game_ = nullptr;
    bool finished_ = false;
};

} // namespace zg::editor
