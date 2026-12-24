// SPDX-License-Identifier: GPL-3.0-or-later
//
// Checks that the compiled engine and its platform layer work together.
#include "D3DLib.h"
#include "DDlib.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Colours convert to 5:6:5") {
    TDirectScreen screen(nullptr);
    CHECK(screen.RGB24to16(0xFFFFFF) == 0xFFFF);
    CHECK(screen.RGB24to16(0xFF0000) == 0xF800);
    CHECK(screen.RGB24to16(0x00FF00) == 0x07E0);
    CHECK(screen.RGB24to16(0x0000FF) == 0x001F);
}

TEST_CASE("Gamma ramp saturates") {
    TDirectScreen screen(nullptr);
    double red = 1.0, green = 2.0, blue = 0.5;
    screen.SetGammaRamp(red, green, blue);
    CHECK(screen.lpGammaRamp.red[255] == 255 * 256);
    CHECK(screen.lpGammaRamp.green[255] == 65535);
    CHECK(screen.lpGammaRamp.blue[128] == 64 * 256);
}

TEST_CASE("Sprite zones are disabled until filled") {
    ZoneRect zone;
    CHECK_FALSE(zone.Enabled);
    zone.remplitRect(1, 2, 3, 4);
    CHECK(zone.Enabled);
    CHECK(zone.x2 == 3);
}
