<div align="center">

# Hell Let Loose — 오프라인 솔로 모드 & AI 오버홀

***Hell Let Loose*를 위한 완전한 오프라인 싱글플레이 샌드박스: 네이티브 C++ Recast/Detour 3D 내비게이션, 전술 디렉터, 자율 전차 AI, 순정 3P 전장 사운드 및 8개 언어 실시간 오버레이 콘솔.**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](../../LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg)](#소스에서-빌드)

[English](../../README.md) · [简体中文](../../README.zh-CN.md) · [繁體中文](README.zh-TW.md) · [日本語](README.ja.md) · **한국어** · [Deutsch](README.de.md) · [Français](README.fr.md) · [Русский](README.ru.md)

</div>

---

> [!CAUTION]
> **오프라인 싱글플레이 전용 — 공식 멀티플레이 / EAC 서버에서는 절대 사용하지 마세요!**
>
> 멀티플레이로 복귀하려면 `HLL\Binaries\Win64\dwmapi.dll`을 `dwmapi.dll.bak`으로 이름 변경한 뒤 Steam / Epic으로 정상 실행하세요. 오프라인 솔로로 돌아올 때는 원래 이름으로 복원하고 `HLLSoloConsole.exe`로 실행하면 됩니다.

---

## 주요 기능

- **네이티브 C++ Recast/Detour 보병 AI & 전술 디렉터**: 3D NavMesh 디스크 캐시(`navcache`), 엄폐, 장애물 넘기, 연막/수류탄 전술 및 다축 우회 기동.
- **분대 OP 우선 스폰 · 분산 · 전진 갱신**: 분대원은 자대 안전 OP에서 최우선 리스폰하며, 아군 OP 간 최소 `>= 65m` 간격을 유지해 폭격 몰살을 방지합니다. 공격 시 전진 갱신, 방어 시 360° 외곽 분산 배치.
- **공방전(Offensive) 주둔지(GR) 및 거점 전환 페이싱**: 방어 측 전 5개 거점 시작 시 GR 사전 배치, 후퇴 시 후방 지원 GR 자동 보충, 공격 측 점령 거점 내부 GR 자동 생성, 방어 플레이어용 맵 중앙 이동 GR, 거점 상실 시 방어 신속 재배치(분대장 우선 `1.2–2.25초`) 및 공격 측 `25–28초` 재정비 유예, 교착 시 측면 적진 GR 발동 시간 조절(`30–900초`).
- **순정 3P 전장 총성 & 점사 간격 조절**: ListenServer 오디오 캐시 수정으로 AI 총성을 100% 순정 3P 거리 감쇠·잔향으로 재생(플레이어 1P 음향 무수정). 자동화기/기관총 점사 간격(`0–10초`, 기본 3–5초) 실시간 조절, 팀당 기관총수 2–3명 제한(독일군 MG42), 전 진영 AI 대전차병 로켓 런처 장착.
- **자율 전차 승무원 & 기갑 밸런스 디렉터**: 자율 주행·탄도 FCS·전투 중 실시간 토글 가능한 기갑 밸런스 디렉터, 원클릭 전차 전체 삭제(후속 자동 스폰 유지), 모든 차량 **1초 엔진 시동**.
- **지휘관 동시 타격 상한(1–50발) & 8개 언어 실시간 콘솔(`F8` / `Insert`)**: 폭격·포격/카튜샤·정밀 폭격·기총 소사 동시 배치 상한을 `1–50` 범위에서 실시간 조절. 전 병과 장비 해금, 6단계 성능 프리셋, NVIDIA `Alt+Z` 녹화 호환.

---

## 빠른 시작

1. **Releases**에서 미리 빌드된 압축 파일을 받아 *Hell Let Loose* 게임 루트 폴더(`HLL.exe`가 있는 위치)에 덮어쓰기 압축 해제합니다.
2. **`HLLSoloConsole.exe`**를 실행하고 우측 상단에서 **한국어**를 선택한 뒤 **저장 후 실행**을 클릭합니다.
3. 메인 메뉴 **Enlist**에서 원하는 맵과 모드로 바로 시작할 수 있으며, 게임 중 언제든 **`F8`** 또는 **`Insert`**로 콘솔을 열고 닫습니다(테두리 없는 창 모드 권장).

## 소스에서 빌드

Windows x64 + MinGW-w64(C++17 `g++`) + .NET Framework 4.x(`csc.exe`) 환경에서 실행:

```bat
build_all.bat
```

## 라이선스

[MIT License](../../LICENSE) ([Recast & Detour](../../HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/src/recast/License.txt) zlib 라이선스, [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) 기반).
