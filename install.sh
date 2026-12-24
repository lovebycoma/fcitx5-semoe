#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Installs fcitx5-semoe for the current user only, or removes it again.
# Nothing outside your home directory is touched, and no fcitx5 or system
# setting is changed. Every installed file is listed in a manifest so
# uninstalling removes exactly what was added.
#
# This is how FreeBSD and OpenBSD install it (there is no package for them);
# it works on Linux too. Run it from a checkout, or straight from the internet:
#   fetch -o - https://raw.githubusercontent.com/lovebycoma/fcitx5-semoe/main/install.sh | sh
# Then it fetches the source with git into ~/.cache/fcitx5-semoe/src, and
# later runs update it.
set -eu

REPO="${SEMOE_REPO:-https://github.com/lovebycoma/fcitx5-semoe.git}"
BRANCH="${SEMOE_BRANCH:-main}"
PREFIX="${PREFIX:-$HOME/.local}"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
CACHE="${XDG_CACHE_HOME:-$HOME/.cache}/fcitx5-semoe"
LIBDIR="$PREFIX/lib/fcitx5-semoe"
MANIFEST="$LIBDIR/install-manifest"

usage() {
    cat <<USAGE
Usage: install.sh [install|uninstall] [--purge]

  install     Build and install into $PREFIX (default); also updates
  uninstall   Remove every installed file
  --purge     With uninstall: also delete the settings

From the internet, pass arguments after -s --:
  ... install.sh | sh -s -- uninstall

Set PREFIX to install elsewhere, e.g. PREFIX=~/apps sh install.sh
USAGE
}

# The command that installs what building needs, for this system.
deps_command() {
    case "$(uname -s)" in
        FreeBSD)
            echo "pkg install git rust cmake fcitx5"
            return ;;
        OpenBSD)
            echo "pkg_add git rust cmake fcitx"
            return ;;
    esac
    ids=""
    if [ -r /etc/os-release ]; then
        ids=$(. /etc/os-release && echo "${ID:-} ${ID_LIKE:-}")
    fi
    case " $ids " in
        *" arch "*|*" artix "*)
            echo "sudo pacman -S --needed git rust cmake fcitx5" ;;
        *" fedora "*|*" rhel "*)
            echo "sudo dnf install git cargo rust cmake gcc-c++ make fcitx5-devel" ;;
        *" debian "*|*" ubuntu "*)
            echo "sudo apt install git build-essential cargo cmake libfcitx5core-dev" ;;
        *)
            echo "install git, Rust 1.75 or newer, cmake, a C++ compiler, and fcitx5's development files" ;;
    esac
}

need() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "$1 is missing. To build fcitx5-semoe: $(deps_command)" >&2
        exit 1
    fi
}

# Uses the checkout this script is in, or fetches the source.
enter_source() {
    here=$(dirname "$0")
    if [ -f "$here/Cargo.toml" ] && [ -d "$here/crates/semoe-core" ]; then
        cd "$here"
        return
    fi
    need git
    if [ -d "$CACHE/src/.git" ]; then
        echo "Updating the source in $CACHE/src"
        git -C "$CACHE/src" fetch --depth 1 origin "$BRANCH"
        git -C "$CACHE/src" reset --hard --quiet FETCH_HEAD
    else
        echo "Fetching the source into $CACHE/src"
        mkdir -p "$CACHE"
        git clone --depth 1 --branch "$BRANCH" "$REPO" "$CACHE/src"
    fi
    cd "$CACHE/src"
}

do_install() {
    enter_source
    need cargo
    need cmake
    need c++
    build="build/user"
    # The tests load the addon from the build directory, which a per-user
    # build cannot do: its addon file names the installed library.
    cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DENABLE_TEST=OFF \
        -DSEMOE_ADDON_DIR="$LIBDIR" -DSEMOE_DATA_DIR="$DATA_HOME/fcitx5" >/dev/null \
        || { echo "cmake failed. To build fcitx5-semoe: $(deps_command)" >&2; exit 1; }
    cmake --build "$build"
    cmake --install "$build" >/dev/null

    # cmake lists what it installed; keep the list for uninstalling.
    mkdir -p "$LIBDIR"
    cp "$build/install_manifest.txt" "$MANIFEST.new"
    echo >> "$MANIFEST.new"
    mv "$MANIFEST.new" "$MANIFEST"

    echo
    echo "Installed for this user. Files are listed in $MANIFEST."
    echo "Restart fcitx5 to load the addon, e.g. log out and back in, or run: fcitx5 -rd"
    echo "Then add \"Hangul - Semoe\" to the input methods in the fcitx5 settings."
}

do_uninstall() {
    purge="$1"
    if [ -f "$MANIFEST" ]; then
        while IFS= read -r file; do
            [ -n "$file" ] && rm -f "$file" && echo "removed $file"
        done < "$MANIFEST"
        rm -f "$MANIFEST"
        rmdir "$LIBDIR" "$DATA_HOME/fcitx5/semoe" "$DATA_HOME/fcitx5/addon" \
            "$DATA_HOME/fcitx5/inputmethod" 2>/dev/null || true
    else
        echo "No install found in $PREFIX."
    fi
    # The fetched source and build files.
    [ -e "$CACHE" ] && rm -rf "$CACHE" && echo "removed $CACHE"
    conf="${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf/semoe.conf"
    if [ "$purge" = 1 ]; then
        [ -e "$conf" ] && rm -f "$conf" && echo "removed $conf"
    else
        echo "Settings were kept. Remove them too with the uninstall --purge option."
    fi
    echo "Restart fcitx5 to unload the addon."
}

# Everything runs from here, so a download cut short runs nothing.
main() {
    action=install
    purge=0
    for arg in "$@"; do
        case "$arg" in
            install|uninstall) action="$arg" ;;
            --purge) purge=1 ;;
            -h|--help) usage; exit 0 ;;
            *) usage; exit 1 ;;
        esac
    done
    case "$action" in
        install) do_install ;;
        uninstall) do_uninstall "$purge" ;;
    esac
}

main "$@"
