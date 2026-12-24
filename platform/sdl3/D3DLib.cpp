// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/D3DLib.h.
// Sprite geometry and the day/night transitions are the original code, kept as is. The blending
// that the graphics card did is done in software.
// Reference: legacy/win32_directx/D3DLib.cpp.
#include "D3DLib.h"

#include "PixelOps.h"
#include "SoftwareSurface.h"

#include <cmath>
#include <cstdlib>

// Render states of the original device that the game changes.
struct IDirect3DDevice3 {
    TD3DScreen* screen;
    bool alphaBlending = false;
    bool alphaTesting = false;
};

TD3DScreen* D3DS = nullptr;
TD3DSpecialEffect* D3D_SE = nullptr;
bool SCREEN_DIRECT3D = true;

namespace {

D3DTLVERTEX Vertex(int x, int y, D3DCOLOR color, D3DCOLOR specular, float u, float v) {
    return {static_cast<float>(x), static_cast<float>(y), 0.0f, 1.0f, color, specular, u, v};
}

} // namespace

// ------------------------------------------------------------------- TD3DScreen
TD3DScreen::TD3DScreen(HWND i_Hand)
    : TDirectScreen(i_Hand), pD3D(nullptr), pD3DDevice(nullptr), pD3DViewport(nullptr),
      pD3DMaterial(nullptr), devDescHEL{}, devDescHAL{}, pD3DViewportRect(nullptr),
      supportAlphaBlend(true), supportAlphaTest(true), Hardware3D(false) {}

TD3DScreen::~TD3DScreen() {
    CleanD3D();
}

void TD3DScreen::InitD3D() {
    CleanD3D();
    pD3DDevice = new IDirect3DDevice3{this};
}
void TD3DScreen::CleanD3D() {
    delete pD3DDevice;
    pD3DDevice = nullptr;
}
LPDIRECT3DDEVICE3 TD3DScreen::Get3DDevice() {
    return pD3DDevice;
}
// The original cleared the screen and a depth buffer that did not exist: the call failed and
// nothing was cleared.
void TD3DScreen::InitRenderScene3D() {}
void TD3DScreen::CloseRenderScene3D() {}
// Specular light is not reproduced: the only 3D sprites of the game have none.
void TD3DScreen::Set3DRenderState(bool alpha_blending, bool alpha_testing, bool) {
    if (pD3DDevice != nullptr) {
        pD3DDevice->alphaBlending = alpha_blending;
        pD3DDevice->alphaTesting = alpha_testing;
    }
}
void TD3DScreen::TraceErrorD3D(HRESULT hErr, int Gravite) {
    TraceErrorDD(hErr, Gravite);
}
void TD3DScreen::ToggleFullScreenMode() {
    TDirectScreen::ToggleFullScreenMode();
}

// ----------------------------------------------------------------- Sprite3DTile
Sprite3DTile::Sprite3DTile()
    : TexU1(0), TexV1(0), TexU2(0), TexV2(0), ScrX1(0), ScrY1(0), ScrX2(0), ScrY2(0), cColor(0),
      cSpecular(0), vSpriteVertices{}, pDevice(nullptr), pTexture(nullptr), pDDSurface(nullptr) {
    TypeSprite = SPRITE_TILE_3D;
}

void Sprite3DTile::Create3DSprite(LPDIRECT3DDEVICE3 pDev, D3DCOLOR i_col, D3DCOLOR i_spec,
                                  float tu1, float tv1, float tu2, float tv2, DDSurface& frame) {
    cColor = i_col;
    cSpecular = i_spec;
    TexU1 = tu1;
    TexV1 = tv1;
    TexU2 = tu2;
    TexV2 = tv2;
    pDevice = pDev;
    pDDSurface = &frame;
    RefreshVertices();
}

// Draws the textured rectangle. Its colour key is transparent, its colour is tinted by the one of
// the first vertex, and the alpha of that vertex is its opacity.
void Sprite3DTile::SpriteRender() {
    const auto* texture = zg::surfaceOf(pDDSurface);
    auto* target = pDevice != nullptr ? zg::surfaceOf(pDevice->screen->pDDSBack) : nullptr;
    if (texture == nullptr || target == nullptr) {
        return;
    }
    const D3DCOLOR color = vSpriteVertices[0].color;
    const auto alpha = static_cast<uint32_t>(RGBA_GETALPHA(color));
    if (pDevice->alphaTesting && alpha < 8) { // D3DRENDERSTATE_ALPHAREF of the original
        return;
    }
    const int left = static_cast<int>(std::lround(TexU1 * static_cast<float>(texture->width())));
    const int top = static_cast<int>(std::lround(TexV1 * static_cast<float>(texture->height())));
    const int right = static_cast<int>(std::lround(TexU2 * static_cast<float>(texture->width())));
    const int bottom = static_cast<int>(std::lround(TexV2 * static_cast<float>(texture->height())));
    const int width = ScrX2 - ScrX1;
    const int height = ScrY2 - ScrY1;
    for (int j = std::max(0, -ScrY1); j < std::min(height, target->height() - ScrY1); ++j) {
        const int v = top + j * (bottom - top) / height;
        if (v < 0 || v >= texture->height()) {
            continue;
        }
        for (int i = std::max(0, -ScrX1); i < std::min(width, target->width() - ScrX1); ++i) {
            const int u = left + i * (right - left) / width;
            if (u < 0 || u >= texture->width()) {
                continue;
            }
            const uint32_t texel = texture->row(v)[u];
            if (texture->colorKey && zg::sameColor(texel, *texture->colorKey)) {
                continue;
            }
            const uint32_t tinted = zg::modulatePixel(texel, color);
            uint32_t& pixel = target->row(ScrY1 + j)[ScrX1 + i];
            pixel = pDevice->alphaBlending ? zg::alphaBlendPixel(tinted, pixel, alpha) : tinted;
        }
    }
}
void Sprite3DTile::SpriteRender(int x, int y) {
    SetScreenCoord(x, y);
    SpriteRender();
}
void Sprite3DTile::SetDirect3DDevice(LPDIRECT3DDEVICE3 pDev) {
    pDevice = pDev;
}

//=== Recalcule les vertices d'aprés la position du sprite sur l'écran =======//
void Sprite3DTile::RefreshVertices() {
    vSpriteVertices[0] = Vertex(ScrX1, ScrY1, cColor, cSpecular, TexU1, TexV1);
    vSpriteVertices[1] = Vertex(ScrX2, ScrY1, cColor, cSpecular, TexU2, TexV1);
    vSpriteVertices[2] = Vertex(ScrX1, ScrY2, cColor, cSpecular, TexU1, TexV2);
    vSpriteVertices[3] = Vertex(ScrX2, ScrY2, cColor, cSpecular, TexU2, TexV2);
}
//----------------------------------------------------------------------------//

//=== Rafraîchit seulement la position du sprite 3D ==========================//
void Sprite3DTile::RefreshPosition() {
    vSpriteVertices[0].sx = (float)ScrX1;
    vSpriteVertices[0].sy = (float)ScrY1;
    vSpriteVertices[1].sx = (float)ScrX2;
    vSpriteVertices[1].sy = (float)ScrY1;
    vSpriteVertices[2].sx = (float)ScrX1;
    vSpriteVertices[2].sy = (float)ScrY2;
    vSpriteVertices[3].sx = (float)ScrX2;
    vSpriteVertices[3].sy = (float)ScrY2;
}
//----------------------------------------------------------------------------//

//=== Positionne le sprite sur l'écran =======================================//
// -> le sprite conserve sa taille d'origine
void Sprite3DTile::SetScreenCoord(int x, int y) {
    ScrX1 = x;
    ScrY1 = y;
    ScrX2 = x + Width;
    ScrY2 = y + Height;
    RefreshPosition();
}
// -> redimensionné pour l'occasion
void Sprite3DTile::SetScreenCoord(int x1, int y1, int x2, int y2) {
    ScrX1 = x1;
    ScrY1 = y1;
    ScrX2 = x2;
    ScrY2 = y2;
    RefreshPosition();
}
// -> zoomé
void Sprite3DTile::SetScreenCoord(int x, int y, float zoom) {
    ScrX1 = x;
    ScrY1 = y;
    ScrX2 = (int)(x + Width * zoom);
    ScrY2 = (int)(y + Height * zoom);
    RefreshPosition();
}
//----------------------------------------------------------------------------//

//=== Positionne le sprite sur la texture ====================================//
void Sprite3DTile::SetTextureCoord(float u1, float v1, float u2, float v2) {
    TexU1 = u1;
    TexV1 = v1;
    TexU2 = u2;
    TexV2 = v2;
    RefreshVertices();
}
//----------------------------------------------------------------------------//

//=== Redéfini les couleurs d'un point de la texture =========================//
void Sprite3DTile::SetVertexColor(int numVertex, D3DCOLOR col, D3DCOLOR spec) {
    vSpriteVertices[numVertex].color = col;
    vSpriteVertices[numVertex].color = spec;
}
//----------------------------------------------------------------------------//

// ------------------------------------------------------------ TD3DSpecialEffect
//=== Constructeutr par dééfait ==============================================//
TD3DSpecialEffect::TD3DSpecialEffect() {
    transition = false;
    colDay.SetColor(0x0);                          // Couleur transparente
    actualColor = nextColor = deltaColor = colDay; // Jamais initialisées à l'origine
    sePresHour = seFutHour = HOUR_NONE;
    pDevice3D = NULL;
}
//----------------------------------------------------------------------------//

//=== Crée le filtre en lui passant tous les paramètres requis ===============//
void TD3DSpecialEffect::CreateFilter(DWORD night, DWORD fog, int x, int y, int w, int h,
                                     LPDIRECT3DDEVICE3 pDev) {
    colNight.SetColor(night);
    colFog.SetColor(fog);
    filX = x;
    filY = y;
    filWidth = w;
    filHeight = h;
    pDevice3D = pDev;
    vScreenFilter[0] = Vertex(filX, filY, actualColor.GetColor(), 0x0, 0, 0);
    vScreenFilter[1] = Vertex(filX + filWidth, filY, actualColor.GetColor(), 0x0, 0, 0);
    vScreenFilter[2] = Vertex(filX, filY + filHeight, actualColor.GetColor(), 0x0, 0, 0);
    vScreenFilter[3] = Vertex(filX + filWidth, filY + filHeight, actualColor.GetColor(), 0x0, 0, 0);
}
//----------------------------------------------------------------------------//

//=== Change de période journalière brusquement ==============================//
void TD3DSpecialEffect::SetState(eHOUR state) {
    seFutHour = state;
    sePresHour = state;
    switch (state) {
    case HOUR_DAY:
        actualColor = colDay;
        break;
    case HOUR_NIGHT:
        actualColor = colNight;
        break;
    case HOUR_FOG:
        actualColor = colFog;
        break;
    case HOUR_NONE:
        break;
    }
    RefreshColorFilter();
    transition = false;
}
//----------------------------------------------------------------------------//

//=== Change de période en fading ============================================//
void TD3DSpecialEffect::ChangeState(
    eHOUR state) { // Vérifie que l'on ne soit pas déjà à cette période
    if (sePresHour == state)
        return;

    // Calcule les différents delta à parcourir avant d'atteindre la couleur désirée
    switch (state) {
    case HOUR_DAY:
        nextColor = colDay;
        break;
    case HOUR_NIGHT:
        nextColor = colNight;
        break;
    case HOUR_FOG:
        nextColor = colFog;
        break;
    case HOUR_NONE:
        break;
    }
    deltaColor.red = (nextColor.red - actualColor.red) / 100;
    deltaColor.blue = (nextColor.blue - actualColor.blue) / 100;
    deltaColor.green = (nextColor.green - actualColor.green) / 100;
    deltaColor.alpha = (nextColor.alpha - actualColor.alpha) / 100;

    seFutHour = state;
    transition = true;
}
//----------------------------------------------------------------------------//

//=== Met à jour des couleurs du filtre ======================================//
void TD3DSpecialEffect::RefreshColorFilter() {
    vScreenFilter[0].color = actualColor.GetColor();
    vScreenFilter[1].color = actualColor.GetColor();
    vScreenFilter[2].color = actualColor.GetColor();
    vScreenFilter[3].color = actualColor.GetColor();
}
//----------------------------------------------------------------------------//

//=== Update le filtre écran =================================================//
void TD3DSpecialEffect::UpdateSE() {
    //*** En attendant de gérer convenablement le jour et la nuit *************//
    if ((!transition) && ((rand() % 1000) == 499)) {
        if (sePresHour == HOUR_DAY)
            ChangeState(HOUR_NIGHT);
        else
            ChangeState(HOUR_DAY);
    }
    //*************************************************************************//

    // Sort si il n'y a rien à faire
    if (!transition)
        return;

    // Actualise la couleur du filtre courant
    actualColor.red += deltaColor.red;
    actualColor.green += deltaColor.green;
    actualColor.blue += deltaColor.blue;
    actualColor.alpha += deltaColor.alpha;
    RefreshColorFilter();

    // Vérifie que l'on ne soit pas arrivé à la couleur recherchée
    if (actualColor.IsSimilaire(nextColor)) {
        sePresHour = seFutHour;
        transition = false;
    }
}
//----------------------------------------------------------------------------//

// Day, night and fog: a translucent rectangle over the screen. It changes no render state, so
// there is nothing to back up.
void TD3DSpecialEffect::RenderFilter(bool) {
    auto* target = pDevice3D != nullptr ? zg::surfaceOf(pDevice3D->screen->pDDSBack) : nullptr;
    const D3DCOLOR color = vScreenFilter[0].color;
    const auto alpha = static_cast<uint32_t>(RGBA_GETALPHA(color));
    if (target == nullptr || actualColor.alpha <= 0) {
        return;
    }
    for (int y = std::max(filY, 0); y < std::min(filY + filHeight, target->height()); ++y) {
        for (int x = std::max(filX, 0); x < std::min(filX + filWidth, target->width()); ++x) {
            target->row(y)[x] = zg::alphaBlendPixel(color, target->row(y)[x], alpha);
        }
    }
}
void TD3DSpecialEffect::SetDevice3D(LPDIRECT3DDEVICE3 pDev) {
    pDevice3D = pDev;
}
