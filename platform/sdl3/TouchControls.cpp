// SPDX-License-Identifier: GPL-3.0-or-later
#include "TouchControls.h"

#include "Input.h"
#include "Overlay.h"
#include "Video.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <optional>

namespace zg::touch {
namespace {

// Sizes in points, as in web/style.css.
constexpr float kStickRadius = 60;
constexpr float kButtonRadius = 34;

struct Button {
    // From the edges of the safe area to the centre. The menu is at the top (negative bottom), and
    // the last button in the middle, only while the hero is dead (right is 0).
    const char* action; // null: the menu
    const char* label;
    float right;
    float bottom;
    std::optional<SDL_FingerID> finger{};
};
std::array<Button, 6> buttons = {{{"Jump", "Sauter", 54, 48},
                                  {"Use", "Utiliser", 134, 48},
                                  {"Hit", "Frapper", 54, 128},
                                  {"ChangeWeapon", "Arme", 134, 128},
                                  {nullptr, "Menu", 54, -48},
                                  {"Die", "Revivre", 0, 100}}};
bool active = false;
bool heroDead = false;
std::optional<SDL_FingerID> stickFinger;
ImVec2 stickCenter;
ImVec2 stickKnob;

struct Layout {
    float scale;    // see touch::scale()
    SDL_FRect safe; // without the notch
    float width;
    float height;
};

Layout layout() {
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(video::window(), &width, &height);
    SDL_Rect safe{0, 0, width, height};
    SDL_GetWindowSafeArea(video::window(), &safe);
    SDL_FRect area;
    SDL_RectToFRect(&safe, &area);
    return {scale(), area, static_cast<float>(width), static_cast<float>(height)};
}

ImVec2 centerOf(const Button& button, const Layout& at) {
    const float x = button.right == 0 ? at.width / 2
                                      : at.safe.x + at.safe.w - button.right * at.scale;
    const float y = button.bottom < 0 ? at.safe.y - button.bottom * at.scale
                                      : at.safe.y + at.safe.h - button.bottom * at.scale;
    return {x, y};
}

bool shown(const Button& button) {
    return button.right != 0 || heroDead;
}

void moveStick(float x, float y, float scale) {
    x = (x - stickCenter.x) / (kStickRadius * scale);
    y = (y - stickCenter.y) / (kStickRadius * scale);
    const float length = std::max(1.0f, std::hypot(x, y));
    stickKnob = {x / length, y / length};
    input::setTouchStick(static_cast<int>(stickKnob.x * 1000), static_cast<int>(stickKnob.y * 1000));
}

} // namespace

void setEnabled(bool enabled) {
    active = enabled;
}

bool enabled() {
    return active;
}

float scale() {
    const float density = SDL_GetWindowPixelDensity(video::window());
    const float scale = SDL_GetWindowDisplayScale(video::window());
    return density > 0 && scale > 0 ? scale / density : 1;
}

void releaseAll() {
    stickFinger.reset();
    for (Button& button : buttons) {
        button.finger.reset();
    }
}

bool handleEvent(const SDL_Event& event) {
    if (!active || overlay::menuOpen() || event.type < SDL_EVENT_FINGER_DOWN ||
        event.type > SDL_EVENT_FINGER_CANCELED) {
        return false;
    }
    const Layout at = layout();
    const float x = event.tfinger.x * at.width;
    const float y = event.tfinger.y * at.height;
    const SDL_FingerID finger = event.tfinger.fingerID;
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        for (Button& button : buttons) {
            const ImVec2 center = centerOf(button, at);
            if (shown(button) && !button.finger &&
                std::hypot(x - center.x, y - center.y) < (kButtonRadius + 5) * at.scale) {
                button.finger = finger;
                if (button.action != nullptr) {
                    input::setTouchAction(button.action, true);
                }
                return true;
            }
        }
        if (!stickFinger && x < at.width * 0.45f && y > at.height * 0.2f) {
            stickFinger = finger;
            stickCenter = {x, y}; // the stick comes under the thumb
            moveStick(x, y, at.scale);
            return true;
        }
        return false;
    }
    if (stickFinger == finger) {
        if (event.type == SDL_EVENT_FINGER_MOTION) {
            moveStick(x, y, at.scale);
        } else {
            stickFinger.reset();
            input::setTouchStick(0, 0);
        }
        return true;
    }
    for (Button& button : buttons) {
        if (button.finger == finger) {
            if (event.type != SDL_EVENT_FINGER_MOTION) {
                button.finger.reset();
                if (button.action != nullptr) {
                    input::setTouchAction(button.action, false);
                } else if (event.type == SDL_EVENT_FINGER_UP) {
                    overlay::openTouchMenu();
                }
            }
            return true;
        }
    }
    return false;
}

void draw(bool dead) {
    heroDead = dead;
    if (!active || overlay::menuOpen()) {
        return;
    }
    const Layout at = layout();
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const ImU32 line = IM_COL32(255, 255, 255, 128);
    const auto disc = [&](ImVec2 center, float radius, ImU32 fill) {
        list->AddCircleFilled(center, radius * at.scale, fill);
        list->AddCircle(center, radius * at.scale, line, 0, 2 * at.scale);
    };
    const ImVec2 stick = stickFinger ? stickCenter
                                     : ImVec2(at.safe.x + 86 * at.scale,
                                              at.safe.y + at.safe.h - 80 * at.scale);
    const ImVec2 knob = stickFinger ? stickKnob : ImVec2(0, 0);
    disc(stick, kStickRadius, IM_COL32(0, 0, 0, 64));
    disc({stick.x + knob.x * kStickRadius * 0.7f * at.scale,
          stick.y + knob.y * kStickRadius * 0.7f * at.scale},
         26, IM_COL32(255, 255, 255, 90));
    for (const Button& button : buttons) {
        if (!shown(button)) {
            continue;
        }
        const ImVec2 center = centerOf(button, at);
        disc(center, kButtonRadius,
             button.finger ? IM_COL32(194, 42, 28, 200) : IM_COL32(0, 0, 0, 115));
        const float size = 15 * at.scale;
        const ImVec2 text = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, button.label);
        list->AddText(nullptr, size, {center.x - text.x / 2, center.y - text.y / 2},
                      IM_COL32_WHITE, button.label);
    }
}

} // namespace zg::touch
