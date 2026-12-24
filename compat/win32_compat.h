// SPDX-License-Identifier: GPL-3.0-or-later
//
// Minimal Win32 vocabulary used by the original ZeGame sources.
// Only what engine/ really needs is declared here; it is meant to shrink over time.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ----------------------------------------------------------------- Basic types
// Fixed sizes on purpose: "unsigned long" is 8 bytes on 64-bit macOS and Linux.
using BYTE = std::uint8_t;
using WORD = std::uint16_t;
using DWORD = std::uint32_t;
using LONG = std::int32_t;
using UINT = std::uint32_t;
using BOOL = int;
using HRESULT = std::int32_t;
using COLORREF = DWORD;

static_assert(sizeof(BYTE) == 1);
static_assert(sizeof(WORD) == 2);
static_assert(sizeof(DWORD) == 4);
static_assert(sizeof(LONG) == 4);

using LPVOID = void*;
using LPCTSTR = const char*;
using LPCSTR = const char*;
using LPSTR = char*;

using HANDLE = void*;
using HWND = void*;
using HDC = void*;
using HFONT = void*;

struct RECT {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
};

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#define CALLBACK

constexpr HRESULT S_OK = 0;
constexpr HRESULT E_FAIL = static_cast<HRESULT>(0x80004005u);
#define SUCCEEDED(hr) ((hr) >= 0)
#define FAILED(hr) ((hr) < 0)

constexpr COLORREF RGB(int r, int g, int b) {
    return static_cast<COLORREF>((r & 0xFF) | ((g & 0xFF) << 8) | ((b & 0xFF) << 16));
}

inline void ZeroMemory(void* destination, std::size_t length) {
    std::memset(destination, 0, length);
}

// ------------------------------------------------------------------ Diagnostics
constexpr UINT MB_OK = 0x0;
constexpr UINT MB_ICONERROR = 0x10;
constexpr UINT MB_ICONWARNING = 0x30;
constexpr UINT MB_ICONEXCLAMATION = 0x30;
constexpr UINT MB_ICONINFORMATION = 0x40;

// Logs a recoverable problem.
void ZG_WARN(const char* title, const char* text);
// Logs, shows a message box when a video driver is available, then exits.
[[noreturn]] void ZG_FATAL(const char* title, const char* text);
// Replaces "_asm int 3": stops in the debugger, does nothing in release builds.
void ZG_BREAK();
// The original message boxes were almost all error reports: they become log entries.
int MessageBoxA(HWND owner, const char* text, const char* title, UINT type);
#define MessageBox MessageBoxA

// ------------------------------------------------------------------------- Time
// Milliseconds since the start of the application.
DWORD GetTickCount();
namespace zg {
// For the tests: GetTickCount() then only moves with advanceManualClock().
void useManualClock(bool manual);
void advanceManualClock(DWORD milliseconds);
} // namespace zg

// ------------------------------------------------------ Non-standard C runtime
char* itoa(int value, char* buffer, int radix);
char* strlwr(char* text);
int stricmp(const char* a, const char* b);
char* zg_gcvt(double value, int digits, char* buffer);
#define gcvt zg_gcvt
#define _gcvt zg_gcvt
