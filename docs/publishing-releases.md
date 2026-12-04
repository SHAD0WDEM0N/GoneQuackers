# Publish a Windows test release on GitHub

Every release upload/publication requires the owner's explicit go-ahead for that specific release. Building,
committing, creating a tag, changing notes or passing tests is not approval. No build, tag, CI or scheduled hook
invokes this publisher. Its default command is a local preview with no authentication, network access or uploads.

## Prepare and review

Build/playtest the Windows game and create a complete versioned player ZIP with `tools/package_windows.py`.
Set `--source-ref` to the exact published game-source commit, not the current documentation or tooling commit.
Write reviewed player notes in `releases/v0.1.21.md` (using the corresponding version). Never include a ROM or saves.

```sh
python tools/publish_github_release.py --package out/GoneQuackers-windows-x64-v0.1.21.zip --tag v0.1.21
```

The preview validates the ZIP's manifest, hashes, runtime files, source provenance and version. Review its ZIP hash,
source commit and notes. The original v0.1.21 package retains valid pre-migration GitLab provenance; its source commit
is preserved unchanged on GitHub. New packages record the GitHub repository. Existing tags are never moved or deleted.

## Explicit draft preparation

The publishing machine needs authenticated GitHub CLI (`gh`) access to this repository's releases. Use the managed
connection where available, or `gh auth login` for an interactive setup. Do not commit credentials or put them in chat.
Some managed connections permit Git/API operations but lack authentication for `uploads.github.com`. If an upload
returns HTTP 401 there, stop and provide upload-capable gh authentication or an explicitly approved private build
runner with GitHub's job token. Do not treat successful source pushes as proof that binary uploads are authorised.
After approval to upload this version, prepare a private draft prerelease:

```sh
python tools/publish_github_release.py --package out/GoneQuackers-windows-x64-v0.1.21.zip --tag v0.1.21 --prepare-draft
```

The command uploads the ZIP and SHA-256 sidecar, downloads both from GitHub and verifies their bytes. A retry reuses
identical assets and preserves existing notes. Conflicting source tags or different asset bytes stop the process;
there is no overwrite/clobber path. A draft is visible to authorised maintainers, not a public player download.

## Explicit publication

After the owner approves public publication of that exact version, use the reviewed command with `--publish`:

```sh
python tools/publish_github_release.py --package out/GoneQuackers-windows-x64-v0.1.21.zip --tag v0.1.21 --publish
```

It verifies the draft assets again before changing it to a public prerelease. It refuses to modify an already-published
release. Verify the public Windows download and then update the README/player guide's availability wording.
The automatic Source code ZIP/TAR is separate from the Windows player ZIP. A future release needs a fresh explicit
instruction; neither flag grants standing permission. The old GitLab helper remains for historical/manual use only.
