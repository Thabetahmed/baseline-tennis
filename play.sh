#!/usr/bin/env bash
# Linux: builds the game from the code and starts it. The first time takes a few minutes, after that seconds.
exec "$(dirname "$0")/game/play.sh" "$@"
