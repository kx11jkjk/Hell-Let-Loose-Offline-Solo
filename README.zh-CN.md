<div align="center">

# 《人间地狱 / Hell Let Loose》单机离线 AI & 联机自建服整合包（Steam / Epic 通用）

**面向《人间地狱（Hell Let Loose）》的完整离线单机与多人协作 PvE 沙盒：Steam & Epic 双平台单包通用、原生 C++ Recast/Detour 3D 寻路与高低落差/陡坡导航、全自动坦克与装甲导演、全兵种套装与服饰/DLC 解锁、云中转在线联机大厅与自动检查更新。**

[![Version](https://img.shields.io/badge/Version-v1.0.4-brightgreen.svg)](#快速上手使用-releases-整合包)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Steam%20%2B%20Epic%20Win64-0078D6.svg)](#快速上手使用-releases-整合包)
[![Engine](https://img.shields.io/badge/Core-C%2B%2B17%20%2B%20Lua%205.4%20%2B%20C%23-green.svg)](#项目结构)

[English](README.md) · **简体中文** · [繁體中文](docs/i18n/README.zh-TW.md) · [日本語](docs/i18n/README.ja.md) · [한국어](docs/i18n/README.ko.md) · [Deutsch](docs/i18n/README.de.md) · [Français](docs/i18n/README.fr.md) · [Русский](docs/i18n/README.ru.md)

</div>

---

> [!CAUTION]
> **仅限单机离线及私人 PvE 联机游玩 —— 严禁带着本 Mod 进入官方联机 / EAC 服务器！**
>
> 需要联机打官服时，只需将 `HLL\Binaries\Win64\dwmapi.dll` 临时改名为 `dwmapi.dll.bak`，再通过 Steam / Epic 原版启动器进入即可；想回单机时改回 `dwmapi.dll` 并从 `单机控制台.exe` 启动。

---

## 核心特性（v1.0.5 Steam & Epic 通用版）

### 战雷单人坦克操控、边缘 GR 界内保护、防消失优化与全地图解锁
- **战雷模式单人操控坦克（`SoloTankMode=2`）**：上车首帧自动切换至车长位，**4 层彻底消除刚上车镜头晃动**；支持第三人称越肩视角（`V` 切换 3P / 车长 1P）、**`右键` 瞬切战雷风格圆形炮镜**（真实弹道密位刻度 + 滚轮双向无黑边缩放）、**按住 `Shift` 在第三人称与炮镜双视角按原版 `0.20x` 慢速精瞄**、**打开战术地图（`M`）时支持 `WASD` 边看图边开车且炮塔冻结**、自由切换 `F1/F2/F3` 座位（切入炮手/驾驶位自动恢复原生炮镜与仪表 UI）、按原版车种还原侦察车 ~42 km/h 极速与彪马/戴姆勒 31 km/h 倒车、`E` 引擎开关、`左键` 主炮、**`空格` 按住同轴机枪连发**、`1/2/3` 实时切弹与高亮指示；底部配备 **8 国语言清晰标注战术 HUD**，暂停 / 地图 / 退出主菜单自动零残留清理。
- **地图边缘系统 GR 界内硬保护 & 蓝区优先防深插**：直接接入游戏原生 `UMapMeta` 网格、`bRestricted` 扇区限制与 `TurnBackAreas` 精确碰撞测距（带 15–20m 复活圈余量），边缘争夺点自动向内侧选址；开局进攻 GR 严禁因水沟/池塘跳过己方蓝区直接插进敌军红区纵深。
- **Bot 玩家视野防消失保护**：新增玩家近场（`<65m`）与 65–140m 视线（LOS）禁瞬移护栏，远距重部署与坦克缩编优先回收已阵亡/远距槽位或延迟至阵亡退役，彻底杜绝 Bot 当面凭空消失。
- **工事全自由建造与无地形限制（`InstantFreeBuild=1`）**：彻底修复铁丝网、修理站、碉堡、比利时大门、路障等工兵蓝图因团队上限字段覆写导致的无法放置与懒加载锤建失败问题；全面取消工事放置与锤建阶段的坡度、重叠碰撞、水域深度、视线遮挡与红区/总部地形限制（同时保留空天拒放与 `±25°` 自然贴地倾角防侧翻），陡坡、桥梁、战壕、废墟与岩石均可顺滑放置并秒锤成型。
- **双人 AI 坦克自动补位（`TankAutoCrew=1`）**：登上 AI 坦克时 AI 车组自动补齐空位（玩家开车 AI 打炮、玩家打炮 AI 开车、玩家坐车长位 AI 自动驾控与开火）；HQ 空载与玩家手动刷出的空载严格保持无人，不塞 AI。
- **动态天气 & 正式版全地图解锁**：支持在控制台开启局内动态天气循环（`DynamicWeather`），并自动扫描解锁正式版全部地图与图层。
- **步兵 AI 拟真战斗与雷马根大桥治理**：彻底修复隔墙透视开火；按难度分档散布与瞄准部位（低难度大散布、中难度优先躯干、最高难度精准爆头）；彻底消除步兵奔跑滑步/蟹行（`crabRun = 0.00%`）；系统性治理复杂地形卡死并新增找掩体战术动作；优化攻防模式掉点刷点节奏；雷马根鲁登道夫大桥南北桥头高架铁轨部署永久 GR（掉点 1 秒自动原地重建，步兵直接沿铁轨冲桥零下水）。

### Steam + Epic 单包双平台原生兼容
- **自动识别双版本**：自动适配 Steam (`HLL-Win64-Shipping.exe`) 与 Epic Games Store (`HLLEpicGamesStore-Win64-Shipping.exe`)，完整支持中文/空格安装路径。
- **零网络错误离线进入**：内置离线 Engagement 绕过与 EOS/Xplay 兼容层，修复 Epic 离线启动后按任意键提示「发生网络错误」及进图 `EosId is empty` 闪退问题，即使无外网亦可顺畅进入主菜单与战场。
- **单机全解锁全部套装与服饰/DLC**：在兵营、局内配装及服务端部署校验层（`Server_ValidateDeployOptions`）全解锁全部 17 个兵种高阶武器套装及全部制服、头盔、头部与 DLC 部队外观，彻底解决未解锁装备点击部署一直读秒卡死的问题。

### 原生 C++ 步兵 AI、3D 高低落差/陡坡导航与战术导演
- **Recast/Detour 3D 导航（v7 网格缓存）**：支持全图 3D 导航网格烘焙、磁盘异步缓存、跨水体检测、翻墙越障，以及全新 **`POLYAREA_DROP_DOWN` 落差/陡坡下行网格链接**（支持步兵 AI 从最高 3.2m 落差平台及 44°–68° 陡坡顺滑下行，同时严格屏蔽坦克跌落悬崖）。
- **攻防 & 全面战争智能导演**：小队 OP 优先出生与前推、丢点极速回防、进攻方巩固窗口、大编制多 GR 与侧翼红区渗透 GR、防屋顶/水下生成校验。
- **纯原版 3P 战场枪声与拟真火力**：修复 ListenServer 音频缓存，AI 枪声 100% 走原版 3P 距离衰减与混响管线；支持实时调节自动武器点射间隔与反坦克火箭筒猎杀行为。

### 全自动坦克车组、自行火炮与自定义阵营
- **简化高稳 AI 坦克驾驶 + 火控**：AI 坦克自主规避草墙/障碍、优先正面对敌、同轴/航向机枪协同清步兵、优先猎杀敌军反坦克兵、无坦克目标时自动切换高爆弹（HE）轰击掩体后步兵与敌方 OP、掉水自毁与卡死回拉。
- **自定义阵营自由对战**：支持德/美/苏/英/DAK/英第八集团军跨战区混战与同阵营内战，同步替换步兵装备、基地载具与指挥官支援技能。

### 联机大厅、PvE 协作自建服与云端自动检查更新
- **联机大厅（真人+BOT vs 全BOT）**：内置在线服务器列表与云中转建房（同时支持局域网直连），支持 PvE 同阵营锁定、进 1 真人自动踢 1 友军 AI（退出自动补回）及一键 PvE 挂机服。
- **启动器云端自动检查更新**：每次打开 `单机控制台.exe` 后台静默向服务端（`CloudHub/hll_hub.py` 的 `/api/version`）检查版本；发现新版时弹窗展示更新日志，玩家可自由选择「立即更新（支持自动下载覆盖并保留 `solo.ini`）」「浏览器下载」「忽略此版本」或「稍后再说」，并内置「检查更新」手动入口。
- **8 语言局内实时悬浮控制台（`F8` / `Insert`）**：支持中/繁/英/日/韩/德/法/俄 8 语言，兼容 NVIDIA `Alt+Z` 录屏。
- **即插即用多 Mod 扩展启动器（`Mods\`）**：支持一键安全导入 ZIP、多 Mod 勾选叠加与 ▲/▼ 优先级排序、冲突检测、事务式部署与一键还原纯净原版；全面兼容社区皮肤包（`.pak` / 零 SDK PNG+Lua / DX11 3D `.obj` 挂件）、内置多状态动态 BGM 曲库（直接播放 MP3/WAV/FLAC/M4A）以及外部伴侣程序 + UE4SS 桥接插件（如 `HLL_RO2_BGM`）。开发者规范见 [`docs/MOD_DEV_GUIDE.md`](docs/MOD_DEV_GUIDE.md)。

> 问题反馈交流群：**QQ 群 `1127988475`**

---

## 快速上手（使用 Releases 整合包）

1. 前往本仓库 **Releases** 页面下载 **`HLL-Offline-Solo-Release.zip`**（Steam / Epic 通用单包）。
2. 解压并将全部文件直接覆盖到你的《Hell Let Loose》游戏根目录（Steam 为含 `HLL.exe` 的目录；Epic 为含 `HLLEpicGamesStore.exe` 的目录）。
   - *提示*：如杀毒软件误报拦截 `dwmapi.dll`、`UE4SS.dll`、`main.dll`、`HLLoffline_shim.dll`、`HLLoffline_start.exe` 或 `单机控制台.exe`，请先将游戏目录加入杀软白名单后再重新覆盖。
3. 双击游戏根目录下的 **`单机控制台.exe`**，确认顶部状态栏识别为 `[Steam]` 或 `[Epic]`，点击右下角 **保存并启动单机** 即可。
4. 局内随时按 **`F8`** 或 **`Insert`** 呼出或隐藏悬浮控制台（建议游戏使用**无边框窗口**模式）。
5. 联机开房 / 加入好友房间请点击底部 **联机大厅 / PvE**，详细步骤见 [`局域网联机与PvE自建服教程.md`](局域网联机与PvE自建服教程.md)。

---

## 从源码编译

### 环境要求
- Windows 10 / 11（64 位）
- **MinGW-w64 x86_64（支持 C++17 的 `g++`）** — 加入 `PATH` 或安装在 `C:\mingw64` / `C:\msys64\mingw64`
- **.NET Framework 4.x（`csc.exe`）** — Windows 10 / 11 系统自带
- 运行时需配合 [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)（`dwmapi.dll`、`ue4ss\UE4SS.dll`、`Mods\shared\`）

### 一键编译
在仓库根目录运行：

```bat
build_all.bat
```

将自动编译生成全部 4 个原生二进制文件（Steam / Epic 通用）：
- `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\dlls\main.dll`（C++17 原生核心 + Recast/Detour）
- `HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\dlls\HLLoffline_shim.dll`（Steam/Epic 离线 EOS 垫片）
- `HLLoffline_start.exe`（Steam/Epic 通用启动器）
- `单机控制台.exe`（8 语言启动器、云更新与局内悬浮控制台）

### 云端联机大厅 & 自动更新服务端部署
详见 [`CloudHub/部署说明.md`](CloudHub/部署说明.md)，支持零依赖部署到任意 Linux 云服务器（Python 3.8+ 标准库）。

---

## 项目结构

```text
├── build_all.bat                           # 一键编译 C++ 核心、离线启动器与 C# 控制台
├── 局域网联机与PvE自建服教程.md              # 局域网 / 云中转联机与 PvE 建房教程
├── Mods/README.txt                         # 即插即用 Mod 扩展目录说明
├── docs/MOD_DEV_GUIDE.md                   # Mod Pack v2 开发者规范文档
├── tools/                                  # Mod 包校验与打包工具脚本
├── CloudHub/                               # 零依赖云端大厅 + UDP 中转 + 自动更新服务端
│   ├── hll_hub.py                          # 大厅 API + UDP 隧道 + /api/version + /download/
│   ├── version.json                        # 在线版本配置（热读取，无需重启服务）
│   ├── install_hub.sh                      # Linux systemd 一键安装/升级脚本
│   └── 部署说明.md
└── HLL/Binaries/Win64/ue4ss/
    ├── UE4SS-settings.ini                  # 推荐 UE4SS 配置（高帧率且兼容 Alt+Z）
    └── Mods/
        ├── mods.txt                        # 启用 HLLBotFix 与 HLLoffline_start
        ├── HLLoffline_start/
        │   └── Scripts/
        │       ├── main.lua                # 对局编排、OP/GR、小队编制、装甲车队与 PvE 联机逻辑
        │       └── mod_host.lua            # 即插即用 Mod 宿主运行时（材质换肤/场景扩展/音频）
        └── HLLBotFix/
            ├── solo.ini                    # 实时热重载默认配置
            ├── bays.tsv / vehicles.tsv / ability_assets.tsv
            └── src/
                ├── dllmain.cpp             # Steam+Epic 双平台签名校验挂钩、全解锁与离线认证绕过
                ├── binary_profile.h        # Steam / Epic 运行时目标识别
                ├── ai_engine.{h,cpp}       # 步兵战斗、落差/陡坡下行与战术导演
                ├── nav_recast.{h,cpp}      # Recast/Detour 3D 导航（v7 缓存 + DROP_DOWN 链接）
                ├── solo_tank_control.{h,cpp}# 战雷风格单人坦克操控、零晃动镜头与滚轮/机枪接管
                ├── mesh_renderer.{h,cpp}   # D3D11 2D/3D 渲染器（8 语言坦克 HUD + Mod 3D 挂件）
                ├── mod_loader.{h,cpp}      # Mod 清单解析与运行时加载器
                ├── mod_audio.{h,cpp}       # 内置动态 BGM / 电台音频引擎
                ├── tank_*.{h,cpp}          # AI 坦克驾驶、火控、HE 溅射与车组协同
                ├── armor_director.{h,cpp}  # 装甲平衡导演
                ├── faction_override.{h,cpp}# 跨阵营自定义对战与指挥官技能替换
                ├── HLLoffline_shim.cpp     # Steam/Epic 离线 EOS 垫片
                ├── HLLoffline_start.cpp    # Steam/Epic 通用启动器
                ├── FieldPanel.cs           # 8 语言控制台、联机大厅与自动更新弹窗
                ├── recast/                 # Recast & Detour 第三方库（zlib 协议）
                └── tests/                  # C++ 行为单测与 C# 8 语言布局单测
```

---

## 开源协议与致谢

- 本项目自研源码基于 **[MIT License](LICENSE)** 开源。
- **[Recast & Detour](HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt)** © Mikko Mononen（zlib 协议）。
- 依赖 **[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)** 提供 UE4 模组运行时框架。
- *Hell Let Loose* 为其各自版权方注册商标，本项目为非商业、纯离线单机爱好者 Mod。
