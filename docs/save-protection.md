# Desktop save protection

Version 0.1.22 adds a native backup/recovery layer over the game's existing Controller Pak saves. It preserves
the original game data and save points. It does not capture running-game memory or resume arbitrary checkpoints.
Browser builds retain their existing storage synchronization; these native disk features apply to desktop builds.

## Using backups

Return to the launcher and select **Save Backups** (**Saves & Backups** from 0.1.23). The page displays profile names and a
history of snapshots, newest first. Previous/Next Backup changes the selection. Back Up Current Profiles creates
a verified snapshot if the current bytes differ from the newest valid backup; identical files share a snapshot.
Profile creation, naming, deletion and normal Load Game selection remain in the original game menus.

**Restore Selected Backup** asks for confirmation with **Back** selected by default. A restore replaces the
whole Controller Pak, so every profile rolls back together. Return to the main menu, select Start Game and use
Load Game. This does not bypass the game's title, load screens or level progression.

The page works with mouse/keyboard and controller. B/Escape returns to the main menu in one press. Save actions
are unavailable until the game worker has ended, including its normal save shutdown.

## Transfer between builds or PCs

Normal builds already share `%LOCALAPPDATA%\GoinQuackersRecompiled\saves`; replacing the application does not change
that location. Portable mode uses `portable.txt` beside the EXE and stores `saves/` there instead. The page identifies
the active storage mode. **Open Saves Folder** opens that exact folder without exposing the imported ROM's folder.

**Export Saves** copies the complete validated pak into a `.mpk` file chosen with the Windows file picker. It
includes every saved profile, with no ROM, settings or running-game state. The active pak and its managed backup
folder cannot be used as export destinations. Export is refused while a game holds the save lock.

**Import Saves** validates the chosen pak and shows its profile names before confirmation, with Back selected.
It replaces the whole current pak and preserves the displaced bytes in `backups/controllerpak_1/replaced/`, just
like a backup restore. Invalid imports leave the current save unchanged. Imports do not merge individual slots.
After import, start the game and use Load Game. Other PCs need their own complete application and legally obtained ROM.

Export transfers the current profiles. To retain automatic backup history too, privately copy the complete `saves/`
folder with the application closed. Do not distribute a portable application folder containing an imported ROM.

## Storage and recovery

The active file remains `saves/controllerpak_1.mpk` in the application-data or portable folder. Backups live in
`saves/backups/controllerpak_1/`. The ten newest valid snapshots are retained; unchanged writes do not create
consecutive duplicate snapshots. The store protects the
existing save before a session, snapshots new bytes after two seconds without writes, and finishes a pending
snapshot on clean shutdown. Empty paks do not rotate useful profile backups out of the history.

Restore first preserves the displaced bytes in `saves/backups/controllerpak_1/replaced/`. These recovery copies
are not rotated or deleted automatically, even if structurally invalid. Back up the complete `saves/` folder
before moving between machines or reverting builds. Save files are private and must not be included in releases.

If the current file fails validation, starting the game is blocked and the original file remains untouched.
Open Save Backups and explicitly restore a known-good snapshot. Invalid backups are not offered for restore,
but remain on disk. If no valid backup exists, retain a private copy of `saves/` before attempting external recovery;
the launcher does not silently format or replace it. There is no automatic choice that could discard progress.

## Reliability boundaries

- Validation checks sizes, ID copies/checksums, allocation checksums/backups, chains, shared/cyclic pages and orphan
  allocations. It supports the runtime's one-to-62-bank images, including symlinked save targets.
- An exclusive OS lock prevents two game instances, or a restore and a game session, from writing the same target.
- Writes flush a temporary file before replacing the destination. A replacement failure does not remove the old
  destination. The Windows implementation uses `FlushFileBuffers` and `MoveFileExW`; POSIX uses `fsync` and rename.
- Runtime write failures report an error to the game and roll back the corresponding in-memory pak mutation.
- The non-interactive **Saving… / Saved to disk** overlay confirms disk activity. It does not prove level completion,
  validate the meaning of the game's progress payload, pause play or create new game save points.
- Quiet-time snapshots reduce intermediate copies, but do not establish a transaction boundary in the original
  game. The pre-session backup remains useful if a session is interrupted between the game's save operations.
- Backups on the same disk do not protect against disk loss. Long-play testing and earned-stage progress reload
  remain separate requirements, described in [save/load validation](save-load-validation.md).

## Developer checks

`python -m unittest discover -s tests -v` includes a native C++ harness with synthetic pak fixtures. It exercises
structural validation, exact write/readback, deduplication, ten-snapshot rotation, session exclusion, refused live
restores, corruption recovery, displaced-file preservation, corrupt-backup rejection and I/O failure behavior.
POSIX additionally verifies symlink-target preservation. The same harness can be compiled with the Windows
toolchain to exercise native Win32 locking and replacement. Fixtures contain no game-derived data.

The opt-in controller-menu regression covers entering the backup page, safe default focus, manual backup,
restore cancellation and one-press Back in addition to the existing settings and retained-session checks.
