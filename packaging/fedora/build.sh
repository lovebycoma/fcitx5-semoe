#!/bin/sh
# Builds an RPM from this checkout into build/rpm/RPMS.
# Needs: sudo dnf install rpm-build cargo rust cmake gcc-c++ extra-cmake-modules fcitx5 fcitx5-devel python3
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
top="$root/build/rpm"
version=$(sed -n 's/^Version: *//p' "$root/packaging/fedora/fcitx5-semoe.spec")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
sh "$root/packaging/source-tree.sh" "$work/fcitx5-semoe-$version"
mkdir -p "$top/SOURCES"
tar -C "$work" -czf "$top/SOURCES/fcitx5-semoe-$version.tar.gz" "fcitx5-semoe-$version"
rpmbuild -bb --define "_topdir $top" "$@" "$root/packaging/fedora/fcitx5-semoe.spec"
echo
echo "Install with: sudo dnf install $top/RPMS/*/fcitx5-semoe-$version-*.rpm"
