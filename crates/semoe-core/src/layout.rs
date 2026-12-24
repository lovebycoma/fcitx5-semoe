// SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
// SPDX-License-Identifier: MIT

//! Loader for `semoe.layout` (docs/DATA_FORMAT.md).

use std::collections::HashMap;
use std::path::Path;

use crate::jamo::Slot;

const FORMAT_VERSION: u32 = 1;

/// Symbol-extension stage ("T" in the upstream layout): normal typing.
pub const STAGE_NORMAL: i32 = 0;
/// Stage after Shift+J: the next Shift+K/L/; picks stage 1-3.
pub const STAGE_ARMED: i32 = 100;

/// A jamo unit. `code` is a conjoining jamo code point, or a virtual unit id
/// (< 0x1000) that combines on its own but is shown as another jamo.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Unit {
    pub slot: Slot,
    pub code: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    /// The key does nothing.
    None,
    /// Insert a character.
    Char(char),
    /// Add a jamo unit.
    Unit(Unit),
    /// Switch the symbol-extension stage.
    Stage(i32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct KeyAction {
    pub action: Action,
    /// Stage to keep after this key; `None` falls back to normal.
    pub next_stage: Option<i32>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SymbolTransition {
    pub next_state: i32,
    pub interim: String,
}

#[derive(Default, Debug)]
pub struct Layout {
    name: String,
    keys: HashMap<(char, i32, bool, bool), KeyAction>,
    combine: HashMap<(Slot, u32, u32), u32>,
    virtual_display: HashMap<u32, u32>,
    chord_aliases: HashMap<char, char>,
    abbrevs: HashMap<Vec<u32>, String>,
    symbol_states: HashMap<(i32, u32), SymbolTransition>,
    symbol_results: HashMap<(i32, u32), String>,
}

fn unescape(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    let mut chars = text.chars();
    while let Some(c) = chars.next() {
        if c == '\\' {
            match chars.next() {
                Some('t') => out.push('\t'),
                Some('n') => out.push('\n'),
                Some(other) => out.push(other),
                None => out.push('\\'),
            }
        } else {
            out.push(c);
        }
    }
    out
}

/// Parse `U+XXXX` or `V<n>`.
fn parse_code(text: &str) -> Option<u32> {
    if let Some(hex) = text.strip_prefix("U+") {
        u32::from_str_radix(hex, 16).ok()
    } else if let Some(dec) = text.strip_prefix('V') {
        dec.parse().ok()
    } else {
        None
    }
}

fn parse_char(text: &str) -> Option<char> {
    char::from_u32(parse_code(text)?)
}

fn parse_slot(text: &str) -> Option<Slot> {
    match text {
        "cho" => Some(Slot::Cho),
        "jung" => Some(Slot::Jung),
        "jong" => Some(Slot::Jong),
        _ => None,
    }
}

fn parse_flag(text: &str) -> Option<bool> {
    match text {
        "0" => Some(false),
        "1" => Some(true),
        _ => None,
    }
}

impl Layout {
    pub fn load_file(path: impl AsRef<Path>) -> Result<Layout, String> {
        let path = path.as_ref();
        let text = std::fs::read_to_string(path)
            .map_err(|e| format!("cannot read {}: {e}", path.display()))?;
        Layout::parse(&text)
    }

    pub fn parse(text: &str) -> Result<Layout, String> {
        let mut layout = Layout::default();
        let mut section = String::new();
        let mut saw_format = false;

        for (index, raw) in text.lines().enumerate() {
            let line_no = index + 1;
            let fail = |message: &str| Err(format!("line {line_no}: {message}"));
            let line = raw.strip_suffix('\r').unwrap_or(raw);
            if line.is_empty() || line.starts_with('#') {
                continue;
            }
            if let Some(rest) = line.strip_prefix('[') {
                match rest.strip_suffix(']') {
                    Some(name) => section = name.to_string(),
                    None => return fail("malformed section header"),
                }
                continue;
            }
            let f: Vec<&str> = line.split('\t').collect();

            if section.is_empty() {
                if f.len() != 2 {
                    return fail("malformed header line");
                }
                match f[0] {
                    "format" => {
                        if f[1].parse::<u32>().ok() != Some(FORMAT_VERSION) {
                            return fail("unsupported format version");
                        }
                        saw_format = true;
                    }
                    "name" => layout.name = unescape(f[1]),
                    _ => {}
                }
                continue;
            }
            if !saw_format {
                return fail("missing format line");
            }

            match section.as_str() {
                "virtual" => {
                    let (Some(id), Some(_), Some(display)) = (
                        f.first().and_then(|s| parse_code(s)),
                        f.get(1).and_then(|s| parse_slot(s)),
                        f.get(2).and_then(|s| parse_code(s)),
                    ) else {
                        return fail("malformed virtual unit");
                    };
                    layout.virtual_display.insert(id, display);
                }
                "keys" => {
                    if f.len() != 7 {
                        return fail("malformed key");
                    }
                    let (Some(key), Ok(stage), Some(caps), Some(scroll)) =
                        (parse_char(f[0]), f[1].parse::<i32>(), parse_flag(f[2]), parse_flag(f[3]))
                    else {
                        return fail("malformed key");
                    };
                    let action = match f[4] {
                        "none" => Action::None,
                        "char" => match parse_char(f[5]) {
                            Some(c) => Action::Char(c),
                            None => return fail("malformed key char"),
                        },
                        "stage" => match f[5].parse() {
                            Ok(stage) => Action::Stage(stage),
                            Err(_) => return fail("malformed key stage"),
                        },
                        other => match (parse_slot(other), parse_code(f[5])) {
                            (Some(slot), Some(code)) => Action::Unit(Unit { slot, code }),
                            _ => return fail("unknown key action"),
                        },
                    };
                    let next_stage = match f[6] {
                        "-" => None,
                        n => match n.parse() {
                            Ok(n) => Some(n),
                            Err(_) => return fail("malformed next stage"),
                        },
                    };
                    layout
                        .keys
                        .insert((key, stage, caps, scroll), KeyAction { action, next_stage });
                }
                "combine" => {
                    if f.len() != 4 {
                        return fail("malformed combination");
                    }
                    let (Some(slot), Some(a), Some(b), Some(to)) =
                        (parse_slot(f[0]), parse_code(f[1]), parse_code(f[2]), parse_code(f[3]))
                    else {
                        return fail("malformed combination");
                    };
                    layout.combine.insert((slot, a, b), to);
                }
                "chord-alias" => {
                    if f.len() != 2 {
                        return fail("malformed chord alias");
                    }
                    let (Some(key), Some(target)) = (parse_char(f[0]), parse_char(f[1])) else {
                        return fail("malformed chord alias");
                    };
                    layout.chord_aliases.insert(key, target);
                }
                "abbrev" => {
                    if f.len() != 2 {
                        return fail("malformed abbreviation");
                    }
                    let key: Option<Vec<u32>> = f[0].split(' ').map(parse_code).collect();
                    match key {
                        Some(key) if !key.is_empty() => {
                            layout.abbrevs.insert(key, unescape(f[1]));
                        }
                        _ => return fail("malformed abbreviation"),
                    }
                }
                "symbol-state" => {
                    if f.len() != 4 {
                        return fail("malformed symbol state");
                    }
                    let (Ok(state), Some(input), Ok(next_state)) =
                        (f[0].parse::<i32>(), parse_code(f[1]), f[2].parse::<i32>())
                    else {
                        return fail("malformed symbol state");
                    };
                    layout.symbol_states.insert(
                        (state, input),
                        SymbolTransition { next_state, interim: unescape(f[3]) },
                    );
                }
                "symbol-result" => {
                    if f.len() != 3 {
                        return fail("malformed symbol result");
                    }
                    let (Ok(state), Some(input)) = (f[0].parse::<i32>(), parse_code(f[1])) else {
                        return fail("malformed symbol result");
                    };
                    layout.symbol_results.insert((state, input), unescape(f[2]));
                }
                // Unknown sections (e.g. candidates) are ignored for forward compatibility.
                _ => {}
            }
        }
        if !saw_format {
            return Err("missing format line".to_string());
        }
        Ok(layout)
    }

    pub fn name(&self) -> &str {
        &self.name
    }

    /// Action for a printable ASCII key, typed as if Caps Lock were off.
    pub fn key_action(
        &self,
        key: char,
        stage: i32,
        caps: bool,
        old_hangul: bool,
    ) -> Option<&KeyAction> {
        self.keys.get(&(key, stage, caps, old_hangul))
    }

    /// Combine unit `b` into `a` of the same slot; both orders are tried.
    pub fn combine(&self, slot: Slot, a: u32, b: u32) -> Option<u32> {
        self.combine.get(&(slot, a, b)).or_else(|| self.combine.get(&(slot, b, a))).copied()
    }

    /// The jamo a unit is shown as (resolves virtual units).
    pub fn display(&self, code: u32) -> u32 {
        self.virtual_display.get(&code).copied().unwrap_or(code)
    }

    /// The key that `key` may stand in for inside a chord (an opt-in
    /// extension of this project, see docs/DATA_FORMAT.md).
    pub fn chord_alias(&self, key: char) -> Option<char> {
        self.chord_aliases.get(&key).copied()
    }

    /// Abbreviation of a syllable `cho (jung | U+1160) [jong]`.
    pub fn abbreviation(&self, syllable: &[u32]) -> Option<&str> {
        self.abbrevs.get(syllable).map(String::as_str)
    }

    pub fn symbol_transition(&self, state: i32, input: char) -> Option<&SymbolTransition> {
        self.symbol_states.get(&(state, input as u32))
    }

    pub fn symbol_result(&self, state: i32, input: char) -> Option<&str> {
        self.symbol_results.get(&(state, input as u32)).map(String::as_str)
    }

    pub fn abbreviation_count(&self) -> usize {
        self.abbrevs.len()
    }

    pub fn combination_count(&self) -> usize {
        self.combine.len()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::test_layout;

    #[test]
    fn loads_the_shipped_layout() {
        let layout = test_layout();
        assert_eq!(layout.combination_count(), 439);
        assert_eq!(layout.abbreviation_count(), 1363);

        let k = layout.key_action('k', 0, false, false).unwrap();
        assert_eq!(k.action, Action::Unit(Unit { slot: Slot::Cho, code: 0x1100 }));
        let dot = layout.key_action('.', 0, false, false).unwrap();
        assert_eq!(dot.action, Action::Unit(Unit { slot: Slot::Jung, code: 500 }));
        assert_eq!(layout.display(500), 0x1169);
        let j = layout.key_action('J', 0, false, false).unwrap();
        assert_eq!(j.action, Action::Stage(STAGE_ARMED));
        assert_eq!(layout.chord_alias('/'), Some('.'));
        assert_eq!(layout.chord_alias('.'), None);
    }

    #[test]
    fn combines_in_both_orders() {
        let layout = test_layout();
        assert_eq!(layout.combine(Slot::Cho, 0x1100, 0x110B), Some(0x1101));
        assert_eq!(layout.combine(Slot::Cho, 0x110B, 0x1100), Some(0x1101));
        assert_eq!(layout.combine(Slot::Jung, 500, 0x1171), Some(0xD7C0));
        assert_eq!(layout.combine(Slot::Cho, 0x1100, 0x1161), None);
    }

    #[test]
    fn abbreviations() {
        let layout = test_layout();
        assert_eq!(layout.abbreviation(&[0x1100, 0x1160, 0x11A8]), Some("국가"));
    }

    #[test]
    fn rejects_bad_files() {
        assert!(Layout::parse("format\t2\n").is_err());
        assert!(Layout::parse("[keys]\n").is_err());
        assert!(Layout::parse("").is_err());
    }
}
