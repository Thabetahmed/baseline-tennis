#!/usr/bin/env bash
# Downloads what the project needs into this folder. Nothing gets installed on your system.
#   tools/get.sh            Godot 4.8 (play.sh does this by itself)
#   tools/get.sh release    also the Zig compiler and Godot's export programs, needed by game/package.sh
cd "$(dirname "$0")" && set -e
V=4.8-stable; BUILDS=https://github.com/godotengine/godot-builds/releases/download/$V
trap 'rm -rf .get' EXIT
if [ ! -x godot ]; then
  echo "Downloading Godot 4.8 (67 MB)..."
  mkdir -p .get && curl -fL --progress-bar --retry 3 -o .get/godot.zip $BUILDS/Godot_v${V}_linux.x86_64.zip
  echo "3b56f9fe8f0ea24c9af9ed820d6f7897664aef4aa0fba5fa8cfc2ed6022782bba1a7a1ca69b940e680b0e942b3e154c651db1609c9eb9c96f31f2fad8352193b  .get/godot.zip" | sha512sum -c --quiet
  unzip -qo .get/godot.zip -d .get && mv .get/Godot_v${V}_linux.x86_64 godot && chmod +x godot
fi
[ "$1" = release ] || exit 0
if [ ! -x zig/bin/c++ ]; then
  echo "Downloading the Zig compiler..."
  mkdir -p .get zig/bin && curl -fL --progress-bar --retry 3 -o .get/zig.whl https://files.pythonhosted.org/packages/59/e3/2a34676370a11c36b7cd04ffb2439c1089c0530cf4b01408c77cf7f8d9c3/ziglang-0.17.1-py3-none-manylinux_2_12_x86_64.manylinux2010_x86_64.musllinux_1_1_x86_64.whl
  echo "ea6cc5d87b033cf0aedfbc8f9549a908cae6c50ac31f1698188fa48a74524b54  .get/zig.whl" | sha256sum -c --quiet
  unzip -qo .get/zig.whl -d zig && chmod +x zig/ziglang/zig
fi
for c in cc c++ ar ranlib rc; do # small commands CMake can call
  printf '#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/../ziglang/zig" %s "$@"\n' $c > zig/bin/$c && chmod +x zig/bin/$c
done
if [ ! -s templates/windows_release_x86_64.exe ] || [ ! -s templates/linux_release.x86_64 ]; then
  echo "Downloading Godot's export programs (only the two needed, about 70 MB)..."
  mkdir -p templates && python3 zipget.py $BUILDS/Godot_v${V}_export_templates.tpz templates templates/windows_release_x86_64.exe templates/linux_release.x86_64
fi
