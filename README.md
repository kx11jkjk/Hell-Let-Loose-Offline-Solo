<div align="center">

# Hell Let Loose — Offline Solo AI & Co-op PvE Mod (Steam & Epic Universal)

**A complete offline single-player & co-op PvE sandbox for *Hell Let Loose* (unified Steam & Epic Games Store support): native C++17 Recast/Detour 3D navigation with ledge/steep-slope drop-down links, autonomous AI tank crews & armor director, full loadout & cosmetics/DLC unlock, built-in cloud relay lobby, and auto-updater.**

[![Version](https://img.shields.io/badge/Version-v1.0.2-brightgreen.svg)](#quick-start-prebuilt-release)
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

## Highlights (v1.0.2 — Unified Steam & Epic Build)

- **Unified Steam & Epic Support**: Single package auto-detects both Steam (`HLL-Win64-Shipping.exe`) and Epic Games Store (`HLLEpicGamesStore-Win64-Shipping.exe`) with full Unicode/Chinese path support.
- **Offline Engagement Bypass**: Eliminates "A network error has occurred" on Epic/offline Press-Any-Button and fixes the `Couldn't spawn player: EosId is empty` travel assert.
- **Full Loadouts & Cosmetics/DLC Unlock**: Unlocks all 17 roles' loadouts and all uniforms, helmets, heads, skins, and DLC divisions across Barracks, in-match selection, and `Server_ValidateDeployOptions` (zero deploy countdown stalls on low-level accounts).
- **3D Recast/Detour Navigation (v7 Cache) + Ledge & Steep-Slope Descent**: Adds dedicated `POLYAREA_DROP_DOWN` off-mesh links (up to 3.2m ledges and 44°–68° slopes) with `bCanWalkOffLedges` enabled for infantry AI, while strictly excluding tanks from cliffs.
- **Autonomous AI Tanks, SPGs & Custom Factions**: Simplified stable AI tank locomotion, front-armor facing, coax/hull MG infantry suppression, HE cover/OP bombardment, custom cross-theater & civil-war faction matchups (infantry + vehicles + commander abilities).
- **Co-op PvE Lobby & Cloud Auto-Updater**: Built-in server browser + UDP cloud relay hosting (`CloudHub/hll_hub.py`), 1-for-1 human-replaces-AI balance, automatic startup version check against `/api/version` with ignore/update dialog, and 8-language in-game overlay (`F8` / `Insert`).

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
├── CloudHub/                               # Zero-dependency Lobby + UDP Relay + Auto-Update HTTP server
│   ├── hll_hub.py
│   ├── version.json
│   ├── install_hub.sh
│   └── 部署说明.md
└── HLL/Binaries/Win64/ue4ss/
    ├── UE4SS-settings.ini
    └── Mods/
        ├── mods.txt
        ├── HLLoffline_start/Scripts/main.lua
        └── HLLBotFix/
            ├── solo.ini / bays.tsv / vehicles.tsv / ability_assets.tsv
            └── src/
                ├── dllmain.cpp             # Steam+Epic signature-verified VTable & code patches
                ├── binary_profile.h        # Runtime Steam/Epic binary detector
                ├── ai_engine.{h,cpp}       # Infantry AI combat, drop-down locomotion & director
                ├── nav_recast.{h,cpp}      # 3D Recast/Detour tiled navmesh (v7 + DROP_DOWN)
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
