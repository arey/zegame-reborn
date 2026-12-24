// SPDX-License-Identifier: GPL-3.0-or-later
#include "Settings.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "DDlib.h"
#include "DSLib.h"
#include "INILib.h"
#include "SoundLib.h"
#include "Video.h"
#include "game_files.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace fs = std::filesystem;

namespace zg {
namespace {

std::string_view trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string readValue(TINILib& ini, const char* section, const char* key) {
    char value[512] = "";
    ini.GetStringProfile(const_cast<char*>(section), const_cast<char*>(key), value);
    return value;
}

int readPercent(TINILib& ini, const char* section, const char* key, int low, int high,
                int fallback) {
    const std::string value = readValue(ini, section, key);
    return value.empty() ? fallback : std::clamp(SDL_atoi(value.c_str()), low, high);
}

} // namespace

Settings loadSettings() {
    TINILib ini(const_cast<char*>(cIniZeGame));
    Settings settings;
    settings.fullscreen = readValue(ini, "Options", "Windowed") != "Yes";
    settings.classic = readValue(ini, "Options", "Ratio") == "4:3";
    settings.frameHeight = readValue(ini, "Options", "Height") == "540" ? 540 : 480;
    settings.brightness = readPercent(ini, "Options", "Brightness", 50, 150, 100);
    settings.music = readPercent(ini, "Audio", "MusicVolume", 0, 100, 100);
    settings.effects = readPercent(ini, "Audio", "SFXVolume", 0, 100, 100);
    for (int i = 0; i < input::kActionCount; ++i) {
        const char* key = input::actionKey(static_cast<input::Action>(i));
        input::keysFromText(readValue(ini, "Keys", key), settings.keys[i]);
        input::buttonFromText(readValue(ini, "Gamepad", key), settings.keys[i]);
    }
    return settings;
}

std::string setIniValue(std::string_view text, std::string_view section, std::string_view key,
                        std::string_view value) {
    const std::string_view newline = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    const std::string line = std::string(key) + "=" + std::string(value);
    bool inside = false;
    size_t insertAt = std::string_view::npos; // after the last line of the section
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        end = end == std::string_view::npos ? text.size() : end + 1;
        const std::string_view content = trimmed(text.substr(start, end - start));
        if (content.starts_with('[')) {
            inside = content.substr(1, content.find(']') - 1) == section;
            if (inside) {
                insertAt = end;
            }
        } else if (inside && !content.empty() && !content.starts_with(';')) {
            const size_t equals = content.find('=');
            if (equals != std::string_view::npos && trimmed(content.substr(0, equals)) == key) {
                const std::string_view ending =
                    text.substr(start, end - start).ends_with('\n') ? newline : "";
                return std::string(text.substr(0, start)) + line + std::string(ending) +
                       std::string(text.substr(end));
            }
            insertAt = end;
        }
        start = end;
    }
    std::string result(text);
    const auto endLine = [&result, newline] {
        if (!result.empty() && result.back() != '\n') {
            result += newline;
        }
    };
    if (insertAt == std::string_view::npos) { // no such section
        endLine();
        result += std::string(newline) + "[" + std::string(section) + "]" + std::string(newline) +
                  line + std::string(newline);
    } else if (insertAt == text.size()) {
        endLine();
        result += line + std::string(newline);
    } else {
        result.insert(insertAt, line + std::string(newline));
    }
    return result;
}

bool saveSettings(const Settings& settings, const Settings& before) {
    if (settings == before) {
        return true;
    }
    const fs::path source = findConfigFile(cIniZeGame);
    std::string text;
    if (!source.empty()) {
        std::ifstream file(source, std::ios::binary);
        if (!file) {
            return false;
        }
        text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    const auto set = [&text](const char* section, const char* key, const std::string& value) {
        text = setIniValue(text, section, key, value);
    };
    if (settings.fullscreen != before.fullscreen) {
        set("Options", "Windowed", settings.fullscreen ? "No" : "Yes");
    }
    if (settings.classic != before.classic) {
        set("Options", "Ratio", settings.classic ? "4:3" : "Auto");
    }
    if (settings.frameHeight != before.frameHeight) {
        set("Options", "Height", std::to_string(settings.frameHeight));
    }
    if (settings.brightness != before.brightness) {
        set("Options", "Brightness", std::to_string(settings.brightness));
    }
    if (settings.music != before.music) {
        set("Audio", "MusicVolume", std::to_string(settings.music));
    }
    if (settings.effects != before.effects) {
        set("Audio", "SFXVolume", std::to_string(settings.effects));
    }
    for (int i = 0; i < input::kActionCount; ++i) {
        const char* key = input::actionKey(static_cast<input::Action>(i));
        if (settings.keys[i].keys != before.keys[i].keys) {
            set("Keys", key, input::keysToText(settings.keys[i]));
        }
        if (settings.keys[i].button != before.keys[i].button) {
            set("Gamepad", key, input::buttonToText(settings.keys[i]));
        }
    }

    // Written aside first: a full disk must not leave half a file.
    const fs::path target = configFolder() / cIniZeGame;
    const fs::path temporary = configFolder() / (std::string(cIniZeGame) + ".new");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!file.flush()) {
            return false;
        }
    }
    std::error_code error;
    fs::rename(temporary, target, error);
    return !error;
}

void applySettings(const Settings& settings) {
    input::bindings() = settings.keys;
    video::setRatio(settings.classic ? video::Ratio::Classic : video::Ratio::Auto);
    video::setFrameHeight(settings.frameHeight);
    video::setFullscreen(settings.fullscreen);
    if (DS != nullptr) {
        double level = settings.brightness / 100.0;
        DS->SetGammaRamp(level, level, level);
        DS->ChangeGammaRamp();
    }
    if (DSMuzikLib != nullptr) {
        DSMuzikLib->setVolume(settings.music);
    }
    if (GameSoundManager != nullptr) {
        GameSoundManager->setGlobalVolume(static_cast<float>(settings.effects));
    }
}

} // namespace zg
