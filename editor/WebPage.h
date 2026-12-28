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

// Lets the player choose the files of a map: EditorWindow::importFrom comes next.
void chooseFiles();

// Gives the files of a folder to the player, in name.zip.
void downloadFolder(const std::string& folder, const std::string& name);

// Opens the page of the game, in the same tab as the last time.
void openGame(const std::vector<std::string>& arguments);

} // namespace zg::editor
