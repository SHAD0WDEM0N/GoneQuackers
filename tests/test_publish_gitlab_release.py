"""Release-boundary regressions; no credentials or real network calls are used."""
import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock
import zipfile

spec = importlib.util.spec_from_file_location("publisher", Path(__file__).resolve().parents[1] / "tools/publish_gitlab_release.py")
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

    def write_package(self, extra=None, corrupt=None):
        files = dict(self.files)
        files.update(extra or {})
        metadata = dict(project="GoneQuackers", repository=publisher.REPOSITORY,
                        target="windows-x86_64-msvc", msvc_runtime_included=True,
                        published_source_commit=self.source,
                        files_sha256={name: hashlib.sha256(data).hexdigest() for name, data in files.items()})
        if corrupt:
            files[corrupt] += b"changed"
        files["support/BUILD.json"] = json.dumps(metadata).encode()
        files["README-Windows.txt"] = b"Player instructions"
        with zipfile.ZipFile(self.package, "w") as archive:
            for name, data in files.items():
                archive.writestr(publisher.PREFIX + name, data)
        return publisher.validate_package(self.package, "v0.1.21")

    def test_preview_never_calls_publisher_or_subprocess(self):
        self.write_package()
        with mock.patch.object(publisher, "publish") as publish, mock.patch.object(publisher.subprocess, "run") as run:
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(publisher.main(["--package", str(self.package), "--tag", "v0.1.21",
                                                 "--notes", str(self.notes)]), 0)
        publish.assert_not_called()
        run.assert_not_called()

    def test_version_must_match_filename(self):
        with self.assertRaisesRegex(ValueError, "filename"):
            publisher.validate_package(self.package, "v0.1.22")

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

    def test_conflicting_tag_prevents_remote_writes(self):
        plan = self.write_package()
        calls = []
        def api(endpoint, **kwargs):
            calls.append((endpoint, kwargs))
            if "/commits/" in endpoint:
                return {"id": self.source}
            return {"commit": {"id": "b" * 40}}
        with mock.patch.object(publisher.shutil, "which", return_value="glab"), mock.patch.object(publisher, "api", side_effect=api):
            with self.assertRaisesRegex(ValueError, "different source"):
                publisher.publish(plan, self.notes, "Test release")
        self.assertTrue(all(kwargs.get("method", "GET") == "GET" for _, kwargs in calls))

    def test_new_release_uses_exact_source_and_retry_writes_nothing(self):
        plan = self.write_package()
        packages, links, release = {}, [], None
        writes = []
        def api(endpoint, **kwargs):
            nonlocal release
            method = kwargs.get("method", "GET")
            if method != "GET":
                writes.append((endpoint, kwargs))
            if "/commits/" in endpoint:
                return {"id": self.source}
            if "/repository/tags/" in endpoint:
                return {"commit": {"id": self.source}} if release else None
            if "/packages/generic/" in endpoint:
                if method == "PUT":
                    packages[endpoint] = Path(kwargs["input_file"]).read_bytes()
                    return {"message": "201 Created"}
                return packages.get(endpoint)
            if endpoint.endswith("/assets/links"):
                if method == "POST":
                    links.append(kwargs["fields"])
                    return links[-1]
                return links
            if method == "POST":
                self.assertEqual(kwargs["fields"]["ref"], self.source)
                release = {"commit": {"id": self.source}}
            return release
        with mock.patch.object(publisher.shutil, "which", return_value="glab"), mock.patch.object(publisher, "api", side_effect=api):
            with contextlib.redirect_stdout(io.StringIO()):
                publisher.publish(plan, self.notes, "Test release")
                first_writes = len(writes)
                publisher.publish(plan, self.notes, "Do not replace existing notes")
        self.assertEqual(len(packages), 2)
        self.assertEqual(len(links), 2)
        self.assertEqual(len(writes), first_writes)


if __name__ == "__main__":
    unittest.main()
