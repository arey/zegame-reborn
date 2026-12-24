// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL3 side of engine/DSLib.h.
// S1 state: silent. No sound file can be allocated, which the engine already handles.
// S6 plugs miniaudio in. Reference: legacy/win32_directx/DSLib.cpp.
#include "DSLib.h"

TDirectSound* DSGame = nullptr;
TDSMuzikLib* DSMuzikLib = nullptr;

// ----------------------------------------------------------------- TDirectSound
TDirectSound::TDirectSound() : pDS(nullptr), pPrimaryBuffer(nullptr), bPause(true) {}
TDirectSound::~TDirectSound() {}
bool TDirectSound::InitDSound(HWND) {
    return false;
}
void TDirectSound::SetPause(bool p) {
    bPause = p;
}
bool TDirectSound::IsPaused() {
    return bPause;
}

// ----------------------------------------------------------------- TDSSoundFile
TDSSoundFile::TDSSoundFile()
    : hSoundFV(nullptr), pWaveFormat(nullptr), pSoundBuffer(nullptr), EventPos{}, hEvent{},
      pSoundNotify(nullptr), desc{}, soundName{}, soundPathName{}, bPlaying(false),
      dwStopNextTime(0), bPaused(false), iEndSoundSynchro(-1) {}
TDSSoundFile::~TDSSoundFile() {}

bool TDSSoundFile::Open(char*, char*) {
    return false;
}
void TDSSoundFile::SetPause(bool pause) {
    bPaused = pause;
}
void TDSSoundFile::Play() {}
void TDSSoundFile::DSWinMain() {}
bool TDSSoundFile::isPlaying() {
    return bPlaying;
}
void TDSSoundFile::Beginning() {}
bool TDSSoundFile::StreamToBuffer(DWORD) {
    return false;
}
bool TDSSoundFile::setVolume(int) {
    return false;
}
bool TDSSoundFile::increaseVolume(int) {
    return false;
}
int TDSSoundFile::getVolume() {
    return 65535;
} // the original "unknown volume" value
bool TDSSoundFile::setPan(int) {
    return false;
}
int TDSSoundFile::getPan() {
    return 0;
}
HRESULT TDSSoundFile::createSoundBuffer(int) {
    return E_FAIL;
}
void TDSSoundFile::stop() {
    bPlaying = false;
}

// ------------------------------------------------------------------ TDSMuzikLib
TDSMuzikLib::TDSMuzikLib(bool musik) : iCurrentMuzik(-1), bMusikGame(musik) {}

TDSMuzikLib::~TDSMuzikLib() {
    for (TDSSoundFile* music : vSoundMuzik) {
        delete music;
    }
}

void TDSMuzikLib::MuzikManage() {}
void TDSMuzikLib::SetPause(bool) {}
TDSSoundFile* TDSMuzikLib::AllocateSoundFile(char*) {
    return nullptr;
}

void InitGame_DirectSound(HWND) {
    DSMuzikLib = new TDSMuzikLib(false);
}

void CloseGame_DirectSound() {
    delete DSMuzikLib;
    DSMuzikLib = nullptr;
    delete DSGame;
    DSGame = nullptr;
}
