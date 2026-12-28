// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the game's files are. The original code uses Windows paths ("Levels\\New.niv") and
// expects a case-insensitive disk: every file must be opened through these functions.
#pragma once

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

namespace zg {

// "World\\.\\Loco.zfs" becomes "World/Loco.zfs".
std::string normalizePath(std::string_view name);

// Same, in lower case: identifies a file inside the .zgp archives.
std::string pakKey(std::string_view name);

// Folder holding the .zgp files and Levels/: ./assets, or else next to the executable.
const std::filesystem::path& dataFolder();
void setDataFolder(const std::filesystem::path& folder);

// Folder where the player's settings are written. Created on first use.
const std::filesystem::path& configFolder();
void setConfigFolder(const std::filesystem::path& folder);

// The maps made by the player with the editor: a Levels folder next to the settings, or their own
// storage in the browser.
std::filesystem::path playerLevelsFolder();

// Finds a file whatever the case of its name. Relative names start from dataFolder(), and the
// maps ("Levels/...") are then looked for among those of the player.
// Empty when there is no such file.
std::filesystem::path findDataFile(std::string_view name);

// The player's copy of a settings file when there is one, the original one otherwise.
std::filesystem::path findConfigFile(std::string_view name);

// Same in a given folder: the file, or an empty path.
std::filesystem::path findFileIn(const std::filesystem::path& folder, std::string_view name);

// fopen(name, "rb") for a file of the game.
std::FILE* openDataFile(const char* name);

// The game's texts are in Windows-1252 (CP1252), the rest of the program uses UTF-8.
std::string cp1252ToUtf8(std::string_view text);

} // namespace zg
