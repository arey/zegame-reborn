// SPDX-License-Identifier: GPL-3.0-or-later
//
// ZeGame executable: what ZeGame.cpp and ZeGameWnd.cpp did with MFC, on SDL3's main callbacks.
// The game runs at a fixed rate (33 frames per second unless the player changes it), whatever
// the display: each refresh shows the last frame, with the menu and texts drawn over it.
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "ZeNain.h" // first: the other engine headers need it

#include "AndroidData.h"
#include "Consts.h"
#include "D3DLib.h"
#include "FixedStep.h"
#include "Input.h"
#include "LevelChange.h"
#include "MapLib.h"
#include "Overlay.h"
#include "Programs.h"
#include "ScreenResize.h"
#include "Settings.h"
#include "SoftwareSurface.h"
#include "TouchControls.h"
#include "Video.h"
#include "ZeGameMain.h"
#include "game_files.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <algorithm>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr const char* kTitle = "ZeGame";

struct Options {
    std::string level;
    std::string data;
    std::string screenshot; // BMP of the last frame
    int windowed = -1;      // -1: as ZeGame.ini says
    int frameHeight = 0;    // 0: as ZeGame.ini says
    bool classic = false;
    bool demo = false;
    bool touch = false;                       // the touch controls: always on Android
    std::optional<std::pair<int, int>> start; // square of the hero: the map editor chooses it
    int frames = 0; // quit after that many frames; 0: run until the player leaves
};

// The window is not refreshed more often, when the display does not set the pace itself.
constexpr uint64_t kShortestRefresh = 4'000'000; // ns

struct App {
    Options options;
    zg::Settings settings;
    zg::Settings saved; // what ZeGame.ini says
    zg::FixedStep step;
    uint64_t lastRefresh = 0;
    int framesDone = 0;
    bool started = false;
    bool inactive = false; // the window lost the focus
    bool paused = false;   // by the window or by the menu
};

App app;

void printUsage() {
    SDL_Log("usage: zegame [options]\n"
            "  --windowed, --fullscreen  instead of what ZeGame.ini says\n"
            "  --4-3                     original 4:3 picture instead of a wide one\n"
            "  --height 480|540          height of the game picture\n"
            "  --level NAME              level to load, such as New.niv or big.niv\n"
            "  --start U,V               square where the hero starts\n"
            "  --demo                    the hero walks around on their own\n"
            "  --touch                   show the touch controls, always there on Android\n"
            "  --data DIR                folder of the .zgp files\n"
            "  --frames N                quit after N frames\n"
            "  --screenshot FILE.bmp     save what the window shows at the end\n"
            "  --editor [MAP.niv]        open the map editor instead of the game");
}

bool parseNumber(std::string_view text, int& value) {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && value > 0;
}

bool parseSquare(std::string_view text, int& value) {
    return text == "0" ? (value = 0, true) : parseNumber(text, value);
}

// False when an argument is not understood.
bool parseArguments(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        const char* value = i + 1 < argc ? argv[i + 1] : nullptr;
        if (name == "--windowed") {
            options.windowed = 1;
        } else if (name == "--fullscreen") {
            options.windowed = 0;
        } else if (name == "--4-3") {
            options.classic = true;
        } else if (name == "--demo") {
            options.demo = true;
        } else if (name == "--touch") {
            options.touch = true;
        } else if (name.starts_with("-psn_")) {
            continue; // added by the macOS Finder
        } else if (value == nullptr) {
            return false;
        } else if (name == "--level") {
            options.level = argv[++i];
        } else if (name == "--data") {
            options.data = argv[++i];
        } else if (name == "--screenshot") {
            options.screenshot = argv[++i];
        } else if (name == "--start") {
            const std::string_view square = argv[++i];
            const std::size_t comma = std::min(square.find(','), square.size() - 1);
            int u = 0;
            int v = 0;
            if (square.empty() || !parseSquare(square.substr(0, comma), u) ||
                !parseSquare(square.substr(comma + 1), v)) {
                return false;
            }
            options.start = {u, v};
        } else if (name == "--frames") {
            if (!parseNumber(argv[++i], options.frames)) {
                return false;
            }
        } else if (name == "--height") {
            if (!parseNumber(argv[++i], options.frameHeight) ||
                (options.frameHeight != 480 && options.frameHeight != 540)) {
                return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

SDL_AppResult fail(const std::string& message) {
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", message.c_str());
    if (app.options.frames == 0) { // nobody would click in an automated run
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, message.c_str(), nullptr);
    }
    return SDL_APP_FAILURE;
}

zg::video::WindowOptions windowOptions() {
    zg::video::WindowOptions window;
    window.title = kTitle;
    window.ratio = app.settings.classic ? zg::video::Ratio::Classic : zg::video::Ratio::Auto;
    window.frameHeight = app.settings.frameHeight;
    window.fullscreen = app.settings.fullscreen;
    return window;
}

// What the command line says, for this run only.
void applyArguments(zg::Settings& settings) {
    if (app.options.windowed >= 0) {
        settings.fullscreen = app.options.windowed == 0;
    }
    if (app.options.classic) {
        settings.classic = true;
    }
    if (app.options.frameHeight != 0) {
        settings.frameHeight = app.options.frameHeight;
    }
}

// Silences the game and stops its clock while the window is in the background or the menu is
// open, without undoing a pause of the player.
void updatePause() {
    const bool wanted = app.inactive || zg::overlay::menuOpen();
    if (wanted && !bGamePause) {
        bGamePause = true;
        app.paused = true;
        GamePaused();
    } else if (!wanted && app.paused) {
        bGamePause = false;
        app.paused = false;
        GamePaused();
    }
}

// A failure is reported once: the next change tries again.
void save() {
    if (!zg::saveSettings(app.settings, app.saved)) {
        SDL_Log("ZeGame: could not save the settings");
    }
    app.saved = app.settings;
}

// The window, from the last frame of the game and what is drawn over it.
void composeWindow() {
    zg::video::compose();
    zg::overlay::render(DS->Screen_Width, DS->Screen_Height);
}

bool saveScreenshot(const std::string& path) {
    composeWindow();
    SDL_Surface* picture = SDL_RenderReadPixels(zg::video::renderer(), nullptr);
    const bool saved = picture != nullptr && SDL_SaveBMP(picture, path.c_str());
    SDL_DestroySurface(picture);
    return saved;
}

// The AppImage has a single command for both programs: this one waits for the other.
SDL_AppResult runEditor(int argc, char** argv) {
    SDL_Process* editor = zg::startProgram(zg::Program::Editor, {argv + 2, argv + argc});
    if (editor == nullptr) {
        SDL_Log("ZeGame: no map editor: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    int status = 0;
    SDL_WaitProcess(editor, true, &status);
    SDL_DestroyProcess(editor);
    return status == 0 ? SDL_APP_SUCCESS : SDL_APP_FAILURE;
}

} // namespace

#ifdef __EMSCRIPTEN__
// Called by the touch controls of the page (web/touch.js).
extern "C" {
EMSCRIPTEN_KEEPALIVE void zg_touch_stick(int x, int y) {
    zg::input::setTouchStick(x, y);
}
EMSCRIPTEN_KEEPALIVE void zg_touch_action(const char* key, int down) {
    zg::input::setTouchAction(key, down != 0);
}
EMSCRIPTEN_KEEPALIVE void zg_touch_menu() {
    zg::overlay::openTouchMenu();
}
}
#endif

SDL_AppResult SDL_AppInit(void**, int argc, char** argv) {
    SDL_SetAppMetadata(kTitle, ZG_VERSION, "com.javaetmoi.zegame");
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        printUsage();
        return SDL_APP_SUCCESS;
    }
    if (argc >= 2 && std::string_view(argv[1]) == "--editor") {
        return runEditor(argc, argv);
    }
    if (!parseArguments(argc, argv, app.options)) {
        printUsage();
        return SDL_APP_FAILURE;
    }
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"); // phones
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail(std::string("No display: ") + SDL_GetError());
    }
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_Log("ZeGame: no gamepad support: %s", SDL_GetError());
    }
    if (!app.options.data.empty()) {
        zg::setDataFolder(app.options.data);
    }
#ifdef __ANDROID__
    if (app.options.data.empty() && !zg::installAndroidData(ZG_VERSION)) {
        return fail(std::string("The game data could not be installed: ") + SDL_GetError());
    }
#endif
    if (zg::findDataFile(cIniZeGame).empty()) {
        return fail("The game data is missing. Run scripts/fetch-assets.sh, start ZeGame from the "
                    "folder that holds assets/, or use --data.");
    }

    InitPak_Ini();
    // The choices of the setup dialog, with the values it proposed.
    CFG_AJOUT_PNJ = true;
    CFG_PERIODE_MODE = PERIODE_JOUR;
    CFG_DEMO_TOURNANTE = app.options.demo;
    if (!app.options.level.empty()) {
        LevelName = app.options.level.c_str();
    }
    const std::string level = static_cast<const char*>(LevelName);
    if (zg::findDataFile("Levels/" + level).empty()) {
        return fail("Unknown level: " + level);
    }

    app.settings = zg::loadSettings();
    applyArguments(app.settings);
    app.saved = app.settings;
    SCREEN_FULLSCREEN = app.settings.fullscreen;
    if (!zg::video::open(windowOptions())) {
        return fail(std::string("No window: ") + SDL_GetError());
    }
    const zg::video::Size frame = zg::video::windowFrameSize();
    CFG_SCREEN_WIDTH = frame.width;
    CFG_SCREEN_HEIGHT = frame.height;

    MainZeGame();
    app.started = true;
    if (app.options.start && app.options.start->first < MapNiveau->NivWidth &&
        app.options.start->second < MapNiveau->NivHeight) {
        zg::startAt(app.options.start->first, app.options.start->second);
    }
    if (!zg::overlay::init(app.settings)) {
        return fail("The menu could not be started.");
    }
    zg::applySettings(app.settings);
#ifdef __ANDROID__
    zg::touch::setEnabled(true);
#else
    zg::touch::setEnabled(app.options.touch);
#endif
    zg::video::setDeferred(true);
    SDL_SetRenderVSync(zg::video::renderer(), 1); // not available everywhere: see SDL_AppIterate
#ifdef __EMSCRIPTEN__
    // The page may now ask for the full screen, which SDL leaves when it creates its window.
    EM_ASM({
        if (Module["onGameStart"])
            Module["onGameStart"]();
    });
#endif
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void*, SDL_Event* event) {
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
        (event->key.scancode == SDL_SCANCODE_F11 ||
         (event->key.scancode == SDL_SCANCODE_RETURN && (event->key.mod & SDL_KMOD_ALT)))) {
        zg::video::toggleFullscreen();
        app.settings.fullscreen = zg::video::isFullscreen();
        return SDL_APP_CONTINUE;
    }
    if (zg::touch::handleEvent(*event)) {
        return SDL_APP_CONTINUE;
    }
    if (zg::overlay::handleEvent(*event)) {
        return SDL_APP_CONTINUE;
    }
    switch (event->type) {
    case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
        app.inactive = true;
        zg::touch::releaseAll();
        zg::input::releaseAll();
        updatePause();
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        app.inactive = false;
        updatePause();
        break;
    default:
        zg::input::handleEvent(*event);
        break;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void*) {
    if (zg::overlay::quitRequested()) {
        return SDL_APP_SUCCESS;
    }
    updatePause();
    // Saved once the menu is closed, however it was.
    if (!zg::overlay::menuOpen() && !(app.settings == app.saved)) {
        save();
    }
    if (const std::string level = zg::overlay::takeLevelRequest(); !level.empty()) {
        if (zg::findDataFile("Levels/" + level).empty()) {
            SDL_Log("ZeGame: unknown level: %s", level.c_str());
        } else {
            zg::changeLevel(level.c_str());
            app.step.reset(); // the time of the loading is not to be caught up
        }
    }
    // The window or the menu may ask for another size of picture.
    const zg::video::Size size = zg::video::windowFrameSize();
    if (size.width != DS->Screen_Width || size.height != DS->Screen_Height) {
        zg::resizeScreen(size.width, size.height);
        if (bGamePause) {
            ViewMap->AfficheViewCamera(); // the paused game does not draw
        }
    }

    int frames = 0;
    if (app.inactive || zg::overlay::menuOpen()) {
        app.step.reset();
        frames = app.options.frames > 0 ? 1 : 0; // an automated run must end
    } else {
        // F3 lets the game run as fast as the display.
        frames = REFRESH_MODE == REFRESH_MAX ? 1 : app.step.advance(SDL_GetTicksNS(), REFRESH_FPS);
        for (int i = 0; i < frames; ++i) {
            MainLoop();
            if (!bGameActive) {
                return SDL_APP_SUCCESS;
            }
        }
    }
    if (bGamePause) {
        // Follows the brightness chosen in the menu.
        zg::video::upload(*zg::surfaceOf(DS->pDDSBack));
    }

    composeWindow();
    SDL_RenderPresent(zg::video::renderer());

    if (app.options.frames > 0) {
        app.framesDone += frames;
        if (app.framesDone >= app.options.frames) {
            return SDL_APP_SUCCESS;
        }
    }
    const uint64_t elapsed = SDL_GetTicksNS() - app.lastRefresh;
    if (app.inactive) {
        SDL_Delay(50);
    } else if (elapsed < kShortestRefresh) {
        SDL_DelayNS(kShortestRefresh - elapsed);
    }
    app.lastRefresh = SDL_GetTicksNS();
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void*, SDL_AppResult result) {
    if (app.started) {
        if (result == SDL_APP_SUCCESS && !app.options.screenshot.empty() &&
            !saveScreenshot(app.options.screenshot)) {
            SDL_Log("ZeGame: could not save %s", app.options.screenshot.c_str());
        }
        save();
        zg::overlay::shutdown();
        CloseZeGame();
    }
    zg::input::closeGamepads();
    zg::video::close();
#ifdef __EMSCRIPTEN__
    // The page is told that the game is over (Module.onExit), which exit() alone does not do.
    emscripten_force_exit(result == SDL_APP_SUCCESS ? 0 : 1);
#endif
}
