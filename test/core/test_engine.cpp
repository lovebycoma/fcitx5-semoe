/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "check.h"
#include "engine.h"

#include <memory>

using namespace semoe;

namespace {

std::unique_ptr<Layout> g_layout;

constexpr uint32_t kSpaceCode = 0x20;
constexpr uint32_t kBackspaceCode = 0x08;

/// Drives an Engine with a fake clock and collects committed text.
struct Driver {
    Engine engine;
    std::string out;
    uint64_t now = 1000;
    bool caps = false;

    explicit Driver(Options options = {}) : engine(*g_layout, options) {}

    Result send(KeyEvent ev) {
        ev.timeMs = now;
        ev.capsLock = caps;
        Result r = engine.process(ev);
        out += r.commit;
        return r;
    }
    static KeyEvent charKey(char c, bool release = false) {
        return {KeyEvent::Type::Char, char32_t(c), uint32_t(c), release};
    }
    Result press(char c) { return send(charKey(c)); }
    Result release(char c) { return send(charKey(c, true)); }
    Result space(bool release = false) {
        return send({KeyEvent::Type::Space, U' ', kSpaceCode, release});
    }
    Result backspace() {
        Result r = send({KeyEvent::Type::Backspace, 0, kBackspaceCode, false});
        send({KeyEvent::Type::Backspace, 0, kBackspaceCode, true});
        return r;
    }
    void advance(uint64_t ms) {
        now += ms;
        if (auto d = engine.deadline(); d && *d <= now) {
            out += engine.timeout(now).commit;
        }
    }
    /// Press all keys 5 ms apart, then release them all.
    void chord(std::string_view keys) {
        for (char c : keys) {
            press(c);
            advance(5);
        }
        for (char c : keys) {
            release(c);
        }
        advance(100);
    }
    /// Press and release each key, 100 ms apart.
    void type(std::string_view keys) {
        for (char c : keys) {
            press(c);
            release(c);
            advance(100);
        }
    }
    void flush() { out += engine.flush().commit; }
    std::string preedit() const { return engine.preedit(); }
};

Options sequential() {
    Options o;
    o.style = InputStyle::Sequential;
    return o;
}

// Key reminders (Semoe, QWERTY positions):
//   initials  k ㄱ  u ㄴ  i ㄷ  m ㄹ  y ㅁ  o ㅂ  n ㅅ  j ㅇ  l ㅈ  h ㅎ
//   medials   f ㅏ  r ㅓ  t ㅕ  c ㅔ  v ㅗ  b ㅜ  g ㅡ  d ㅣ  . vowel shift
//   finals    x ㄱ  s ㄴ  z ㅁ  e ㄹ  w ㅂ  q ㅅ  a ㅇ  ; final shift (ㅆ)

void testChordBasics() {
    Driver d;
    d.chord("kfs");
    CHECK_EQ(d.out, std::string("간"));

    Driver any;
    any.chord("sfk"); // order does not matter
    CHECK_EQ(any.out, std::string("간"));

    Driver two;
    two.chord("kfs");
    two.chord("kf");
    CHECK_EQ(two.out, std::string("간가"));
}

void testChordComposedJamo() {
    Driver d;
    d.chord("kjf"); // ㄱ + ㅇ = ㄲ
    d.chord("hlf"); // ㅎ + ㅈ = ㅊ
    d.chord("kf;"); // final shift alone = ㅆ
    d.chord("mkf"); // ㄹ + ㄱ = ꥤ (Old Hangul initial used by abbreviations)
    CHECK_EQ(d.out, std::string("까차갔그러나 ")); // ꥤ + ㅏ is an abbreviation
}

void testVowelShift() {
    Driver d;
    d.chord("k.g"); // . + ㅡ = ㅑ
    CHECK_EQ(d.out, std::string("갸"));

    Driver noYa;
    noYa.chord("kvg"); // ㅗ + ㅡ is not ㅑ
    CHECK(noYa.out != std::string("갸"));

    Driver o;
    o.chord("k."); // vowel shift alone shows ㅗ
    CHECK_EQ(o.out, std::string("고"));
}

void testChordTimer() {
    Driver d;
    d.press('k');
    d.advance(5);
    d.press('f');
    CHECK_EQ(d.preedit(), std::string("가"));
    d.advance(39);
    CHECK_EQ(d.out, std::string());
    d.advance(1); // 40 ms after the last press
    CHECK_EQ(d.out, std::string("가"));
    CHECK_EQ(d.preedit(), std::string());
    // Releasing the held keys afterwards is swallowed and adds nothing.
    CHECK(d.release('k').consumed);
    CHECK(d.release('f').consumed);
    CHECK_EQ(d.out, std::string("가"));
}

void testChordKeyRepeat() {
    Driver d;
    d.press('k');
    d.advance(5);
    d.press('f');
    CHECK(d.press('f').consumed); // auto-repeat
    d.advance(5);
    d.release('k');
    d.release('f');
    CHECK_EQ(d.out, std::string("가"));
}

void testChordDeferredSpace() {
    // Spec: "- - Space -" gives "강 ", not "가 ㅇ".
    Driver d;
    d.press('k');
    d.advance(5);
    d.press('f');
    d.advance(5);
    CHECK(d.space().consumed);
    d.advance(5);
    d.press('a');
    d.release('k');
    d.release('f');
    d.space(true);
    d.release('a');
    CHECK_EQ(d.out, std::string("강 "));

    Driver idle;
    CHECK(!idle.space().consumed); // nothing composing: pass through
}

void testChordBackspace() {
    Driver d;
    d.press('k');
    d.press('f');
    d.press('s');
    CHECK_EQ(d.preedit(), std::string("간"));
    CHECK(d.backspace().consumed);
    CHECK_EQ(d.preedit(), std::string("가"));
    d.release('k');
    d.release('f');
    d.release('s');
    CHECK_EQ(d.out, std::string("가"));
    CHECK(!d.backspace().consumed); // nothing left: pass through
}

void testAbbreviations() {
    Driver d;
    d.chord("kx"); // initial ㄱ + final ㄱ
    CHECK_EQ(d.out, std::string("국가"));

    Driver d2;
    d2.chord("kxa"); // + final ㅇ → ㄲ
    CHECK_EQ(d2.out, std::string("공격"));

    Driver seq(sequential());
    seq.type("kx");
    CHECK_EQ(seq.preedit(), std::string("국가"));
    seq.type("a");
    CHECK_EQ(seq.preedit(), std::string("공격"));
    seq.backspace();
    CHECK_EQ(seq.preedit(), std::string("국가"));
    seq.flush();
    CHECK_EQ(seq.out, std::string("국가"));

    Options off;
    off.abbreviations = false;
    Driver plain(off);
    plain.chord("kx");
    CHECK_EQ(plain.out, std::string("\u1100\u1160\u11A8"));

    Driver old;
    old.engine.setOldHangul(true);
    old.chord("kx");
    CHECK_EQ(old.out, std::string("\u1100\u1160\u11A8"));
}

void testSequential() {
    Driver d(sequential());
    d.type("kfs");
    CHECK_EQ(d.preedit(), std::string("간"));
    d.type("kf");
    CHECK_EQ(d.out, std::string("간"));
    CHECK_EQ(d.preedit(), std::string("가"));

    Driver order(sequential());
    order.type("ksf"); // medial and final in any order
    order.flush();
    CHECK_EQ(order.out, std::string("간"));

    Driver dbl(sequential());
    dbl.type("kjf"); // ㄱ then ㅇ combine into ㄲ before the medial
    dbl.flush();
    CHECK_EQ(dbl.out, std::string("까"));

    Driver vowels(sequential());
    vowels.type("ff"); // ㅏ + ㅏ = ㅑ
    CHECK_EQ(vowels.preedit(), std::string("ㅑ"));

    // No timer in sequential mode.
    Driver held(sequential());
    held.press('k');
    CHECK(!held.engine.deadline());
}

void testSymbols() {
    // Shift+M types "…"; followed by "#" it becomes "대통령".
    Driver d;
    d.press('M');
    d.release('M');
    CHECK_EQ(d.preedit(), std::string("…"));
    d.press('#');
    d.release('#');
    CHECK_EQ(d.out, std::string("대통령"));

    // "…" followed by a jamo commits "…" first.
    Driver d2;
    d2.press('M');
    d2.release('M');
    d2.chord("kf");
    CHECK_EQ(d2.out, std::string("…가"));

    // Plain digits pass through the layout as characters.
    Driver digits;
    digits.type("12");
    CHECK_EQ(digits.out, std::string("12"));
}

void testSymbolExtension() {
    // Shift+J arms the extension, Shift+K picks stage 1, then a key gives a symbol.
    Driver d;
    d.type("JK");
    CHECK_EQ(d.engine.stage(), 101);
    d.type("a");
    d.flush();
    CHECK_EQ(d.out, std::string("◇"));
    CHECK_EQ(d.engine.stage(), 0);

    // Armed but followed by a normal key: the key works normally.
    Driver normal;
    normal.type("J");
    normal.chord("kf");
    CHECK_EQ(normal.out, std::string("가"));
}

void testCapsLock() {
    Driver d;
    d.caps = true;
    d.type("p"); // Caps Lock gives the upper-row symbol ';'
    d.flush();
    CHECK_EQ(d.out, std::string(";"));
}

void testOtherKeyFlushes() {
    Driver d;
    d.press('k');
    d.press('f');
    Result r = d.send({KeyEvent::Type::Other, 0, 0xFF0D, false});
    CHECK(!r.consumed);
    CHECK_EQ(d.out, std::string("가"));
}

} // namespace

int main() {
    std::string error;
    auto layout = Layout::loadFile(SEMOE_TEST_LAYOUT, &error);
    if (!layout) {
        std::cerr << error << "\n";
        return 1;
    }
    g_layout = std::make_unique<Layout>(std::move(*layout));

    testChordBasics();
    testChordComposedJamo();
    testVowelShift();
    testChordTimer();
    testChordKeyRepeat();
    testChordDeferredSpace();
    testChordBackspace();
    testAbbreviations();
    testSequential();
    testSymbols();
    testSymbolExtension();
    testCapsLock();
    testOtherKeyFlushes();
    return testResult();
}
