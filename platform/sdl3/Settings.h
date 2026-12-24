// SPDX-License-Identifier: GPL-3.0-or-later
//
// The player's choices, in the ZeGame.ini of the preference folder. It starts as a copy of the
// game's ZeGame.ini, and only what the player changed is written into it.
#pragma once

#include "Input.h"

#include <string>
#include <string_view>

namespace zg {

struct Settings {
    bool fullscreen = false;
    bool classic = false; // 4:3
    int frameHeight = 480;
    int brightness = 100; // gamma, in percent
    int music = 100;      // percent
    int effects = 100;
    input::Bindings keys = input::defaultBindings();
    bool operator==(const Settings&) const = default;
};

// Reads ZeGame.ini: the player's copy when there is one, the game's otherwise.
Settings loadSettings();

// Writes what differs from 'before' into the player's ZeGame.ini. False when it cannot.
bool saveSettings(const Settings& settings, const Settings& before);

// Applies the volumes, the brightness, the picture and the keys to the running program.
void applySettings(const Settings& settings);

// 'text' with section/key set to value. The other lines are kept as they are.
std::string setIniValue(std::string_view text, std::string_view section, std::string_view key,
                        std::string_view value);

} // namespace zg
