"""Manual GitHub release boundaries, without real credentials or network access."""
import contextlib
import hashlib
import importlib.util
import io
from pathlib import Path
import tempfile
import unittest
from unittest import mock

spec = importlib.util.spec_from_file_location("github_publisher", Path(__file__).resolve().parents[1] / "tools/publish_github_release.py")
publisher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(publisher)


class GitHubReleaseTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)
        self.package = self.folder / "GoneQuackers-windows-x64-v0.1.21.zip"
        self.package.write_bytes(b"validated package fixture")
        self.notes = self.folder / "notes.md"
        self.notes.write_text("Reviewed notes\n")
        self.plan = dict(tag="v0.1.21", package=str(self.package), sha256=hashlib.sha256(self.package.read_bytes()).hexdigest(), source_commit="a" * 40)
        self.release = None
        self.remote = {}
        self.commands = []
        self.downloads = set()

    def api(self, endpoint, **kwargs):
        if "/releases?" in endpoint:
            return [self.release] if self.release else []
        if "/commits/" in endpoint:
            return {"sha": self.plan["source_commit"]}
        if "/git/ref/tags/" in endpoint:
            return {"object": {"type": "commit", "sha": self.plan["source_commit"]}}
        if "/releases/assets/" in endpoint:
            self.downloads.add(int(endpoint.rsplit("/", 1)[1]))
            return self.remote[int(endpoint.rsplit("/", 1)[1])]
        return self.release

    def gh(self, *arguments, **kwargs):
        self.commands.append(arguments)
        if arguments[:2] == ("release", "create"):
            self.assertIn("--draft", arguments)
            self.assertIn("--prerelease", arguments)
            self.assertEqual(arguments[arguments.index("--target") + 1], self.plan["source_commit"])
            self.release = dict(id=123, draft=True, tag_name="v0.1.21", html_url="https://github.com/example/draft", assets=[])
        if arguments[:2] == ("release", "upload"):
            path = Path(arguments[3].split("#")[0])
            asset_id = len(self.remote) + 1
            self.remote[asset_id] = path.read_bytes()
            self.release["assets"].append(dict(id=asset_id, name=path.name))
        if arguments[:2] == ("release", "edit"):
            self.assertEqual(self.downloads, {1, 2}, "Both assets must be downloaded and verified before publication")
            self.assertIn("--draft=false", arguments)
            self.release["draft"] = False

    def run_prepare(self, publish=False):
        with mock.patch.object(publisher.shutil, "which", return_value="gh"), \
             mock.patch.object(publisher, "api", side_effect=self.api), \
             mock.patch.object(publisher, "gh", side_effect=self.gh), contextlib.redirect_stdout(io.StringIO()):
            publisher.prepare_release(self.plan, self.notes, "Reviewed title", publish_now=publish)

    def test_default_preview_never_invokes_gh(self):
        with mock.patch.object(publisher, "validate_package", return_value=dict(self.plan)), \
             mock.patch.object(publisher, "gh") as gh, mock.patch.object(publisher, "prepare_release") as prepare, \
             contextlib.redirect_stdout(io.StringIO()):
            publisher.main(["--package", str(self.package), "--tag", "v0.1.21", "--notes", str(self.notes)])
        gh.assert_not_called()
        prepare.assert_not_called()

    def test_upload_authentication_error_identifies_the_upload_host(self):
        result = mock.Mock(returncode=1, stdout=b"", stderr=b"HTTP 401: Bad credentials (https://uploads.github.com/repos/example/project/releases/1/assets)")
        with mock.patch.object(publisher.subprocess, "run", return_value=result):
            with self.assertRaisesRegex(RuntimeError, "uploads.github.com"):
                publisher.gh("release", "upload", "v0.1.21", "reviewed.zip")

    def test_draft_preparation_never_publishes(self):
        self.run_prepare()
        self.assertTrue(self.release["draft"])
        self.assertFalse(any(c[:2] == ("release", "edit") for c in self.commands))
        self.assertEqual(self.downloads, {1, 2})

    def test_explicit_publication_follows_download_verification(self):
        self.run_prepare(publish=True)
        self.assertFalse(self.release["draft"])
        self.assertEqual(self.commands[-1][:2], ("release", "edit"))

    def test_retry_does_not_reupload_matching_draft_assets(self):
        self.run_prepare()
        self.run_prepare()
        self.assertEqual(sum(c[:2] == ("release", "upload") for c in self.commands), 2)
        self.assertEqual(sum(c[:2] == ("release", "create") for c in self.commands), 1)

    def test_different_asset_bytes_prevent_publication(self):
        self.run_prepare()
        self.remote[1] = b"unreviewed replacement"
        with self.assertRaisesRegex(ValueError, "differs"):
            self.run_prepare(publish=True)
        self.assertTrue(self.release["draft"])

    def test_conflicting_tag_prevents_writes(self):
        with mock.patch.object(publisher, "api", return_value={"object": {"type": "commit", "sha": "b" * 40}}), \
             mock.patch.object(publisher, "gh") as gh:
            with self.assertRaisesRegex(ValueError, "different source"):
                publisher.check_tag("repos/example/project", "v0.1.21", "a" * 40)
        gh.assert_not_called()

    def test_draft_without_tag_cannot_use_a_different_target(self):
        self.release = dict(id=123, draft=True, tag_name="v0.1.21", target_commitish="other", assets=[])
        def api(endpoint, **kwargs):
            if "/git/ref/tags/" in endpoint:
                return None
            if endpoint.endswith("/commits/other"):
                return {"sha": "b" * 40}
            return self.api(endpoint, **kwargs)
        with mock.patch.object(publisher.shutil, "which", return_value="gh"), \
             mock.patch.object(publisher, "api", side_effect=api), mock.patch.object(publisher, "gh") as gh:
            with self.assertRaisesRegex(ValueError, "different source"):
                publisher.prepare_release(self.plan, self.notes, "Reviewed title")
        gh.assert_not_called()

    def test_drafts_are_found_by_paginated_listing_then_release_id(self):
        draft = dict(id=456, tag_name="v0.1.21", draft=True)
        first_page = [dict(id=i, tag_name=f"other-{i}") for i in range(100)]
        with mock.patch.object(publisher, "api", side_effect=[first_page, [draft]]) as api:
            self.assertEqual(publisher.find_release("repos/example/project", "v0.1.21"), draft)
        self.assertIn("page=2", api.call_args_list[1].args[0])


if __name__ == "__main__":
    unittest.main()
