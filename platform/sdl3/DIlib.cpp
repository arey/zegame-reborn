// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/DIlib.h.
// S1 state: no device is read, every key stays released. S5 adds keyboard and gamepad.
// Reference: legacy/win32_directx/DIlib.cpp.
#include "DIlib.h"

TDirectInput* DI = NULL;
// états des TOUCHES  enfoncées ou relâchées  (enfoncées == TRUE)
BOOL Key_UP, Key_DOWN, Key_LEFT, Key_RIGHT, // 4 flèches
                                            // pavé numérique
    Key_npE, Key_npSE, Key_npS, Key_npSO, Key_npO, Key_npNO, Key_npN, Key_npNE,
    // Espace, Contrôle et Alternative
    Key_SPACE, Key_LSHIFT, Key_LCTRL, Key_LALT,
    // Escape
    Key_ESCAPE,
    // Touches caractères
    Key_K,
    // Chiffres
    Key_1, Key_2, Key_3,
    // Ponctuation & autres
    Key_BACKSLASH,
    // 6+1 touches utilisés par le GammaControl
    Key_INSERT, Key_DELETE, Key_PAGEUP, Key_PAGEDOWN, Key_END, Key_HOME, Key_BACKSPACE;

// états plus affinés des TOUCHES rien=0; appuyée=1; enfoncée=2; relâchée=3;
BYTE Key_ENTER = 0, Key_PLUS = 0, Key_MOINS = 0, Key_F1, Key_F2, Key_F3, Key_F4, Key_F5, Key_F6,
     Key_F7, Key_F8, Key_F12, Key_GRAVE = 0, Key_PAUSE = 0;

TDirectInput::TDirectInput(HWND Hand)
    : pDI(nullptr), pDIKeyBoard(nullptr), Keys{}, bKeyBoard(false), bKeyboardActif(false),
      pDIJoypad(nullptr), bJoypad(false), bJoypadActif(false), bForceFeedback(false), axeX(0),
      axeY(0), axeZ(0), joyButtons{}, iGranularityX(JOYSTICK_RANGE_MAX_X),
      iGranularityY(JOYSTICK_RANGE_MAX_Y), bAnalogic(false), iAnalogicPercent(100), DIHandle(Hand) {
}

TDirectInput::~TDirectInput() {}

void TDirectInput::CreateDevice(BOOL bClavier, BOOL, BOOL) {
    bKeyBoard = bClavier != FALSE;
    bKeyboardActif = bKeyBoard;
}

void TDirectInput::AnalyseKeys() {} // S5

void TDirectInput::ReActive() {
    ReActive(true, true, true);
}
void TDirectInput::ReActive(bool bClavier, bool, bool bJoy) {
    bKeyboardActif = bKeyboardActif || (bClavier && bKeyBoard);
    bJoypadActif = bJoypadActif || (bJoy && bJoypad);
}

void TDirectInput::UnActive() {
    UnActive(true, true, true);
}
void TDirectInput::UnActive(bool bClavier, bool, bool bJoy) {
    bKeyboardActif = bKeyboardActif && !bClavier;
    bJoypadActif = bJoypadActif && !bJoy;
}

namespace {

// 0 released, 1 just pressed, 2 held, 3 just released: one step per logic frame.
BYTE NextKeyState(BYTE state, bool down) {
    switch (state) {
    case EVENTKEY_RELACHE:
        return down ? EVENTKEY_APPUYE : EVENTKEY_RELACHE;
    case EVENTKEY_APPUYE:
        return EVENTKEY_ENFONCEE;
    case EVENTKEY_ENFONCEE:
        return down ? EVENTKEY_ENFONCEE : EVENTKEY_RELACHEE;
    default:
        return EVENTKEY_RELACHE;
    }
}

} // namespace

BYTE TDirectInput::TouchesPlus(BYTE Touch, BYTE TouchConst) {
    return NextKeyState(Touch, (Keys[TouchConst] & 0x80) != 0);
}

BYTE TDirectInput::JoyBoutonsPlus(BYTE Bouton, BYTE BoutonConst) {
    return NextKeyState(Bouton, (joyButtons[BoutonConst] & 0x80) != 0);
}

void TraceErrorDI(HRESULT hErr, int Gravite) {
    if (FAILED(hErr) && Gravite >= 2) {
        ZG_WARN("DIlib", "input error");
    }
}
