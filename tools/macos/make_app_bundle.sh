#!/bin/bash
# Builds a personal Tetrisphere.app from a finished macOS build.
#
# The app runs without a Terminal window. Saves, settings, input.ini and the
# ROM live in ~/Library/Application Support/Blocksphere (outside the app, so
# rebuilding or replacing the app keeps them), and the game's output goes to
# ~/Library/Logs/Blocksphere/tetrisphere.log.
#
# The app contains game code recompiled from your ROM: keep it for yourself
# and do not share or publish it.
#
# Usage (from the repository root):
#   tools/macos/make_app_bundle.sh [--rom PATH] [--build DIR] [--output DIR] [--install]
#     --rom PATH    ROM to copy into the data folder (default .local/m0/tetrisphere-us.z64)
#     --build DIR   build folder (default .local/m1/build-macos)
#     --output DIR  where to create Tetrisphere.app (default .local)
#     --install     also copy the app to /Applications
set -euo pipefail

ROM=".local/m0/tetrisphere-us.z64"
BUILD=".local/m1/build-macos"
OUTPUT=".local"
INSTALL=0
while [ $# -gt 0 ]; do
    case "$1" in
        --rom) ROM="$2"; shift 2 ;;
        --build) BUILD="$2"; shift 2 ;;
        --output) OUTPUT="$2"; shift 2 ;;
        --install) INSTALL=1; shift ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

GAME="$BUILD/tetrisphere-m1"
DATA="$HOME/Library/Application Support/Blocksphere"
APP="$OUTPUT/Tetrisphere.app"
ICON_SOURCE="assets/branding/tetrisphere-official-icon.png"

[ -x "$GAME" ] || { echo "No game executable at $GAME; build the game first." >&2; exit 1; }
[ -d "$BUILD/lib/SDL2.framework" ] || { echo "No SDL2.framework in $BUILD/lib." >&2; exit 1; }

echo "Creating $APP"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$GAME" "$APP/Contents/MacOS/tetrisphere-m1"
mkdir -p "$APP/Contents/MacOS/lib"
ditto "$BUILD/lib/SDL2.framework" "$APP/Contents/MacOS/lib/SDL2.framework"
# Inside an app, SDL reports Contents/Resources as the game's base folder.
cp "$BUILD/gamecontrollerdb.txt" "$APP/Contents/Resources/gamecontrollerdb.txt"

cat > "$APP/Contents/MacOS/Tetrisphere" <<'LAUNCHER'
#!/bin/bash
DATA="$HOME/Library/Application Support/Blocksphere"
LOGS="$HOME/Library/Logs/Blocksphere"
mkdir -p "$DATA" "$LOGS"
ROM="$DATA/tetrisphere-us.z64"
if [ ! -f "$ROM" ]; then
    /usr/bin/osascript -e 'display alert "Tetrisphere" message "The ROM was not found. Place your Tetrisphere (USA) ROM at ~/Library/Application Support/Blocksphere/tetrisphere-us.z64 and open the app again." as critical' >/dev/null
    exit 1
fi
export TETRISPHERE_DATA_DIR="$DATA"
HERE="$(cd "$(dirname "$0")" && pwd)"
exec "$HERE/tetrisphere-m1" "$ROM" >"$LOGS/tetrisphere.log" 2>&1
LAUNCHER
chmod +x "$APP/Contents/MacOS/Tetrisphere"

cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Tetrisphere</string>
    <key>CFBundleDisplayName</key><string>Tetrisphere</string>
    <key>CFBundleIdentifier</key><string>local.blocksphere.tetrisphere</string>
    <key>CFBundleExecutable</key><string>Tetrisphere</string>
    <key>CFBundleIconFile</key><string>Tetrisphere</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>1.2.1</string>
    <key>CFBundleVersion</key><string>1</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

if [ -f "$ICON_SOURCE" ]; then
    ICONSET="$(mktemp -d)/Tetrisphere.iconset"
    mkdir -p "$ICONSET"
    for size in 16 32 128 256 512; do
        sips -z $size $size "$ICON_SOURCE" --out "$ICONSET/icon_${size}x${size}.png" >/dev/null
        double=$((size * 2))
        sips -z $double $double "$ICON_SOURCE" --out "$ICONSET/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/Tetrisphere.icns"
    rm -rf "$(dirname "$ICONSET")"
fi

# Sign locally (ad hoc) so macOS treats the bundle as one consistent app.
codesign --force --deep --sign - "$APP" >/dev/null 2>&1 || echo "Note: ad hoc signing failed; the app should still run."

mkdir -p "$DATA"
if [ ! -f "$DATA/tetrisphere-us.z64" ]; then
    if [ -f "$ROM" ]; then
        cp "$ROM" "$DATA/tetrisphere-us.z64"
        echo "Copied the ROM to $DATA"
    else
        echo "No ROM at $ROM; copy it to $DATA/tetrisphere-us.z64 before starting the app." >&2
    fi
fi
# Carry over saves, settings and input.ini from the build folder once,
# without replacing anything already in the data folder.
if [ -d "$BUILD/data" ]; then
    (cd "$BUILD/data" && find . -type f ! -path './diagnostics/*' -print0) |
    while IFS= read -r -d '' file; do
        if [ ! -e "$DATA/$file" ]; then
            mkdir -p "$DATA/$(dirname "$file")"
            cp -p "$BUILD/data/$file" "$DATA/$file"
            echo "Copied $file to the data folder"
        fi
    done
fi

if [ "$INSTALL" = 1 ]; then
    rm -rf "/Applications/Tetrisphere.app"
    ditto "$APP" "/Applications/Tetrisphere.app"
    echo "Installed /Applications/Tetrisphere.app"
fi
echo "Done. Data folder: $DATA"
