"""Transfer only verified generated build inputs through scoped Actions secrets.

Never put the ROM, captures or save data in the payload. The compressed payload
and its encoded chunks stay in memory on the maintainer's machine.
"""
import argparse
import base64
import concurrent.futures
import hashlib
import json
import lzma
from pathlib import Path
import re
import subprocess

REPO = "djultra64/Blocksphere"
ENV = "macos-build-131"
BRANCH = "build/macos-1.3.1"
PARTS = 56
AUDIO_SHA = "f2a204730f0ba68454b7cdee4613d34b03326f57bffedd56f888019f600d1417"


def verify(files):
    manifest = json.loads(files["generation.json"])
    expected = {"generation.json", "audio.c"}
    for entry in manifest["generated_files"]:
        name = entry["path"]
        if not re.fullmatch(r"funcs_[0-9]+\.c|funcs\.h|dispatch\.inc|lookup\.cpp|recomp_overlays\.inl", name):
            raise ValueError("unexpected generated file")
        key = "functions/" + name
        if hashlib.sha256(files[key].encode()).hexdigest() != entry["sha256"]:
            raise ValueError("generated input failed verification")
        expected.add(key)
    if set(files) != expected or hashlib.sha256(files["audio.c"].encode()).hexdigest() != AUDIO_SHA:
        raise ValueError("unexpected build inputs")
    if any("\x00" in text or re.search(r"(?i)(?:[a-z]:\\users\\|/home/|/users/)", text)
           for text in files.values()):
        raise ValueError("private path or binary in build inputs")


def upload(folder, audio):
    def api(endpoint):
        return json.loads(subprocess.check_output(["gh", "api", "repos/" + REPO +
                          "/environments/" + ENV + endpoint]))
    policy = api("")["deployment_branch_policy"]
    rules = api("/deployment-branch-policies")
    if not policy["custom_branch_policies"] or rules["total_count"] != 1 or any(
            r["name"] != BRANCH or r["type"] != "branch" for r in rules["branch_policies"]):
        raise ValueError("restrict the build environment to the release build branch first")
    files = {"audio.c": audio.read_bytes().decode(),
             "generation.json": (folder / "generation.json").read_bytes().decode()}
    for f in sorted((folder / "functions").iterdir()):
        files["functions/" + f.name] = f.read_bytes().decode()
    verify(files)
    packed = lzma.compress(json.dumps(files, separators=(",", ":")).encode(), preset=6)
    data = base64.b64encode(packed)
    size = (len(data) + PARTS - 1) // PARTS
    if size >= 48 * 1024:
        raise ValueError("input exceeds the secret budget")

    def send(i):
        subprocess.run(["gh", "secret", "set", f"BUILD_PART_{i:02}", "--repo", REPO,
                        "--env", ENV], input=data[i*size:(i+1)*size], check=True,
                       stdout=subprocess.DEVNULL)

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as executor:
        list(executor.map(send, range(PARTS)))
    print("Uploaded", PARTS, "verified build inputs")


def unpack(path, folder):
    if folder.exists():
        raise ValueError("use a fresh build directory")
    files = json.loads(lzma.decompress(base64.b64decode(path.read_bytes(), validate=True)))
    verify(files)
    (folder / "functions").mkdir(parents=True)
    for name, value in files.items():
        (folder / name).write_bytes(value.encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("operation", choices=("upload", "unpack"))
    parser.add_argument("source", type=Path)
    parser.add_argument("other", type=Path)
    args = parser.parse_args()
    if args.operation == "upload":
        upload(args.source, args.other)
    else:
        unpack(args.source, args.other)
