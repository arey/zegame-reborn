// SPDX-License-Identifier: GPL-3.0-or-later
//
// Opaque DirectSound types kept by engine/DSLib.h; miniaudio replaces them in S6.
#pragma once

#include "win32_compat.h"

struct IDirectSound;
struct IDirectSoundBuffer;
struct IDirectSoundNotify;
using LPDIRECTSOUND = IDirectSound*;
using LPDIRECTSOUNDBUFFER = IDirectSoundBuffer*;
using LPDIRECTSOUNDNOTIFY = IDirectSoundNotify*;

struct WAVEFORMATEX {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
};

struct DSBPOSITIONNOTIFY {
    DWORD dwOffset;
    HANDLE hEventNotify;
};

struct DSBUFFERDESC {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    WAVEFORMATEX* lpwfxFormat;
};
