<img align="right" src="icon/OpenSynd.png" width="112" alt="OpenSynd icon">

# OpenSynd

English · [한국어](README.ko.md)

Play Bullfrog’s **Syndicate (1993)** on modern Windows, macOS, and Linux systems. OpenSynd builds on [FreeSynd](https://freesynd.sourceforge.net/) and uses the original game’s art, maps, and sounds. Keep the classic controls or turn on tactical pause, squad selection, and a widescreen battlefield.

**[Download OpenSynd](https://github.com/colus001/opensynd/releases) · [Installation and build guide](INSTALL) · [Controls](#controls)**

> **Original game data required.** OpenSynd provides the engine. You’ll need a copy of Syndicate or Syndicate Plus to play.

## Install

Choose a package from the [Releases page](https://github.com/colus001/opensynd/releases). The source archives are for developers.

| Platform | Download ending in | Start playing |
| --- | --- | --- |
| macOS 15 or later · Apple Silicon and Intel | `macOS-universal.zip` | Unzip, move `OpenSynd.app` to Applications, and open it. The app is signed and notarized. |
| Windows 10/11 · x64 | `windows-x64.zip` | Extract the entire ZIP to a writable folder. Run `opensynd.exe` alongside its DLLs and `data` folder. The build is unsigned. |
| Ubuntu 24.04 · Intel/AMD or ARM64 | `linux-amd64.deb` or `linux-arm64.deb` | Install the matching package below, then launch **OpenSynd** from Games or run `opensynd`. |

```sh
# Ubuntu: run in the folder containing the downloaded package
sudo apt install ./OpenSynd-*-linux-$(dpkg --print-architecture).deb
```

### First launch

1. **Syndicate:** Select the original `DATA` folder. **Syndicate Plus:** Select the parent folder containing both `SYNDICAT` and `DATADISK`.
2. If both campaigns are installed, press `1` for **Syndicate** or `2` for **American Revolt**. On macOS, hold `Option` at launch to choose a different installation.
3. Start with **Classic**, the default, or choose **F1 → Modern → Accept** on the main menu. You can also change individual settings. Selecting a preset resets combat keys and building visibility while keeping volume and integer scaling preferences.

**Language:** On first launch, OpenSynd uses your primary OS language if it is English, French, Italian, German, or Korean. Otherwise it starts in English. Existing language settings take priority.

Choose **Game language** in the Mac setup or campaign window, or **Language** in the Windows/Linux launcher. Your selection applies when you start the game. With one campaign already configured, the launcher normally skips straight to the game. To change languages later, use **F1 → General → Language**, select **Accept**, and restart. Some newer options appear in English in the French, Italian, and German interfaces.

American Revolt single-player support is experimental. Multiplayer, expansion-exclusive equipment, and Syndicate Wars are unsupported.

## Controls

### Modern controls at a glance

| Action | Input |
| --- | --- |
| Select agents | Drag a box, press `1`–`4`, or use `Shift` + number to toggle a member. `0` selects all. |
| Center or cycle | Double-tap a number or portrait to center. Double-tap `0` for the squad. `Tab` / `Shift+Tab` cycles agents. |
| Pan and zoom | WASD, arrows, screen edges, or middle-button drag. Hold `Shift` to pan faster. Use the wheel or `[` / `]` for 0.5×, 1×, or 2× zoom. |
| Use the minimap | Left-click to pan. Right-click to move. Red arrows point toward enemy agents beyond the minimap. |
| Move and queue | Left-click to move. `Shift` + click adds a waypoint. Yellow rings mark destinations; a red × marks invalid ground. |
| Pause or change speed | `Space` pauses time while you give orders and move the camera. `P` fully pauses. `-` / `+` changes speed from 0.5× to 4×. |
| Manage equipment | `Q` / `E` cycles weapons, `H` uses a medikit, `G` selects a shield, and `Z` holsters. Rebind keys under **Combat Keys**. |
| Stop or exit | `X` stops selected agents. `Esc` opens the menu. **Abort** ends the mission; **Quit Game** exits after confirmation. |
| Show information | Hold `Alt` for markers or press `?` for help. |

### Squad movement and combat

**Scatter:** Select multiple agents and click a selected agent or the gap in a tight formation. On open ground, agents on foot spread two tiles along each axis according to their squad slots. Vehicles keep their orders.

**Improved routing:** Agents form up around the clicked point, yield at narrow openings, and look for routes around closed gates and traffic. Disable **Agent routing** for classic paths and fixed formation slots.

**Panic Mode:** Press `R` or both mouse buttons on the map to raise all three IPA doses. A red exclamation mark identifies active agents. They stop to aim at visible enemy agents, armed guards, and police. A move order interrupts automatic fire. Give another move order after combat to continue walking.

- `Z` holsters weapons while preserving Panic Mode and IPA doses. Draw a gun to resume automatic fire.
- Press `R` again to restore previous doses. Dependency and fatigue persist. `X` stops movement and cancels Panic Mode.

<details>
<summary>Classic commands and equipment shortcuts</summary>

| Context | Commands |
| --- | --- |
| World map | `0` selects the first mission. Left / right selects the next / previous mission. `+` / `-` adjusts tax by one percentage point; `Page Up` / `Page Down` or `Ctrl` + click adjusts it by ten. High taxes can cause revolt. |
| Squad setup | Right-click an agent number to toggle participation. Right-drag a weapon to another agent’s number to transfer it. |
| Selection | `1`–`4` selects an agent. `0` switches between the leader and the full squad. Arrow keys scroll. |
| Inventory | Left-click or use `F5`–`F12` to select an item. Right-click to drop it. Hold `Ctrl` with the item shortcut to use medikits or shields across the selection. |
| Map | Left-click an item to pick it up or a vehicle to enter or leave it. `Ctrl` + left/right click queues movement/fire orders (experimental). |
| Sound and pause | During missions, `F1` toggles music, `F2` toggles sound effects, and `P` pauses. |
| Self-destruct | `Ctrl+D` destroys selected agents. Chest implants V2 and V3 can damage nearby units. |
| Debug mode | `Alt` shows paths and object information. `Shift` shows mouse coordinates. |

</details>

## Campaigns and saves

OpenSynd supports existing FreeSynd saves. Keep `freesynd.ini`, `save/` (Syndicate), and `save-revolt/` (American Revolt) when upgrading. **Saves preserve campaign progress only.** They do not restore a battle in progress.

- **Quick save and load:** On the main menu or world map, use `Ctrl+S` / `Ctrl+L` (`Cmd` on Mac). Loading replaces unsaved progress. `Ctrl+,` or `Cmd+,` opens preferences.
- **Autosaves:** Five slots rotate before deployment and after victory, separate from manual saves. **Retry** restores the deployment save. **History** lists snapshots newest first. Quick saves and autosaves retain the selected region and pending tax changes.
- **Equipment:** `1`–`4` selects an agent, `0` toggles the squad, `Tab` changes tabs, `Enter` buys, `R` reloads, and `Esc` closes details. `Shift+R` refills eligible equipment for the selection. If funds are insufficient, the whole order is canceled.
- **Load and research:** Exceeding an agent’s weight limit halves speed. At twice the limit, base speed drops to 64 before modifiers. Arm and leg upgrades raise the limit. Reports show research costs, projected tax revenue changes, and revolt warnings.

## Display and sound

Use **F1** on the main menu to adjust music, game and menu sounds, transitions, and intro playback. Choose **Accept** to save.

- **Widescreen** expands the battlefield from 640 to 1440 logical pixels wide while keeping its height at 400. Menus and movies retain their original layout.
- **Building visibility** lets you keep, fade, or hide indoor roofs and foreground tiles independently. Classic keeps both; Modern fades both.
- **Integer scaling** keeps pixels square at whole-number magnification and may add black borders. Set edge width to zero to disable smooth edge scrolling.
- **Fullscreen:** Use `Ctrl+Cmd+F` on Mac or `Alt+Return`. If native macOS fullscreen transitions fail or the menu bar interferes with scrolling, choose **Display → Borderless** and restart.

## Development

OpenSynd uses C++17 and SDL2. See [INSTALL](INSTALL) for build dependencies, configuration paths, and campaign tests. The [contributor guide](AGENTS.md) covers local verification. Notes on [Panic Mode](docs/dos-panic.md) and [squad scatter](docs/dos-scatter.md) explain how the original DOS commands informed the implementation.

## Credits and license

OpenSynd is a fork of [FreeSynd](https://freesynd.sourceforge.net/), released under the [GNU General Public License, version 2](COPYING). See [AUTHORS](AUTHORS) for contributors. Original Syndicate game data is distributed separately by its rights holders.

Tomasz Lis contributed preliminary level-file work used with permission under GPL v2 or later. Portions of Paul Chavent’s **libsyndicate** were relicensed under GPL v2; the original code and license are in the upstream SVN `libsyndicate` directory.

Additional credits and license notices: Richard J. Wagner’s [ConfigFile](src/utils/configfile.cpp), Nemanja Trifunovic’s [UTF8-CPP](src/utils/utf8.h), and NetworkDLS’s [CRC32](src/utils/ccrc32.cpp).
