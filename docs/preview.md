<img src="@SOURCE@/icon/OpenSynd.png" width="96" alt="OpenSynd">

OpenSynd 0.9.0-preview.4 adds optional modern RTS controls, restores squad scatter, and improves how agents move and fight. **Classic remains the default.** Choose **F1 → Modern → Accept** on the main menu to try the new controls, or enable individual options.

## What's new

- **Squad orders:** Click a selected agent or the gap between tightly grouped agents to scatter. Improved routing accounts for narrow passages, closed gates, and traffic. Small yellow rings mark individual destinations.
- **Panic Mode:** Press `R` or both mouse buttons to raise IPA doses and engage threats. Agents stop to aim. Press `Z` to holster without leaving Panic Mode, `R` again to restore previous doses, or `X` to stop.
- **Tactical pause:** Press `Space` to plan moves and issue orders while time stands still. Use `P` for a full pause. Game speed ranges from 0.5× to 4×.
- **Camera and visibility:** Pan with WASD, drag to select, double-tap an agent number to center the camera, or zoom with the wheel. Widescreen, minimap enemy arrows, and separate roof and foreground visibility settings are available.
- **Campaign management:** Resupply the squad with `Shift+R`, review research costs and tax projections, and retry missions from rotating campaign autosaves.
- **Crash fix:** Persuaded followers can safely compete for the same dropped weapon.

## Installation

**You need the original Syndicate game data.** On first launch, select the `DATA` folder or the Syndicate Plus folder containing `SYNDICAT` and `DATADISK`. Existing FreeSynd saves are supported.

| Platform | Asset suffix | Installation |
| --- | --- | --- |
| macOS 15+ · Apple Silicon and Intel | `macOS-universal.zip` | Unzip and move `OpenSynd.app` to Applications. Developer ID signed and notarized by Apple. |
| Windows 10/11 x64 | `windows-x64.zip` | Extract to a writable folder and run `opensynd.exe`. The Windows build is unsigned. Keep your save folders and `freesynd.ini` when upgrading. |
| Ubuntu 24.04 · Intel/AMD | `linux-amd64.deb` | `sudo apt install ./OpenSynd-*-linux-amd64.deb` |
| Ubuntu 24.04 · ARM64 | `linux-arm64.deb` | `sudo apt install ./OpenSynd-*-linux-arm64.deb` |

## Known limitations

- Saves preserve campaign progress. Loading a save does not restore positions or orders during a battle.
- American Revolt single-player support is experimental.
- If native macOS fullscreen fails to switch, choose **F1 → Display → Borderless** and restart.

OpenSynd is a fork of FreeSynd, licensed under GPL-2.0. The assets below include `SHA256SUMS` for all four packages.
