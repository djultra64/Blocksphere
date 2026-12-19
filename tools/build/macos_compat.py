#!/usr/bin/env python3
"""Temporarily adapt the pinned N64Recomp checkout to Xcode 13's libc++.

Xcode 13 (the newest Xcode on macOS 11 Big Sur) ships a libc++ without two
C++20 features that the pinned N64Recomp uses:

* the std::string_view(first, last) iterator-pair constructor, and
* toml++'s std::u8string_view overload of parse_file, which toml++ enables
  only when the standard library advertises char8_t support.

The replacements are behaviour-preserving: (pointer, pointer) becomes
(pointer, length), and path.u8string() becomes path.string(), which is the
same UTF-8 text on macOS.

The build provenance checks require a clean, exactly pinned checkout, so the
changes are applied only for compiling and reverted afterwards:

    python3 tools/build/macos_compat.py apply
    cmake --build .local/m1/toolchain/n64recomp-build --target N64Recomp RSPRecomp
    python3 tools/build/macos_compat.py revert

Reverting restores each file's original bytes and modification time, so Ninja
does not rebuild the already compiled objects from the unpatched sources.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_CHECKOUT = ROOT / ".local/deps/N64Recomp"
STATE_NAME = ".macos-compat-backup.json"

# Matches: std::string_view NAME{ BASE + START, BASE + START + SIZE }
STRING_VIEW_RANGE = re.compile(
    r"std::string_view (\w+)\{ (\w+) \+ (\w+), \2 \+ \3 \+ (\w+) \}")
U8_PARSE_FILE = re.compile(r"toml::parse_file\((\w+)\.u8string\(\)\)")

PATCHES = {
    "src/mod_symbols.cpp": [(STRING_VIEW_RANGE, r"std::string_view \1{ \2 + \3, \4 }")],
    "src/config.cpp": [(U8_PARSE_FILE, r"toml::parse_file(\1.string())")],
    "RSPRecomp/src/rsp_recomp.cpp": [(U8_PARSE_FILE, r"toml::parse_file(\1.string())")],
}


def state_path(checkout: Path) -> Path:
    return checkout / ".git" / STATE_NAME


def apply(checkout: Path) -> int:
    state_file = state_path(checkout)
    if state_file.exists():
        print("macOS compatibility changes are already applied; run 'revert' first")
        return 1
    backup = {}
    patched = {}
    for relative, rules in PATCHES.items():
        path = checkout / relative
        original = path.read_text(encoding="utf-8")
        text = original
        total = 0
        for pattern, replacement in rules:
            text, count = pattern.subn(replacement, text)
            total += count
        if total == 0:
            print(f"error: no expected pattern found in {relative}; is the checkout the pinned revision?")
            return 1
        stat = path.stat()
        backup[relative] = {"text": original, "atime_ns": stat.st_atime_ns,
                            "mtime_ns": stat.st_mtime_ns}
        patched[relative] = (text, total)
    state_file.write_text(json.dumps(backup), encoding="utf-8")
    for relative, (text, total) in patched.items():
        (checkout / relative).write_text(text, encoding="utf-8")
        print(f"patched {relative} ({total} change(s))")
    return 0


def revert(checkout: Path) -> int:
    state_file = state_path(checkout)
    if not state_file.exists():
        print("nothing to revert")
        return 0
    backup = json.loads(state_file.read_text(encoding="utf-8"))
    for relative, saved in backup.items():
        path = checkout / relative
        path.write_text(saved["text"], encoding="utf-8")
        os.utime(path, ns=(saved["atime_ns"], saved["mtime_ns"]))
        print(f"restored {relative}")
    state_file.unlink()
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("action", choices=("apply", "revert"))
    parser.add_argument("--checkout", type=Path, default=DEFAULT_CHECKOUT)
    args = parser.parse_args()
    return apply(args.checkout) if args.action == "apply" else revert(args.checkout)


if __name__ == "__main__":
    sys.exit(main())
