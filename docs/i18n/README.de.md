<div align="center">

# Hell Let Loose — Offline-Solo-Mod & KI-Überarbeitung

**Vollständige Offline-Einzelspieler-Sandbox für *Hell Let Loose* mit nativer C++ Recast/Detour-3D-Navigation, Taktik-Direktor, autonomer Panzer-KI, originalem 3P-Schlachtfeld-Audio und 8-sprachiger Live-Steuerkonsole.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](../../LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#selbst-kompilieren)

[English](../../README.md) · [简体中文](../../README.zh-CN.md) · [繁體中文](README.zh-TW.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · **Deutsch** · [Français](README.fr.md) · [Русский](README.ru.md)

</div>

---

> [!CAUTION]
> **NUR FÜR OFFLINE-EINZELSPIELER — NIEMALS AUF ONLINE- / EAC-SERVERN VERWENDEN!**
>
> Benenne vor dem Online-Spielen `HLL\Binaries\Win64\dwmapi.dll` in `dwmapi.dll.bak` um und starte das Spiel regulär über Steam / Epic Games. Für den Solo-Modus einfach wieder in `dwmapi.dll` umbenennen und über `HLLSoloConsole.exe` starten.

---

## Hauptfunktionen

- **Native C++ Recast/Detour-Infanterie-KI & Taktik-Direktor**: 3D-NavMesh-Caching (`navcache`), Deckungssuche, Klettern, Rauch- & Granatentaktik sowie Mehrachs-Flankierung.
- **Trupp-OP-Priorität, Fächerung & Vorstoß**: Truppmitglieder spawnen bevorzugt am eigenen sicheren Außenposten (`>= 65 m` Abstand zwischen verbündeten OPs); Angreifer schieben OPs aktiv vor, Verteidiger fächern sich 360° um den Sektor auf.
- **Offensiv-Garnisonen & Sektorwechsel-Pacing**: Vorab platzierte Verteidiger-GRs an allen 5 Punkten, automatische Rückfall-GR (`def_rear`) am aktiven Punkt, automatische Angreifer-GR nach jeder Eroberung, optionale Kartenmitte-GR für verteidigende Spieler, schneller Verteidiger-Rückzug (Truppführer in `1,2–2,25 s`), `25–28 s` Konsolidierungsphase für Angreifer sowie einstellbarer **Offensiv-Patt-Flanken-GR-Timer** (`30–900 s`).
- **Originales 3P-Waffenaudio & einstellbare Feuerstöße**: Behebt den ListenServer-Audiocache für 100 % natives 3P-Distanz-Audio (Spieler-1P-Sound unberührt). Einstellbares Vollauto-/MG-Feuerstoßintervall (`0–10 s`, Standard 3–5 s), max. 2–3 MGs pro Team (Wehrmacht: MG42), KI-Panzerabwehr mit Raketenwerfern (`Bazooka`, `Panzerschreck`, `PIAT`).
- **Autonome Panzerbesatzungen & Panzer-Balance-Direktor**: Selbstfahrende KI-Panzer mit ballistischem FCS, live umschaltbarer Panzer-Balance-Direktor, Ein-Klick-**Alle Panzer löschen** (ohne Auto-Spawn zu blockieren) und **1-Sekunden-Motorstart** für alle Fahrzeuge.
- **Bis zu 50 gleichzeitige Kommandanten-Schläge & 8-Sprachen-Overlay (`F8` / `Insert`)**: Live einstellbare `CmdMaxStrikes` (`1–50`) für Bombenangriff, Artillerie/Katjuscha, Präzisionsschlag & Tiefflieger; alle Ausrüstungen freigeschaltet, 6 Performance-Profile und NVIDIA-`Alt+Z`-kompatibel.

---

## Schnellstart

1. Lade das fertige Paket aus den **Releases** herunter und entpacke alle Dateien direkt in dein *Hell Let Loose*-Stammverzeichnis (wo `HLL.exe` liegt).
2. Starte **`HLLSoloConsole.exe`**, wähle oben rechts **Deutsch** und klicke auf **Speichern & Starten**.
3. Wähle im Hauptmenü unter **Enlist** eine beliebige Karte und starte los. Drücke im Spiel jederzeit **`F8`** oder **`Insert`** für das Overlay (Fenstermodus ohne Rand empfohlen).

## Selbst kompilieren

Erfordert Windows x64, MinGW-w64 (`g++` C++17) und .NET Framework 4.x (`csc.exe`):

```bat
build_all.bat
```

## Lizenz

[MIT-Lizenz](../../LICENSE) — enthält [Recast & Detour](../../HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt) (zlib-Lizenz) und nutzt [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS).
