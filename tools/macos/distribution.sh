#!/bin/bash
# Distribution build. This path never reads a ROM or a private diagnostic capture.
set -euo pipefail
umask 077
arch=$(uname -m)
[[ $(uname -s) == Darwin && "$arch" == "$1" ]]
inputs="$RUNNER_TEMP/blocksphere-private"
build="$RUNNER_TEMP/blocksphere-build"
dest="$RUNNER_TEMP/product"
export CMAKE_BUILD_PARALLEL_LEVEL=3
export CMAKE_POLICY_VERSION_MINIMUM=3.5
python3 tools/build/fetch_dependencies.py --name N64ModernRuntime --name rt64
# Exercise the patches against the locked checkouts, not just synthetic fixtures.
python3 -m unittest discover -s tests -p test_macos_port.py -v
mkdir -p .local/macos "$dest"
dmg="$RUNNER_TEMP/SDL2.dmg"
curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o "$dmg" \
    https://github.com/libsdl-org/SDL/releases/download/release-2.30.11/SDL2-2.30.11.dmg
echo "7b9daa7b8440e5a15f1a596df5a1ba326e3f6bf805a0307ce68ba2876192235f  $dmg" | shasum -a 256 -c -
mount=$(mktemp -d "$RUNNER_TEMP/SDL.XXXXXXXX")
hdiutil attach -readonly -nobrowse -mountpoint "$mount" "$dmg"
trap 'hdiutil detach "$mount"' EXIT
ditto "$mount/SDL2.framework" .local/macos/SDL2.framework
hdiutil detach "$mount"
trap - EXIT
python3 tools/macos/ci_inputs.py unpack "$RUNNER_TEMP/input.b64" "$inputs"
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
    -DPython3_EXECUTABLE="$(command -v python3)" -DSDL2_DIR="$PWD/.local/macos/SDL2.framework/Resources/CMake" \
    -DTETRISPHERE_GENERATED_DIR="$inputs/functions" \
    -DTETRISPHERE_GENERATION_MANIFEST="$inputs/generation.json" \
    -DBLOCKSPHERE_MACOS_AUDIO_SOURCE="$inputs/audio.c"
bash tools/macos/prepare_dxc.sh "$build"
# Never print private compiler input, even if the compiler emits a source excerpt.
log="$RUNNER_TEMP/compile.log"
if ! cmake --build "$build" >"$log" 2>&1; then
    python3 - "$log" <<'PY'
import sys
from pathlib import Path
for line in Path(sys.argv[1]).read_text(errors="replace").splitlines():
    if "blocksphere-private" in line or "verified-audio.c" in line:
        continue
    if any(word in line for word in ("FAILED:", "error:", "Error:", "ld:", "dyld[", "Library not loaded:", "Reason: tried:", "Undefined symbols", "referenced from:", "ninja:")):
        print(line[:400])
PY
    exit 1
fi
ctest --test-dir "$build" --output-on-failure --no-tests=error --timeout 180
bash tools/macos/make_app_bundle.sh --distribution --build "$build" --output "$dest"
app="$dest/Blocksphere.app"
game="$app/Contents/MacOS/tetrisphere-m1"
lipo "$game" -verify_arch "$arch"
otool -L "$game"
"$game" --help
cp docs/beta/macos/README.md "$dest/README.md"
cp recomplauncher.json "$dest/"
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
mkdir -p dist
archive="$PWD/dist/Blocksphere-v$version-macOS-$arch.zip"
(cd "$dest" && /usr/bin/zip -qry "$archive" Blocksphere.app README.md recomplauncher.json)
testdir=$(mktemp -d "$RUNNER_TEMP/check.XXXXXXXX")
ditto -x -k "$archive" "$testdir"
codesign --verify --deep --strict "$testdir/Blocksphere.app"
contents="$testdir/Blocksphere.app/Contents"
launcher="$contents/MacOS/Blocksphere"
lipo "$launcher" -verify_arch "$arch"
lipo "$contents/MacOS/tetrisphere-m1" -verify_arch "$arch"
test "$(plutil -extract CFBundleShortVersionString raw "$contents/Info.plist")" = "$version"
test "$(plutil -extract CFBundleVersion raw "$contents/Info.plist")" = "$version"
cmp assets/controllers/gamecontrollerdb.txt "$contents/Resources/gamecontrollerdb.txt"
cmp recomplauncher.json "$contents/Resources/recomplauncher.json"
if LC_ALL=C grep -aFq "$inputs/" "$contents/MacOS/tetrisphere-m1"; then
    echo "The game binary contains a private build path." >&2
    exit 1
fi
"$launcher" --help
python3 tests/recomplauncher_setup_test.py "$launcher" "$testdir"
status=0
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$testdir/empty profile" "$launcher" --prepare || status=$?
test "$status" = 66
cmp recomplauncher.json "$testdir/recomplauncher.json"
shasum -a 256 "$archive"
