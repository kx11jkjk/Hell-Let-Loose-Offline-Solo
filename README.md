<div align="center">

# Hell Let Loose — Offline Solo Mod & AI Overhaul

**A complete offline single-player sandbox, native C++ Recast/Detour AI engine, armor warfare director, and 8-language live in-game control panel for *Hell Let Loose*.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#requirements)
[![Engine](https://img.shields.io/badge/Core-C%2B%2B17%20%2B%20Lua%205.4%20%2B%20C%23-green.svg)](#architecture)

**English** · [简体中文](README.zh-CN.md) · [繁體中文](docs/i18n/README.zh-TW.md) · [日本語](docs/i18n/README.ja.md) · [한국어](docs/i18n/README.ko.md) · [Deutsch](docs/i18n/README.de.md) · [Français](docs/i18n/README.fr.md) · [Русский](docs/i18n/README.ru.md)

</div>

---

> [!CAUTION]
> **OFFLINE SINGLE-PLAYER ONLY — NEVER USE ON ONLINE / EAC SERVERS!**
>
> Before joining official multiplayer servers, rename or remove `HLL\Binaries\Win64\dwmapi.dll` (e.g. to `dwmapi.dll.bak`) and launch the game normally via Steam / Epic Games. To return to offline solo mode, restore `dwmapi.dll` and launch via `HLLSoloConsole.exe`.

---

## Key Features

### Native C++ Infantry AI & Tactical Director
- **Real-Time 3D Recast/Detour Navigation & DetourCrowd**: Dynamic 3D NavMesh tile streaming with disk caching (`navcache`), multi-lane flanking, cover-seeking, vaulting, smoke & frag grenade tactics.
- **Tactical Director & Sector Transition Pacing**:
  - **Offensive & Warfare Modes**: Multi-playbook attacker & defender coordination (`MassedWave`, `FireAndManeuver`, `ArmorSpearhead`, `MultiAxisPincer`, `ForwardScreen`, `ArmorAnchorDefense`, `ActiveCounterPush`, `DispersedElastic`).
  - **Squad OP-First Spawning & Spread**: Squads prioritize spawning on their own safe Outposts; friendly OPs enforce `>= 65m` spacing to prevent bombing wipes, continuously push forward on attack, and fan out across a 360° perimeter on defense.
  - **Fast Fallback & Attacker Consolidation Grace**: When a strongpoint falls, defenders rapidly recall (Squad Leaders first in `1.2–2.25s`) to rebuild dispersed OPs, while attackers consolidate for `25–28s` before launching the next assault.
  - **Offensive Garrison System**: All 5 defending strongpoints pre-placed with garrisons from match start, automatic rear backup garrison (`def_rear`) on the active strongpoint, automatic attacker garrison inside every captured strongpoint, optional center-map travel garrison when the player defends, and configurable **Stalemate Red-Zone Flank Garrison** timer (`30–900s`).
- **Authentic Combat & Pure Vanilla 3P Audio**:
  - ListenServer 3P audio pipeline fix routes all bot weapons/pawns natively through HLL's 3D `NotLocalPlayer` + `USoundNodeHLLDistanceCrossFade` without altering player 1P audio.
  - Configurable **Full-Auto / MG Burst Interval** (`0–10s`, default `4` = 3–5s tactical bursts; `0` = sustained fire), capped at 2–3 Machine Gunners per team (Axis MGs use MG42).
  - All faction AI Anti-Tank bots equip native rocket-launcher loadouts (`Bazooka`, `Panzerschreck`, `PIAT`) and actively engage enemy armor.

### Autonomous Tank Crew AI & Armor Director
- **Full Tank Warfare**: Autonomous AI tank driving, turret stabilization, ballistic lead/gravity FCS (AP & HE), hull-down repositioning, and native vehicle audio isolation.
- **Armor Balance Director**: Live in-match toggleable director that detects heavy armor dominance and dispatches counter-hunter tanks.
- **Quality of Life**: **1-second engine ignition** across all drivable vehicles (tanks, recon, halftracks, trucks, jeeps), fast seat switching, optic-safe camera fade guards, and one-click **Delete All Tanks** without breaking future auto-spawns.

### Commander, Sandbox & 8-Language Live Control Panel (`F8` / `Insert`)
- **Up to 50 Simultaneous Commander Strikes**: Live-configurable `CmdMaxStrikes` (`1–50`) supporting multi-placement Bombing Runs, Artillery/Katyusha Barrages, Precision Strikes, and Strafing Runs.
- **All Loadouts Unlocked**: Unlocks all roles & loadouts natively in offline matches (including Commander and Anti-Tank tiers).
- **8-Language Live Overlay (`FieldPanel.cs`)**: Press **`F8`** or **`Insert`** anytime in-game to tweak bot counts, difficulty, fire rate, burst intervals, armor, commander limits, uniforms, map enemy intel (separate toggles for infantry/vehicles/spawns), vehicle spawner, and 6-tier performance presets (~1s live sync).
- **NVIDIA `Alt+Z` Friendly**: UE4SS debug overlay is disabled by default for maximum FPS and zero overlay conflict.

---

## Quick Start (Prebuilt Release)

1. Download the latest prebuilt release archive (`HLL-Offline-Solo-Release.zip`) from the **Releases** page.
2. Extract and overwrite all files into your *Hell Let Loose* game root directory (the same folder containing `HLL.exe` and the `HLL\` folder).
   - *Tip*: If Windows Defender or antivirus quarantines `dwmapi.dll`, `UE4SS.dll`, or `HLLSoloConsole.exe`, add the game directory to your exclusions and re-extract.
3. Double-click **`HLLSoloConsole.exe`** in the game root directory, pick your preferred language (top-right dropdown) and settings, then click **Save & Launch Solo**.
4. From the main menu, click **Enlist** and select any map/mode (`Warfare`, `Offensive`, `Skirmish`) to start playing immediately.
5. Press **`F8`** or **`Insert`** anytime during a match to open or hide the live overlay control panel.

> **Recommended**: Set the in-game video display mode to **Borderless Windowed** for seamless `F8` overlay switching.

---

## Switching Back to Online Multiplayer / Uninstalling

- **Temporary switch to Online**: Rename `HLL\Binaries\Win64\dwmapi.dll` to `dwmapi.dll.bak` and launch via Steam / Epic Games.
- **Complete uninstall**: Delete these 5 items from your game root directory:
  1. `HLLSoloConsole.exe`
  2. `HLLoffline_start.exe`
  3. `使用教程.txt` (if present)
  4. `HLL\Binaries\Win64\dwmapi.dll`
  5. `HLL\Binaries\Win64\ue4ss\` (entire folder)

---

## Building from Source

### Requirements
- Windows 10 / 11 (x64)
- **MinGW-w64 x86_64 (`g++` with C++17)** — in `PATH` or installed under MSYS2 / `C:\mingw64`
- **.NET Framework 4.x (`csc.exe`)** — built into Windows 10 / 11
- [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) runtime (`dwmapi.dll` + `ue4ss\UE4SS.dll` + `Mods\shared\`) for running inside the game

### Compile
Run the root build script:

```bat
build_all.bat
```

This builds:
- `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\dlls\main.dll` (native C++17 core + Recast/Detour)
- `HLLSoloConsole.exe` (8-language WinForms launcher & `F8` live control panel)

### Automated Tests
- **C++ AI & Director tests**: `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src\tests\behavior.cpp`
- **C# Control Panel & 8-language layout tests**: `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src\tests\PanelTests.cs`

---

## Architecture

```text
HLL/Binaries/Win64/ue4ss/
├── UE4SS-settings.ini                  # Recommended runtime settings (Alt+Z & perf friendly)
└── Mods/
    ├── mods.txt                        # Enables HLLBotFix + HLLoffline_start
    ├── HLLoffline_start/
    │   └── Scripts/main.lua            # Match orchestration, OP/GR systems, squad rosters, fleet manager
    └── HLLBotFix/
        ├── solo.ini                    # Live-reloaded configuration (default balanced profile)
        ├── bays.tsv / vehicles.tsv     # Verified map vehicle bays & class definitions
        └── src/
            ├── dllmain.cpp             # Byte-verified VTable hooks (audio, ignition, strikes, loadouts, map intel)
            ├── ai_engine.{h,cpp}       # Infantry combat, burst control, AT rockets & tactical director
            ├── armor_director.{h,cpp}  # Armor Balance Director & hunter tank logic
            ├── tank_*.{h,cpp}          # Autonomous tank platform, crew & ballistic FCS
            ├── nav_recast.{h,cpp}      # 3D Recast/Detour NavMesh & DetourCrowd integration
            ├── FieldPanel.cs           # 8-language live control panel
            └── recast/                 # Recast & Detour library (zlib License)
```

> **Binary Safety**: All memory hooks and function bindings perform strict byte-signature verification against `HLL-Win64-Shipping.exe` on startup and safely refuse to patch if the game binary updates to an unrecognized version.

---

## License & Credits

- Project source code is licensed under the **[MIT License](LICENSE)**.
- **[Recast & Detour](HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt)** © Mikko Mononen (zlib License).
- Powered by **[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)**.
- *Hell Let Loose* is a trademark of its respective owners. This is an unofficial, non-commercial offline single-player mod.
