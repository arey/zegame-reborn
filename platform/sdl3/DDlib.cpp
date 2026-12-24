// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/DDlib.h: surfaces and drawing in software, on XRGB8888 pixels.
// The window is in Video.cpp, and the texts are drawn over it by Overlay.cpp.
// Reference: legacy/win32_directx/DDlib.cpp.
#include "DDlib.h"

#include "ImageUtil.h"
#include "SoftwareSurface.h"
#include "TextOverlay.h"
#include "Video.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

TDirectScreen* DS = nullptr;
int SCREEN_WIDTH = 0, SCREEN_HEIGHT = 0, SCREEN_BITS = 32;
bool SCREEN_FULLSCREEN = false;

namespace {

// What remains of the DirectDraw object: engine/ImageUtil.cpp asks it for surfaces.
class SoftwareDirectDraw final : public IDirectDraw4 {
  public:
    void Release() override {}
    HRESULT CreateSurface(DDSURFACEDESC2* desc, IDirectDrawSurface4** surface, void*) override {
        if ((desc->dwFlags & DDSD_LPSURFACE) != 0) {
            return E_FAIL; // Only the unused TImageDirectX brings its own pixels.
        }
        *surface = new zg::SoftwareSurface(static_cast<int>(desc->dwWidth),
                                           static_cast<int>(desc->dwHeight));
        return DD_OK;
    }
};

SoftwareDirectDraw directDraw;

} // namespace

// -------------------------------------------------------------------- DDSurface
DDSurface::DDSurface() : DDSurface(0, 0) {}

DDSurface::DDSurface(int Width, int Height)
    : pDDSurf(nullptr), DDSurfDesc{}, PixWidth(Width), PixHeight(Height), SurfDC(nullptr),
      SrcRect{0, 0, Width, Height}, DestRect{0, 0, Width, Height}, ColKey1(0), ColKey2(0),
      SurfFont(nullptr), isAllocateTexture(false), isTextureDirect3D(false) {}

DDSurface::DDSurface(TDirectScreen* pScreen, int Width, int Height, SURFACEMEM surfMem)
    : DDSurface(Width, Height) {
    AllocateMemory(pScreen, surfMem);
}

DDSurface::~DDSurface() {
    if (pDDSurf != nullptr) {
        pDDSurf->Release();
    }
}

void DDSurface::AllocateMemory(TDirectScreen* pScreen, SURFACEMEM surfMem) {
    AllocateMemory(&pScreen->pDD, surfMem);
}

void DDSurface::AllocateMemory(LPDIRECTDRAW4*, SURFACEMEM surfMem) {
    isTextureDirect3D = surfMem == TEXTURE_MEMORY;
    if (pDDSurf != nullptr) {
        pDDSurf->Release();
    }
    pDDSurf = new zg::SoftwareSurface(PixWidth, PixHeight);
}

// Surfaces in main memory are never lost.
BOOL DDSurface::CheckSurfaces() {
    return TRUE;
}
bool DDSurface::Restaure() {
    return true;
}

void DDSurface::ColorKey(DWORD c1, DWORD c2) {
    ColKey1 = c1;
    ColKey2 = c2;
    // The game only uses ranges of one colour.
    if (auto* surface = zg::surfaceOf(this)) {
        surface->colorKey = c1;
    }
}

void DDSurface::Draw(DDSurface* destination) {
    if (auto* target = zg::surfaceOf(destination)) {
        target->Blt(&DestRect, pDDSurf, &SrcRect, DDBLT_KEYSRC, nullptr);
    }
}

void DDSurface::DrawNoKey(DDSurface* destination) {
    if (auto* target = zg::surfaceOf(destination)) {
        target->Blt(&DestRect, pDDSurf, &SrcRect, 0, nullptr);
    }
}

void DDSurface::DrawNoKeyXY(DDSurface* destination, int X, int Y) {
    if (auto* target = zg::surfaceOf(destination)) {
        RECT moved{DestRect.left + X, DestRect.top + Y, DestRect.right + X, DestRect.bottom + Y};
        target->Blt(&moved, pDDSurf, &SrcRect, 0, nullptr);
    }
}

void DDSurface::DrawFast(DDSurface* destination, int PosX, int PosY) {
    if (auto* target = zg::surfaceOf(destination)) {
        target->BltFast(PosX, PosY, pDDSurf, &SrcRect, 0);
    }
}

void DDSurface::DrawFastCK(DDSurface* destination, int PosX, int PosY) {
    if (auto* target = zg::surfaceOf(destination)) {
        target->BltFast(PosX, PosY, pDDSurf, &SrcRect, DDBLTFAST_SRCCOLORKEY);
    }
}

// The pixels stay in main memory: locking only describes them in DDSurfDesc.
void DDSurface::Lock() {
    Lock2();
}
void DDSurface::Lock2() {
    if (pDDSurf != nullptr) {
        pDDSurf->Lock(nullptr, &DDSurfDesc, 0, nullptr);
    }
}
void DDSurface::UnLock() {}

void DDSurface::PutPixel(int X, int Y, unsigned int Col) {
    auto* surface = zg::surfaceOf(this);
    if (surface != nullptr && X >= 0 && Y >= 0 && X < surface->width() && Y < surface->height()) {
        surface->row(Y)[X] = Col;
    }
}

unsigned int DDSurface::GetPixel(int X, int Y) {
    auto* surface = zg::surfaceOf(this);
    if (surface != nullptr && X >= 0 && Y >= 0 && X < surface->width() && Y < surface->height()) {
        return surface->row(Y)[X];
    }
    return 0;
}

void DDSurface::LoadBitmap2Surf(const char* BitmapName) {
    if (BitmapName != nullptr) {
        DDReLoadBitmap(pDDSurf, BitmapName);
    }
}

void DDSurface::Fill(DWORD colFill) {
    if (auto* surface = zg::surfaceOf(this)) {
        surface->fill(colFill);
    }
}

// The original line algorithm, which skips the first row and column of the surface.
void DDSurface::Line(int X1, int Y1, int X2, int Y2, int Col) {
    const auto plot = [this, Col](double x, double y) {
        if (x > 0 && x < PixWidth && y > 0 && y < PixHeight) {
            PutPixel(static_cast<int>(x), static_cast<int>(y), static_cast<unsigned int>(Col));
        }
    };
    if (std::abs(X2 - X1) > std::abs(Y2 - Y1)) {
        if (X1 > X2) {
            std::swap(X1, X2);
            std::swap(Y1, Y2);
        }
        const double step = static_cast<double>(Y2 - Y1) / (X2 - X1);
        double y = Y1;
        for (int x = X1; x <= X2; ++x, y += step) {
            plot(x, y);
        }
    } else {
        if (Y1 > Y2) {
            std::swap(X1, X2);
            std::swap(Y1, Y2);
        }
        // A line of one point has no slope.
        const double step = Y2 == Y1 ? 0.0 : static_cast<double>(X2 - X1) / (Y2 - Y1);
        double x = X1;
        for (int y = Y1; y <= Y2; ++y, x += step) {
            plot(x, y);
        }
    }
}

void DDSurface::PutCroix(int X1, int Y1, int largeur, int longueur, int Col) {
    for (int i = -largeur / 2; i <= largeur / 2; ++i) {
        Line(X1 + i, Y1 - longueur / 2, X1 + i, Y1 + longueur / 2, Col);
        Line(X1 - longueur / 2, Y1 - i, X1 + longueur / 2, Y1 + i, Col);
    }
}

int DDSurface::getPixelFormat(LPDDPIXELFORMAT format) {
    *format = {sizeof(DDPIXELFORMAT), DDPF_RGB, 32, 0x00FF0000, 0x0000FF00, 0x000000FF};
    return DD_OK;
}

// Only used on the back buffer. The one font is the overlay's.
void DDSurface::TextSurf(int X, int Y, COLORREF Col, LPCTSTR Texte) {
    if (Texte != nullptr) {
        zg::text::add({X, Y, Col, Texte});
    }
}
void DDSurface::ChangeFont(const char*, int, int, int) {}

// ---------------------------------------------------------------- TDirectScreen
TDirectScreen::TDirectScreen(HWND Handle)
    : pDD(nullptr), pDDSPrimary(nullptr), pDDSBack(nullptr), pDDPal(nullptr), pDDClipper(nullptr),
      DDHandle(Handle), FullScreen(SCREEN_FULLSCREEN), ModeX(FALSE), Hardware(FALSE),
      HardwareClipping(FALSE), Screen_Width(SCREEN_WIDTH), Screen_Height(SCREEN_HEIGHT),
      Screen_Bits(SCREEN_BITS), g_rcViewport{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT},
      g_rcScreen{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT}, g_rcWindow{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT},
      pixelFormat(nullptr), pDDGammaControl(nullptr), lpGammaRamp{}, RedCoeff(1.0), GreenCoeff(1.0),
      BlueCoeff(1.0) {}

TDirectScreen::~TDirectScreen() {
    delete pDDSBack;
    delete pDDSPrimary;
}

void TDirectScreen::InitDDraw() {
    pDD = &directDraw;
    delete pDDSPrimary;
    delete pDDSBack;
    pDDSPrimary = new DDSurface(this, Screen_Width, Screen_Height);
    pDDSBack = new DDSurface(this, Screen_Width, Screen_Height);
}

// Full screen picture (the loading screen): as large as the back buffer allows, between black
// bands when the screen is wider than the picture.
BOOL TDirectScreen::LoadBitmap(const char* BitmapName) {
    auto* back = zg::surfaceOf(pDDSBack);
    if (back == nullptr || BitmapName == nullptr) {
        return FALSE;
    }
    IDirectDrawSurface4* picture =
        DDLoadAnyBitmapFromFile(pDD, const_cast<char*>(BitmapName), -1, -1);
    if (picture == nullptr) {
        return FALSE;
    }
    const auto& pixels = *static_cast<zg::SoftwareSurface*>(picture);
    const SDL_FRect fitted = zg::video::presentationRect(back->width(), back->height(),
                                                         {pixels.width(), pixels.height()});
    RECT target{static_cast<LONG>(fitted.x), static_cast<LONG>(fitted.y),
                static_cast<LONG>(fitted.x + fitted.w), static_cast<LONG>(fitted.y + fitted.h)};
    back->fill(0);
    back->Blt(&target, picture, nullptr, 0, nullptr);
    picture->Release();
    return TRUE;
}

// The surfaces have no palette: the colours are converted when the bitmaps are loaded.
BOOL TDirectScreen::LoadPalette(const char*) {
    return FALSE;
}

void TDirectScreen::Fill(DWORD ColFill) {
    if (pDDSBack != nullptr) {
        pDDSBack->Fill(ColFill);
    }
}

void TDirectScreen::BackLine(int X1, int Y1, int X2, int Y2, int Col) {
    if (pDDSBack != nullptr) {
        pDDSBack->Line(X1, Y1, X2, Y2, Col);
    }
}

// Outline of an isometric tile, whose top corner is (X, Y). Type 1 draws thick lines.
void TDirectScreen::BackISOTrapeze(int X, int Y, int Col, int Type) {
    constexpr int kHalfWidth = 19;
    constexpr int kHalfHeight = 10;
    const int corners[][2] = {{X, Y},
                              {X - kHalfWidth, Y + kHalfHeight},
                              {X, Y + 2 * kHalfHeight},
                              {X + kHalfWidth, Y + kHalfHeight},
                              {X, Y}};
    for (int i = 0; i < 4; ++i) {
        const auto [x1, y1] = corners[i];
        const auto [x2, y2] = corners[i + 1];
        BackLine(x1, y1, x2, y2, Col);
        if (Type == 1) {
            BackLine(x1, y1 + 1, x2, y2 + 1, Col);
        }
    }
}

// Without a window (tests), the frame stays in the back buffer.
HRESULT TDirectScreen::FlipSurfaces() {
    zg::text::endFrame();
    if (auto* back = zg::surfaceOf(pDDSBack)) {
        zg::video::present(*back);
    }
    return DD_OK;
}
// The window moves and resizes on its own: see game/main.cpp.
void TDirectScreen::UpdateWindowPos() {}
void TDirectScreen::ToggleFullScreenMode() {
    FullScreen = !FullScreen;
    zg::video::toggleFullscreen();
}
void TDirectScreen::ChangeGammaRamp() {
    zg::video::setGamma(lpGammaRamp.red, lpGammaRamp.green, lpGammaRamp.blue);
}

void TDirectScreen::SetGammaRamp(double& Rcoeff, double& Vcoeff, double& Bcoeff) {
    RedCoeff = Rcoeff;
    GreenCoeff = Vcoeff;
    BlueCoeff = Bcoeff;
    const auto scaled = [](int level, double coefficient) {
        return static_cast<WORD>(std::clamp(level * 256 * coefficient, 0.0, 65535.0));
    };
    for (int i = 0; i < 256; ++i) {
        lpGammaRamp.red[i] = scaled(i, RedCoeff);
        lpGammaRamp.green[i] = scaled(i, GreenCoeff);
        lpGammaRamp.blue[i] = scaled(i, BlueCoeff);
    }
}

// RGB(5:6:5), the format of nearly all graphics cards of the time.
WORD TDirectScreen::RGB24to16(DWORD col) {
    return RGBto16((col >> 16) & 0xFF, (col >> 8) & 0xFF, col & 0xFF);
}

WORD TDirectScreen::RGBto16(DWORD red, DWORD green, DWORD blue) {
    return static_cast<WORD>(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

// ----------------------------------------------------------------------- Errors
// The original only reported errors when built with DDLIB_DEBUG.
void MessageError(char* from, char* Erreur, int Gravite) {
    if (Gravite >= 2) {
        ZG_WARN(from, Erreur);
    }
}

void TraceErrorDD(HRESULT hErr, int Gravite) {
    if (FAILED(hErr) && Gravite >= 2) {
        ZG_WARN("DDlib", "surface error");
    }
}
