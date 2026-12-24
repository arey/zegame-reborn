// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/DIlib.h: fills the engine's key variables from the actions of Input.h.
// Reference: legacy/win32_directx/DIlib.cpp.
#include "ZeNain.h" // first: the other engine headers need it

#include "DIlib.h"

#include "Input.h"
#include "PersoLib.h"

#include <cstring>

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

// The gamepad is ready even when none is plugged in yet.
void TDirectInput::CreateDevice(BOOL bClavier, BOOL, BOOL bJoy) {
    static_assert(zg::input::kActionCount <= sizeof(Keys));
    bKeyBoard = bClavier != FALSE;
    bKeyboardActif = bKeyBoard;
    bJoypad = bJoy != FALSE;
    bJoypadActif = bJoypad;
}

// One call per logic frame. Keys[] holds one entry per action.
void TDirectInput::AnalyseKeys() {
    using zg::input::Action;
    const zg::input::Snapshot now = zg::input::poll(bJoypadActif);
    for (int i = 0; i < zg::input::kActionCount; ++i) {
        Keys[i] = bKeyboardActif && now.down[i] ? static_cast<char>(0x80) : 0;
    }
    const auto down = [this](Action action) -> BOOL {
        return (Keys[static_cast<int>(action)] & 0x80) != 0;
    };
    const auto step = [this](BYTE state, Action action) {
        return TouchesPlus(state, static_cast<BYTE>(action));
    };
    bAnalogic = now.analog;
    iAnalogicPercent = now.analogPercent;
    bForceFeedback = bJoypadActif && zg::input::canRumble();

    Key_UP = down(Action::Up);
    Key_DOWN = down(Action::Down);
    Key_LEFT = down(Action::Left);
    Key_RIGHT = down(Action::Right);
    Key_npE = down(Action::East);
    Key_npSE = down(Action::SouthEast);
    Key_npS = down(Action::South);
    Key_npSO = down(Action::SouthWest);
    Key_npO = down(Action::West);
    Key_npNO = down(Action::NorthWest);
    Key_npN = down(Action::North);
    Key_npNE = down(Action::NorthEast);
    Key_LCTRL = down(Action::Hit);
    Key_LSHIFT = down(Action::Run);
    Key_LALT = down(Action::WalkSlowly);
    Key_SPACE = down(Action::Use);
    Key_BACKSLASH = down(Action::Jump);
    Key_K = down(Action::Die);
    Key_1 = down(Action::Weapon1);
    Key_2 = down(Action::Weapon2);
    Key_3 = down(Action::Weapon3);
    Key_INSERT = down(Action::RedDown);
    Key_DELETE = down(Action::RedUp);
    Key_PAGEUP = down(Action::GreenDown);
    Key_PAGEDOWN = down(Action::GreenUp);
    Key_HOME = down(Action::BlueDown);
    Key_END = down(Action::BlueUp);
    Key_BACKSPACE = down(Action::GammaReset);
    // Escape opens the menu of the program (game/main.cpp) instead of quitting at once.
    Key_ESCAPE = FALSE;

    Key_PLUS = step(Key_PLUS, Action::Faster);
    Key_MOINS = step(Key_MOINS, Action::Slower);
    Key_PAUSE = step(Key_PAUSE, Action::Pause);
    Key_F1 = step(Key_F1, Action::Help);
    Key_F2 = step(Key_F2, Action::FrameRate);
    Key_F3 = step(Key_F3, Action::RefreshMode);
    Key_F4 = step(Key_F4, Action::Layers);
    Key_F5 = step(Key_F5, Action::Ground);
    Key_F6 = step(Key_F6, Action::Collisions);
    Key_F7 = step(Key_F7, Action::Joypad);
    Key_F8 = step(Key_F8, Action::DayNight);
    Key_F12 = step(Key_F12, Action::DebugPanel);

    // The original read the wrong key here (only the joypad could change the weapon), and did
    // not load the pictures of the new weapon. Both are done by pressing its number.
    Key_GRAVE = EVENTKEY_RELACHE;
    static BYTE change = EVENTKEY_RELACHE;
    change = step(change, Action::ChangeWeapon);
    if (change == EVENTKEY_APPUYE && Hero != nullptr && !Key_1 && !Key_2 && !Key_3) {
        const int next = (Hero->ArmeEnMain + 1) % NbWeapons;
        (next == NOWEAPON ? Key_1 : next == EPEE1 ? Key_2 : Key_3) = TRUE;
    }
}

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
