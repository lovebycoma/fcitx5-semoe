# fcitx5-hangul-semoe

[한국어](README.ko.md)

A [Fcitx 5](https://fcitx-im.org) input method for the **Semoe** keyboard
(세벌식 모아치기 e, "Sebeolsik Moachigi e") by
[Sinseiki](https://github.com/Sinseiki/Semo-e_keyboard).

Semoe is a three-set Hangul layout designed for stenography-like typing on an
ordinary keyboard:

- **Chord input** (한 번에 모아치기): press all keys of a syllable at once, in
  any order. The syllable is finished when the keys are released.
- **Sequential input** (이어치기 & 중종성 모아치기): type key by key; the medial
  and final can be entered in any order.
- **Abbreviations**: about 1,300 shorthand entries that expand a single chord
  into a word (for example initial ㄱ + final ㄱ → 국가).

> **Status:** early development. Nothing is usable yet. See [TODO.md](TODO.md).

## Install

### Arch Linux

A `PKGBUILD` will be provided in `packaging/arch/` and on the AUR.

### Other distributions

Debian, Ubuntu, Fedora and FreeBSD packages are planned.

### From source

Requirements: CMake ≥ 3.21, a C++20 compiler, Fcitx 5 development files,
extra-cmake-modules, gettext, Python 3 (only to regenerate layout data).

```sh
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

Then restart Fcitx 5 and add **Hangul (Semoe)** in the Fcitx 5 configuration.

## Development

See [AGENTS.md](AGENTS.md) for conventions and [docs/DESIGN.md](docs/DESIGN.md)
for the architecture.

## License

- Code: [LGPL-2.1-or-later](LICENSES/LGPL-2.1-or-later.txt)
- Layout data (`data/`, `third_party/semo-e/`):
  [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt), derived from the Semoe keyboard
  by Sinseiki (ssgi.kr).

This project is not affiliated with the Semoe author, Fcitx, or libhangul.
