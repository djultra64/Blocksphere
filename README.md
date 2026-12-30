<p align="center">
  <img src="assets/branding/blocksphere-banner.png" alt="Blocksphere" width="820">
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/blocksphere"><img src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" alt="Get it on RecompLauncher" height="56"></a>
</p>

> This project was created with AI assistance. If that's not your cup of tea, feel free to move along.

# Blocksphere

A Nintendo 64 Tetrisphere recompilation.

A community port of **Tetrisphere** for Linux and Windows x86-64, with native macOS support for Intel and Apple Silicon, built through static recompilation with N64Recomp, N64ModernRuntime, RSPRecomp, and RT64.



This is an independent fan project, with no affiliation with or endorsement from the original developers, publisher, or rights holders.

Project direction, original port work and playtesting: **djultra64**.

## Why I built this

I started Blocksphere to better understand how video games are developed and to grow my (limited) skills as a programmer. Working with a game I enjoy gives that learning a concrete purpose: understanding how its code was developed, how its rendering, audio, input, and platform services fit together, and what it takes to bring them to a modern PC.

I set the project's direction, define its requirements, choose priorities, and make the decisions about what is ready and what needs more work. My hands-on playtesting, visual comparisons, listening tests, and feedback have driven repeated fixes to widescreen presentation, audio, controls, and usability. I also contributed code reviews and ideas for implementation.

AI is one of the tools I use throughout this process. The goal is to learn through investigation, experimentation, and iteration, and to build something I can understand and keep improving.

**Blocksphere 1.3.3 is available for Linux, Windows and macOS.** [Download Blocksphere](https://github.com/djultra64/Blocksphere/releases/latest). Share bug reports and suggestions through [GitHub Issues](https://github.com/djultra64/Blocksphere/issues).

**How to play:** you need your own unmodified **Tetrisphere USA ROM (NTPE, revision 0)** as `.z64`, `.v64`, `.n64` or `.zip`. Install Blocksphere from [RecompLauncher](https://recomplauncher.com/game/blocksphere) and drop the ROM on its setup screen, or extract a release and pick the ROM when the game asks for it.

## What's new in 1.3.3

On Apple Silicon, a graphics timing fix prevents the magenta screen corruption and freeze reported at the end of Rescue levels. Mac builds from source now check the Metal compiler before downloading dependencies.

[Choose the right Mac download](docs/beta/macos/README.md) for your Apple Silicon or Intel Mac. Both apps are ad hoc signed and have not been notarized by Apple.

## What's new in 1.3.2

RecompLauncher now recognizes **Straight to Game**. After Easy Setup, press **Play** in RecompLauncher to go directly into Blocksphere. The game uses your imported ROM without opening another launcher window.

## What's new in 1.3.1

- RecompLauncher can identify Blocksphere's Casual RetroAchievements support. Sign in inside the game. RetroAchievements and Recomp Achievements track progress separately.
- Download [Blocksphere.app for Mac](docs/BUILD_MACOS.md) for Apple Silicon or Intel.

## What's new in 1.3.0

- Sign in under **Options > Settings > RetroAchievements** to earn Casual achievements. Graphics is now under **Options > Settings > Graphics**.
- The [optional build kit](docs/BUILD_MACOS.md) creates a personal app on an Intel or Apple Silicon Mac using Xcode and your own uncompressed US revision 0 `.z64` ROM.

## What's new in 1.2.3

Fixed a freeze that could leave the screen black after finishing a level on
some PCs. The game log now records when saving progress or switching the audio
output takes unusually long.

## What's new in 1.2.2

Blocksphere works with RecompLauncher: the launcher checks and imports your ROM
once, backs up your progress and settings, and starts the game full screen in
Big Picture mode. Each download now contains the game, ready to run, with no
installer. Windows no longer needs the Visual C++ Redistributable, and Linux
runs on glibc 2.35 or newer, with a single-file AppImage also available.

## Features

- Native executables with RT64 rendering and recompiled RSP audio. Linux and Windows use Vulkan. macOS uses Metal.
- Original gameplay and modes, including Rescue, Hide & Seek, Puzzle, Time Trial, Training, and VS, with local two-player support.
- 4:3 and 16:9 presentation, with game-specific HUD, pause-image, and framebuffer fixes.
- Saved graphics settings: resolution, aspect ratio, window mode, refresh request, MSAA, presentation filtering, and texture filtering.
- Keyboard and controller input, persistent remapping by action, and prompts that follow the last active input device.
- One-time import of a supported ROM, with settings and progress stored locally.

## Requirements

- On Linux and Windows, an x86-64 PC with a Vulkan-capable graphics driver.
- On macOS, a Metal-capable Mac and the matching build for Apple Silicon (`arm64`) or Intel (`x86_64`). See the [Mac guide](docs/BUILD_MACOS.md) and [Apple Silicon test results](docs/qa/macos-apple-silicon.md).
- On Linux, glibc 2.35 or newer, D-Bus and libcurl. SDL2 is included. Builds with saved login support also require libsecret.
- On Windows, Windows 10 version 1903 or newer. The Visual C++ runtime is included.
- Your own **Tetrisphere US NTPE revision 0** ROM. Other regions, revisions, and modified ROMs are not supported.

No ROM, extracted original game assets, save files, or captured audio are distributed with this project. Do not submit those files in issues or pull requests.

## Getting started

On macOS, follow the [Mac installation instructions](docs/beta/macos/README.md). The steps below apply to the PC downloads.

1. Extract the entire package and keep its folders and runtime libraries together.
2. Run `./tetrisphere` on Linux or `tetrisphere.exe` on Windows. On Linux you can also run the single-file AppImage.
3. Select your supported ROM or ZIP when the game asks for it. The game also finds a matching ROM beside the executable, or accepts `--game=PATH`. It imports the ROM once.
4. To update, extract the new version into a new folder and copy your previous folder's `data/` into it before launching.

### Data folder

Blocksphere stores the imported ROM, progress, settings and recent diagnostics together.

- The `data/` folder beside the executable for extracted PC releases and the Mac terminal build.
- `~/Library/Application Support/Blocksphere` for the standalone Mac app. The app also writes a [launch log](docs/BUILD_MACOS.md#optional-personal-app-for-a-manual-build).
- `recompdata/` inside the game's folder, when RecompLauncher starts it.
- `~/.local/share/Blocksphere`, when the Linux AppImage runs as a single file.

### RecompLauncher

Blocksphere works with [RecompLauncher](https://recomplauncher.com). The launcher checks your ROM, imports it once, starts the game full screen in Big Picture mode, and backs up your progress and settings. Launcher settings (window mode, anti-aliasing, picture scaling, texture filtering) apply when the game starts from the launcher; "Game's option" keeps the in-game setting. Developer details are in [docs/RECOMPLAUNCHER.md](docs/RECOMPLAUNCHER.md).

Open **Options → Settings → Graphics** for graphics settings and **Options → Controls** for controller remapping. Use Apply to save control changes. Restart the game when a setting requests it. Run the game's `--help` for options that apply to one launch.

Choose the window mode in Graphics or pass `--fullscreen` or `--windowed` for one launch.

### RetroAchievements

Powered by RetroAchievements (retroachievements.org)

Open **Options > Settings > RetroAchievements**. Play offline by leaving the fields blank. To connect, select each field and type with a keyboard. Press Enter to finish or Esc to cancel. Select **Sign In** to load the existing [Tetrisphere set](https://retroachievements.org/game/10172) in Casual mode. The game identifies your validated ROM locally and sends its RetroAchievements hash. The ROM stays on your PC.

Use Up and Down to browse achievements, Left and Right to skip four entries, and Back to return to Settings. A check mark indicates an earned achievement. A trophy appears during play and the window title briefly shows the achievement name. **Sign Out** is below the last entry. Press Up from the first entry to reach it directly.

**Remember** is off by default. It saves your username and login token in Windows Credential Manager, macOS Keychain or Linux Secret Service when available. The password is never saved. Sign out to remove the saved login. If automatic login fails, turn Remember off to forget the account. Avoid sharing account details or screenshots of the login page. Report integration issues to [Blocksphere](https://github.com/djultra64/Blocksphere/issues).

## Controls

Actions are mapped to **physical button positions**, and displayed labels follow the last active device. Nintendo Switch swaps the A/B and X/Y names relative to Xbox at the same positions.

| Action | Xbox | PlayStation | Nintendo Switch | Keyboard |
| --- | --- | --- | --- | --- |
| Move / navigate | Left stick or D-pad | Left stick or D-pad | Left stick or D-pad | Arrow keys |
| Confirm / drop | A (south) | Cross (south) | B (south) | Z |
| Cancel / slide | B (east) | Circle (east) | A (east) | X |
| Magic | X (west) | Square (west) | Y (west) | A |
| Original C-up input | Y (north) | Triangle (north) | X (north) | I |
| Start / pause | Menu / Start | Options | + | Enter |

Saved remapping overrides these defaults. In Options → Controls, choose Auto, Keyboard, Xbox, PlayStation or Nintendo Switch under Layout. Auto follows the active device. Two-player play uses independent input devices.

## Development

The [macOS build guide](docs/BUILD_MACOS.md) covers Intel and Apple Silicon.
See the [RetroAchievements build and verification notes](docs/qa/retroachievements.md) for the pinned client, Linux prerequisites and offline checks.

Dependency revisions are recorded in [the dependency lock](config/dependencies-m1.json). The [Linux](docs/qa/m1-linux-protocol.md) and [Windows](docs/qa/m1-windows-protocol.md) protocols document the initial reproducible toolchain and prototype; they describe the initial toolchain setup.

These initial checks do not build the game:

```sh
python3 tools/build/fetch_dependencies.py --json
python3 tools/build/check_environment.py --json
python3 tools/rom/validate.py /path/to/Tetrisphere.zip
```

Original ROM data and generated game code remain private. See [release source and build prerequisites](docs/RELEASE_SOURCE.md) for the source bundle, pinned dependencies, and required private inputs.

See [the 1.3.3 release notes](docs/RELEASE_NOTES_1.3.3.md) for the latest changes.

## Faced challenges

The areas that required the most investigation and repeated validation were:

- **Recompilation and runtime compatibility.** Establishing the code map, indirect call targets, game overlays, OS services, and graphics/audio microcodes took substantial work before the native prototype could run reliably. Generated code had to remain reproducible rather than being patched by hand.
- **Audio timing.** Producing PCM was only the first step. Queue feedback and DMA pacing caused dropped audio blocks and crackling, requiring runtime changes, timing models, and listening tests on real systems.
- **Widescreen HUD and transitions.** The game rebuilds its rendering layers during scoring, heart loss, pause, and results. Early fixes based on projection order missed those paths. Tracing the original UI producers and carrying their identity through buffered draw calls took several iterations, alongside fixes for pause captures and the Puzzle framebuffer's lower rows.
- **Device-correct prompts.** Xbox, PlayStation, Switch, and keyboard prompts had to match actual actions and remaps. Original font textures also used narrower visible character widths than their storage cells, clipping replacement glyphs until the layout accounted for the game's drawing bounds.
- **Packaging and cross-platform validation.** Native Windows builds, Linux runtime libraries, ROM import, paths with spaces, saved settings, and package provenance needed separate checks. Automated rendering tests could not replace hands-on review of image quality, audible sound, fullscreen behavior, or physical controllers.

## AI Disclosure

I use **OpenAI Codex** to assist with research, reverse-engineering analysis, code implementation, debugging, tests, builds, packaging, and documentation. I direct that work, contribute code reviews and ideas for implementation, evaluate the game's behavior through hands-on testing, and decide which changes and releases to accept.

[OmskInfo](https://github.com/OmskInfo) used Claude Code for the [original macOS port](https://github.com/djultra64/Blocksphere/pull/2) and tested it on Intel and Apple Silicon. The [Apple Silicon graphics fix](https://github.com/djultra64/Blocksphere/pull/4) also used Claude Code. [shadowmx](https://github.com/shadowmx) used OpenAI Codex for [Metal checks, SDL test fixes and Apple Silicon validation](https://github.com/djultra64/Blocksphere/pull/3). OpenAI Codex assisted with integration and release tooling.

The original game and the upstream tools remain the work of their respective creators, credited below.

## Credits and attribution

### Mac contributors

- [OmskInfo](https://github.com/OmskInfo) brought RT64 to Metal on Intel and Apple Silicon, identified the display-list timing issue and tested its fix on an M5 Pro.
- [shadowmx](https://github.com/shadowmx) improved Metal toolchain checks and SDL test packaging and documented native testing on an M5 Max.

### Original game

**Tetrisphere** was developed by **H2O Entertainment** and published by **Nintendo**. Its soundtrack was composed and produced by **Neil D. Voss**. Credit also belongs to the complete original design, programming, art, production, testing, localization, and special-thanks teams, as credited in the game. See [the original Nintendo 64 credits](https://www.mobygames.com/game/3761/tetrisphere/credits/n64/) for the complete roster.

All original game material and associated names and trademarks remain with their respective rights holders. This port does not claim authorship of that material.

### Recompilation, runtime, rendering, and analysis

| Project | Attribution and role |
| --- | --- |
| [N64Recomp / RSPRecomp](https://github.com/N64Recomp/N64Recomp) | Wiseguy and contributors; static CPU and RSP recompilation. MIT. |
| [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) | N64Recomp runtime authors and contributors; host services for recompiled games. Includes GPLv3-licensed code. |
| [RT64](https://github.com/rt64/rt64) | RT64 contributors; graphics rendering and inspection. MIT. |
| [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) | Community contributors; pinned controller mappings under the Zlib license. See licenses/controller-db/. |
| [splat](https://github.com/ethteck/splat) | Ethan Roseman and contributors; binary analysis tooling. MIT. |
| [spimdisasm](https://github.com/Decompollaborate/spimdisasm) | Decompollaborate and contributors; MIPS disassembly tooling. MIT. |
| [Microsoft DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) | Microsoft, LLVM/Clang authors, and contributors; shader tooling, including Windows `dxcompiler.dll` and `dxil.dll`. See its [license and component notices](https://github.com/microsoft/DirectXShaderCompiler/blob/main/LICENSE.TXT). |

### Supporting libraries and upstream components

- RetroAchievements support powered by RetroAchievements (retroachievements.org)
- [rcheevos v12.5.0](https://github.com/RetroAchievements/rcheevos/tree/v12.5.0) by RetroAchievements.org and contributors, MIT. The [recompilation policy](https://docs.retroachievements.org/general/recomps-and-decomps) and [client integration guide](https://github.com/RetroAchievements/rcheevos/wiki/rc_client-integration) inform this implementation. Achievement titles, descriptions and rules come from the RetroAchievements community.
- [libcurl](https://curl.se/libcurl/) by Daniel Stenberg and contributors, curl license, and optional [libsecret](https://gitlab.gnome.org/GNOME/libsecret) by GNOME contributors, LGPL, provide network and credential services on Linux.

Credit extends to all authors and contributors of the following components recorded in the dependency/license inventory, including platform-specific, tooling, and sample dependencies. Listing a component here does not mean every platform links or ships it.

- **[sse2neon](https://github.com/DLTcollab/sse2neon)** by the SSE2NEON contributors provides ARM vector compatibility through N64ModernRuntime (MIT).
- **ELFIO** — Serge Lamikhov-Center; **{fmt}** — Victor Zverovich and contributors; **Rabbitizer** — Decompollaborate; **SLJIT** — Zoltan Herczeg; **toml++** — Mark Gillard.
- **miniz** — Rich Geldreich, Tenacious Software, RAD Game Tools, Valve Software, and contributors; **o1heap** — Pavel Kirienko; **xxHash** — Yann Collet and contributors; **Zstandard** — Meta Platforms and contributors.
- **SDL2 / SDL2_net** — Sam Lantinga and contributors; **nlohmann/json** — Niels Lohmann and contributors.
- **ddspp / hlsl++** — Emilio López and contributors; **Im3d** — John Chapman; **Dear ImGui** — Omar Cornut and contributors; **ImPlot** — Evan Pezent and contributors; **GLFW** — Marcus Geelnard, Camilla Löwy, and contributors.
- **Native File Dialog Extended** and its upstream authors/contributors; **plume / re-spirv** — renderbag and contributors; **stb** — Sean Barrett and contributors.
- **Vulkan Headers / SPIR-V Headers / SPIRV-Cross** — Khronos and contributors; **Vulkan Memory Allocator / D3D12 Memory Allocator** — AMD and contributors; **volk** — Arseny Kapoulkine and contributors; **metal-cpp** — Apple.
- **Mupen64Plus**, its API authors, and contributors; **GNU awk**, the Free Software Foundation, and contributors; **NASM** authors; and the authors of the additional build scripts and sample code retained in upstream notices.

The [full-text notice inventory](THIRD_PARTY_NOTICES.md) preserves the collected license texts and copyright notices, including additional named contributors. This source inventory includes research-only dependencies. Binary-specific notices must be matched to exact artifacts before a binary release.

- **Inter** by The Inter Project Authors, licensed under the SIL Open Font License 1.1.
- **SteamGridDB** hosts the optional artwork suggestions. The launcher credits the individual artists in the picker.
- **Microsoft Visual C++ Redistributable** files (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`) — Microsoft; shipped app-local in the Windows package under Microsoft's distributable-code terms.
- [RecompLauncher](https://github.com/elripalda/RecompLauncher) by elripalda and contributors — its developer guide and `recomplauncher.json` format define how Blocksphere is set up and started from the launcher.
- [AppImageKit / appimagetool](https://github.com/AppImage/appimagetool) — the AppImage community; used to build the Linux AppImage.

### Research and reference tools

- [RecompFrontend](https://github.com/N64Recomp/RecompFrontend), including its **RmlUi**, **lunasvg / plutovg**, **FreeType**, and **GamepadMotionHelpers** dependencies — frontend research candidates; this credit does not claim that their code or assets are shipped in the current port.
- [ares](https://github.com/ares-emulator/ares) and its contributors — emulated reference, using v148; [Ghidra](https://github.com/NationalSecurityAgency/ghidra) and its contributors — reverse-engineering tooling.
- [Chris Gilmore's n64tetristools](https://github.com/chris-gilmore/n64tetristools) and [dcm2xm](https://github.com/chris-gilmore/dcm2xm) — format and music research references. The initial audit did not establish permission to reuse their code or resources.
- [M. Stoler's 1997 guide](https://gamefaqs.gamespot.com/n64/198946-tetrisphere/faqs/3332) and [the transcribed Australian manual](https://www.world-of-nintendo.com/manuals/nintendo_64/tetrisphere.shtml) — mode and progression references, checked against the supported US revision.
- **QEMU / qemu-irix** authors and contributors — exploratory toolchain research; and the **Python, CMake, Ninja, GCC, LLVM/Clang, MSVC, Git, and Flatpak** communities and vendors — development and build tooling.

Thanks to the broader N64 recompilation, emulation, and preservation communities, and to everyone whose research and tooling made this project possible.

## Licensing and distribution

Each upstream component retains its own license and copyright notices. A credit in this README does not replace the full license text or any corresponding-source obligations. Newly authored Blocksphere code is licensed under **GPL-3.0-or-later**; see [LICENSE](LICENSE). Upstream code remains subject to its existing licenses. The code license does not cover original game material or branding images. The original game material is outside any license granted for the port's original work.

Release packages include the applicable upstream notices and the port license. Source and pinned dependency materials accompany the release. The Windows package includes the DXC compiler and DXIL signing libraries with their release-specific license terms.

## Reporting issues

Include the package version or build identifier, operating system, GPU and driver, game mode, input device/family, relevant settings, and steps to reproduce. Describe the expected and observed behavior. Remove usernames, private paths, and credentials from diagnostic output, and do not attach ROMs, extracted assets, saves, or captured game media.
