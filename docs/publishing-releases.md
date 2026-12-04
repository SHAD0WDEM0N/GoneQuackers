# Publish a Windows test release

Publishing is manual and requires the project owner's explicit go-ahead for each release. Building, committing,
creating a tag, updating notes or running validation does not authorise an upload. No build, CI or scheduled hook
invokes this publisher. The default command only checks and previews local files.

## Prepare and review

Build and playtest the Windows game, then use `tools/package_windows.py` to create the complete player ZIP with
`--source-ref` set to the exact published game-source commit. Keep the versioned filename, for example
`GoneQuackers-windows-x64-v0.1.21.zip`. Write player-facing notes in `releases/v0.1.21.md`, including the supported
ROM requirement, installation, tested behavior and current testing limits. Never include the ROM or player saves.

Preview without authenticating, contacting GitLab or uploading anything:

```sh
python tools/publish_gitlab_release.py --package out/GoneQuackers-windows-x64-v0.1.21.zip --tag v0.1.21
```

Review the version, ZIP hash, source commit and notes. The source commit comes from the verified package metadata,
not the checkout's current branch. Documentation-only `main` is not the game build's source. Existing tags are never
moved or deleted; a conflicting tag is rejected.

## Publish only after approval

The publishing machine needs GitLab CLI (`glab`) authenticated to gitlab.com with project release/package access.
Authentication stays in glab's credential store; do not commit tokens or put them in release notes or chat.
`glab auth login --hostname gitlab.com --web` is a one-time interactive setup where supported by the machine.

After the owner authorises this specific release, run the reviewed command with `--publish`:

```sh
python tools/publish_gitlab_release.py --package out/GoneQuackers-windows-x64-v0.1.21.zip --tag v0.1.21 --publish
```

The command creates the versioned GitLab release/tag at the build's source when absent, uploads the Windows ZIP
and SHA-256 sidecar to the project's Generic Package Registry, downloads and hashes each, and adds release asset
links. It reuses identical package files on retry and refuses different bytes at an existing version. Existing release
notes/title are preserved on retry. The source archive is generated separately by GitLab.

Verify the final Windows download and the project/package visibility for the intended audience. Update the README
and player guide's download links only after the assets are verified. A future release requires a fresh explicit
instruction from the owner; `--publish` is not standing permission.
