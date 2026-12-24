// SPDX-License-Identifier: GPL-3.0-or-later
//
// The texts that the engine writes on the screen (frame rate, debug panel). GDI drew them into
// the surface: here they are kept and drawn over the picture by Overlay.cpp.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace zg::text {

struct Item {
    int x = 0; // in pixels of the game's picture
    int y = 0;
    uint32_t color = 0; // a Windows COLORREF: 0x00BBGGRR
    std::string utf8;
};

void add(Item item);
// The frame is complete: its texts replace those of the previous one.
void endFrame();
const std::vector<Item>& shown();
void clear();

} // namespace zg::text
