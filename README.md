<div align="center">

# 🎾 Baseline Tennis

**A 3D tennis game where every ball is real physics and every miss is yours.**
Free for Windows and Linux. Play the computer, or a friend over the internet.

[![Stars](https://img.shields.io/github/stars/Thabetahmed/baseline-tennis?style=for-the-badge&logo=github&label=Star&color=d1fa38)](https://github.com/Thabetahmed/baseline-tennis/stargazers)
[![Release](https://img.shields.io/github/v/release/Thabetahmed/baseline-tennis?style=for-the-badge&label=Download&color=2d6cdf)](https://github.com/Thabetahmed/baseline-tennis/releases/latest)
[![Build](https://img.shields.io/github/actions/workflow/status/Thabetahmed/baseline-tennis/build.yml?branch=main&style=for-the-badge&label=Build)](https://github.com/Thabetahmed/baseline-tennis/actions/workflows/build.yml)
[![Godot 4.8](https://img.shields.io/badge/Godot-4.8-478cbf?style=for-the-badge&logo=godotengine&logoColor=white)](https://godotengine.org)

### ⭐ Like it? [Star the repo](https://github.com/Thabetahmed/baseline-tennis) (top right). It helps other tennis fans find the game.

</div>

## Contents

- [About the game](#about-the-game)
- [Video and screenshots](#video-and-screenshots)
- [Download and play](#download-and-play)
- [Controls](#controls)
- [How to win points](#how-to-win-points)
- [Play a friend online](#play-a-friend-online)
- [Run it from the code](#run-it-from-the-code)
- [How the project is organised](#how-the-project-is-organised)
- [Changing and testing the game](#changing-and-testing-the-game)
- [Help and known limits](#help-and-known-limits)
- [Contributing](#contributing)
- [Credits](#credits)

## About the game

There are plenty of football games and very few good tennis ones, so this is an attempt at one. It is an early version (0.3) and already fully playable.

- **Real ball physics.** Gravity, air drag and spin decide where the ball goes. Topspin dips and kicks up, slice stays low, and the ball bounces differently on every surface.
- **Timing matters.** Hold a shot, aim, and let go as the ball reaches you. Early pulls it across your body, late pushes it wide.
- **Five shots and three serves:** topspin, flat, slice, lob and drop shot; flat, slice and kick serve.
- **Four opponents with their own style:** a grinder, a left-hander with heavy spin, a serve-and-volley player and the world number one.
- **Three levels:** Amateur, Pro and Legend. It is meant to be a little hard. Assists can be turned down for more challenge.
- **Three surfaces, three times of day:** hard court, clay and grass, in the afternoon, at sunset or under the lights.
- **Energy.** Sprints and big hitting tire you, and your opponent too.
- **Online head to head.** One player sends a code, the other pastes it. No account and no server.
- **Real tennis scoring,** from a tiebreak to best of three sets, with replays and match statistics.

## Video and screenshots

<a href="https://cdn.jsdelivr.net/gh/Thabetahmed/baseline-tennis@main/media/gameplay.mp4"><img src="media/gameplay.webp" width="100%" alt="A rally on clay, then match point at night"></a>

▶️ [**Watch it with sound**](https://cdn.jsdelivr.net/gh/Thabetahmed/baseline-tennis@main/media/gameplay.mp4) (32 seconds)

<p>
<img src="media/menu.jpg" width="49%" alt="Main menu">
<img src="media/clay.jpg" width="49%" alt="Rally on clay">
<img src="media/grass.jpg" width="49%" alt="Rally on grass">
<img src="media/night.jpg" width="49%" alt="Replay at night">
</p>

## Download and play

Nothing to install. Get the zip for your system from the [latest release](https://github.com/Thabetahmed/baseline-tennis/releases/latest):

| System | Download | Start it |
|---|---|---|
| **Windows** 10 or 11, 64-bit | [BaselineTennis-Windows.zip](https://github.com/Thabetahmed/baseline-tennis/releases/latest/download/BaselineTennis-Windows.zip) | Unpack the whole folder, open `BaselineTennis.exe` |
| **Linux** 64-bit | [BaselineTennis-Linux.zip](https://github.com/Thabetahmed/baseline-tennis/releases/latest/download/BaselineTennis-Linux.zip) | Unpack, run `./BaselineTennis.x86_64` |

- **Windows says it doesn't know the program?** That is normal for small free games without a paid certificate. Choose **More info**, then **Run anyway**.
- **The first start can take up to a minute** while the graphics are prepared. After that it is quick.
- You need a graphics card or chip that supports **Vulkan** (on Windows, Direct3D 12 works too). Most from the last ten years do.

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| Move, and aim while holding a shot | `W` `A` `S` `D` or arrows | Left stick |
| Topspin | `J`, `Space` or `Z` | A |
| Flat | `L` or `X` | B |
| Slice | `K` or `C` | X |
| Lob | `I` or `V` | Y |
| Drop shot | `U` or `B` | RB |
| Pause | `Esc` | Start |
| Skip a replay | any shot | any shot |
| Graphics quality | `F9` | |
| Full screen | `F11` | |

Keys go by their position on the keyboard, so AZERTY works too: the game shows you the right letters.

## How to win points

1. **Run to where the ball will arrive,** not to where it bounces.
2. **Hold a shot early** to take the racquet back, and **let go as the ball reaches you**. When the outer ring meets the inner one, the timing is perfect.
3. **Aim while you hold.** The longer you push, the closer to the line.
4. **Serve:** hold to toss, aim left or right, let go at the top. Flat is fast and risky, topspin is the safe second serve.
5. **In trouble? Tap** a shot quickly to block the ball back safely.
6. **Pick the right shot:** slice buys time, lob a player at the net, drop shot when they stand far back.

## Play a friend online

Each of you plays on your own PC. Windows and Linux can play each other. Both need the same version of the game.

1. One player picks **PLAY A FRIEND**, then **CREATE MATCH**. An invitation code is shown and copied.
2. Send the code to your friend in any chat.
3. Your friend picks **PLAY A FRIEND**, then **JOIN MATCH**, pastes the code and presses **CONNECT**. The match starts by itself.

If the firewall asks, allow access: the two games talk to each other directly.

**It can't connect?** Some phone hotspots and company networks block direct connections. Try another network, or both install a free VPN such as Tailscale and type the address shown under the code instead of the code. The same address also works between two PCs on one Wi-Fi.

**Privacy:** the games find each other through [ntfy.sh](https://ntfy.sh), a free public message service. It only carries your two internet addresses, encrypted with a key made from the code. As in any direct match, your friend's PC learns your internet address, so play with people you trust.

## Run it from the code

The game is written in C++17 on [Godot 4.8](https://godotengine.org). One script gets Godot, builds the code and starts the game. The first time takes a few minutes, after that seconds.

### Linux

```bash
# Ubuntu, Debian, Mint
sudo apt install git cmake ninja-build g++ python3 curl unzip
# Fedora:  sudo dnf install git cmake ninja-build gcc-c++ python3 curl unzip
# Arch:    sudo pacman -S git cmake ninja gcc python curl unzip

git clone https://github.com/Thabetahmed/baseline-tennis.git
cd baseline-tennis
./play.sh
```

After changing the code, run `./play.sh` again. It rebuilds only what changed.

### Windows

Install the tools once, then open a **new** Command Prompt:

```bat
winget install Git.Git Kitware.CMake Ninja-build.Ninja Python.Python.3.13 BrechtSanders.WinLibs.POSIX.UCRT

git clone https://github.com/Thabetahmed/baseline-tennis.git
cd baseline-tennis
play.bat
```

After changing the C++ code, run `play.bat build`.

**Only changing shaders, textures or scenes?** You can skip the C++ tools: copy `baseline.dll` from the Windows download into `game\bin\`, then run `play.bat`.

### In the Godot editor

Run the play script once, then open `game/project.godot` with Godot 4.8. The script puts a copy of Godot in `tools/`:

```bash
tools/godot --editor --path game        # Windows: tools\godot.exe --editor --path game
```

### Make your own downloads

On Linux, this builds both zips into `dist/`, for Windows too:

```bash
game/package.sh
```

## How the project is organised

```
play.sh, play.bat      build and start the game
game/                  the Godot project
  cpp/core/            the whole match in plain C++: ball physics, shots, movement, rules, opponents, online play
  cpp/view/            what you see and hear: players, animation, stadium, cameras, menus, sound
  cpp/tests/           tests and a match simulator for balancing
  models/ textures/    players, clothes, courts, skies
  shaders/ fonts/
art/                   Python scripts that made the models, textures and movement
tools/                 Godot and other downloaded tools end up here
```

`core` knows nothing about Godot. That keeps the rules easy to test, and lets both PCs in an online match run the same simulation.

The [developer guide](game/README.md) explains every part in more detail, including how online play, movement and hands work.

## Changing and testing the game

| I want to... | Look at |
|---|---|
| change how shots feel | the tables at the top of the hitting code in `game/cpp/core/sim.cpp` |
| change or add an opponent | the roster in `game/cpp/core/ai.cpp` |
| change a surface | `SURFACES` in `game/cpp/core/physics.cpp` |
| change menus and score | `game/cpp/view/hud.cpp` |

Tests, on Linux:

```bash
game/cpp/quick.sh                          # physics, rules and network tests, a few seconds, no engine needed
game/play.sh --headless -- --selftest      # plays the real game with real key presses
game/cpp/tests/online.sh code              # two copies of the game play each other
game/cpp/stats.sh 10                       # plays full sets at high speed and prints the statistics
```

On Windows the second one is `play.bat --headless -- --selftest`. GitHub builds the game and runs the tests on both systems when the code changes.

## Help and known limits

- **Slow or stuttering?** Plug in the charger if it is a laptop, and press `F9` to lower the graphics quality.
- **It doesn't start?** Update your graphics driver first. If that doesn't help, [open an issue](https://github.com/Thabetahmed/baseline-tennis/issues) and say which system and graphics card you have.
- **macOS** isn't supported yet.
- Online play is new and has had little testing between different homes. Reports are welcome, good or bad.

## Contributing

Ideas, bug reports and pull requests are welcome. For a bug, say what you did, what happened and which system you use. Before a pull request, please run `game/cpp/quick.sh` and the self-test above.

If you enjoy the game, a ⭐ is the easiest way to help.

## Credits

Built with work that others share freely:

- [Godot Engine](https://godotengine.org) and its C++ bindings, MIT license
- People, clothes, hair and skins from [MakeHuman](https://static.makehumancommunity.org), CC0
- Skies from [Poly Haven](https://polyhaven.com), CC0: Kloofendal 48d Partly Cloudy, Belfast Sunset, Qwantani Night
- Font [Barlow Condensed](https://github.com/jpt/barlow), SIL Open Font License
- Running and walking: the data used in this project was obtained from [mocap.cs.cmu.edu](http://mocap.cs.cmu.edu). The database was created with funding from NSF EIA-0196217. Read from the [BVH conversion](https://github.com/una-dinosauria/cmu-mocap) by B. Hahne.

The full license texts are in [game/licenses](game/licenses). All players, sponsors and tournaments in the game are invented.
