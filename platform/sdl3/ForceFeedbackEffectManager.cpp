// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/ForceFeedbackEffectManager.h: the force feedback of DirectInput becomes
// the rumble of the gamepad. The manager always exists, as a gamepad can be plugged in later.
// Reference: legacy/win32_directx/ForceFeedbackEffectManager.cpp.
#include "ForceFeedbackEffectManager.h"

#include "Input.h"

ForceFeedbackEffectManager::ForceFeedbackEffectManager(LPDIRECTINPUTDEVICE2 joy) : lpDevice(joy) {}
ForceFeedbackEffectManager::~ForceFeedbackEffectManager() {}
void ForceFeedbackEffectManager::Init() {}
void ForceFeedbackEffectManager::Clear() {}

// The original played a force falling from 100 % to 60 % during 0.8 s.
void ForceFeedbackEffectManager::playBumpIntoWall(Personnage*, DecorsObjet*) {
    zg::input::rumble(0xC000, 0x6000, 800);
}

void InitGame_ForceFeedbackEffectManager() {
    (new ForceFeedbackEffectManager(nullptr))->Init();
}

void CloseGame_ForceFeedbackEffectManager() {
    delete ForceFeedbackEffectManager::getSingletonPtr();
}
