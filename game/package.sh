#!/usr/bin/env bash
# Makes the downloads to give to friends: ../dist/BaselineTennis-Windows.zip and BaselineTennis-Linux.zip
# Everyone in an online match needs a package made from the same version of the code.
cd "$(dirname "$0")" && set -e
../tools/get.sh release
G=../tools/godot; D="$(cd .. && pwd)/dist"; mkdir -p "$D"
sed "s|@TOOLS@|$(cd ../tools && pwd)|" export_presets.in > export_presets.cfg # the engine wants full paths here
./cpp/build.sh > /dev/null && ./cpp/build_release.sh > /dev/null
[ -d .godot/imported ] || "$G" --headless --import > /dev/null 2>&1
W="$D/.work"; rm -rf "$W"; mkdir -p "$W"; trap 'rm -rf "$W"' EXIT
pack() { # platform, program name
  local o="$W/$1/BaselineTennis"; mkdir -p "$o"
  "$G" --headless --path . --export-release "$1" "$o/$2" 2>&1 | grep -iE '^ERROR|SCRIPT ERROR' || true
  [ -s "$o/$2" ] && [ -s "$o/BaselineTennis.pck" ] || { echo "The $1 package failed"; exit 1; }
  cp friends.txt "$o/HOW TO PLAY.txt"; mkdir "$o/licenses"; cp licenses/*.txt "$o/licenses"; cp fonts/OFL.txt "$o/licenses/Barlow Condensed license.txt"
  rm -f "$D/BaselineTennis-$1.zip"; (cd "$W/$1" && zip -qr9 "$D/BaselineTennis-$1.zip" BaselineTennis)
}
pack Windows BaselineTennis.exe
pack Linux BaselineTennis.x86_64
ls -la "$D"
