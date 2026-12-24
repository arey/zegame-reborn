// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window: the engine's software back buffer, shown through an SDL texture.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>

namespace zg {
class SoftwareSurface;
}

namespace zg::video {

enum class Ratio {
    Auto,   // the frame is as wide as the window allows: 16:9 by default
    Classic // 4:3, as in 1999
};

struct Size {
    int width = 0;
    int height = 0;
    bool operator==(const Size&) const = default;
};

// Size of the game frame for a window of the given size. The height is fixed (480 or 540) and the
// width follows the window, from 4:3 to 12:5. It is even: the ground is cut in two halves.
Size frameSize(int windowWidth, int windowHeight, int frameHeight, Ratio ratio);

// Where the frame goes in the window: as large as possible without distortion, centred.
SDL_FRect presentationRect(int windowWidth, int windowHeight, Size frame);

struct WindowOptions {
    const char* title = "ZeGame";
    bool fullscreen = false; // borderless, at the size of the desktop
    bool hidden = false;     // for the tests
    Ratio ratio = Ratio::Auto;
    int frameHeight = 480;
};

// SDL's video subsystem must be initialised. False on failure: see SDL_GetError().
bool open(const WindowOptions& options);
void close();
bool isOpen();
SDL_Renderer* renderer(); // null when no window is open

// Frame size that fits the window as it is now.
Size windowFrameSize();

// Copies the frame into the window's back buffer. present() then shows it.
void draw(SoftwareSurface& frame);
void present(SoftwareSurface& frame);

// draw() in two steps, for the program's loop which shows the same frame several times.
void upload(SoftwareSurface& frame);
void compose(); // the last frame, ready for the overlay and SDL_RenderPresent
// While deferred, present() only uploads: the program's loop shows the frame.
void setDeferred(bool deferred);

SDL_Window* window(); // null when no window is open
void setRatio(Ratio ratio);
void setFrameHeight(int frameHeight);
bool isFullscreen();
void setFullscreen(bool fullscreen);

// The GammaControl of DirectDraw: one table per channel, applied to the next frames.
void setGamma(const uint16_t (&red)[256], const uint16_t (&green)[256],
              const uint16_t (&blue)[256]);

void toggleFullscreen();

} // namespace zg::video
