# Windows launcher updates

Version 0.1.23 adds an explicit in-place updater for Windows x64. It updates the application and launcher while
retaining player data. Linux/browser builds keep their existing distribution and update methods.

## Player workflow

1. Install the first updater-capable build by extracting its complete ZIP into a fresh writable folder.
2. Open **Updates → Check for Updates**. The launcher reads this project's public GitHub releases only on request.
3. If a newer Windows build is available, select **Download Update**. Verification completes before installation
   becomes available. A test-release label identifies a GitHub prerelease.
4. Select **Install & Restart**, then confirm. The launcher closes cleanly, replaces the application files, and
   opens the updated launcher. It cannot install during gameplay. Back is selected by default in the confirmation.

No newer release is offered while testing a private build newer than the published version. A source-code ZIP
is not a Windows update. Offline, interrupted or rejected downloads leave the installed files unchanged.
The installer needs write permission in the application folder and does not request administrator elevation.
For a manual update, use a fresh complete ZIP folder; normal application-data saves and settings remain available.

## Where progress stays

The normal default remains `%LOCALAPPDATA%\GoinQuackersRecompiled\saves`. Updating or moving the EXE does not move
that folder. A portable installation has `portable.txt` beside the EXE, with `saves/`, settings and the imported
ROM in that installation. Both modes are supported without automatic migration or profile resets.

The updater replaces only packaged runtime/licence/launcher files and assets. It cannot overwrite `saves/`,
settings JSON, `mods/`, `logs/`, `portable.txt` or imported ROMs. Use **Saves & Backups → Export Saves** for a private
`.mpk` transfer to another PC, or **Open Saves Folder** to copy the complete save/backup history while closed.

## Verification and installation

- Release tags must be `vX.Y.Z`; the asset filename must match. Drafts, older versions and releases without a
  compatible Windows ZIP are ignored. A usable GitHub SHA-256 asset digest is required.
- Requests use HTTPS with normal Windows certificate verification and proxy settings. An explicit `HTTPS_PROXY`
  HTTP CONNECT proxy and `NO_PROXY` are also supported; proxy credentials belong in Windows configuration.
- Redirects remain HTTPS on GitHub's release/CDN hosts. Downloads and expanded archives have bounded sizes.
- ZIP entry paths are restricted to the player-package allowlist. Duplicates, traversal, reserved Windows names,
  symlinks, ROM headers, incomplete runtimes and unexpected files are refused. Every payload hash and Windows x64
  PE header is checked. The project, repository, update schema, version and source revision must match the protocol.
- A copy of the running EXE and its runtime DLLs forms the helper under `.gq-updates/`. It verifies the archive
  again and waits for the launcher process to exit, checking its creation time to avoid PID reuse.
- An installation lock excludes another installer. The installed manifest version is checked again under that
  lock so an older open launcher cannot roll a newer installation back.
- The helper holds the active pak's session lock during replacement, preserving a valid pre-update backup and
  excluding cooperating game/save operations until the application files are consistent again.
- Payloads are staged and flushed before the first application-file replacement. Old files move into `rollback/`;
  completed replacements roll back in reverse order if installation fails. No shell or PowerShell installer runs.

The update work folder is `.gq-updates/<id>/` beside the EXE. It retains the downloaded ZIP, helper, replacement
journals and previous application files. After verifying the new build, old update work folders can be removed
with the application closed. Retained rollback files are application files, separate from save backups.
If an installation is interrupted and the app cannot start, close all instances and privately copy the files
from the corresponding `rollback/` folder back over the installation, or extract a complete verified ZIP into a
fresh folder. Keep application-data and portable player files intact.

## Developer verification

Source tests compile the production file transaction against generated fixture bytes and exercise numeric
version ordering, path confinement, protected player files, reverse rollback, duplicate paths and rejected
preconditions. The save-store harness checks profile export/import, invalid imports and preserved displaced data.
The Windows harness runs the same filesystem code with native locking/replacement APIs.

Read-only EXE diagnostics are `--check-updates`, `--check-update-feed FILE`,
`--check-update-package ZIP SHA256 VERSION`, and `--check-update-download URL SHA256`. Downloads in the last command
are confined to this project's GitHub release URL prefix and checked in memory, without installation.

The controller regression uses an explicitly marked portable folder, private export/import paths and empty or
synthetic release fixtures; it does not contact GitHub. A verified-download fixture also covers Ready navigation
and safe cancellation of Install & Restart. The installer integration driver uses its own process identity and
an isolated Unicode-path installation, holds the old EXE open until exit, and verifies restart plus unchanged
private sentinel saves/settings/ROM/mod files. Its synthetic higher version is a test fixture, not a publication.
Software Vulkan/Wine checks do not establish native Windows GPU, controller or audio performance.

Project release uploads and publication still require the owner's explicit approval for each specific release.
No builds, tags, CI hooks or schedules publish automatically.
