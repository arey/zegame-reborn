// SPDX-License-Identifier: GPL-3.0-or-later
//
// The map editor of ZeGame.
#include "EditorWindow.h"
#include "game_files.h"

#ifdef __EMSCRIPTEN__
#include "WebPage.h"
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

namespace {

struct Options {
    std::string map;
    std::string data;
    std::string screenshot;
    int frames = 0; // 0: until the user leaves
};

bool parseArguments(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        if (name.starts_with("-psn_")) {
            continue; // added by the macOS Finder
        }
        if (!name.starts_with("--")) {
            options.map = name;
        } else if (i + 1 == argc) {
            return false;
        } else if (name == "--data") {
            options.data = argv[++i];
        } else if (name == "--screenshot") {
            options.screenshot = argv[++i];
        } else if (name == "--frames") {
            options.frames = std::max(1, std::atoi(argv[++i]));
        } else {
            return false;
        }
    }
    return true;
}

int fail(const std::string& message, const Options& options) {
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", message.c_str());
    if (options.frames == 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Éditeur de cartes ZeGame", message.c_str(),
                                 nullptr);
    }
    return 1;
}

std::filesystem::path fromUtf8(const std::string& text) {
    return std::u8string(text.begin(), text.end());
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseArguments(argc, argv, options)) {
        SDL_Log("usage: zegame-editor [map.niv] [--data DIR]\n"
                "  --frames N, --screenshot FILE.png  for the automated runs");
        return 2;
    }
    SDL_SetAppMetadata("ZeGame Editor", nullptr, "com.javaetmoi.zegame.editor");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail(std::string("Pas d'affichage : ") + SDL_GetError(), options);
    }
    if (!options.data.empty()) {
        zg::setDataFolder(fromUtf8(options.data));
    }
    zg::editor::TileCatalog catalog;
    std::string error;
    if (!catalog.load(error)) {
        return fail(error + "\nLancez scripts/fetch-assets.sh, puis l'éditeur depuis le dossier "
                            "qui contient assets/, ou utilisez --data.",
                    options);
    }
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Éditeur de cartes ZeGame", 1280, 800,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window,
                                     &renderer)) {
        return fail(std::string("Pas de fenêtre : ") + SDL_GetError(), options);
    }
    SDL_SetWindowMinimumSize(window, 900, 560);
    SDL_SetRenderVSync(renderer, 1);
#ifdef __EMSCRIPTEN__
    zg::editor::runInPage(window, renderer, std::move(catalog)); // goes on after main()
    return 0;
#else
    {
        zg::editor::EditorWindow editor(window, renderer, catalog);
        if (!options.map.empty()) {
            editor.open(fromUtf8(options.map));
        }
        for (int frame = 1; !editor.finished(); ++frame) {
            // Nothing moves by itself: the processor rests between two events.
            SDL_Event event;
            bool more =
                options.frames == 0 ? SDL_WaitEventTimeout(&event, 100) : SDL_PollEvent(&event);
            for (; more; more = SDL_PollEvent(&event)) {
                editor.handleEvent(event);
            }
            editor.frame();
            if (options.frames > 0 && frame >= options.frames) {
                if (!options.screenshot.empty()) {
                    SDL_Surface* picture = SDL_RenderReadPixels(renderer, nullptr);
                    SDL_SavePNG(picture, options.screenshot.c_str());
                    SDL_DestroySurface(picture);
                }
                break;
            }
            SDL_RenderPresent(renderer);
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
#endif
}
