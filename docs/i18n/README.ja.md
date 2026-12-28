<div align="center">

# Hell Let Loose — オフラインソロ MOD & AI オーバーホール

**『Hell Let Loose』向けの完全オフライン・シングルプレイヤー環境。ネイティブ C++ Recast/Detour 3D ナビゲーション、戦術ディレクター、自律戦車 AI、純正 3P 戦場オーディオ、8 言語対応ゲーム内ライブコンソールを搭載。**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](../../LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#ビルド手順)

[English](../../README.md) · [简体中文](../../README.zh-CN.md) · [繁體中文](README.zh-TW.md) · **日本語** · [한국어](README.ko.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Русский](README.ru.md)

</div>

---

> [!CAUTION]
> **オフライン専用 — 公式マルチプレイ / EAC サーバーでは絶対に使用しないでください！**
>
> オンライン対戦へ戻る際は、`HLL\Binaries\Win64\dwmapi.dll` を `dwmapi.dll.bak` にリネームし、Steam / Epic から通常起動してください。ソロへ戻す時は元の名前に戻して `HLLSoloConsole.exe` から起動します。

---

## 主な特徴

- **ネイティブ C++ Recast/Detour 歩兵 AI & 戦術ディレクター**：3D NavMesh キャッシュ（`navcache`）、遮蔽物利用、越障、スモーク・手榴弾戦術、多方面包囲に対応。
- **分隊 OP 優先リスポーン・分散・前進更新**：分隊員は自隊の安全な OP を最優先にスポーン。味方 OP 間隔 `>= 65m` で爆撃による一掃を防止し、攻撃時は前進更新、防衛時は 360° 全方位へ展開。
- **攻防戦（Offensive）GR と拠点陥落ペーシング**：防衛側全 5 拠点への初期 GR 事前配置、後退時の後方 GR 自動補完、攻撃側占領後の拠点内 GR 自動生成、防衛プレイヤー向けマップ中央移動用 GR、拠点陥落時の防衛高速再展開（分隊長優先 `1.2–2.25秒`）と攻撃側 `25–28秒` の再編成猶予、膠着時の側面赤ゾーン GR タイマー調整（`30–900秒`）。
- **純正 3P 戦場銃声 & 調整可能なバースト射撃**：ListenServer オーディオキャッシュを修正し、AI の銃声を 100% 純正 3P 距離減衰・リバーブで再生（プレイヤー 1P 音声は一切変更なし）。フルオート / 機関銃バースト間隔調整（`0–10秒`、既定 3–5 秒）、チーム機関銃上限 2–3 名（ドイツ軍 MG42）、全陣営 AI 対戦車兵のロケットランチャー装備。
- **自律戦車クルー & 装甲バランスディレクター**：自動運転・弾道計算 FCS・戦局内ライブ切替対応の装甲バランスディレクター、全戦車一括削除（以降の自動湧き維持）、全車両 **1 秒高速エンジン始動**。
- **司令官同時支援上限（1–50 発）& 8 言語ライブコンソール（`F8` / `Insert`）**：爆撃・砲撃/カチューシャ・精密爆撃・機銃掃射の同時配置上限を `1–50` でリアルタイム変更可能。全兵科ロードアウト解放、6 段階パフォーマンス設定、NVIDIA `Alt+Z` 録画互換。

---

## クイックスタート

1. **Releases** ページからビルド済みアーカイブをダウンロードし、『Hell Let Loose』のゲームルート（`HLL.exe` と同じ階層）へ上書き展開します。
2. **`HLLSoloConsole.exe`** を起動し、右上のドロップダウンで **日本語** を選択後、**保存して起動** をクリックします。
3. メインメニューの **Enlist** から好きなマップ・モードを選択してプレイ開始。ゲーム中はいつでも **`F8`** または **`Insert`** でコンソールを開閉できます（ボーダーレスウィンドウ推奨）。

## ビルド手順

Windows x64 + MinGW-w64（C++17 対応 `g++`）+ .NET Framework 4.x（`csc.exe`）環境でルートから実行：

```bat
build_all.bat
```

## ライセンス

[MIT License](../../LICENSE)（[Recast & Detour](../../HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt) は zlib ライセンス、[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) を利用）。
