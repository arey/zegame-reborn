// SPDX-License-Identifier: GPL-3.0-or-later
//
// The core of the map editor: files, tiles, changes and undo.
#include "game_session.h"

#include "EditorWindow.h"
#include "LevelChange.h"
#include "LevelLibrary.h"
#include "MapCanvas.h"
#include "MapDocument.h"
#include "SoftwareSurface.h"
#include "TileCatalog.h"

#include <catch2/catch_test_macros.hpp>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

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
    CHECK_FALSE(document.place(wide, 10, 10, PlaceMode::Overlap));
    for (const Tile::Square& square : wide.squares) {
        CHECK(document.objectAt(Layer::Scenery, 10 + square.u, 10 + square.v) == 0);
    }
    // Next to it, one object covers a part of the other: only when asked for.
    const int u = 10 + wide.squares[1].u;
    const int v = 10 + wide.squares[1].v;
    CHECK(document.placement(wide, u, v) == Placement::Overlaps);
    CHECK_FALSE(document.place(wide, u, v));
    CHECK(document.place(wide, u, v, PlaceMode::Overlap));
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

TEST_CASE("Objects move, and the ground is filled and replaced", "[editor]") {
    ZG_NEED_GAME_DATA();
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.create("test", 20, 20, error));
    const Tile& square = tile("1tilesolherb");
    const Tile& wide = tile("solherblo");
    CHECK(document.fill(square) == 400);
    CHECK(document.fill(square) == 0);
    CHECK_FALSE(document.place(wide, 10, 10));
    REQUIRE(document.place(wide, 10, 10, PlaceMode::Replace));
    const std::size_t replaced = wide.squares.size();
    CHECK(document.map().objects.size() == 400 - replaced + 1);
    for (const Tile::Square& part : wide.squares) {
        const auto object = document.objectAt(Layer::Ground, 10 + part.u, 10 + part.v);
        REQUIRE(object.has_value());
        CHECK(document.map().objects[*object].tile == wide.number);
    }
    document.undo();
    CHECK(document.map().objects.size() == 400);

    // An object may overlap its own old place, but not another one.
    const Tile& stone = tile("caillou1");
    const Tile& building = wideTile();
    REQUIRE(document.place(building, 10, 10));
    REQUIRE(document.place(stone, 1, 18));
    const std::size_t moved = document.map().objects.size() - 2;
    const Tile::Square& next = building.squares[1];
    CHECK(document.move(moved, 10 + next.u, 10 + next.v));
    CHECK_FALSE(document.move(moved + 1, 10 + next.u, 10 + next.v));
    CHECK_FALSE(document.move(moved + 1, -1, 0));
    CHECK(document.map().objects[moved + 1].u == 1);
    CHECK_FALSE(document.accessible(20, 0));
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

TEST_CASE("The editor draws the maps as the game does", "[editor]") {
    ZG_NEED_GAME_DATA();
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.open(kLevels / "new.niv", error));
    const Scene scene = buildScene(document, gameTiles());

    SDL_Surface* picture = SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(picture);
    REQUIRE(renderer != nullptr);
    {
        MapCanvas canvas(renderer);
        zg::test::Session session("New.niv", 1, false);
        zg::startAt(99, 99); // out of the pictures
        MapCanvas::Options withoutCharacters;
        withoutCharacters.characters = false;
        // Fields, machines and rocks, houses, and the edge of the map.
        for (const auto& [u, v] : {std::pair(20, 30), std::pair(60, 25), std::pair(45, 75),
                                   std::pair(80, 20), std::pair(0, 50)}) {
            INFO(u << ", " << v);
            const Point middle = toPixels(u, v);
            ViewMap->OldScreenX = ViewMap->ScreenX = static_cast<int>(middle.x) - 320;
            ViewMap->OldScreenY = ViewMap->ScreenY = static_cast<int>(middle.y) - 240;
            ViewMap->BlitMode = RECALCULE;
            ViewMap->AfficheViewCamera();
            canvas.draw(scene, SDL_FRect{0, 0, 640, 480}, Point{middle.x - 320, middle.y - 240}, 1,
                        withoutCharacters);
            SDL_FlushRenderer(renderer);

            const zg::SoftwareSurface& expected = *zg::surfaceOf(DS->pDDSBack);
            // The game draws the ground in the order it meets it from the corner of the screen:
            // near the edges, two tiles that overlap may be the other way round.
            int different = 0;
            for (int y = 60; y < 480; ++y) {
                const auto* line = reinterpret_cast<const std::uint32_t*>(
                    static_cast<const std::uint8_t*>(picture->pixels) + y * picture->pitch);
                for (int x = 100; x < 540; ++x) {
                    const std::uint32_t a = line[x];
                    const std::uint32_t b = expected.row(y)[x];
                    for (const int shift : {0, 8, 16}) { // the shadows are rounded otherwise
                        const int gap = static_cast<int>(a >> shift & 0xFF) -
                                        static_cast<int>(b >> shift & 0xFF);
                        if (gap < -2 || gap > 2) {
                            ++different;
                            break;
                        }
                    }
                }
            }
            CHECK(different == 0);
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(picture);
}

namespace {

// The window of the editor, with a mouse and without a display.
struct Editor {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    std::unique_ptr<EditorWindow> editor;

    Editor() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
        REQUIRE(SDL_CreateWindowAndRenderer("test", 1000, 700, 0, &window, &renderer));
        editor = std::make_unique<EditorWindow>(window, renderer, gameTiles());
    }
    ~Editor() {
        editor.reset();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    void frames(int count = 2) {
        for (int i = 0; i < count; ++i) {
            editor->frame();
        }
    }
    void move(double u, double v) {
        const SDL_FPoint at = editor->onScreen(u + 0.5, v + 0.5);
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = SDL_GetWindowID(window);
        event.motion.x = at.x;
        event.motion.y = at.y;
        editor->handleEvent(event);
        frames();
    }
    void button(bool down) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = SDL_GetWindowID(window);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = down;
        editor->handleEvent(event);
        frames();
    }
    void drag(double u, double v, double toU, double toV) {
        move(u, v);
        button(true);
        move(toU, toV);
        button(false);
    }
    void key(SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE) {
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = SDL_GetWindowID(window);
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = down ? mod : SDL_KMOD_NONE;
            event.key.down = down;
            editor->handleEvent(event);
            frames();
        }
    }
};

} // namespace

TEST_CASE("The mouse places, moves and removes objects", "[editor]") {
    ZG_NEED_GAME_DATA();
    Folder folder("window");
    MapDocument empty(gameTiles());
    std::string error;
    REQUIRE(empty.create("essai", 30, 30, error));
    REQUIRE(empty.save(folder.path / "essai.niv", error));

    Editor ui;
    ui.editor->open(folder.path / "essai.niv");
    ui.frames();
    ui.editor->look(15, 15, 1);
    const MapDocument& document = ui.editor->document();
    const Tile& ground = tile("1tilesolherb"); // one square
    REQUIRE(ground.squares.size() == 1);

    // A stroke of the brush, even too fast to stop on each square.
    ui.editor->choose(Tool::Place, &ground);
    ui.drag(12, 15, 18, 15);
    CHECK(document.map().objects.size() == 7);
    CHECK(document.objectAt(Layer::Ground, 15, 15).has_value());

    ui.editor->choose(Tool::Place, &tile("caillou1"));
    ui.drag(14, 14, 14, 14);
    REQUIRE(document.map().objects.size() == 8);
    CHECK(document.map().objects[7].u == 14);
    ui.drag(14, 14, 14, 14); // the square is taken
    CHECK(document.map().objects.size() == 8);
    CHECK_FALSE(ui.editor->message().empty());

    ui.editor->choose(Tool::Select);
    ui.drag(14, 14, 16, 17);
    CHECK(document.map().objects[7].u == 16);
    CHECK(document.map().objects[7].v == 17);
    CHECK_FALSE(document.objectAt(Layer::Scenery, 14, 14).has_value());

    ui.key(SDLK_Z, SDL_KMOD_LCTRL);
#ifndef __APPLE__ // Cmd there
    CHECK(document.map().objects[7].u == 14);
    ui.key(SDLK_Z, SDL_KMOD_LCTRL);
    CHECK(document.map().objects.size() == 7);
    ui.key(SDLK_Z, SDL_KMOD_LCTRL);
    CHECK(document.map().objects.empty()); // the whole stroke
    CHECK_FALSE(document.modified());
#endif
}

TEST_CASE("The window is whole on a screen with two pixels per point", "[editor]") {
    ZG_NEED_GAME_DATA();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    REQUIRE(SDL_CreateWindowAndRenderer("test", 2560, 1600, 0, &window, &renderer));
    {
        EditorWindow editor(window, renderer, gameTiles());
        // The dummy screen has one pixel per point: ImGui is told otherwise at each frame.
        ImGuiContextHook retina;
        retina.Type = ImGuiContextHookType_NewFramePre;
        retina.Callback = [](ImGuiContext*, ImGuiContextHook*) {
            ImGui::GetIO().DisplaySize = ImVec2(1280, 800);
            ImGui::GetIO().DisplayFramebufferScale = ImVec2(2, 2);
        };
        ImGui::AddContextHook(ImGui::GetCurrentContext(), &retina);
        editor.open(kLevels / "new.niv");
        for (int i = 0; i < 4; ++i) {
            editor.frame();
        }
        SDL_Surface* picture = SDL_RenderReadPixels(renderer, nullptr);
        REQUIRE(picture != nullptr);
        SDL_SavePNG(picture, (fs::path(ZG_RENDER_DIR) / "editor_retina.png").string().c_str());
        const auto colours = [&](int left, int top, int width, int height) {
            std::set<std::uint32_t> found;
            for (int y = top; y < top + height; ++y) {
                for (int x = left; x < left + width; ++x) {
                    Uint8 r = 0;
                    Uint8 g = 0;
                    Uint8 b = 0;
                    SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, nullptr);
                    found.insert(static_cast<std::uint32_t>(r << 16 | g << 8 | b));
                }
            }
            return found.size();
        };
        CHECK(colours(0, 60, 1000, 50) > 20);      // tools
        CHECK(colours(800, 700, 200, 200) > 100);  // map
        CHECK(colours(1920, 250, 550, 200) > 100); // pictures of the palette
        CHECK(colours(1910, 1210, 400, 100) > 10); // properties
        CHECK(colours(0, 1545, 900, 50) > 10);     // status
        SDL_DestroySurface(picture);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

TEST_CASE("The game tries the map of the editor", "[editor]") {
    ZG_NEED_GAME_DATA();
    Folder folder("try");
    const fs::path settings = zg::configFolder();
    zg::setConfigFolder(folder.path);
    {
        std::vector<std::string> arguments;
        {
            Editor ui;
            ui.editor->open(kLevels / "big.niv");
            ui.frames();
            ui.editor->look(20, 30, 1);
            REQUIRE(ui.editor->prepareTest(arguments));
            CHECK(ui.editor->document().map().name.str() == "big");
        }
        CHECK(std::ranges::count(arguments, "_essai.niv") == 1);
        CHECK(fs::exists(folder.path / "Levels" / "_essai.LiL"));
        // The game finds the map in the folder of the player, with its tiles.
        zg::test::Session session("_essai.niv", 1, true);
        zg::startAt(20, 30);
        session.run(5);
        CHECK(MapNiveau->NivWidth > 30);
        CHECK(DULib->getTileDecors(tile("solherblo").number) != nullptr);
    }
    {
        // A small map: the characters that the scripts add on every map are outside of it.
        MapDocument small(gameTiles());
        std::string error;
        REQUIRE(small.create("petite", 8, 8, error));
        small.fill(tile("1tilesolherb"));
        REQUIRE(small.save(folder.path / "Levels" / "petite.niv", error));
        zg::test::Session session("petite.niv", 1, true);
        zg::startAt(4, 4);
        session.run(60);
        for (const SDL_Scancode arrow :
             {SDL_SCANCODE_UP, SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT}) {
            session.press(arrow, 60);
        }
        CHECK(Hero->PersoNivU >= 0);
        CHECK(Hero->PersoNivU < 8);
        CHECK(Hero->PersoNivV >= 0);
        CHECK(Hero->PersoNivV < 8);
    }
    zg::setConfigFolder(settings);
}

TEST_CASE("The file of the characters is read and written", "[editor]") {
    using zg::CharacterKind;
    const std::vector<zg::MapCharacter> characters{
        {CharacterKind::Hero, 12, 30},  {CharacterKind::Ogre, 5, 6},
        {CharacterKind::Ogre, 7, 6},    {CharacterKind::Monk, 0, 1},
        {CharacterKind::Dwarf, 1, 0},   {CharacterKind::Woodcutter, 2, 2},
        {CharacterKind::Renegade, 3, 3}};
    CHECK(zg::decodeCharacters(zg::encodeCharacters(characters)) == characters);
    CHECK(zg::decodeCharacters("[Personnages]\r\n heros = 1 , 2 \r\nHeros=3,4\r\n"
                               "Dragon=1,1\r\nOgre=x,2\r\nOgre=2\r\n;Ogre=1,1\r\n,=\r\nOgre=9,8") ==
          std::vector<zg::MapCharacter>{{CharacterKind::Hero, 1, 2}, {CharacterKind::Ogre, 9, 8}});
    CHECK(zg::decodeCharacters("").empty());
}

TEST_CASE("The characters are placed one for each free square", "[editor]") {
    ZG_NEED_GAME_DATA();
    using zg::CharacterKind;
    Folder folder("characters");
    MapDocument document(gameTiles());
    std::string error;
    REQUIRE(document.create("gens", 20, 20, error));
    const Tile& wall = wideTile();
    REQUIRE_FALSE(wall.squares.front().accessible);
    REQUIRE(document.place(wall, 10, 10));

    CHECK_FALSE(document.placeCharacter(CharacterKind::Hero, 10, 10));
    CHECK_FALSE(document.placeCharacter(CharacterKind::Hero, 20, 0));
    CHECK(document.placeCharacter(CharacterKind::Hero, 1, 1));
    CHECK(document.placeCharacter(CharacterKind::Ogre, 2, 1));
    CHECK_FALSE(document.placeCharacter(CharacterKind::Monk, 2, 1));
    CHECK(document.placeCharacter(CharacterKind::Hero, 3, 1)); // moves
    REQUIRE(document.map().characters.size() == 2);
    CHECK(document.map().characters[*document.hero()].u == 3);
    CHECK(document.moveCharacter(1, 4, 4));
    CHECK_FALSE(document.moveCharacter(1, 3, 1));
    REQUIRE(document.save(folder.path / "gens.niv", error));
    CHECK_FALSE(document.modified());

    MapDocument again(gameTiles());
    REQUIRE(again.open(folder.path / "gens.niv", error));
    CHECK(again.map().characters == document.map().characters);

    document.removeCharacter(0);
    CHECK_FALSE(document.hero().has_value());
    CHECK(document.modified());
    document.undo();
    CHECK(document.hero().has_value());
    CHECK_FALSE(document.modified());

    // The copy of a map of the game starts with those that the game puts there.
    REQUIRE(again.open(kLevels / "new.niv", error));
    CHECK(again.map().characters.size() == 6);
    CHECK_FALSE(again.modified());
}

TEST_CASE("The editor shows the characters as the game does", "[editor]") {
    ZG_NEED_GAME_DATA();
    zg::test::Session session("big.niv", 1, false);
    const std::array models{0, 1, 3, 4, 4, 2}; // in the order of CharacterKind
    for (std::size_t i = 0; i < models.size(); ++i) {
        const Tile& tile = gameTiles().characters()[i];
        CAPTURE(tile.name);
        Personnage character(models[i]);
        if (tile.number == static_cast<int>(zg::CharacterKind::Ogre)) {
            character.peSprNumLib = 96; // standing, once it has moved
        } else if (tile.number == static_cast<int>(zg::CharacterKind::Hero)) {
            character.peSprNumLib = 448;
        } else if (tile.number == static_cast<int>(zg::CharacterKind::Dwarf)) {
            character.peSprNumLib = 20;
        }
        const SpriteTile& sprite =
            *character.ModelePerso->STLPersonnage->SprIndex[character.peSprNumLib];
        REQUIRE(tile.width == sprite.Width);
        REQUIRE(tile.height == sprite.Height);
        CHECK(tile.originX == character.GravSolX());
        CHECK(tile.originY + ISO_HEIGHT_HALF == character.GravSolY());
        const zg::SoftwareSurface& frame = *zg::surfaceOf(sprite.pFrame);
        int wrong = 0;
        int drawn = 0;
        for (int y = 0; y < tile.height; ++y) {
            for (int x = 0; x < tile.width; ++x) {
                const std::uint32_t pixel =
                    tile.pixels[static_cast<std::size_t>(y * tile.width + x)];
                if (pixel >> 24 == 0xFF) {
                    ++drawn;
                    wrong += (frame.row(static_cast<int>(sprite.SrcRect.top) +
                                        y)[static_cast<int>(sprite.SrcRect.left) + x] &
                              0xFFFFFF) != (pixel & 0xFFFFFF);
                }
            }
        }
        CHECK(drawn > 300);
        CHECK(wrong == 0);
    }
}

TEST_CASE("A map of the player has its own characters", "[editor]") {
    ZG_NEED_GAME_DATA();
    using zg::CharacterKind;
    Folder folder("own");
    const fs::path settings = zg::configFolder();
    zg::setConfigFolder(folder.path);
    fs::create_directories(folder.path / "Levels");
    const Tile& wall = wideTile();
    {
        MapDocument document(gameTiles());
        std::string error;
        REQUIRE(document.create("Mienne", 30, 30, error));
        REQUIRE(document.placeCharacter(CharacterKind::Hero, 12, 5));
        REQUIRE(document.placeCharacter(CharacterKind::Ogre, 20, 20));
        REQUIRE(document.placeCharacter(CharacterKind::Woodcutter, 25, 6));
        REQUIRE(document.save(folder.path / "Levels" / "Mienne.niv", error));
        document.removeCharacter(0);
        document.removeCharacter(0);
        document.removeCharacter(0);
        REQUIRE(document.save(folder.path / "Levels" / "vide.niv", error));
        fs::remove(folder.path / "Levels" / "vide.ini"); // as before the characters were saved
        // Someone built a wall where the hero starts.
        REQUIRE(document.placeCharacter(CharacterKind::Hero, 15, 15));
        REQUIRE(document.place(wall, 15, 15));
        REQUIRE(document.save(folder.path / "Levels" / "mur.niv", error));
    }
    const auto levels = zg::levelsIn(zg::playerLevelsFolder());
    REQUIRE(levels.size() == 3);
    CHECK(levels[0].name == "Mienne");
    {
        zg::test::Session session("Mienne.niv", 1);
        CHECK(Hero->peU == 12);
        CHECK(Hero->peV == 5);
        session.run(60);
        REQUIRE(LGP.getCharacterCount() == 3); // no script added others
        CHECK(LGP.getPersoAtIndex(1)->ModelePersoType == 1);
        CHECK(LGP.getPersoAtIndex(2)->peU == 25);

        zg::changeLevel("vide.niv");
        FlipRefresh->RefreshFixed = FALSE;
        session.run(5);
        CHECK(LGP.getCharacterCount() == 1);
        CHECK(Hero->peU == 8);
        CHECK(Hero->peV == 7);

        zg::changeLevel("mur.niv");
        FlipRefresh->RefreshFixed = FALSE;
        CHECK(MapNiveau->PrincEtage->LayerDecors->Carte[Hero->peU][Hero->peV].isAccessible());
        CHECK(std::abs(Hero->peU - 15) + std::abs(Hero->peV - 15) < 10);

        zg::changeLevel("New.niv"); // as ever
        FlipRefresh->RefreshFixed = FALSE;
        session.run(5);
        CHECK(LGP.getCharacterCount() == 6);
        CHECK(Hero->peU == 53);
    }
    zg::setConfigFolder(settings);
}

TEST_CASE("The mouse places, moves and removes the characters", "[editor]") {
    ZG_NEED_GAME_DATA();
    using zg::CharacterKind;
    Folder folder("mouse_characters");
    const fs::path settings = zg::configFolder();
    zg::setConfigFolder(folder.path);
    {
        MapDocument empty(gameTiles());
        std::string error;
        REQUIRE(empty.create("essai", 30, 30, error));
        REQUIRE(empty.save(folder.path / "essai.niv", error));
        Editor ui;
        ui.editor->open(folder.path / "essai.niv");
        ui.frames();
        ui.editor->look(15, 15, 1);
        const MapDocument& document = ui.editor->document();
        std::vector<std::string> arguments;
        REQUIRE(ui.editor->prepareTest(arguments));
        CHECK(std::ranges::count(arguments, "--start") == 1); // no hero yet

        ui.editor->choose(Tool::Place, &gameTiles().character(CharacterKind::Hero));
        ui.drag(13, 13, 13, 13);
        ui.editor->choose(Tool::Place, &gameTiles().character(CharacterKind::Ogre));
        ui.drag(17, 15, 19, 15); // only one
        REQUIRE(document.map().characters.size() == 2);
        CHECK(document.map().characters[1] == zg::MapCharacter{CharacterKind::Ogre, 17, 15});
        ui.drag(13, 13, 13, 13);
        CHECK(document.map().characters.size() == 2);
        CHECK_FALSE(ui.editor->message().empty());

        ui.editor->choose(Tool::Select);
        ui.drag(17, 15, 18, 18);
        CHECK(document.map().characters[1] == zg::MapCharacter{CharacterKind::Ogre, 18, 18});
        REQUIRE(ui.editor->prepareTest(arguments));
        CHECK(std::ranges::count(arguments, "--start") == 0);
        CHECK(zg::readCharacters(folder.path / "Levels" / "_essai.niv") ==
              document.map().characters);
        REQUIRE(ui.editor->prepareTest(arguments, true));
        CHECK(std::ranges::count(arguments, "--start") == 1);

        ui.editor->choose(Tool::Erase);
        ui.drag(18, 18, 18, 18);
        CHECK(document.map().characters.size() == 1);
        CHECK(document.map().objects.empty());
    }
    zg::setConfigFolder(settings);
}
