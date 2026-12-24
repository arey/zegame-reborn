// SPDX-License-Identifier: GPL-3.0-or-later
//
// Changes the size of the game's screen while it runs. The original could only reload every
// surface for another video mode of the same size.
#pragma once

namespace zg {

// Does nothing before the engine has created its screen, or when the size does not change.
// The camera keeps looking at the same point of the map.
void resizeScreen(int width, int height);

} // namespace zg
