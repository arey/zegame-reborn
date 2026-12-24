// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/ForceFeedbackEffectManager.h. S5 maps it to SDL gamepad rumble; until
// then no device supports force feedback, so the manager is never created.
// Reference: legacy/win32_directx/ForceFeedbackEffectManager.cpp.
#include "ForceFeedbackEffectManager.h"

ForceFeedbackEffectManager::ForceFeedbackEffectManager(LPDIRECTINPUTDEVICE2 joy) : lpDevice(joy) {}
ForceFeedbackEffectManager::~ForceFeedbackEffectManager() {}
void ForceFeedbackEffectManager::Init() {}
void ForceFeedbackEffectManager::Clear() {}
void ForceFeedbackEffectManager::playBumpIntoWall(Personnage*, DecorsObjet*) {}

void InitGame_ForceFeedbackEffectManager() {
    if (DI == nullptr || !DI->isForceFeedback()) {
        return;
    }
    (new ForceFeedbackEffectManager(DI->getJoystickDevice()))->Init();
}

void CloseGame_ForceFeedbackEffectManager() {
    delete ForceFeedbackEffectManager::getSingletonPtr();
}
