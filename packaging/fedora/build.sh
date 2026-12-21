#!/bin/sh
# Builds an RPM from this checkout into build/rpm/RPMS.
# Needs: sudo dnf install rpm-build cargo rust cmake gcc-c++ extra-cmake-modules fcitx5-devel python3
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
top="$root/build/rpm"
version=$(sed -n 's/^Version: *//p' "$root/packaging/fedora/fcitx5-hangul-semoe.spec")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
sh "$root/packaging/source-tree.sh" "$work/fcitx5-hangul-semoe-$version"
mkdir -p "$top/SOURCES"
tar -C "$work" -czf "$top/SOURCES/fcitx5-hangul-semoe-$version.tar.gz" "fcitx5-hangul-semoe-$version"
rpmbuild -bb --define "_topdir $top" "$@" "$root/packaging/fedora/fcitx5-hangul-semoe.spec"
echo
echo "Install with: sudo dnf install $top/RPMS/*/fcitx5-hangul-semoe-$version-*.rpm"
