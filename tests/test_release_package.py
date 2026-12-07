"""Release-boundary regressions; no credentials or real network calls are used."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location("release_package", Path(__file__).resolve().parents[1] / "tools/release_package.py")
publisher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(publisher)


class PublishReleaseTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)
        self.package = self.folder / "GoneQuackers-windows-x64-v0.1.21.zip"
        self.notes = self.folder / "notes.md"
        self.notes.write_text("Reviewed release notes\n")
        self.source = "a" * 40
        self.files = {name: b"fixture" for name in publisher.RUNTIME}
        self.files["assets/launcher/theme.ogg"] = b"OggSfixture"

    def write_package(self, extra=None, corrupt=None, metadata_extra=None):
        files = dict(self.files)
        files.update(extra or {})
        metadata = dict(project="GoneQuackers", repository=publisher.REPOSITORY,
                        target="windows-x86_64-msvc", msvc_runtime_included=True,
                        published_source_commit=self.source,
                        files_sha256={name: hashlib.sha256(data).hexdigest() for name, data in files.items()})
        metadata.update(metadata_extra or {})
        if corrupt:
            files[corrupt] += b"changed"
        files["support/BUILD.json"] = json.dumps(metadata).encode()
        files["README-Windows.txt"] = b"Player instructions"
        with zipfile.ZipFile(self.package, "w") as archive:
            for name, data in files.items():
                archive.writestr(publisher.PREFIX + name, data)
        return publisher.validate_package(self.package, "v0.1.21")

    def test_version_must_match_filename(self):
        with self.assertRaisesRegex(ValueError, "filename"):
            publisher.validate_package(self.package, "v0.1.22")

    def test_update_manifest_must_match_release_version(self):
        with self.assertRaisesRegex(ValueError, "version/schema"):
            self.write_package(metadata_extra={"update_schema": 1, "version": "0.1.22"})

    def test_supported_update_manifest_is_accepted(self):
        self.write_package(metadata_extra={"update_schema": 1, "version": "0.1.21"})

    def test_manifested_save_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "Non-player"):
            self.write_package({"saves/controllerpak_1.mpk": b"private progress"})

    def test_rom_header_in_allowed_asset_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "ROM data"):
            self.write_package({"assets/launcher/hidden.ogg": b"\x80\x37\x12\x40rom"})

    def test_changed_payload_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "hash mismatch"):
            self.write_package(corrupt="SDL2.dll")

    def test_unmanifested_file_is_rejected(self):
        self.write_package()
        with zipfile.ZipFile(self.package, "a") as archive:
            archive.writestr(publisher.PREFIX + "extra.txt", b"not reviewed")
        with self.assertRaisesRegex(ValueError, "Unmanifested"):
            publisher.validate_package(self.package, "v0.1.21")



if __name__ == "__main__":
    unittest.main()
