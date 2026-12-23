# Developer guide

How Baseline Tennis works inside. To download, play or build it, see the [main README](../README.md). All commands here are run from this folder.

    ./play.sh

## Online play

How it connects: the two games find each other through [ntfy.sh](https://ntfy.sh), a free public message service. It only carries
your two internet addresses, encrypted with a key made from the invitation code. After that the games talk directly to each other (UDP, port 27315 if free),
so there is no server to rent and no account. Both PCs run the same simulation and only send key presses; a late key press is
corrected by replaying the last moments (rollback), so your own player always reacts at once.

### Same network or VPN

Under the invitation code the game also shows an address. On the same Wi-Fi your friend can type that instead of the code, and it works without internet.
Some phone hotspots and company routers block direct connections. Then try another network, or both install a VPN such as Tailscale and use its address.

## Graphics

On battery a laptop's graphics card gets only a fraction of its power, so plug the charger in for the best picture and frame rate.
The menu lets you choose the time of day: afternoon, sunset or night session.
The game lowers its graphics level by itself when it can't keep up, and raises it again when there is room.
F9 sets the level by hand and turns the automatic choice off. Delete `settings.cfg` in the game's user folder to turn it back on.

## Layout

- `cpp/core/` the whole match as plain C++ with no engine code: ball physics, shot solver, movement, rules, AI
- `cpp/view/` the Godot side:
  - `game` match flow, cameras, replays, quality levels
  - `movement` running, steps and slides: picks the moment of real motion capture that best fits what the player does next, keeps feet planted
  - `strokes` the key poses of every stroke and the serve, timed so the racquet meets the ball
  - `athlete` puts legs, stroke, reach and gaze together into one body pose, `rig` solves the bones for it
    - Hands: the racquet follows the hand, never the other way round. `Athlete::arm_path` works out elbow and wrist for every stroke once at the start, within what a real wrist can do; near the ball a short search puts the sweet spot on it. The free hand holds the throat, lets go, balances and catches the racquet again, always around the body and never through it.
  - `online` invitation codes, finding the friend, the connection (`cpp/core/net` holds the rollback)
  - `stadium` court, stands, sky and light, officials; `crowd` the spectators; `painter` scoreboards, ads and court lettering
  - `hud` menus and score, `sfx` everything you hear
- `cpp/tests/` physics and rules tests, and a match simulator for balancing
- `models/`, `textures/` made by the scripts in `../art` from free sources, which `../art/fetch_people.sh` and `../art/fetch_mocap.sh` download into `../assets_src`
- `shaders/`, `fonts/` (Barlow Condensed, SIL Open Font License)

## Working on it

    cpp/quick.sh                      # build and run the core tests (seconds, no engine)
    cpp/stats.sh 10                   # play full sets at high speed and print the statistics
    cpp/build.sh                      # rebuild the game library (Windows: cpp\build.bat)
    cpp/build_release.sh              # the libraries for the downloads, built with Zig: Windows from Linux, and Linux for older systems
    ../tools/godot --headless --path . -- --selftest   # drives the game with real key presses
    cpp/tests/body.sh                 # measures the movement: sliding feet, jerks, distance from racquet to ball, wrists at their limit, hands turning too fast or inside the body
    cpp/tests/online.sh code          # two copies of the game play each other (also: address, lan, live, crash, leave, wrong)
    ./package.sh                      # the downloads for Windows and Linux, in ../dist (both sides of an online match need the same version)
    cpp/capture.sh /tmp/shots --bot --play --count=4   # screenshots without opening a window

Switches after `--`: `--surface=0..2`, `--time=0..2`, `--opponent=0..3`, `--quality=0..3`, `--replay=0..2` (replay every point; 9 shows the winner's close-up),
`--strip=1..9` with `--strip-who`, `--strip-side` (pictures one stroke step by step; 20 running, 21 waiting, 22 between points, 23 before serving, 24 before returning), `--strip-close` (the same, close up on body and hands), `--speed=N`, `--intro`, `--bot` (the computer plays your side), `--profile` (prints the graphics cost of each part), and `--play` last to skip the menu.

For filming: `--seed=N` plays the same match every time (and hides the key hints), `--from=SECONDS` joins it later, `--tv=1..4` films it from other cameras (behind you, beside the court, facing you, from above),
`--tour` walks through the menu first, and `--scout=N` with `--headless` lists the points of a match so good ones are easy to find. Godot's `--fixed-fps 60 --write-movie file.avi` (before the `--`) then saves it as a video. The video gets the project's window size (1280x720), whatever `--resolution` says; for Full HD put `window/size/window_width_override=1920` and `window/size/window_height_override=1080` under `[display]` in an `override.cfg` beside `project.godot`, and delete it afterwards.

    ../art/fetch_people.sh                  # first: download the free sources (300 MB, needs numpy and Pillow for the scripts below)
    python3 ../art/people.py you marrow     # rebuild some of the people (no names: all of them)
    python3 ../art/textures.py kits         # rebuild kits, copies, skies or courts
    ../art/fetch_mocap.sh && python3 ../art/motion.py   # rebuild models/motion.bin from the motion capture

Tuning lives in the tables at the top of the hitting code in `cpp/core/sim.cpp` and in the roster in `cpp/core/ai.cpp`.

## Credits

See the [main README](../README.md#credits) and the texts in `licenses/`.
