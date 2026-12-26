"""Generate private audio RSP code from a validated big-endian US rev0 dump."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import tomllib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.rom.validate import validate_bytes  # noqa: E402

# initial_image ROM start + (live task ucode pointer - initial_image RAM start)
AUDIO_OFFSET = 0xB9B80


def extract(rom, spec):
    size = spec["text_size"]
    block = rom[AUDIO_OFFSET:AUDIO_OFFSET + size]
    if len(block) != size or hashlib.sha256(block).hexdigest() != spec["ucode_sha256"]:
        raise ValueError("audio microcode hash mismatch")
    return block


def generate(rom_path, recompiler, output, verify):
    rom = rom_path.read_bytes()
    manifest = json.loads((ROOT / "config/roms/tetrisphere-us-rev0.json").read_bytes())
    verdict = validate_bytes(rom, manifest)
    if not verdict["recognized"] or verdict["format"] != "z64":
        raise ValueError("expected a big-endian NTPE rev0 .z64 ROM")
    config = ROOT / "config/recomp"
    spec = json.loads((config / "microcodes.json").read_bytes())["audio"]["rsp_recomp"]
    block = extract(rom, spec)
    template = (config / "audio-rsp.toml").read_text(encoding="utf-8")
    values = tomllib.loads(template)
    if values["text_offset"] != 0 or values["text_size"] != len(block):
        raise ValueError("unexpected RSP text range")
    with tempfile.TemporaryDirectory(dir=output.parent) as folder:
        work = Path(folder)
        (work / "audio.bin").write_bytes(block)
        for key, name in (("rom_file_path", "audio.bin"), ("output_file_path", "audio.c")):
            template = template.replace(json.dumps(values[key]), json.dumps(name))
            if tomllib.loads(template)[key] != name:
                raise ValueError(f"unexpected {key} in audio-rsp.toml")
        recipe = work / "audio.toml"
        recipe.write_text(template, encoding="utf-8")
        subprocess.run([recompiler, recipe.resolve()], check=True, cwd=work)
        generated = work / "audio.c"
        if not generated.stat().st_size:
            raise ValueError("empty RSP output")
        if output.exists() and output.read_bytes() == generated.read_bytes():
            return
        if verify:
            raise ValueError("audio RSP output changed since configuration")
        generated.replace(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("recompiler", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    generate(args.rom, args.recompiler.resolve(), args.output.resolve(), args.verify)
