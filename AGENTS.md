# OpenSynd contributor guide

OpenSynd is a C++17/SDL2 fork of FreeSynd for Bullfrog's 1993 Syndicate.
Keep the original art, balance, and controls playable while offering optional
modern RTS controls. Read `README.md` for player-facing behavior and `INSTALL`
for dependencies, data layouts, configuration, and campaign limitations.

## Working with the maintainer

- Communicate in Korean unless asked otherwise. Keep this guide in English.
- Keep `README.md` and public release notes in English, with a matching Korean
  guide in `README.ko.md`. Use OpenSynd as the project name and credit FreeSynd
  as the upstream engine.
- Check `git status --short` before editing. This checkout may contain substantial
  unfinished work, including untracked source files. Preserve it. Review new files
  separately because `git diff` omits untracked files.
- After implementation work, deliver a runnable `build/OpenSynd.app` on the
  maintainer's Mac. Rebuild after the **last** source change, even if an earlier
  background build succeeded. Verify the bundle before reporting completion.
- Local testing and public releases are separate. Only bump versions, tag, push,
  publish previews, or create releases when explicitly requested. Keep development
  milestones separate from release numbers.
- Preserve FreeSynd attribution, GPL v2 (`COPYING`), and dependency licenses.
  Never commit or distribute proprietary DOS executables, original game data,
  private saves, credentials, certificates, or Keychain exports.

## Establishing original behavior

When the maintainer says “original,” use the DOS executable for the relevant
edition. FreeSynd upstream is useful for comparison but cannot establish DOS
behavior by itself. Identify the executable by edition and hash, record the
address convention, and distinguish static observations, runtime tests, and
OpenSynd design choices. Never claim frame-accurate parity from disassembly alone.

- [Panic Mode](docs/dos-panic.md): input, IPA, weapon priority, threat scans,
  and combat states. The 200 ms aiming delay is an OpenSynd choice.
- [Squad scatter](docs/dos-scatter.md): group input, slot directions, and
  offsets. The gap hit test and obstacle fallback are OpenSynd adaptations.
- This workspace may have a local Capstone helper at `build/dos-inspect/d.py`.
  It is a disposable build artifact. Inspect its paths before use. Do not make
  it or a private installation a dependency of a normal build.

## Behavior to preserve

- **Preferences:** Classic is the default. Expose modern conveniences through
  F1, with individual toggles and working Accept/Cancel. Presets reset combat
  keys and building visibility, preserving unrelated settings such as volume
  and integer scaling. Keep English and Korean UI usable at 640×400.
- **Input:** double-tap an agent number to center the camera (300 ms default).
  Do not bind `F` to centering. `Space` allows orders and camera movement while
  tactically paused; `P` fully pauses. Camera and UI timing use real elapsed
  time. Combat uses simulation time. Preserve `F5`–`F12` equipment shortcuts,
  `Ctrl+D` self-destruct, and `X` stop. Use the Esc menu's confirmed Quit
  button for quitting; window close and `Cmd+Q` quit immediately.
- **Panic Mode:** both mouse buttons or the rebindable `R` toggle it. Suppress
  accidental single-click orders from the chord. Restore previous IPA doses
  on toggle-off; preserve dependency and fatigue. Unmodified agents can engage.
  Stop to aim, recheck sight and range, and reacquire after reload. Manual orders
  take priority. `Z` holsters without cancelling Panic Mode or restoring IPA.
  Wait for the player to draw a gun before resuming. `X` cancels Panic Mode.
- **Movement:** clicking a selected agent or the gap in a tight group scatters
  selected agents on foot. Preserve DOS slot directions. Improved routing uses
  A* on directed walkable links, centered formations, and individual destinations.
  Keep the classic route option. Check walls, stairs, doors, traffic, narrow
  passages, and queued orders when changing movement.
- **Rendering:** align paths and small destination rings with actual foot
  positions, including elevation and zoom. Use the existing aiming cursor.
  Keep health bars and panic indicators clear of agent numbers. Test 0.5×,
  1×, and 2× zoom, widescreen, and HiDPI. Combat uses a logical height of 400
  and width of 640–1440; menus and movies remain 640×400. Keep indoor roofs
  and obstructing foreground tiles independently configurable.
- **Campaigns:** preserve existing FreeSynd saves, Korean briefings, and separate
  `save/` and `save-revolt/` directories. Keep five rotating autosaves separate
  from manual slots. Quick saves and retries restore campaign state; full
  mid-mission restoration remains unfinished. Keep installation selection in
  the launcher. American Revolt support is experimental.

## Language support

- Preserve the `freesynd.ini` language IDs: `0` English, `1` French, `2` Italian,
  `3` German, `4` Korean. Keep `language` unset in the bundled defaults. A saved
  choice takes priority. When the key is absent, use the primary OS language,
  ignoring region and encoding suffixes. Fall back to English for unsupported
  locales or invalid IDs.
- Save an explicit launcher language choice immediately, even if the player
  quits before starting a campaign. Leave folder and campaign settings intact
  on cancellation. Keep the macOS setup and campaign pickers (`src/launcher.mm`) and
  the Windows/Linux launcher (`src/launcher.cpp`) in sync. Show campaign
  selection even for standalone DOS installations. Keep unavailable campaigns
  unselectable and distinguish missing Plus data from failed verification.
- In **F1 → General → Language**, Accept saves the selection for the next
  launch. Leaving without accepting discards it. Neither control preset may
  reset the language. Keep the active language separate from the saved choice.
- Add matching translation keys to all five `data/lang/*.lng` files for new
  menu text. Both launchers share the `LAUNCH_` keys. Refresh launcher labels
  immediately when the language changes. Some in-game controls still use
  English fallback. Check font coverage and text widths at 640×400, including Hangul
  and accented characters. Preserve original briefing prices and unlock order
  when translating mission text.
- Test locale detection, fallback, cancellation, persistence, and the active
  language after launch in `tests/launcher_smoke.{mm,py}`. Cover F1 selection,
  preset changes, and save/reload in `tests/campaign_smoke.cpp`. Report which
  platform launchers were actually exercised.

## Where to look

| Area | Starting points |
| --- | --- |
| Settings and key bindings | `src/appcontext.{h,cpp}`, `src/menus/confmenu.cpp` |
| Combat input, overlays, camera | `src/menus/gameplaymenu.{h,cpp}`, `src/menus/gamecontrols.cpp` |
| Formation, routes, map projection | `src/menus/squadselection.cpp`, `src/pedpathfinding.cpp`, `src/map.cpp`, `src/menus/maprenderer.cpp` |
| Combat and NPC actions | `src/ped.cpp`, `src/pedactions.cpp`, `src/ia/`, `src/ipastim.cpp`, `src/mission.cpp` |
| Campaign and equipment | `src/core/gamesession.cpp`, `src/menus/` (`mapmenu`, `selectmenu`, `researchmenu`, `loadsavemenu`) |
| macOS and display | `src/launcher.mm`, `src/system_sdl.cpp`, `src/gfx/screen.cpp` |

## Local macOS verification

Run from the repository root. These commands assume the maintainer's configured
build trees and private installations. Adjust paths on other machines. For a fresh
checkout consult `INSTALL` and `.github/scripts/build-macos.sh` first. The latter
builds pinned universal dependencies and uses `build/dist`; avoid overwriting a
different local CMake configuration.

```sh
cmake --build build/dist --target campaign_smoke freesynd --parallel 6
cmake --build build/local-universal --target freesynd --parallel 6
python3 tests/campaign_smoke.py build/dist/src/campaign_smoke \
  "$HOME/Downloads/Games/Syndicate Plus" "$HOME/Downloads/Games/Syndicate/DATA"
python3 tests/launcher_smoke.py build/dist/src/campaign_smoke \
  "$HOME/Downloads/Games/Syndicate Plus" "$HOME/Downloads/Games/Syndicate"
git diff --check
```

- Run the two GUI test suites sequentially. They use disposable settings and
  saves. Five data variants cover 250 mission starts, not 250 victories. Add
  focused regression checks to `tests/campaign_smoke.cpp` for changed behavior.
- For display changes repeat the campaign command with `OPENSYND_TEST_FULLSCREEN=1`.
  Native macOS Spaces entry and re-entry have intermittently failed in
  `tests/launcher_smoke.mm`. Report native and borderless results separately.
  A pass without that variable does not clear a fullscreen failure.
- Distinguish `campaign_smoke` failures from `OpenSynd.app` crashes. Check the
  process, timestamp, and binary UUID in macOS DiagnosticReports. Match the
  exact build before symbolizing. Keep the contested weapon pickup regression:
  a failed pickup must never select an empty slot or give two NPCs the same weapon.

## Delivering the local test app

1. Stage `build/local-universal/src/OpenSynd.app` with `ditto` in a fresh
   `build/test-app.XXXXXXXX` directory created by `mktemp -d`. Include
   `Contents/Resources/Licenses` from the previous test bundle if dependencies
   match, or assemble it from `COPYING` and the matching dependency licenses.
2. Bundle runtime libraries with `python3 .github/scripts/bundle-macos.py "$app" "$deps/lib"`.
   Here `$app` is the staged bundle and `$deps` is the matching dependency
   prefix (locally `build/universal-test/build/deps`; CI uses `build/deps`).
3. Ad-hoc sign each `Contents/Frameworks/*.dylib` first, then the bundle,
   using `codesign --force --sign -`. Run `codesign --verify --deep --strict
   --verbose "$app"` and `lipo -archs "$app/Contents/MacOS/OpenSynd"`.
   Require both `x86_64` and `arm64`.
4. Back up the previous `build/OpenSynd.app` before replacing it. Restore it
   if replacement fails. Reveal the verified app with
   `open -R "$PWD/build/OpenSynd.app"` and link it in the final reply.
   Leave `/Applications` alone. Report any skipped checks or known failures.

For authorized releases, preserve the existing CI packaging for macOS Universal,
Windows x64, and Linux amd64/arm64. Use the existing Developer ID, Keychain,
and notarization workflow in `.github/scripts/`. Local ad-hoc signing does
not constitute notarization.

## Scope and follow-up

Keep the agreed priorities: combat controls, visibility and routing; equipment;
research and taxes; American Revolt compatibility; full battle save/restore;
then cross-platform stability. Check the current code and latest user direction
before treating a priority as unfinished. Fog of War and its proposed AI,
scanner, and implant rules remain discussion topics, pending explicit approval.
