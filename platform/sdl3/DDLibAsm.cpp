// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sprite effects written in x86 assembly in the original, rewritten on XRGB8888 pixels.
// Reference: legacy/win32_directx/DDLibAsm.cpp.
#include "DDLibAsm.h"

#include "PixelOps.h"
#include "SoftwareSurface.h"

namespace {

// Transparent pixels are skipped, shadow pixels darken the background, the others are copied.
void drawShadowed(DDSurface* destination, int x, int y, const DDSurface* source, int sourceX,
                  int sourceY, int width, int height, uint32_t transparent, uint32_t shadow) {
    auto* to = zg::surfaceOf(destination);
    const auto* from = zg::surfaceOf(source);
    if (to == nullptr || from == nullptr) {
        return;
    }
    zg::forEachPixel(*to, x, y, *from, sourceX, sourceY, width, height,
                     [transparent, shadow](uint32_t pixel, uint32_t& target) {
                         if (zg::sameColor(pixel, transparent)) {
                             return;
                         }
                         target = zg::sameColor(pixel, shadow) ? zg::shadowPixel(target) : pixel;
                     });
}

SpriteTile* findSprite(int number, const SpriteTileLib* library) {
    if (library == nullptr || library->SL_List == nullptr || number < 0 ||
        number >= library->NbSprites) {
        return nullptr;
    }
    return library->SprIndex[number];
}

} // namespace

void SpriteDrawShadow(int ScX, int ScY, int NumSprite, DDSurface* pSurface,
                      SpriteTileLib* STLperso) {
    if (const SpriteTile* sprite = findSprite(NumSprite, STLperso)) {
        drawShadowed(pSurface, ScX, ScY, sprite->pFrame, sprite->SrcRect.left, sprite->SrcRect.top,
                     sprite->Width, sprite->Height, sprite->cfRGB, sprite->coRGB);
    }
}

void SpriteDrawShadowClip(int ScX, int ScY, int NumSprite, DDSurface* pSurface,
                          SpriteTileLib* STLperso) {
    if (SpriteTile* sprite = findSprite(NumSprite, STLperso)) {
        SpriteDrawShadowClip(ScX, ScY, pSurface, sprite);
    }
}

void SpriteDrawShadowClip(int ScX, int ScY, DDSurface* pSurface, SpriteTile* Sprite) {
    // Rows below the top edge that are still visible.
    const int visible =
        std::min<int>(Sprite->Height + std::min(ScY, 0), pSurface->PixHeight - std::max(ScY, 0));
    // As in the original, the last visible row is never drawn.
    const int height = visible - 1;
    if (height <= 0) {
        return;
    }
    drawShadowed(pSurface, ScX, std::max(ScY, 0), Sprite->pFrame, Sprite->SrcRect.left,
                 Sprite->SrcRect.top - std::min(ScY, 0), Sprite->Width, height, Sprite->cfRGB,
                 Sprite->coRGB);
}

// Scenery tiles, already clipped by the map: the rectangles of the source say what to draw.
void SpriteDrawShadowClip(DDSurface* pSurface, DDSurface* pSrcSurface) {
    const RECT& from = pSrcSurface->SrcRect;
    const RECT& to = pSrcSurface->DestRect;
    drawShadowed(pSurface, to.left, to.top, pSrcSurface, from.left, from.top,
                 from.right - from.left, from.bottom - from.top, DDLIB_COLOR_TRANSPARENT,
                 DDLIB_COLOR_TRANSLUENT);
}

void NightFilter() {
    auto* back = DS != nullptr ? zg::surfaceOf(DS->pDDSBack) : nullptr;
    if (back == nullptr) {
        return;
    }
    for (int y = 0; y < back->height(); ++y) {
        std::transform(back->row(y), back->row(y) + back->width(), back->row(y), zg::nightPixel);
    }
}

// alpha is the opacity of the sprite, from 0 to 255.
void SpriteDrawTransluenceClip(int ScX, int ScY, DDSurface* pSurface, SpriteTile* Sprite,
                               int alpha) {
    auto* to = zg::surfaceOf(pSurface);
    const auto* from = zg::surfaceOf(Sprite->pFrame);
    if (to == nullptr || from == nullptr) {
        return;
    }
    const uint32_t key = Sprite->cfRGB;
    const auto opacity = static_cast<uint32_t>(std::clamp(alpha, 0, 255));
    zg::forEachPixel(*to, ScX, ScY, *from, Sprite->SrcRect.left, Sprite->SrcRect.top, Sprite->Width,
                     Sprite->Height, [key, opacity](uint32_t pixel, uint32_t& target) {
                         if (!zg::sameColor(pixel, key)) {
                             target = zg::translucentPixel(pixel, target, opacity);
                         }
                     });
}
