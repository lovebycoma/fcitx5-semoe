/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "check.h"
#include "jamo.h"

using namespace semoe;

static std::string render(char32_t cho, char32_t jung, char32_t jong) {
    return toUtf8(renderSyllable(cho, jung, jong));
}

int main() {
    CHECK_EQ(render(0x1100, 0x1161, 0x11AB), std::string("간"));
    CHECK_EQ(render(0x1112, 0x1175, 0), std::string("히"));
    CHECK_EQ(render(0x1100, 0, 0), std::string("ㄱ"));
    CHECK_EQ(render(0, 0x1161, 0), std::string("ㅏ"));
    CHECK_EQ(render(0, 0, 0x11BB), std::string("ㅆ"));
    CHECK_EQ(render(0, 0, 0), std::string());
    // Old Hangul and incomplete syllables use conjoining jamo with fillers.
    CHECK_EQ(render(0x1100, 0, 0x11A8), std::string("\u1100\u1160\u11A8"));
    CHECK_EQ(render(0x1100, 0x119E, 0), std::string("\u1100\u119E"));
    CHECK_EQ(render(0, 0x1161, 0x11AB), std::string("\u115F\u1161\u11AB"));
    CHECK_EQ(render(0x1140, 0, 0), std::string("ㅿ"));
    CHECK_EQ(render(0x113C, 0, 0), std::string("\u113C\u1160"));

    const std::string mixed = "a가\u1100😀";
    CHECK_EQ(toUtf8(fromUtf8(mixed)), mixed);
    CHECK(fromUtf8("\xE0\x80") == std::u32string(1, 0xFFFD));
    return testResult();
}
