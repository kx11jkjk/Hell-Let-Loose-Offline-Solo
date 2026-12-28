<div align="center">

# Hell Let Loose — Mod Solo Hors-Ligne & Refonte IA

**Bac à sable solo hors-ligne complet pour *Hell Let Loose* : navigation 3D native C++ Recast/Detour, directeur tactique, équipages de chars autonomes, audio 3P d'origine et panneau de contrôle en direct en 8 langues.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](../../LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#compiler-depuis-les-sources)

[English](../../README.md) · [简体中文](../../README.zh-CN.md) · [繁體中文](README.zh-TW.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Deutsch](README.de.md) · **Français** · [Русский](README.ru.md)

</div>

---

> [!CAUTION]
> **SOLO HORS-LIGNE UNIQUEMENT — NE JAMAIS UTILISER SUR DES SERVEURS MULTIJOUEUR / EAC !**
>
> Avant de jouer en ligne, renommez `HLL\Binaries\Win64\dwmapi.dll` en `dwmapi.dll.bak` et lancez le jeu normalement via Steam / Epic Games. Pour revenir au mode solo, restaurez `dwmapi.dll` et lancez `HLLSoloConsole.exe`.

---

## Fonctionnalités principales

- **IA d'infanterie C++ Recast/Detour & Directeur tactique** : cache NavMesh 3D (`navcache`), prise de couvert, franchissement, fumigènes, grenades et débordements multi-axes.
- **Apparition prioritaire sur OP, dispersion & poussée** : les escouades apparaissent en priorité sur leur propre OP sécurisé (`>= 65 m` entre OP alliés) ; les attaquants avancent leurs OP en continu et les défenseurs se déploient à 360°.
- **Garnisons en mode Offensive & rythme des captures** : garnisons pré-placées sur les 5 points de défense, garnison de repli (`def_rear`) sur le point actif, garnison d'attaque automatique dans chaque point capturé, garnison centrale dédiée lorsque le joueur défend, repli rapide des défenseurs à la perte d'un point (chefs d'escouade en `1,2–2,25 s`), fenêtre de consolidation de `25–28 s` pour les attaquants et délai réglable de **garnison de flanc en impasse** (`30–900 s`).
- **Audio de tir 3P 100 % vanille & rafales réglables** : corrige le cache audio ListenServer pour un son 3P natif avec atténuation de distance (audio 1P joueur intact). Intervalle de rafales auto/MG réglable (`0–10 s`, défaut 3–5 s), max 2–3 mitrailleurs par équipe (MG42 côté Axe), antichars IA équipés de lance-roquettes (`Bazooka`, `Panzerschreck`, `PIAT`).
- **Chars autonomes & Directeur d'équilibre blindé** : conduite et conduite de tir balistique autonomes, équilibrage blindé activable en direct, bouton **Supprimer tous les chars** (sans bloquer les futurs spawns) et **démarrage moteur en 1 seconde** sur tous les véhicules.
- **Jusqu'à 50 frappes simultanées & console live 8 langues (`F8` / `Insert`)** : `CmdMaxStrikes` réglable en direct (`1–50`) pour bombardements, artillerie/Katioucha, frappes de précision et mitraillages ; tous les équipements débloqués, 6 profils de performances et compatibilité NVIDIA `Alt+Z`.

---

## Démarrage rapide

1. Téléchargez l'archive précompilée dans **Releases** et extrayez-la dans le dossier racine de *Hell Let Loose* (au même niveau que `HLL.exe`).
2. Lancez **`HLLSoloConsole.exe`**, choisissez **Français** en haut à droite, puis cliquez sur **Enregistrer et lancer**.
3. Dans le menu principal, cliquez sur **Enlist** et choisissez n'importe quelle carte. En jeu, appuyez sur **`F8`** ou **`Insert`** à tout moment (mode Fenêtré sans bordure recommandé).

## Compiler depuis les sources

Nécessite Windows x64, MinGW-w64 (`g++` C++17) et .NET Framework 4.x (`csc.exe`) :

```bat
build_all.bat
```

## Licence

[Licence MIT](../../LICENSE) — inclut [Recast & Detour](../../HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt) (licence zlib) et s'appuie sur [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS).
