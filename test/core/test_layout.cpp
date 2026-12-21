/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "check.h"
#include "layout.h"

#include <sstream>

using namespace semoe;

int main() {
    std::string error;
    auto layout = Layout::loadFile(SEMOE_TEST_LAYOUT, &error);
    CHECK(layout.has_value());
    if (!layout) {
        std::cerr << error << "\n";
        return 1;
    }
    CHECK_EQ(layout->combinationCount(), size_t(439));
    CHECK_EQ(layout->abbreviationCount(), size_t(1363));

    const KeyAction *k = layout->keyAction(U'k', 0, false, false);
    CHECK(k && k->kind == KeyAction::Kind::Unit);
    CHECK(k && k->unit == (Unit{Slot::Cho, 0x1100}));
    const KeyAction *dot = layout->keyAction(U'.', 0, false, false);
    CHECK(dot && dot->unit == (Unit{Slot::Jung, 500}));
    CHECK_EQ(layout->display(500), char32_t(0x1169));
    const KeyAction *j = layout->keyAction(U'J', 0, false, false);
    CHECK(j && j->kind == KeyAction::Kind::Stage && j->stage == 100);

    // Both orders combine.
    CHECK(layout->combine(Slot::Cho, 0x1100, 0x110B) == char32_t(0x1101));
    CHECK(layout->combine(Slot::Cho, 0x110B, 0x1100) == char32_t(0x1101));
    CHECK(layout->combine(Slot::Jung, 500, 0x1171) == char32_t(0xD7C0));
    CHECK(!layout->combine(Slot::Cho, 0x1100, 0x1161));

    const auto *abbrev = layout->abbreviation(U"\u1100\u1160\u11A8");
    CHECK(abbrev && *abbrev == U"국가");

    // Loader errors.
    std::istringstream bad("format\t2\n");
    CHECK(!Layout::load(bad, &error));
    std::istringstream noFormat("[keys]\n");
    CHECK(!Layout::load(noFormat, &error));
    return testResult();
}
