# Blocksphere 1.3.1 — Windows x86-64

This build requires your own **Tetrisphere US NTPE rev0** ROM. It does not contain a ROM, original game assets, saves, or captured media. You need a working Vulkan driver.

## Install and launch

No installer and no administrator rights are needed: the Visual C++ runtime files the game needs are included in `lib/`. Windows 10 version 1903 or newer is required.

Extract the complete ZIP to a folder of your choice, then open `tetrisphere.exe`. Without a valid cached ROM, the game first checks the folder containing the executable for a `.z64`, `.v64`, `.n64`, or `.zip` file whose name contains “Tetrisphere” (case-insensitive; spaces and punctuation are ignored, so “Tetri Sphere” also matches). It validates candidates and loads the first supported US NTPE rev0 dump immediately. The scan does not enter subfolders and is limited to 512 directory entries and 16 matching files. Invalid candidates are skipped; if no valid ROM is found, a file selector opens. You can also pass its path on the command line with `--game=PATH`. The game validates the revision and copies it to the `data/` folder beside the game executable. Later launches use that cache, so the original file need not remain in place. Keep `data/` when updating the package; it also contains settings, progress and diagnostics. Each extracted copy is independent. Move or copy the whole game folder to carry your data with you. Older versions stored data in your user profile; this version does not import it automatically. To keep old progress, copy the old data directory’s contents into this game’s `data/` folder before launching.

The package root contains the game, `tetrisphere-config.exe`, this README, and the `lib/` directory containing `SDL2.dll`, `dxcompiler.dll`, `dxil.dll`, and the Microsoft Visual C++ runtime (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`). `recomplauncher.json` lets RecompLauncher set the game up. Keep `lib/` beside the executables. `docs/` holds instructions and checksums; `licenses/` holds third-party notices. `assets/` explains why no original game assets are included. Keep the folders together when moving the package.

New installations start in widescreen (16:9); previously saved aspect settings are preserved. Run the game from the package root.

Open **Options → Settings → Graphics** for graphics settings and **Options → Controls** for remapping and controller layout. Apply saves control changes. Restart the game when a setting requests it.

## RetroAchievements

Powered by RetroAchievements (retroachievements.org)

Choose **Options > Settings > RetroAchievements** to play in Casual mode. Select each field, type with the keyboard and press Enter to finish or Esc to cancel. Select **Sign In**. The game sends the hash of your validated ROM to identify the set. Leave the account signed out for offline play.

**Remember** saves your username and login token in Windows Credential Manager when available. Your password is never saved. Up and Down browse achievements. Left and Right change pages. Press Up from the first entry for **Sign Out**. Report problems to the [Blocksphere tracker](https://github.com/djultra64/Blocksphere/issues) without sharing your account details.

## RecompLauncher

Blocksphere works with [RecompLauncher](https://recomplauncher.com). The launcher checks your ROM and imports it once, keeps your progress, settings and logs in `recompdata/` inside the game's folder, and starts the game full screen in Big Picture mode.

## Default controller mappings

Defaults use physical button positions. Prompts follow the most recently active device; Nintendo face-button names differ from Xbox at the same position. The left stick and D-pad feed identical game directions, including menu navigation, with a dead zone for stick drift. Saved per-action remapping takes precedence over this table.

| Action / original input | Xbox | PlayStation | Nintendo Switch | Keyboard |
| --- | --- | --- | --- | --- |
| Move / navigate | Left stick or D-pad | Left stick or D-pad | Left stick or D-pad | Arrow keys |
| Confirm / drop / N64 A | A (south) | Cross (south) | B (south) | Z |
| Cancel / slide / N64 B | B (east) | Circle (east) | A (east) | X |
| Start / pause | Menu / Start | Options | + | Enter |
| N64 Z | View / Back | Share / Create | − | C |
| N64 L | LB | L1 | L | J |
| N64 R | RB | R1 | R | S |
| N64 C-up | Y (north) | Triangle (north) | X (north) | I |
| Magic / N64 C-down | X (west) | Square (west) | Y (west) | A |
| N64 C-right | RT | R2 | ZR | L |

Magic defaults to the west face button on controllers and A on the keyboard, beside Z and X. Zoom uses the shoulders, with J and S on the keyboard. Use Options → Controls to customize action bindings.

## Options for one run

Run `tetrisphere.exe --help` for all options. For example, use `tetrisphere.exe --fullscreen --msaa4x`. Available options include `--fullscreen`, `--windowed`, `--msaa=off|2x|4x|8x`, `--presentation-filter=nearest|linear|pixel`, and `--texture-filter=linear|three-point`. Presentation filtering affects the final image; texture filtering affects N64 textures. Unsupported MSAA sample counts fall back safely and are reported in diagnostics.

The order of precedence is defaults, saved settings, then options for this run. F11 and Alt+Enter toggle fullscreen without saving the preference. F1 opens or closes the RT64 inspector. Its presentation and texture filter changes last only for the current session. Resolution, aspect, HUD, framebuffer, and MSAA settings are chosen before launch and may require a restart. Inspector controls that could invalidate the 16:9 and HUD fixes are disabled.

See [controls](docs/CONTROLS.md), [troubleshooting](docs/TROUBLESHOOTING.md), [release notes](docs/RELEASE_NOTES.md), and [third-party notices](licenses/THIRD_PARTY_NOTICES.md). [Build information](docs/BUILD.json) identifies this package's source revision; [checksums](docs/SHA256SUMS) cover every distributed file. Do not delete `data/` when replacing the package. The game folder must be writable. After importing a ROM, keep your personal folder private; share the original clean archive instead.

## SDL controller mappings

This package loads the bundled community mapping database before SDL initialization. Optional `data/gamecontrollerdb.txt` entries override bundled entries; explicit SDL settings keep initialization priority. Unknown layouts are reported, never guessed. Saved remaps and family prompts are preserved. See `licenses/controller-db/` for the pinned Zlib notice and provenance.
