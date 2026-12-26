# RecompLauncher integration

Blocksphere follows the [RecompLauncher developer guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md).
This page records how each rule is met, and what is still open.

## The manifest

[`recomplauncher.json`](../recomplauncher.json) at the repository root is the only copy to edit.
`tools/qa/package_m6.py` validates it and copies it to the top of every release archive,
and `tools/qa/package_appimage.py` embeds it at the AppDir root. A copy that exists only in
the repository is never read by the launcher, so never add it to an archive by hand.

| Part | What it declares |
| --- | --- |
| `inputs` | One `game` input: `.z64`, `.v64`, `.n64` or `.zip`, checked by the cartridge game code `NTPE` (Verified Copies). |
| `prepare` | `tetrisphere --prepare --game={input:game}` imports the ROM into `{data}` without a window. `done` is the imported ROM and `keeps_copy` is set, so the player can delete their copy afterwards. |
| `start` | After Easy Setup, Play starts the game from the imported ROM without an intermediate launcher window. `"opens": "game"` declares [Straight to Game](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md#opens-what-play-opens). |
| `saves` | `{data}/tetrisphere-us-rev0.eep` (progress) and `{data}/settings.dat` (settings). |
| `folders`, `actions` | `game` (imported ROM), `logs` (`{data}/diagnostics`) and `data`, with Open Data Folder and Open Logs Folder buttons. |
| `settings` | Window mode, MSAA, picture scaling and texture filtering, passed as command-line options (`"in": "args"`). Each has a "Game's option" choice that keeps the in-game setting. |
| `exit_codes` | Plain messages for codes 64 (bad options), 65 (unsupported ROM), 66 (no imported ROM) and 74 (data folder I/O). Codes 70 and 71 (graphics, audio or internal failures) are left out on purpose, so the launcher shows its crash report with the newest log. |
| `system` | Windows 10 version 1903 (10.0.18362) or later, for the UTF-8 code page; Vulkan 1.2 on both systems. |

If you rename the program, change the save files or add a setting, update the manifest in the
same change. When the save files move, keep the same number of `saves` entries in the same
order and change each path in place; never keep the old place listed.

## What the game does under the launcher

| Variable | Behaviour | Code |
| --- | --- | --- |
| `RECOMPLAUNCHER_DATA` | The data folder for everything the game writes. It wins over `TETRISPHERE_DATA_DIR` and the portable `data/` folder. | `include/tetrisphere/data_directory.h` |
| `RECOMPLAUNCHER=1` | A rejected ROM exits with code 65 instead of opening the file picker or a modal message box. There is no self-updater. | `src/diagnostic/main.cpp` |
| `RECOMPLAUNCHER_MODE=bigpicture` | Starts full screen for that run without changing the saved preference; `--windowed` still wins. A start without an imported ROM exits with 66 instead of opening the mouse-only picker. In `desktop` mode (including Skip Easy Setup) the game's own picker imports the ROM into `{data}`. | `src/platform/linux_main.cpp`, `src/diagnostic/main.cpp` |
| `RECOMPLAUNCHER_PAD` | Chooses Xbox or PlayStation prompts for pads whose name does not identify their family, such as Steam's virtual gamepad, for the whole session. A recognised Xbox, PlayStation or Nintendo name always wins, so Nintendo prompts and the A/B, X/Y swap are kept. | `src/platform/input_mapping.cpp` |

On Windows the game and configurator embed a manifest that selects the UTF-8 code page, so
command-line paths and `RECOMPLAUNCHER_DATA` with non-ASCII characters (for example a `Juegos José` folder)
reach the game intact.

Data folder order, for every program in the package:

1. `RECOMPLAUNCHER_DATA`.
2. `TETRISPHERE_DATA_DIR` (QA sessions and the Blocksphere installer).
3. When started from its own mounted AppImage (`APPIMAGE` set and the executable inside
   `APPDIR`): the per-user folder, `~/.local/share/Blocksphere`. Variables leaked from another
   AppImage are ignored.
4. Otherwise the portable `data/` folder beside the executable.

Diagnostics are JSON lines in `diagnostics/<timestamp>-<run>.log`; the newest ten runs are kept
so the launcher can attach the newest one to a crash report.

## The setup step

`tetrisphere --prepare [--game=PATH]` never opens a window and never waits for input.

- It prints `progress <0-1> <text>` lines in UTF-8.
- A wrong file prints `wrong-input game <reason>` and exits with 65.
- With a valid ROM already imported it prints `progress 1 Already built` and exits with 0.
- Without `--game` (a rebuild with `keeps_copy`) it only checks the imported ROM: 0 when it is
  valid, 66 when the player must set the game up again.
- A write failure exits with 74 and says why on the last line.

The imported ROM is written atomically and identified by its SHA-256, so a partial import never
looks finished.

## Releases

Each release has one file per system, named by `tools/qa/package_m6.py`:

| System | File |
| --- | --- |
| Windows | `Blocksphere-v<version>-Windows-x64.zip` |
| Linux | `Blocksphere-v<version>-Linux-x64.tar.gz` and `Blocksphere-v<version>-Linux-x64.AppImage` |

- Every archive has a single top folder, `Blocksphere-v<version>/`, which the launcher unwraps.
  The executable and `recomplauncher.json` sit at its top.
- Pass an existing folder to `--output` to get the standard name.
- Archives never contain a `data/` or `recompdata/` folder, saves, logs, ROMs or installers.
  An update unpacks over the game folder, so shipped data would replace the player's.
- The Linux AppImage packs the audited tarball's folder under `usr/bin`. Its `AppRun` finds the
  game from its own path and never uses `APPIMAGE`. The game links with an rpath of
  `$ORIGIN/lib`. Check it the way the launcher runs it:

  ```sh
  ./Blocksphere-v<version>-Linux-x64.AppImage --appimage-extract
  cd /tmp && env -u APPIMAGE ~/squashfs-root/AppRun --help
  ```
- Build the Linux release on an old base, such as an `ubuntu:22.04` container or the Steam
  Runtime `sniper` SDK, so it runs on older systems. Then add the build system's glibc to
  `system.linux.glibc`.
- Windows builds link the MSVC runtime statically (`TETRISPHERE_STATIC_MSVC_RUNTIME`, on by
  default). The prebuilt DXC DLLs still import it, so the Windows package ships Microsoft's
  redistributable `msvcp140.dll`, `vcruntime140.dll` and `vcruntime140_1.dll` in `lib/`, beside
  them (the packager requires them). Players need no redistributable installer and no
  administrator rights.
- Tag every release `v<version>` and attach the files to the GitHub release. Mark test builds as
  pre-releases: launcher players stay on the latest full release.
- Don't tag a release for changes players don't get, such as documentation or CI.
- A source archive must have `source` in its name, for example `Blocksphere-v<version>-source.tar.gz`.

## Not used

- **Mods, looks, `games`, `android_saves`, achievements and `retroachievements`.** They don't
  apply yet. The game has its own presentation filters, and the launcher detects the graphics API
  for looks by itself.
- **`dumps`.** The cartridge ID check already gives Verified Copies. `dumps` would only match one
  byte order.

## Open items

- The settings file (`settings.dat`) is a checksummed binary container, so the launcher can't
  edit it. Launcher settings are passed as one-run command-line options instead. The Recomp
  Standards prefer a readable TOML, INI or JSON settings file.
- Check every Windows package on a clean Windows installation without the Visual C++
  Redistributable before saying it is not needed.
- `system.linux.glibc` is `2.35` because 1.2.2 is built in `ubuntu:22.04`, with SDL2 2.30.12
  built from source there (Jammy's own SDL2 is too old for the controller tests). Change it if
  the build base changes.
