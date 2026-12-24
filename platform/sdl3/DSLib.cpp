// SPDX-License-Identifier: GPL-3.0-or-later
//
// engine/DSLib.h on miniaudio, which replaces DirectSound and mpglib. .wav and .mp3 files are
// read from the .zgp archives or the disk, kept in memory and decoded while they play.
// Reference: legacy/win32_directx/DSLib.cpp.
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "DSLib.h"
#include "FileVirtual.h"
#include "INILib.h"
#include "MemLib.h"
#include "audio_output.h"

#include <miniaudio.h>

#include <SDL3/SDL_log.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

TDirectSound* DSGame = nullptr;
TDSMuzikLib* DSMuzikLib = nullptr;

namespace zg::audio {

using FileData = std::shared_ptr<const std::vector<unsigned char>>;

static bool hasExtension(const char* name, const char* extension) {
    const char* dot = std::strrchr(name, '.');
    return dot != nullptr && SDL_strcasecmp(dot, extension) == 0;
}

struct Engine {
    ma_context nullContext{};
    ma_engine engine{};
    bool hasNullContext = false;
    bool hasEngine = false;
    std::map<std::string, FileData> files; // each file is read once

    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    ~Engine() {
        if (hasEngine) {
            ma_engine_uninit(&engine);
        }
        if (hasNullContext) {
            ma_context_uninit(&nullContext);
        }
    }

    bool start(Output output) {
        ma_engine_config config = ma_engine_config_init();
        config.channels = kChannels;
        config.sampleRate = kSampleRate; // the format of the original primary buffer
        if (output == Output::Manual) {
            config.noDevice = MA_TRUE;
        } else if (output == Output::Silent) {
            const ma_backend backend = ma_backend_null;
            if (ma_context_init(&backend, 1, nullptr, &nullContext) != MA_SUCCESS) {
                return false;
            }
            hasNullContext = true;
            config.pContext = &nullContext;
        }
        hasEngine = ma_engine_init(&config, &engine) == MA_SUCCESS;
        return hasEngine;
    }

    FileData load(const std::string& name) {
        const auto known = files.find(name);
        if (known != files.end()) {
            return known->second;
        }
        TFileVirtual* file = fopenFV(const_cast<char*>(name.c_str()));
        if (file == nullptr) {
            return nullptr;
        }
        auto data = std::make_shared<std::vector<unsigned char>>(
            static_cast<std::size_t>(std::max(file->size(), 0)));
        const bool complete = file->read(data->data(), file->size()) == file->size();
        fcloseFV(file);
        if (!complete || data->empty()) {
            return nullptr;
        }
        files.emplace(name, data);
        return data;
    }
};

struct Voice {
    std::shared_ptr<Engine> engine; // must outlive the sound
    FileData data;
    ma_decoder decoder{};
    ma_sound sound{};
    bool hasDecoder = false;
    bool hasSound = false;

    Voice() = default;
    Voice(const Voice&) = delete;
    Voice& operator=(const Voice&) = delete;
    ~Voice() {
        if (hasSound) {
            ma_sound_uninit(&sound);
        }
        if (hasDecoder) {
            ma_decoder_uninit(&decoder);
        }
    }

    bool open(const std::string& name) {
        data = engine->load(name);
        if (data == nullptr) {
            return false;
        }
        ma_decoder_config config = ma_decoder_config_init(ma_format_f32, kChannels, kSampleRate);
        // Like the original, trust the extension.
        config.encodingFormat = hasExtension(name.c_str(), ".mp3") ? ma_encoding_format_mp3
                                                                   : ma_encoding_format_wav;
        hasDecoder = ma_decoder_init_memory(data->data(), data->size(), &config, &decoder) ==
                     MA_SUCCESS;
        hasSound = hasDecoder && ma_sound_init_from_data_source(
                                     &engine->engine, &decoder, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                     nullptr, &sound) == MA_SUCCESS;
        return hasSound;
    }
};

namespace {

Output nextOutput = Output::Device;

// DirectSound attenuations are in hundredths of decibels, -10000 being silence.
float gainFromAttenuation(int attenuation) {
    return attenuation <= -10000 ? 0.0f : std::pow(10.0f, static_cast<float>(attenuation) / 2000.0f);
}

} // namespace

void setOutput(Output output) {
    nextOutput = output;
}

void render(float* samples, int frames) {
    std::fill_n(samples, static_cast<std::size_t>(frames) * kChannels, 0.0f);
    if (DSGame != nullptr && DSGame->pEngine != nullptr) {
        ma_engine_read_pcm_frames(&DSGame->pEngine->engine, samples,
                                  static_cast<ma_uint64>(frames), nullptr);
    }
}

} // namespace zg::audio

// ----------------------------------------------------------------- TDirectSound
TDirectSound::TDirectSound() : bPause(true) {}

TDirectSound::~TDirectSound() {
    bPause = true;
}

bool TDirectSound::InitDSound(HWND) {
    auto engine = std::make_shared<zg::audio::Engine>();
    if (!engine->start(zg::audio::nextOutput)) {
        SDL_Log("Audio: miniaudio cannot start, the game stays silent");
        return false;
    }
    pEngine = std::move(engine);
    bPause = false;
    return true;
}

void TDirectSound::SetPause(bool p) {
    bPause = p;
}

bool TDirectSound::IsPaused() {
    return bPause;
}

// ----------------------------------------------------------------- TDSSoundFile
TDSSoundFile::TDSSoundFile()
    : bPlaying(false), bPaused(false), iVolume(0), iPan(0), iEndSoundSynchro(-1) {}

TDSSoundFile::~TDSSoundFile() = default;

bool TDSSoundFile::Open(char* pathName, char* name) {
    // Beginning() passes our own strings back: copy them before touching anything else.
    const std::string path = pathName != nullptr ? pathName : "";
    soundName = std::string(name != nullptr ? name : "");
    soundPathName = path;

    stop();
    iVolume = 0;
    iPan = 0;
    if (DSGame == nullptr || DSGame->pEngine == nullptr) {
        return false;
    }
    auto voice = std::make_unique<zg::audio::Voice>();
    voice->engine = DSGame->pEngine;
    if (!voice->open(soundPathName)) {
        SDL_Log("Audio: cannot play %s", soundPathName.c_str());
        return false;
    }
    pVoice = std::move(voice);
    return true;
}

void TDSSoundFile::stop() {
    pVoice.reset();
    bPlaying = false;
}

void TDSSoundFile::Play() {
    if (pVoice == nullptr) {
        return;
    }
    bPaused = false;
    bPlaying = ma_sound_start(&pVoice->sound) == MA_SUCCESS;
}

void TDSSoundFile::SetPause(bool pause) {
    bPaused = pause;
    if (pVoice == nullptr || !bPlaying) {
        return;
    }
    if (pause) {
        ma_sound_stop(&pVoice->sound);
    } else if (!ma_sound_at_end(&pVoice->sound)) {
        ma_sound_start(&pVoice->sound); // a finished sound would start over
    }
}

// Called once a frame while the sound plays: tells the scripts when it is over.
void TDSSoundFile::DSWinMain() {
    if (!bPlaying || pVoice == nullptr || !ma_sound_at_end(&pVoice->sound)) {
        return;
    }
    bPlaying = false;
    if (iEndSoundSynchro != -1) {
        if (MemMutexLib != nullptr) {
            MemMutexLib->FreeMutex(iEndSoundSynchro);
        }
        iEndSoundSynchro = -1;
    }
}

bool TDSSoundFile::isPlaying() {
    return bPlaying;
}

void TDSSoundFile::Beginning() {
    Open(soundPathName.data(), soundName.data());
}

bool TDSSoundFile::setVolume(int volume) {
    if (pVoice == nullptr) {
        return false;
    }
    iVolume = std::clamp(volume, -10000, 0); // DirectSound cannot amplify
    ma_sound_set_volume(&pVoice->sound, zg::audio::gainFromAttenuation(iVolume));
    return true;
}

bool TDSSoundFile::increaseVolume(int dtVol) {
    const long long volume = static_cast<long long>(getVolume()) + dtVol;
    return setVolume(static_cast<int>(std::clamp(volume, -10000LL, 0LL)));
}

int TDSSoundFile::getVolume() {
    return pVoice != nullptr ? iVolume : 0xFFFF;
}

// A positive pan attenuates the left speaker, a negative one the right speaker, and the other
// speaker keeps its level: the same as miniaudio's default "balance" mode.
bool TDSSoundFile::setPan(int pan) {
    if (pVoice == nullptr || pan < -10000 || pan > 10000) {
        return false; // out of range values are refused, not clamped
    }
    iPan = pan;
    const float quieter = 1.0f - zg::audio::gainFromAttenuation(-std::abs(pan));
    ma_sound_set_pan(&pVoice->sound, pan < 0 ? -quieter : quieter);
    return true;
}

int TDSSoundFile::getPan() {
    return iPan;
}

// ------------------------------------------------------------------ TDSMuzikLib
TDSMuzikLib::TDSMuzikLib(bool musik) : iCurrentMuzik(-1), bMusikGame(musik), iMusikVolume(0) {
    if (!bMusikGame) {
        return;
    }
    TINILib ini(const_cast<char*>(cIniZeGame));
    char audio[] = "Audio";

    // The original ignored these two settings of ZeGame.ini, "Muzic" and "MusicVolume".
    // Their values in the file of the game (Yes, 100) give the original behaviour.
    char muzicKey[] = "Muzic";
    char wanted[128] = "Yes";
    ini.GetStringProfile(audio, muzicKey, wanted);
    if (std::strcmp(wanted, "No") == 0) {
        bMusikGame = false;
        return;
    }
    char volumeKey[] = "MusicVolume";
    const double percent = std::clamp(ini.GetFloatProfile(audio, volumeKey, 100.0), 0.0, 100.0);
    iMusikVolume = static_cast<int>(-50.0 * (100.0 - percent)); // same scale as SFXVolume

    char countKey[] = "NbMusic";
    const int count = ini.GetIntProfile(audio, countKey, 0);
    for (int i = 1; i <= count; ++i) {
        std::string key = "MusicFile" + std::to_string(i);
        char file[128] = "";
        ini.GetStringProfile(audio, key.data(), file);
        std::unique_ptr<TDSSoundFile> music(AllocateSoundFile(file));
        std::string path = std::string(cPathMuzik) + file;
        if (music != nullptr && music->Open(path.data(), file)) {
            vSoundMuzik.push_back(music.release());
        }
    }
}

TDSMuzikLib::~TDSMuzikLib() {
    for (TDSSoundFile* music : vSoundMuzik) {
        delete music;
    }
}

TDSSoundFile* TDSMuzikLib::AllocateSoundFile(char* filename) {
    if (DSGame == nullptr || DSGame->pEngine == nullptr || filename == nullptr) {
        return nullptr;
    }
    if (!zg::audio::hasExtension(filename, ".wav") && !zg::audio::hasExtension(filename, ".mp3")) {
        return nullptr;
    }
    return new TDSSoundFile();
}

void TDSMuzikLib::setVolume(double percent) {
    iMusikVolume = percent <= 0.0 ? -10000 : static_cast<int>(-50.0 * (100.0 - percent));
    for (TDSSoundFile* music : vSoundMuzik) {
        music->setVolume(iMusikVolume);
    }
}

// Plays the musics one after the other, then starts again.
void TDSMuzikLib::MuzikManage() {
    if (!bMusikGame || vSoundMuzik.empty()) {
        return;
    }
    if (iCurrentMuzik != -1) {
        TDSSoundFile* current = vSoundMuzik[static_cast<std::size_t>(iCurrentMuzik)];
        if (current->isPlaying()) {
            current->DSWinMain();
            return;
        }
    }
    const bool first = iCurrentMuzik == -1;
    iCurrentMuzik = (iCurrentMuzik + 1) % getNbMuzik();
    TDSSoundFile* next = vSoundMuzik[static_cast<std::size_t>(iCurrentMuzik)];
    if (!first) {
        next->Beginning();
    }
    next->setVolume(iMusikVolume);
    next->Play();
}

void TDSMuzikLib::SetPause(bool pause) {
    if (DSGame == nullptr || DSGame->IsPaused() == pause) {
        return;
    }
    if (iCurrentMuzik != -1) {
        DSGame->SetPause(pause);
        vSoundMuzik[static_cast<std::size_t>(iCurrentMuzik)]->SetPause(pause);
    }
}

// ---------------------------------------------------------------- Game start/end
void InitGame_DirectSound(HWND hWnd) {
    char sound[128] = "";
    TINILib ini(const_cast<char*>(cIniZeGame));
    char audio[] = "Audio";
    char soundKey[] = "Sound";
    ini.GetStringProfile(audio, soundKey, sound);
    const bool enabled = std::strcmp(sound, "Yes") == 0;

    // Even muted, the engine runs: scripts wait for the end of their sound effects.
    const zg::audio::Output asked = zg::audio::nextOutput;
    if (!enabled && asked == zg::audio::Output::Device) {
        zg::audio::setOutput(zg::audio::Output::Silent);
    }
    DSGame = new TDirectSound();
    DSGame->InitDSound(hWnd);
    zg::audio::setOutput(asked);

    DSMuzikLib = new TDSMuzikLib(enabled);
}

void CloseGame_DirectSound() {
    delete DSMuzikLib;
    DSMuzikLib = nullptr;
    delete DSGame;
    DSGame = nullptr;
}
