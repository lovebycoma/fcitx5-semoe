// SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
// SPDX-License-Identifier: MIT

//! The input engine: chord and sequential typing, abbreviations, symbols.

use std::collections::HashSet;
use std::sync::Arc;

use crate::jamo::{render_syllable, Slot, JUNGSEONG_FILLER};
use crate::layout::{Action, Layout, Unit, STAGE_NORMAL};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum InputStyle {
    /// 한 번에 모아치기: a syllable is everything pressed together.
    Chord,
    /// 이어치기 & 중종성 모아치기: three-set sequential typing.
    Sequential,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Options {
    pub style: InputStyle,
    /// Chord mode: finish the syllable this long after the last key press,
    /// even if keys are still held (upstream default 40 ms).
    pub chord_timeout_ms: u32,
    pub abbreviations: bool,
    /// Chord mode: a key listed in the layout's `[chord-alias]` section acts
    /// as its target key when pressed together with other jamo keys, and as
    /// itself when pressed alone. Not part of upstream Semoe.
    pub chord_aliases: bool,
}

impl Default for Options {
    fn default() -> Self {
        Options {
            style: InputStyle::Chord,
            chord_timeout_ms: 40,
            abbreviations: true,
            chord_aliases: false,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum KeyKind {
    /// A printable ASCII character, as typed with Caps Lock off.
    Char(char),
    Space,
    Backspace,
    /// Anything that ends composition and goes to the application.
    Other,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct KeyEvent {
    pub kind: KeyKind,
    /// Physical key id, used to pair a press with its release.
    pub code: u32,
    pub release: bool,
    pub caps_lock: bool,
    pub time_ms: u64,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Outcome {
    /// The engine handled the event; it must not reach the application.
    pub consumed: bool,
    /// Text to commit before anything else happens.
    pub commit: String,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct Syllable {
    cho: u32,
    jung: u32,
    jong: u32,
}

impl Syllable {
    fn is_empty(&self) -> bool {
        self.cho == 0 && self.jung == 0 && self.jong == 0
    }

    fn slot_mut(&mut self, slot: Slot) -> &mut u32 {
        match slot {
            Slot::Cho => &mut self.cho,
            Slot::Jung => &mut self.jung,
            Slot::Jong => &mut self.jong,
        }
    }
}

/// A chord-alias key that opened a chord: it becomes `unit` if a jamo key
/// joins the chord, and types `ch` otherwise.
#[derive(Clone, Copy, Debug)]
struct PendingAlias {
    ch: char,
    unit: Unit,
}

pub struct Engine {
    layout: Arc<Layout>,
    options: Options,
    old_hangul: bool,

    current: Syllable,
    /// States before each unit was added, for undo.
    history: Vec<Syllable>,

    stage: i32,

    symbol_state: i32,
    symbol_interim: String,

    /// Held keys of the open chord.
    chord_keys: HashSet<u32>,
    /// Held keys whose press was consumed.
    held_keys: HashSet<u32>,
    space_pending: bool,
    pending_alias: Option<PendingAlias>,
    deadline: Option<u64>,
}

impl Engine {
    pub fn new(layout: Arc<Layout>, options: Options) -> Engine {
        Engine {
            layout,
            options,
            old_hangul: false,
            current: Syllable::default(),
            history: Vec::new(),
            stage: STAGE_NORMAL,
            symbol_state: 0,
            symbol_interim: String::new(),
            chord_keys: HashSet::new(),
            held_keys: HashSet::new(),
            space_pending: false,
            pending_alias: None,
            deadline: None,
        }
    }

    pub fn options(&self) -> Options {
        self.options
    }

    pub fn set_options(&mut self, options: Options) {
        if options.style != self.options.style {
            self.clear();
        }
        self.options = options;
    }

    pub fn old_hangul(&self) -> bool {
        self.old_hangul
    }

    pub fn set_old_hangul(&mut self, enabled: bool) {
        self.old_hangul = enabled;
    }

    pub fn stage(&self) -> i32 {
        self.stage
    }

    /// Absolute time (ms) at which `timeout` must be called, if any.
    pub fn deadline(&self) -> Option<u64> {
        self.deadline
    }

    pub fn composing(&self) -> bool {
        !self.current.is_empty() || self.symbol_state != 0 || !self.chord_keys.is_empty()
    }

    pub fn preedit(&self) -> String {
        let mut text = self.symbol_interim.clone();
        text.push_str(&self.syllable_text(&self.current));
        text
    }

    fn syllable_text(&self, s: &Syllable) -> String {
        let show = |c: u32| if c != 0 { self.layout.display(c) } else { 0 };
        let (cho, jung, jong) = (show(s.cho), show(s.jung), show(s.jong));
        if self.options.abbreviations && !self.old_hangul && cho != 0 {
            let mut key = vec![cho, if jung != 0 { jung } else { JUNGSEONG_FILLER as u32 }];
            if jong != 0 {
                key.push(jong);
            }
            if let Some(abbrev) = self.layout.abbreviation(&key) {
                return abbrev.to_string();
            }
        }
        render_syllable(cho, jung, jong)
    }

    fn finish_syllable(&mut self, out: &mut Outcome) {
        if !self.current.is_empty() {
            out.commit.push_str(&self.syllable_text(&self.current));
        }
        self.current = Syllable::default();
        self.history.clear();
    }

    fn finish_chord(&mut self, out: &mut Outcome) {
        self.finish_syllable(out);
        if let Some(alias) = self.pending_alias.take() {
            // Nothing joined the alias key: it types its own character.
            self.feed_symbol(alias.ch, out);
            if self.space_pending {
                self.finish_symbol(out);
            }
        }
        if self.space_pending {
            out.commit.push(' ');
            self.space_pending = false;
        }
        self.chord_keys.clear();
        self.deadline = None;
    }

    fn finish_symbol(&mut self, out: &mut Outcome) {
        out.commit.push_str(&self.symbol_interim);
        self.symbol_interim.clear();
        self.symbol_state = 0;
    }

    fn feed_symbol(&mut self, ch: char, out: &mut Outcome) {
        if !self.options.abbreviations {
            out.commit.push(ch);
            return;
        }
        let layout = Arc::clone(&self.layout);
        if self.symbol_state != 0 {
            if let Some(text) = layout.symbol_result(self.symbol_state, ch) {
                self.symbol_interim.clear();
                self.symbol_state = 0;
                out.commit.push_str(text);
                return;
            }
            if let Some(next) = layout.symbol_transition(self.symbol_state, ch) {
                self.symbol_state = next.next_state;
                self.symbol_interim = next.interim.clone();
                return;
            }
            self.finish_symbol(out);
        }
        if let Some(next) = layout.symbol_transition(0, ch) {
            self.symbol_state = next.next_state;
            self.symbol_interim = next.interim.clone();
            return;
        }
        out.commit.push(ch);
    }

    /// Whether `unit` would join the current syllable instead of ending it.
    fn fits(&self, unit: Unit) -> bool {
        let slot = match unit.slot {
            Slot::Cho => self.current.cho,
            Slot::Jung => self.current.jung,
            Slot::Jong => self.current.jong,
        };
        slot == 0 || self.layout.combine(unit.slot, slot, unit.code).is_some()
    }

    /// The unit `ch` stands in for inside a chord, if it is a chord alias
    /// whose target is a jamo key in the current state.
    fn alias_unit(&self, ch: char, caps_lock: bool) -> Option<Unit> {
        if self.options.style != InputStyle::Chord || !self.options.chord_aliases {
            return None;
        }
        let target = self.layout.chord_alias(ch)?;
        match self.layout.key_action(target, self.stage, caps_lock, self.old_hangul)?.action {
            Action::Unit(unit) => Some(unit),
            _ => None,
        }
    }

    fn add_unit(&mut self, unit: Unit, out: &mut Outcome) {
        // In sequential typing an initial after a medial or final starts the
        // next syllable.
        let start_new = self.options.style == InputStyle::Sequential
            && unit.slot == Slot::Cho
            && (self.current.jung != 0 || self.current.jong != 0);
        if !start_new {
            let before = self.current;
            let slot = *self.current.slot_mut(unit.slot);
            let combined = if slot == 0 {
                Some(unit.code)
            } else {
                self.layout.combine(unit.slot, slot, unit.code)
            };
            if let Some(code) = combined {
                self.history.push(before);
                *self.current.slot_mut(unit.slot) = code;
                return;
            }
        }
        self.finish_syllable(out);
        self.history.push(self.current);
        *self.current.slot_mut(unit.slot) = unit.code;
    }

    pub fn process(&mut self, event: &KeyEvent) -> Outcome {
        if event.release {
            self.process_release(event)
        } else {
            self.process_press(event)
        }
    }

    fn process_release(&mut self, event: &KeyEvent) -> Outcome {
        let mut out =
            Outcome { consumed: self.held_keys.remove(&event.code), ..Outcome::default() };
        if self.chord_keys.remove(&event.code) && self.chord_keys.is_empty() {
            self.finish_chord(&mut out);
        }
        out
    }

    fn process_press(&mut self, event: &KeyEvent) -> Outcome {
        let chord = self.options.style == InputStyle::Chord;
        if chord && self.held_keys.contains(&event.code) {
            // Auto-repeat of a key already handled.
            return Outcome { consumed: true, ..Outcome::default() };
        }

        let ch = match event.kind {
            KeyKind::Other => return self.flush(),
            KeyKind::Backspace => {
                self.stage = STAGE_NORMAL;
                let mut out = Outcome::default();
                if self.pending_alias.take().is_some() {
                    out.consumed = true;
                } else if !self.current.is_empty() {
                    self.current = self.history.pop().unwrap_or_default();
                    out.consumed = true;
                } else if self.symbol_state != 0 {
                    self.symbol_interim.clear();
                    self.symbol_state = 0;
                    out.consumed = true;
                } else if self.space_pending {
                    self.space_pending = false;
                    out.consumed = true;
                }
                return out;
            }
            KeyKind::Space => {
                self.stage = STAGE_NORMAL;
                if chord && (!self.current.is_empty() || !self.chord_keys.is_empty()) {
                    // "- - Space -" types "강 ": the space joins the open chord
                    // and is committed after the syllable.
                    self.space_pending = true;
                    self.chord_keys.insert(event.code);
                    self.held_keys.insert(event.code);
                    return Outcome { consumed: true, ..Outcome::default() };
                }
                return self.flush();
            }
            KeyKind::Char(ch) => ch,
        };

        let Some(&action) =
            self.layout.key_action(ch, self.stage, event.caps_lock, self.old_hangul)
        else {
            return self.flush();
        };

        let alias = match action.action {
            Action::Char(_) => self.alias_unit(ch, event.caps_lock),
            _ => None,
        };

        let mut out = Outcome { consumed: true, ..Outcome::default() };
        if chord {
            self.held_keys.insert(event.code);
        }
        self.stage = action.next_stage.unwrap_or(STAGE_NORMAL);

        match action.action {
            Action::None => {}
            Action::Stage(stage) => {
                self.end_syllable(&mut out);
                self.finish_symbol(&mut out);
                self.stage = stage;
            }
            Action::Char(c) => {
                let joined = match alias {
                    // The alias key opens a chord: wait for what joins it.
                    Some(unit) if self.current.is_empty() && self.pending_alias.is_none() => {
                        self.pending_alias = Some(PendingAlias { ch: c, unit });
                        true
                    }
                    Some(unit) if !self.current.is_empty() && self.fits(unit) => {
                        self.add_unit(unit, &mut out);
                        true
                    }
                    _ => false,
                };
                if joined {
                    self.chord_keys.insert(event.code);
                    self.deadline = Some(event.time_ms + u64::from(self.options.chord_timeout_ms));
                } else {
                    self.end_syllable(&mut out);
                    self.feed_symbol(c, &mut out);
                }
            }
            Action::Unit(unit) => {
                self.finish_symbol(&mut out);
                if let Some(alias) = self.pending_alias.take() {
                    self.add_unit(alias.unit, &mut out);
                }
                self.add_unit(unit, &mut out);
                if chord {
                    self.chord_keys.insert(event.code);
                    self.deadline = Some(event.time_ms + u64::from(self.options.chord_timeout_ms));
                }
            }
        }
        out
    }

    fn end_syllable(&mut self, out: &mut Outcome) {
        if self.options.style == InputStyle::Chord {
            self.finish_chord(out);
        } else {
            self.finish_syllable(out);
        }
    }

    pub fn timeout(&mut self, now_ms: u64) -> Outcome {
        let mut out = Outcome::default();
        if self.deadline.is_some_and(|d| now_ms >= d) {
            self.finish_chord(&mut out);
        }
        out
    }

    /// Commit everything pending (focus out, reset, mode switch).
    pub fn flush(&mut self) -> Outcome {
        let mut out = Outcome::default();
        self.finish_chord(&mut out);
        self.finish_symbol(&mut out);
        self.stage = STAGE_NORMAL;
        out
    }

    /// Drop everything pending without committing.
    pub fn clear(&mut self) {
        self.current = Syllable::default();
        self.history.clear();
        self.symbol_interim.clear();
        self.symbol_state = 0;
        self.chord_keys.clear();
        self.space_pending = false;
        self.pending_alias = None;
        self.deadline = None;
        self.stage = STAGE_NORMAL;
    }
}
