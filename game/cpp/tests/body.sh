#!/bin/bash
# Plays minutes of tennis without drawing and measures the movement: sliding feet, jerks, stretched legs, racquet meeting ball.
cd "$(dirname "$0")/../.." || exit 1
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
export XDG_DATA_HOME=$D
for a in "--surface=0 --opponent=0" "--surface=1 --opponent=2" "--surface=2 --opponent=3"; do (timeout 60 ../tools/godot --headless --path . -- --bot --format=2 $a --play --bodytest 2>&1 | grep -E "${SHOW:-BODY|HANDS}|ERROR|rash" | cut -c1-900 | sed "s/^/[$a] /") & done; wait
