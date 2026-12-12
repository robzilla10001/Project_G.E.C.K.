# Project G.E.C.K.

**A native recompilation of Fallout 3 for the Nintendo Switch.**

<p align="center">
  <img src="docs/images/fo3_goty_800x600.jpg" alt="Fallout 3: Game of the Year Edition" width="800" height="600">
</p>

## About

Project G.E.C.K., a native recompilation of Fallout 3 for the Nintendo Switch.

## Description

Project G.E.C.K. turns the **Xbox 360 version** of Fallout 3 into a native program. The game's PowerPC code is translated
ahead of time into C++, compiled for the Switch's ARM CPU, and runs on a Direct3D-level renderer on top of the Switch's
deko3d graphics API. There is no emulator in between. The same sources also build a Linux PC version, which we use for
testing and for capturing shaders.

It was built around the **Game of the Year Edition** (the base game, Title Update 3 and the five DLC packages). The base game and
Title Update 3 are what we tested. The DLC packages are **untested**, but they load and install on start-up without issue.

### How it was built

- **Recompilation:** the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) translates the game's `default.xex` (with the
  Title Update 3 patch applied) into C++. Project-specific settings, including the function list and the code-size "diet"
  options, live in `overlay/app/config/`.
- **Ultimate base:** the Switch port is built on the *ultimate base* shared by **ChanseyIsTheBest**
  ([renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)): an SDK fork with a Horizon (Switch)
  layer, the reNut Direct3D-level renderer with a deko3d back end, the post-codegen optimisation passes and the
  profile-guided optimisation (PGO) workflow. This repository holds **only what we changed or added on top of one
  pinned commit of that base** (the `overlay/` folder); the scripts fetch the base and lay the overlay over it.
- **Fallout 3 specific work:** the function list, a guard against a stale-object crash on world changes, machine-optimised
  "hot" copies of the busiest functions, save-game thumbnails, Switch button labels, DLC installation, and a set of
  tuned render options.
- **Two builds from one source:** a PC build (Linux, Vulkan) and the Switch build (devkitA64, deko3d). The release NRO is built
  with PGO (one 20-minute profile recorded on a Switch) and LTO.

### This repository contains no game files

No game code, art, audio, shaders, saves or other game data is in this repository, and none must ever be added. You need
your own discs, and the scripts extract everything from them locally. The `game/` and `build-tree/` folders the
scripts create are git-ignored.

The discs this was built and tested with (SHA-256 of the `.iso` files):

| Disc | SHA-256 |
|---|---|
| `Fallout 3 (USA, Europe).iso` | `a3eabdbb336ec0f11bc7cb1d9bba8868322de0bb88d8c9d079164f66010fb8d9` |
| `Fallout 3 GOTY (USA, Europe) (Disc 2) (En).iso` | `20ac85a7c3a520203e9d3040ccb2df6b2c8fb4289baa17ed76ffdc6684163708` |

## Instructions

### 1. Extract the game files from your discs

```bash
git clone https://github.com/robzilla10001/Project_G.E.C.K..git
cd Project_G.E.C.K.
scripts/extract_game_data.sh "Fallout 3 (USA, Europe).iso" "Fallout 3 GOTY (USA, Europe) (Disc 2) (En).iso"
```

It needs `python3` and [`extract-xiso`](https://github.com/XboxDev/extract-xiso); if `extract-xiso` is not on your `PATH` the
script builds it from source (needs `git`, `cmake`, `make` and a C compiler). It writes three folders to `./game`
(or the folder you give as a third argument):

| Folder | Contents |
|---|---|
| `assets/` | disc 1's files (`default.xex`, `Data/`, ...) plus `default.xexp`, the Title Update 3 patch, next to `default.xex` |
| `update/` | Title Update 3 (`default.xexp`, `Update.esp`), unpacked from disc 2's `title_update.bin` |
| `dlc/` | the five DLC packages from disc 2, as they are |

About 7.7 GB in total.

### 2. Install on the Switch

You need a Switch that runs homebrew (the NRO is started from the homebrew menu or a forwarder). Take `fo3.nro` from the
[latest release](../../releases) (or build it yourself, below) and copy everything to `sdmc:/switch/fo3/`:

```
sdmc:/switch/fo3/
  fo3.nro          the game (from the release, or built by you)
  fo3.toml         settings (config/fo3.toml in this repository; optional: the defaults are the same game, a different look)
  assets/          from game/assets
  update/          from game/update
  dlc/             from game/dlc
```

The game creates its own files next to these on first run: `logs/`, `fo3/` (saves and profile data), `deko3d_shaders.bin` and
`pipeline_list.bin` (shader and pipeline caches). Copy `assets/` first: it is the biggest part.

The **first start is slow**: the five DLC packages are installed (about five minutes), and the shader cache is built as you
play, so the first thirty to forty seconds after every launch or load are the roughest.

### 3. Graphics options and performance

The release build ships with these settings (`config/fo3.toml`, annotated line by line):

| Option | Setting | What it does |
|---|---|---|
| Render height (handheld) | 480 lines | the 3D image is drawn at 480p and scaled to the display's 720p; HUD, menus and text stay at full resolution |
| Upscaler | **FSR 1 Full** | AMD FidelityFX Super Resolution 1 (edge-adaptive upscale plus sharpening). About 4 ms of GPU time over plain bilinear. *We compared bilinear, FSR 1 Full, FSR 1 Lite, FXAA and FXAA + FSR Lite by eye on the Switch: FSR 1 Full looked best, FXAA alone was too soft.* |
| Multisampling | 2x MSAA | on the game's own render targets, plus SMAA once a frame on the final composite |
| Scene buffers | 32-bit (R11G11B10 float) | half the memory traffic of 64-bit, not bit-exact |
| Early depth test | on | the lit world shaders test depth before shading where the draw cannot discard |
| Frames ahead | 2 | the game may run two frames ahead of the render thread |
| CPU | 4 game cores | the helper threads go to the system core. The fourth core needs the base's *forwarder* (program id `054F0FE65C37D000`, NPDM in the base's `tools/forwarder/`); launched as plain homebrew the game runs on the three cores homebrew gets, and the numbers below were measured **with** the forwarder |
| Frame cap | off | the display refresh is the limit |

**How it performs** (Switch, handheld mode, 1280x720 display, release build with these settings):

| Scenario | Result |
|---|---|
| Heaviest spot we found (Big Town) | **29.6 fps**, GPU about 34 ms a frame, 1 % low about 28 fps (median over six 10-second windows) |
| Same spot, bilinear instead of FSR 1 Full | 29.0 fps, GPU about 30 ms a frame |
| A long walk through the Capital Wasteland and Vault 101 (previous build, same method) | median about **40 fps**, GPU-bound in heavy scenes |
| Menus and light interiors | 30 to 45 fps |
| First 30 to 40 seconds after a launch or load | 14 to 30 fps while shaders load in the background |

These are our measurements on one console: treat them as indicative. **Not tested:** docked mode, the DLC content, a full
playthrough. The game was developed for the Xbox 360's 30 fps, and some systems (physics, AI) run at that pace, so a higher
frame rate does not make the game itself faster.

## Build

The repository holds the overlay and the scripts. Two branches carry the build scripts:

| Branch | For |
|---|---|
| [`pc`](../../tree/pc) | the Linux PC build (`scripts/build_pc.sh`, `scripts/run_pc.sh`) |
| [`switch`](../../tree/switch) | the Switch NRO (all of the above, plus the shader package, the PGO profile and `scripts/build_switch.sh`) |

`main` (this README, the extraction scripts, the overlay) is the same source for both. The scripts build in `./build-tree`
(`GECK_TREE`, the scripts' `common.sh` lists every setting).

### Common steps (both targets)

Needs a **Linux x86-64** machine with glibc 2.38 or newer (Debian 13, Ubuntu 24.04, Fedora 40, Arch and the like),
**clang 20** with GCC 14's libstdc++ headers, `cmake` 3.25 or newer, `ninja`, `git`, `python3` with `numpy`, `Pillow` and `xxhash`,
and `glslang-tools` (`glslangValidator`). Older distributions work with a private newer glibc: see the notes in
`scripts/common.sh` (`GECK_GLIBC`, `GECK_LDFLAGS`, `GECK_GCC_INSTALL_DIR`). We tested on Debian 12 that way and have **not**
tried a newer native distribution or Windows.

```bash
git checkout switch                  # or: pc
scripts/extract_game_data.sh <disc1.iso> <disc2.iso>
scripts/setup_tree.sh                # fetches the base (pinned commit) and lays the overlay over it
scripts/build_host_tools.sh          # builds the code generator (rexglue), a few minutes
scripts/codegen.sh                   # recompiles the game: default.xex -> C++ (a few minutes), then the post-codegen passes
```

`scripts/codegen.sh` always starts from a fresh code generation, on purpose: the post-codegen passes must run exactly once on a tree.

### PC build (Linux)

```bash
scripts/build_pc.sh                  # about 30 to 60 minutes on a modern CPU; result build-tree/app/out/build/pc/renut
scripts/run_pc.sh                    # runs it with the game files from ./game; saves and settings go to build-tree/userdata
```

The PC build needs a Vulkan driver (software rendering with lavapipe works, slowly).

#### Shader capture

The game's shaders are not extracted from the disc: the renderer **captures each shader it sees while the game runs** into
`build-tree/app/out/build/pc/shader_capture/`, and the next `scripts/build_pc.sh` compiles the captured containers into
the shader cache. So the first PC build starts with an empty cache. Play (start a new game, walk around, open the menus
and the Pip-Boy, enter a few buildings, load some saves), quit, and run `scripts/build_pc.sh` again. The more of the game
you play before the Switch build, the fewer shaders are missing there. Our release was made from 619 captured
shader containers. They come from the game's data, so **they are not in this repository** and your set will differ.

### Switch NRO

The Switch build needs everything above, then the shader package and the Switch compile.

1. **Capture shaders** with the PC build (see above), then `scripts/build_switch_shaders.sh` (needs `spirv-cross`; it builds the
   deko3d shader compiler `uam` from the base's copy).
2. Install [devkitPro](https://devkitpro.org) (devkitA64 with libnx, deko3d and the Switch portlibs), plus `cmake`, `ninja`,
   `glslang-tools`, `spirv-cross` and the Python packages from step 1. The bundled DXC (used for the renderer's own shaders)
   needs **glibc 2.38 or newer** (Ubuntu 24.04, Debian 13 or newer). On an older system point `GECK_GLIBC` at a newer glibc, as
   for the PC build.

3. `scripts/build_switch.sh use` builds the release configuration: PGO with the profile shipped on the `switch` branch
   (`overlay/pgo-inplace/`) plus LTO. It takes a long time (hours); the result is
   `build-tree/app/out/build/switch-use/renut.nro`, which you copy to the SD card as `fo3.nro`. `plain` is a quick build with
   neither PGO nor LTO, handy for trying changes.

Making your own profile: build with `generate`, run it on the console through a representative stretch of the game (about
20 minutes), bring back the `pgo/` folder it writes next to the NRO, merge it with `tools/pgo_merge.py` into `pgo-inplace/`, and
build `use`. Never mix profiles from different builds.

Because the shader set and the profile depend on your own play, **your NRO will not be bit-identical to the release one**.

## Credits

- **ChanseyIsTheBest**: the Ultimate Base for Xbox 360 recompilations, which this project is built on
  ([renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)).
- **[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)** and its contributors.
- **The SwitchBrew team** for creating and maintaining [libnx](https://github.com/switchbrew/libnx).
- **The devkitPro team** for maintaining the build environment and its Docker container.

The base itself stands on the work of many other projects; they are all credited in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Fallout 3 is a trademark of Bethesda Softworks. This project is not affiliated with or endorsed by Bethesda or Microsoft.

## License

Project G.E.C.K. is licensed under the **GNU Affero General Public License v3.0**:
<https://www.gnu.org/licenses/agpl-3.0.html>

Code taken from other projects stays under its own license (the base is GPL-3.0, the SDK BSD-3-Clause, and so on); see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
