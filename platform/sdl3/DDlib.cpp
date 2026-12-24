// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/DDlib.h.
// S1 state: the engine links, but surfaces have no pixels yet and drawing does nothing.
// The 32-bit software renderer (S3) and the window (S4) fill in the empty bodies.
// Reference: legacy/win32_directx/DDlib.cpp.
#include "DDlib.h"

#include <algorithm>

TDirectScreen* DS = nullptr;
int SCREEN_WIDTH = 0, SCREEN_HEIGHT = 0, SCREEN_BITS = 16;
bool SCREEN_FULLSCREEN = false;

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
    // S3: allocate the XRGB8888 pixels.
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
}

// S3: pixels.
void DDSurface::Draw(DDSurface*) {}
void DDSurface::DrawNoKey(DDSurface*) {}
void DDSurface::DrawNoKeyXY(DDSurface*, int, int) {}
void DDSurface::DrawFast(DDSurface*, int, int) {}
void DDSurface::DrawFastCK(DDSurface*, int, int) {}
void DDSurface::Lock() {}
void DDSurface::Lock2() {}
void DDSurface::UnLock() {}
void DDSurface::PutPixel(int, int, unsigned int) {}
unsigned int DDSurface::GetPixel(int, int) {
    return 0;
}
void DDSurface::LoadBitmap2Surf(const char*) {}
void DDSurface::Fill(DWORD) {}
void DDSurface::Line(int, int, int, int, int) {}
void DDSurface::PutCroix(int, int, int, int, int) {}
int DDSurface::getPixelFormat(LPDDPIXELFORMAT) {
    return E_FAIL;
}

// S5: text.
void DDSurface::TextSurf(int, int, COLORREF, LPCTSTR) {}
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

// S3: surfaces and drawing.
void TDirectScreen::InitDDraw() {}
BOOL TDirectScreen::LoadBitmap(const char*) {
    return FALSE;
}
BOOL TDirectScreen::LoadPalette(const char*) {
    return FALSE;
}
void TDirectScreen::Fill(DWORD) {}
void TDirectScreen::BackLine(int, int, int, int, int) {}
void TDirectScreen::BackISOTrapeze(int, int, int, int) {}

// S4: window.
HRESULT TDirectScreen::FlipSurfaces() {
    return DD_OK;
}
void TDirectScreen::UpdateWindowPos() {}
void TDirectScreen::ToggleFullScreenMode() {
    FullScreen = !FullScreen;
}
void TDirectScreen::ChangeGammaRamp() {}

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
