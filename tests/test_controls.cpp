// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keyboard and gamepad, the settings of the player, the fixed time step and the menu.
#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"
#include "D3DLib.h"
#include "DIlib.h"
#include "FixedStep.h"
#include "Input.h"
#include "MapLib.h"
#include "Overlay.h"
#include "PersoLib.h"
#include "Settings.h"
#include "SoftwareSurface.h"
#include "TouchControls.h"
#include "Video.h"
#include "ZeGameMain.h"
#include "game_files.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
namespace input = zg::input;
using input::Action;

extern ePeriodeMode PERIODE_MODE; // defined in ZeGameMain.cpp

namespace {

void key(SDL_Scancode scancode, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = scancode;
    event.key.down = down;
    input::handleEvent(event);
}

void button(SDL_GamepadButton which, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.button = static_cast<Uint8>(which);
    event.gbutton.down = down;
    input::handleEvent(event);
}

input::Binding& binding(input::Bindings& keys, Action action) {
    return keys[static_cast<int>(action)];
}

bool hasAssets() {
    return fs::exists(fs::path(ZG_ASSETS_DIR) / "ZeGame.ini");
}

// An empty folder of settings, so that the tests never touch the player's.
fs::path freshConfigFolder(const char* name) {
    const fs::path folder = fs::temp_directory_path() / "zegame-tests" / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    zg::setConfigFolder(folder);
    return folder;
}

std::string content(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

TEST_CASE("The fixed step follows the game's rate, not the display's", "[controls]") {
    zg::FixedStep step;
    uint64_t now = 1'000'000'000;
    CHECK(step.advance(now, 33) == 1); // the first frame does not wait
    int frames = 0;
    for (int i = 0; i < 600; ++i) { // ten seconds of a 60 Hz display
        now += 1'000'000'000 / 60;
        frames += step.advance(now, 33);
    }
    CHECK(frames >= 329);
    CHECK(frames <= 330);
    CHECK(step.advance(now + 3'000'000'000ULL, 33) == zg::FixedStep::kMaxFrames); // after a freeze
    step.reset();
    CHECK(step.advance(now + 9'000'000'000ULL, 33) == 1);
}

TEST_CASE("The keys are written by name and read back", "[controls]") {
    for (const input::Binding& original : input::defaultBindings()) {
        input::Binding read;
        CHECK(input::keysFromText(input::keysToText(original), read));
        CHECK(input::buttonFromText(input::buttonToText(original), read));
        CHECK(read == original);
    }
    input::Binding chosen;
    CHECK(input::keysFromText(" Space , Keypad 5 ", chosen));
    CHECK(chosen.keys[0] == SDL_SCANCODE_SPACE);
    CHECK(chosen.keys[1] == SDL_SCANCODE_KP_5);
    CHECK_FALSE(input::keysFromText("NoSuchKey", chosen));
    CHECK_FALSE(input::keysFromText("A,B,C", chosen));
    CHECK_FALSE(input::keysFromText("", chosen));
    CHECK(chosen.keys[0] == SDL_SCANCODE_SPACE); // kept when not understood
    CHECK(input::keysFromText("none", chosen));
    CHECK(chosen.keys[0] == SDL_SCANCODE_UNKNOWN);
}

TEST_CASE("Only the changed values of ZeGame.ini are rewritten", "[controls]") {
    const std::string ini = "[Options]\r\n; comment\r\nWindowed=No\r\n\r\n[Audio]\r\nSFXVolume   = 95\r\n";
    CHECK(zg::setIniValue(ini, "Audio", "SFXVolume", "50") ==
          "[Options]\r\n; comment\r\nWindowed=No\r\n\r\n[Audio]\r\nSFXVolume=50\r\n");
    CHECK(zg::setIniValue(ini, "Options", "Ratio", "4:3") ==
          "[Options]\r\n; comment\r\nWindowed=No\r\nRatio=4:3\r\n\r\n[Audio]\r\nSFXVolume   = 95\r\n");
    CHECK(zg::setIniValue("[A]\nx=1", "A", "y", "2") == "[A]\nx=1\ny=2\n");
    CHECK(zg::setIniValue("[A]\nx=1\n", "Keys", "Jump", "W") == "[A]\nx=1\n\n[Keys]\nJump=W\n");
}

TEST_CASE("The player's settings are saved and loaded", "[controls][assets]") {
    if (!hasAssets()) {
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(ZG_ASSETS_DIR);
    const fs::path folder = freshConfigFolder("settings");
    const zg::Settings original = zg::loadSettings();
    CHECK(original.fullscreen); // Windowed=No in the game's file
    CHECK(original.effects == 95);
    CHECK(original.keys == input::defaultBindings());

    zg::Settings changed = original;
    changed.fullscreen = false;
    changed.classic = true;
    changed.brightness = 120;
    changed.music = 40;
    binding(changed.keys, Action::Jump).keys = {SDL_SCANCODE_J, SDL_SCANCODE_UNKNOWN};
    binding(changed.keys, Action::Hit).button = SDL_GAMEPAD_BUTTON_SOUTH;
    REQUIRE(zg::saveSettings(changed, original));
    CHECK(zg::loadSettings() == changed);
    // The rest of the game's file is kept, accents included (CP1252).
    const std::string saved = content(folder / "ZeGame.ini");
    CHECK(saved.find("ZgpFile5 = PakGui.zgp") != std::string::npos);
    CHECK(saved.find("acc\xE9l\xE9ration") != std::string::npos);
    fs::remove_all(folder);
}

TEST_CASE("The stick walks, runs and turns in eight directions", "[controls]") {
    const auto stick = [](int x, int y) {
        input::Snapshot snapshot;
        input::applyStick(x, y, snapshot);
        return snapshot;
    };
    CHECK_FALSE(stick(200, 100).analog); // dead zone
    const auto walk = stick(600, 0);
    CHECK(walk.pressed(Action::Right));
    CHECK_FALSE(walk.pressed(Action::Up));
    CHECK(walk.pressed(Action::WalkSlowly));
    CHECK(walk.analogPercent == 46);
    const auto run = stick(-707, -707);
    CHECK(run.pressed(Action::Left));
    CHECK(run.pressed(Action::Up));
    CHECK(run.pressed(Action::Run));
    CHECK_FALSE(run.pressed(Action::WalkSlowly));
}

TEST_CASE("Keys and buttons reach the engine's variables", "[controls]") {
    input::releaseAll();
    input::bindings() = input::defaultBindings();
    TDirectInput devices(nullptr);
    devices.CreateDevice(true, false, true);

    key(SDL_SCANCODE_UP, true);
    key(SDL_SCANCODE_Z, true);
    key(SDL_SCANCODE_F1, true);
    key(SDL_SCANCODE_ESCAPE, true);
    devices.AnalyseKeys();
    CHECK(Key_UP);
    CHECK(Key_BACKSLASH); // jump
    CHECK(Key_F1 == EVENTKEY_APPUYE);
    CHECK_FALSE(Key_ESCAPE); // it opens the menu instead
    devices.AnalyseKeys();
    CHECK(Key_F1 == EVENTKEY_ENFONCEE);

    input::releaseAll();
    devices.AnalyseKeys();
    CHECK_FALSE(Key_UP);
    CHECK(Key_F1 == EVENTKEY_RELACHEE);

    // A key pressed and released between two frames of the game is not lost.
    key(SDL_SCANCODE_SPACE, true);
    key(SDL_SCANCODE_SPACE, false);
    devices.AnalyseKeys();
    CHECK(Key_SPACE);
    devices.AnalyseKeys();
    CHECK_FALSE(Key_SPACE);

    button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    devices.AnalyseKeys();
    CHECK(Key_BACKSLASH);
    devices.UnActive(false, false, true); // F7
    devices.AnalyseKeys();
    CHECK_FALSE(Key_BACKSLASH);
    input::releaseAll();
}

TEST_CASE("The touch controls act like a stick and buttons", "[controls]") {
    input::releaseAll();
    CHECK(input::setTouchAction("Jump", true));
    CHECK_FALSE(input::setTouchAction("jump!", true));
    input::setTouchStick(700, 0);
    input::Snapshot now = input::poll(false); // without a gamepad
    CHECK(now.pressed(Action::Jump)); // while walking
    CHECK(now.pressed(Action::Right));
    CHECK(now.analog);
    CHECK_FALSE(now.pressed(Action::Run));

    input::setTouchStick(0, -1000);
    now = input::poll(true);
    CHECK(now.pressed(Action::Up));
    CHECK(now.pressed(Action::Run));

    // The arrows have priority, and a quick tap still counts once.
    key(SDL_SCANCODE_LEFT, true);
    input::setTouchAction("Jump", false);
    input::setTouchAction("Hit", true);
    input::setTouchAction("Hit", false);
    now = input::poll(true);
    CHECK(now.pressed(Action::Left));
    CHECK_FALSE(now.pressed(Action::Up));
    CHECK_FALSE(now.pressed(Action::Jump));
    CHECK(now.pressed(Action::Hit));
    CHECK_FALSE(input::poll(true).pressed(Action::Hit));

    input::releaseAll();
    CHECK_FALSE(input::poll(true).pressed(Action::Up));
}

TEST_CASE("The hero walks, changes weapon and jumps with the keyboard", "[controls][assets]") {
    if (!hasAssets()) {
        if (std::getenv("ZG_REQUIRE_ASSETS") != nullptr) {
            FAIL("No game data: run ./scripts/fetch-assets.sh");
        }
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(ZG_ASSETS_DIR);
    const fs::path folder = freshConfigFolder("play");
    input::releaseAll();
    input::bindings() = input::defaultBindings();
    InitPak_Ini();
    CFG_AJOUT_PNJ = false;
    CFG_DEMO_TOURNANTE = false;

    for (const char* level : {"New.niv", "Milia.niv", "big.niv"}) {
        CAPTURE(level);
        CFG_SCREEN_WIDTH = 640;
        CFG_SCREEN_HEIGHT = 480;
        InitPack_StartGame();
        LevelName = level;
        InitPack_StartLevel();
        bGameActive = true;
        const auto frames = [](int count) {
            for (int i = 0; i < count; ++i) {
                MainLoop();
            }
        };
        frames(2);

        // At least one of the four arrows is not blocked by a wall.
        const double x = Hero->peX;
        const double y = Hero->peY;
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP,
                                         SDL_SCANCODE_LEFT}) {
            key(arrow, true);
            frames(30);
            key(arrow, false);
        }
        key(SDL_SCANCODE_DOWN, true);
        frames(30);
        key(SDL_SCANCODE_DOWN, false);
        CHECK((Hero->peX != x || Hero->peY != y));

        CHECK(Hero->ArmeEnMain == NOWEAPON);
        for (const int weapon : {EPEE1, PETOIRE1, NOWEAPON}) {
            key(SDL_SCANCODE_LALT, true);
            frames(3);
            key(SDL_SCANCODE_LALT, false);
            frames(3);
            CHECK(Hero->ArmeEnMain == weapon);
            key(SDL_SCANCODE_LCTRL, true); // a blow with each weapon
            frames(20);
            key(SDL_SCANCODE_LCTRL, false);
            frames(5);
        }
        for (const SDL_Scancode other : {SDL_SCANCODE_Z, SDL_SCANCODE_SPACE, SDL_SCANCODE_K,
                                         SDL_SCANCODE_K, SDL_SCANCODE_F4, SDL_SCANCODE_F8,
                                         SDL_SCANCODE_F12}) {
            key(other, true);
            frames(2);
            key(other, false);
            frames(30);
        }
        CHECK(FONCTION_DEBUG_HERO);
        FONCTION_DEBUG_HERO = FALSE;
        AFFICH_MODE = LAYER_ALL;
        PERIODE_MODE = PERIODE_JOUR;
        CHECK(bGameActive);

        ClosePack_EndLevel();
        ClosePack_EndGame();
    }
    fs::remove_all(folder);
}

// The pictures of the menu and of the help are written next to the renderer's, to look at them.
TEST_CASE("The menu takes the keys and binds the one chosen", "[controls][assets]") {
    if (!hasAssets()) {
        SKIP("No game data: run ./scripts/fetch-assets.sh");
    }
    zg::setDataFolder(ZG_ASSETS_DIR);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    zg::video::WindowOptions options;
    options.hidden = true;
    REQUIRE(zg::video::open(options));
    zg::Settings settings;
    REQUIRE(zg::overlay::init(settings));

    const auto picture = [](const char* name) {
        for (int i = 0; i < 4; ++i) { // ImGui lays out its windows over a few frames
            zg::video::compose();
            zg::overlay::render(854, 480);
        }
        SDL_Surface* shot = SDL_RenderReadPixels(zg::video::renderer(), nullptr);
        REQUIRE(shot != nullptr);
        fs::create_directories(ZG_RENDER_DIR);
        CHECK(SDL_SaveBMP(shot, (fs::path(ZG_RENDER_DIR) / name).string().c_str()));
        SDL_DestroySurface(shot);
    };
    FONCTION_HELP = TRUE;
    picture("help.bmp");
    FONCTION_HELP = FALSE;

    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.down = true;
    event.key.scancode = SDL_SCANCODE_UP;
    CHECK_FALSE(zg::overlay::handleEvent(event)); // for the game
    event.key.scancode = SDL_SCANCODE_ESCAPE;
    CHECK(zg::overlay::handleEvent(event));
    CHECK(zg::overlay::menuOpen());
    picture("menu.bmp");
    event.key.scancode = SDL_SCANCODE_UP;
    CHECK(zg::overlay::handleEvent(event)); // the game does not see it
    event.key.scancode = SDL_SCANCODE_ESCAPE;
    CHECK(zg::overlay::handleEvent(event));
    CHECK_FALSE(zg::overlay::menuOpen());

    DS = nullptr; // still that of the game closed by another test
    // With a finger: up and down scrolls and changes nothing, sideways moves a slider.
    SDL_SetWindowSize(zg::video::window(), 844, 390); // a phone: the menu is higher than that
    zg::overlay::openTouchMenu();
    picture("menu-touch.bmp");
    const zg::Settings before = settings;
    const auto drag = [&picture](float x, float y, float toX, float toY) {
        SDL_Event touch{};
        touch.type = SDL_EVENT_MOUSE_MOTION;
        touch.motion.windowID = SDL_GetWindowID(zg::video::window());
        touch.motion.which = SDL_TOUCH_MOUSEID;
        touch.motion.x = x;
        touch.motion.y = y;
        zg::overlay::handleEvent(touch);
        SDL_Event press{};
        press.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        press.button.windowID = touch.motion.windowID;
        press.button.which = SDL_TOUCH_MOUSEID;
        press.button.button = SDL_BUTTON_LEFT;
        press.button.down = true;
        press.button.x = x;
        press.button.y = y;
        zg::overlay::handleEvent(press);
        picture("menu-touch-drag.bmp");
        touch.motion.x = toX;
        touch.motion.y = toY;
        zg::overlay::handleEvent(touch);
        picture("menu-touch-drag.bmp");
        press.type = SDL_EVENT_MOUSE_BUTTON_UP;
        press.button.down = false;
        press.button.x = toX;
        press.button.y = toY;
        zg::overlay::handleEvent(press);
        picture("menu-touch-drag.bmp");
    };
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(zg::video::window(), &width, &height);
    const auto x = static_cast<float>(width) / 2;
    const std::string shots = (fs::path(ZG_RENDER_DIR) / "menu-touch").string();
    for (float y = static_cast<float>(height) * 0.9f; y > static_cast<float>(height) * 0.2f; y -= 20) {
        drag(x, y, x, y - 60);
    }
    CHECK(settings == before);
    const bool scrolled = content(shots + ".bmp") != content(shots + "-drag.bmp");
    CHECK(scrolled);
    for (float y = static_cast<float>(height) * 0.9f; y > static_cast<float>(height) * 0.2f; y -= 20) {
        drag(x, y, x - 60, y);
    }
    CHECK_FALSE(settings == before);

    zg::overlay::shutdown();
    zg::video::close();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    input::bindings() = input::defaultBindings();
}

// The controls that the game draws on Android.
TEST_CASE("Each finger keeps its own touch control", "[controls]") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    zg::video::WindowOptions options;
    options.hidden = true;
    REQUIRE(zg::video::open(options));
    SDL_SetWindowSize(zg::video::window(), 800, 400);
    input::releaseAll();
    const auto finger = [](Uint32 type, SDL_FingerID id, float x, float y) {
        SDL_Event event{};
        event.type = type;
        event.tfinger.fingerID = id;
        event.tfinger.x = x / 800;
        event.tfinger.y = y / 400;
        return zg::touch::handleEvent(event);
    };
    constexpr float kJumpX = 746;
    constexpr float kJumpY = 352;

    CHECK_FALSE(finger(SDL_EVENT_FINGER_DOWN, 1, kJumpX, kJumpY)); // not enabled
    zg::touch::setEnabled(true);

    // The stick comes under the thumb: only its moves count.
    CHECK(finger(SDL_EVENT_FINGER_DOWN, 1, 150, 250));
    CHECK_FALSE(input::poll(false).pressed(Action::Right));
    CHECK(finger(SDL_EVENT_FINGER_MOTION, 1, 250, 250));
    CHECK(finger(SDL_EVENT_FINGER_DOWN, 2, kJumpX, kJumpY));
    input::Snapshot now = input::poll(false);
    CHECK(now.pressed(Action::Right));
    CHECK(now.pressed(Action::Run));
    CHECK(now.pressed(Action::Jump));
    CHECK_FALSE(now.pressed(Action::Hit));

    // The thumb leaves the button without letting go: still pressed, and the other one still walks.
    CHECK(finger(SDL_EVENT_FINGER_MOTION, 2, 500, 100));
    CHECK(input::poll(false).pressed(Action::Jump));
    CHECK(finger(SDL_EVENT_FINGER_UP, 2, 500, 100));
    now = input::poll(false);
    CHECK_FALSE(now.pressed(Action::Jump));
    CHECK(now.pressed(Action::Right));
    CHECK(finger(SDL_EVENT_FINGER_CANCELED, 1, 250, 250)); // taken back by the system
    CHECK_FALSE(input::poll(false).pressed(Action::Right));

    // Nothing under the finger, nor the hidden button to come back to life.
    CHECK_FALSE(finger(SDL_EVENT_FINGER_DOWN, 3, 400, 300));
    CHECK_FALSE(finger(SDL_EVENT_FINGER_UP, 3, 400, 300));

    // The window loses the focus: a finger still down does nothing until it is put down again.
    CHECK(finger(SDL_EVENT_FINGER_DOWN, 4, 150, 250));
    zg::touch::releaseAll();
    input::releaseAll();
    CHECK_FALSE(finger(SDL_EVENT_FINGER_MOTION, 4, 250, 250));
    CHECK_FALSE(input::poll(false).pressed(Action::Right));

    zg::touch::setEnabled(false);
    zg::video::close();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
