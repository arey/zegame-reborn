// SPDX-License-Identifier: GPL-3.0-or-later
//
// The sounds of the game, mixed in memory: no sound card is needed.
// The tests on the real data are skipped without it, unless ZG_REQUIRE_ASSETS is set.
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "DSLib.h"
#include "FileManager.h"
#include "IDMap.h"
#include "MemLib.h"
#include "PakFile.h"
#include "PersoLib.h"
#include "SoundEffect.h"
#include "SoundLib.h"
#include "ZeGameMain.h"
#include "audio_output.h"
#include "game_files.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct Peaks {
    float left = 0.0f;
    float right = 0.0f;
};

// Mixes the next 'seconds' of sound and returns the loudest sample of each speaker.
Peaks render(double seconds) {
    constexpr int kBlock = 1024;
    std::vector<float> block(kBlock * zg::audio::kChannels);
    Peaks peaks;
    for (int left = static_cast<int>(seconds * zg::audio::kSampleRate); left > 0; left -= kBlock) {
        const int frames = std::min(left, kBlock);
        zg::audio::render(block.data(), frames);
        for (std::size_t i = 0; i < static_cast<std::size_t>(frames) * 2; i += 2) {
            peaks.left = std::max(peaks.left, std::abs(block[i]));
            peaks.right = std::max(peaks.right, std::abs(block[i + 1]));
        }
    }
    return peaks;
}

void requireData() {
    const fs::path assets = ZG_ASSETS_DIR;
    if (!fs::exists(assets / "ZeGame.ini")) {
        if (std::getenv("ZG_REQUIRE_ASSETS") != nullptr) {
            FAIL("No game data: run ./scripts/fetch-assets.sh");
        }
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(assets);
    zg::setConfigFolder(assets); // not the settings of the player running the tests
}

// The real data, the sound of the game and its mutex library.
class GameAudio {
  public:
    GameAudio() {
        requireData();
        zg::audio::setOutput(zg::audio::Output::Manual);
        InitGame_FileManager();
        InitGame_MemLib();
        InitGame_DirectSound(nullptr);
    }
    ~GameAudio() {
        CloseGame_DirectSound();
        CloseGame_MemLib();
        CloseGame_FileManager();
        zg::audio::setOutput(zg::audio::Output::Device);
    }
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;
};

// The sound effect manager of the game, with the IDs it needs.
class GameEffects : public GameAudio {
  public:
    GameEffects() {
        IDSoundEffect = new std::IDMap;
        IDSoundEffect->LireFileID(cIDSoundEffectFilename);
        InitPack_SoundManager();
    }
    ~GameEffects() {
        DisablePack_SoundManager();
        delete IDSoundEffect;
        IDSoundEffect = nullptr;
    }
    GameEffects(const GameEffects&) = delete;
    GameEffects& operator=(const GameEffects&) = delete;
};

// Plays one file alone and returns its peaks over the first 'seconds'.
Peaks peaksOf(const char* name, int volume, int pan, double seconds = 1.0) {
    TDSSoundFile sound;
    std::string path = name;
    REQUIRE(sound.Open(path.data()));
    sound.setPan(pan);
    sound.setVolume(volume);
    sound.Play();
    return render(seconds);
}

} // namespace

TEST_CASE("Every sound file of the game is decoded to the end", "[audio]") {
    const GameAudio audio;
    std::vector<std::string> names = {"Muzik\\plaine.mp3", "Muzik\\machines.mp3"};
    TPakFile pak;
    REQUIRE(pak.OpenPakFile(const_cast<char*>("PakSound.zgp")));
    for (const sZgfFile& file : pak.GetZgfFiles()) {
        const std::string key = zg::pakKey(file.sZgfName);
        if (key.ends_with(".wav") || key.ends_with(".mp3")) {
            names.emplace_back(file.sZgfName);
        }
    }
    CHECK(names.size() == 2 + 32);
    // MPEG audio inside a RIFF header: miniaudio cannot read it. The game never loads it, as
    // SoundFiles.ini names the "Sword Clashes 1.wav" next to it.
    CHECK(std::erase(names, std::string("Sound\\Sword Clashes 1.mp3")) == 1);

    for (std::string& name : names) {
        INFO(name);
        TDSSoundFile sound;
        REQUIRE(sound.Open(name.data()));
        sound.Play();
        CHECK(sound.isPlaying());
        float loudest = 0.0f;
        int seconds = 0;
        while (sound.isPlaying() && seconds < 600) {
            loudest = std::max(loudest, render(1.0).left);
            ++seconds;
            sound.DSWinMain();
        }
        CHECK_FALSE(sound.isPlaying());
        CHECK(loudest > 0.01f);
    }
}

TEST_CASE("Volume and pan follow DirectSound", "[audio]") {
    const GameAudio audio;
    const char* const file = "Sound\\Chin Punch 1.wav";
    const Peaks full = peaksOf(file, 0, 0);
    REQUIRE(full.left > 0.05f);
    REQUIRE(full.right > 0.05f);

    const Peaks quieter = peaksOf(file, -2000, 0); // -20 dB
    CHECK(quieter.left == Catch::Approx(full.left / 10).epsilon(0.02));
    CHECK(quieter.right == Catch::Approx(full.right / 10).epsilon(0.02));

    const Peaks silent = peaksOf(file, -10000, 0);
    CHECK(silent.left == 0.0f);

    const Peaks toTheRight = peaksOf(file, 0, 600); // left speaker -6 dB
    CHECK(toTheRight.left == Catch::Approx(full.left * std::pow(10.0f, -0.3f)).epsilon(0.02));
    CHECK(toTheRight.right == Catch::Approx(full.right).epsilon(0.02));

    const Peaks toTheLeft = peaksOf(file, 0, -600);
    CHECK(toTheLeft.left == Catch::Approx(full.left).epsilon(0.02));
    CHECK(toTheLeft.right == Catch::Approx(full.right * std::pow(10.0f, -0.3f)).epsilon(0.02));
}

TEST_CASE("A paused sound resumes where it stopped", "[audio]") {
    const GameAudio audio;
    TDSSoundFile sound;
    std::string name = "Muzik\\plaine.mp3";
    REQUIRE(sound.Open(name.data()));
    sound.Play();
    render(1.0);
    sound.SetPause(true);
    CHECK(render(0.5).left == 0.0f);
    CHECK(sound.isPlaying());
    sound.SetPause(false);
    CHECK(render(1.0).left > 0.0f);
}

TEST_CASE("The two musics play one after the other, then again", "[audio]") {
    const GameAudio audio;
    REQUIRE(DSMuzikLib->getNbMuzik() == 2);
    std::vector<int> played;
    // Three changes of music take less than ten minutes.
    for (int second = 0; second < 1200 && played.size() < 3; ++second) {
        DSMuzikLib->MuzikManage();
        if (played.empty() || played.back() != DSMuzikLib->getCurrentMuzik()) {
            played.push_back(DSMuzikLib->getCurrentMuzik());
        }
        render(1.0);
    }
    CHECK(played == std::vector<int>{0, 1, 0});
}

TEST_CASE("The sound effects of the game play and release their scripts", "[audio]") {
    const GameEffects effects;
    REQUIRE(GameSoundManager->isSoundGame());

    // All sounds at once, with the two that SoundFiles.ini misnames.
    std::set<std::string> silent;
    for (const auto& [name, id] : IDSoundEffect->MapID) {
        if (!GameSoundManager->playSound(id)) {
            silent.insert(LPCSTR(name));
        }
    }
    CHECK(silent == std::set<std::string>{});
    CHECK_FALSE(GameSoundManager->playSound(9999));
    render(60.0);
    GameSoundManager->SoundEffectManage();

    const int mutex = MemMutexLib->NewMutex();
    REQUIRE(GameSoundManager->playSound(0));
    REQUIRE(GameSoundManager->setMutexSynchro(mutex));
    GameSoundManager->SoundEffectManage();
    CHECK(MemMutexLib->GetValMutex(mutex) == 1);
    render(30.0);
    GameSoundManager->SoundEffectManage(); // end of the sound
    CHECK(MemMutexLib->GetValMutex(mutex) != 1);
}

// The formulas of SoundEffect.cpp, with the hero of a real level.
TEST_CASE("Sound effects are placed around the hero", "[audio]") {
    requireData();
    zg::audio::setOutput(zg::audio::Output::Manual);
    InitPack_StartGame();
    LevelName = "New.niv";
    InitPack_StartLevel();

    const double x = Hero->PersoNivX;
    const double y = Hero->PersoNivY;
    const auto peaksFrom = [&](double fromX, double fromY) {
        GameSoundEffectManager->playSoundFrom(10, fromX, fromY); // CHIN_PUNCH_1
        const Peaks peaks = render(3.0);
        GameSoundManager->SoundEffectManage();
        return peaks;
    };
    const Peaks here = peaksFrom(x, y);
    CHECK(here.left > 0.05f);
    CHECK(here.right > 0.05f);
    // The recording is itself a little louder on the left: compare with the sound of the hero.
    const auto balance = [](const Peaks& peaks) { return peaks.right / peaks.left; };
    const double centre = balance(here);
    // The view is isometric: the right of the screen is towards +x and -y.
    CHECK(balance(peaksFrom(x + 4, y)) > 1.2 * centre);
    CHECK(balance(peaksFrom(x, y - 4)) > 1.2 * centre);
    CHECK(balance(peaksFrom(x - 4, y)) < centre / 1.2);
    CHECK(balance(peaksFrom(x, y + 4)) < centre / 1.2);
    CHECK(balance(peaksFrom(x - 4, y - 4)) == Catch::Approx(centre).margin(0.01)); // straight above
    CHECK(balance(peaksFrom(x + 0.1, y)) == Catch::Approx(centre).margin(0.01));   // almost on the hero
    CHECK(peaksFrom(x, y + 6).left < here.left);
    CHECK(peaksFrom(x, y + 1000).left == 0.0f); // beyond MaxDistance

    ClosePack_EndLevel();
    ClosePack_EndGame();
    zg::audio::setOutput(zg::audio::Output::Device);
}
