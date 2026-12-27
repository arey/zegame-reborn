// SPDX-License-Identifier: GPL-3.0-or-later
#include "Programs.h"

#include <array>

namespace zg {

std::string findProgram(Program program) {
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    static_cast<void>(program);
    return {};
#else
#ifdef _WIN32
    constexpr const char* kExtension = ".exe";
#else
    constexpr const char* kExtension = "";
#endif
    // As the packages name them, then as they are built.
    const std::array names = program == Program::Game
                                 ? std::array{"ZeGame", "zegame"}
                                 : std::array{"ZeGame-Editeur", "zegame-editor"};
    const char* base = SDL_GetBasePath();
    const std::string folder = base != nullptr ? base : "./";
    // In a macOS application, SDL answers its Resources folder.
    for (const std::string& place : {folder, folder + "../MacOS/"}) {
        for (const char* name : names) {
            const std::string path = place + name + kExtension;
            SDL_PathInfo info;
            if (SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE) {
                return path;
            }
        }
    }
    return {};
#endif
}

SDL_Process* startProgram(Program program, const std::vector<std::string>& arguments) {
    const std::string path = findProgram(program);
    if (path.empty()) {
        SDL_SetError("programme introuvable");
        return nullptr;
    }
    std::vector<const char*> command{path.c_str()};
    for (const std::string& argument : arguments) {
        command.push_back(argument.c_str());
    }
    command.push_back(nullptr);
    return SDL_CreateProcess(command.data(), false);
}

} // namespace zg
