#!/usr/bin/env bash
# Gets Godot and builds the C++ code if needed, then starts the game.
cd "$(dirname "$0")" || exit 1
GODOT="${GODOT:-../tools/godot}"
command -v "$GODOT" > /dev/null || ../tools/get.sh || exit 1
if [ ! -f bin/libbaseline.so ] || [ -n "$(find cpp/core cpp/view -newer bin/libbaseline.so -name '*.[ch]*' | head -1)" ]; then
  echo "Building..."
  ./cpp/build.sh || exit 1
fi
if [ ! -d .godot/imported ]; then
  echo "Preparing the models and textures (first time only)..."
  "$GODOT" --headless --import > /dev/null 2>&1
fi
exec "$GODOT" --path . "$@"
