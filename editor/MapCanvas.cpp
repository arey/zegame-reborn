// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapCanvas.h"

#include <algorithm>
#include <cmath>

namespace zg::editor {

MapCanvas::~MapCanvas() {
    for (const auto& [tile, texture] : pictures_) {
        SDL_DestroyTexture(texture);
    }
    SDL_DestroyTexture(view_);
}

SDL_Texture* MapCanvas::picture(const Tile& tile) {
    SDL_Texture*& texture = pictures_[&tile];
    if (texture == nullptr) {
        texture = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                    tile.width, tile.height);
        SDL_UpdateTexture(texture, nullptr, tile.pixels.data(),
                          tile.width * static_cast<int>(sizeof(std::uint32_t)));
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR); // for the palette
    }
    return texture;
}

void MapCanvas::draw(const Sprite& sprite, int left, int top, int width, int height) {
    if (sprite.x >= left + width || sprite.y >= top + height || sprite.x + sprite.width <= left ||
        sprite.y + sprite.height <= top || sprite.width <= 0 || sprite.height <= 0) {
        return;
    }
    const SDL_FRect from{static_cast<float>(sprite.left), static_cast<float>(sprite.top),
                         static_cast<float>(sprite.width), static_cast<float>(sprite.height)};
    const SDL_FRect to{static_cast<float>(sprite.x - left), static_cast<float>(sprite.y - top),
                       from.w, from.h};
    SDL_RenderTexture(renderer_, picture(*sprite.tile), &from, &to);
}

void MapCanvas::draw(const Scene& scene, const SDL_FRect& area, Point corner, double scale,
                     const Options& options) {
    // First at its natural size, then all at once to the window: scaling each tile would leave
    // thin lines between them.
    const int left = static_cast<int>(std::floor(corner.x));
    const int top = static_cast<int>(std::floor(corner.y));
    const int width = static_cast<int>(std::ceil(area.w / scale)) + 1;
    const int height = static_cast<int>(std::ceil(area.h / scale)) + 1;
    if (view_ == nullptr || view_->w != width || view_->h != height) {
        SDL_DestroyTexture(view_);
        view_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET,
                                  width, height);
        if (view_ == nullptr) {
            return;
        }
    }
    SDL_SetTextureScaleMode(view_, scale < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_PIXELART);

    SDL_Texture* const window = SDL_GetRenderTarget(renderer_);
    SDL_SetRenderTarget(renderer_, view_);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_);
    if (options.ground) {
        for (const Sprite& sprite : scene.ground) {
            draw(sprite, left, top, width, height);
        }
    }
    for (const Sprite& sprite : scene.scenery) {
        if (sprite.character < 0 ? options.scenery : options.characters) {
            draw(sprite, left, top, width, height);
        }
    }
    if (options.ghost != nullptr) {
        SDL_Texture* const texture = picture(*options.ghost->tile);
        SDL_SetTextureAlphaMod(texture, 170);
        draw(*options.ghost, left, top, width, height);
        SDL_SetTextureAlphaMod(texture, 255);
    }
    SDL_SetRenderTarget(renderer_, window);

    const SDL_Rect clip{static_cast<int>(area.x), static_cast<int>(area.y),
                        static_cast<int>(area.w), static_cast<int>(area.h)};
    SDL_SetRenderClipRect(renderer_, &clip);
    const SDL_FRect to{area.x - static_cast<float>((corner.x - left) * scale),
                       area.y - static_cast<float>((corner.y - top) * scale),
                       static_cast<float>(width * scale), static_cast<float>(height * scale)};
    SDL_RenderTexture(renderer_, view_, nullptr, &to);
    SDL_SetRenderClipRect(renderer_, nullptr);
}

} // namespace zg::editor
