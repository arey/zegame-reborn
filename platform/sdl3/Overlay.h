// SPDX-License-Identifier: GPL-3.0-or-later
//
// What is drawn over the picture with Dear ImGui: the engine's texts, the help (F1) and the
// menu (Escape, or Start on the gamepad).
#pragma once

#include "Settings.h"

#include <SDL3/SDL.h>

#include <string>

namespace zg::overlay {

// The window must be open. The menu edits 'settings' and applies every change at once.
bool init(Settings& settings);
void shutdown();

// True when the event is for the menu, and the game must not see it.
bool handleEvent(const SDL_Event& event);

bool menuOpen();
void setMenuOpen(bool open);
// The menu, with rows large enough for a finger.
void openTouchMenu();
bool quitRequested(); // "Quitter" was chosen
// The map chosen in the menu, once; empty when none was.
std::string takeLevelRequest();

// Draws over what zg::video::compose() prepared. The picture of the game is frameWidth by
// frameHeight pixels.
void render(int frameWidth, int frameHeight);

} // namespace zg::overlay
