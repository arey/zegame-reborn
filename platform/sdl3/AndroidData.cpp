// SPDX-License-Identifier: GPL-3.0-or-later
//
// The files packed in an APK cannot be opened with fopen: they are copied once into the private
// folder of the application, where the game reads them as everywhere else.
#ifdef __ANDROID__
#include "AndroidData.h"

#include "game_files.h"

#include <SDL3/SDL.h>

#include <string>
#include <string_view>

namespace zg {
bool installAndroidData(const char* version) {
    const std::string folder = std::string(SDL_GetAndroidInternalStoragePath()) + "/assets/";
    const std::string stamp = folder + "installed";
    size_t size = 0;
    if (void* found = SDL_LoadFile(stamp.c_str(), &size); found != nullptr) {
        const bool same = std::string_view(static_cast<char*>(found), size) == version;
        SDL_free(found);
        if (same) {
            setDataFolder(folder);
            return true;
        }
    }
    bool ok = true;
    int count = 0;
    char** files = SDL_GlobDirectory("data", nullptr, 0, &count);
    for (int i = 0; i < count; ++i) {
        const std::string name = files[i];
        const std::string to = folder + name;
        SDL_IOStream* source = SDL_IOFromFile(("data/" + name).c_str(), "rb");
        if (source == nullptr) {
            continue; // a folder
        }
        size_t bytesSize = 0;
        void* bytes = SDL_LoadFile_IO(source, &bytesSize, true);
        SDL_CreateDirectory(to.substr(0, to.rfind('/')).c_str());
        ok = bytes != nullptr && SDL_SaveFile(to.c_str(), bytes, bytesSize) && ok;
        SDL_free(bytes);
    }
    SDL_free(files);
    ok = ok && count > 0 && SDL_SaveFile(stamp.c_str(), version, SDL_strlen(version));
    setDataFolder(folder);
    return ok;
}

} // namespace zg
#endif
