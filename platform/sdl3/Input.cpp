// SPDX-License-Identifier: GPL-3.0-or-later
#include "Input.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

namespace zg::input {
namespace {

constexpr int kStickWalk = 300; // out of 1000, as in the original
constexpr int kStickRun = 950;
constexpr int kTriggerPressed = 16000; // out of 32767

struct ActionInfo {
    const char* key;
    const char* label;
    SDL_Scancode first = SDL_SCANCODE_UNKNOWN;
    SDL_Scancode second = SDL_SCANCODE_UNKNOWN;
    SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
};

#ifdef __EMSCRIPTEN__
// Not Ctrl: with the jump, on W in AZERTY, it would close the browser tab.
constexpr SDL_Scancode kHitKeys[] = {SDL_SCANCODE_X, SDL_SCANCODE_UNKNOWN};
#else
constexpr SDL_Scancode kHitKeys[] = {SDL_SCANCODE_LCTRL, SDL_SCANCODE_X};
#endif

// The keys of 1999 come first. In the order of Action.
constexpr ActionInfo kActions[] = {
    {"MoveUp", "Haut", SDL_SCANCODE_UP, {}, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"MoveDown", "Bas", SDL_SCANCODE_DOWN, {}, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"MoveLeft", "Gauche", SDL_SCANCODE_LEFT, {}, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"MoveRight", "Droite", SDL_SCANCODE_RIGHT, {}, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"KeypadN", "Pavé : nord", SDL_SCANCODE_KP_8},
    {"KeypadNE", "Pavé : nord-est", SDL_SCANCODE_KP_9},
    {"KeypadE", "Pavé : est", SDL_SCANCODE_KP_6},
    {"KeypadSE", "Pavé : sud-est", SDL_SCANCODE_KP_3},
    {"KeypadS", "Pavé : sud", SDL_SCANCODE_KP_2},
    {"KeypadSW", "Pavé : sud-ouest", SDL_SCANCODE_KP_1},
    {"KeypadW", "Pavé : ouest", SDL_SCANCODE_KP_4},
    {"KeypadNW", "Pavé : nord-ouest", SDL_SCANCODE_KP_7},
    {"Hit", "Frapper", kHitKeys[0], kHitKeys[1], SDL_GAMEPAD_BUTTON_WEST},
    {"Run", "Courir", SDL_SCANCODE_LSHIFT, {}, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"WalkSlowly", "Marcher lentement", SDL_SCANCODE_LALT, {}, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"Use", "Utiliser, fouiller, parler", SDL_SCANCODE_SPACE, {}, SDL_GAMEPAD_BUTTON_EAST},
    // The key right of the left shift: W on a French keyboard.
    {"Jump", "Sauter", SDL_SCANCODE_Z, {}, SDL_GAMEPAD_BUTTON_SOUTH},
    {"ChangeWeapon", "Changer d'arme", SDL_SCANCODE_LALT, {}, SDL_GAMEPAD_BUTTON_NORTH},
    {"Weapon1", "Mains nues", SDL_SCANCODE_1},
    {"Weapon2", "Épée", SDL_SCANCODE_2},
    {"Weapon3", "Pétoire", SDL_SCANCODE_3},
    {"Die", "Mourir, ressusciter", SDL_SCANCODE_K},
    {"Pause", "Pause", SDL_SCANCODE_P, SDL_SCANCODE_PAUSE, SDL_GAMEPAD_BUTTON_BACK},
    {"Faster", "Jeu plus rapide", SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_EQUALS},
    {"Slower", "Jeu plus lent", SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_MINUS},
    {"Help", "Aide", SDL_SCANCODE_F1},
    {"FrameRate", "Images par seconde", SDL_SCANCODE_F2},
    {"RefreshMode", "Cadence fixe ou libre", SDL_SCANCODE_F3},
    {"Layers", "Couches affichées", SDL_SCANCODE_F4},
    {"Ground", "Affichage du sol (bloqué)", SDL_SCANCODE_F5},
    {"Collisions", "Collisions (bloqué)", SDL_SCANCODE_F6},
    {"Joypad", "Activer la manette", SDL_SCANCODE_F7},
    {"DayNight", "Jour et nuit", SDL_SCANCODE_F8},
    {"DebugPanel", "État du héros", SDL_SCANCODE_F12},
    {"GammaReset", "Gamma d'origine", SDL_SCANCODE_BACKSPACE},
    {"RedDown", "Moins de rouge", SDL_SCANCODE_INSERT},
    {"RedUp", "Plus de rouge", SDL_SCANCODE_DELETE},
    {"GreenDown", "Moins de vert", SDL_SCANCODE_PAGEUP},
    {"GreenUp", "Plus de vert", SDL_SCANCODE_PAGEDOWN},
    {"BlueDown", "Moins de bleu", SDL_SCANCODE_HOME},
    {"BlueUp", "Plus de bleu", SDL_SCANCODE_END},
};
static_assert(std::size(kActions) == kActionCount);

struct State {
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    std::array<bool, SDL_SCANCODE_COUNT> tappedKeys{};
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> tappedButtons{};
    std::array<int, SDL_GAMEPAD_AXIS_COUNT> axes{};
    std::vector<SDL_Gamepad*> gamepads;
    std::array<bool, kActionCount> touched{};
    std::array<bool, kActionCount> tappedTouch{};
    int touchX = 0;
    int touchY = 0;
};
State state;

std::string_view trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

bool validKey(SDL_Scancode key) {
    return key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT;
}

bool validButton(int button) {
    return button >= 0 && button < SDL_GAMEPAD_BUTTON_COUNT;
}

} // namespace

const Bindings& defaultBindings() {
    static const Bindings defaults = [] {
        Bindings all;
        for (int i = 0; i < kActionCount; ++i) {
            all[i] = {{kActions[i].first, kActions[i].second}, kActions[i].button};
        }
        return all;
    }();
    return defaults;
}

Bindings& bindings() {
    static Bindings current = defaultBindings();
    return current;
}

const char* actionKey(Action action) {
    return kActions[static_cast<int>(action)].key;
}

const char* actionLabel(Action action) {
    return kActions[static_cast<int>(action)].label;
}

std::string keysToText(const Binding& binding) {
    std::string text;
    for (const SDL_Scancode key : binding.keys) {
        if (!validKey(key)) {
            continue;
        }
        if (!text.empty()) {
            text += ',';
        }
        const char* name = SDL_GetScancodeName(key);
        // Some keys have no name, or one that would break the list: keep their number.
        text += name[0] != '\0' && std::string_view(name).find(',') == std::string_view::npos
                    ? std::string(name)
                    : "#" + std::to_string(static_cast<int>(key));
    }
    return text.empty() ? "none" : text;
}

std::string buttonToText(const Binding& binding) {
    const char* name = SDL_GetGamepadStringForButton(binding.button);
    return name != nullptr ? name : "none";
}

bool keysFromText(std::string_view text, Binding& binding) {
    std::array<SDL_Scancode, 2> keys{};
    text = trimmed(text);
    if (text.empty()) {
        return false;
    }
    size_t count = 0;
    while (text != "none" && !text.empty()) {
        const size_t comma = text.find(',');
        const std::string name(trimmed(text.substr(0, comma)));
        SDL_Scancode key = SDL_SCANCODE_UNKNOWN;
        if (name.size() > 1 && name[0] == '#') {
            key = static_cast<SDL_Scancode>(SDL_atoi(name.c_str() + 1));
        } else {
            key = SDL_GetScancodeFromName(name.c_str());
        }
        if (!validKey(key) || count == keys.size()) {
            return false;
        }
        keys[count++] = key;
        text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    }
    binding.keys = keys;
    return true;
}

bool buttonFromText(std::string_view text, Binding& binding) {
    const std::string name(trimmed(text));
    if (name == "none") {
        binding.button = SDL_GAMEPAD_BUTTON_INVALID;
        return true;
    }
    const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(name.c_str());
    if (button == SDL_GAMEPAD_BUTTON_INVALID) {
        return false;
    }
    binding.button = button;
    return true;
}

void handleEvent(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (validKey(event.key.scancode)) {
            state.keys[event.key.scancode] = event.key.down;
            if (event.key.down && !event.key.repeat) {
                state.tappedKeys[event.key.scancode] = true;
            }
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (validButton(event.gbutton.button)) {
            state.buttons[event.gbutton.button] = event.gbutton.down;
            if (event.gbutton.down) {
                state.tappedButtons[event.gbutton.button] = true;
            }
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (event.gaxis.axis < SDL_GAMEPAD_AXIS_COUNT) {
            state.axes[event.gaxis.axis] = event.gaxis.value;
        }
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which)) {
            state.gamepads.push_back(gamepad);
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED: {
        std::erase_if(state.gamepads, [&event](SDL_Gamepad* gamepad) {
            if (SDL_GetGamepadID(gamepad) != event.gdevice.which) {
                return false;
            }
            SDL_CloseGamepad(gamepad);
            return true;
        });
        state.buttons = {};
        state.axes = {};
        break;
    }
    default:
        break;
    }
}

void releaseAll() {
    state.keys = {};
    state.tappedKeys = {};
    state.buttons = {};
    state.tappedButtons = {};
    state.axes = {};
    state.touched = {};
    state.tappedTouch = {};
    state.touchX = 0;
    state.touchY = 0;
}

void setTouchStick(int x, int y) {
    state.touchX = x;
    state.touchY = y;
}

bool setTouchAction(std::string_view key, bool down) {
    for (int i = 0; i < kActionCount; ++i) {
        if (key == kActions[i].key) {
            state.touched[i] = down;
            state.tappedTouch[i] = state.tappedTouch[i] || down;
            return true;
        }
    }
    return false;
}

void applyStick(int x, int y, Snapshot& snapshot) {
    const double length = std::hypot(x, y);
    if (length <= kStickWalk) {
        return;
    }
    const auto set = [&snapshot](Action action) { snapshot.down[static_cast<int>(action)] = true; };
    // Eight sectors of 45 degrees: an axis counts beyond sin(22.5 degrees) of the length.
    const double threshold = length * 0.3827;
    if (x > threshold) {
        set(Action::Right);
    } else if (x < -threshold) {
        set(Action::Left);
    }
    if (y > threshold) {
        set(Action::Down);
    } else if (y < -threshold) {
        set(Action::Up);
    }
    snapshot.analog = true;
    if (length > kStickRun) {
        set(Action::Run);
        snapshot.analogPercent = 100;
        return;
    }
    const int percent = static_cast<int>((length - kStickWalk) * 100 / (kStickRun - kStickWalk));
    snapshot.analogPercent = std::clamp(percent, 30, 100);
    if (snapshot.analogPercent < 100) {
        set(Action::WalkSlowly);
    }
}

Snapshot poll(bool useGamepad) {
    Snapshot snapshot;
    const Bindings& all = bindings();
    for (int i = 0; i < kActionCount; ++i) {
        for (const SDL_Scancode key : all[i].keys) {
            if (validKey(key) && (state.keys[key] || state.tappedKeys[key])) {
                snapshot.down[i] = true;
            }
        }
        const int button = all[i].button;
        if (useGamepad && validButton(button) &&
            (state.buttons[button] || state.tappedButtons[button])) {
            snapshot.down[i] = true;
        }
        if (state.touched[i] || state.tappedTouch[i]) {
            snapshot.down[i] = true;
        }
    }
    state.tappedKeys = {};
    state.tappedButtons = {};
    state.tappedTouch = {};
    // The arrows and the d-pad have priority over the sticks, as in the original.
    const auto moving = [&snapshot] {
        return snapshot.pressed(Action::Up) || snapshot.pressed(Action::Down) ||
               snapshot.pressed(Action::Left) || snapshot.pressed(Action::Right);
    };
    if (!moving()) {
        applyStick(state.touchX, state.touchY, snapshot);
    }
    if (useGamepad) {
        if (!moving()) {
            applyStick(state.axes[SDL_GAMEPAD_AXIS_LEFTX] * 1000 / 32767,
                       state.axes[SDL_GAMEPAD_AXIS_LEFTY] * 1000 / 32767, snapshot);
        }
        // The right trigger runs too.
        if (state.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] > kTriggerPressed) {
            snapshot.down[static_cast<int>(Action::Run)] = true;
        }
    }
    return snapshot;
}

bool canRumble() {
    return std::ranges::any_of(state.gamepads, [](SDL_Gamepad* gamepad) {
        return SDL_GetBooleanProperty(SDL_GetGamepadProperties(gamepad),
                                      SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
    });
}

void rumble(Uint16 low, Uint16 high, Uint32 milliseconds) {
    for (SDL_Gamepad* gamepad : state.gamepads) {
        SDL_RumbleGamepad(gamepad, low, high, milliseconds);
    }
}

void closeGamepads() {
    for (SDL_Gamepad* gamepad : state.gamepads) {
        SDL_CloseGamepad(gamepad);
    }
    state.gamepads.clear();
}

} // namespace zg::input
