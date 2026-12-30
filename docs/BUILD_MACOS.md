# Build Blocksphere on macOS

**Experimental support for Intel and Apple Silicon requires more extensive testing on real Mac hardware.** Blocksphere uses Metal. Choose the arm64 ZIP for Apple Silicon or the x86_64 ZIP for Intel. Both apps are signed locally for testing and have not been notarized by Apple.

[OmskInfo](https://github.com/djultra64/Blocksphere/pull/2) reported playing
the original port on an Intel MacBook Pro (Iris Plus, Big Sur) and an M5 Pro
MacBook Pro. The modes played were unspecified. A local build of the integrated
1.3.2 source ran Training and advanced from Rescue 1:1 to 1:2 on an M5 Max.
See the [hardware and test results](qa/macos-apple-silicon.md) for the exact
scope. The deployment target is macOS 11.0. Testing the downloaded ZIP and
older systems remains open.

## Play from the download

1. Download the matching [macOS ZIP](https://github.com/djultra64/Blocksphere/releases/tag/v1.3.2). Extract the app and move it to Applications.
2. Open Blocksphere. Select your own unmodified Tetrisphere US NTPE revision 0 ROM when asked. Existing personal builds can keep their ROM in `~/Library/Application Support/Blocksphere/tetrisphere-us.z64`.
3. Open **Options > Settings > RetroAchievements** for Casual mode. Sign in with the keyboard. **Remember** stores a token in Keychain when available. **Sign Out** removes it.

Powered by RetroAchievements (retroachievements.org)

After Easy Setup, press **Play** in RecompLauncher to go directly into Blocksphere. The game uses your imported ROM without opening another launcher window. Keep the adjacent `recomplauncher.json` with the app for launcher installations. For a standalone update keep your Application Support folder. Keep a backup of your saves.

## Build locally from source

Use a native Terminal session with full Xcode, the Metal compiler, Git,
CMake 3.20 or later, Ninja and Python 3.11 or later on your PATH. The original
Intel build used Xcode 13.2.1 on Big Sur. Open Xcode once to finish setup.

For the release, download **Source code (zip)** from [the release](https://github.com/djultra64/Blocksphere/releases/tag/v1.3.2)
and extract it in a writable folder. For development, use your checkout.
Open Terminal in the source folder.

On Apple Silicon, `uname -m` should print `arm64`. Run these checks in the
same terminal you will use to build. Xcode can find a placeholder executable
even when the Metal compiler is missing.

```sh
uname -m
xcodebuild -version
xcrun -sdk macosx metal --version
python3 -c 'import tomllib'
cmake --version
ninja --version
```

If Xcode reports a missing Metal toolchain, install it in Xcode. On Xcode
27.3 the following commands installed the component and refreshed the lookup.
Check that the last command prints the compiler version.

```sh
xcodebuild -downloadComponent MetalToolchain
xcrun --no-cache -sdk macosx metal --version
xcrun -sdk macosx metal --version
```

If `python3` still runs Apple's Python 3.9, or CMake and Ninja are missing,
one tested setup uses a separately installed Python 3.11. From the extracted
source folder or checkout, run the following commands. Activate the environment
again in each new terminal.

```sh
python3.11 -m venv .local/mac-tools
source .local/mac-tools/bin/activate
python3 -m pip install cmake==3.31.10 ninja==1.13.2
```

1. Run `bash "Build Blocksphere.command"`. Select your own uncompressed, big-endian Tetrisphere US NTPE revision 0 `.z64` ROM. The script verifies the ROM, downloads and verifies SDL2, builds the pinned dependencies and reveals your personal `Blocksphere.app` in Finder.
2. Open the app. For Casual achievements go to **Options > Settings > RetroAchievements**. Type your credentials with the keyboard and press Enter after each field. **Remember** stores your login token in Keychain when available. Use **Sign Out** to remove it.

The app uses the standard data folder described below. Back it up before testing. Keep your ROM, generated files and app private. For an update, extract the new kit into a fresh folder and repeat the steps. The script refuses to replace an existing app.

## Manual build from Git

```sh
git clone --branch v1.3.2 --single-branch https://github.com/djultra64/Blocksphere.git Blocksphere-mac
cd Blocksphere-mac
mkdir -p .local/macos .local/m0
```

Run the [tool checks above](#build-locally-from-source) in the checkout.
Mount [SDL2-2.30.11.dmg](https://github.com/libsdl-org/SDL/releases/tag/release-2.30.11).
Copy the framework with its symlinks intact and supply your own uncompressed,
big-endian **Tetrisphere US NTPE revision 0** dump. Change the ROM path below.
Renaming a byte-swapped dump will fail validation.

```sh
ditto /Volumes/SDL2/SDL2.framework .local/macos/SDL2.framework
cp "/path/to/your/Tetrisphere.z64" .local/m0/tetrisphere-us.z64
bash tools/macos/build.sh
```

The script fetches the pinned dependencies, builds both recompilers, generates
private code and builds the game and configuration utility. The first run
also compiles the Metal shaders. Set `CMAKE_BUILD_PARALLEL_LEVEL=4` before
the build if memory is limited.

## Run and update

```sh
.local/m1/build-macos/tetrisphere-m1 .local/m0/tetrisphere-us.z64
```

The terminal build keeps its own saves and settings in
`.local/m1/build-macos/data`. Use the arrow keys to move, Z to confirm or
drop, X to cancel or slide, A for magic and Return to start or pause.
Use **Options > Settings > Graphics** to save a window mode. For one run,
pass `--fullscreen` or `--windowed` before the ROM path. See [Controls](../README.md#controls) for gamepads. This build
uses the in-game bindings and ignores the fork's `input.ini`.

For a later release, use its tag in a fresh clone and repeat
`bash tools/macos/build.sh`. The script reuses the generated game code.
If generation was interrupted or the generation inputs change, move both
`.local/m1/macos-generated` and `.local/m1/macos-generated-manifest.json`
aside before rebuilding. Keep the data directory.

## Optional personal app for a manual build

```sh
bash tools/macos/make_app_bundle.sh
open .local/Blocksphere.app
```

The script uses the version from the build, signs locally and refuses to
replace an existing app. To build another copy, use `--output DIR` with a
fresh folder. You can move the finished app in Finder. Keep it private
because it contains code generated from your ROM.

The app uses `~/Library/Application Support/Blocksphere` and copies the ROM
there only if missing. It will use existing saves in that directory, including
those from the original fork. Back them up before testing or use the terminal
build for a separate profile. The app log is
`~/Library/Logs/Blocksphere/blocksphere.log`.

## What to report

Please open a [Blocksphere issue](https://github.com/djultra64/Blocksphere/issues)
with the release number or source revision, Mac model, chip, macOS and Xcode versions,
the modes you tried and the first error if a step failed. For a successful
build, try Training and a Rescue level transition. Check piece shapes,
occlusion, fullscreen bars, audio and input prompts. Quit via the game menu
and the window close button in separate runs, then reopen to check settings
and progress. Mention whether you used Terminal or the app.

Remove personal paths from any error excerpt. Keep ROMs, generated code,
captures, audio, saves, bundles and full logs private.

## Build details

Xcode 13 compatibility edits and Metal fixes apply to build-tree copies.
The dependency checkouts stay untouched. macOS uses a non-HiDPI Metal view,
disables RT64 idle dispatches and uses system controller support by default.
On arm64, sse2neon supplies the vector operations. The build disables fused
multiply-add and strict aliasing for the generated game code.
On arm64, ultramodern reports a graphics task's RSP work as finished only
after RT64 has read the display list. Reporting it earlier let the game reuse
those buffers while RT64 was still reading them, which caused magenta
corruption and hangs at level ends on Apple Silicon.

The GitHub distribution jobs build from verified generated inputs in a restricted environment. They receive no ROM or diagnostic captures. The local Mac script uses an explicit ROM-based audio path. It verifies the ROM
and the exact audio microcode range against the project manifests, then
regenerates and compares the RSP source at build time. This path does not
run the private graphics and audio capture replay. The existing four-input
diagnostic path still requires the complete capture set.
