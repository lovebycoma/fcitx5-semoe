// SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
// SPDX-License-Identifier: MIT

// Key reminders (Semoe, QWERTY positions):
//   initials  k ㄱ  u ㄴ  i ㄷ  m ㄹ  y ㅁ  o ㅂ  n ㅅ  j ㅇ  l ㅈ  h ㅎ
//   medials   f ㅏ  r ㅓ  t ㅕ  c ㅔ  v ㅗ  b ㅜ  g ㅡ  d ㅣ  . vowel shift
//   finals    x ㄱ  s ㄴ  z ㅁ  e ㄹ  w ㅂ  q ㅅ  a ㅇ  ; final shift (ㅆ)

use crate::{test_layout, Engine, InputStyle, KeyEvent, KeyKind, Options, Outcome};

const SPACE: u32 = 0x20;
const BACKSPACE: u32 = 0x08;

/// Drives an engine with a fake clock and collects committed text.
struct Driver {
    engine: Engine,
    out: String,
    now: u64,
    caps: bool,
}

impl Driver {
    fn new() -> Driver {
        Driver::with(Options::default())
    }

    fn with(options: Options) -> Driver {
        Driver {
            engine: Engine::new(test_layout(), options),
            out: String::new(),
            now: 1000,
            caps: false,
        }
    }

    fn sequential() -> Driver {
        Driver::with(Options { style: InputStyle::Sequential, ..Options::default() })
    }

    fn send(&mut self, kind: KeyKind, code: u32, release: bool) -> Outcome {
        let event = KeyEvent { kind, code, release, caps_lock: self.caps, time_ms: self.now };
        let outcome = self.engine.process(&event);
        self.out.push_str(&outcome.commit);
        outcome
    }

    fn press(&mut self, c: char) -> Outcome {
        self.send(KeyKind::Char(c), c as u32, false)
    }

    fn release(&mut self, c: char) -> Outcome {
        self.send(KeyKind::Char(c), c as u32, true)
    }

    fn space(&mut self, release: bool) -> Outcome {
        self.send(KeyKind::Space, SPACE, release)
    }

    fn backspace(&mut self) -> Outcome {
        let outcome = self.send(KeyKind::Backspace, BACKSPACE, false);
        self.send(KeyKind::Backspace, BACKSPACE, true);
        outcome
    }

    fn advance(&mut self, ms: u64) {
        self.now += ms;
        if self.engine.deadline().is_some_and(|d| d <= self.now) {
            let outcome = self.engine.timeout(self.now);
            self.out.push_str(&outcome.commit);
        }
    }

    /// Press all keys 5 ms apart, then release them all.
    fn chord(&mut self, keys: &str) {
        for c in keys.chars() {
            self.press(c);
            self.advance(5);
        }
        for c in keys.chars() {
            self.release(c);
        }
        self.advance(100);
    }

    /// Press and release each key, 100 ms apart.
    fn type_keys(&mut self, keys: &str) {
        for c in keys.chars() {
            self.press(c);
            self.release(c);
            self.advance(100);
        }
    }

    fn flush(&mut self) {
        let outcome = self.engine.flush();
        self.out.push_str(&outcome.commit);
    }

    fn preedit(&self) -> String {
        self.engine.preedit()
    }
}

#[test]
fn chord_basics() {
    let mut d = Driver::new();
    d.chord("kfs");
    assert_eq!(d.out, "간");

    let mut any = Driver::new();
    any.chord("sfk"); // order does not matter
    assert_eq!(any.out, "간");

    let mut two = Driver::new();
    two.chord("kfs");
    two.chord("kf");
    assert_eq!(two.out, "간가");
}

#[test]
fn chord_composed_jamo() {
    let mut d = Driver::new();
    d.chord("kjf"); // ㄱ + ㅇ = ㄲ
    d.chord("hlf"); // ㅎ + ㅈ = ㅊ
    d.chord("kf;"); // final shift alone = ㅆ
    d.chord("mkf"); // ㄹ + ㄱ = ꥤ, and ꥤ + ㅏ is an abbreviation
    assert_eq!(d.out, "까차갔그러나 ");
}

#[test]
fn vowel_shift() {
    let mut d = Driver::new();
    d.chord("k.g"); // . + ㅡ = ㅑ
    assert_eq!(d.out, "갸");

    let mut no_ya = Driver::new();
    no_ya.chord("kvg"); // ㅗ + ㅡ is not ㅑ
    assert_ne!(no_ya.out, "갸");

    let mut o = Driver::new();
    o.chord("k."); // the vowel shift alone shows ㅗ
    assert_eq!(o.out, "고");
}

#[test]
fn chord_timer() {
    let mut d = Driver::new();
    d.press('k');
    d.advance(5);
    d.press('f');
    assert_eq!(d.preedit(), "가");
    d.advance(39);
    assert_eq!(d.out, "");
    d.advance(1); // 40 ms after the last press
    assert_eq!(d.out, "가");
    assert_eq!(d.preedit(), "");
    // Releasing the held keys afterwards is swallowed and adds nothing.
    assert!(d.release('k').consumed);
    assert!(d.release('f').consumed);
    assert_eq!(d.out, "가");
}

#[test]
fn chord_key_repeat() {
    let mut d = Driver::new();
    d.press('k');
    d.advance(5);
    d.press('f');
    assert!(d.press('f').consumed); // auto-repeat
    d.advance(5);
    d.release('k');
    d.release('f');
    assert_eq!(d.out, "가");
}

#[test]
fn chord_deferred_space() {
    // Spec: "- - Space -" gives "강 ", not "가 ㅇ".
    let mut d = Driver::new();
    d.press('k');
    d.advance(5);
    d.press('f');
    d.advance(5);
    assert!(d.space(false).consumed);
    d.advance(5);
    d.press('a');
    d.release('k');
    d.release('f');
    d.space(true);
    d.release('a');
    assert_eq!(d.out, "강 ");

    let mut idle = Driver::new();
    assert!(!idle.space(false).consumed); // nothing composing: pass through
}

#[test]
fn chord_backspace() {
    let mut d = Driver::new();
    d.press('k');
    d.press('f');
    d.press('s');
    assert_eq!(d.preedit(), "간");
    assert!(d.backspace().consumed);
    assert_eq!(d.preedit(), "가");
    d.release('k');
    d.release('f');
    d.release('s');
    assert_eq!(d.out, "가");
    assert!(!d.backspace().consumed); // nothing left: pass through
}

#[test]
fn abbreviations() {
    let mut d = Driver::new();
    d.chord("kx"); // initial ㄱ + final ㄱ
    assert_eq!(d.out, "국가");

    let mut d2 = Driver::new();
    d2.chord("kxa"); // + final ㅇ → ㄲ
    assert_eq!(d2.out, "공격");

    let mut seq = Driver::sequential();
    seq.type_keys("kx");
    assert_eq!(seq.preedit(), "국가");
    seq.type_keys("a");
    assert_eq!(seq.preedit(), "공격");
    seq.backspace();
    assert_eq!(seq.preedit(), "국가");
    seq.flush();
    assert_eq!(seq.out, "국가");

    let mut plain = Driver::with(Options { abbreviations: false, ..Options::default() });
    plain.chord("kx");
    assert_eq!(plain.out, "\u{1100}\u{1160}\u{11A8}");

    let mut old = Driver::new();
    old.engine.set_old_hangul(true);
    old.chord("kx");
    assert_eq!(old.out, "\u{1100}\u{1160}\u{11A8}");
}

#[test]
fn sequential() {
    let mut d = Driver::sequential();
    d.type_keys("kfs");
    assert_eq!(d.preedit(), "간");
    d.type_keys("kf");
    assert_eq!(d.out, "간");
    assert_eq!(d.preedit(), "가");

    let mut order = Driver::sequential();
    order.type_keys("ksf"); // medial and final in any order
    order.flush();
    assert_eq!(order.out, "간");

    let mut double = Driver::sequential();
    double.type_keys("kjf"); // ㄱ then ㅇ combine into ㄲ before the medial
    double.flush();
    assert_eq!(double.out, "까");

    let mut vowels = Driver::sequential();
    vowels.type_keys("ff"); // ㅏ + ㅏ = ㅑ
    assert_eq!(vowels.preedit(), "ㅑ");

    // No timer in sequential mode.
    let mut held = Driver::sequential();
    held.press('k');
    assert_eq!(held.engine.deadline(), None);
}

#[test]
fn symbols() {
    // Shift+M types "…"; followed by "#" it becomes "대통령".
    let mut d = Driver::new();
    d.press('M');
    d.release('M');
    assert_eq!(d.preedit(), "…");
    d.press('#');
    d.release('#');
    assert_eq!(d.out, "대통령");

    // "…" followed by a jamo commits "…" first.
    let mut d2 = Driver::new();
    d2.press('M');
    d2.release('M');
    d2.chord("kf");
    assert_eq!(d2.out, "…가");

    // Digits go through the layout as characters.
    let mut digits = Driver::new();
    digits.type_keys("12");
    assert_eq!(digits.out, "12");
}

#[test]
fn symbol_extension() {
    // Shift+J arms the extension, Shift+K picks stage 1, a key gives a symbol.
    let mut d = Driver::new();
    d.type_keys("JK");
    assert_eq!(d.engine.stage(), 101);
    d.type_keys("a");
    d.flush();
    assert_eq!(d.out, "◇");
    assert_eq!(d.engine.stage(), 0);

    // Armed but followed by a normal key: the key works normally.
    let mut normal = Driver::new();
    normal.type_keys("J");
    normal.chord("kf");
    assert_eq!(normal.out, "가");
}

#[test]
fn caps_lock() {
    let mut d = Driver::new();
    d.caps = true;
    d.type_keys("p"); // Caps Lock gives the upper-row symbol ';'
    d.flush();
    assert_eq!(d.out, ";");
}

#[test]
fn other_key_flushes() {
    let mut d = Driver::new();
    d.press('k');
    d.press('f');
    let outcome = d.send(KeyKind::Other, 0xFF0D, false);
    assert!(!outcome.consumed);
    assert_eq!(d.out, "가");
}
