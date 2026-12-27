// SPDX-License-Identifier: GPL-3.0-or-later
//
// Draws a map with SDL, at any place and any zoom.
#pragma once

#include "MapScene.h"

#include <SDL3/SDL.h>

#include <map>

namespace zg::editor {

class MapCanvas {
  public:
    explicit MapCanvas(SDL_Renderer* renderer) : renderer_(renderer) {}
    ~MapCanvas();
    MapCanvas(const MapCanvas&) = delete;
    MapCanvas& operator=(const MapCanvas&) = delete;

    struct Options {
        bool ground = true;
        bool scenery = true;
        bool characters = true;
        const Sprite* ghost = nullptr; // drawn over the rest, half-transparent
    };

    // Shows in the area of the output, in pixels, the map from the pixel 'corner'. Scale: how many
    // pixels of the output for one of the map.
    void draw(const Scene& scene, const SDL_FRect& area, Point corner, double scale,
              const Options& options);

    SDL_Texture* picture(const Tile& tile); // null when out of memory

  private:
    void draw(const Sprite& sprite, int left, int top, int width, int height);

    SDL_Renderer* renderer_;
    std::map<const Tile*, SDL_Texture*> pictures_;
    SDL_Texture* view_ = nullptr; // the visible part of the map at its natural size
};

} // namespace zg::editor
