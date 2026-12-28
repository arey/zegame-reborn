// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapExchange.h"

#include "game_files.h"
#include "map_characters.h"

#include <algorithm>
#include <system_error>

namespace fs = std::filesystem;

namespace zg::editor {
namespace {

constexpr std::size_t kLongestName = 14; // see validMapName

std::string utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

// "Ma carte (1)" becomes "Ma-carte-1".
std::string acceptedName(std::string_view name) {
    std::string accepted;
    for (const char c : name) {
        if (validMapName({&c, 1})) {
            accepted += c;
        } else if (!accepted.empty() && accepted.back() != '-') {
            accepted += '-';
        }
    }
    accepted.erase(0, accepted.find_first_not_of("_-")); // _ is for the map being tested
    accepted.resize(std::min(accepted.size(), kLongestName));
    while (accepted.ends_with('-')) {
        accepted.pop_back();
    }
    return accepted.empty() ? "carte" : accepted;
}

std::string freeName(const std::string& wanted, const fs::path& folder) {
    std::string name = wanted;
    for (int number = 2; isGameMap(name + ".niv") || !findFileIn(folder, name + ".niv").empty();
         ++number) {
        const std::string end = "-" + std::to_string(number);
        name = wanted.substr(0, kLongestName - end.size()) + end;
    }
    return name;
}

} // namespace

ImportedMaps importMaps(const TileCatalog& catalog, const fs::path& from, const fs::path& to) {
    std::vector<fs::path> files;
    std::error_code ignored; // no file then, or the save fails
    for (const auto& entry : fs::directory_iterator(from, ignored)) {
        if (pakKey(utf8(entry.path().extension())) == ".niv") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    fs::create_directories(to, ignored);

    ImportedMaps maps;
    for (const fs::path& file : files) {
        MapDocument document(catalog);
        std::string error;
        const std::string name = freeName(acceptedName(utf8(file.stem())), to);
        if (document.open(file, error) && document.save(to / (name + ".niv"), error)) {
            maps.names.push_back(name);
        } else {
            maps.refused.push_back(utf8(file.filename()) + " : " + error);
        }
    }
    return maps;
}

bool exportMap(const MapDocument& document, const std::string& name, const fs::path& folder,
               std::string& error) {
    std::error_code ignored; // the save then fails
    fs::remove_all(folder, ignored);
    fs::create_directories(folder, ignored);
    return document.saveCopy(folder / (name + ".niv"), error);
}

} // namespace zg::editor
