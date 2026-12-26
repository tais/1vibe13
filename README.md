
# 1vibe13, a vibecoded Jagged Alliance 2 v1.13

<br />
<br />

<p align="center">
  <img src="ja2v1.13.png" alt="JA2 v1.13">
</p>

<br />

A **cross-platform** source port of Jagged Alliance 2 v1.13. The original
Win32 / DirectDraw / DirectInput / FMOD / GDI / Smacker stack has been
replaced with portable **SDL3**-based equivalents and a 32-bit colour
rendering pipeline (up from the original 16-bit), so the same code now builds and runs natively on
**Windows, macOS and Linux**. The toolchain is **CMake + clang + Ninja** —
**no Visual Studio / MSVC** project, no `.sln`/`.vcxproj`.

> JA2 v1.13 is a long-running community engine/mod for Jagged Alliance 2.
> Upstream development moved from SVN to GitHub in 2022. This repository is
> the SDL3 cross-platform port of that codebase.

For background and community:
- [The Bear's Pit Forum](https://thepit.ja-galaxy-forum.com)
- [JA2 v1.13 Starter Documentation](https://github.com/1dot13/documentation)
- [The Bear's Pit Discord](https://discord.gg/GqrVZUM)


## ⚠️ Disclaimer

This SDL3 port is **entirely "vibecoded"** — developed rapidly with heavy
AI assistance and a lot of iterative play-testing rather than a formal,
audited process. It is provided **as-is, with absolutely no warranty of any
kind**: no guarantee of correctness, stability, save-game integrity, or
fitness for any purpose, and **no responsibility is accepted for any software
or hardware breakage**, data loss, corrupted saves, or any other mishap that
may result from building or running it. Use at your own risk, keep backups,
and have fun. :)


## What's different in this port

| Area | Was (Win32) | Now |
|---|---|---|
| Platforms | Windows only | Windows, macOS, Linux (one SDL3 codebase) |
| Build | Visual Studio / MSVC | CMake (≥ 3.20) + clang + Ninja, C++17 |
| Window / video | DirectDraw, 16-bit colour | SDL3, 32-bit colour internally |
| Input | DirectInput + Win32 hooks | SDL3 events |
| Audio | FMOD (`fmodvc.lib`) / Miles (`mss32.lib`) | SDL3_mixer |
| Cinematics | Smacker via `binkw32.lib` / `SMACKW32.LIB` | libsmacker (Bink path stubbed — no shipped `.bik`) |
| Dependencies | prebuilt MSVC `.lib` blobs in-tree | built from source (FetchContent) / vendored |
| Display shim | cnc-ddraw | none — SDL3 owns the window & scaling |
| Multiplayer | 32-bit-only third-party transport | Native SDL3_net transport; packaged PvP coordinator; two-player [campaign co-op](#playing-co-op) on a dedicated server (alpha) |


## Dependencies

Everything is fetched-from-source or vendored — there are **no system
package requirements** for the libraries themselves and **no prebuilt
`.lib` blobs** checked into the repo.

| Dependency | Version | How |
|---|---|---|
| SDL3 | `main` | FetchContent (`libsdl-org/SDL`) |
| SDL3_mixer | `main` | FetchContent (`libsdl-org/SDL_mixer`) |
| Lua | 5.5.0 | FetchContent (lua.org) |
| Expat | 2.8.1 | FetchContent (`libexpat`) |
| zlib | 1.3.2 | vendored (`ext/zlib`) |
| libpng | 1.6.58 | vendored (`ext/libpng`) |
| utfcpp | 4.1.1 | vendored |
| 7-Zip / LZMA SDK | 26.01 | vendored (used by bfVFS) |
| libsmacker | vendored | `ext/libsmacker` (SMK cinematics) |
| bfVFS | vendored | `ext/VFS` (virtual file system: SLF / 7z / folders) |

SDL3 and SDL3_mixer are tracked from `main` (ahead of any tagged release),
so the bundled runtime libraries must come from this build — see the
release packaging notes below.


## Building from source

Requirements: **CMake ≥ 3.20**, **clang**, **Ninja**, **git**.

```bash
git clone https://github.com/tais/source.git ja2-source
cd ja2-source
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DLanguages=ENGLISH \
  "-DApplications=JA2;JA2UB;JA2MAPEDITOR"
cmake --build build
```

Build options:

- **`Languages`** (one or more): `CHINESE DUTCH ENGLISH FRENCH GERMAN ITALIAN POLISH RUSSIAN`
- **`Applications`** (one or more): `JA2`, `JA2UB` (Unfinished Business), `JA2MAPEDITOR`, `JA2UBMAPEDITOR`

Each app is built per language, e.g. `JA2_ENGLISH` / `JA2_ENGLISH.exe`.

### Linux

```bash
sudo apt install clang cmake ninja-build pkg-config \
  libwayland-dev wayland-protocols libdecor-0-dev \
  libx11-dev libxext-dev libxcursor-dev libxi-dev libxinerama-dev \
  libxrandr-dev libxss-dev libxkbcommon-dev libxtst-dev libxfixes-dev \
  libgl1-mesa-dev libegl1-mesa-dev \
  libasound2-dev libpulse-dev libdbus-1-dev libudev-dev libibus-1.0-dev
export CC=clang CXX=clang++
# then the cmake commands above
```

### macOS

```bash
brew install cmake ninja        # clang ships with the Command Line Tools
# then the cmake commands above
```

### Windows

Build with **clang targeting the MSVC ABI** (no Visual Studio IDE needed, but
the MSVC SDK/CRT headers must be available — e.g. from the VS Build Tools or
the `ilammy/msvc-dev-cmd` environment in CI):

```bash
export CC=clang CXX=clang++
export CFLAGS=--target=x86_64-pc-windows-msvc
export CXXFLAGS=--target=x86_64-pc-windows-msvc
# then the cmake commands above
```

CI (`.github/workflows/build_unix.yml`) compiles five platform/architecture
targets on every push. On a `v*` tag, `.github/workflows/release.yml` publishes
five explicitly qualified zips and also publishes Linux x64/ARM64 AppImages and
a native Windows installer. See [the packaging contract](packaging/README.md).


## Downloads

Pre-built, per-platform archives are on the
[releases page](https://github.com/tais/1vibe13/releases). Compatibility zip
artifacts are available for Windows x86_64, macOS x86_64 and ARM64 (deployment
target 12.0), and Linux x86_64 and ARM64 (glibc 2.35 ceiling). Every asset name
encodes its architecture; Linux and macOS names also encode their enforced
runtime floor. Linux also has a single-file
AppImage on both architectures, and Windows has a native per-user setup
executable. SDL3, SDL3_mixer, and their codecs are linked statically into each
executable.

Every package contains the **engine only, no game data**. AppImages and the
Windows installer are currently unsigned; download them only from the official
GitHub release.


## Installation

1. Install the original **Jagged Alliance 2** and a working **JA2 1.13** data set.
2. Download the package for your platform. Extract a zip into the JA2 game
   directory, place a Linux AppImage beside `Ja2.ini` and `Data/`, or point the
   Windows installer at that directory.
3. Adjust the `.ini` settings if you like, then run the executable.

No `cnc-ddraw` / DirectDraw shim is required — SDL3 handles the window,
fullscreen and scaling on every platform.


## Playing co-op

Two players can play the JA2 1.13 campaign together. It is an alpha: automatic
test players have played it to its end, two people have not yet. One computer
runs the server, and each player joins with the normal game, from the folder
that holds `Ja2.ini`:

```bash
# the server (make its folder first: mkdir -m 700 ~/ja2-coop-server)
./JA2_ENGLISH --dedicated --dedicated-mode=coop \
  --campaign=our-campaign --campaign-action=new --campaign-seed=12345 \
  --dedicated-state-dir=$HOME/ja2-coop-server --dedicated-coop-bind=0.0.0.0

# each player
# (mkdir -m 700 ~/ja2-coop-client)
./JA2_ENGLISH --coop-client --coop-server=192.168.1.50 \
  --coop-state-dir=$HOME/ja2-coop-client
```

On Windows a player uses the Command Prompt, each command on one line:

```bat
mkdir "%USERPROFILE%\ja2-coop-client"
JA2_ENGLISH.exe --coop-client --coop-server=192.168.1.50 "--coop-state-dir=%USERPROFILE%\ja2-coop-client"
```

Everybody needs the same release and the same game files. Use a home network or
a VPN only: the connection is not encrypted and has no password. The
[co-op guide](docs/COOP_PLAYING.md) has the rest: stopping and resuming, the
controls, and what is not there yet.


## Project status

The port landed in phases (see [`docs/SDL3_PORT.md`](docs/SDL3_PORT.md) for the
full plan). Window, input, video, audio and cinematics are all SDL3-backed,
colour is 32-bit internally, and the build is CMake-only with dependencies
pulled from source. The `Multiplayer` target owns a project-native framed
SDL3_net transport; the old compatibility shim is gone. The main-menu entry is
enabled, and tagged releases package the data-free `ja2server` coordinator. Its
loopback suite exercises version admission through two-client lobby, placement,
PvP turns/interrupts, late join, and disconnect; that standalone process remains
Deathmatch/Team Deathmatch only because it does not link the game engine.

Two players can play the campaign together on a dedicated server; see
[Playing co-op](#playing-co-op). How that works inside is in
[`docs/COOP_INTERNALS.md`](docs/COOP_INTERNALS.md), and what has been built and
tested in [`docs/COOP_COMPLETION.md`](docs/COOP_COMPLETION.md).

Mod authors can optionally wrap existing content in a validated, dependency-
ordered [Data Package](docs/DATA_PACKAGES.md) manifest. Version 4 can select a
complete data campaign in place of the built-in fallback while retaining the
existing `Data-*` directories and file formats. Built-in and external
campaigns both activate over the explicit compiled `ja2.1.13` rules package,
making the campaign → rules → engine layering part of production startup.


## Reports & participation

- Issues / PRs are welcome here on GitHub.
- Bug reports & discussion: [Bear's Pit Forum](http://thepit.ja-galaxy-forum.com/index.php?t=thread&frm_id=216&) · [Bear's Pit Discord](https://discord.gg/GqrVZUM)
