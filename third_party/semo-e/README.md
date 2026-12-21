# Semoe upstream layout files

Byte-for-byte copies of the Nalgaeset layout definitions of the Semoe keyboard
(세벌식 모아치기 e) by Sinseiki.

- Source: https://github.com/Sinseiki/Semo-e_keyboard
- Commit: `2699191e973d034e2e3a35e96064fb5b87c6ceba`
- License: CC BY-SA 4.0 (see `LICENSES/CC-BY-SA-4.0.txt`). Credit: Sinseiki, ssgi.kr

| File here | Upstream file |
| --- | --- |
| `semoe-chord.xml` | `세모이 (한 번에 모아치기).xml` |
| `semoe-sequential.xml` | `세모이 (이어치기 & 중종성 모아치기).xml` |

Both files share the same key, combination, and abbreviation tables; they only
differ in key-up handling, automata, and timer settings (see docs/DESIGN.md).
The converter reads `semoe-chord.xml`.

To update: copy the new upstream files over these, update the commit above,
regenerate `data/semoe.layout`, and review the diff.
