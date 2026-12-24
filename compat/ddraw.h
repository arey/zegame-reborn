// SPDX-License-Identifier: GPL-3.0-or-later
//
// The few DirectDraw names used by the interfaces of engine/DDlib.h.
// This is not a DirectDraw emulation: surfaces are created by platform/sdl3/ and the
// software renderer replaces these calls in S3.
#pragma once

#include "win32_compat.h"

constexpr HRESULT DD_OK = 0;
constexpr HRESULT DDERR_SURFACEBUSY = static_cast<HRESULT>(0x887601AEu);
constexpr HRESULT DDERR_SURFACELOST = static_cast<HRESULT>(0x887601C2u);
constexpr HRESULT DDERR_WRONGMODE = static_cast<HRESULT>(0x8876024Bu);

constexpr DWORD DDSD_CAPS = 0x00000001;
constexpr DWORD DDSD_HEIGHT = 0x00000002;
constexpr DWORD DDSD_WIDTH = 0x00000004;
constexpr DWORD DDSD_PITCH = 0x00000008;
constexpr DWORD DDSD_LPSURFACE = 0x00000800;
constexpr DWORD DDSD_PIXELFORMAT = 0x00001000;
constexpr DWORD DDSCAPS_OFFSCREENPLAIN = 0x00000040;
constexpr DWORD DDSCAPS_SYSTEMMEMORY = 0x00000800;
constexpr DWORD DDPF_RGB = 0x00000040;
constexpr DWORD DDLOCK_SURFACEMEMORYPTR = 0x00000000;
constexpr DWORD DDLOCK_WAIT = 0x00000001;
constexpr DWORD DDLOCK_WRITEONLY = 0x00000020;
constexpr DWORD DDBLT_KEYSRC = 0x00008000;
constexpr DWORD DDBLT_WAIT = 0x01000000;
constexpr DWORD DDBLTFAST_SRCCOLORKEY = 0x00000001;
constexpr DWORD DDBLTFAST_WAIT = 0x00000010;

struct DDPIXELFORMAT {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwRGBBitCount;
    DWORD dwRBitMask;
    DWORD dwGBitMask;
    DWORD dwBBitMask;
};
using LPDDPIXELFORMAT = DDPIXELFORMAT*;

struct DDSCAPS2 {
    DWORD dwCaps;
    DWORD dwCaps2;
};

struct DDSURFACEDESC2 {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwHeight;
    DWORD dwWidth;
    LONG lPitch;
    void* lpSurface;
    DDPIXELFORMAT ddpfPixelFormat;
    DDSCAPS2 ddsCaps;
};

struct DDGAMMARAMP {
    WORD red[256];
    WORD green[256];
    WORD blue[256];
};

struct IDirectDrawClipper;
struct IDirectDrawPalette;
struct IDirectDrawGammaControl;

// Reference-counted surface, implemented in platform/sdl3/.
struct IDirectDrawSurface4 {
    virtual void Release() = 0;
    virtual HRESULT Lock(RECT* area, DDSURFACEDESC2* desc, DWORD flags, HANDLE event) = 0;
    virtual HRESULT Unlock(RECT* area) = 0;
    virtual HRESULT Blt(RECT* destination, IDirectDrawSurface4* source, RECT* area, DWORD flags,
                        void* effects) = 0;
    virtual HRESULT BltFast(int x, int y, IDirectDrawSurface4* source, RECT* area, DWORD flags) = 0;
    virtual HRESULT SetClipper(IDirectDrawClipper* clipper) = 0;
    virtual HRESULT IsLost() = 0;
    virtual HRESULT Restore() = 0;

  protected:
    ~IDirectDrawSurface4() = default;
};

struct IDirectDraw4 {
    virtual void Release() = 0;
    virtual HRESULT CreateSurface(DDSURFACEDESC2* desc, IDirectDrawSurface4** surface,
                                  void* outer) = 0;

  protected:
    ~IDirectDraw4() = default;
};

using LPDIRECTDRAW4 = IDirectDraw4*;
using LPDIRECTDRAWSURFACE4 = IDirectDrawSurface4*;
using LPDIRECTDRAWCLIPPER = IDirectDrawClipper*;
using LPDIRECTDRAWPALETTE = IDirectDrawPalette*;
using LPDIRECTDRAWGAMMACONTROL = IDirectDrawGammaControl*;
