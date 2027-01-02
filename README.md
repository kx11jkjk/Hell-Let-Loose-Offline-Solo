<div align="center">

# Hell Let Loose — Offline Solo AI & Co-op PvE Mod (Steam & Epic Universal)

**A complete offline single-player & co-op PvE sandbox for *Hell Let Loose* (unified Steam & Epic Games Store support): native C++17 Recast/Detour 3D navigation with ledge/steep-slope drop-down links, autonomous AI tank crews & armor director, full loadout & cosmetics/DLC unlock, built-in cloud relay lobby, and auto-updater.**

[![Version](https://img.shields.io/badge/Version-v1.0.5-brightgreen.svg)](#quick-start-prebuilt-release)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Steam%20%2B%20Epic%20Win64-0078D6.svg)](#quick-start-prebuilt-release)
[![Engine](https://img.shields.io/badge/Core-C%2B%2B17%20%2B%20Lua%205.4%20%2B%20C%23-green.svg)](#project-structure)

**English** · [简体中文](README.zh-CN.md) · [繁體中文](docs/i18n/README.zh-TW.md) · [日本語](docs/i18n/README.ja.md) · [한국어](docs/i18n/README.ko.md) · [Deutsch](docs/i18n/README.de.md) · [Français](docs/i18n/README.fr.md) · [Русский](docs/i18n/README.ru.md)

</div>

---

> [!CAUTION]
> **FOR OFFLINE SOLO & PRIVATE PvE PLAY ONLY — NEVER join official EAC multiplayer servers with this mod installed!**
>
> To return to official servers, temporarily rename `HLL\Binaries\Win64\dwmapi.dll` to `dwmapi.dll.bak` and launch normally via Steam or Epic Games Launcher. Rename it back to `dwmapi.dll` to resume offline solo play.

---

## Highlights (v1.0.4 — Unified Steam & Epic Build)

- **War Thunder-Style Solo Tank Control (`SoloTankMode=2`) & Zero-Shake Camera**: Board any tank alone and automatically switch to Commander Seat on Frame 1 with zero boarding shake (independent world-space mouse orbit + `StopAllCameraShakes` + critically-damped pivot). Drive via `WASD` auto-transmission (including live `WASD` driving while viewing the Tactical Map `M` with turret frozen), toggle `E` engine, press **`RMB`** for an instant 0ms WWII Gunner Optical Sight with real ballistic drop ticks and bidirectional scroll zoom, hold **`Shift`** for vanilla-style `0.20x` fine-aim slowdown in both 3P and Gunner Optic, switch seats freely (`F1`/`F2`/`F3` with clean native Gunner/Driver restore), full per-class vehicle speeds (Recon armored cars ~42 km/h, Puma/Daimler reverse 31 km/h), `LMB` main cannon, **`Space` full-auto coaxial MG**, `1/2/3` live shell switching (`AP` / `HE` / `Smoke`), and a crisp 8-language tactical HUD that auto-clears cleanly on Pause/Map/Main Menu.
- **Native Map-Bounds GR Protection & Anti-Vanish Infantry AI**: System Garrisons validate against native `UMapMeta` grids, `bRestricted` sectors, and `TurnBackAreas` exact collision distance with a 15–20m spawn-ring margin (zero out-of-bounds spawns on edge sectors), keep opening Attack GRs strictly in the friendly Blue Zone before any cross-river fallback, and guard infantry AI against popping/disappearing within 65m (or 65–140m line-of-sight) of human players.
- **Unrestricted Fortification Building & Zero Terrain Limits (`InstantFreeBuild=1`)**: Fixed Engineer Barbed Wire, Repair Station, Bunker, Belgian Gate, and Barricade placement/hammering lockouts (preserving `MaxDeployedPerTeam == 0` for non-team-limited blueprints, zeroing `StructureBase` supply fields, and dynamically hooking `UHLLUpgradeData` / `UHLLUpgradeData_Structure` upgrade checks); removed slope, collision overlap, water-depth, LOS, and zone placement restrictions across slopes, bridges, trenches, rocks, and rubble while still rejecting empty sky and clamping steep tilt to `±25°`.
- **2-Crew AI Tank Auto-Fill (`TankAutoCrew=1`)**: When boarding an AI-crewed tank, AI crew automatically fills the missing seat (player drives -> AI gunners; player guns -> AI drives; player commands -> AI drives & shoots). Empty HQ / player-spawned empty tanks remain purely empty.
- **Dynamic Weather & Full Retail Map Unlock**: Optional in-match dynamic weather cycling (`DynamicWeather`) and automatic discovery/unlocking of all official retail maps and layers.
- **Infantry AI & Bridge/Offensive Overhaul**: Eliminated wallhack firing through solid cover and low-difficulty headlock (difficulty-tiered dispersion and body-first aiming), eliminated locomotion crab-running/sliding (`0.00%`), systematic complex-terrain unstuck & cover actions, balanced Offensive post-capture spawn pacing, and permanent Remagen Ludendorff Bridge railway bridgehead Garrisons that survive sector flips.

- **Unified Steam & Epic Support**: Single package auto-detects both Steam (`HLL-Win64-Shipping.exe`) and Epic Games Store (`HLLEpicGamesStore-Win64-Shipping.exe`) with full Unicode/Chinese path support.
- **Offline Engagement Bypass**: Eliminates "A network error has occurred" on Epic/offline Press-Any-Button and fixes the `Couldn't spawn player: EosId is empty` travel assert.
- **Full Loadouts & Cosmetics/DLC Unlock**: Unlocks all 17 roles' loadouts and all uniforms, helmets, heads, skins, and DLC divisions across Barracks, in-match selection, and `Server_ValidateDeployOptions` (zero deploy countdown stalls on low-level accounts).
- **3D Recast/Detour Navigation (v7 Cache) + Ledge & Steep-Slope Descent**: Adds dedicated `POLYAREA_DROP_DOWN` off-mesh links (up to 3.2m ledges and 44°–68° slopes) with `bCanWalkOffLedges` enabled for infantry AI, while strictly excluding tanks from cliffs.
- **Autonomous AI Tanks, SPGs & Custom Factions**: Simplified stable AI tank locomotion, front-armor facing, coax/hull MG infantry suppression, HE cover/OP bombardment, custom cross-theater & civil-war faction matchups (infantry + vehicles + commander abilities).
- **Co-op PvE Lobby & Cloud Auto-Updater**: Built-in server browser + UDP cloud relay hosting (`CloudHub/hll_hub.py`), 1-for-1 human-replaces-AI balance, automatic startup version check against `/api/version` with ignore/update dialog, and 8-language in-game overlay (`F8` / `Insert`).
- **Drop-In Multi-Mod Launcher (`Mods\`)**: MO2/r2modman-style stackable mod manager with one-click ZIP import, ▲/▼ load ordering, conflict analysis, transactional `.pak` & UE4SS plugin staging, and clean vanilla rollback. Supports skin mods (`.pak`, PNG+Lua, DX11 3D `.obj`), built-in dynamic MP3/WAV/FLAC/M4A BGM playlists, external companion-app + UE4SS bridge mods (e.g. `HLL_RO2_BGM`), and campaign overhauls — see [`docs/MOD_DEV_GUIDE.md`](docs/MOD_DEV_GUIDE.md).

---

## Quick Start (Prebuilt Release)

1. Download **`HLL-Offline-Solo-Release.zip`** from **Releases** (works on both Steam and Epic).
2. Extract and overwrite into your *Hell Let Loose* root directory (next to `HLL.exe` on Steam or `HLLEpicGamesStore.exe` on Epic).
3. Run **`单机控制台.exe`** (switch language via the top-right dropdown — 8 languages included) and click **Save & Launch Solo**.
4. Press **`F8`** or **`Insert`** anytime in-game to toggle the live control panel (Borderless Windowed recommended).

---

## Build From Source

### Requirements
- Windows 10 / 11 (64-bit)
- **MinGW-w64 x86_64 (`g++` with C++17)** in `PATH` (or MSYS2 / `C:\mingw64`)
- **.NET Framework 4.x (`csc.exe`)** — built into Windows 10/11
- [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) runtime (`dwmapi.dll`, `ue4ss\UE4SS.dll`, `Mods\shared\`)

### One-Click Build
```bat
build_all.bat
```
Builds all 4 binaries (`main.dll`, `HLLoffline_shim.dll`, `HLLoffline_start.exe`, and `单机控制台.exe`).

### Cloud Hub & Auto-Update Server
See [`CloudHub/部署说明.md`](CloudHub/部署说明.md) — zero-dependency Python 3.8+ `asyncio` service hosting the server browser, UDP relay, `/api/version`, and `/download/<file>`.

---

## Project Structure

```text
├── build_all.bat                           # One-click build for C++ core, shim/launcher, and C# console
├── Mods/README.txt                         # Drop-in external Mod packs directory guide
├── docs/MOD_DEV_GUIDE.md                   # Mod Pack v2 developer guide & manifest specification
├── tools/                                  # Mod pack validation & ZIP packaging tools
├── CloudHub/                               # Zero-dependency Lobby + UDP Relay + Auto-Update HTTP server
│   ├── hll_hub.py
│   ├── version.json
│   ├── install_hub.sh
│   └── 部署说明.md
└── HLL/Binaries/Win64/ue4ss/
    ├── UE4SS-settings.ini
    └── Mods/
        ├── mods.txt
        ├── HLLoffline_start/Scripts/
        │   ├── main.lua
        │   └── mod_host.lua                # Drop-in Mod Host runtime (reskins, scene overrides, audio)
        └── HLLBotFix/
            ├── solo.ini / bays.tsv / vehicles.tsv / ability_assets.tsv
            └── src/
                ├── dllmain.cpp             # Steam+Epic signature-verified VTable & code patches
                ├── binary_profile.h        # Runtime Steam/Epic binary detector
                ├── ai_engine.{h,cpp}       # Infantry AI combat, drop-down locomotion & director
                ├── nav_recast.{h,cpp}      # 3D Recast/Detour tiled navmesh (v7 + DROP_DOWN)
                ├── solo_tank_control.{h,cpp}# War Thunder 3P/Optic solo tank control & zero-shake camera
                ├── mesh_renderer.{h,cpp}   # D3D11 2D/3D overlay renderer (8-lang tank HUD + Mod 3D props)
                ├── mod_loader.{h,cpp}      # Mod pack manifest parser & runtime loader
                ├── mod_audio.{h,cpp}       # Built-in dynamic BGM / radio audio mixer
                ├── tank_*.{h,cpp}          # AI tank driving, FCS, HE bombardment & crew coordination
                ├── armor_director.{h,cpp}  # Armor balance director
                ├── faction_override.{h,cpp}# Custom faction & commander ability overrides
                ├── HLLoffline_shim.cpp     # Unified Steam/Epic offline EOS shim
                ├── HLLoffline_start.cpp    # Unified Steam/Epic launcher
                ├── FieldPanel.cs           # 8-language launcher, PvE lobby & auto-updater UI
                ├── recast/                 # Recast & Detour (zlib license)
                └── tests/                  # C++ behavior tests & C# UI tests
```

## License & Credits

- Original code licensed under the **[MIT License](LICENSE)**.
- **[Recast & Detour](HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt)** © Mikko Mononen (zlib License).
- Powered by **[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)**.
