// SPDX-License-Identifier: GPL-3.0-or-later
//
// ZeGame executable: what ZeGame.cpp and ZeGameWnd.cpp did with MFC, on SDL3's main callbacks.
// S4 state: the game is shown, but it does not read the keyboard or the gamepad yet (S5).
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "INILib.h"
#include "MapLib.h"
#include "ScreenResize.h"
#include "SoftwareSurface.h"
#include "Video.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <charconv>
#include <cstring>
#include <string>
#include <string_view>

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
    int frames = 0; // quit after that many frames; 0: run until the player leaves
};

struct App {
    Options options;
    int framesDone = 0;
    bool started = false;
    bool resized = false;
    bool inactive = false; // the window lost the focus
    bool pausedByWindow = false;
};

App app;

void printUsage() {
    SDL_Log("usage: zegame [options]\n"
            "  --windowed, --fullscreen  instead of what ZeGame.ini says\n"
            "  --4-3                     original 4:3 picture instead of a wide one\n"
            "  --height 480|540          height of the game picture\n"
            "  --level NAME              level to load, such as New.niv or big.niv\n"
            "  --demo                    the hero walks around on their own\n"
            "  --data DIR                folder of the .zgp files\n"
            "  --frames N                quit after N frames\n"
            "  --screenshot FILE.bmp     save the last frame");
}

bool parseNumber(std::string_view text, int& value) {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && value > 0;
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

// The window settings that ZeGame.ini did not have: [Options] Ratio=4:3 and Height=540.
zg::video::WindowOptions windowOptions() {
    TINILib ini(const_cast<char*>(cIniZeGame));
    char value[512] = "";
    zg::video::WindowOptions window;
    window.title = kTitle;
    ini.GetStringProfile("Options", "Ratio", value);
    if (app.options.classic || std::strcmp(value, "4:3") == 0) {
        window.ratio = zg::video::Ratio::Classic;
    }
    value[0] = '\0';
    ini.GetStringProfile("Options", "Height", value);
    window.frameHeight = std::strcmp(value, "540") == 0 ? 540 : 480;
    if (app.options.frameHeight != 0) {
        window.frameHeight = app.options.frameHeight;
    }
    window.fullscreen = app.options.windowed < 0 ? SCREEN_FULLSCREEN : app.options.windowed == 0;
    return window;
}

// Silences the game and stops its clock while the window is in the background, as the original
// did by no longer running its main loop.
void pauseForWindow(bool inactive) {
    app.inactive = inactive;
    if (inactive && !bGamePause) {
        bGamePause = true;
        app.pausedByWindow = true;
        GamePaused();
    } else if (!inactive && app.pausedByWindow) {
        bGamePause = false;
        app.pausedByWindow = false;
        GamePaused();
    }
}

bool saveScreenshot(const std::string& path) {
    zg::SoftwareSurface& frame = *zg::surfaceOf(DS->pDDSBack);
    SDL_Surface* picture =
        SDL_CreateSurfaceFrom(frame.width(), frame.height(), SDL_PIXELFORMAT_XRGB8888, frame.row(0),
                              static_cast<int>(frame.width() * sizeof(uint32_t)));
    const bool saved = picture != nullptr && SDL_SaveBMP(picture, path.c_str());
    SDL_DestroySurface(picture);
    return saved;
}

} // namespace

SDL_AppResult SDL_AppInit(void**, int argc, char** argv) {
    SDL_SetAppMetadata(kTitle, ZG_VERSION, "com.javaetmoi.zegame");
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        printUsage();
        return SDL_APP_SUCCESS;
    }
    if (!parseArguments(argc, argv, app.options)) {
        printUsage();
        return SDL_APP_FAILURE;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail(std::string("No display: ") + SDL_GetError());
    }
    if (!app.options.data.empty()) {
        zg::setDataFolder(app.options.data);
    }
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

    if (!zg::video::open(windowOptions())) {
        return fail(std::string("No window: ") + SDL_GetError());
    }
    const zg::video::Size frame = zg::video::windowFrameSize();
    CFG_SCREEN_WIDTH = frame.width;
    CFG_SCREEN_HEIGHT = frame.height;

    MainZeGame();
    app.started = true;
    // SDL calls SDL_AppIterate at the game's speed, instead of the engine waiting in a busy loop.
    // S5 separates the fixed 33 Hz logic from the display.
    FlipRefresh->RefreshFixed = FALSE;
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, std::to_string(REFRESH_FPS).c_str());
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void*, SDL_Event* event) {
    switch (event->type) {
    case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        app.resized = true;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
        pauseForWindow(true);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        pauseForWindow(false);
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!event->key.repeat &&
            (event->key.scancode == SDL_SCANCODE_F11 ||
             (event->key.scancode == SDL_SCANCODE_RETURN && (event->key.mod & SDL_KMOD_ALT)))) {
            DS->ToggleFullScreenMode();
        }
        break;
    default:
        break;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void*) {
    if (app.resized) {
        app.resized = false;
        const zg::video::Size frame = zg::video::windowFrameSize();
        if (frame.width != DS->Screen_Width || frame.height != DS->Screen_Height) {
            zg::resizeScreen(frame.width, frame.height);
            if (app.inactive || bGamePause) {
                ViewMap->AfficheViewCamera(); // the paused game does not draw
            }
        }
    }
    if (app.inactive || bGamePause) {
        DS->FlipSurfaces(); // keeps the window drawn while it is resized or uncovered
    } else {
        MainLoop();
        if (!bGameActive) {
            return SDL_APP_SUCCESS;
        }
    }
    if (app.options.frames > 0 && ++app.framesDone >= app.options.frames) {
        return SDL_APP_SUCCESS;
    }
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void*, SDL_AppResult result) {
    if (app.started) {
        if (result == SDL_APP_SUCCESS && !app.options.screenshot.empty() &&
            !saveScreenshot(app.options.screenshot)) {
            SDL_Log("ZeGame: could not save %s", app.options.screenshot.c_str());
        }
        CloseZeGame();
    }
    zg::video::close();
}
