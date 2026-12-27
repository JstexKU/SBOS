# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path

BIN = Path(__file__).resolve().parents[1] / "build/sbosctl"


class RegistryTests(unittest.TestCase):

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        (self.root / "extlinux").mkdir()
        (self.root / "Image").write_bytes(b"test")

    def tearDown(self):
        self.temp.cleanup()

    def collect(self, config):
        (self.root / "extlinux/extlinux.conf").write_text(config)

        result = subprocess.run(
            [str(BIN), "list-dir", str(self.root)],
            capture_output=True,
            text=True,
            check=True
        )

        return result.stdout.split("SBOS Boot Registry", 1)[1]

    def test_single_entry(self):
        output = self.collect(
            "LABEL linux\nLINUX /Image\n"
        )
        self.assertIn("Registered entries: 1", output)
        self.assertIn("Files:  present", output)

    def test_multiple_entries(self):
        output = self.collect(
            "LABEL first\nLINUX /Image\n"
            "LABEL second\nLINUX /Image\n"
        )
        self.assertIn("Registered entries: 2", output)

    def test_default_entry(self):
        output = self.collect(
            "DEFAULT second\n"
            "LABEL first\nLINUX /Image\n"
            "LABEL second\nLINUX /Image\n"
        )
        self.assertIn("[2] second (default)", output)

    def test_missing_kernel(self):
        output = self.collect(
            "LABEL linux\nLINUX /missing\n"
        )
        self.assertIn("missing or unsupported", output)

    def test_not_qualified(self):
        output = self.collect(
            "LABEL linux\nLINUX /Image\n"
        )
        self.assertIn("Boot:   not qualified", output)

    def test_relative_config_path(self):
        output = self.collect(
            "LABEL linux\nLINUX /Image\n"
        )
        self.assertIn(
            "Config: extlinux/extlinux.conf", output
        )

    def test_empty_registry(self):
        output = self.collect("# Empty configuration\n")
        self.assertIn("Registered entries: 0", output)


if __name__ == "__main__":
    unittest.main(verbosity=2)
