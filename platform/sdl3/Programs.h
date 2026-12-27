// SPDX-License-Identifier: GPL-3.0-or-later
//
// The game and its map editor are two programs in the same folder, which start each other.
#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace zg {

enum class Program { Game, Editor };

// Its path in UTF-8. Empty when it is not there: in the browser and on phones, for example.
std::string findProgram(Program program);

// Null when it does not start: SDL_GetError() tells why. The other program outlives this one.
SDL_Process* startProgram(Program program, const std::vector<std::string>& arguments);

} // namespace zg
