#!/usr/bin/env bash
# Runs the game on an invisible display and saves screenshots. usage: capture.sh OUTDIR [game switches]
out=$1; shift; mkdir -p "$out"; cd "$(dirname "$0")/.."
sock=baseline-$$; W=${CAP_W:-1280}; H=${CAP_H:-720}
cat > "$out/run.sh" <<R
#!/usr/bin/env bash
timeout ${CAP_TIME:-40} "$PWD/../tools/godot" --path "$PWD" --windowed --borderless --resolution ${W}x${H} --accessibility disabled --disable-vsync --audio-driver Dummy ${CAP_ARGS:-} -- --shots="$out" $* > "$out/log.txt" 2>&1
R
chmod +x "$out/run.sh"
timeout $((${CAP_TIME:-40} + 8)) dbus-run-session kwin_wayland --virtual --width $W --height $H --xwayland --no-lockscreen --no-global-shortcuts --socket "$sock" --exit-with-session "$out/run.sh" > "$out/kwin.txt" 2>&1
