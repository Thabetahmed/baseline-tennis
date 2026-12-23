#!/usr/bin/env bash
# Builds the libraries for the downloads: bin/baseline.dll and bin/libbaseline.release.so. usage: build_release.sh [windows] [linux]
# Needs ../../tools/get.sh release. The bindings are compiled only once (a few minutes each).
cd "$(dirname "$0")" && set -e
. ./bindings.sh
for os in ${@:-windows linux}; do
  bindings "build/$os/bindings" $os template_release -DCMAKE_TOOLCHAIN_FILE="$PWD/$os.cmake"
  [ -f build/$os/game/build.ninja ] || cmake -S . -B build/$os/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$PWD/$os.cmake" \
    -DRELEASE=ON -DBINDINGS="$PWD/build/$os/bindings" > /dev/null
  nice -n 15 ninja -j $J -C build/$os/game
done
