// SPDX-License-Identifier: GPL-3.0-or-later
//
// ZeGame executable. S3 state: the engine draws its frames in memory, but the game is not
// started here yet: the window comes with S4.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

int main(int, char**) {
    const int sdl = SDL_GetVersion();
    SDL_Log("ZeGame Reborn %s, SDL %d.%d.%d, %s", ZG_VERSION, SDL_VERSIONNUM_MAJOR(sdl),
            SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl), SDL_GetPlatform());
    SDL_Log("The engine builds, but the game is not playable yet: see docs/ROADMAP.md");
    return 0;
}
