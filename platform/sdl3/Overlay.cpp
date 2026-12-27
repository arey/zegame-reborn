// SPDX-License-Identifier: GPL-3.0-or-later
#include "Overlay.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Animall.h"
#include "Consts.h"
#include "LevelChange.h"
#include "PersoLib.h"
#include "Programs.h"
#include "TextOverlay.h"
#include "TouchControls.h"
#include "TimeClock.h"
#include "Video.h"
#include "game_files.h"
#include "map_characters.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace zg::overlay {
namespace {

using input::Action;

struct Menu {
    Settings* settings = nullptr;
    bool open = false;
    bool quit = false;
    int capturing = -1; // action whose key or button is awaited
    bool capturingButton = false;
    bool justOpened = false;
    bool hasEditor = false;        // the map editor is next to the game
    std::vector<LevelFile> levels; // the maps of the player, when the menu was opened
    std::string level; // the map chosen, until the program takes it
    bool touch = false; // used with a finger
    float scroll = 0;   // asked by a finger since the last frame, in points
};
Menu menu;

// A finger on the menu. SDL also tells its moves as those of a mouse, but these would change the
// setting under the finger that scrolls: they are held back until the finger's intent is known.
struct Finger {
    enum class Use { None, Unknown, Scroll, Mouse } use = Use::None;
    SDL_Event press{}; // the button event held back
    float y = 0;
};
Finger finger;
constexpr float kFingerSlack = 10; // points that a finger may move and still tap

// Android measures its windows in pixels, and the other systems in points.
float touchScale() {
    return touch::enabled() ? touch::scale() : 1.0f;
}

// True when the event must not reach ImGui.
bool filterFinger(const SDL_Event& event) {
    const bool press = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    const bool release = event.type == SDL_EVENT_MOUSE_BUTTON_UP;
    if (press || release) {
        if (event.button.which != SDL_TOUCH_MOUSEID) {
            menu.touch = menu.touch && !press; // a real mouse
            return false;
        }
        if (press) {
            menu.touch = true;
            finger = {Finger::Use::Unknown, event, event.button.y};
            return true;
        }
        const Finger::Use use = std::exchange(finger.use, Finger::Use::None);
        if (use == Finger::Use::Unknown) {
            ImGui_ImplSDL3_ProcessEvent(&finger.press); // a tap
        }
        return use == Finger::Use::Scroll;
    }
    if (event.type != SDL_EVENT_MOUSE_MOTION || event.motion.which != SDL_TOUCH_MOUSEID) {
        return false;
    }
    if (finger.use == Finger::Use::Unknown) {
        const float x = std::abs(event.motion.x - finger.press.button.x);
        const float y = std::abs(event.motion.y - finger.press.button.y);
        if (std::max(x, y) < kFingerSlack * touchScale()) {
            return true;
        }
        if (y > x) {
            finger.use = Finger::Use::Scroll;
        } else {
            finger.use = Finger::Use::Mouse; // sideways: a slider
            ImGui_ImplSDL3_ProcessEvent(&finger.press);
        }
    }
    if (finger.use == Finger::Use::Scroll) {
        menu.scroll += finger.y - event.motion.y;
        finger.y = event.motion.y;
        return true;
    }
    return false;
}

void styleMenu() {
    const ImGuiStyle normal;
    ImGuiStyle& style = ImGui::GetStyle();
    const float scale = touchScale();
    style.FramePadding = menu.touch ? ImVec2(12 * scale, 10 * scale) : normal.FramePadding;
    style.ItemSpacing = menu.touch ? ImVec2(12 * scale, 8 * scale) : normal.ItemSpacing;
    style.ScrollbarSize = menu.touch ? 20 * scale : normal.ScrollbarSize;
    style.GrabMinSize = menu.touch ? 28 * scale : normal.GrabMinSize;
}

// The keys that the help lists, in its order.
constexpr Action kHelp[] = {
    Action::Up,         Action::Down,         Action::Left,        Action::Right,
    Action::Run,        Action::WalkSlowly,   Action::Jump,        Action::Hit,
    Action::Use,        Action::ChangeWeapon, Action::Weapon1,     Action::Weapon2,
    Action::Weapon3,    Action::Die,          Action::Pause,       Action::Faster,
    Action::Slower,     Action::Help,         Action::FrameRate,   Action::RefreshMode,
    Action::Layers,     Action::Joypad,       Action::DayNight,    Action::DebugPanel,
    Action::GammaReset,
};

// The label of a key on the player's keyboard: "W" where an English one has "Z".
std::string keyName(SDL_Scancode scancode) {
    const char* name = SDL_GetKeyName(SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false));
    if (name == nullptr || name[0] == '\0') {
        name = SDL_GetScancodeName(scancode);
    }
    return name;
}

std::string keyNames(const input::Binding& binding) {
    std::string names;
    for (const SDL_Scancode key : binding.keys) {
        if (key != SDL_SCANCODE_UNKNOWN) {
            names += (names.empty() ? "" : ", ") + keyName(key);
        }
    }
    return names.empty() ? "-" : names;
}

const char* buttonName(SDL_GamepadButton button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_INVALID: return "-";
    case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
    case SDL_GAMEPAD_BUTTON_EAST: return "B";
    case SDL_GAMEPAD_BUTTON_WEST: return "X";
    case SDL_GAMEPAD_BUTTON_NORTH: return "Y";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
    case SDL_GAMEPAD_BUTTON_BACK: return "Back";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "Croix haut";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "Croix bas";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "Croix gauche";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "Croix droite";
    default: {
        const char* name = SDL_GetGamepadStringForButton(button);
        return name != nullptr ? name : "?";
    }
    }
}

// A key or a button serves one action once the player has chosen it.
void bindKey(int action, SDL_Scancode key) {
    for (input::Binding& binding : menu.settings->keys) {
        std::replace(binding.keys.begin(), binding.keys.end(), key, SDL_SCANCODE_UNKNOWN);
    }
    menu.settings->keys[action].keys = {key, SDL_SCANCODE_UNKNOWN};
    applySettings(*menu.settings);
}

void bindButton(int action, SDL_GamepadButton button) {
    for (input::Binding& binding : menu.settings->keys) {
        if (binding.button == button) {
            binding.button = SDL_GAMEPAD_BUTTON_INVALID;
        }
    }
    menu.settings->keys[action].button = button;
    applySettings(*menu.settings);
}

void drawTexts(const SDL_FRect& picture, float scale) {
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const float size = 16.0f * scale; // the height of the GDI system font
    for (const text::Item& item : text::shown()) {
        const ImVec2 at(picture.x + static_cast<float>(item.x) * scale,
                        picture.y + static_cast<float>(item.y) * scale);
        const ImU32 color =
            IM_COL32(item.color & 0xFF, (item.color >> 8) & 0xFF, (item.color >> 16) & 0xFF, 255);
        list->AddText(nullptr, size, ImVec2(at.x + scale, at.y + scale), IM_COL32(0, 0, 0, 200),
                      item.utf8.c_str());
        list->AddText(nullptr, size, at, color, item.utf8.c_str());
    }
}

// The life of the hero, a red flash at each blow, and how to come back from death.
void drawLife(const SDL_FRect& picture, float scale) {
    constexpr int kFullLife = 100;
    constexpr unsigned kFlashMs = 350;
    ImDrawList* list = ImGui::GetBackgroundDrawList();

    const unsigned sinceBlow = GameHistory->GetTime() - Hero->uLastHurtTime;
    if (Hero->uLastHurtTime != 0 && sinceBlow < kFlashMs) {
        const int alpha = static_cast<int>(80 * (kFlashMs - sinceBlow) / kFlashMs);
        list->AddRectFilled(ImVec2(picture.x, picture.y),
                            ImVec2(picture.x + picture.w, picture.y + picture.h),
                            IM_COL32(200, 0, 0, alpha));
    }

    // Thin and see-through, and only while the hero is hurt. At the top in the middle: the corners
    // have the notch of the phones, the frame rate and the touch buttons.
    if (Hero->getLife() >= kFullLife) {
        return;
    }
    const ImVec2 size(80 * scale, 4 * scale);
    const ImVec2 from(picture.x + (picture.w - size.x) / 2, picture.y + 10 * scale);
    const ImVec2 to(from.x + size.x, from.y + size.y);
    const float life = static_cast<float>(Hero->getLife()) / kFullLife;
    list->AddRectFilled(from, to, IM_COL32(0, 0, 0, 110), 2 * scale);
    if (life > 0) {
        list->AddRectFilled(from, ImVec2(from.x + size.x * life, to.y), IM_COL32(194, 42, 28, 190),
                            2 * scale);
    }
}

// True when the touch controls of the page show their own button to come back to life.
bool tellPage(bool dead) {
#ifdef __EMSCRIPTEN__
    static bool told = false;
    static bool handled = false;
    if (dead != told) {
        told = dead;
        handled = EM_ASM_INT({ return Module["onDeath"] && Module["onDeath"](!!$0) ? 1 : 0; }, dead);
    }
    return handled;
#else
    static_cast<void>(dead);
    return false;
#endif
}

void drawDeath(const SDL_FRect& picture, float scale) {
    const input::Bindings& keys = menu.settings->keys;
    std::string text = "Appuyez sur " + keyNames(keys[static_cast<int>(Action::Die)]);
    if (SDL_HasGamepad()) {
        text += std::string(" (manette : ") +
                buttonName(keys[static_cast<int>(Action::Use)].button) + ")";
    }
    text += " pour revivre";
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const float fontSize = 22 * scale;
    const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0, text.c_str());
    const ImVec2 at(picture.x + (picture.w - size.x) / 2, picture.y + picture.h * 0.7f);
    const float margin = 10 * scale;
    list->AddRectFilled(ImVec2(at.x - margin, at.y - margin),
                        ImVec2(at.x + size.x + margin, at.y + size.y + margin),
                        IM_COL32(0, 0, 0, 170), 4 * scale);
    list->AddText(nullptr, fontSize, at, IM_COL32(241, 227, 204, 255), text.c_str());
}

void drawHelp(const ImVec2& display) {
    ImGui::SetNextWindowPos(ImVec2(display.x / 2, display.y / 2), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowBgAlpha(0.8f);
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                       ImGuiWindowFlags_AlwaysAutoResize |
                                       ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("Aide", nullptr, flags)) {
        const input::Bindings& keys = menu.settings->keys;
        if (ImGui::BeginTable("touches", 3, ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("Action");
            ImGui::TableSetupColumn("Clavier");
            ImGui::TableSetupColumn("Manette");
            ImGui::TableHeadersRow();
            for (const Action action : kHelp) {
                const input::Binding& binding = keys[static_cast<int>(action)];
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(input::actionLabel(action));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(keyNames(binding).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(buttonName(binding.button));
            }
            ImGui::EndTable();
        }
        ImGui::TextUnformatted("Échap ou Start : menu (options, touches, quitter)");
    }
    ImGui::End();
}

void drawKeys() {
    Settings& settings = *menu.settings;
    if (ImGui::Button("Rétablir les touches d'origine")) {
        settings.keys = input::defaultBindings();
        applySettings(settings);
    }
    if (!ImGui::BeginTable("touches", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        return;
    }
    ImGui::TableSetupColumn("Action");
    ImGui::TableSetupColumn("Clavier");
    ImGui::TableSetupColumn("Manette");
    ImGui::TableHeadersRow();
    for (int i = 0; i < input::kActionCount; ++i) {
        ImGui::PushID(i);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(input::actionLabel(static_cast<Action>(i)));
        for (const bool button : {false, true}) {
            ImGui::TableNextColumn();
            const bool waiting = menu.capturing == i && menu.capturingButton == button;
            const std::string label =
                waiting ? (button ? "Un bouton..." : "Une touche...")
                        : (button ? std::string(buttonName(settings.keys[i].button))
                                  : keyNames(settings.keys[i]));
            ImGui::PushID(button ? 1 : 0);
            if (ImGui::Button(label.c_str(), ImVec2(ImGui::GetFontSize() * 9, 0))) {
                menu.capturing = i;
                menu.capturingButton = button;
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void drawLevel(const std::string& label, const std::string& level) {
    const bool current = pakKey(static_cast<const char*>(LevelName)) == pakKey(level);
    if (ImGui::RadioButton(label.c_str(), current) && !current) {
        menu.level = level;
        setMenuOpen(false);
    }
}

void drawMenu(const ImVec2& display) {
    Settings& settings = *menu.settings;
    ImGui::SetNextWindowPos(ImVec2(display.x / 2, display.y / 2), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(std::min(display.x * 0.9f, ImGui::GetFontSize() * 36), display.y * 0.9f));
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                       ImGuiWindowFlags_NoCollapse;
    if (menu.justOpened) {
        ImGui::SetNextWindowFocus();
    }
    if (ImGui::Begin("ZeGame", nullptr, flags)) {
        if (menu.justOpened) {
            ImGui::SetKeyboardFocusHere(); // for the arrows and the gamepad
            menu.justOpened = false;
        }
        ImGui::SetScrollY(ImGui::GetScrollY() + std::exchange(menu.scroll, 0.0f));
        if (ImGui::Button("Reprendre")) {
            setMenuOpen(false);
        }
        ImGui::SameLine();
        if (ImGui::Button("Quitter le jeu")) {
            menu.quit = true;
        }
        if (menu.hasEditor) {
            ImGui::SameLine();
            if (ImGui::Button("Éditeur de cartes")) {
                SDL_Process* editor = startProgram(Program::Editor, {});
                if (editor == nullptr) {
                    SDL_Log("ZeGame: no map editor: %s", SDL_GetError());
                }
                SDL_DestroyProcess(editor); // it lives on its own
            }
        }

        ImGui::SeparatorText("Carte");
        for (const char* level : kLevels) {
            std::string label = level;
            label.resize(label.rfind('.'));
            drawLevel(label, level);
            ImGui::SameLine();
        }
        ImGui::TextDisabled("(la partie recommence)");
        if (!menu.levels.empty()) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Vos cartes :");
            for (const LevelFile& level : menu.levels) {
                const ImGuiStyle& style = ImGui::GetStyle();
                const float width = ImGui::GetFrameHeight() + style.ItemInnerSpacing.x +
                                    ImGui::CalcTextSize(level.name.c_str()).x;
                ImGui::SameLine();
                if (ImGui::GetContentRegionAvail().x < width) {
                    ImGui::NewLine();
                }
                drawLevel(level.name, level.name + ".niv");
            }
        }

        const Settings before = settings;
        ImGui::SeparatorText("Affichage");
        if (ImGui::RadioButton("Large (16:9)", !settings.classic)) {
            settings.classic = false;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("4:3, comme en 1999", settings.classic)) {
            settings.classic = true;
        }
        if (ImGui::RadioButton("480 lignes", settings.frameHeight == 480)) {
            settings.frameHeight = 480;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("540 lignes", settings.frameHeight == 540)) {
            settings.frameHeight = 540;
        }
        if (!menu.touch) { // the page of the browser does it, with the touch controls
            ImGui::Checkbox("Plein écran", &settings.fullscreen);
        }
        ImGui::SliderInt("Luminosité", &settings.brightness, 50, 150, "%d %%");
        ImGui::SeparatorText("Son");
        ImGui::SliderInt("Musique", &settings.music, 0, 100, "%d %%");
        ImGui::SliderInt("Bruitages", &settings.effects, 0, 100, "%d %%");
        if (!(settings == before)) {
            applySettings(settings);
        }

        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Touches et boutons")) {
            drawKeys();
        }
    }
    ImGui::End();
}

} // namespace

bool init(Settings& settings) {
    shutdown();
    if (video::window() == nullptr) {
        return false;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // the windows have no position to remember
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad |
                      ImGuiConfigFlags_NoMouseCursorChange;
    io.Fonts->AddFontDefaultVector();
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontSizeBase = 16.0f;
    if (!ImGui_ImplSDL3_InitForSDLRenderer(video::window(), video::renderer()) ||
        !ImGui_ImplSDLRenderer3_Init(video::renderer())) {
        ImGui::DestroyContext();
        return false;
    }
    menu.settings = &settings;
    return true;
}

void shutdown() {
    if (menu.settings == nullptr) {
        return;
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    menu = {};
    finger = {};
}

bool menuOpen() {
    return menu.open;
}

void setMenuOpen(bool open) {
    if (menu.settings == nullptr || menu.open == open) {
        return;
    }
    menu.open = open;
    menu.touch = menu.touch || touch::enabled();
    menu.justOpened = open;
    if (open) {
        menu.hasEditor = !findProgram(Program::Editor).empty();
        menu.levels = levelsIn(playerLevelsFolder());
        // The game would open its own map of that name.
        std::erase_if(menu.levels,
                      [](const LevelFile& file) { return isGameMap(file.name + ".niv"); });
    }
    menu.capturing = -1;
    menu.scroll = 0;
    finger = {};
    touch::releaseAll();
    input::releaseAll();
#ifdef __EMSCRIPTEN__
    // The page hides its touch controls behind the menu.
    EM_ASM({ if (Module["onMenu"]) Module["onMenu"](!!$0); }, open);
#endif
    if (open || !video::isFullscreen()) {
        SDL_ShowCursor();
    } else {
        SDL_HideCursor();
    }
}

void openTouchMenu() {
    menu.touch = true;
    setMenuOpen(true);
}

bool quitRequested() {
    return menu.quit;
}

std::string takeLevelRequest() {
    return std::exchange(menu.level, {});
}

bool handleEvent(const SDL_Event& event) {
    if (menu.settings == nullptr) {
        return false;
    }
    const bool keyDown = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat;
    const bool buttonDown = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    const bool escape = keyDown && (event.key.scancode == SDL_SCANCODE_ESCAPE ||
                                    event.key.scancode == SDL_SCANCODE_AC_BACK); // Android
    const bool start = buttonDown && event.gbutton.button == SDL_GAMEPAD_BUTTON_START;

    if (menu.capturing >= 0 && (keyDown || buttonDown)) {
        if (!escape && !start) {
            if (keyDown && !menu.capturingButton) {
                bindKey(menu.capturing, event.key.scancode);
            } else if (buttonDown && menu.capturingButton) {
                bindButton(menu.capturing, static_cast<SDL_GamepadButton>(event.gbutton.button));
            } else {
                return true; // the other device: keep waiting
            }
        }
        menu.capturing = -1;
        return true;
    }
    if (escape || start) {
        setMenuOpen(!menu.open);
        return true;
    }
    if (menu.open && filterFinger(event)) {
        return true;
    }
    ImGui_ImplSDL3_ProcessEvent(&event);
    if (!menu.open) {
        return false;
    }
    // Gamepads come and go even while the menu is shown.
    return event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP ||
           event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
           event.type == SDL_EVENT_GAMEPAD_BUTTON_UP ||
           event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
}

void render(int frameWidth, int frameHeight) {
    if (menu.settings == nullptr) {
        return;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    const ImVec2 display = ImGui::GetIO().DisplaySize; // in points
    ImGui::GetStyle().FontScaleMain = std::max({1.0f, display.y / 720.0f, touchScale()});
    styleMenu();
    ImGui::NewFrame();

    int width = 0;
    int height = 0;
    SDL_GetRenderOutputSize(video::renderer(), &width, &height); // in pixels
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    SDL_FRect picture = video::presentationRect(width, height, {frameWidth, frameHeight});
    picture = {picture.x / density.x, picture.y / density.y, picture.w / density.x,
               picture.h / density.y};
    if (frameHeight > 0) {
        const float scale = picture.h / static_cast<float>(frameHeight);
        const bool playing = Hero != nullptr && GameHistory != nullptr;
        const bool dead = playing && Hero->peEtat == MORT1;
        if (playing) {
            drawLife(picture, scale);
        }
        touch::draw(dead);
        if (!tellPage(dead) && dead && !touch::enabled()) {
            drawDeath(picture, scale);
        }
        drawTexts(picture, scale);
    }
    if (menu.open) {
        drawMenu(display);
    } else if (FONCTION_HELP) {
        drawHelp(display);
    }

    ImGui::Render();
    SDL_SetRenderScale(video::renderer(), density.x, density.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), video::renderer());
    SDL_SetRenderScale(video::renderer(), 1.0f, 1.0f);
}

} // namespace zg::overlay
