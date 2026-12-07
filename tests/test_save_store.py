"""Build and exercise disk protection using generated, non-game pak fixtures."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("g++"), "Native C++ compiler is required for save-store checks")
class SaveStoreTests(unittest.TestCase):
    def test_disk_recovery_and_concurrency(self):
        with tempfile.TemporaryDirectory(prefix="gq-store-") as folder:
            root = Path(folder)
            exe = root / "save-store-check"
            build = subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "include"),
                            str(ROOT / "src/main/save_store.cpp"), str(ROOT / "tests/cpp/save_store_test.cpp"),
                            "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            result = subprocess.run([str(exe), str(root / "data")], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("SAVE_STORE_PASS", result.stdout)


if __name__ == "__main__":
    unittest.main()
