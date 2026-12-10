import os
import tempfile
import unittest
from pathlib import Path

from tools.qa.package_appimage import stage_appdir
from tools.qa.package_m6 import create_package


class AppImagePackageTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.files = {}
        for name in ("game", "config", "libSDL2-2.0.so.0", "readme", "controls",
                     "troubleshooting", "release_notes", "notices"):
            path = self.root / name
            path.write_bytes((name + "\n").encode())
            self.files[name] = path
        self.icon = self.root / "icon.png"
        self.icon.write_bytes(b"\x89PNG\r\n\x1a\n")

    def make(self, version="1.2.1"):
        output = self.root / "linux.tar.gz"
        create_package(
            platform="linux-x86_64", binary=self.files["game"],
            configurator=self.files["config"],
            runtime_files=[self.files["libSDL2-2.0.so.0"]],
            documents={name: self.files[name] for name in
                       ("readme", "controls", "troubleshooting", "release_notes")},
            notices=self.files["notices"], source_commit="a" * 40,
            build_id="b" * 64, output=output, version=version)
        return output

    def test_appdir_holds_the_tarball_folder_and_embedded_manifest(self):
        appdir = self.root / "Blocksphere.AppDir"
        audit = stage_appdir(self.make(), self.icon, appdir)
        self.assertEqual(audit["version"], "1.2.1")
        self.assertTrue((appdir / "usr/bin/tetrisphere").is_file())
        self.assertTrue((appdir / "usr/bin/lib/libSDL2-2.0.so.0").is_file())
        self.assertTrue((appdir / "usr/bin/gamecontrollerdb.txt").is_file())
        self.assertEqual((appdir / "recomplauncher.json").read_bytes(),
                         (appdir / "usr/bin/recomplauncher.json").read_bytes())
        apprun = (appdir / "AppRun").read_text()
        self.assertIn('readlink -f "$0"', apprun)
        self.assertIn('"$HERE/usr/bin/tetrisphere"', apprun)
        self.assertNotIn("$APPIMAGE", apprun)
        self.assertTrue((appdir / "blocksphere.desktop").is_file())
        self.assertTrue((appdir / "blocksphere.png").is_file())
        if os.name != "nt":
            self.assertTrue(os.access(appdir / "AppRun", os.X_OK))
            self.assertTrue(os.access(appdir / "usr/bin/tetrisphere", os.X_OK))

    def test_refuses_to_delete_an_unrelated_folder(self):
        precious = self.root / "precious"
        precious.mkdir()
        (precious / "save.txt").write_text("keep")
        with self.assertRaisesRegex(ValueError, "not an AppDir"):
            stage_appdir(self.make(), self.icon, precious)
        self.assertTrue((precious / "save.txt").is_file())

    def test_icon_must_be_png(self):
        with self.assertRaisesRegex(ValueError, "PNG"):
            stage_appdir(self.make(), self.root / "missing.png", self.root / "AppDir")


if __name__ == "__main__":
    unittest.main()
