// SPDX-License-Identifier: GPL-3.0-or-later
//
// The checklist of the port: what the player can do, as the original help lists it.
#include "game_session.h"

#include "Animall.h"
#include "MapZone.h"
#include "WorldSimulation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

using zg::test::key;
using zg::test::Session;

namespace {

void backToStart(Session& session) {
    zg::test::toOpenGround();
    session.run(40); // stop and stand
}

// Holds a key and notes the states the hero goes through.
std::set<int> statesWhile(Session& session, SDL_Scancode scancode, int held, int after = 20) {
    std::set<int> states;
    key(scancode, true);
    for (int i = 0; i < held + after; ++i) {
        if (i == held) {
            key(scancode, false);
        }
        session.run(1);
        states.insert(Hero->peEtat);
    }
    return states;
}

double distanceWalked(Session& session, SDL_Scancode modifier) {
    backToStart(session);
    const double x = Hero->peX;
    const double y = Hero->peY;
    if (modifier != SDL_SCANCODE_UNKNOWN) {
        key(modifier, true);
    }
    session.press(SDL_SCANCODE_DOWN, 30);
    if (modifier != SDL_SCANCODE_UNKNOWN) {
        key(modifier, false);
    }
    return std::hypot(Hero->peX - x, Hero->peY - y);
}

// How many pixels of the hero show on the picture.
int visiblePixels(Session& session) {
    const auto picture = [&session] {
        session.run(1);
        const zg::SoftwareSurface& back = *zg::surfaceOf(DS->pDDSBack);
        std::vector<std::uint32_t> pixels;
        for (int y = back.height() / 2 - 100; y < back.height() / 2 + 50; ++y) {
            for (int x = back.width() / 2 - 40; x < back.width() / 2 + 40; ++x) {
                pixels.push_back(back.row(y)[x] & 0x00FFFFFF);
            }
        }
        return pixels;
    };
    const auto with = picture();
    Hero->SetVisible(false);
    const auto without = picture();
    Hero->SetVisible(true);
    int count = 0;
    for (std::size_t i = 0; i < with.size(); ++i) {
        count += with[i] != without[i];
    }
    return count;
}

} // namespace

TEST_CASE("The hero moves in the eight directions, walking or running", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);

    // The arrows, two at a time for the diagonals. The numeric pad only turns the hero, as in the
    // original: the line that made them walk is commented out in PersoLib.cpp.
    struct Move {
        SDL_Scancode first, second;
        int direction, x, y; // signs of the move on the screen
    };
    constexpr SDL_Scancode kNone = SDL_SCANCODE_UNKNOWN;
    constexpr SDL_Scancode kUp = SDL_SCANCODE_UP;
    constexpr SDL_Scancode kDown = SDL_SCANCODE_DOWN;
    constexpr SDL_Scancode kLeft = SDL_SCANCODE_LEFT;
    constexpr SDL_Scancode kRight = SDL_SCANCODE_RIGHT;
    // Turning by 45 degrees at each step.
    for (const Move& move : {Move{kDown, kNone, or_S, 0, 1}, {kDown, kLeft, or_SO, -1, 1},
                             {kLeft, kNone, or_O, -1, 0}, {kUp, kLeft, or_NO, -1, -1},
                             {kUp, kNone, or_N, 0, -1}, {kUp, kRight, or_NE, 1, -1},
                             {kRight, kNone, or_E, 1, 0}, {kDown, kRight, or_SE, 1, 1}}) {
        CAPTURE(move.direction);
        backToStart(session);
        const int x = Hero->peX;
        const int y = Hero->peY;
        key(move.first, true);
        if (move.second != kNone) {
            key(move.second, true);
        }
        session.run(40);
        const int dx = Hero->peX - x;
        const int dy = Hero->peY - y;
        CHECK(Hero->peDirection == move.direction);
        CHECK((dx > 8) - (dx < -8) == move.x);
        CHECK((dy > 8) - (dy < -8) == move.y);
        key(move.first, false);
        if (move.second != kNone) {
            key(move.second, false);
        }
    }

    const double slowly = distanceWalked(session, SDL_SCANCODE_LALT);
    const double walking = distanceWalked(session, SDL_SCANCODE_UNKNOWN);
    const double running = distanceWalked(session, SDL_SCANCODE_LSHIFT);
    CHECK(slowly < walking);
    CHECK(running > walking * 1.3);
}

TEST_CASE("The hero jumps, hits, uses, dies and comes back", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    backToStart(session);

    CHECK(statesWhile(session, SDL_SCANCODE_Z, 5).count(SAUTE1) == 1);

    for (const auto& [weaponKey, blow] : {std::pair{SDL_SCANCODE_1, DONNECOUP1},
                                          {SDL_SCANCODE_2, COUPEPEE1},
                                          {SDL_SCANCODE_3, TIRER1}}) {
        CAPTURE(blow);
        session.press(weaponKey, 3, 5);
        CHECK(statesWhile(session, SDL_SCANCODE_LCTRL, 15).count(blow) == 1);
    }

    session.press(SDL_SCANCODE_K, 2, 60);
    CHECK(Hero->peEtat == MORT1);
    CHECK(statesWhile(session, SDL_SCANCODE_K, 2, 80).count(RESSUSCITE1) == 1);
    CHECK(Hero->peEtat != MORT1);
}

// Hero.ina has no way from coming back to life to a collision: the hero raised against a wall
// trembled without end, and could not turn away.
TEST_CASE("The hero comes back to life against the scenery without trembling", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    Hero->SetPosition(25.5 * WorldModel.SQR_LENGTH, 82.5 * WorldModel.SQR_LENGTH);
    session.run(10);
    session.press(SDL_SCANCODE_UP, 40, 10); // against the robot
    session.press(SDL_SCANCODE_K, 3, 100);
    REQUIRE(Hero->peEtat == MORT1);
    session.press(SDL_SCANCODE_K, 3, 5);
    CHECK(Hero->isAlive());
    CHECK(Hero->peEtat == ARRET1);
    session.press(SDL_SCANCODE_DOWN, 10);
    CHECK(Hero->peDirection == or_S);
}

// Each jump added half of the speed: the hero ended out of the map, and the game crashed.
TEST_CASE("Jumping again and again does not speed the hero up without end", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    zg::test::toOpenGround();
    double fastest = 0;
    key(SDL_SCANCODE_LSHIFT, true);
    for (int i = 0; i < 1500; ++i) {
        // Back and forth, so as not to stop against something.
        key(SDL_SCANCODE_DOWN, i % 60 < 30);
        key(SDL_SCANCODE_UP, i % 60 >= 30);
        key(SDL_SCANCODE_Z, i % 7 != 0);
        session.run(1);
        fastest = std::max(fastest, Hero->peSpeed);
    }
    CHECK(fastest > WorldModel.PAS_HOMME_COURSE);
    CHECK(fastest <= WorldModel.PAS_HOMME_COURSE * 1.5);
}

// Hero.ina has no way out of a jump for these keys: the hero jumped on the spot without end.
TEST_CASE("A key pressed during a jump does not make it last", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    struct Press {
        SDL_Scancode weapon, key;
    };
    for (const auto& press : {Press{SDL_SCANCODE_1, SDL_SCANCODE_DOWN},
                              {SDL_SCANCODE_1, SDL_SCANCODE_RIGHT},
                              {SDL_SCANCODE_1, SDL_SCANCODE_UP},
                              {SDL_SCANCODE_1, SDL_SCANCODE_LEFT},
                              {SDL_SCANCODE_1, SDL_SCANCODE_SPACE},
                              {SDL_SCANCODE_1, SDL_SCANCODE_LCTRL},
                              {SDL_SCANCODE_2, SDL_SCANCODE_LCTRL},
                              {SDL_SCANCODE_3, SDL_SCANCODE_LCTRL}}) {
        // Two lengths: a quarter turn only failed every other frame.
        for (const int held : {2, 3}) {
            CAPTURE(press.weapon, press.key, held);
            session.press(press.weapon, 3, 5);
            session.press(SDL_SCANCODE_DOWN, 20); // face the bottom of the screen
            backToStart(session);
            REQUIRE(Hero->peDirection == or_S);
            session.press(SDL_SCANCODE_Z, 3);
            REQUIRE(Hero->peEtat == SAUTE1);
            session.press(press.key, held, 15); // a jump lasts 14 frames
            CHECK(Hero->peEtat != SAUTE1);
        }
    }
}

TEST_CASE("The scripts of the level create characters and set them to work", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1); // as the game starts, with its two ogres
    std::set<int> states;
    for (int i = 0; i < 1500; ++i) {
        session.run(1);
        for (int n = 1; n < LGP.getCharacterCount(); ++n) {
            states.insert(LGP.getPersoAtIndex(n)->peEtat);
        }
    }
    CHECK(LGP.getCharacterCount() > 3); // the hero, the ogres and those of NewLevelScenario.zfs
    CHECK(states.count(COUPHACHE1) == 1); // a dwarf cuts wood
}

// In v1.75 nothing triggers the script that sends the ogres for a walk.
TEST_CASE("The two ogres wander and stay on the map", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : {"New.niv", "Milia.niv", "big.niv"}) {
        CAPTURE(level);
        Session session(level, 1);
        TMap& walls = *MapNiveau->PrincEtage->LayerDecors;
        for (const int index : {1, 2}) { // the hero comes first
            CAPTURE(index);
            Personnage* ogre = LGP.getPersoAtIndex(index);
            REQUIRE(ogre->ModelePersoType == OGRE1);
            std::set<std::pair<int, int>> tiles;
            int outside = 0;
            int insideWalls = 0;
            for (int i = 0; i < 4000; ++i) { // two minutes
                session.run(1);
                if (ogre->PersoNivU < 0 || ogre->PersoNivV < 0 || ogre->peU >= walls.MapWidth ||
                    ogre->peV >= walls.MapHeight) {
                    ++outside;
                    continue;
                }
                tiles.emplace(ogre->peU, ogre->peV);
                insideWalls += walls.Carte[ogre->peU][ogre->peV].isAccessible() ? 0 : 1;
            }
            CHECK(tiles.size() > 20);
            CHECK(outside == 0);
            CHECK(insideWalls == 0);
        }
    }
}

TEST_CASE("An ogre killed while walking or turning dies on the spot", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const bool turning : {false, true}) {
        CAPTURE(turning);
        Session session("New.niv", 1);
        Personnage* ogre = LGP.getPersoAtIndex(1);
        const auto ready = [&] {
            return turning ? ogre->peFutDirection != ogre->peDirection : ogre->peEtat == MARCHE1;
        };
        for (int i = 0; i < 4000 && !ready(); ++i) {
            session.run(1);
        }
        REQUIRE(ready());
        while (ogre->isAlive()) {
            ogre->hitBy(Hero);
        }
        LGP.Update(); // as in the game, where the hero hits before the others move
        session.run(100);
        CHECK(ogre->peEtat == MORT1);
        const double x = ogre->PersoNivX;
        const double y = ogre->PersoNivY;
        session.run(200);
        CHECK(ogre->peEtat == MORT1);
        CHECK(std::hypot(ogre->PersoNivX - x, ogre->PersoNivY - y) < 0.01);
    }
}

// Since v1.70, a shot only made noise.
TEST_CASE("Every weapon hits the ogre in front of the hero, the gun too", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const auto weaponKey : {SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3}) {
        CAPTURE(weaponKey);
        bool hit = false;
        // Another seed when the ogre has set off for a walk: it would leave before the blow.
        for (unsigned seed = 1; seed <= 30 && !hit; ++seed) {
            Session session("New.niv", seed);
            session.press(weaponKey, 3, 5);
            backToStart(session);
            session.press(SDL_SCANCODE_DOWN, 10, 20); // the hero now faces the bottom of the screen
            REQUIRE(Hero->peDirection == or_S);
            Personnage* ogre = LGP.getPersoAtIndex(1);
            if (ogre->peEtat != ARRET1 || ogre->peFutEtat != ARRET1) {
                continue;
            }
            // South of the screen is a diagonal of the map.
            ogre->SetPosition(Hero->PersoNivX + 0.7, Hero->PersoNivY + 0.7);
            key(SDL_SCANCODE_LCTRL, true);
            for (int i = 0; i < 15; ++i) {
                session.run(1);
                hit = hit || ogre->peEtat == PRENDCOUP1;
            }
        }
        CHECK(hit);
    }
}

// Walking into an ogre stops the hero dead: with the key held, no attack started from there.
TEST_CASE("The hero attacks the ogre they have just walked into", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const auto& [weaponKey, attack] : {std::pair{SDL_SCANCODE_1, DONNECOUP1},
                                            {SDL_SCANCODE_2, COUPEPEE1},
                                            {SDL_SCANCODE_3, TIRER1}}) {
        CAPTURE(weaponKey);
        Session session("New.niv", 1);
        session.press(weaponKey, 3, 5);
        backToStart(session);
        Personnage* ogre = LGP.getPersoAtIndex(1);
        key(SDL_SCANCODE_DOWN, true);
        for (int i = 0; i < 60 && Hero->peEtat != STOPNET1; ++i) {
            // Always just in front, a diagonal of the map, whether the ogre walks or not.
            ogre->SetPosition(Hero->PersoNivX + 0.7, Hero->PersoNivY + 0.7);
            session.run(1);
        }
        REQUIRE(Hero->peEtat == STOPNET1);
        key(SDL_SCANCODE_LCTRL, true);
        session.run(5);
        CHECK(Hero->peEtat == attack);
    }
}

TEST_CASE("An ogre walking into the hero does not stop a blow", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    session.press(SDL_SCANCODE_3, 3, 5);
    backToStart(session);
    Personnage* ogre = LGP.getPersoAtIndex(1);
    key(SDL_SCANCODE_LCTRL, true);
    session.run(2);
    REQUIRE(Hero->peEtat == TIRER1);
    for (int i = 0; i < 40; ++i) {
        ogre->SetPosition(Hero->PersoNivX + 0.7, Hero->PersoNivY + 0.7);
        ogre->peSpeed = 1;
        session.run(1);
        REQUIRE(Hero->peEtat == TIRER1);
        REQUIRE(Hero->peFutEtat == TIRER1);
    }
}

TEST_CASE("A dead ogre neither bars the way nor shields the others", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    backToStart(session);
    session.press(SDL_SCANCODE_DOWN, 10, 40);
    REQUIRE(Hero->peDirection == or_S);
    Personnage* dead = LGP.getPersoAtIndex(1);
    Personnage* alive = LGP.getPersoAtIndex(2);
    while (dead->isAlive()) {
        dead->hitBy(Hero);
    }
    session.run(60);
    REQUIRE(dead->peEtat == MORT1);

    // South of the screen is a diagonal of the map.
    const double x = Hero->PersoNivX;
    dead->SetPosition(x + 0.7, Hero->PersoNivY + 0.7);
    alive->SetPosition(x + 0.8, Hero->PersoNivY + 0.8);
    CHECK(Hero->GetPersoTouche() == alive);

    alive->SetPosition(x + 20, Hero->PersoNivY + 20);
    session.press(SDL_SCANCODE_DOWN, 40);
    CHECK(dead->peEtat == MORT1); // still there
    CHECK(Hero->PersoNivX > x + 1.4);
}

// The fence was sorted as a whole on its lowest tile, and hid the hero standing before its high
// end.
TEST_CASE("A fence hides the hero behind it, not the one in front", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("big.niv", 1, false);
    const auto walkFrom = [&session](double u, double v, SDL_Scancode direction) {
        double x = 0;
        double y = 0;
        ConvNivUV2XY(u, v, x, y);
        Hero->SetPosition(x, y);
        session.run(40);
        session.press(direction, 40, 2); // up to the fence, which stops the hero
        return visiblePixels(session);
    };
    // This fence lies on the tiles 93 to 97 of the row 22.
    REQUIRE_FALSE(MapNiveau->PrincEtage->LayerDecors->Carte[95][22].isAccessible());
    const int behind = walkFrom(94.5, 20.6, SDL_SCANCODE_DOWN);
    CHECK(Hero->PersoNivV < 22);
    const int inFront = walkFrom(95.5, 24.8, SDL_SCANCODE_UP);
    CHECK(Hero->PersoNivV > 23);
    CHECK(Hero->PersoNivV < 24);

    backToStart(session);
    session.press(SDL_SCANCODE_UP, 10, 40);
    const int inTheOpen = visiblePixels(session);
    CAPTURE(behind, inFront, inTheOpen);
    CHECK(inFront > inTheOpen * 0.95);
    CHECK(behind < inTheOpen * 0.95);
}

// As the fence: the hero who went round the stone seemed to go through it.
TEST_CASE("A standing stone does not hide the hero in front of its high end", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    const auto visibleAt = [&session](double u, double v) {
        double x = 0;
        double y = 0;
        ConvNivUV2XY(u, v, x, y);
        Hero->SetPosition(x, y);
        session.run(2);
        return visiblePixels(session);
    };
    // This stone lies on the tiles 63 to 65 of the row 62.
    REQUIRE_FALSE(MapNiveau->PrincEtage->LayerDecors->Carte[63][62].isAccessible());
    const int inFront = visibleAt(63.0, 63.3);
    const int behind = visibleAt(63.5, 61.2);
    const int inTheOpen = visibleAt(61.5, 63.3);
    CAPTURE(behind, inFront, inTheOpen);
    CHECK(inFront > inTheOpen * 0.95);
    CHECK(behind < inTheOpen * 0.5);
}

TEST_CASE("The demo hero walks on their own", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false, true);
    const int x = Hero->peX;
    const int y = Hero->peY;
    session.run(1500);
    CHECK(std::hypot(Hero->peX - x, Hero->peY - y) > 8);
}

TEST_CASE("The keys of the display change what is drawn", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    const auto tap = [&session](SDL_Scancode scancode) { session.press(scancode, 2, 2); };

    tap(SDL_SCANCODE_F8);
    CHECK(PERIODE_MODE == PERIODE_JOUR_NUIT);
    tap(SDL_SCANCODE_F8);
    CHECK(PERIODE_MODE == PERIODE_JOUR);
    tap(SDL_SCANCODE_F4);
    CHECK(AFFICH_MODE == LAYER_SOL);
    tap(SDL_SCANCODE_F4);
    tap(SDL_SCANCODE_F4);
    CHECK(AFFICH_MODE == LAYER_ALL);
    tap(SDL_SCANCODE_F1);
    CHECK(FONCTION_HELP);
    tap(SDL_SCANCODE_F2);
    CHECK(FRAME_RATE);
    tap(SDL_SCANCODE_KP_PLUS);
    CHECK(REFRESH_FPS == 34);
    tap(SDL_SCANCODE_KP_MINUS);
    CHECK(REFRESH_FPS == 33);
    tap(SDL_SCANCODE_PAUSE);
    CHECK(bGamePause);
    tap(SDL_SCANCODE_PAUSE);
    CHECK_FALSE(bGamePause);
}

// Hero.ina lacks some ways out of the idle fidget (STAND1) and all of them out of PRENDCOUP1:
// the original hero stayed frozen.
TEST_CASE("The hero is never stuck after standing still", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    // Before the first arrow: nothing, Use, Jump, and the arrow opposite to the way they face.
    for (const SDL_Scancode first :
         {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_SPACE, SDL_SCANCODE_Z, SDL_SCANCODE_UP}) {
        CAPTURE(first);
        backToStart(session);
        session.press(SDL_SCANCODE_DOWN, 3, 20); // face south
        for (int i = 0; i < 3000 && Hero->peEtat != STAND1; ++i) {
            session.run(1);
        }
        REQUIRE(Hero->peEtat == STAND1);
        if (first != SDL_SCANCODE_UNKNOWN) {
            session.press(first, 10, 30);
        }
        const int x = Hero->peX;
        const int y = Hero->peY;
        session.press(SDL_SCANCODE_LEFT, 40, 20);
        CHECK(std::hypot(Hero->peX - x, Hero->peY - y) > 8);
    }
}

// The front-facing vases, the only ones with a picture of the broken vase. In the original data only
// four of them have a script that listens to the player.
std::vector<std::pair<int, int>> frontVases(const char* level) {
    Session session(level, 1, false);
    std::vector<std::pair<int, int>> vases;
    for (const DecorsObjet* decor = DOLib->DecorsObjList; decor != nullptr; decor = decor->Suiv) {
        if (std::string_view(decor->DecTileObj->Nom) == "bocal1") {
            vases.emplace_back(decor->PosU, decor->PosV);
        }
    }
    return vases;
}

// Puts the hero next to a vase, looking at it.
DecorsObjet* goToVase(Session& session, std::pair<int, int> vase) {
    const TMap& map = *MapNiveau->PrincEtage->LayerDecors;
    DecorsObjet* decor = map.Carte[vase.first][vase.second].ptrObjet;
    REQUIRE(decor != nullptr);
    for (int i = 0; i < 25 * 8; ++i) {
        const int u = vase.first + i / 8 % 5 - 2;
        const int v = vase.second + i / 8 / 5 - 2;
        if (u < 0 || v < 0 || !map.Carte[u][v].isAccessible()) {
            continue;
        }
        Hero->SetPosition((u + 0.5) * WorldModel.SQR_LENGTH, (v + 0.5) * WorldModel.SQR_LENGTH);
        Hero->peDirection = Hero->peFutDirection = i % 8;
        session.run(1);
        if (Hero->FrontObject.decors == decor) {
            return decor;
        }
    }
    FAIL("The hero cannot face the vase");
    return nullptr;
}

// The tile library of big.niv lacks one of the broken vases, which crashed the game.
TEST_CASE("Every front-facing vase breaks, whether it is used or hit", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const auto& [level, count] : {std::pair{"New.niv", 11}, {"Milia.niv", 0}, {"big.niv", 2}}) {
        const auto vases = frontVases(level);
        CHECK(vases.size() == static_cast<std::size_t>(count));
        for (const auto& vase : vases) {
            for (const SDL_Scancode action : {SDL_SCANCODE_SPACE, SDL_SCANCODE_LCTRL}) {
                CAPTURE(level, vase.first, vase.second, action);
                Session session(level, 1, false);
                session.run(60); // the hero waits a moment between two actions
                const DecorsObjet* decor = goToVase(session, vase);
                const int characters = LGP.getCharacterCount();
                session.press(action, 15, 150);
                CHECK((decor->peEtat == CASSER1 || decor->peEtat == CASSER2));
                REQUIRE(decor->SecondTile != nullptr);
                CHECK(decor->SecondTile != decor->DecTileObj); // the picture of the broken vase
                CHECK(LGP.getCharacterCount() > characters);   // someone was inside
            }
        }
    }
}

TEST_CASE("A vase broken by the player is empty when the trap springs", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    session.run(60);
    const int characters = LGP.getCharacterCount();
    goToVase(session, {12, 38});
    session.press(SDL_SCANCODE_SPACE, 15, 150);
    CHECK(LGP.getCharacterCount() == characters + 1);
    goToVase(session, {13, 45}); // the trap, which breaks the vases around
    session.press(SDL_SCANCODE_SPACE, 15, 150);
    CHECK(LGP.getCharacterCount() == characters + 9); // one ogre for each of the nine vases
}

// Some vases, and the table of Milia.niv, call ogres without a script: they died standing.
TEST_CASE("Every ogre out of a vase falls when it dies, then goes away", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    for (const char* level : {"New.niv", "big.niv"}) {
        for (const auto& vase : frontVases(level)) {
            CAPTURE(level, vase.first, vase.second);
            Session session(level, 1, false);
            session.run(60);
            const int before = LGP.getCharacterCount();
            goToVase(session, vase);
            session.press(SDL_SCANCODE_SPACE, 15, 150);
            for (int i = before; i < static_cast<int>(LGP.getCharacterCount()); ++i) {
                Personnage* ogre = LGP.getPersoAtIndex(i);
                REQUIRE(ogre != nullptr);
                while (ogre->ModelePersoType == OGRE1 && ogre->isAlive()) {
                    ogre->hitBy(Hero);
                }
            }
            session.run(100);
            for (int i = before; i < static_cast<int>(LGP.getCharacterCount()); ++i) {
                const Personnage* ogre = LGP.getPersoAtIndex(i);
                CHECK((ogre->ModelePersoType != OGRE1 || ogre->peEtat == MORT1));
            }
            session.run(600); // the body stays for 17 seconds
            for (int i = before; i < static_cast<int>(LGP.getCharacterCount()); ++i) {
                const Personnage* ogre = LGP.getPersoAtIndex(i);
                CHECK((ogre == nullptr || ogre->ModelePersoType != OGRE1));
            }
        }
    }
}

TEST_CASE("The table of Milia.niv calls its three ogres only once", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("Milia.niv", 1, false);
    session.run(10);
    const int before = LGP.getCharacterCount();
    MapZone* zone = MapNiveau->pMapZoneList->GetMapZonesMap().begin()->second;
    double x = 24.9;
    double y = 2.4;
    REQUIRE(zone->isPointInZone(x, y));
    Hero->SetPosition(x, y);
    session.run(700); // the zones are looked at every 3 seconds
    CHECK(LGP.getCharacterCount() == before + 3);
}

// A machine stands before the vase of big.niv: being the closest, it took all the blows.
TEST_CASE("The hero reaches a vase behind another piece of scenery", "[checklist][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("big.niv", 1, false);
    const DecorsObjet* vase = MapNiveau->PrincEtage->LayerDecors->Carte[7][2].ptrObjet;
    REQUIRE(vase != nullptr);
    for (const int u : {7, 8}) {
        for (const int direction : {or_N, or_NE, or_NO}) {
            CAPTURE(u, direction);
            Hero->SetPosition((u + 0.5) * WorldModel.SQR_LENGTH, 3.5 * WorldModel.SQR_LENGTH);
            Hero->peDirection = Hero->peFutDirection = direction;
            session.run(1);
            CHECK(Hero->FrontObject.decors == vase);
        }
    }
}
