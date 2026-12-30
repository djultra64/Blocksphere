# Blocksphere 1.3.3

## Mac stability

This release fixes a freeze that could leave the screen covered in magenta pixels on Apple Silicon, especially at the end of a Rescue level. If you build from source, Blocksphere now checks that the Metal compiler works before downloading dependencies.

Thanks to [OmskInfo](https://github.com/OmskInfo) for the Mac port and graphics fix, and to [shadowmx](https://github.com/shadowmx) for the Metal and SDL fixes and Apple Silicon testing.

## Choose your download

- **Mac with Apple Silicon** — download [macOS arm64](https://github.com/djultra64/Blocksphere/releases/download/v1.3.3/Blocksphere-v1.3.3-macOS-arm64.zip).
- **Mac with Intel** — download [macOS x86_64](https://github.com/djultra64/Blocksphere/releases/download/v1.3.3/Blocksphere-v1.3.3-macOS-x86_64.zip).
- **Windows x64** — extract the ZIP and run `tetrisphere.exe`.
- **Linux x64** — extract the tarball and run `./tetrisphere`, or make the AppImage executable and launch it.

On Mac, extract the ZIP, move **Blocksphere.app** to Applications and open it. No Xcode is required. The apps use Metal, have ad hoc signatures and have not been notarized by Apple. See the [Mac installation guide](https://github.com/djultra64/Blocksphere/blob/v1.3.3/docs/beta/macos/README.md).

## Play and update

Supply your own unmodified **Tetrisphere USA ROM (NTPE, revision 0)**. No ROM is included. Use the arrow keys to move, Z to confirm, X to cancel and Enter or Return to start or pause. Change controls in **Options > Controls** and window mode in **Options > Settings > Graphics**.

Back up your saves before updating. On Mac, replace the app and keep `~/Library/Application Support/Blocksphere`. For extracted PC installations, copy the old `data/` folder into the new game folder before launch. With RecompLauncher, update through the launcher and press **Play** after Easy Setup.

[Report bugs](https://github.com/djultra64/Blocksphere/issues) with your platform, version, game mode and steps to reproduce. Keep ROMs, saves, captures and credentials private.
