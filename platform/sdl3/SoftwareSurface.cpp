// SPDX-License-Identifier: GPL-3.0-or-later
#include "SoftwareSurface.h"

#include "PixelOps.h"

namespace zg {

SoftwareSurface::SoftwareSurface(int surfaceWidth, int surfaceHeight)
    : width_(std::max(surfaceWidth, 0)), height_(std::max(surfaceHeight, 0)),
      pixels_(static_cast<size_t>(width_) * static_cast<size_t>(height_)) {}

void SoftwareSurface::fill(uint32_t color) {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

HRESULT SoftwareSurface::Lock(RECT*, DDSURFACEDESC2* desc, DWORD, HANDLE) {
    desc->dwWidth = static_cast<DWORD>(width_);
    desc->dwHeight = static_cast<DWORD>(height_);
    desc->lPitch = static_cast<LONG>(width_ * sizeof(uint32_t));
    desc->lpSurface = pixels_.data();
    return DD_OK;
}

HRESULT SoftwareSurface::Blt(RECT* destination, IDirectDrawSurface4* source, RECT* area,
                             DWORD flags, void*) {
    if (source == nullptr) {
        return E_FAIL;
    }
    const auto& from = *static_cast<SoftwareSurface*>(source);
    const RECT wholeDestination{0, 0, width_, height_};
    const RECT wholeSource{0, 0, from.width_, from.height_};
    blit(*this, destination != nullptr ? *destination : wholeDestination, from,
         area != nullptr ? *area : wholeSource, (flags & DDBLT_KEYSRC) != 0);
    return DD_OK;
}

HRESULT SoftwareSurface::BltFast(int x, int y, IDirectDrawSurface4* source, RECT* area,
                                 DWORD flags) {
    if (source == nullptr) {
        return E_FAIL;
    }
    const auto& from = *static_cast<SoftwareSurface*>(source);
    const RECT wholeSource{0, 0, from.width_, from.height_};
    const RECT& part = area != nullptr ? *area : wholeSource;
    blit(*this, {x, y, x + part.right - part.left, y + part.bottom - part.top}, from, part,
         (flags & DDBLTFAST_SRCCOLORKEY) != 0);
    return DD_OK;
}

void blit(SoftwareSurface& destination, const RECT& to, const SoftwareSurface& source,
          const RECT& from, bool keyed) {
    const int width = to.right - to.left;
    const int height = to.bottom - to.top;
    const int sourceWidth = from.right - from.left;
    const int sourceHeight = from.bottom - from.top;
    if (width <= 0 || height <= 0 || sourceWidth <= 0 || sourceHeight <= 0) {
        return; // DirectDraw rejected such rectangles.
    }

    const bool transparent = keyed && source.colorKey.has_value();
    const uint32_t key = source.colorKey.value_or(0);
    const auto copy = [transparent, key](uint32_t pixel, uint32_t& target) {
        if (!transparent || !sameColor(pixel, key)) {
            target = pixel;
        }
    };

    if (width == sourceWidth && height == sourceHeight) {
        forEachPixel(destination, to.left, to.top, source, from.left, from.top, width, height,
                     copy);
        return;
    }
    for (int j = std::max(0, -to.top); j < std::min<int>(height, destination.height() - to.top);
         ++j) {
        const int sourceY = from.top + j * sourceHeight / height;
        if (sourceY < 0 || sourceY >= source.height()) {
            continue;
        }
        for (int i = std::max(0, -to.left); i < std::min<int>(width, destination.width() - to.left);
             ++i) {
            const int sourceX = from.left + i * sourceWidth / width;
            if (sourceX >= 0 && sourceX < source.width()) {
                copy(source.row(sourceY)[sourceX], destination.row(to.top + j)[to.left + i]);
            }
        }
    }
}

} // namespace zg
