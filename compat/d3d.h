// SPDX-License-Identifier: GPL-3.0-or-later
//
// The few Direct3D names used by the interfaces of engine/D3DLib.h.
// The effects themselves are done in software by platform/sdl3/D3DLib.cpp.
#pragma once

#include "win32_compat.h"

using D3DCOLOR = DWORD;

constexpr int RGBA_GETALPHA(D3DCOLOR c) {
    return static_cast<int>(c >> 24);
}
constexpr int RGBA_GETRED(D3DCOLOR c) {
    return static_cast<int>((c >> 16) & 0xFF);
}
constexpr int RGBA_GETGREEN(D3DCOLOR c) {
    return static_cast<int>((c >> 8) & 0xFF);
}
constexpr int RGBA_GETBLUE(D3DCOLOR c) {
    return static_cast<int>(c & 0xFF);
}

constexpr D3DCOLOR D3DRGBA(float r, float g, float b, float a) {
    return (static_cast<DWORD>(static_cast<int>(a * 255)) << 24) |
           (static_cast<DWORD>(static_cast<int>(r * 255)) << 16) |
           (static_cast<DWORD>(static_cast<int>(g * 255)) << 8) |
           static_cast<DWORD>(static_cast<int>(b * 255));
}

struct D3DTLVERTEX {
    float sx, sy, sz, rhw;
    D3DCOLOR color;
    D3DCOLOR specular;
    float tu, tv;
};

struct D3DRECT {
    LONG x1, y1, x2, y2;
};
using LPD3DRECT = D3DRECT*;

struct D3DDEVICEDESC {
    DWORD dwSize;
};

struct IDirect3D3;
struct IDirect3DDevice3;
struct IDirect3DViewport3;
struct IDirect3DMaterial3;
struct IDirect3DTexture2;
using LPDIRECT3D3 = IDirect3D3*;
using LPDIRECT3DDEVICE3 = IDirect3DDevice3*;
using LPDIRECT3DVIEWPORT3 = IDirect3DViewport3*;
using LPDIRECT3DMATERIAL3 = IDirect3DMaterial3*;
using LPDIRECT3DTEXTURE2 = IDirect3DTexture2*;
