#!/bin/bash
# Build a personal application with the player's own verified game dump.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
if [[ $(uname -s) != Darwin ]]; then
    echo "Run this script on a Mac." >&2
    exit 1
fi
echo "Experimental macOS support needs more testing on real Intel and Apple Silicon Macs."
echo "Your ROM and locally generated game code stay on this Mac."
if [[ -e Blocksphere.app || -L Blocksphere.app ]]; then
    echo "Move the existing Blocksphere.app before creating another copy." >&2
    exit 1
fi
for tool in xcrun git cmake ninja python3; do
    command -v "$tool" >/dev/null || { echo "Missing $tool. See docs/BUILD_MACOS.md." >&2; exit 1; }
done
xcrun -sdk macosx -find metal >/dev/null
python3 -c 'import tomllib' || { echo "Python 3.11 or later is required." >&2; exit 1; }
rom=.local/m0/tetrisphere-us.z64
mkdir -p .local/m0 .local/macos
if [[ ! -f "$rom" ]]; then
    input=$(osascript -e 'POSIX path of (choose file with prompt "Select your uncompressed Tetrisphere US revision 0 ROM (.z64)")')
    python3 -c 'from pathlib import Path; from tools.recomp.generate import validate_supported_rom; import sys; validate_supported_rom(Path(sys.argv[1]))' "$input"
    cp -n "$input" "$rom"
fi
if [[ ! -f .local/macos/SDL2.framework/Versions/A/SDL2 ]]; then
    dmg=.local/macos/SDL2-2.30.11.dmg
    curl --fail --location --proto '=https' --proto-redir '=https' --output "$dmg" \
        https://github.com/libsdl-org/SDL/releases/download/release-2.30.11/SDL2-2.30.11.dmg
    echo "7b9daa7b8440e5a15f1a596df5a1ba326e3f6bf805a0307ce68ba2876192235f  $dmg" | shasum -a 256 -c -
    mount=$(mktemp -d "$PWD/.local/macos/SDL2.XXXXXXXX")
    hdiutil attach -readonly -nobrowse -mountpoint "$mount" "$dmg"
    trap 'hdiutil detach "$mount"' EXIT
    ditto "$mount/SDL2.framework" .local/macos/SDL2.framework
    hdiutil detach "$mount"
    trap - EXIT
fi
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
bash tools/macos/build.sh
bash tools/macos/make_app_bundle.sh --output "$PWD"
open -R "$PWD/Blocksphere.app"
