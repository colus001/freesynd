<img src="@SOURCE@/icon/OpenSynd.png" width="112" alt="OpenSynd">

## Downloads · 다운로드

| Platform | Download | Installation |
| --- | --- | --- |
| Windows 10/11 x64 | `windows-x64.zip` | Extract to a writable folder and run `opensynd.exe`. The Windows build is unsigned. |
| macOS 15+ · Intel & Apple Silicon | `macOS-universal.zip` | Unzip and move `OpenSynd.app` to Applications. Developer ID signed and notarized by Apple. |
| Ubuntu 24.04 · Intel/AMD 64-bit | `linux-amd64.deb` | `sudo apt install ./OpenSynd-*-linux-amd64.deb` |
| Ubuntu 24.04 · ARM64 | `linux-arm64.deb` | `sudo apt install ./OpenSynd-*-linux-arm64.deb` |

## 변경 사항 · What's new

- **F1 → 현대식 → 확인**으로 새 조작을 켜세요. 기본값은 원작이며 기능과 전투 단축키를 개별 설정할 수 있습니다.
- `Space`로 전술 정지 중 명령을 내리고 `P`로 완전히 멈추세요. 배속, WASD 이동, 드래그 선택, 요원 번호 두 번 눌러 화면 이동, 지도 확대와 와이드스크린을 지원합니다.
- 분대를 선택하고 밀집한 요원 사이를 클릭하면 흩어집니다. 개선된 길찾기는 좁은 통로와 장애물을 고려합니다. 작은 원은 각 요원의 목적지를 표시합니다.
- `R` 또는 마우스 양쪽 버튼으로 비상 전투를 켜면 요원이 멈춰 조준하고 자동 교전합니다. `Z`는 무기만 내리고, `R` 재입력이나 `X`는 모드를 해제합니다.
- 건물 표시 옵션, 미니맵 적 방향, 장비 일괄 보충, 연구·세금 정보, 캠페인 자동 저장과 재시작을 추가했습니다. 설득한 NPC가 같은 무기를 주울 때 발생하던 크래시도 수정했습니다.

- **F1 → Modern → Accept** enables the new controls. Classic remains the default. Customize individual features and combat keys in F1.
- Issue orders during tactical pause (`Space`) or freeze play with `P`. Adjust speed, pan with WASD, drag-select agents, double-tap a number to center, zoom the map, and enable widescreen.
- Click between tightly grouped selected agents to scatter. Improved routing handles narrow passages and obstacles. Small rings show individual destinations.
- Toggle Panic Mode with `R` or both mouse buttons. Agents stop to aim and engage automatically. `Z` holsters weapons; press `R` again or `X` to disengage.
- Added building visibility options, minimap enemy arrows, squad resupply, research and tax reports, campaign autosaves and retries. Fixed a crash when followers compete for a weapon.

## 알려진 제한 사항 · Known limitations

저장은 캠페인 진행 상황만 보존합니다. 전투 중 위치와 행동은 복원되지 않습니다. macOS에서 네이티브 전체 화면 전환이 간헐적으로 실패하면 F1 → 화면에서 무테 전체 화면을 선택하고 재시작하세요.

Saves preserve campaign progress only. Mid-battle positions and orders are not restored. If native macOS fullscreen transitions fail, choose Borderless in F1 → Display and restart.

## 시작하기

**원작 게임 데이터가 필요합니다.** 설치 후 처음 실행할 때 Syndicate의 `DATA` 폴더 또는 Syndicate Plus의 `SYNDICAT`과 `DATADISK`가 들어 있는 폴더를 선택하세요. 두 캠페인이 모두 있으면 시작할 때 선택할 수 있습니다. American Revolt 지원은 실험 단계입니다.

Windows는 쓰기 가능한 폴더에 ZIP을 풀고 `opensynd.exe`를 실행하세요. Windows 빌드는 코드 서명이 없습니다. Mac은 Intel과 Apple Silicon 모두 같은 ZIP을 사용합니다. 새 아이콘을 적용하려면 기존 앱을 교체하세요. 기존 세이브는 유지됩니다.

## Getting started

**Original game data is required and is not included.** Select your Syndicate `DATA` folder or the Syndicate Plus installation containing `SYNDICAT` and `DATADISK`. Choose a campaign at launch when both are present. American Revolt support is experimental.

Existing FreeSynd saves are supported. On Windows, keep the save directories and `freesynd.ini` when replacing a previous installation.

OpenSynd is a fork of FreeSynd · GPL-2.0 · Source archives and `SHA256SUMS` below.
