# Blocksphere 1.2.2

- Play from [RecompLauncher](https://recomplauncher.com): drop your ROM on its setup screen, and
  it is checked, imported once and backed up with your progress and settings. Big Picture mode
  starts the game full screen.
- Extract and play: each download now contains the game itself, ready to run. No installer is
  needed.
- Windows no longer needs the Visual C++ Redistributable; the runtime files are included.
- Linux runs on glibc 2.35 or newer, including Ubuntu 22.04 and the Steam Deck, with SDL2
  included. A single-file AppImage is also available.
- Paths with accented letters, such as a `Juegos José` folder, work on Windows.
- The game keeps logs for its last ten runs in `data/diagnostics/`. Attach the newest one to bug
  reports.

Bring your own Tetrisphere US NTPE revision 0 ROM. Extract the download and run `tetrisphere`
(Linux) or `tetrisphere.exe` (Windows), or install Blocksphere from RecompLauncher. To keep your
progress from an earlier version, copy its `data/` folder into the new game folder before
launching. Report bugs at <https://github.com/djultra64/Blocksphere/issues>.
