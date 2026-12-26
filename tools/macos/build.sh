#!/bin/bash
# Run from the repository root, in a native terminal on the target Mac.
set -euo pipefail
arch=$(uname -m)
if [[ $(uname -s) != Darwin || ( "$arch" != arm64 && "$arch" != x86_64 ) ]]; then
    echo "Use an Intel or Apple Silicon Mac." >&2
    exit 1
fi
if [[ $(sysctl -in sysctl.proc_translated 2>/dev/null || true) == 1 ]]; then
    echo "Open a native terminal without Rosetta." >&2
    exit 1
fi
rom="$PWD/.local/m0/tetrisphere-us.z64"
framework="$PWD/.local/macos/SDL2.framework"
tools="$PWD/.local/m1/toolchain/n64recomp-build"
build="$PWD/.local/m1/build-macos"
generated="$PWD/.local/m1/macos-generated"
manifest="$PWD/.local/m1/macos-generated-manifest.json"

python3 -c 'import tomllib'
python3 -c 'from pathlib import Path; from tools.recomp.generate import validate_supported_rom; import sys; validate_supported_rom(Path(sys.argv[1]))' "$rom"
[[ -f "$framework/Versions/A/SDL2" ]] || { echo "Missing $framework" >&2; exit 1; }
xcrun -sdk macosx -find metal
python3 tools/build/fetch_dependencies.py --name N64Recomp --name N64ModernRuntime --name rt64

cmake -S .local/deps/N64Recomp -B "$tools" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PROJECT_RSPRecomp_INCLUDE="$PWD/tools/macos/N64Recomp.cmake"
cmake --build "$tools" --target N64RecompCLI RSPRecomp
python3 -m tools.recomp.generate create-receipt

if [[ ! -e "$manifest" && ! -e "$generated" ]]; then
    python3 -m tools.recomp.generate generate --rom "$rom" --output "$generated" \
        --manifest "$manifest" --recompiler "$tools/N64Recomp"
elif [[ ! -f "$manifest" || ! -f "$generated/functions/funcs.h" ]]; then
    echo "Incomplete generation. Move both macos-generated and its manifest aside and retry." >&2
    exit 1
fi

cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
    -DPython3_EXECUTABLE="$(command -v python3)" -DSDL2_DIR="$framework/Resources/CMake" \
    -DTETRISPHERE_ROM="$rom" -DTETRISPHERE_GENERATED_DIR="$generated/functions" \
    -DTETRISPHERE_GENERATION_MANIFEST="$manifest" \
    -DBLOCKSPHERE_MACOS_RSPRECOMP="$tools/RSPRecomp"
cmake --build "$build" --target tetrisphere-m1 tetrisphere-config
