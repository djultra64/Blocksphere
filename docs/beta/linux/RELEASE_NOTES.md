# Blocksphere 1.2.3 — Linux x86-64

- Fixed a freeze that could leave the screen black after finishing a level on some PCs. The game
  kept running and reading the controller, but the next screen never appeared.
- The game log now records when saving progress or switching the audio output takes unusually
  long, which helps with bug reports.

Also in this download, from 1.2.2:

- Play from [RecompLauncher](https://recomplauncher.com): drop your ROM on its setup screen, and
  it is checked, imported once and backed up with your progress and settings. Big Picture mode
  starts the game full screen.
- Extract and play: this download contains the game itself, ready to run.
- Runs on glibc 2.35 or newer, including Ubuntu 22.04 and the Steam Deck. SDL2 is included.
- A single-file AppImage is also available. Run as one file, it keeps its data in
  `~/.local/share/Blocksphere`.
- The game keeps logs for its last ten runs in `data/diagnostics/`. Attach the newest one to bug
  reports.

Bring your own Tetrisphere US NTPE revision 0 ROM. Extract the archive and run `./tetrisphere`.
To keep your progress from an earlier version, copy its `data/` folder into the new game folder
before launching. Report bugs at <https://github.com/djultra64/Blocksphere/issues>.
