# Blocksphere 1.3.2

## Straight to Game in RecompLauncher

After Easy Setup, press **Play** in RecompLauncher to go directly into Blocksphere. The game uses your imported ROM without opening another launcher window.

This update adds the Straight to Game declaration to every download. If you already set up Blocksphere in RecompLauncher, update it there to keep your existing data. Gameplay and save formats are unchanged.

## macOS downloads

**Experimental. These builds need more testing on real Intel and Apple Silicon Macs.** Download the ZIP for your processor, extract it and move Blocksphere.app to Applications. No Xcode or local compilation is required. These builds are ad hoc signed and have not been notarized by Apple.

- **Apple Silicon** (M-series) — choose the `arm64` ZIP.
- **Intel** — choose the `x86_64` ZIP.

The [Mac guide](https://github.com/djultra64/Blocksphere/blob/v1.3.2/docs/BUILD_MACOS.md) covers installation, updates and reporting problems. Thanks to [OmskInfo](https://github.com/OmskInfo) for the original macOS work.

## Installation and updates

Supply your own unmodified Tetrisphere US NTPE revision 0 ROM. No ROM is included.

- **Windows x64** — extract the ZIP and run `tetrisphere.exe`.
- **Linux x64** — extract the tarball and run `./tetrisphere`, or make the AppImage executable and launch it. Install libcurl and libsecret if needed.
- **RecompLauncher** — use the launcher to update and import your game.

Back up your saves. For extracted Windows and Linux installations, copy the previous `data/` folder into the new game folder before launching. Report problems on the [Blocksphere issue tracker](https://github.com/djultra64/Blocksphere/issues). Keep ROMs, saves and credentials private.
