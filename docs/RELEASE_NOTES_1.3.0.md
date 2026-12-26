# Blocksphere 1.3.0

## RetroAchievements

Open **Options > Settings > RetroAchievements** to sign in and play the existing [Tetrisphere set](https://retroachievements.org/game/10172) in Casual mode. Leave it signed out to play offline. Use a keyboard to enter your account details. Press Enter to finish a field or Esc to cancel.

- Browse achievements with Up and Down. Left and Right change pages. Earned achievements have a check mark. A trophy appears when you unlock one.
- **Remember** is optional. It saves a login token in the system credential store when available. Your password is never saved. Press Up from the first achievement to reach **Sign Out**.
- Graphics moved to **Options > Settings > Graphics**. Controller remapping is still under **Options > Controls**.

## Downloads and updates

Bring your own Tetrisphere US NTPE revision 0 ROM. No game data is included.

- **Windows x64** ? Extract the ZIP and run `tetrisphere.exe`.
- **Linux x64** ? Extract the tarball and run `./tetrisphere`, or make the AppImage executable and launch it. Install libcurl and libsecret if your distribution does not include them.
- **macOS Intel and Apple Silicon ? experimental build kit.** This version needs more extensive testing on real Mac hardware. The download builds a personal app on your Mac and requires Xcode with Metal, CMake, Ninja, Python 3.11 or later and an uncompressed US revision 0 `.z64` ROM. Follow the [macOS guide](https://github.com/djultra64/Blocksphere/blob/v1.3.0/docs/BUILD_MACOS.md). Thanks to [OmskInfo](https://github.com/OmskInfo) for the original macOS work.

For an extracted PC installation, copy your previous `data/` directory into the new game folder before starting. Keep a backup. RecompLauncher users can update through the launcher.

Report problems, including port-specific achievement issues, on the [Blocksphere issue tracker](https://github.com/djultra64/Blocksphere/issues). Never attach credentials, ROMs or saves.
