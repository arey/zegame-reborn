// SPDX-License-Identifier: GPL-3.0-or-later
//
// The touch controls drawn by the game itself: a stick under the left thumb, buttons under the
// right one. The browser version has its own, in web/touch.js.
#pragma once

#include <SDL3/SDL.h>

namespace zg::touch {

void setEnabled(bool enabled);
bool enabled();
// Units of the window in a point, the size of a CSS pixel: about 1/160 inch on a phone.
float scale();
// True when the finger is on a control. The menu opens once the finger leaves its button, so that
// it does not go on to press something in the menu.
bool handleEvent(const SDL_Event& event);
// Forgets the fingers: the window lost the focus or the menu took over. See input::releaseAll().
void releaseAll();
// Inside an ImGui frame. The button to come back to life shows when the hero is dead.
void draw(bool dead);

} // namespace zg::touch
