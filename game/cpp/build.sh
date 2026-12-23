#!/usr/bin/env bash
# Builds the game library for this computer. The Godot bindings are compiled only once (a few minutes), after that builds take seconds.
cd "$(dirname "$0")" && set -e
for c in git cmake ninja g++ python3; do command -v $c > /dev/null || miss="$miss $c"; done
[ -z "$miss" ] || { echo "Please install first:$miss"; echo "  Ubuntu, Debian, Mint:  sudo apt install git cmake ninja-build g++ python3"
  echo "  Fedora:                sudo dnf install git cmake ninja-build gcc-c++ python3"; echo "  Arch, SteamOS:         sudo pacman -S git cmake ninja gcc python"; exit 1; }
. ./bindings.sh
bindings build/bindings linux template_debug
[ -f build/game/build.ninja ] || cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release > /dev/null
nice ninja -C build/game
