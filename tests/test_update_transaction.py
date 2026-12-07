"""Exercise the production update transaction without game dependencies or network."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("g++"), "Native C++ compiler required")
class UpdateTransactionTests(unittest.TestCase):
    def test_application_only_replacement_and_rollback(self):
        with tempfile.TemporaryDirectory(prefix="gq-update-") as temporary:
            root = Path(temporary)
            exe = root / "update-check"
            build = subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "include"),
                                    str(ROOT / "src/main/update_transaction.cpp"), str(ROOT / "tests/cpp/update_transaction_test.cpp"),
                                    "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            result = subprocess.run([str(exe), str(root / "data")], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("UPDATE_TRANSACTION_PASS", result.stdout)


if __name__ == "__main__":
    unittest.main()
