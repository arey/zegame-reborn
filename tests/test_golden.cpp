// SPDX-License-Identifier: GPL-3.0-or-later
//
// Reference pictures of the three levels, with no tolerance. Only a fingerprint of each picture
// is kept here, as the graphics of the game are not in this repository. When a change of the
// picture is wanted, look at golden_*.bmp in the folder of the tests, then copy the new values.
#include "game_session.h"

#include <cstdint>
#include <cstdio>
#include <string>

using zg::test::Session;

namespace {

struct Reference {
    const char* level;
    const char* name;
    bool night;
    std::uint64_t fingerprint;
};

constexpr Reference kReferences[] = {
    {"New.niv", "new", false, 0x7b929457bf76116e},
    {"Milia.niv", "milia", false, 0x0f331f2522bd281d},
    {"big.niv", "big", false, 0x27af1aade2176b42},
    {"big.niv", "big_night", true, 0x757b3fd8005b2c69},
};

// FNV-1a over the pixels of the game picture, which is also saved to be looked at.
std::uint64_t fingerprint(const char* name) {
    const zg::SoftwareSurface& back = *zg::surfaceOf(DS->pDDSBack);
    std::uint64_t hash = 0xcbf29ce484222325;
    for (int y = 0; y < back.height(); ++y) {
        for (int x = 0; x < back.width(); ++x) {
            hash = (hash ^ (back.row(y)[x] & 0x00FFFFFF)) * 0x100000001b3;
        }
    }
    std::filesystem::create_directories(ZG_RENDER_DIR);
    const auto path = std::filesystem::path(ZG_RENDER_DIR) / ("golden_" + std::string(name) + ".bmp");
    SDL_Surface* picture = SDL_CreateSurfaceFrom(
        back.width(), back.height(), SDL_PIXELFORMAT_XRGB8888,
        const_cast<std::uint32_t*>(back.row(0)), back.width() * 4);
    CHECK(SDL_SaveBMP(picture, path.string().c_str()));
    SDL_DestroySurface(picture);
    return hash;
}

} // namespace

TEST_CASE("The three levels still look the same", "[golden][assets]") {
    ZG_NEED_GAME_DATA();
    for (const Reference& reference : kReferences) {
        CAPTURE(reference.name);
        // rand() differs from a system to another. Without the two ogres, and with a seed for which
        // nothing moves by chance in these five frames (with 1, the hero fidgets on Linux).
        Session session(reference.level, 2, false);
        if (reference.night) {
            PERIODE_MODE = PERIODE_JOUR_NUIT;
            D3D_SE->SetState(TD3DSpecialEffect::HOUR_NIGHT);
        }
        session.run(5);
        const std::uint64_t drawn = fingerprint(reference.name);
        CAPTURE(drawn);
        CHECK(drawn == reference.fingerprint);
    }
}
