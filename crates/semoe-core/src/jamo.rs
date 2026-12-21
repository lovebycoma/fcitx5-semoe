// SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
// SPDX-License-Identifier: MIT

//! Hangul jamo helpers: classification and syllable rendering.

pub const CHOSEONG_FILLER: char = '\u{115F}';
pub const JUNGSEONG_FILLER: char = '\u{1160}';

/// The three positions of a syllable.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Slot {
    Cho,
    Jung,
    Jong,
}

pub fn is_modern_cho(c: u32) -> bool {
    (0x1100..=0x1112).contains(&c)
}

pub fn is_modern_jung(c: u32) -> bool {
    (0x1161..=0x1175).contains(&c)
}

pub fn is_modern_jong(c: u32) -> bool {
    (0x11A8..=0x11C2).contains(&c)
}

// Compatibility jamo for modern initials U+1100..U+1112.
const CHO_COMPAT: [u16; 19] = [
    0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145, 0x3146, 0x3147,
    0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E,
];

// Compatibility jamo for modern finals U+11A8..U+11C2.
const JONG_COMPAT: [u16; 27] = [
    0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139, 0x313A, 0x313B, 0x313C, 0x313D,
    0x313E, 0x313F, 0x3140, 0x3141, 0x3142, 0x3144, 0x3145, 0x3146, 0x3147, 0x3148, 0x314A, 0x314B,
    0x314C, 0x314D, 0x314E,
];

// Old Hangul jamo that have a compatibility form.
const OLD_COMPAT: [(u32, u16); 29] = [
    (0x1114, 0x3165),
    (0x1115, 0x3166),
    (0x111C, 0x316E),
    (0x111D, 0x3171),
    (0x111E, 0x3172),
    (0x1120, 0x3173),
    (0x1122, 0x3174),
    (0x1123, 0x3175),
    (0x1127, 0x3176),
    (0x1129, 0x3177),
    (0x112B, 0x3178),
    (0x112C, 0x3179),
    (0x112D, 0x317A),
    (0x112E, 0x317B),
    (0x112F, 0x317C),
    (0x1132, 0x317D),
    (0x1136, 0x317E),
    (0x1140, 0x317F),
    (0x1147, 0x3180),
    (0x114C, 0x3181),
    (0x1157, 0x3184),
    (0x1159, 0x3186),
    (0x1184, 0x3187),
    (0x1185, 0x3188),
    (0x1188, 0x3189),
    (0x1191, 0x318A),
    (0x1192, 0x318B),
    (0x1194, 0x318C),
    (0x119E, 0x318D),
];

/// Compatibility jamo (U+3131..U+318E) for a conjoining jamo, if there is one.
pub fn to_compatibility_jamo(c: u32) -> Option<char> {
    let compat = if is_modern_cho(c) {
        u32::from(CHO_COMPAT[(c - 0x1100) as usize])
    } else if is_modern_jung(c) {
        0x314F + (c - 0x1161)
    } else if is_modern_jong(c) {
        u32::from(JONG_COMPAT[(c - 0x11A8) as usize])
    } else {
        u32::from(OLD_COMPAT.iter().find(|(jamo, _)| *jamo == c)?.1)
    };
    char::from_u32(compat)
}

fn push(out: &mut String, c: u32) {
    out.push(char::from_u32(c).unwrap_or('\u{FFFD}'));
}

/// Render a syllable given as conjoining jamo (0 = absent).
///
/// - A modern initial and medial (and modern final) become one precomposed
///   syllable.
/// - A single jamo with a compatibility form becomes that form.
/// - Anything else becomes a conjoining sequence with fillers.
pub fn render_syllable(cho: u32, jung: u32, jong: u32) -> String {
    let mut out = String::new();
    if is_modern_cho(cho) && is_modern_jung(jung) && (jong == 0 || is_modern_jong(jong)) {
        let mut index = (cho - 0x1100) * 588 + (jung - 0x1161) * 28;
        if jong != 0 {
            index += jong - 0x11A7;
        }
        push(&mut out, 0xAC00 + index);
        return out;
    }
    let present = [cho, jung, jong].iter().filter(|&&c| c != 0).count();
    if present == 0 {
        return out;
    }
    if present == 1 {
        let single = [cho, jung, jong].into_iter().find(|&c| c != 0).unwrap_or(0);
        if let Some(compat) = to_compatibility_jamo(single) {
            out.push(compat);
            return out;
        }
    }
    push(&mut out, if cho != 0 { cho } else { CHOSEONG_FILLER as u32 });
    push(&mut out, if jung != 0 { jung } else { JUNGSEONG_FILLER as u32 });
    if jong != 0 {
        push(&mut out, jong);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn precomposed() {
        assert_eq!(render_syllable(0x1100, 0x1161, 0x11AB), "간");
        assert_eq!(render_syllable(0x1112, 0x1175, 0), "히");
    }

    #[test]
    fn single_jamo_use_compatibility_forms() {
        assert_eq!(render_syllable(0x1100, 0, 0), "ㄱ");
        assert_eq!(render_syllable(0, 0x1161, 0), "ㅏ");
        assert_eq!(render_syllable(0, 0, 0x11BB), "ㅆ");
        assert_eq!(render_syllable(0x1140, 0, 0), "ㅿ");
        assert_eq!(render_syllable(0, 0, 0), "");
    }

    #[test]
    fn others_use_conjoining_sequences() {
        assert_eq!(render_syllable(0x1100, 0, 0x11A8), "\u{1100}\u{1160}\u{11A8}");
        assert_eq!(render_syllable(0x1100, 0x119E, 0), "\u{1100}\u{119E}");
        assert_eq!(render_syllable(0, 0x1161, 0x11AB), "\u{115F}\u{1161}\u{11AB}");
        assert_eq!(render_syllable(0x113C, 0, 0), "\u{113C}\u{1160}");
    }
}
