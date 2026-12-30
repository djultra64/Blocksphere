# macOS validation

## Apple Silicon graphics timing in 1.3.3

[OmskInfo](https://github.com/djultra64/Blocksphere/pull/2) reported an
hour of play on the original Intel port and a freeze with magenta pixels
in the 1.3.1 Apple Silicon download. Audio continued after the picture
stopped. In [PR #4](https://github.com/djultra64/Blocksphere/pull/4),
OmskInfo reported completing several Rescue levels on an M5 Pro after
moving the graphics task's completion notification past the display-list
read. Intel keeps the original scheduling. The checks on the pinned source
also reject absent, duplicated or reordered submission calls.

For a hardware check of a new ZIP, record the archive hash, chip and macOS
version. Back up the profile and try Training and several Rescue level
transitions. Check that both the end-of-level message and the next board
appear and that the game still responds. Relaunch after saving and confirm
that progress and settings persist. Repeat with the Intel package. An
automated launch check does not exercise those transitions.

The [distribution workflow](../../.github/workflows/macos.yml) runs the
Mac Python tests against the pinned sources and the native CTest suite
available without a ROM. It reopens each ZIP, verifies the signature,
architecture, version, bundled mappings and launcher manifest, and checks
the launcher with missing and invalid inputs. The runner receives no ROM.
Hardware observations below apply to the specific contributor builds.

## Apple Silicon validation for Blocksphere 1.3.2

On 2026-12-26 [shadowmx](https://github.com/djultra64/Blocksphere/pull/3) tested a native Release build from `d513434`, ran Training Basics
and advanced from Rescue 1:1 to 1:2 on an Apple M5 Max (`Mac17,14`).
The run used macOS 27.2 (26B123), Xcode 27.3 (27C47), SDK 27.3,
Apple Clang 21.0.0, Metal 32023.928, Python 3.11.18, CMake 3.31.10,
Ninja 1.13.2 and SDL2 2.30.11. These are tested versions. The 11.0
deployment target records the build configuration only.

### Reproduction and acceptance

Follow the [manual build](../BUILD_MACOS.md#manual-build-from-git) with
the changes in this checkout and a private US NTPE revision 0 ROM.
The game and configuration utility alone do not build the test suite.
From the repository root, with the same tools on PATH, run

```sh
build=.local/m1/build-macos
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure
python3 -m unittest discover -s tests -p test_macos_port.py
```

For the personal app, run `bash "Build Blocksphere.command"` from a
checkout without an app at its root. The command reused the verified ROM,
framework and build directory in this run. Check both executables and
the nested framework signature before launching.

```sh
app=Blocksphere.app
lipo -archs "$app/Contents/MacOS/Blocksphere"
lipo -archs "$app/Contents/MacOS/tetrisphere-m1"
codesign --verify --deep --strict "$app"
open "$app"
```

| Check | Observed result |
| --- | --- |
| Native startup | Both executables reported arm64. Strict ad hoc signature verification passed. RT64 selected Metal on the M5 Max, submitted display lists and presented frames. |
| Windowed 16:9 | The standalone app opened at 1280 × 720. Training Basics displayed the sphere, pieces and tutorial text. Down and Z advanced the tutorial. Return paused and the Exit option returned to the menu. |
| Rescue | Arrow keys rotated the sphere. Z dropped pieces. Matching groups cleared, the core became visible and the score advanced. Retry worked after game over. The next board displayed 1:2 and 82,400 points. Pause and return to the menu still worked. |
| Fullscreen 4:3 | An isolated profile set to 4:3 with `tetrisphere-config` showed centered side bars on a 3072 × 1728 desktop. Relaunch without `--fullscreen` restored 960 × 720 windowed and retained 4:3. |
| Input and shutdown | Keyboard and SDL virtual controller input changed the logged confirm prompt between Z and A. Close Game emitted `close_game_requested`. Command-W and the native close button closed the app in separate runs. |
| Audio and storage | The terminal build submitted non-silent stereo PCM to SDL. The app created settings and EEPROM files in Application Support. The terminal profile stayed in its own data directory. |

The gameplay runs used the manually bundled game. After the test fixes
changed the build identifier, the wrapper-built app was checked again for
architecture, signature, Metal presentation and native window close.
All 61 CTest cases and six Mac Python tests passed with the changes.

### Build and test findings

- Xcode located a Metal stub before the component was installed. A fresh
  lookup followed by a normal version check verified the installed compiler.
- Seven CTest cases failed initially. Six could not load SDL2 and one
  relocated the configurator without its framework. After fixing the
  framework paths, SDL rejected the controller test's Linux platform tag
  on macOS. The fixture now asks SDL for its platform. The mounted AppImage
  assertion uses Linux's XDG data path and runs only on Linux.
- Option-Return reached the game as Start. The current SDL event loop
  does not dispatch fullscreen keys to the window mode controller and
  RT64 developer mode is disabled. Use Graphics or the launch flags.

### Remaining coverage

The downloaded release ZIP, Gatekeeper on a fresh download, Intel and
other macOS versions, physical controllers, two-player play, listening
quality, named-profile progress after restart, online achievements and
Keychain login were outside this run. Keep ROMs, generated code, logs,
captures, audio, saves and personal apps private.

Blocksphere is djultra64's project. OmskInfo contributed the original
Mac port. OpenAI Codex assisted with this validation, test fixes and
documentation. See the [AI disclosure](../../README.md#ai-disclosure),
[creator and dependency credits](../../README.md#credits-and-attribution)
and [third-party notices](../../THIRD_PARTY_NOTICES.md).
