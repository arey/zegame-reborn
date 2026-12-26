// SPDX-License-Identifier: GPL-3.0-or-later
//
// The fight between the hero and the ogres: v1.75 announced it, with the drawings ready.
#include "game_session.h"

#include "Animall.h"
#include "ScnEvents.h"
#include "TimeClock.h"

#include <cmath>

using zg::test::key;
using zg::test::Session;

namespace {

double distance(const Personnage& one, const Personnage& other) {
    return std::hypot(one.PersoNivX - other.PersoNivX, one.PersoNivY - other.PersoNivY);
}

// The ogre next to the hero, in the open.
Personnage* bringOgre(int index = 1) {
    zg::test::toOpenGround();
    Personnage* ogre = LGP.getPersoAtIndex(index);
    ogre->SetPosition(Hero->PersoNivX + 0.9, Hero->PersoNivY + 0.9);
    return ogre;
}

void anger(Personnage* ogre) {
    ogre->hitBy(Hero);
    REQUIRE(ogre->isAlive()); // 49 points at most
}

} // namespace

TEST_CASE("An ogre leaves the hero alone until it is hit", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    bringOgre();
    session.run(600);
    CHECK(Hero->getLife() == 100);
}

TEST_CASE("A hit ogre strikes back until the hero dies, then K revives them", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    Personnage* ogre = bringOgre();
    anger(ogre);
    int blows = 0;
    int life = Hero->getLife();
    for (int i = 0; i < 1500 && Hero->isAlive(); ++i) {
        session.run(1);
        if (Hero->getLife() < life) {
            ++blows;
            if (Hero->isAlive()) {
                CHECK(life - Hero->getLife() >= 10);
                CHECK(life - Hero->getLife() <= 20);
            }
        }
        life = Hero->getLife();
    }
    REQUIRE(Hero->isDead());
    CHECK(blows >= 5);
    CHECK(blows <= 10);
    session.run(60);
    CHECK(Hero->peEtat == MORT1);

    // The other keys do nothing, and holding K does not kill the hero again.
    session.press(SDL_SCANCODE_DOWN, 20);
    CHECK(Hero->peEtat == MORT1);
    session.press(SDL_SCANCODE_K, 40);
    CHECK(Hero->isAlive());
    CHECK(Hero->getLife() == 100);
    session.run(300);
    CHECK(Hero->getLife() == 100); // the ogre has calmed down
}

TEST_CASE("The life of the hero comes back after a few seconds of rest", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    session.run(5);
    PersoPNJ ogre(OGRE1);
    Hero->hitBy(&ogre);
    const int hurt = Hero->getLife();
    REQUIRE(hurt < 100);
    session.run(4000 / Session::kFrameMs);
    CHECK(Hero->getLife() == hurt);
    session.run(3000 / Session::kFrameMs);
    CHECK(Hero->getLife() > hurt);
    session.run(6000 / Session::kFrameMs);
    CHECK(Hero->getLife() == 100);
}

TEST_CASE("A hit ogre follows the hero, then gives up", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    for (const bool far : {false, true}) {
        CAPTURE(far);
        Session session("New.niv", 1);
        Personnage* ogre = bringOgre();
        anger(ogre);
        session.run(20);
        // Out of reach, but near enough to be followed; or gone.
        Hero->SetCoords(Hero->PersoNivX - (far ? 8 : 2.8), Hero->PersoNivY);
        const double before = distance(*ogre, *Hero);
        session.run(130);
        if (far) {
            CHECK(Hero->getLife() == 100);
        } else {
            CHECK(distance(*ogre, *Hero) < before - 1.5);
        }
    }
}

TEST_CASE("Two hit ogres following the hero do not walk on top of each other", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    Personnage* first = bringOgre(1);
    Personnage* second = LGP.getPersoAtIndex(2);
    second->SetPosition(first->PersoNivX + 0.9, first->PersoNivY + 0.9);
    anger(first);
    anger(second);
    session.run(20);
    Hero->SetCoords(Hero->PersoNivX - 2, Hero->PersoNivY - 2);
    for (int i = 0; i < 120; ++i) {
        session.run(1);
        REQUIRE(distance(*first, *second) > 0.3);
    }
}

TEST_CASE("The hero can walk away from an ogre that touches them", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1);
    Personnage* ogre = bringOgre();
    ogre->SetPosition(Hero->PersoNivX + 0.6, Hero->PersoNivY + 0.6); // south on the screen
    ogre->peSpeed = 1;
    const double before = distance(*ogre, *Hero);
    session.press(SDL_SCANCODE_UP, 60);
    CHECK(distance(*ogre, *Hero) > before + 0.5);
}

TEST_CASE("The hero dies in the middle of a jump or a blow", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    for (const auto held : {SDL_SCANCODE_Z, SDL_SCANCODE_LCTRL, SDL_SCANCODE_SPACE, SDL_SCANCODE_DOWN}) {
        CAPTURE(held);
        Session session("New.niv", 1, false);
        zg::test::toOpenGround();
        key(held, true);
        session.run(6);
        PersoPNJ ogre(OGRE1);
        while (Hero->isAlive()) {
            Hero->hitBy(&ogre);
        }
        session.run(40);
        CHECK(Hero->peEtat == MORT1);
    }
}

// Its script says "one time in three"; it did so every time.
TEST_CASE("The robot of New.niv kills one time in three", "[combat][assets]") {
    ZG_NEED_GAME_DATA();
    Session session("New.niv", 1, false);
    DecorsObjet* robot = MapNiveau->PrincEtage->LayerDecors->Carte[24][81].ptrObjet;
    REQUIRE(robot != nullptr);
    int deaths = 0;
    constexpr int kBlows = 90;
    for (int i = 0; i < kBlows; ++i) {
        Hero->CreateEvent(EVENTS_STATUS_DIRECT, EVENTS_TYPE_JOUEUR, SCN_TRIGGER_PLAYER_FRAPPER, robot);
        session.run(80);
        if (Hero->peEtat == MORT1) {
            ++deaths;
            session.press(SDL_SCANCODE_K, 3, 20);
        }
        REQUIRE(Hero->isAlive());
    }
    CHECK(deaths > kBlows / 5);
    CHECK(deaths < kBlows / 2);
}
