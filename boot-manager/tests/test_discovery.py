# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path

BIN = Path(__file__).resolve().parents[1] / "build/sbosctl"


class DiscoveryTests(unittest.TestCase):

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / "extlinux").mkdir()
        self.conf = self.root / "extlinux/extlinux.conf"

    def discover(self):
        result = subprocess.run(
            [str(BIN), "discover", str(self.root)],
            capture_output=True,
            text=True,
        )
        self.assertEqual(result.returncode, 0)
        return result.stdout

    def entry(self, kernel):
        self.conf.write_text(f"LABEL test\nLINUX {kernel}\n")

    def test_valid_file(self):
        self.entry("/Image")
        (self.root / "Image").write_bytes(b"test")
        self.assertIn("Files:  present", self.discover())

    def test_missing_file(self):
        self.entry("/Image")
        self.assertIn("missing or unsupported", self.discover())

    def test_empty_file(self):
        self.entry("/Image")
        (self.root / "Image").touch()
        self.assertIn("missing or unsupported", self.discover())

    def test_directory(self):
        self.entry("/Image")
        (self.root / "Image").mkdir()
        self.assertIn("missing or unsupported", self.discover())

    def test_symlink(self):
        self.entry("/Image")
        (self.root / "Image").symlink_to("/etc/passwd")
        self.assertIn("missing or unsupported", self.discover())

    def test_path_escape(self):
        self.entry("/../../etc/passwd")
        self.assertIn("missing or unsupported", self.discover())

    def test_config_symlink(self):
        self.conf.symlink_to("/etc/passwd")
        self.assertIn("Configurations: 0", self.discover())

    def test_empty_directory(self):
        self.assertIn("Boot entries: 0", self.discover())


if __name__ == "__main__":
    unittest.main(verbosity=2)
