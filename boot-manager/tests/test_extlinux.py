# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build/sbosctl"


class ExtlinuxTests(unittest.TestCase):

    def parse(self, content):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "extlinux.conf"
            path.write_text(content)
            return subprocess.run(
                [str(BIN), "parse", str(path)],
                capture_output=True,
                text=True,
            )

    def test_opiarch(self):
        result = self.parse(
            (ROOT / "fixtures/extlinux.conf").read_text()
        )
        self.assertEqual(result.returncode, 0)
        self.assertIn("Entries: 3", result.stdout)
        self.assertIn("OpiArch (default)", result.stdout)
        self.assertNotIn("[unsupported]", result.stdout)

    def test_case_insensitive(self):
        result = self.parse("label test\nlinux /Image\n")
        self.assertEqual(result.returncode, 0)
        self.assertIn("Kernel:  /Image", result.stdout)

    def test_comments_and_whitespace(self):
        result = self.parse(
            "# comment\n\n  LABEL test\n\tLINUX /Image\n"
        )
        self.assertEqual(result.returncode, 0)
        self.assertIn("Entries: 1", result.stdout)

    def test_crlf(self):
        result = self.parse("LABEL test\r\nLINUX /Image\r\n")
        self.assertEqual(result.returncode, 0)

    def test_duplicate_label(self):
        result = self.parse(
            "LABEL test\nLINUX /Image\nLABEL test\n"
        )
        self.assertNotEqual(result.returncode, 0)

    def test_missing_kernel(self):
        result = self.parse("LABEL test\n")
        self.assertEqual(result.returncode, 0)
        self.assertIn("[unsupported]", result.stdout)

    def test_unknown_directive(self):
        result = self.parse(
            "LABEL test\nLINUX /Image\nUNKNOWN value\n"
        )
        self.assertIn("[unsupported]", result.stdout)

    def test_multiple_initrds(self):
        result = self.parse(
            "LABEL test\nLINUX /Image\nINITRD /a,/b\n"
        )
        self.assertIn("[unsupported]", result.stdout)

    def test_invalid_timeout(self):
        result = self.parse("TIMEOUT invalid\n")
        self.assertNotEqual(result.returncode, 0)

    def test_long_path(self):
        result = self.parse(
            "LABEL test\nLINUX /" + "a" * 4096 + "\n"
        )
        self.assertNotEqual(result.returncode, 0)

    def test_entry_limit(self):
        content = "".join(
            f"LABEL entry{i}\nLINUX /Image\n"
            for i in range(65)
        )
        self.assertNotEqual(self.parse(content).returncode, 0)

    def test_embedded_null(self):
        result = self.parse("LABEL test\nLINUX /Image\0bad\n")
        self.assertNotEqual(result.returncode, 0)

    def test_cmdline_preserved(self):
        cmdline = "root=UUID=test rootflags=subvol=@ rw quiet"
        result = self.parse(
            f"LABEL test\nLINUX /Image\nAPPEND {cmdline}\n"
        )
        self.assertIn(cmdline, result.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
