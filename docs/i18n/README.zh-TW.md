<div align="center">

# 《人間地獄 / Hell Let Loose》單機離線 AI 整合包

**專為《Hell Let Loose》打造的完整離線單機沙盒：原生 C++ Recast/Detour 3D 尋路與戰術導演、全自動戰車與裝甲平衡系統、原版 3P 戰場音效與 8 語言局內即時控制台。**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](../../LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#從原始碼編譯)

[English](../../README.md) · [简体中文](../../README.zh-CN.md) · **繁體中文** · [日本語](README.ja.md) · [한국어](README.ko.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Русский](README.ru.md)

</div>

---

> [!CAUTION]
> **僅供單機離線遊玩 —— 嚴禁攜帶本模組進入官方連線 / EAC 伺服器！**
>
> 連線前請將 `HLL\Binaries\Win64\dwmapi.dll` 暫時改名為 `dwmapi.dll.bak`，再透過 Steam / Epic 正常啟動即可；想回單機時改回 `dwmapi.dll` 並以 `HLLSoloConsole.exe` 啟動。

---

## 核心特色

- **原生 C++ 3D Recast/Detour 步兵 AI 與戰術導演**：支援 3D 導航網格快取（`navcache`）、多路包抄、掩體、煙霧與手榴彈協同作戰。
- **小隊 OP 優先出生、分散與前推**：隊員最高優先自自家安全 OP 復活，友方 OP 保持 `>= 65m` 間距防聚團遭轟炸；進攻持續前推、防守 360° 扇面散開更新 OP。
- **攻防模式 GR 與掉點節奏優化**：防守方開局全 5 點預置 GR，退守新點自動補後方回防 GR；進攻方奪點自動在點內建 GR；玩家打攻防防守方自動於地圖正中產生跑圖 GR；掉點後防守方極速回防重部署，進攻方保留 `25–28s` 鞏固緩衝期；內建可調式攻防僵局側翼紅區 GR 時間（`30–900` 秒）。
- **原版 3P 戰場音效與擬真火力**：修復 ListenServer 音效快取，AI 槍聲 100% 走原版 3P 距離衰減與混響；支援全自動/機槍點射間隔可調（`0–10` 秒，預設 3–5 秒點射），每隊機槍手上限 2–3 名（德軍 MG42）；全陣營 AI 反戰車兵自動選用火箭筒套裝。
- **全自動戰車與裝甲平衡導演**：自主駕駛、彈道解算、即時開關裝甲平衡導演、一鍵刪除所有戰車（不影響後續自動刷車）、全載具 **1 秒快速發動引擎**。
- **指揮官多點打擊與 8 語言即時控制台（`F8` / `Insert`）**：指揮官同時並發打擊上限可調 **`1–50` 發**（轟炸、砲擊/喀秋莎、精確轟炸、掃射），全兵種全套裝解鎖，支援 6 檔效能最佳化與 NVIDIA `Alt+Z` 錄影相容。

---

## 快速安裝與遊玩

1. 至 **Releases** 下載預建整合包壓縮檔，解壓並覆蓋至《Hell Let Loose》遊戲根目錄（與 `HLL.exe` 同層）。
2. 雙擊 **`HLLSoloConsole.exe`**（右上角可切換為繁體中文），點擊 **儲存並啟動單機**。
3. 主選單點擊 **參戰 / Enlist** 任選地圖與模式即可開玩；局內隨時按 **`F8`** 或 **`Insert`** 呼出懸浮面板（建議使用無邊框視窗模式）。

## 從原始碼編譯

需安裝 Windows x64 + MinGW-w64 (`g++` C++17) + 系統內建 .NET Framework 4.x (`csc.exe`)，於根目錄執行：

```bat
build_all.bat
```

## 授權條款

採用 [MIT License](../../LICENSE)，內含 [Recast & Detour](../../HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt)（zlib）並依賴 [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS)。
