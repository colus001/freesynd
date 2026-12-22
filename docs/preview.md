<img src="@SOURCE@/icon/OpenSynd.png" width="96" alt="OpenSynd">

OpenSynd 0.9.0-preview.5 brings language selection to the launcher and game preferences. The launcher now shows campaign selection even if you only have the original DOS release of Syndicate.

## What's new

- **Five launcher languages:** Choose English, French, Italian, German, or Korean under **Game language**. The launcher switches immediately and remembers your choice even if you quit before starting a campaign.
- **First launch:** OpenSynd uses your primary system language when supported and defaults to English otherwise. Existing language settings take priority.
- **In-game preferences:** Choose **F1 → General → Language**, select **Accept**, and restart. Switching between Classic and Modern preserves your language.
- **Campaign selection:** With the standalone DOS game, the launcher explains that American Revolt requires Syndicate Plus. Use **Change Folder** to connect a Plus installation. If the expansion files fail verification, the launcher flags the data problem separately.
- **Documentation:** See the [English guide](https://github.com/colus001/opensynd/blob/v0.9.0-preview.5/README.md) or [Korean guide](https://github.com/colus001/opensynd/blob/v0.9.0-preview.5/README.ko.md) for setup and controls.

## Installation

**You need the original Syndicate game data.** On first launch, select the `DATA` folder or the Syndicate Plus folder containing `SYNDICAT` and `DATADISK`. Existing FreeSynd saves are supported.

| Platform | Asset suffix | Installation |
| --- | --- | --- |
| macOS 15+ · Apple Silicon and Intel | `macOS-universal.zip` | Unzip and move `OpenSynd.app` to Applications. Developer ID signed and notarized by Apple. |
| Windows 10/11 x64 | `windows-x64.zip` | Extract to a writable folder and run `opensynd.exe`. The Windows build is unsigned. Keep your save folders and `freesynd.ini` when upgrading. |
| Ubuntu 24.04 · Intel/AMD | `linux-amd64.deb` | `sudo apt install ./OpenSynd-*-linux-amd64.deb` |
| Ubuntu 24.04 · ARM64 | `linux-arm64.deb` | `sudo apt install ./OpenSynd-*-linux-arm64.deb` |

## Known limitations

- Some newer in-game options appear in English in the French, Italian, and German interfaces.
- Saves preserve campaign progress. Loading a save does not restore positions or orders during a battle.
- American Revolt single-player support is experimental.
- If native macOS fullscreen fails to switch, choose **F1 → Display → Borderless** and restart.

OpenSynd is a fork of FreeSynd, licensed under GPL-2.0. The assets below include `SHA256SUMS` for all four packages.
