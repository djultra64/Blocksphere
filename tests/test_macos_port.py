"""Mac build checks that also run on hosts without an Apple SDK."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from tools.macos import audio_rsp, patch_metal, patch_ultramodern

ROOT = Path(__file__).resolve().parents[1]
RT64 = ROOT / ".local/deps/rt64/src"
ULTRAMODERN = ROOT / ".local/deps/N64ModernRuntime/ultramodern/src"
ROM = ROOT / ".local/m0/tetrisphere-us.z64"


class MacBuildTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("bash"), "Bash unavailable")
    def test_metal_preflight_requires_a_working_default_compiler(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for tool, body in {
                "uname": 'if [ "$1" = -m ]; then echo arm64; else echo Darwin; fi',
                "sysctl": "echo 0",
                "git": "exit 0",
                "cmake": "exit 0",
                "ninja": "exit 0",
                "python3": "exit 0",
                "xcrun": """
                    case "$*" in
                        *-find*) exit 0 ;;
                        "--no-cache -sdk macosx metal --version")
                            if [ "$MODE" = stale ]; then touch refreshed; fi
                            exit 0 ;;
                        "-sdk macosx metal --version")
                            [ "$MODE" = ready ] || [ -f refreshed ] ;;
                        *) exit 1 ;;
                    esac
                """,
            }.items():
                path = root / tool
                path.write_text("#!/bin/sh\n" + body)
                path.chmod(0o700)
            for mode in ("ready", "missing", "stale"):
                with self.subTest(mode=mode):
                    result = subprocess.run(
                        ["bash", str(ROOT / "tools/macos/check_toolchain.sh")], cwd=root,
                        env=dict(os.environ, PATH=tmp + os.pathsep + os.environ["PATH"], MODE=mode),
                        capture_output=True, text=True)
                    self.assertEqual(result.returncode, int(mode == "missing"), result.stderr)
                    if mode == "missing":
                        self.assertIn("Metal toolchain", result.stderr)

    def test_exact_audio_range_only(self):
        block = b"synthetic test"
        spec = {"text_size": len(block), "ucode_sha256": hashlib.sha256(block).hexdigest()}
        prefix = bytes(audio_rsp.AUDIO_OFFSET)
        self.assertEqual(audio_rsp.extract(prefix + block + b"tail", spec), block)
        for data in (block, prefix + block[:-1], prefix + b"!" + block):
            with self.assertRaisesRegex(ValueError, "hash mismatch"):
                audio_rsp.extract(data, spec)

    @unittest.skipUnless(ROM.is_file(), "private ROM unavailable")
    def test_private_audio_matches_capture_manifest(self):
        manifest = json.loads((ROOT / "config/recomp/microcodes.json").read_bytes())
        audio_rsp.extract(ROM.read_bytes(), manifest["audio"]["rsp_recomp"])

    def test_rejects_ambiguous_or_changed_metal_input(self):
        for text in ("", "if (c.alphaBlend) {" * 2):
            with self.assertRaises(ValueError):
                patch_metal.patch_raster(text)
        with self.assertRaises(ValueError):
            patch_metal.patch_plume("")

    @unittest.skipUnless((RT64 / "contrib/plume/plume_metal.cpp").exists(), "RT64 unavailable")
    def test_locked_metal_sources(self):
        original = (RT64 / "contrib/plume/plume_metal.cpp").read_text(encoding="utf-8")
        result = patch_metal.patch_plume(original)
        self.assertIn("osVersion.majorVersion >= 13", result)
        self.assertIn("CFDataGetBytePtr", result)
        self.assertEqual(result.count("stateCache.lastPipelineState = nullptr;"),
                         original.count("stateCache.lastPipelineState = nullptr;") + 2)
        self.assertIn("state.depthBiasClamp = 0.0f;", result)
        self.assertIn("clearColor(i, saved.clearValues[i].color, &full, 1)", result)
        raster = (RT64 / "render/rt64_raster_shader.cpp").read_text(encoding="utf-8")
        patched = patch_metal.patch_raster(raster)
        self.assertNotIn("if (c.alphaBlend) {", patched)
        self.assertIn("RenderBlend::SRC1_ALPHA", patched)

    def test_rejects_changed_events_input(self):
        before = "                sp_complete();\n                ultramodern::measure_input_latency();\n"
        send = "                renderer_context->send_dl(&task_action->task);\n"
        after = "                dp_complete();\n                // TODO hook the parsed event"
        for source in ("", before + after, before + send + send + after,
                       send + before + after, before + after + send):
            with self.subTest(source=source), self.assertRaises(ValueError):
                patch_ultramodern.patch_events(source)
        patched = patch_ultramodern.patch_events(before + send + after)
        self.assertLess(patched.index(send), patched.index("sp_complete();"))
        self.assertLess(patched.index("sp_complete();"), patched.index("dp_complete();"))
        with self.assertRaises(ValueError):
            patch_ultramodern.patch_events(patched)

    @unittest.skipUnless((ULTRAMODERN / "events.cpp").exists(), "ultramodern unavailable")
    def test_locked_events_source(self):
        original = (ULTRAMODERN / "events.cpp").read_text(encoding="utf-8")
        result = patch_ultramodern.patch_events(original)
        self.assertEqual(result.count("sp_complete();"), original.count("sp_complete();"))
        send = result.index("renderer_context->send_dl(&task_action->task);")
        self.assertLess(send, result.index("sp_complete();\n                dp_complete();"))
        self.assertNotIn("sp_complete();\n                ultramodern::measure_input_latency();", result)

    @unittest.skipUnless(shutil.which("bash"), "Bash unavailable")
    def test_bundle_refuses_existing_app_and_legacy_install(self):
        with tempfile.TemporaryDirectory() as tmp:
            app = Path(tmp) / "Blocksphere.app"
            app.mkdir()
            marker = app / "preserve"
            marker.write_text("untouched")
            script = ROOT / "tools/macos/make_app_bundle.sh"
            for args, error in ((["--output", "."], "Refusing to replace"),
                                (["--install"], "Unknown option")):
                result = subprocess.run(["bash", "-s", "--", *args], cwd=tmp,
                                        input=script.read_text(), capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)
                self.assertEqual(marker.read_text(), "untouched")
