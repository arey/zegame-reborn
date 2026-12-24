// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sprite effects written in MMX and x86 assembly in the original.
// S3 rewrites them in C++. Reference: legacy/win32_directx/DDLibAsm.cpp.
#include "DDLibAsm.h"
#include "DDlib.h"

void SpriteDrawShadow(int, int, int, DDSurface*, SpriteTileLib*) {}
void SpriteDrawShadowClip(int, int, int, DDSurface*, SpriteTileLib*) {}
void SpriteDrawShadowClip(int, int, DDSurface*, SpriteTile*) {}
void SpriteDrawShadowClip(DDSurface*, DDSurface*) {}
void NightFilter() {}
void SpriteDrawTransluenceClip(int, int, DDSurface*, SpriteTile*, int) {}
