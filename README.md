<div align="center">

<img src="docs/icon.png" width="144" alt="F3NX Icon" />

# F3NX

### Xbox 360 static recompilation of Fallout 3 for Nintendo Switch

The Xbox 360 release of **Fallout 3**, lifted instruction by instruction to C++ with
[ReXGlue](https://github.com/rexglue/rexglue-sdk) and running natively on the Switch, drawn by the Renut renderer on
deko3d.

![Switch](https://img.shields.io/badge/Nintendo%20Switch-homebrew-E60012?logo=nintendoswitch&logoColor=white)
![Xbox 360](https://img.shields.io/badge/Xbox%20360-recompiled-107C10?logo=xbox&logoColor=white)
![deko3d](https://img.shields.io/badge/GPU-deko3d-5C2D91)
![Version](https://img.shields.io/badge/version-1.0.5-blue)
![Status](https://img.shields.io/badge/status-playable-brightgreen)

[Features](#-features) · [Status](#-status) · [Performance](#-performance) · [Your copy of the game](#-your-copy-of-the-game) · [Installing](#-installing) · [Controls](#-controls) · [Building](#%EF%B8%8F-building) · [Credits](#-credits) · [Legal](#%EF%B8%8F-legal)

</div>

---

> [!IMPORTANT]
> **No game data is included.** You need your own copy of the Xbox 360 game. The recompiled code and the shader
> packages are made from it.

## ✨ Features

- **Native code (PGO + LTO)**: the retail executable (`default.xex`) recompiled to AArch64 with ReXGlue on its Switch
  SDK (devkitA64, libnx), built with Profile-Guided Optimization (PGO), Link-Time Optimization (LTO), and in-place
  native hot functions.
- **Native renderer**: the game's Direct3D calls drawn by Renut on **deko3d**, the Switch's low-level GPU API, with
  every Xenos shader translated ahead of time (including hardware Early-Z/ZCull specialization and Gamebryo point-light
  shader optimizations) and a prebuilt cache of shader variants (0 blocking compiles in gameplay).
- **Upscaling & post-processing**: fast 5-tap Catmull-Rom upscaling with anti-ringing clamp, single-pass 3D-copy
  pre-HUD FXAA 3.11 + Deblock + AMD FidelityFX CAS, zero-cost scan-out Clarity/tone, optional SMAA, linear filtering
  for soft actor shadows, and virtual `Fallout.ini` render distance scaling (`50–125%`) — all configurable in the
  port's Display menu.
- **Dynamic resolution**: 540–684p handheld (upscaled to 720p), 720–900p docked (upscaled to 1080p), lowered within
  half a second when the GPU cannot hold 30 fps and raised smoothly when it has room, with resolution frozen while 2D
  menus/Pip-Boy/dialogue are open to avoid shimmer spikes.
- **Direct gyroscope aiming**: native Switch SixAxis gyroscope support injected directly into the game's camera
  radians — active while holding ZL (aim) or always on, with configurable sensitivity, horizontal axis (Auto / Yaw /
  Roll), and X/Y inversion in the port's Controls menu.
- **Frame limit** 30 fps, steady pacing.
- **Fast loading & streaming**: 192 MB BSA range cache with sub-read reuse and STFS DLC archive read-ahead for fast
  loads and smooth location transitions.
- **DLC**: Operation Anchorage, The Pitt, Broken Steel, Point Lookout and Mothership Zeta, read from their Xbox 360
  packages in place (no install).
- **Bink videos**, **XMA audio** (decoded frames cached, batched XMA kicks, underrun-resilient Switch audio queue with
  click-free fade-in/out), saves with their thumbnails.
- **Fixes for the Switch**: faces and hair, transparency, water surface stencil & distant water LOD bias, physics,
  VATS that never ended, the title music that kept playing over the intro and overlapped when returning to the main
  menu, the crash at New Game, and Switch software keyboard presentation handling.
- **Thread layout for three cores**: the game's main thread on a core of its own, the renderer on another, physics,
  streaming and audio on the third (all in `f3nx.toml`).
- **Build & files check**: at start the port checks that `default.xex` is the supported build and that required files
  (`Fallout.ini`, `Data/`) are present in `game_root/`, showing a clear on-screen error message otherwise instead of
  crashing later.
- **Disc-only dumps**: the disc's own `default.xex` (version 1) is turned into title update 3's at start, so a dump of
  the disc alone works without the update.

## 📊 Status

| Area | State |
| --- | --- |
| Boot, menus, intro video, character creation | ✅ Work on the console |
| Gameplay | ✅ Playable: the Capital Wasteland, Megaton, VATS, gyroscope aiming, saves (with thumbnails) and loads |
| Rendering | ✅ Correct picture: faces, hair, water, soft actor shadows, FSR 1 + FXAA 3.11 + CAS |
| Audio and music | ✅ Works; smooth playback with stall recovery; title music stops where it should |
| Performance | ✅ Locked ~30 fps in Capital Wasteland, Megaton, caves and interiors at handheld stock CPU (`1% low 25–28.5 fps`) |
| Loading | ✅ Fast loads and location transitions (192 MB BSA range cache + STFS read-ahead) |
| DLC | ✅ The five DLC load from their packages, their quests start |
| Title update | ✅ Built in: the disc's own executable is converted to title update 3's at start (see below) |

## 🚀 Performance

Measured on a real Mariko Nintendo Switch in handheld mode (stock CPU **1020 MHz**, GPU **460.8 MHz**, memory **1600 MHz**):

| Scene | Average FPS | 1% Low | GPU frame time |
| --- | --- | --- | --- |
| Capital Wasteland (outdoors) | **30.0** | **25.5–28.0** | 25.6–30.1 ms |
| Megaton | **29.9–30.0** | **25.2–28.5** | 25.8–29.9 ms |
| Caves & interiors (e.g. Hamilton's Hideaway) | **30.0** | **26.2–27.5** | 25.6–28.8 ms |

## 💿 Your copy of the game

The recompiled code is made from one build of the game, and the game's data sections are loaded from your
`default.xex` at start, so both must be the same build:

| | |
| --- | --- |
| Title ID | `425307D5` |
| Media ID | `66420EB4` (regions NTSC-U and PAL) |
| Build | 2009-03-27, the executable of title update 3 (version `301` in the XEX header) |

Dumps of other regions work when their code is the same build: their texts, voices and data files are their own. If
your copy is a different build, the port tells you so at start (with its media ID) and exits; please
[open an issue](../../issues) with that media ID, so more builds can be supported.

A dump of the disc alone has the disc's own executable (version `1`, the same media ID). The port turns it into
title update 3's executable at start: the NRO carries the difference between the two (a patch of about 1.7 MB, useless
without the disc's executable) and checks the result before it is used; your files are not changed. A `default.xexp` of
title update 3 next to `default.xex` (from the Cache of the Xbox 360 that installed the update) is applied as before,
and a `default.xex` with the update applied works as it is. `f3_image_check = false` in `f3nx.toml` skips the check (a
different build will most likely crash).

## 📦 Installing

You need a Switch with custom firmware (Atmosphère) and the homebrew menu.

1. Download `F3NX-1.0.5.zip` from [Releases](../../releases/latest) and extract it to the root of the SD card. It holds
   `switch/f3nx/` with `f3nx.nro`, `f3nx.toml` (the settings, optional: the same ones are built into the NRO) and the
   shader caches `deko3d_shaders.bin`, `deko3d_shaders.bin.idx` and `pipeline_list.bin`.
2. Copy the game files from your Xbox 360 copy (`default.xex`, `Fallout.ini`, and the `Data` folder — everything from
   the root of the extracted disc) to `sdmc:/switch/f3nx/game_root/`.
3. Optional, the DLC: copy the DLC packages from your Xbox 360 (the files in
   `Content/0000000000000000/425307D5/00000002/`, as they are) to `sdmc:/switch/f3nx/dlc/`.
4. Start **Fallout 3** from the homebrew menu, preferably through a game (title override) for the full memory.

```
sdmc:/switch/f3nx/
├── f3nx.nro
├── f3nx.toml
├── deko3d_shaders.bin
├── deko3d_shaders.bin.idx
├── pipeline_list.bin
├── dlc/            (optional: the DLC packages)
└── game_root/
    ├── default.xex
    ├── Fallout.ini   (required: from the root of the Xbox 360 disc)
    ├── default.xexp  (optional: title update 3; not needed since 1.0.2)
    └── Data/
```

Settings in `f3nx.toml`: `banjo_show_fps = true` shows the frame rate; `log_level = "info"` with
`log_file_writer = true` writes logs to `logs/` for a bug report.

## 🎮 Controls

The game's buttons are those of the Xbox 360 pad, by letter (the Switch's A is the Xbox A; `input_xbox_layout = true`
in `f3nx.toml` maps them by position instead). **Gyroscope aiming** is enabled by default while holding **ZL** and can
be tuned live in the port menu (`Controls` tab). Button combinations of the port:

| Buttons | Action |
| --- | --- |
| ZL + ZR + Right | Achievements list (the same again closes it) |
| A + B + X + Y + L + R | The port's menu (**Display**, **Controls**, **Buttons**, **System**, **Achievements**); + closes it (shortcut configurable under System) |
| L + R + ZR | The Switch's controller applet (connect or reorder controllers) |

L + R with the D-pad opens nothing (the development windows of the SDK are off), so system overlays such as
Ultrahand (ZL + ZR + Down) keep their buttons.

## 🛠️ Building

Windows with WSL (Ubuntu), Docker with the `devkitpro/devkita64` image, Python 3, and your own copy of the game.

1. Put `default.xex` in `app/assets/` (the code generator reads it from there, `app/renut_manifest.toml`).
2. Generate the recompiled code (`tools/codegen.ps1`, then `tools/post_codegen.py`); the code generator also dumps the
   loaded image to `out/renut_image.bin`.
3. Build the shader packages: `tools/f3_build_shaders.sh` (XenosRecomp, SPIRV-Cross and the patched `uam`, with the
   tools in `~/tools` on WSL).
4. Optional, the disc's executable's conversion: put the disc's own `default.xex` (version 1) in `app/assets/` as
   `default_v1.xex` and run `python tools/f3_make_tu3_patch.py` (the `zstandard` and `xxhash` modules, `openssl`). It
   writes `out/f3_tu3_patch.bin`, which the build embeds when it is there.
5. Build the NRO:
   - Standard LTO build: `bash tools/f3_build_switch.sh` → `out/f3nx.nro`.
   - PGO + LTO build (recommended, matches official releases):
     1. `bash tools/f3_build_switch_pgo.sh generate` → copy `out/f3nx_pgo_capture.nro` to your Switch as `f3nx.nro`, play 2–3 minutes (outdoors, Megaton, interiors/caves, VATS), then press HOME so it writes `switch/f3nx/pgo/banjo_pgo_1.stream`.
     2. Copy the `pgo/` folder to your PC and merge: `bash tools/f3_build_switch_pgo.sh merge <folder_with_stream>`.
     3. `bash tools/f3_build_switch_pgo.sh use` → `out/f3nx.nro`.

For another build of the game, its own hooks and addresses would be needed; `tools/f3_image_fingerprint.py` makes the
start-up check's list (`app/src/f3_image_fingerprint.h`) from the dumped image. The renderer, the SDK and the
techniques are described in [docs/](docs/) ([docs/renut-base-README.md](docs/renut-base-README.md),
[docs/building.md](docs/building.md)).

## 🙏 Credits

- **Bethesda Game Studios and Bethesda Softworks** — creators of *Fallout 3* (2008). This is an unofficial, fan-made
  port with no affiliation.
- **[CypherNoodle](https://github.com/CypherNoodle/FNV-NX)** — author of the *Fallout: New Vegas* Switch port
  ([FNV-NX](https://github.com/CypherNoodle/FNV-NX)). Huge thanks for the Gamebryo engine fixes (faces and hair,
  textures, UI scale, Switch software keyboard presentation), AMD FSR 1 / v1.2–v1.3 optimizations adapted into F3NX
  (BSA range-cache sub-reads, STFS DLC read-ahead, virtual `Fallout.ini` render distance scaling, GPU resolve/sampler/DRS
  optimizations, batched XMA decoding, and Switch audio underrun recovery), as well as paving the way for Bethesda games
  on Switch.
- **[ChanseyIsTheBest](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)** — `renut_nx_ultimate_base` and the
  sibling Xbox 360 Switch ports (`banjo-nx`, `katamari-nx`, `sa2-nx`, `sasrt-nx`, `blur-nx`, `kameo-nx`, `halo3-nx`,
  `vivapinata-nx`, `rr6-nx`, ...).
- **[BanhMi93P](https://github.com/BanhMi93P)** — `deadpool-nx`: renderer fixes and the frame diagnostics.
- **[Tom Clay](https://github.com/rexglue/rexglue-sdk)** — the ReXGlue SDK, built on the work of the
  **[Xenia](https://xenia.jp)** team.
- **[masterspike52](https://github.com/masterspike52/reNut)** — reNut's Direct3D-level renderer.
- **[StevensND](https://github.com/StevensND/nfsmw-nx)** — `nfsmw-nx`: the Switch layer of the SDK and profiling tools.
- **[nebadasSwifty](https://github.com/nebadasSwifty/masseffect-nx)** — `masseffect-nx`.
- **[cznn999](https://github.com/cznn999/dishonored-nx)** — `dishonored-nx`; **Thorhax** — `mk9-nx`; **VasilkovND** —
  `ds3-nx`; **LostOdysseyRecomp**; and the other ports whose fixes the base carries (`asura-nx`, `pgr3-nx`,
  `dmc_devil-nx`, `culdcept-nx`, `Theft4-NX`, ...).
- **[hedge-dev](https://github.com/hedge-dev/XenosRecomp)** — XenosRecomp, the Xenos shader translator.
- **[renderbag](https://github.com/renderbag/plume)** — plume; **[fincs](https://github.com/fincs)** —
  [deko3d](https://github.com/devkitPro/deko3d) and [uam](https://github.com/devkitPro/uam).
- **[devkitPro](https://devkitpro.org) and [switchbrew](https://github.com/switchbrew/libnx)** — devkitA64 and libnx.
- The other libraries listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## ⚖️ Legal

Unofficial fan project with no affiliation to Bethesda Softworks, ZeniMax Media, Microsoft or Nintendo. "Fallout" and
"Fallout 3" are trademarks of their respective owners. You provide your own legally obtained copy of the game; this
repository contains no game files and no code generated from the game. Running homebrew requires custom firmware,
which violates Nintendo's terms and can get a console banned.

The code of this repository is under the [GPL-3.0 license](LICENSE), like the ports it builds on; the SDK keeps its
BSD-3-Clause license. Third-party components and their licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
