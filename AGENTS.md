# AGENTS.md

Guidance for AI agents and human contributors working in this repository.

## Project

`fcitx5-semoe` is a standalone Fcitx 5 input method addon that implements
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
- The exceptions are what users read: [README.md](README.md) and the GitHub
  release notes are written in **Korean only** (no English or other
  translations). Write each README paragraph on one line, without hard wraps.
- Conversation with the maintainer happens in Korean.
- Hangul inside code is allowed only as data (test fixtures, layout data,
  comments showing the jamo a code point represents).

## Commits

- Follow [Conventional Commits](https://www.conventionalcommits.org/):
  `type(scope): summary`. Types: `feat`, `fix`, `docs`, `test`, `build`, `ci`,
  `refactor`, `perf`, `chore`, `style`.
- Suggested scopes: `core`, `fcitx`, `data`, `tools`, `pkg`, `docs`, `test`.
- One logical change per commit. Keep the tree buildable at every commit.
- Never add `Co-Authored-By` or other attribution trailers.
- Update [TODO.md](TODO.md) in the same commit that completes or adds a task.

## Repository layout

```
crates/semoe-core/   Fcitx-independent engine in Rust (unit-tested)
crates/semoe-fcitx/  C ABI over the engine (staticlib + include/semoe.h)
cmake/               CMake module that builds the crates with cargo
src/fcitx/           Fcitx 5 addon glue in C++ (engine, config, metadata)
data/                Generated layout data shipped to users (CC BY-SA 4.0)
tools/               Data converter from Nalgaeset XML and helper scripts
third_party/semo-e/  Pinned upstream Semoe XML used as converter input
test/                Converter and Fcitx integration tests
packaging/<distro>/  Distribution packaging (Arch first)
docs/                Design notes
```

## Build and test

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure   # includes cargo test
```

CMake runs cargo (`--offline --locked`) to build the core into the build
directory. The crates use no external dependencies; keep it that way so
packages build offline with the distribution's Rust (1.75 on Ubuntu 24.04,
the `rust-version` in `Cargo.toml`), and keep `Cargo.lock` at version 3.
While working on the core alone, `cargo test` and
`cargo clippy --all-targets -- -D warnings` are enough.

Regenerate the layout data after touching the converter or upstream XML:

```sh
python3 -I tools/nalgaeset2semoe.py third_party/semo-e/semoe-chord.xml -o data/semoe.layout
```

The generated file is committed; CI/tests check that it is up to date.
The pinned upstream commit lives in `third_party/semo-e/UPSTREAM`. To move to
the latest upstream, run `tools/sync-upstream.sh` (the `sync-upstream` GitHub
workflow does this daily and releases the result, see "Automatic releases").

## Engineering rules

- `crates/semoe-core` must not depend on Fcitx. It takes key events with explicit
  timestamps and returns commit/preedit results, so it can be tested
  deterministically and reused (e.g. by an IBus port).
- The layout behaviour is data-driven: never hard-code layout tables in code.
  Add what the engine needs to the data format and the converter instead.
- Faithfulness to the upstream spec beats cleverness. When the Nalgaeset XML and
  the spec PDF disagree, follow the XML (it is what users run today) and note
  the discrepancy in docs/DESIGN.md.
- Rust 2021 formatted with `cargo fmt` (`rustfmt.toml`), clippy clean.
  Every C ABI function catches panics; the header `crates/semoe-fcitx/include/semoe.h`
  is written by hand and must match `crates/semoe-fcitx/src/lib.rs`.
- C++20, `clang-format` style from `.clang-format`. Python tools use only the
  standard library and must run with `python3 -I`.
- Never copy code from openwnn-korean (Apache-2.0). It may only be used to
  verify that converted data is correct.

## Licensing

- Code: MIT (`LICENSE`). Every source file carries
  `SPDX-License-Identifier: MIT`. Do not copy code from LGPL/GPL projects
  (fcitx5-hangul, libhangul); use them only as references.
- Layout data in `data/` and `third_party/semo-e/`: CC BY-SA 4.0, derived from
  the Semoe keyboard by Sinseiki. Keep attribution (and the ssgi.kr credit
  the author asks for) in README files and package metadata. `data/LICENSE`
  describes the data and ends with the upstream license text;
  `tools/sync-upstream.sh` stops if the upstream license changes.

## Distribution and releases

Packages are distributed only through this repository's GitHub releases
(no AUR or distribution repositories). The README's install lines download
`releases/latest/download/<fixed file name>`, so keep these names stable:

| System | File (built by CI) | Packaging |
| --- | --- | --- |
| Arch, Artix | `fcitx5-semoe-arch-x86_64.pkg.tar.zst` | `packaging/arch/PKGBUILD` |
| Debian 13 | `fcitx5-semoe-debian13-amd64.deb` | `packaging/debian/` |
| Ubuntu 24.04+ | `fcitx5-semoe-ubuntu2404-amd64.deb` | `packaging/debian/` |
| Fedora | `fcitx5-semoe-fedora-x86_64.rpm` | `packaging/fedora/` |
| NixOS | (none: users build the flake) | `flake.nix`, `packaging/nix/` |
| FreeBSD, OpenBSD | (none: users run `install.sh`) | `install.sh` (per-user, no root) |

All of them build from this checkout (`packaging/source-tree.sh` copies the
working tree; the PKGBUILD builds the committed HEAD, or the working tree with
`SEMOE_WORKTREE=1`). A local `makepkg` rewrites `pkgver` in the PKGBUILD;
never commit that change. Keep the build free of distro-specific assumptions
and buildable with fcitx5 5.1.7 (Ubuntu 24.04): guard newer APIs with
`__has_include` or the macros fcitx defines.

`install.sh` builds a checkout (or fetches main) and installs into the home
directory (`SEMOE_ADDON_DIR`, `SEMOE_DATA_DIR`), with a manifest for
`uninstall`. Keep it and everything the build runs POSIX `sh`, and keep the
build working with BSD make and without extra-cmake-modules.

CI (`.github/workflows/build.yml`) runs on main and on pull requests: tests
with ASan/UBSan on Arch, each package built and installed in a clean
container, and the build, tests and `install.sh` on FreeBSD and OpenBSD in a
VM. A release published by hand builds nothing: it attaches the packages of
the passing build of its commit on main, so publish it only after that build
passed (otherwise its run fails; publish it again).

### Versions

The version lives in `CMakeLists.txt` (`project(... VERSION)`),
`packaging/arch/PKGBUILD` (`pkgver` and the prefix in `pkgver()`),
`packaging/debian/changelog`, `packaging/fedora/fcitx5-semoe.spec`
(`Version` and `%changelog`), `packaging/nix/package.nix` (`version`), and
`Cargo.toml` (`workspace.package.version`, repeated in `Cargo.lock`). Bump
them together in one commit, `build: bump version to X.Y.Z`, with a short
English changelog entry in the Debian and Fedora files:
`tools/bump-version.sh X.Y.Z "Entry."` does all of it. When a change adds features or fixes worth a
release, suggest bumping it.

### Release notes

Tag `vX.Y.Z`, title `X.Y.Z`. The body is Korean only: one paragraph per
change, each starting with a bold sentence that says what users get, then
why or how in plain words, issue numbers in the bold sentence (`(#3)`), and
thanks to whoever reported or analysed it. Example:

```
**모아치기 타이머를 설정에서 바꿀 수 있습니다 (#3).** 글쇠를 누르는 간격이 사람마다 달라 40ms에서는 음절이 끊기는 경우가 있었습니다. 이제 설정에서 10~300ms로 정할 수 있습니다. 알려 주신 @someone 님께 감사드립니다.
```

An upstream Semoe data sync gets its own paragraph naming the upstream
commit and what changed in the layout.

### Automatic releases

The `sync-upstream` workflow releases an upstream layout change by itself,
with nobody reviewing it: it commits the regenerated data and a patch version
bump as `github-actions[bot]`, calls the Build workflow on that commit, and
only when everything passed fast-forwards main and publishes the release with
the packages. `tools/release-notes.py` writes the notes in the form above
from the difference between the old and new `data/semoe.layout`; they end
with a paragraph saying that the release is automatic, and mention (with a
compare link, not a description) any other commits on main since the last
release, which ship with it. So keep main releasable, and release by hand
before an unfinished change would otherwise go out this way. When upstream
changed but the layout did not, main only gets the new pinned commit. When a
step fails, nothing is released and the workflow opens a pull request from
`sync/semoe-upstream` instead.

Keep the notes generator in step with the data format
(`docs/DATA_FORMAT.md`) and with the release note rules here.
