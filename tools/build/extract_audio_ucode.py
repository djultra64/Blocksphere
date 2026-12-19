#!/usr/bin/env python3
"""Extract the Tetrisphere audio RSP microcode from a local ROM.

The original build captured this microcode from a running emulator. The
microcode text is part of the boot image that IPL3 copies from ROM to RAM, so
it can be read straight from the ROM instead. The bytes are accepted only when
their SHA-256 matches the hash recorded in config/recomp/microcodes.json, so a
wrong offset or a modified ROM fails closed. Nothing is copied into Git: the
default output lives under the ignored .local/ directory, where
config/recomp/audio-rsp.toml expects it.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from tools.rom.validate import FORMATS, validate_bytes  # noqa: E402

ROM_MANIFEST = ROOT / "config/roms/tetrisphere-us-rev0.json"
MICROCODES = ROOT / "config/recomp/microcodes.json"
SECTIONS = ROOT / "config/recomp/sections.json"
DEFAULT_OUTPUT = ROOT / ".local/m1/microcode/final-private/audio-ucode.bin"
# OSTask.ucode recorded for the live audio task (docs/research/m1-microcodes.md).
AUDIO_UCODE_RAM = 0x800DE7D0


def normalize(data: bytes) -> bytes:
    fmt = FORMATS.get(bytes(data[:4]))
    if fmt is None:
        raise SystemExit("error: the file is not an N64 ROM (unknown header)")
    _, width = fmt
    if width == 1:
        return bytes(data)
    out = bytearray(len(data))
    for offset in range(width):
        out[offset::width] = data[width - offset - 1::width]
    return bytes(out)


def word_swap(block: bytes) -> bytes:
    out = bytearray(len(block))
    for offset in range(4):
        out[offset::4] = block[3 - offset::4]
    return bytes(out)


def initial_image() -> tuple[int, int, int]:
    sections = json.loads(SECTIONS.read_text())["sections"]
    for section in sections:
        if section["name"] == "initial_image":
            return section["rom_start"], section["ram_start"], section["size"]
    raise SystemExit("error: sections.json has no initial_image section")


def find_ucode(rom: bytes, size: int, expected: str) -> tuple[bytes, int, str]:
    rom_start, ram_start, image_size = initial_image()
    candidates = []
    if ram_start <= AUDIO_UCODE_RAM < ram_start + image_size:
        candidates.append(rom_start + (AUDIO_UCODE_RAM - ram_start))
    # Fall back to scanning the boot image if the recorded address is off.
    candidates.extend(range(rom_start, rom_start + image_size - size + 1, 4))
    seen = set()
    for offset in candidates:
        if offset in seen:
            continue
        seen.add(offset)
        block = rom[offset:offset + size]
        if len(block) != size:
            continue
        if hashlib.sha256(block).hexdigest() == expected:
            return block, offset, "big-endian"
        swapped = word_swap(block)
        if hashlib.sha256(swapped).hexdigest() == expected:
            return swapped, offset, "word-swapped"
    raise SystemExit(
        "error: no block in the ROM's boot image matches the recorded audio "
        "microcode hash; the build cannot continue from this ROM alone")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom", type=Path, help="Tetrisphere US rev0 ROM (.z64/.v64/.n64)")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()

    raw = args.rom.read_bytes()
    manifest = json.loads(ROM_MANIFEST.read_text())
    verdict = validate_bytes(raw, manifest)
    if not verdict.get("recognized"):
        raise SystemExit(f"error: unsupported ROM ({verdict.get('reason')})")
    rom = normalize(raw)

    recomp = json.loads(MICROCODES.read_text())["audio"]["rsp_recomp"]
    size = int(recomp["text_size"])
    expected = recomp["ucode_sha256"]
    block, offset, layout = find_ucode(rom, size, expected)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(block)
    print(json.dumps({"event": "audio_ucode_extracted", "rom_offset": f"0x{offset:x}",
                      "size": size, "layout": layout, "sha256": expected,
                      "output": str(args.output)}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
