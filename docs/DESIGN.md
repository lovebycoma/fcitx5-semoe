# Design

## Goals

1. Implement the Semoe keyboard for Fcitx 5 faithfully to the upstream
   Nalgaeset definition (`세모이 (한 번에 모아치기).xml` and
   `세모이 (이어치기 & 중종성 모아치기).xml`) and the development spec
   (`세벌식 모아치기 e 개발 규격.pdf`).
2. Support both input styles described by the spec:
   - **Chord** ("한 번에 모아치기"): every key of a syllable is pressed at once.
     The syllable is finished when all keys are released or when the
     composition timer expires.
   - **Sequential** ("이어치기 & 중종성 모아치기"): three-set typing where the
     medial and final may be entered in any order after the initial.
3. Support the abbreviation dictionary (약어, 1363 entries) and Old Hangul mode.
4. Ship on Arch first, then Debian, Ubuntu, Fedora, FreeBSD, OpenBSD.

## Why a standalone addon and not libhangul

libhangul (and therefore fcitx5-hangul) processes key presses only, combines
jamo in input order, and has no notion of key release, chord timers, or
abbreviation substitution of a composed syllable. The 3beol libhangul fork
ships Semoe 2014-2018 only as sequential keyboards. Retrofitting chords into
libhangul would require changing its public input-context model.

Instead this project has its own small engine written in Rust
(`crates/semoe-core`), a C ABI over it (`crates/semoe-fcitx`, a static
library with the header `include/semoe.h`), and a thin Fcitx 5 addon in C++
(`src/fcitx`) that links the static library. Fcitx's addon API is C++ only,
so the glue stays in C++; everything that decides what is typed is in Rust. It installs as a separate addon (`semoe`), so it
coexists with fcitx5-hangul. libhangul may still be used later for Hanja
conversion (see TODO.md).

## Upstream data model (Nalgaeset)

Both upstream XML files share identical `KeyTable`, `UnitMixTable`,
`VirtualUnitTable`, `HanSubstTable`, `UserCompoTable` and `UserCandiTable`.
They differ only in:

| | Chord | Sequential |
| --- | --- | --- |
| `KeyProgram` (key down/up hooks) | yes, tracks pressed key count `v` | none |
| Automata | `A\|B\|C ? 1 : 0` (stay composing) | state 0/1 (initial) / 2 (medial+final) |
| Timer | 40 ms auto-finish when not in symbol mode; deferred space | none |

Therefore we ship **one data file** and implement the two automata in the engine.

### Key values

Each key value is a Nalgaeset expression. The relevant variables:

| Variable | Meaning | Our model |
| --- | --- | --- |
| `T` | Symbol-extension stage (`100` armed by Shift+J, `101`-`103` stages) | Symbol extension state machine |
| `P` | Caps Lock on: upper-row symbols are typed (Sunarae behaviour) | `capsLock` flag |
| `N&2` | Scroll Lock on: Old Hangul / alternative symbol mode | `oldHangul` toggle (Scroll Lock is not a modifier under X11/Wayland, so this becomes an Fcitx action/hotkey) |
| `H3\|name` | A three-set jamo unit by Nalgaeset name (`_Q` = final ㅇ, `Q_` = initial ㅇ, `EO` = medial ㅓ) | jamo unit |
| `H3\|0x1F40000` | Virtual unit 500, displayed as medial ㅗ | virtual "vowel shift" unit |
| `C1\|n` | Set `T = n` (symbol extension control) | symbol extension control |

The converter evaluates each expression for every combination of
`(T, P, N&2)` and writes the result table, so the engine never parses
Nalgaeset expressions.

### Unit names

Nalgaeset names jamo by the Latin letters of their components:
`G ㄱ, N ㄴ, D ㄷ, R ㄹ, M ㅁ, B ㅂ, S ㅅ, Q ㅇ, J ㅈ, C ㅊ, K ㅋ, T ㅌ, P ㅍ, H ㅎ`
plus Old Hangul letters. An initial is written `X_`, a final `_X`, a medial by
its vowel name (`A_`, `EO`, `YEO`, ...). The converter derives the name of every
Unicode conjoining jamo from its Unicode character name and resolves names
through that table, with a few overrides for medials whose Nalgaeset name
differs from the Unicode name (`EUI` ㅢ, `OI` ㅚ, `OE` ᆀ, `UEO` ㅝ, `F` ㆍ,
`FF` ᆢ, `FI` ᆡ). Chitueum/ceongchieum consonants are written with a `w`
before/after the letter (`wS` ᄼ, `Sw` ᄾ); `V` is yesieung and `X` is
yeorinhieuh.

Verification (2026-12-21, upstream commit `2699191`): all 439 converted
`UnitMix` rules are identical to openwnn-korean's `COMB_SEBUL_SEMOE`, once
virtual unit 500 is identified with openwnn's private `0x11169`, and the key
table matches its `JAMO_SEBUL_SEMOE`. The modern rules of the spec appendix are
asserted in `test/tools/test_nalgaeset2semoe.py`. Some rules exist in one order
only (e.g. `ᅱ + V500`), so the engine tries both orders.

### Special units

- Vowel shift (`.` key) produces virtual unit 500. It shows as ㅗ when alone,
  and has its own combination rules, so that `. + g = ㅑ` while `v + g` does
  not combine (spec section 1).
- Optional second vowel shift (`/` key, `[chord-alias]`, off by default,
  chord mode only). Not in upstream: `.` shares the ring finger with `o` (ㅂ)
  and `l` (ㅈ), so syllables such as 표, 죠, 뺨 need an awkward fingering; with
  the option the little finger can take the shift on `/`. The key joins an
  open chord as the shift if the medial can take it; if it opens a chord, it
  waits for the chord to end and types `/` when no jamo key joined. A `/`
  pressed within the chord timeout of a still-held syllable therefore joins
  that syllable ("가" + `/` → "과").
- Final shift (`;` key) produces final ㅆ. Combined with another final it
  produces the shifted final (e.g. ㅆ + ㄹ = ㅈ).

### Abbreviations

`HanSubst` maps an Old Hangul syllable (initial + medial-or-filler + optional
final) to a word, e.g. `ᄀᅠᆨ → 국가`. While composing, the preedit shows the
abbreviation if the current syllable has one, otherwise the syllable itself.
Only when the syllable is finished is the abbreviation committed, so
intermediate abbreviations can be passed through (`국가 → 공격`) and backspace
returns to the previous one. Abbreviations are disabled in Old Hangul mode.

## Engine (`crates/semoe-core`)

```
Key event (press/release, keysym, keycode, timestamp, modifiers)
  → KeyMapper     : keysym + state → Unit | Symbol | Control
  → Composer      : syllable slots (initial, medial, final) + edit history
                    order-independent combination via data rules
  → InputMode     : Chord (pressed set, all-released / timer flush)
                    Sequential (three-set automaton)
  → Abbreviator   : syllable → abbreviation lookup
  → Result        : commit string, preedit string, "consumed" flag
```

- Time is injected: the engine exposes `deadline()` and `timeout(now)`. The
  Fcitx layer arms an event-loop timer for the deadline.
- Key repeat of an already pressed key is ignored in chord mode.
- Backspace while composing undoes the last unit (`ByUnitStep`), as in the
  upstream `Bksp` settings for the composing state.
- Syllable rendering: modern syllables become precomposed U+AC00 block
  characters; anything else is emitted as a conjoining jamo sequence with
  fillers (U+115F/U+1160) as needed.

### Engine decisions

- Chord mode: a syllable ends when every key of the chord is released, or
  `chordTimeoutMs` after the **last** key press. Keys still held after a timer
  flush belong to no chord; their release is swallowed.
- If a unit cannot be added (slot taken, no combination rule) the current
  syllable is committed and the unit starts a new one, in both modes.
- Sequential mode: an initial after a medial or final starts a new syllable;
  medial and final may come in either order.
- A space pressed while a chord is open joins the chord and is committed after
  the syllable ("- - Space -" → "강 "). In sequential mode space commits and is
  passed through.
- Symbol abbreviations (`[symbol-*]`) are disabled together with syllable
  abbreviations by the `abbreviations` option.
- A key action of kind `char` ends the syllable and goes through the symbol
  state machine; a jamo key commits any pending symbol interim first.

## C ABI (`crates/semoe-fcitx`)

- Opaque handles: `SemoeLayout` (shared, reference-counted; an engine keeps
  its layout alive) and `SemoeEngine` (one per input context).
- Strings returned by an engine stay valid until the next call on that
  engine; the caller copies them.
- Every entry point runs inside `catch_unwind`, so a panic never unwinds into
  C++; it returns an empty result instead.
- The addon links the static library with `--exclude-libs,ALL`, so the Rust
  standard library's symbols are not exported from `libsemoe.so`.

## Fcitx layer (`src/fcitx`)

Modelled on fcitx5-hangul's `engine.cpp`:

- `InputMethodEngineV2` subclass, per-InputContext state via `FactoryFor`.
- Must receive key **release** events (Fcitx delivers them to the engine;
  releases of keys the engine did not consume are passed through).
- Config: input style (chord / sequential), chord timer (20-100 ms, default 40),
  abbreviations on/off, `/` as a second vowel shift, Old Hangul toggle hotkey,
  Caps Lock behaviour.
- Commit on reset/focus-out, like fcitx5-hangul.

## Open questions

- Exact Nalgaeset automatic-timer semantics: we assume the timer restarts on
  every key press and finishes the syllable when it expires (spec: "the
  composition is force-finished even while keys are still held").
- Physical (keycode) vs logical (keysym) key mapping for users on Dvorak or
  Colemak system layouts. Start with keysym (like libhangul), evaluate keycode.
