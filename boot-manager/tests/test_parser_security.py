#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path

BINARY = Path(__file__).resolve().parents[1] / "build/sbosctl"


class ParserSecurityTests(unittest.TestCase):
    def rejected(self, content):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "extlinux.conf"
            path.write_bytes(content)

            result = subprocess.run(
                [str(BINARY), "parse", str(path)],
                capture_output=True,
                timeout=5,
            )

            self.assertNotEqual(result.returncode, 0)

    def test_global_include(self):
        self.rejected(b"INCLUDE other.conf\nLABEL os\nLINUX /Image\n")

    def test_global_append(self):
        self.rejected(b"APPEND rootwait\nLABEL os\nLINUX /Image\n")

    def test_duplicate_kernel(self):
        self.rejected(b"LABEL os\nLINUX /Image\nKERNEL /Other\n")

    def test_duplicate_initrd(self):
        self.rejected(b"LABEL os\nLINUX /Image\nINITRD /a\nINITRD /b\n")

    def test_duplicate_dtb(self):
        self.rejected(b"LABEL os\nLINUX /Image\nFDT /a\nFDT /b\n")

    def test_duplicate_append(self):
        self.rejected(b"LABEL os\nLINUX /Image\nAPPEND ro\nAPPEND rw\n")

    def test_duplicate_empty_append(self):
        self.rejected(b"LABEL os\nLINUX /Image\nAPPEND\nAPPEND rw\n")

    def test_duplicate_default(self):
        self.rejected(b"DEFAULT a\nDEFAULT b\nLABEL a\nLINUX /Image\n")

    def test_control_character(self):
        self.rejected(b"LABEL os\nLINUX /Image\nAPPEND \x1b[31m\n")

    def test_oversized_line(self):
        self.rejected(b"#" + b"x" * 17000 + b"\n")

    def test_oversized_config(self):
        self.rejected(b"# comment\n" * 110000)


if __name__ == "__main__":
    unittest.main(verbosity=2)
