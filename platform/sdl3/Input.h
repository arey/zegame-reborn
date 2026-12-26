// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keyboard and gamepad: physical keys and buttons are bound to the game's actions. The engine
// reads them through TDirectInput (DIlib.cpp), one state per logic frame.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace zg::input {

enum class Action {
    Up,
    Down,
    Left,
    Right,
    North, // the eight directions of the numeric pad
    NorthEast,
    East,
    SouthEast,
    South,
    SouthWest,
    West,
    NorthWest,
    Hit,
    Run,
    WalkSlowly,
    Use,
    Jump,
    ChangeWeapon,
    Weapon1,
    Weapon2,
    Weapon3,
    Die,
    Pause,
    Faster,
    Slower,
    Help,
    FrameRate,
    RefreshMode,
    Layers,
    Ground,
    Collisions,
    Joypad,
    DayNight,
    DebugPanel,
    GammaReset,
    RedDown,
    RedUp,
    GreenDown,
    GreenUp,
    BlueDown,
    BlueUp,
    Count
};
inline constexpr int kActionCount = static_cast<int>(Action::Count);

struct Binding {
    // SDL_SCANCODE_UNKNOWN: nothing. Scancodes are positions, so AZERTY and QWERTY players
    // press the same keys.
    std::array<SDL_Scancode, 2> keys{SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN};
    SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
    bool operator==(const Binding&) const = default;
};
using Bindings = std::array<Binding, kActionCount>;

const Bindings& defaultBindings();
Bindings& bindings(); // the ones in use

const char* actionKey(Action action);   // its name in ZeGame.ini
const char* actionLabel(Action action); // shown to the player, in French

// Values of the [Keys] and [Gamepad] sections of ZeGame.ini: "Up,Keypad 8", "dpup", "none".
std::string keysToText(const Binding& binding);
std::string buttonToText(const Binding& binding);
// Keep the binding as it is and return false when the text is not understood.
bool keysFromText(std::string_view text, Binding& binding);
bool buttonFromText(std::string_view text, Binding& binding);

// Feeds the state of the devices. Gamepads are opened as they are plugged in.
void handleEvent(const SDL_Event& event);
// The touch controls of the browser version. The stick is as for applyStick(), and an action is
// named as in ZeGame.ini; false when the name is unknown.
void setTouchStick(int x, int y);
bool setTouchAction(std::string_view key, bool down);
// Forgets every key held: the window lost the focus or a menu took the keyboard.
void releaseAll();

// What the player asks for during one logic frame.
struct Snapshot {
    std::array<bool, kActionCount> down{};
    // A stick, when it (and neither the arrows nor the d-pad) moves the hero.
    bool analog = false;
    int analogPercent = 100; // walking speed
    bool pressed(Action action) const { return down[static_cast<int>(action)]; }
};
// A key pressed and released since the last call still counts once.
Snapshot poll(bool useGamepad);

// The stick: x and y from -1000 to 1000, y towards the bottom. Sets the directions, Run and
// WalkSlowly in the snapshot. Separate from poll() for the tests.
void applyStick(int x, int y, Snapshot& snapshot);

bool canRumble();
void rumble(Uint16 low, Uint16 high, Uint32 milliseconds);

void closeGamepads();

} // namespace zg::input
