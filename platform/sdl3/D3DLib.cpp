// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/D3DLib.h.
// S1 state: sprite geometry and the day/night transitions are the original code, kept as is.
// Blending itself is rewritten in software in S3.
// Reference: legacy/win32_directx/D3DLib.cpp.
#include "D3DLib.h"

#include <cstdlib>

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

TD3DScreen::~TD3DScreen() {}

void TD3DScreen::InitD3D() {}
void TD3DScreen::CleanD3D() {}
LPDIRECT3DDEVICE3 TD3DScreen::Get3DDevice() {
    return pD3DDevice;
}
void TD3DScreen::InitRenderScene3D() {}
void TD3DScreen::CloseRenderScene3D() {}
void TD3DScreen::Set3DRenderState(bool, bool, bool) {} // S3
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

void Sprite3DTile::SpriteRender() {} // S3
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

void TD3DSpecialEffect::RenderFilter(bool) {} // S3
void TD3DSpecialEffect::SetDevice3D(LPDIRECT3DDEVICE3 pDev) {
    pDevice3D = pDev;
}
