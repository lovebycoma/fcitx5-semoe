# Semoe upstream layout files

Byte-for-byte copies of the Nalgaeset layout definitions of the Semoe keyboard
(세벌식 모아치기 e) by Sinseiki.

- Source: https://github.com/Sinseiki/Semo-e_keyboard
- Commit: see `UPSTREAM` (`<url> <commit>`; the converter writes it into the data header)
- License: CC BY-SA 4.0 (see `LICENSES/CC-BY-SA-4.0.txt`). Credit: Sinseiki, ssgi.kr

| File here | Upstream file |
| --- | --- |
| `semoe-chord.xml` | `세모이 (한 번에 모아치기).xml` |
| `semoe-sequential.xml` | `세모이 (이어치기 & 중종성 모아치기).xml` |

Both files share the same key, combination, and abbreviation tables; they only
differ in key-up handling, automata, and timer settings (see docs/DESIGN.md).
The converter reads `semoe-chord.xml`.

To update, run `tools/sync-upstream.sh` (the `sync-upstream` GitHub workflow
does this daily and releases a new version when the layout changed).
