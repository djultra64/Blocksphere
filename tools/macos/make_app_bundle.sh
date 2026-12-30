#!/bin/bash
# Personal builds may import the player ROM. Distribution builds never access it.
# Usage: bash tools/macos/make_app_bundle.sh [--output DIR] [--build DIR] [--rom PATH]
set -euo pipefail
umask 077
distribution=false
ROM=".local/m0/tetrisphere-us.z64"
BUILD=".local/m1/build-macos"
OUTPUT=".local"
while [ "$#" -gt 0 ]; do
    case "$1" in
        --distribution) distribution=true; shift ;;
        --rom) ROM="${2:?Missing ROM path}"; shift 2 ;;
        --build) BUILD="${2:?Missing build directory}"; shift 2 ;;
        --output) OUTPUT="${2:?Missing output directory}"; shift 2 ;;
        *) echo "Unknown option: $1. Use --output DIR for a custom destination." >&2; exit 2 ;;
    esac
done

GAME="$BUILD/tetrisphere-m1"
DATA="$HOME/Library/Application Support/Blocksphere"
DEST="$OUTPUT/Blocksphere.app"
ICON_SOURCE="assets/branding/tetrisphere-official-icon.png"
if [ -e "$DEST" ] || [ -L "$DEST" ]; then
    echo "Refusing to replace $DEST. Choose a fresh --output directory." >&2
    exit 1
fi
[ -x "$GAME" ] || { echo "Build the game first." >&2; exit 1; }
[ -f "$BUILD/lib/SDL2.framework/Versions/A/SDL2" ] || { echo "Missing SDL2.framework" >&2; exit 1; }
VERSION=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$BUILD/CMakeCache.txt")
[[ "$VERSION" =~ ^[0-9]+[.][0-9]+[.][0-9]+$ ]] || { echo "Invalid build version" >&2; exit 1; }

mkdir -p "$OUTPUT"
STAGE=$(mktemp -d "$OUTPUT/.blocksphere.XXXXXXXX")
trap 'rm -rf -- "$STAGE"' EXIT
APP="$STAGE/Blocksphere.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$GAME" "$APP/Contents/MacOS/tetrisphere-m1"
mkdir -p "$APP/Contents/MacOS/lib"
ditto "$BUILD/lib/SDL2.framework" "$APP/Contents/MacOS/lib/SDL2.framework"
# Inside an app, SDL reports Contents/Resources as the game's base folder.
cp "$BUILD/gamecontrollerdb.txt" "$APP/Contents/Resources/gamecontrollerdb.txt"

# The app's main executable is a small native launcher, built for the same
# architecture(s) as the game: arm64 on Apple Silicon, x86_64 on Intel.
ARCH_FLAGS=()
for arch in $(lipo -archs "$GAME"); do
    ARCH_FLAGS+=(-arch "$arch")
done
echo "Game architecture: $(lipo -archs "$GAME")"
clang -O2 -Wall -mmacosx-version-min=11.0 "${ARCH_FLAGS[@]}" \
    tools/macos/app_launcher.c -o "$APP/Contents/MacOS/Blocksphere"

cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Blocksphere</string>
    <key>CFBundleDisplayName</key><string>Blocksphere</string>
    <key>CFBundleIdentifier</key><string>local.blocksphere.game</string>
    <key>CFBundleExecutable</key><string>Blocksphere</string>
    <key>CFBundleIconFile</key><string>Blocksphere</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>CFBundleVersion</key><string>$VERSION</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

if [ -f "$ICON_SOURCE" ]; then
    ICONSET="$STAGE/Blocksphere.iconset"
    mkdir -p "$ICONSET"
    for size in 16 32 128 256 512; do
        sips -z $size $size "$ICON_SOURCE" --out "$ICONSET/icon_${size}x${size}.png" >/dev/null
        double=$((size * 2))
        sips -z $double $double "$ICON_SOURCE" --out "$ICONSET/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/Blocksphere.icns"
fi

if $distribution; then
    notices="$APP/Contents/Resources/licenses"
    mkdir -p "$notices/controller-db"
    cp LICENSE THIRD_PARTY_NOTICES.md licenses/JSON-3.12.0-LICENSE.MIT \
        licenses/rcheevos-12.5.0-LICENSE.txt "$notices/"
    cp licenses/controller-db/{LICENSE,provenance.json} "$notices/controller-db/"
    # SDL 2.30.11 and 2.30.12 have byte-identical upstream license texts.
    cp licenses/SDL2-2.30.12-LICENSE.txt "$notices/SDL2-2.30.11-LICENSE.txt"
    cp recomplauncher.json "$APP/Contents/Resources/"
fi
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"

# Publish only a finished bundle. Do not follow or overwrite a destination
# that appeared during compilation.
python3 - "$APP" "$DEST" <<'PY'
import os
import sys

source, destination = sys.argv[1:]
if os.path.lexists(destination):
    raise SystemExit("Destination already exists")
os.rename(source, destination)
PY

if $distribution; then
    echo "Created distribution bundle at $DEST"
    exit 0
fi
mkdir -p "$DATA"
if [ ! -e "$DATA/tetrisphere-us.z64" ] && [ ! -L "$DATA/tetrisphere-us.z64" ]; then
    cp -n "$ROM" "$DATA/tetrisphere-us.z64"
fi
echo "Created $DEST"
echo "Data folder: $DATA"
