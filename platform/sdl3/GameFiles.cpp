// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_files.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <system_error>

namespace fs = std::filesystem;

namespace zg {
namespace {

std::optional<fs::path> dataFolderPath;
std::optional<fs::path> configFolderPath;

// SDL and the game use UTF-8. A narrow fs::path would use the ANSI code page on Windows.
fs::path fromUtf8(std::string_view text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string lowerAscii(std::string text) {
    std::ranges::transform(text, text.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return text;
}

std::string lowerName(const fs::path& path) {
    const std::u8string name = path.u8string();
    return lowerAscii(std::string(name.begin(), name.end()));
}

fs::path findDataFolder() {
    const char* base = SDL_GetBasePath();
    const fs::path program = base != nullptr ? fromUtf8(base) : fs::path(".");
    const std::array candidates = {fs::path("assets"), program, program / "assets"};
    std::error_code error;
    for (const fs::path& candidate : candidates) {
        if (fs::is_directory(candidate / "Levels", error)) {
            return candidate;
        }
    }
    return candidates.front();
}

// Follows the path one name at a time. Folders are only listed when the exact name is missing.
fs::path findIgnoringCase(const fs::path& path) {
    std::error_code error;
    if (fs::exists(path, error)) {
        return path;
    }
    fs::path found = path.root_path();
    for (const fs::path& part : path.relative_path()) {
        fs::path next = found / part;
        if (!fs::exists(next, error)) {
            next.clear();
            const std::string wanted = lowerName(part);
            const fs::path folder = found.empty() ? fs::path(".") : found;
            for (const auto& entry : fs::directory_iterator(folder, error)) {
                const fs::path name = entry.path().filename();
                // Two files may differ only by case on Linux: always pick the same one.
                if (lowerName(name) == wanted && (next.empty() || name < next.filename())) {
                    next = found / name;
                }
            }
            if (next.empty()) {
                return {};
            }
        }
        found = next;
    }
    return found;
}

} // namespace

fs::path findFileIn(const fs::path& folder, std::string_view name) {
    if (name.empty()) {
        return {};
    }
    std::error_code error;
    fs::path found = findIgnoringCase(folder / fromUtf8(normalizePath(name)));
    return fs::is_regular_file(found, error) ? found : fs::path();
}

std::string normalizePath(std::string_view name) {
    std::string path;
    std::size_t start = 0;
    while (start <= name.size()) {
        const std::size_t end = std::min(name.find_first_of("\\/", start), name.size());
        const std::string_view part = name.substr(start, end - start);
        const bool root = start == 0 && end == 0 && !name.empty();
        if (root) {
            path = "/";
        } else if (!part.empty() && part != ".") {
            if (!path.empty() && path.back() != '/') {
                path += '/';
            }
            path += part;
        }
        start = end + 1;
    }
    return path;
}

std::string pakKey(std::string_view name) {
    return lowerAscii(normalizePath(name));
}

const fs::path& dataFolder() {
    if (!dataFolderPath) {
        dataFolderPath = findDataFolder();
    }
    return *dataFolderPath;
}

void setDataFolder(const fs::path& folder) {
    dataFolderPath = folder;
}

const fs::path& configFolder() {
    if (!configFolderPath) {
        char* folder = SDL_GetPrefPath("arey", "ZeGame");
        configFolderPath = folder != nullptr ? fromUtf8(folder) : fs::path(".");
        SDL_free(folder);
    }
    return *configFolderPath;
}

void setConfigFolder(const fs::path& folder) {
    configFolderPath = folder;
}

fs::path playerLevelsFolder() {
#ifdef __EMSCRIPTEN__
    return "/zegame-maps"; // apart from the settings: see web/maps.js
#else
    return configFolder() / "Levels";
#endif
}

fs::path findDataFile(std::string_view name) {
    constexpr std::string_view kLevels = "levels/";
    const fs::path found = findFileIn(dataFolder(), name);
    if (found.empty() && pakKey(name).starts_with(kLevels)) {
        return findFileIn(playerLevelsFolder(), normalizePath(name).substr(kLevels.size()));
    }
    return found;
}

fs::path findConfigFile(std::string_view name) {
    const fs::path own = findFileIn(configFolder(), name);
    return own.empty() ? findDataFile(name) : own;
}

std::FILE* openDataFile(const char* name) {
    const fs::path path = findDataFile(name);
    if (path.empty()) {
        return nullptr;
    }
#ifdef _WIN32
    return _wfopen(path.c_str(), L"rb");
#else
    return std::fopen(path.c_str(), "rb");
#endif
}

std::string cp1252ToUtf8(std::string_view text) {
    // 0x80 to 0x9F, the only part that differs from Latin-1. The five unused codes stay as is.
    static constexpr std::array<std::uint16_t, 32> kSpecial = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    std::string utf8;
    utf8.reserve(text.size());
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        const std::uint32_t code = byte >= 0x80 && byte < 0xA0 ? kSpecial[byte - 0x80] : byte;
        if (code < 0x80) {
            utf8 += c;
        } else if (code < 0x800) {
            utf8 += static_cast<char>(0xC0 | (code >> 6));
            utf8 += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            utf8 += static_cast<char>(0xE0 | (code >> 12));
            utf8 += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            utf8 += static_cast<char>(0x80 | (code & 0x3F));
        }
    }
    return utf8;
}

} // namespace zg
