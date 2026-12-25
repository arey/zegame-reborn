// SPDX-License-Identifier: GPL-3.0-or-later
#include "win32_compat.h"

#include <SDL3/SDL.h>

#include <charconv>

void ZG_WARN(const char* title, const char* text) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", title, text);
}

void ZG_FATAL(const char* title, const char* text) {
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", title, text);
    if (SDL_WasInit(SDL_INIT_VIDEO) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, nullptr);
    }
    std::exit(EXIT_FAILURE);
}

void ZG_BREAK() {
#ifndef NDEBUG
    SDL_TriggerBreakpoint();
#endif
}

int MessageBoxA(HWND, const char* text, const char* title, UINT) {
    ZG_WARN(title != nullptr ? title : "ZeGame", text != nullptr ? text : "");
    return 1; // IDOK
}

namespace {

bool manualClock = false;
DWORD manualTime = 0;

} // namespace

namespace zg {

void useManualClock(bool manual) {
    manualClock = manual;
    manualTime = static_cast<DWORD>(SDL_GetTicks());
}

void advanceManualClock(DWORD milliseconds) {
    manualTime += milliseconds;
}

} // namespace zg

DWORD GetTickCount() {
    return manualClock ? manualTime : static_cast<DWORD>(SDL_GetTicks());
}

char* itoa(int value, char* buffer, int radix) {
    // Like the Microsoft runtime, only base 10 shows a minus sign.
    constexpr std::size_t kLongest = 33; // 32 binary digits and the terminator
    const auto result =
        radix == 10 ? std::to_chars(buffer, buffer + kLongest, value)
                    : std::to_chars(buffer, buffer + kLongest, static_cast<unsigned>(value), radix);
    *result.ptr = '\0';
    return buffer;
}

char* strlwr(char* text) {
    for (char* c = text; *c != '\0'; ++c) {
        if (*c >= 'A' && *c <= 'Z') {
            *c = static_cast<char>(*c - 'A' + 'a');
        }
    }
    return text;
}

int stricmp(const char* a, const char* b) {
    const auto lower = [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 'A' && byte <= 'Z' ? byte - 'A' + 'a' : static_cast<int>(byte);
    };
    while (*a != '\0' && lower(*a) == lower(*b)) {
        ++a;
        ++b;
    }
    return lower(*a) - lower(*b);
}

char* zg_gcvt(double value, int digits, char* buffer) {
    // The callers' buffers hold at least the 24 characters of the longest "%.17g".
    std::snprintf(buffer, static_cast<std::size_t>(digits) + 8, "%.*g", digits, value);
    return buffer;
}
