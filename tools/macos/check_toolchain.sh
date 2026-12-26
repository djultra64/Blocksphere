#!/bin/bash
# Run before ROM selection or downloads, and for direct build.sh invocations.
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
for tool in xcrun git cmake ninja python3; do
    command -v "$tool" >/dev/null || { echo "Missing $tool. See docs/BUILD_MACOS.md." >&2; exit 1; }
done
python3 -c 'import tomllib' 2>/dev/null || {
    echo "Put Python 3.11 or later first on PATH. See docs/BUILD_MACOS.md." >&2
    exit 1
}
# Xcode can find a stub even when the optional compiler is missing. Retry
# after a fresh lookup, then verify the exact invocation RT64 will use.
if ! xcrun -sdk macosx metal --version >/dev/null 2>&1; then
    xcrun --no-cache -sdk macosx metal --version >/dev/null 2>&1 || true
    xcrun -sdk macosx metal --version >/dev/null || {
        echo "Select full Xcode and install the Metal toolchain. See docs/BUILD_MACOS.md." >&2
        exit 1
    }
fi
