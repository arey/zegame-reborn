// SPDX-License-Identifier: GPL-3.0-or-later
#include "WebPage.h"

#include "EditorWindow.h"

#include <emscripten.h>
#include <imgui.h>

#include <memory>
#include <utility>

namespace zg::editor {
namespace {

// Nothing moves by itself: the processor rests between two events, except for the cursor of a
// text field or a tooltip that is about to show.
constexpr Uint64 kBusy = 500; // ms at full speed after an event
constexpr Uint64 kRest = 100; // ms between two pictures afterwards

struct Page {
    Page(SDL_Window* window, SDL_Renderer* target, TileCatalog tiles)
        : renderer(target), catalog(std::move(tiles)), editor(window, target, catalog) {}

    SDL_Renderer* renderer;
    TileCatalog catalog; // before the editor, which uses it
    EditorWindow editor;
    Uint64 lastEvent = 0;
    Uint64 lastFrame = 0;
    bool modified = false;
    bool imported = false; // files wait in kImported
};

constexpr const char* kImported = "/import";

std::unique_ptr<Page> page; // until the tab closes

void refresh() {
    const Uint64 now = SDL_GetTicks();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type != SDL_EVENT_QUIT) { // the page asks before it closes
            page->editor.handleEvent(event);
        }
        page->lastEvent = now;
    }
    if (std::exchange(page->imported, false)) {
        page->editor.importFrom(kImported);
        page->lastEvent = now;
    }
    if (now - page->lastEvent > kBusy && now - page->lastFrame < kRest) {
        return;
    }
    page->lastFrame = now;
    page->editor.frame();
    SDL_RenderPresent(page->renderer);
    if (page->modified != page->editor.modified()) {
        page->modified = page->editor.modified();
        EM_ASM({ Module["mapModified"] = !!$0; }, page->modified);
    }
}

} // namespace

// Called by the page once it has written the files chosen by the player.
extern "C" EMSCRIPTEN_KEEPALIVE void zg_import_maps() {
    if (page) {
        page->imported = true;
    }
}

void runInPage(SDL_Window* window, SDL_Renderer* renderer, TileCatalog catalog) {
    page = std::make_unique<Page>(window, renderer, std::move(catalog));
    // ImGui only knows at compile time that Cmd replaces Ctrl.
    ImGui::GetIO().ConfigMacOSXBehaviors = EM_ASM_INT({ return Module["isMac"] ? 1 : 0; }) != 0;
    emscripten_set_main_loop(refresh, 0, false);
}

void storeMaps() {
    EM_ASM({ Module["onMapSaved"](); });
}

void chooseFiles() {
    EM_ASM({ Module["onImport"](); });
}

void downloadFolder(const std::string& folder, const std::string& name) {
    EM_ASM(
        { Module["onDownload"](UTF8ToString($0), UTF8ToString($1)); }, folder.c_str(),
        name.c_str());
}

void openGame(const std::vector<std::string>& arguments) {
    EM_ASM({ Module["gameArguments"] = []; });
    for (const std::string& argument : arguments) {
        EM_ASM({ Module["gameArguments"].push(UTF8ToString($0)); }, argument.c_str());
    }
    EM_ASM({ Module["onTest"](Module["gameArguments"]); });
}

} // namespace zg::editor
