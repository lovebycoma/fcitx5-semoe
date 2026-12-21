# AGENTS.md

Guidance for AI agents and human contributors working in this repository.

## Project

`fcitx5-hangul-semoe` is a standalone Fcitx 5 input method addon that implements
the **Semoe** keyboard (세벌식 모아치기 e, "Sebeolsik Moachigi e") designed by
Sinseiki. Semoe is a three-set (sebeolsik) Hangul layout that can be typed both
sequentially and as chords (all keys of a syllable pressed at once), with an
abbreviation (shorthand) dictionary built on top of Old Hangul jamo
combinations.

Upstream references (read-only, never vendored as code):

| Reference | Why it matters |
| --- | --- |
| https://github.com/Sinseiki/Semo-e_keyboard | The layout itself: Nalgaeset XML files and the development spec PDF |
| https://github.com/fcitx/fcitx5-hangul | Structure and conventions of a Fcitx 5 Hangul addon |
| https://gitlab.com/3beol/libhangul | libhangul fork with older sequential Semoe layouts (2014-2018) |
| https://github.com/Sinseiki/openwnn-korean | Android reference implementation (Apache-2.0); use only for cross-checking data |

See [docs/DESIGN.md](docs/DESIGN.md) for the architecture and
[TODO.md](TODO.md) for the work plan.

## Language rules

- All code, comments, commit messages, issues, and documentation are written in
  **English**.
- The single exception is [README.md](README.md), which is written in
  **Korean** (the user-facing project page). There is no English README.
- Conversation with the maintainer happens in Korean.
- Hangul inside code is allowed only as data (test fixtures, layout data,
  comments showing the jamo a code point represents).

## Commits

- Follow [Conventional Commits](https://www.conventionalcommits.org/):
  `type(scope): summary`. Types: `feat`, `fix`, `docs`, `test`, `build`, `ci`,
  `refactor`, `perf`, `chore`, `style`.
- Suggested scopes: `core`, `fcitx`, `data`, `tools`, `pkg`, `docs`, `test`.
- One logical change per commit. Keep the tree buildable at every commit.
- Update [TODO.md](TODO.md) in the same commit that completes or adds a task.

## Repository layout

```
src/core/            Fcitx-independent engine (static library, unit-tested)
src/fcitx/           Fcitx 5 addon glue (engine, config, addon metadata)
data/                Generated layout data shipped to users (CC BY-SA 4.0)
tools/               Data converter from Nalgaeset XML and helper scripts
third_party/semo-e/  Pinned upstream Semoe XML used as converter input
test/                Unit tests for the core and data
packaging/<distro>/  Distribution packaging (Arch first)
docs/                Design notes
```

## Build and test

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Regenerate the layout data after touching the converter or upstream XML:

```sh
python3 -I tools/nalgaeset2semoe.py third_party/semo-e/semoe-chord.xml -o data/semoe.layout
```

The generated file is committed; CI/tests check that it is up to date.
The pinned upstream commit lives in `third_party/semo-e/UPSTREAM`. To move to
the latest upstream, run `tools/sync-upstream.sh` (the `sync-upstream` GitHub
workflow does this daily and opens a pull request).

## Engineering rules

- `src/core` must not depend on Fcitx. It takes key events with explicit
  timestamps and returns commit/preedit results, so it can be tested
  deterministically and reused (e.g. by an IBus port).
- The layout behaviour is data-driven: never hard-code layout tables in C++.
  Add what the engine needs to the data format and the converter instead.
- Faithfulness to the upstream spec beats cleverness. When the Nalgaeset XML and
  the spec PDF disagree, follow the XML (it is what users run today) and note
  the discrepancy in docs/DESIGN.md.
- C++20, `clang-format` style from `.clang-format`. Python tools use only the
  standard library and must run with `python3 -I`.
- Never copy code from openwnn-korean (Apache-2.0). It may only be used to
  verify that converted data is correct.

## Licensing

- Code: LGPL-2.1-or-later (same as fcitx5-hangul and libhangul).
- Layout data in `data/` and `third_party/semo-e/`: CC BY-SA 4.0, derived from
  the Semoe keyboard by Sinseiki. Keep attribution (and the ssgi.kr credit
  the author asks for) in README files and package metadata.

## Distribution

Targets: Arch Linux, Debian, Ubuntu, Fedora, FreeBSD. **Arch comes first**;
the others are tracked in TODO.md and must not block Arch work. Keep the build
free of distro-specific assumptions (use GNUInstallDirs, find Fcitx via CMake
config packages).
