# Blocksphere 1.3.3 for macOS

## Install and play

Use the `arm64` ZIP for a Mac with an Apple M-series chip or the `x86_64` ZIP for a Mac with an Intel processor. Check **Apple menu > About This Mac** if you are unsure. Blocksphere uses Metal and targets macOS 11 or later. You do not need Xcode.

1. Extract the ZIP and move **Blocksphere.app** to Applications.
2. Open the app. The app has an ad hoc signature and Apple has not notarized it. If macOS blocks it, check the [official release](https://github.com/djultra64/Blocksphere/releases/tag/v1.3.3) and [Apple's guidance on opening apps](https://support.apple.com/guide/mac-help/mh40616/mac).
3. Select your own unmodified **Tetrisphere USA (NTPE, revision 0)** ROM. Blocksphere accepts `.z64`, `.v64`, `.n64` or a ZIP containing one ROM. The download includes no ROM. Once imported, the game can use its saved copy.

With RecompLauncher, keep `recomplauncher.json` beside the app. Use Easy Setup to import the ROM, then press **Play**.

## Controls

Use the arrow keys to move, **Z** to confirm or drop, **X** to cancel or slide, **A** for Magic and **Return** to start or pause. The default confirm button is Xbox A, PlayStation Cross or Nintendo Switch B. Cancel is Xbox B, PlayStation Circle or Switch A.

Open **Options > Controls** to remap actions or choose a controller family. Select **Apply** to save. Use **Options > Settings > Graphics** to change the aspect ratio or window mode. For Casual achievements, sign in under **Options > Settings > RetroAchievements**. Remember saves a token in Keychain when available. Sign Out removes it.

Powered by RetroAchievements (retroachievements.org)

## Updates and support

Quit the game and back up `~/Library/Application Support/Blocksphere` before replacing the standalone app. In Finder, press **Shift-Command-G** to open that folder. Keep it in place to retain your settings, saves and imported ROM. If you use RecompLauncher, update through the launcher to keep its separate data.

[Report a problem](https://github.com/djultra64/Blocksphere/issues) with the version, Mac model and chip, macOS version, game mode and steps to reproduce it. Keep ROMs, account details, saves, captures and full logs private. The [Mac guide](https://github.com/djultra64/Blocksphere/blob/v1.3.3/docs/BUILD_MACOS.md) covers local builds and troubleshooting.
