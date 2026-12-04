"""ROM import validation uses synthetic data, never game bytes."""
import hashlib
from pathlib import Path
from types import SimpleNamespace
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import import_rom as rom


class ImportRomTests(unittest.TestCase):
    def test_three_byte_orders(self):
        expected = bytes.fromhex("803712400123456789abcdef")
        variants = [expected, bytes.fromhex("3780401223016745ab89efcd"),
                    bytes.fromhex("4012378067452301efcdab89")]
        for data in variants:
            with self.subTest(data=data.hex()):
                self.assertEqual(rom.normalize_order(data)[0], expected)

    def test_unknown_and_partial_header(self):
        for data in (b"", b"1234", bytes.fromhex("8037124000")):
            with self.assertRaises(rom.ImportError):
                rom.normalize_order(data)

    def test_wrong_size(self):
        with self.assertRaises(rom.ImportError):
            rom.prepare_rom(bytes.fromhex("80371240"))

    def test_wrong_hash_rejected_without_overwriting(self):
        data = bytes.fromhex("80371240") + b"\0" * (rom.EXPECTED_SIZE - 4)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, output, receipt = root / "source.z64", root / "out.z64", root / "receipt.json"
            source.write_bytes(data)
            output.write_bytes(b"preserve")
            with self.assertRaisesRegex(rom.ImportError, "Unsupported ROM SHA-1"):
                rom.import_rom(source, output, receipt)
            self.assertEqual(output.read_bytes(), b"preserve")
            self.assertEqual(source.read_bytes(), data)
            self.assertFalse(receipt.exists())

    def test_padded_image_only_accepts_ff_tail(self):
        base = bytes.fromhex("80371240") + b"\0" * (rom.EXPECTED_SIZE - 4)
        padded = base + b"\xff" * (rom.MAX_ROM_SIZE - len(base))
        with patch.object(rom, "EXPECTED_SHA1", hashlib.sha1(base).hexdigest()):
            result, details = rom.prepare_rom(padded)
            self.assertEqual(result, base)
            self.assertEqual(details["removed_ff_padding_bytes"], 12 * 1024 * 1024)
            with self.assertRaisesRegex(rom.ImportError, "non-FF"):
                rom.prepare_rom(padded[:-1] + b"\0")

    def test_original_and_output_paths_cannot_coincide(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "input.z64"
            source.write_bytes(b"unchanged")
            with self.assertRaisesRegex(rom.ImportError, "different paths"):
                rom.import_rom(source, source, Path(directory) / "receipt.json")
            self.assertEqual(source.read_bytes(), b"unchanged")

    def test_unsafe_archive_names_rejected(self):
        for name in ("../game.z64", "/game.z64", "./game.z64", "folder/game.z64", "..\\game.z64",
                     "C:\\game.z64", "game.z64:stream", ".", "..", "game.txt"):
            with self.subTest(name=name), self.assertRaises(rom.ImportError):
                rom.validate_archive_member(self.member(name))

    def test_archive_symlink_and_oversize_rejected(self):
        member = self.member("game.z64")
        member.is_symlink = True
        with self.assertRaises(rom.ImportError):
            rom.validate_archive_member(member)
        member = self.member("game.z64")
        member.uncompressed = rom.MAX_ROM_SIZE + 1
        with self.assertRaises(rom.ImportError):
            rom.validate_archive_member(member)

    def test_safe_member_accepted(self):
        self.assertEqual(rom.validate_archive_member(self.member("game.z64")), "game.z64")

    def test_archive_buffer_enforces_actual_size(self):
        writer = rom.BoundedBuffer(limit=4)
        writer.write(b"1234")
        with self.assertRaises(rom.ImportError):
            writer.write(b"5")
        self.assertEqual(writer.size(), 4)

    @staticmethod
    def member(name):
        return SimpleNamespace(filename=name, is_file=True, is_directory=False,
                               is_symlink=False, uncompressed=rom.EXPECTED_SIZE)


if __name__ == "__main__":
    unittest.main()
