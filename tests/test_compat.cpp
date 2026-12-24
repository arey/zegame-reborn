// SPDX-License-Identifier: GPL-3.0-or-later
#include "cstring_shim.h"
#include "win32_compat.h"

#include <catch2/catch_test_macros.hpp>

#include <climits>
#include <string>

TEST_CASE("itoa matches the Microsoft runtime") {
    char buffer[40];
    CHECK(std::string(itoa(0, buffer, 10)) == "0");
    CHECK(std::string(itoa(-42, buffer, 10)) == "-42");
    CHECK(std::string(itoa(INT_MIN, buffer, 10)) == "-2147483648");
    CHECK(std::string(itoa(255, buffer, 16)) == "ff");
    // Only base 10 is signed.
    CHECK(std::string(itoa(-1, buffer, 16)) == "ffffffff");
    CHECK(std::string(itoa(-1, buffer, 2)) == std::string(32, '1'));
}

TEST_CASE("gcvt keeps the requested number of significant digits") {
    char buffer[40];
    CHECK(std::string(zg_gcvt(33.333333, 4, buffer)) == "33.33");
    CHECK(std::string(zg_gcvt(-0.5, 4, buffer)) == "-0.5");
}

TEST_CASE("Case helpers only touch ASCII letters") {
    char name[] = "Ogre_MORT1.\xC9"; // CP1252 E acute
    CHECK(std::string(strlwr(name)) == "ogre_mort1.\xC9");
    CHECK(stricmp("Loading.BMP", "loading.bmp") == 0);
    CHECK(stricmp("a", "b") < 0);
    CHECK(stricmp("abc", "ab") > 0);
}

TEST_CASE("CString behaves like the MFC class for the operations the engine uses") {
    CString path = CString("Levels/") + "New.niv";
    path += '!';
    CHECK(path == "Levels/New.niv!");
    CHECK(path.GetLength() == 15);
    path.MakeLower();
    CHECK(std::string(LPCSTR(path)) == "levels/new.niv!");
    CHECK(CString(nullptr).IsEmpty());
    CHECK(CString("a") < CString("b"));
}
