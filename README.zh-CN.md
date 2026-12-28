<div align="center">

# 《人间地狱 / Hell Let Loose》单机离线 AI 整合包

**面向《人间地狱（Hell Let Loose）》的完整离线单机沙盒：原生 C++ Recast/Detour 3D 寻路与战术导演、全自动坦克与装甲平衡系统、纯原版 3P 战场音效以及 8 语言局内实时修改器。**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#从源码编译)
[![Engine](https://img.shields.io/badge/Core-C%2B%2B17%20%2B%20Lua%205.4%20%2B%20C%23-green.svg)](#项目结构)

[English](README.md) · **简体中文** · [繁體中文](docs/i18n/README.zh-TW.md) · [日本語](docs/i18n/README.ja.md) · [한국어](docs/i18n/README.ko.md) · [Deutsch](docs/i18n/README.de.md) · [Français](docs/i18n/README.fr.md) · [Русский](docs/i18n/README.ru.md)

</div>

---

> [!CAUTION]
> **仅限单机离线游玩 —— 严禁带着本 Mod 进入官方联机 / EAC 服务器！**
>
> 需要联机打官服时，只需将 `HLL\Binaries\Win64\dwmapi.dll` 临时改名为 `dwmapi.dll.bak`，再通过 Steam / Epic 原版启动器进入即可；想回单机时改回 `dwmapi.dll` 并从 `HLLSoloConsole.exe` 启动。

---

## 核心特性

### 原生 C++ 步兵 AI 与战术导演系统
- **实时 3D Recast/Detour 导航与群体避障**：支持全图 3D 导航网格烘焙与磁盘缓存（`navcache`），AI 具备翻墙越障、寻找掩体、烟雾掩护、手雷投掷与多路包抄能力。
- **攻防 & 全面战争导演节奏联动**：
  - **小队 OP 优先出生、散开与前推**：小队成员最高优先从自家安全 OP 出生；友方 OP 强制保持 `>= 65m` 间距防聚团挨炸；进攻方随推进持续前推 OP，防守方按 360° 扇面散开并在外围自动刷新 OP。
  - **丢点极速回防 + 进攻方巩固缓冲期**：据点失守瞬间，防守方 20 秒内极速回防重部署（小队长最优先 `1.2–2.25s` 回点散开建 OP）；进攻方占点后自动保留 `25–28s` 巩固整编窗口，再展开下一轮总攻。
  - **攻防模式专属 GR 机制**：防守方开局即在全部 5 个己方据点预置 GR，退到新防点后自动补建后方回防 GR（`def_rear`）；进攻方拿点后自动在点内生成永久 GR；玩家打攻防防守方时自动在地图正中生成跑图 GR；内置**攻防僵局侧翼红区 GR**（激活时间 `30–900` 秒实时可调）。
- **纯原版 3P 战场枪声与拟真火力**：
  - 从底层修复 ListenServer 音频缓存，让所有 AI 枪声 100% 走原版 3P 距离衰减与混响管线，玩家自身 1P 音效零改动。
  - 支持局内实时调节**全自动 / 机枪点射间隔**（`0–10` 秒，默认 `4` = 3–5 秒战术点射，`0` = 持续连发）；每队机枪手上限 2–3 名（德军固定 MG42）。
  - 全阵营（美/德/英/苏）AI 反坦克兵自动选用带火箭筒的原生套装（巴祖卡 / 铁拳筒 / PIAT）并主动猎杀敌方坦克。

### 全自动坦克车组与装甲平衡导演
- **完整装甲作战**：AI 坦克自主驾驶寻路、炮塔稳定、AP/HE 弹道提前量与重力解算、战位机动与纯 3D 外部音效隔离。
- **装甲平衡导演**：战局内开关实时生效，检测一方重坦形成优势时自动为弱势方增援猎杀反制坦克。
- **实用体验优化**：**全载具 1 秒快速点火**（坦克/侦察车/半履带/卡车/吉普通用）、快速切座、炮镜防黑屏保护、一键**删除所有坦克**（不影响后续自动刷车）。

### 指挥官沙盒与 8 语言局内悬浮控制台（`F8` / `Insert`）
- **指挥官同时并发打击上限可调（1–50 发）**：实时调整 `CmdMaxStrikes`（默认 `5`，最高 **`50`**），支持多点同步投放轰炸、炮击/喀秋莎、精确轰炸与扫射。
- **全兵种全套装自动解锁**：单机内直接解锁全部兵种与全部武器套装（含指挥官与反坦克高阶套装）。
- **8 语言实时悬浮控制台（`FieldPanel.cs`）**：局内随时按 **`F8`** 或 **`Insert`** 呼出/隐藏，所有设置约 1 秒内实时生效（人数、难度、点射间隔、装甲、指挥官上限、制服外观、地图敌情独立开关、刷载具、6 档性能优化等）。
- **兼容 NVIDIA `Alt+Z` 录屏**：默认关闭 UE4SS 调试窗口，零冲突且更高帧率。

---

## 快速上手（使用 Releases 整合包）

1. 前往本仓库 **Releases** 页面下载已打包好的整合包（`HLL-Offline-Solo-Release.zip`）。
2. 解压并将全部文件直接覆盖到你的《Hell Let Loose》游戏根目录（与 `HLL.exe`、`HLL\` 在同一层）。
   - *提示*：如杀毒软件拦截 `dwmapi.dll`、`UE4SS.dll` 或 `HLLSoloConsole.exe`，请将游戏目录加入信任白名单后重新覆盖。
3. 双击游戏根目录下的 **`HLLSoloConsole.exe`**，点击右下角 **保存并启动单机** 即可离线启动游戏。
4. 进主菜单后点 **参军 / Enlist**，任选地图与模式（全面战争 / 攻防 / 遭遇战）直接开打。
5. 局内随时按 **`F8`** 或 **`Insert`** 呼出或隐藏悬浮控制台（建议游戏使用**无边框窗口**模式）。

---

## 切换回官服联机 / 彻底卸载

- **临时切换联机**：将 `HLL\Binaries\Win64\dwmapi.dll` 改名为 `dwmapi.dll.bak`，用 Steam / Epic 正常启动即可。
- **彻底卸载还原**：删除游戏根目录下的以下 5 项即可 100% 恢复纯净游戏：
  1. `HLLSoloConsole.exe`
  2. `HLLoffline_start.exe`
  3. `使用教程.txt`（如有）
  4. `HLL\Binaries\Win64\dwmapi.dll`
  5. `HLL\Binaries\Win64\ue4ss\`（整个文件夹）

---

## 从源码编译

### 环境要求
- Windows 10 / 11（64 位）
- **MinGW-w64 x86_64（支持 C++17 的 `g++`）** — 加入 `PATH` 或安装在 MSYS2 / `C:\mingw64`
- **.NET Framework 4.x（`csc.exe`）** — Windows 10 / 11 系统自带
- 运行时需配合 [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)（`dwmapi.dll`、`ue4ss\UE4SS.dll`、`Mods\shared\`）

### 一键编译
在仓库根目录直接运行：

```bat
build_all.bat
```

将自动编译生成：
- `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\dlls\main.dll`（C++17 原生核心 + Recast/Detour）
- `HLLSoloConsole.exe`（8 语言 WinForms 启动器与局内悬浮面板）

### 自动化测试
- **C++ AI 与导演单测**：`HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src\tests\behavior.cpp`
- **C# 控制台与 8 语言布局单测**：`HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src\tests\PanelTests.cs`

---

## 项目结构

```text
HLL/Binaries/Win64/ue4ss/
├── UE4SS-settings.ini                  # 推荐 UE4SS 配置（高帧率且兼容 Alt+Z）
└── Mods/
    ├── mods.txt                        # 启用 HLLBotFix 与 HLLoffline_start
    ├── HLLoffline_start/
    │   └── Scripts/main.lua            # 对局编排、OP/GR 系统、小队编制、装甲车队调度
    └── HLLBotFix/
        ├── solo.ini                    # 实时热重载配置（默认均衡档）
        ├── bays.tsv / vehicles.tsv     # 地图载具刷新位与车型分类数据
        └── src/
            ├── dllmain.cpp             # 字节签名校验虚表挂钩（音效、1秒点火、50并发打击、全解锁、敌情）
            ├── ai_engine.{h,cpp}       # 步兵战斗、点射控制、反坦克火箭筒与战术导演
            ├── armor_director.{h,cpp}  # 装甲平衡导演与猎杀车逻辑
            ├── tank_*.{h,cpp}          # AI 坦克驾驶平台、车组与火控解算
            ├── nav_recast.{h,cpp}      # 3D Recast/Detour 导航网格与群体避障
            ├── FieldPanel.cs           # 8 语言实时悬浮控制台
            └── recast/                 # Recast & Detour 第三方库（zlib 协议）
```

> **二进制安全机制**：所有原生内存挂钩在启动时均执行严格的字节签名校验，若未来游戏版本更新导致签名不匹配会自动拒绝打补丁，避免崩溃。

---

## 开源协议与致谢

- 本项目自研源码基于 **[MIT License](LICENSE)** 开源。
- **[Recast & Detour](HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt)** © Mikko Mononen（zlib 协议）。
- 依赖 **[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)** 提供 UE4 模组运行时框架。
- *Hell Let Loose* 为其各自版权方注册商标，本项目为非商业、纯离线单机爱好者 Mod。
