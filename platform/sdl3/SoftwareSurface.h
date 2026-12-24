// SPDX-License-Identifier: GPL-3.0-or-later
//
// The surfaces behind DDSurface: XRGB8888 pixels in main memory.
#pragma once

#include "DDlib.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace zg {

class SoftwareSurface final : public IDirectDrawSurface4 {
  public:
    SoftwareSurface(int surfaceWidth, int surfaceHeight);

    int width() const { return width_; }
    int height() const { return height_; }
    uint32_t* row(int y) { return pixels_.data() + static_cast<size_t>(y) * width_; }
    const uint32_t* row(int y) const { return pixels_.data() + static_cast<size_t>(y) * width_; }
    void fill(uint32_t color);

    // Transparent colour of the keyed blits. Without one, they copy every pixel.
    std::optional<uint32_t> colorKey;

    void Release() override { delete this; }
    HRESULT Lock(RECT* area, DDSURFACEDESC2* desc, DWORD flags, HANDLE event) override;
    HRESULT Unlock(RECT*) override { return DD_OK; }
    HRESULT Blt(RECT* destination, IDirectDrawSurface4* source, RECT* area, DWORD flags,
                void* effects) override;
    HRESULT BltFast(int x, int y, IDirectDrawSurface4* source, RECT* area, DWORD flags) override;
    HRESULT SetClipper(IDirectDrawClipper*) override { return DD_OK; }
    HRESULT IsLost() override { return DD_OK; }
    HRESULT Restore() override { return DD_OK; }

  private:
    ~SoftwareSurface() = default;

    int width_;
    int height_;
    std::vector<uint32_t> pixels_;
};

// Null until the memory of the surface is allocated.
inline SoftwareSurface* surfaceOf(const DDSurface* surface) {
    return surface == nullptr ? nullptr : static_cast<SoftwareSurface*>(surface->pDDSurf);
}

// Calls draw(sourcePixel, destinationPixel) on every pixel of a width x height block, clipped to
// both surfaces.
template <class Draw>
void forEachPixel(SoftwareSurface& destination, int x, int y, const SoftwareSurface& source,
                  int sourceX, int sourceY, int width, int height, Draw draw) {
    const int left = std::max({0, -x, -sourceX});
    const int top = std::max({0, -y, -sourceY});
    const int right = std::min({width, destination.width() - x, source.width() - sourceX});
    const int bottom = std::min({height, destination.height() - y, source.height() - sourceY});
    for (int j = top; j < bottom; ++j) {
        const uint32_t* from = source.row(sourceY + j) + sourceX;
        uint32_t* to = destination.row(y + j) + x;
        for (int i = left; i < right; ++i) {
            draw(from[i], to[i]);
        }
    }
}

// Copies the area of the source into the rectangle of the destination, stretched if their sizes
// differ, as DirectDraw did.
void blit(SoftwareSurface& destination, const RECT& to, const SoftwareSurface& source,
          const RECT& from, bool keyed);

} // namespace zg
