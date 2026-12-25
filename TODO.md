# TODO

Legend: `[x]` done, `[ ]` open, `[~]` in progress. Keep this file updated in the
same commit that changes the state of a task.

## 0. Project setup

- [x] AGENTS.md, design notes, TODO list
- [x] README.md (Korean)
- [x] Licenses (MIT for code, CC BY-SA 4.0 for data)
- [x] Pin upstream Semoe XML in `third_party/semo-e/`
- [x] `.clang-format`, `.gitignore`
- [x] CMake skeleton

## 1. Layout data

- [x] Nalgaeset unit-name table derived from Unicode jamo names
- [x] Converter `tools/nalgaeset2semoe.py`
  - [x] Key table: evaluate expressions for every (T, CapsLock, ScrollLock)
  - [x] Unit combination rules (`UnitMixTable`), incl. virtual unit 500
  - [x] Abbreviations (`HanSubstTable`)
  - [x] Symbol extension state machine (`UserCompoTable`)
  - [x] Candidate table (`UserCandiTable`)
- [x] Cross-check combinations against openwnn-korean `COMB_SEBUL_SEMOE`
- [x] Cross-check modern combination rules against the spec appendix
- [x] Test that `data/semoe.layout` is up to date with the converter

## 2. Core engine (`crates/semoe-core`)

- [x] Layout data loader
- [x] Jamo utilities: classification, syllable rendering (precomposed or
      conjoining sequence with fillers)
- [x] Composer: slots, order-independent combination, unit-step undo
- [x] Sequential mode automaton (initial / medial+final states)
- [x] Chord mode: pressed-key tracking, all-released flush, timer flush,
      key-repeat suppression, deferred space ("- - Space -" → "강 ")
- [x] Abbreviation lookup in preedit and on commit
- [x] Caps Lock upper-row symbols
- [x] Old Hangul mode (number row jamo, abbreviations off)
- [x] Symbol extension (Shift+J, then Shift+K/L/; for stages 1-3)
- [x] Optional chord alias: `/` as a second vowel shift (not in upstream)
- [x] Unit tests for each of the above, including spec examples
- [x] Port the core from C++ to Rust behind a C ABI, built by CMake via cargo
- [x] Check the 1.75 minimum Rust version in CI (Ubuntu 24.04 package build)
- [ ] Verify chord timer semantics against Nalgaeset on Windows (from last
      press vs. from first press) and tune the default
- [ ] Symbol-compose behaviour on Backspace and on unknown follow-up keys:
      compare with Nalgaeset

## 3. Fcitx 5 addon (`src/fcitx`)

- [x] Engine skeleton (`InputMethodEngineV2`, per-IC state)
- [x] Key press/release handling and pass-through of unconsumed events
- [x] Chord timer via Fcitx event loop
- [x] Preedit/commit, reset and focus-out behaviour
- [x] Configuration: input style, timer, abbreviations, Old Hangul hotkey
- [x] Status area action for Old Hangul mode
- [x] Addon/IM metadata
- [ ] Own icon (currently borrows `fcitx-hangul`), AppStream metainfo
- [x] Test with Fcitx testfrontend (`Fcitx5::Module::TestFrontend`)
- [ ] Manual test on X11 and Wayland (GTK, Qt, terminal); in particular check
      that every frontend delivers key release events (chord mode relies on
      them; the timer is only a fallback)
- [ ] Translations of the configuration UI (gettext domain is registered)

## 4. Packaging and distribution

Distribution is through this repository's GitHub releases only (no AUR).

- [x] Arch Linux PKGBUILD that builds this checkout
- [x] Debian 13 and Ubuntu 24.04 packaging (`packaging/debian/`)
- [x] Fedora packaging (`packaging/fedora/`)
- [x] CI: tests (ASan/UBSan) and every package built and installed in a clean
      container; a published release attaches the packages of its commit
- [x] First CI run on GitHub: verify the Debian, Ubuntu and Fedora builds
- [ ] First release (v0.1.0) once the repository is public
- [x] FreeBSD and OpenBSD: per-user `install.sh`, built and tested in a VM
      in CI
- [ ] Try the addon on a real FreeBSD or OpenBSD desktop (key release events
      in particular); CI only builds, tests and installs it in a VM
- [x] Nix flake (`flake.nix`, `packaging/nix/package.nix`, built in CI)
- [ ] Try the Nix package on a NixOS machine
- [x] Upstream sync workflow: scheduled GitHub Action that pulls the latest
      Semo-e_keyboard, regenerates `data/semoe.layout`, builds, runs tests,
      and opens a pull request when the data changed
- [x] Automatic release of an upstream sync: the workflow bumps the patch
      version, runs the whole build, pushes to main and publishes the release
      with generated Korean notes (a pull request only when that fails)
- [ ] Watch the first automatic release (the workflow cannot be run end to
      end without publishing one)

## 5. Later / nice to have

- [ ] Hanja conversion via libhangul
- [ ] Candidate list from `UserCandiTable` (e.g. 가가 → 가가호호)
- [ ] Physical keycode mapping option for Dvorak/Colemak system layouts
- [ ] Other Semoe variants (direct-type 직결식, two-set hybrids)
