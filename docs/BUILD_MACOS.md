# Building Blocksphere on macOS (Intel and Apple Silicon)

> This macOS port was prepared with AI assistance (Claude Code). It has been
> built and played on an Intel Mac and an Apple Silicon (M5) Mac. Expect to
> report build errors and iterate on other machines.
> Original port work and project direction: **djultra64**.

This guide builds the game from your own **Tetrisphere US NTPE revision 0**
ROM. Everything derived from the ROM stays under the Git-ignored `.local/`
folder. Never commit or share those files.

On macOS, RT64 renders with **Metal**. You do not need Vulkan or MoltenVK.

## Which Mac?

The same steps build a native game on both kinds of Mac. Build on the Mac
that will run the game; each build only runs natively on its own kind of
processor. Only steps 1 and 6 differ:

| | Intel Mac | Apple Silicon Mac (M1 or later) |
|---|---|---|
| Tested on | MacBook Pro, Intel Iris Plus, macOS 11.7 Big Sur | MacBook Pro, M5, current macOS |
| Xcode | 13.2.1 (the newest for Big Sur) | The current Xcode for your macOS |
| Architecture in step 6 | `x86_64` | `arm64` |

Both builds target macOS 11 or later. On Apple Silicon, the RSP vector code
uses `sse2neon` (bundled with N64ModernRuntime) in place of x86 SSE4.1, and
RT64 compiles its shaders with its arm64 tools.

The arm64 build also compiles the recompiled game code so that it computes
exactly what the Intel build does:

- `-fno-strict-aliasing`. The recompiled code reads and writes the same N64
  memory through 32-, 16- and 8-bit pointers. With strict aliasing, Clang's
  arm64 optimiser reordered those accesses: pieces had the wrong shape, the
  alignment sound repeated and effects inside the sphere pointed the wrong
  way. This was the cause of the visible problems.
- `-ffp-contract=off`, so multiply and add are not fused (x86-64 has no FMA
  in this build).
- Float-to-integer conversions return the x86-64 results for NaN and
  out-of-range values (`include/tetrisphere/clang_recomp_func.h`).
  `TETRISPHERE_DEBUG_FCVT=1` logs such conversions.

The arm64 build also compiles a patched copy of ultramodern's `events.cpp`.
Upstream tells the game that a graphics task's RSP work is finished before
RT64 has read the display list. On fast Apple Silicon cores the game then
reused those buffers while RT64 was still reading them, which showed magenta
garbage and left the game stuck at level ends. The patched copy reports the
RSP as finished after RT64 has read the display list.
`TETRISPHERE_EARLY_SP_COMPLETE=1` restores the original order.

`-DTETRISPHERE_RECOMP_EXTRA_FLAGS=...` adds compiler options for the
recompiled code only, for example `-O1` when investigating a similar problem.

## What differs from the Linux protocol

- The game no longer needs the three private emulator captures
  (`TETRISPHERE_GRAPHICS_SNAPSHOT`, `TETRISPHERE_GRAPHICS_COMMANDS`,
  `TETRISPHERE_AUDIO_SNAPSHOT`). They now only enable the optional
  `microcode_live` diagnostic test.
- The audio microcode that RSPRecomp needs is copied from your ROM by
  `tools/build/extract_audio_ucode.py`. The script accepts the bytes only if
  their SHA-256 matches the hash recorded in `config/recomp/microcodes.json`.
- SDL2 comes from the official `SDL2.framework` download, so Homebrew is not
  needed. The build copies the framework into `lib/` next to each executable.
- On macOS the build compiles patched copies of two RT64 sources, leaving the
  pinned checkout unmodified. Most patches let plume's Metal backend run on
  macOS 11 and fix its state handling. One works around Intel GPU drivers
  that store no depth for RT64's 3D draws, which made hidden surfaces show
  through: 3D pipelines now always blend through the shader's second output,
  which leaves the colour unchanged. `RT64_NO_DUAL_SOURCE_WORKAROUND=1` turns
  this off for comparison. `tools/macos/metal_depth_probe.mm` tests the
  driver behaviour on its own; build instructions are at the top of the file.
- A second Intel driver workaround also clears the screen with a full-size
  draw, because clear-only passes were skipped and left stale memory in the
  fullscreen bars. `PLUME_NO_EMPTY_CLEAR_WORKAROUND=1` turns it off.
- Both GPU workarounds are also active on Apple Silicon, where they
  should not change the picture. If something looks wrong there, try turning
  each one off with its variable and report what changed.
- The game window is not high-DPI, because RT64 sizes its Metal output in
  points; a high-DPI window shrank the picture into a corner in fullscreen.
- SDL's HIDAPI controller drivers are disabled on macOS. With a generic USB
  controller they let macOS write past an input buffer, which caused random
  crashes. Controllers then use macOS's own support. Setting
  `SDL_JOYSTICK_HIDAPI=1` re-enables HIDAPI.

## 1. Install the tools (one time)

1. **Xcode.** On an Intel Mac with Big Sur, use Xcode 13.2.1, the newest
   that Big Sur supports. On Apple Silicon, use the current Xcode from the
   App Store. Install the full Xcode (not only the Command Line Tools), open
   it once to accept the licence, then select it:

   ```bash
   sudo xcode-select -s /Applications/Xcode.app
   ```

   Check that the Metal shader compiler is available. It should print a
   version, not an error:

   ```bash
   xcrun -sdk macosx metal --version
   ```

   Recent Xcode versions install the Metal toolchain separately. If the
   command reports a missing Metal toolchain, download it and check again:

   ```bash
   xcodebuild -downloadComponent MetalToolchain
   ```

2. **CMake 3.20 or newer.** Download the macOS `.dmg` from cmake.org, drag
   CMake into Applications, then add its command-line tools to your PATH:

   ```bash
   echo 'export PATH="/Applications/CMake.app/Contents/bin:$PATH"' >> ~/.zshrc
   ```

3. **Ninja.** Download `ninja-mac.zip` from the Ninja releases page on
   GitHub, unzip it, and move `ninja` into a folder on your PATH:

   ```bash
   mkdir -p ~/bin && mv ~/Downloads/ninja ~/bin/ && chmod +x ~/bin/ninja
   ```

   ```bash
   echo 'export PATH="$HOME/bin:$PATH"' >> ~/.zshrc
   ```

   If macOS blocks it as "unidentified developer", run
   `xattr -d com.apple.quarantine ~/bin/ninja`.

4. **Python 3.11 or newer.** Install it from python.org (the "macOS 64-bit
   universal2 installer"). Big Sur's built-in `python3` is too old.

The CMake, Ninja and Python downloads above run natively on both kinds of
Mac. Do not run the build from a Terminal opened with Rosetta: CMake picks
RT64's shader tools for the processor it runs on.

Open a new Terminal window and confirm the versions:

```bash
cmake --version; ninja --version; python3 --version
```

## 2. Get the source and SDL2

```bash
git clone https://github.com/OmskInfo/Blocksphere.git
```

```bash
cd Blocksphere
```

Download `SDL2-2.30.11.dmg` from the SDL releases page on GitHub
(github.com/libsdl-org/SDL/releases/tag/release-2.30.11). Open it and copy
`SDL2.framework` into the project:

```bash
mkdir -p .local/macos && cp -R /Volumes/SDL2/SDL2.framework .local/macos/
```

Copy your ROM into the project (a `.z64`, `.v64` or `.n64` file works):

```bash
mkdir -p .local/m0 && cp /path/to/your/Tetrisphere.z64 .local/m0/tetrisphere-us.z64
```

## 3. Fetch the pinned dependencies

This clones the exact N64Recomp, N64ModernRuntime and RT64 revisions with
their submodules. It can take several minutes.

```bash
python3 tools/build/fetch_dependencies.py --root .local/deps
```

## 4. Build the recompiler and generate the game code

```bash
cmake -S .local/deps/N64Recomp -B .local/m1/toolchain/n64recomp-build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

Xcode 13's C++ library lacks two C++20 features the pinned N64Recomp uses.
`tools/build/macos_compat.py` makes equivalent edits for the build and then
restores the original files, because the next step requires an unmodified
checkout. Newer Xcode versions do not need the edits, but they do no harm, so
run the same commands on every Mac. Always run the `revert` command, even if
the build fails:

```bash
python3 tools/build/macos_compat.py apply
```

```bash
cmake --build .local/m1/toolchain/n64recomp-build --target N64Recomp RSPRecomp
```

```bash
python3 tools/build/macos_compat.py revert
```

```bash
python3 -m tools.recomp.generate create-receipt
```

```bash
python3 -m tools.recomp.generate generate --rom .local/m0/tetrisphere-us.z64 --output .local/m1/macos-generated --manifest .local/m1/macos-generated-manifest.json --recompiler .local/m1/toolchain/n64recomp-build/N64Recomp
```

## 5. Extract and recompile the audio microcode

```bash
python3 tools/build/extract_audio_ucode.py .local/m0/tetrisphere-us.z64
```

It prints one line with `"event": "audio_ucode_extracted"`. If it reports
that no block matches the recorded hash, stop and report the message.

```bash
.local/m1/toolchain/n64recomp-build/RSPRecomp config/recomp/audio-rsp.toml
```

This writes `.local/m1/microcode/audio-rsp-recompiled.c`.

## 6. Configure and build the game

On an **Intel Mac**:

```bash
cmake -S . -B .local/m1/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DSDL2_DIR="$PWD/.local/macos/SDL2.framework/Resources/CMake" -DTETRISPHERE_ROM=.local/m0/tetrisphere-us.z64 -DTETRISPHERE_GENERATED_DIR=.local/m1/macos-generated/functions -DTETRISPHERE_GENERATION_MANIFEST=.local/m1/macos-generated-manifest.json -DTETRISPHERE_RSP_RECOMP_SOURCE=.local/m1/microcode/audio-rsp-recompiled.c
```

On an **Apple Silicon Mac**:

```bash
cmake -S . -B .local/m1/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DSDL2_DIR="$PWD/.local/macos/SDL2.framework/Resources/CMake" -DTETRISPHERE_ROM=.local/m0/tetrisphere-us.z64 -DTETRISPHERE_GENERATED_DIR=.local/m1/macos-generated/functions -DTETRISPHERE_GENERATION_MANIFEST=.local/m1/macos-generated-manifest.json -DTETRISPHERE_RSP_RECOMP_SOURCE=.local/m1/microcode/audio-rsp-recompiled.c
```

CMake prints `Tetrisphere target architecture:` with the architecture it
builds for. If you switch an existing build folder to the other
architecture, delete `.local/m1/build-macos` first.

```bash
cmake --build .local/m1/build-macos --target tetrisphere-m1 tetrisphere-config blocksphere-launcher
```

The first build compiles RT64 and its Metal shaders and takes a while.

## 7. Run

```bash
.local/m1/build-macos/tetrisphere-m1 .local/m0/tetrisphere-us.z64
```

F11 or Alt+Enter toggles fullscreen. Run with `--help` for other options.

To assign keys and controller buttons freely, see
[Custom input mapping](INPUT_MAPPING.md).

## 8. Make an app (optional)

To start the game like any other Mac app, without a Terminal window, build a
personal app bundle from the finished build:

```bash
tools/macos/make_app_bundle.sh --install
```

This creates `.local/Tetrisphere.app` for the Mac you built on and copies it to `/Applications`
(leave out `--install` to only create it). The app keeps its ROM, saves,
settings and `input.ini` in `~/Library/Application Support/Blocksphere`; on
the first run of the script, the ROM and any files from the build folder's
`data` folder are copied there. Edit `input.ini` in that folder from then on.
The game's output goes to `~/Library/Logs/Blocksphere/tetrisphere.log`.

Run the script again after each rebuild to update the app. Your data folder is
left as it is. The app contains game code recompiled from your ROM, so keep it
for yourself and do not share it.

## Reporting problems

If the game crashes while running, run it inside the debugger to get the
location of the crash:

```bash
lldb -o run -- .local/m1/build-macos/tetrisphere-m1 .local/m0/tetrisphere-us.z64
```

When it stops, type `bt` and press Return, then report the output. Type
`quit` to exit.

When a step fails, copy the **first** error from the output (not only the
last lines) and report it with the step number. Remove your user name and
private paths from the text, and never attach the ROM, generated code, saves
or captures.
