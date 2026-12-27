# SPDX-License-Identifier: MIT

import platform
import subprocess
import tempfile
import unittest
from pathlib import Path

BIN = Path(__file__).resolve().parents[1] / "build/sbosctl"


class BootTests(unittest.TestCase):

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)

        (self.root / "extlinux").mkdir()
        (self.root / "Image").write_bytes(b"test")

        (self.root / "extlinux/extlinux.conf").write_text(
            "DEFAULT linux\n"
            "LABEL linux\n"
            "MENU LABEL Demo Linux\n"
            "LINUX /Image\n"
            "APPEND rootwait ro\n"
            "LABEL rescue\n"
            "LINUX /missing\n"
        )

    def tearDown(self):
        self.temp.cleanup()

    def inspect(self, label, config="extlinux/extlinux.conf"):
        return subprocess.run(
            [str(BIN), "inspect-dir", str(self.root),
             config, label],
            capture_output=True,
            text=True
        )

    def test_select_entry(self):
        result = self.inspect("linux")
        self.assertEqual(result.returncode, 0)
        self.assertIn("SBOS Boot Entry Inspection", result.stdout)
        self.assertIn("Demo Linux", result.stdout)
        self.assertIn("rootwait ro", result.stdout)

    def test_unknown_label(self):
        result = self.inspect("unknown")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Boot entry not found", result.stderr)

    def test_unknown_config(self):
        result = self.inspect("linux", "other.conf")
        self.assertNotEqual(result.returncode, 0)

    def test_missing_files(self):
        result = self.inspect("rescue")
        self.assertEqual(result.returncode, 0)
        self.assertIn("missing or unsupported", result.stdout)

    def test_not_qualified(self):
        result = self.inspect("linux")
        self.assertIn("Qualified:    no", result.stdout)

    def test_execute_requires_dtb_policy(self):
        result = subprocess.run(
            [str(BIN), "boot", "--execute",
             str(self.root), "extlinux/extlinux.conf", "linux"],
            capture_output=True,
            text=True
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Usage:", result.stderr)

    def test_execute_rejects_unknown_dtb_policy(self):
        result = subprocess.run(
            [str(BIN), "boot", "--execute", "--external-dtb",
             str(self.root), "extlinux/extlinux.conf", "linux"],
            capture_output=True,
            text=True
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Usage:", result.stderr)

    @unittest.skipUnless(
        platform.machine() == "x86_64", "x86_64 host required"
    )
    def test_execute_rejects_x86_64(self):
        result = subprocess.run(
            [str(BIN), "boot", "--execute", "--inherit-dtb",
             str(self.root), "extlinux/extlinux.conf", "linux"],
            capture_output=True,
            text=True
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(
            "Boot operation requires AArch64 SBOS",
            result.stderr
        )

    def test_execution_disabled(self):
        result = subprocess.run(
            [str(BIN), "boot", str(self.root),
             "extlinux/extlinux.conf", "linux"],
            capture_output=True,
            text=True
        )
        self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
