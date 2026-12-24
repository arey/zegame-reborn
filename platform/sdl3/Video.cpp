// SPDX-License-Identifier: GPL-3.0-or-later
#include "Video.h"

#include "SoftwareSurface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace zg::video {
namespace {

constexpr int kWindowHeight = 720; // of a new window, in logical points

struct Window {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    Size textureSize;
    Ratio ratio = Ratio::Auto;
    int frameHeight = 480;
    bool deferred = false;
    bool fullscreen = false;
};

Window screen;

// Gamma tables, in 8 bits. Unused while they change nothing.
std::array<std::array<uint8_t, 256>, 3> gamma;
bool gammaActive = false;
std::vector<uint32_t> corrected;

const uint32_t* gammaCorrected(SoftwareSurface& frame) {
    corrected.resize(static_cast<size_t>(frame.width()) * static_cast<size_t>(frame.height()));
    const uint32_t* from = frame.row(0);
    for (size_t i = 0; i < corrected.size(); ++i) {
        const uint32_t pixel = from[i];
        corrected[i] =
            static_cast<uint32_t>(gamma[0][(pixel >> 16) & 0xFF] << 16 |
                                  gamma[1][(pixel >> 8) & 0xFF] << 8 | gamma[2][pixel & 0xFF]);
    }
    return corrected.data();
}

} // namespace

Size frameSize(int windowWidth, int windowHeight, int frameHeight, Ratio ratio) {
    const int narrowest = frameHeight * 4 / 3;
    if (ratio == Ratio::Classic || windowWidth <= 0 || windowHeight <= 0) {
        return {narrowest, frameHeight};
    }
    const double exact = static_cast<double>(frameHeight) * windowWidth / windowHeight;
    const int even = 2 * static_cast<int>(std::lround(exact / 2));
    return {std::clamp(even, narrowest, frameHeight * 12 / 5), frameHeight};
}

SDL_FRect presentationRect(int windowWidth, int windowHeight, Size frame) {
    const auto outputWidth = static_cast<float>(windowWidth);
    const auto outputHeight = static_cast<float>(windowHeight);
    if (frame.width <= 0 || frame.height <= 0) {
        return {0, 0, outputWidth, outputHeight};
    }
    const float scale = std::min(outputWidth / static_cast<float>(frame.width),
                                 outputHeight / static_cast<float>(frame.height));
    float width = std::round(static_cast<float>(frame.width) * scale);
    float height = std::round(static_cast<float>(frame.height) * scale);
    // The rounding of the frame width must not leave a thin black line on one side.
    if (outputWidth - width <= scale * 2) {
        width = outputWidth;
    }
    if (outputHeight - height <= scale * 2) {
        height = outputHeight;
    }
    return {std::floor((outputWidth - width) / 2), std::floor((outputHeight - height) / 2), width,
            height};
}

bool open(const WindowOptions& options) {
    close();
    screen.ratio = options.ratio;
    screen.frameHeight = options.frameHeight;
    screen.fullscreen = options.fullscreen;
    const int width =
        options.ratio == Ratio::Classic ? kWindowHeight * 4 / 3 : kWindowHeight * 16 / 9;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (options.fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN; // borderless: no video mode is ever changed
    }
    if (options.hidden) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    if (!SDL_CreateWindowAndRenderer(options.title, width, kWindowHeight, flags, &screen.window,
                                     &screen.renderer)) {
        return false;
    }
    if (options.fullscreen) {
        SDL_HideCursor();
        SDL_SyncWindow(screen.window); // so that the first frame has the final size
    }
    return true;
}

void close() {
    if (screen.texture != nullptr) {
        SDL_DestroyTexture(screen.texture);
    }
    if (screen.renderer != nullptr) {
        SDL_DestroyRenderer(screen.renderer);
    }
    if (screen.window != nullptr) {
        SDL_DestroyWindow(screen.window);
    }
    screen = {};
}

bool isOpen() {
    return screen.renderer != nullptr;
}

SDL_Renderer* renderer() {
    return screen.renderer;
}

Size windowFrameSize() {
    int width = 0;
    int height = 0;
    if (screen.renderer != nullptr) {
        SDL_GetRenderOutputSize(screen.renderer, &width, &height); // pixels, not points
    }
    return frameSize(width, height, screen.frameHeight, screen.ratio);
}

void upload(SoftwareSurface& frame) {
    if (screen.renderer == nullptr || frame.width() == 0 || frame.height() == 0) {
        return;
    }
    const Size size{frame.width(), frame.height()};
    if (screen.texture == nullptr || screen.textureSize != size) {
        if (screen.texture != nullptr) {
            SDL_DestroyTexture(screen.texture);
        }
        screen.texture = SDL_CreateTexture(screen.renderer, SDL_PIXELFORMAT_XRGB8888,
                                           SDL_TEXTUREACCESS_STREAMING, size.width, size.height);
        if (screen.texture == nullptr) {
            SDL_Log("ZeGame: no texture for the screen: %s", SDL_GetError());
            return;
        }
        // Sharp pixels at any scale. Renderers without it keep their default filter.
        SDL_SetTextureScaleMode(screen.texture, SDL_SCALEMODE_PIXELART);
        screen.textureSize = size;
    }
    const uint32_t* pixels = gammaActive ? gammaCorrected(frame) : frame.row(0);
    SDL_UpdateTexture(screen.texture, nullptr, pixels,
                      static_cast<int>(size.width * sizeof(uint32_t)));
}

void compose() {
    if (screen.renderer == nullptr) {
        return;
    }
    SDL_SetRenderDrawColor(screen.renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(screen.renderer);
    if (screen.texture != nullptr) {
        int width = 0;
        int height = 0;
        SDL_GetRenderOutputSize(screen.renderer, &width, &height);
        const SDL_FRect target = presentationRect(width, height, screen.textureSize);
        SDL_RenderTexture(screen.renderer, screen.texture, nullptr, &target);
    }
}

void draw(SoftwareSurface& frame) {
    upload(frame);
    compose();
}

void present(SoftwareSurface& frame) {
    if (screen.renderer == nullptr) {
        return;
    }
    if (screen.deferred) {
        upload(frame);
    } else {
        draw(frame);
        SDL_RenderPresent(screen.renderer);
    }
}

void setDeferred(bool deferred) {
    screen.deferred = deferred;
}

SDL_Window* window() {
    return screen.window;
}

void setRatio(Ratio ratio) {
    screen.ratio = ratio;
}

void setFrameHeight(int frameHeight) {
    screen.frameHeight = frameHeight;
}

void setGamma(const uint16_t (&red)[256], const uint16_t (&green)[256],
              const uint16_t (&blue)[256]) {
    gammaActive = false;
    const std::array<const uint16_t*, 3> ramps = {red, green, blue};
    for (size_t channel = 0; channel < ramps.size(); ++channel) {
        for (size_t level = 0; level < 256; ++level) {
            gamma[channel][level] = static_cast<uint8_t>(ramps[channel][level] >> 8);
            gammaActive = gammaActive || gamma[channel][level] != level;
        }
    }
}

// The flags of the window only change once the desktop has done it: keep our own.
bool isFullscreen() {
    return screen.fullscreen;
}

void setFullscreen(bool fullscreen) {
    if (screen.window == nullptr || screen.fullscreen == fullscreen) {
        return;
    }
    screen.fullscreen = fullscreen;
    SDL_SetWindowFullscreen(screen.window, fullscreen);
    if (fullscreen) {
        SDL_HideCursor();
    } else {
        SDL_ShowCursor();
    }
}

void toggleFullscreen() {
    setFullscreen(!screen.fullscreen);
}

} // namespace zg::video
