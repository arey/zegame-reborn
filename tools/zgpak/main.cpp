// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lists and extracts the .zgp archives of the game.
//   zgpak list <file.zgp>
//   zgpak extract <file.zgp> <output folder>
#include "PakFile.h"
#include "game_files.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

int usage() {
    std::fputs("Usage: zgpak list <file.zgp>\n"
               "       zgpak extract <file.zgp> <output folder>\n",
               stderr);
    return 2;
}

int list(const TPakFile& pak) {
    long long total = 0;
    for (const sZgfFile& file : pak.GetZgfFiles()) {
        std::printf("%10d  %s\n", file.iZgfSize, zg::normalizePath(file.sZgfName).c_str());
        total += file.iZgfSize;
    }
    std::printf("%10lld  %zu files\n", total, pak.GetZgfFiles().size());
    return 0;
}

// An archive must not be able to write outside of the output folder.
bool staysInside(const std::string& name) {
    const fs::path path(name);
    return !name.empty() && name.find(':') == std::string::npos && !path.has_root_path() &&
           std::ranges::none_of(path, [](const fs::path& part) { return part == ".."; });
}

int extract(TPakFile& pak, const fs::path& folder) {
    std::vector<char> data;
    for (const sZgfFile& file : pak.GetZgfFiles()) {
        const std::string name = zg::normalizePath(file.sZgfName);
        if (!staysInside(name)) {
            std::fprintf(stderr, "zgpak: unsafe file name: %s\n", name.c_str());
            return 1;
        }
        const fs::path target = folder / name;
        fs::create_directories(target.parent_path());
        std::ofstream output(target, std::ios::binary);
        if (!pak.ReadZgfFile(file, data) ||
            !output.write(data.data(), static_cast<std::streamsize>(data.size())).flush()) {
            std::fprintf(stderr, "zgpak: cannot extract %s\n", name.c_str());
            return 1;
        }
    }
    std::printf("%zu files extracted to %s\n", pak.GetZgfFiles().size(), folder.string().c_str());
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const std::string_view command = argc > 1 ? argv[1] : "";
    if (!(command == "list" && argc == 3) && !(command == "extract" && argc == 4)) {
        return usage();
    }
    try {
        const fs::path archive = fs::absolute(argv[2]);
        zg::setDataFolder(archive.parent_path());
        TPakFile pak;
        if (!pak.OpenPakFile(archive.filename().string().data())) {
            std::fprintf(stderr, "zgpak: %s is not a readable .zgp archive\n", argv[2]);
            return 1;
        }
        return command == "list" ? list(pak) : extract(pak, argv[3]);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "zgpak: %s\n", error.what());
        return 1;
    }
}
