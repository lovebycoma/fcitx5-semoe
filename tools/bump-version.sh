#!/bin/sh
# SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
# SPDX-License-Identifier: MIT
#
# Set the version in every file that carries it (see "Versions" in AGENTS.md)
# and add a changelog entry to the Debian and Fedora packaging.
# Usage: tools/bump-version.sh VERSION|patch "Changelog entry."
# `patch` means the current version with its last number raised by one.
# Prints the new version. The entry is one short English line.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

if [ $# -ne 2 ] || [ -z "$2" ]; then
    echo "usage: $0 VERSION|patch \"Changelog entry.\"" >&2
    exit 2
fi
ENTRY=$2

OLD=$(sed -n 's/^project(fcitx5-semoe VERSION \([0-9][0-9.]*\) .*/\1/p' CMakeLists.txt)
if [ -z "$OLD" ]; then
    echo "cannot read the current version from CMakeLists.txt" >&2
    exit 1
fi

if [ "$1" = patch ]; then
    NEW=$(echo "$OLD" | awk -F. '{ printf "%d.%d.%d", $1, $2, $3 + 1 }')
else
    NEW=$1
fi
if ! echo "$NEW" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$'; then
    echo "not a version: $NEW" >&2
    exit 2
fi
if [ "$NEW" = "$OLD" ]; then
    echo "the version is already $OLD" >&2
    exit 1
fi

# edit FILE SED_EXPRESSION...: sed in place, and fail if nothing changed.
edit() {
    file=$1
    shift
    sed "$@" "$file" > "$file.new"
    if cmp -s "$file" "$file.new"; then
        rm -f "$file.new"
        echo "nothing to change in $file" >&2
        exit 1
    fi
    cat "$file.new" > "$file"
    rm -f "$file.new"
}

edit CMakeLists.txt -e "s/^\(project(fcitx5-semoe VERSION \)[0-9][0-9.]*/\1$NEW/"
edit Cargo.toml -e "/^\[workspace\.package\]/,/^\[/s/^version = \"[0-9.]*\"/version = \"$NEW\"/"
# The lock file records the version of the workspace's own crates.
edit Cargo.lock -e "/^name = \"semoe-/{n;s/^version = \"[0-9.]*\"/version = \"$NEW\"/;}"
edit packaging/nix/package.nix -e "s/^\(  version = \)\"[0-9.]*\";/\1\"$NEW\";/"
edit packaging/arch/PKGBUILD \
    -e "s/^pkgver=[0-9][0-9.]*\.r/pkgver=$NEW.r/" \
    -e "s/printf \"[0-9][0-9.]*\.r%s/printf \"$NEW.r%s/"
edit packaging/fedora/fcitx5-semoe.spec -e "s/^\(Version: *\)[0-9][0-9.]*$/\1$NEW/"

WHO='fcitx5-semoe contributors'

file=packaging/fedora/fcitx5-semoe.spec
awk -v head="* $(LC_ALL=C date -u '+%a %b %d %Y') $WHO - $NEW-1" -v entry="- $ENTRY" '
    { print }
    /^%changelog$/ { print head; print entry; print "" }
' "$file" > "$file.new"
cat "$file.new" > "$file"
rm -f "$file.new"

file=packaging/debian/changelog
{
    printf 'fcitx5-semoe (%s) unstable; urgency=medium\n\n  * %s\n\n' "$NEW" "$ENTRY"
    printf ' -- %s <fcitx5-semoe@users.noreply.github.com>  %s\n\n' \
        "$WHO" "$(LC_ALL=C date -u '+%a, %d %b %Y %H:%M:%S +0000')"
    cat "$file"
} > "$file.new"
cat "$file.new" > "$file"
rm -f "$file.new"

echo "$NEW"
