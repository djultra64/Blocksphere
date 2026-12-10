#!/usr/bin/env python3
"""Pack an audited Linux release tarball into an AppImage of the same folder.

RecompLauncher never runs an AppImage: it unpacks it and starts `AppRun` from a
plain, writable folder with APPDIR set and APPIMAGE unset. So the AppImage is
the tarball's folder under usr/bin, with recomplauncher.json at the AppDir root,
an AppRun that finds itself from its own path, and nothing that writes beside
the program (the game writes to RECOMPLAUNCHER_DATA, or to the per-user folder
when started from a mounted AppImage).

Usage:
  package_appimage.py --tarball Blocksphere-v1.2.1-Linux-x64.tar.gz \
      --icon assets/branding/<square icon>.png --appimagetool /path/to/appimagetool \
      --output-dir out/

`--appdir-only DIR` stages the AppDir without running appimagetool.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from tools.qa.package_m6 import (MANIFEST_NAME, audit_package,  # noqa: E402
                                 release_file_name, validate_launcher_manifest)

APP_ID = "blocksphere"
APPRUN = """#!/bin/sh
# Find the game from this script's own location: never from APPIMAGE or a mount
# point, which do not exist when a launcher runs the unpacked folder.
HERE="$(dirname "$(readlink -f "$0")")"
APPDIR="${APPDIR:-$HERE}"
export APPDIR
exec "$HERE/usr/bin/tetrisphere" "$@"
"""
DESKTOP = """[Desktop Entry]
Type=Application
Name=Blocksphere
Comment=Tetrisphere recompilation for PC
Exec=tetrisphere
Icon=blocksphere
Categories=Game;
Terminal=false
"""


def stage_appdir(tarball: Path, icon: Path, appdir: Path) -> dict:
    """Unpack the audited tarball into AppDir/usr/bin and add the AppImage files."""
    audit = audit_package(tarball)
    if audit["platform"] != "linux-x86_64":
        raise ValueError("AppImages are made from the Linux release tarball")
    if not str(audit.get("root", "")).startswith("Blocksphere-v"):
        raise ValueError("tarball uses a legacy layout without recomplauncher.json")
    if icon.suffix.lower() != ".png" or not icon.is_file():
        raise ValueError("icon must be an existing PNG file")
    if appdir.exists():
        # Only ever replace an AppDir this tool made (or an empty folder).
        if any(appdir.iterdir()) and not (appdir / "AppRun").is_file():
            raise ValueError(f"refusing to replace a folder that is not an AppDir: {appdir}")
        shutil.rmtree(appdir)
    program_dir = appdir / "usr" / "bin"
    program_dir.mkdir(parents=True)
    root = audit["root"] + "/"
    with tarfile.open(tarball, "r:gz") as archive:
        for member in archive.getmembers():
            if not member.isfile() or not member.name.startswith(root):
                raise ValueError(f"unexpected tarball member: {member.name}")
            relative = member.name[len(root):]
            target = program_dir / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            source = archive.extractfile(member)
            if source is None:
                raise ValueError(f"cannot read {member.name}")
            target.write_bytes(source.read())
            target.chmod(0o755 if member.mode & 0o111 else 0o644)
    manifest = (program_dir / MANIFEST_NAME).read_bytes()
    validate_launcher_manifest(manifest)
    # Embedded metadata: the launcher reads /recomplauncher.json from the image.
    (appdir / MANIFEST_NAME).write_bytes(manifest)
    (appdir / "AppRun").write_text(APPRUN)
    (appdir / "AppRun").chmod(0o755)
    (appdir / f"{APP_ID}.desktop").write_text(DESKTOP)
    shutil.copyfile(icon, appdir / f"{APP_ID}.png")
    return audit


def build_appimage(appdir: Path, appimagetool: Path, output: Path) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    env = {"ARCH": "x86_64", "PATH": "/usr/bin:/bin",
           # Containers have no FUSE; appimagetool then runs from an extracted copy.
           "APPIMAGE_EXTRACT_AND_RUN": "1"}
    subprocess.run([str(appimagetool), "--no-appstream", str(appdir), str(output)],
                   check=True, env=env)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tarball", type=Path, required=True)
    parser.add_argument("--icon", type=Path, required=True,
                        help="square PNG icon the project may redistribute")
    parser.add_argument("--appimagetool", type=Path)
    parser.add_argument("--output-dir", type=Path)
    parser.add_argument("--appdir-only", type=Path,
                        help="only stage the AppDir at this path")
    args = parser.parse_args()
    try:
        if args.appdir_only:
            audit = stage_appdir(args.tarball, args.icon, args.appdir_only)
            print(json.dumps({"valid": True, "appdir": str(args.appdir_only),
                              "version": audit["version"]}, sort_keys=True))
            return 0
        if args.appimagetool is None or args.output_dir is None:
            parser.error("--appimagetool and --output-dir are required to build")
        appdir = args.output_dir / f"{APP_ID}.AppDir"
        audit = stage_appdir(args.tarball, args.icon, appdir)
        output = args.output_dir / release_file_name("linux-x86_64", audit["version"], "appimage")
        build_appimage(appdir, args.appimagetool, output)
        shutil.rmtree(appdir)
    except (OSError, ValueError, json.JSONDecodeError, tarfile.TarError,
            subprocess.CalledProcessError) as error:
        print(json.dumps({"valid": False, "error": str(error)}, sort_keys=True))
        return 2
    print(json.dumps({"valid": True, "appimage": str(output),
                      "version": audit["version"]}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
