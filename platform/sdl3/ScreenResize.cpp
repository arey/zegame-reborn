// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScreenResize.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "MapLib.h"

namespace zg {

void resizeScreen(int width, int height) {
    if (DS == nullptr || (DS->Screen_Width == width && DS->Screen_Height == height)) {
        return;
    }
    SCREEN_WIDTH = width;
    SCREEN_HEIGHT = height;
    DS->Screen_Width = width;
    DS->Screen_Height = height;
    DS->g_rcViewport = DS->g_rcScreen = DS->g_rcWindow = {0, 0, width, height};
    DS->InitDDraw(); // new back buffer

    if (ViewMap != nullptr && MapNiveau != nullptr) {
        const int centreX = ViewMap->ScreenX + ViewMap->ScreenViewX / 2;
        const int centreY = ViewMap->ScreenY + ViewMap->ScreenViewY / 2;
        SolScroll->ChangeSolScrollVideoMode(width, height);
        ViewMap->ChangeSolScrollVideoMode(width, height);
        // How many tiles to draw: only computed when a level is loaded.
        ViewMap->CalcInfos(MapNiveau->NivWidth, MapNiveau->NivHeight);
        ViewMap->OldScreenX = ViewMap->ScreenX = centreX - width / 2;
        ViewMap->OldScreenY = ViewMap->ScreenY = centreY - height / 2;
        ViewMap->PosCoinUV();
    }
    if (D3D_SE != nullptr) {
        // Same night colour as InitPack_StartGame. The current period is kept.
        D3D_SE->CreateFilter(0x60000060, 0x0, 0, 0, width, height, D3DS->pD3DDevice);
    }
}

} // namespace zg
