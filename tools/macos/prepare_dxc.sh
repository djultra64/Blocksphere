#!/bin/bash
# Use the same verified shader compiler for local and distribution builds.
set -euo pipefail
build=${1:?Missing Ninja build directory}
arch=$(uname -m)
# The legacy x64 DXC depends on a private zlib install name. RT64's pinned
# universal DXC in the arm64 directory uses system zlib on both architectures.
# Change only generated Ninja rules, leaving the verified dependency intact.
dxc="$PWD/.local/deps/rt64/src/contrib/dxc"
if [[ "$arch" == x86_64 ]]; then
    sed -i '' -e 's|/dxc/bin/x64/dxc-macos|/dxc/bin/arm64/dxc-macos|g' \
        -e 's|/dxc/lib/x64:|/dxc/lib/arm64:|g' "$build/build.ninja"
    grep -Fq '/dxc/bin/arm64/dxc-macos' "$build/build.ninja"
    grep -Fq '/dxc/lib/arm64:' "$build/build.ninja"
fi
lipo "$dxc/bin/arm64/dxc-macos" -verify_arch "$arch"
DYLD_LIBRARY_PATH="$dxc/lib/arm64" "$dxc/bin/arm64/dxc-macos" --version
