"""RecompLauncher setup step and launcher start, run against the real game binary.

Usage: recomplauncher_setup_test.py GAME_BINARY SCRATCH_DIR [ROM]
Nothing here opens a window: --prepare exits before SDL starts, and a launcher
start without an imported ROM must exit before the file picker.
"""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

binary = Path(sys.argv[1]).resolve()
rom = Path(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3] else None
SUPPORTED_SHA256 = "f7cbc93ac273488bfb89955ab6ae9b60c730907872107a67a56b945e8579ef87"


def run(env, *args):
    return subprocess.run([str(binary), *args], env=env, capture_output=True,
                          text=True, encoding="utf-8", timeout=120)


with tempfile.TemporaryDirectory(dir=sys.argv[2]) as tmp:
    root = Path(tmp)
    # Non-ASCII on purpose: Windows must pass it to the game as UTF-8.
    data = root / "game folder José ñ" / "recompdata"
    data.mkdir(parents=True)
    env = dict(os.environ, RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=str(data),
               RECOMPLAUNCHER_MODE="bigpicture", RECOMPLAUNCHER_PAD="xbox")
    env.pop("TETRISPHERE_DATA_DIR", None)
    cached = data / "tetrisphere-us-rev0" / "rom.z64"

    p = run(env, "--prepare")
    assert p.returncode == 66, (p.returncode, p.stdout, p.stderr)
    assert p.stdout.startswith("progress 0 "), p.stdout
    assert "set the game up again" in p.stdout.splitlines()[-1], p.stdout

    bogus = root / "not a ROM — Pokémon.z64"
    bogus.write_bytes(b"\0" * 1024)
    p = run(env, "--prepare", f"--game={bogus}")
    assert p.returncode == 65, (p.returncode, p.stdout)
    assert p.stdout.splitlines()[-1].startswith("wrong-input game "), p.stdout
    assert not cached.exists(), "a rejected ROM was imported"

    ambiguous = root / "two roms.zip"
    with zipfile.ZipFile(ambiguous, "w") as archive:
        archive.writestr("a.z64", b"x")
        archive.writestr("b.z64", b"y")
    p = run(env, "--prepare", f"--game={ambiguous}")
    assert p.returncode == 65 and "wrong-input game " in p.stdout, p.stdout

    # A Big Picture start without an imported ROM exits instead of opening a
    # picker. (Desktop starts keep the picker for Skip Easy Setup.)
    p = run(env)
    assert p.returncode == 66, (p.returncode, p.stderr)
    assert "rom_not_imported" in p.stderr, p.stderr

    if rom is not None and rom.is_file():
        # The player's copy also lives under a non-ASCII path.
        own_copy = root / "Mis juegos ñ" / "Tetrisphere (USA).z64"
        own_copy.parent.mkdir()
        own_copy.write_bytes(rom.read_bytes())
        rom = own_copy
        p = run(env, "--prepare", f"--game={rom}")
        assert p.returncode == 0, (p.returncode, p.stdout)
        assert p.stdout.splitlines()[-1] == "progress 1 ROM imported", p.stdout
        assert hashlib.sha256(cached.read_bytes()).hexdigest() == SUPPORTED_SHA256
        # keeps_copy rebuild: the copy is gone, the import is reused.
        p = run(env, "--prepare")
        assert p.returncode == 0 and p.stdout.splitlines()[-1] == "progress 1 Already built", p.stdout
        p = run(env, "--prepare", f"--game={rom}")
        assert p.returncode == 0 and "Already built" in p.stdout, p.stdout
        # A later wrong pick never damages the good import.
        p = run(env, "--prepare", f"--game={bogus}")
        assert p.returncode == 65
        assert hashlib.sha256(cached.read_bytes()).hexdigest() == SUPPORTED_SHA256
        print("recomplauncher setup (with ROM): PASS")
    else:
        print("recomplauncher setup (no ROM supplied; import path skipped): PASS")
