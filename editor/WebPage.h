// SPDX-License-Identifier: GPL-3.0-or-later
//
// The editor in the browser: what the page does for it. See web/editeur.html.
#pragma once

#include "TileCatalog.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace zg::editor {

// Starts the editor and returns: the browser then calls it for each picture.
void runInPage(SDL_Window* window, SDL_Renderer* renderer, TileCatalog catalog);

// Keeps the maps when the tab closes. The page tells the player when the browser refuses.
void storeMaps();

// Opens the page of the game, in the same tab as the last time.
void openGame(const std::vector<std::string>& arguments);

} // namespace zg::editor
