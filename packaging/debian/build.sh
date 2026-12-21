#!/bin/sh
# Builds a .deb from this checkout into build/deb.
# Needs: sudo apt install build-essential debhelper cargo rustc cmake extra-cmake-modules libfcitx5core-dev fcitx5-modules-dev
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
out="$root/build/deb"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
sh "$root/packaging/source-tree.sh" "$work/fcitx5-hangul-semoe"
rm -rf "$work/fcitx5-hangul-semoe/packaging/arch"
cp -r "$root/packaging/debian" "$work/fcitx5-hangul-semoe/debian"
rm -f "$work/fcitx5-hangul-semoe/debian/build.sh"
(cd "$work/fcitx5-hangul-semoe" && dpkg-buildpackage -b -us -uc "$@")
mkdir -p "$out"
mv "$work"/*.deb "$out/"
echo
echo "Install with: sudo apt install $out/fcitx5-hangul-semoe_*.deb"
