#!/bin/sh
# SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Pull the latest Semoe layout from upstream, regenerate data/semoe.layout and
# run the data tests. Usage: tools/sync-upstream.sh [REF]   (default: HEAD of
# the default branch). Prints "changed" or "unchanged" as the last line.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEST="$ROOT/third_party/semo-e"
URL=https://github.com/Sinseiki/Semo-e_keyboard
REF=${1:-}

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

git clone --quiet --filter=blob:none "$URL" "$WORK/upstream"
if [ -n "$REF" ]; then
    git -C "$WORK/upstream" checkout --quiet "$REF"
fi
COMMIT=$(git -C "$WORK/upstream" rev-parse HEAD)

OLD=$(cut -d' ' -f2 "$DEST/UPSTREAM")
if [ "$OLD" = "$COMMIT" ]; then
    echo "already at $COMMIT"
    echo unchanged
    exit 0
fi

# Upstream file name -> our file name. If upstream renames a file this fails
# loudly, which is what we want.
cp "$WORK/upstream/세모이 (한 번에 모아치기).xml" "$DEST/semoe-chord.xml"
cp "$WORK/upstream/세모이 (이어치기 & 중종성 모아치기).xml" "$DEST/semoe-sequential.xml"
cp "$WORK/upstream/LICENSE" "$ROOT/LICENSES/CC-BY-SA-4.0.txt"
printf '%s %s\n' "$URL" "$COMMIT" > "$DEST/UPSTREAM"

python3 -I "$ROOT/tools/nalgaeset2semoe.py" "$DEST/semoe-chord.xml" -o "$ROOT/data/semoe.layout"
python3 -I "$ROOT/test/tools/test_nalgaeset2semoe.py" "$ROOT"

echo "updated $OLD -> $COMMIT"
git -C "$WORK/upstream" log --oneline "$OLD..$COMMIT" 2>/dev/null || true
echo changed
