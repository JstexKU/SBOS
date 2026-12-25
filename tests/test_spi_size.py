import tempfile
import unittest
from pathlib import Path
from scripts.check_spi_size import check, LIMIT

class SizeGate(unittest.TestCase):
    def test_boundaries(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory) / "image"
            for size in (0, 1, LIMIT, LIMIT + 1):
                with p.open("wb") as f:
                    f.truncate(size)
                if 0 < size <= LIMIT:
                    self.assertEqual(check(p), size)
                else:
                    with self.assertRaises(ValueError):
                        check(p)
    def test_missing(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(OSError):
                check(Path(directory) / "missing")

if __name__ == "__main__":
    unittest.main()
