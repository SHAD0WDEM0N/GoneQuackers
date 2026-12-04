# GitHub source provenance

GitHub is the home for source, player documentation, feedback and Windows test downloads.
The original 33 project commits retain their commit IDs, authors, timestamps and trees. All 360 distinct source
blobs and the full parent graph are verified during import. No ROM, generated game code, extracted game data,
player saves or compiled binaries are part of the source tree.

The initial GitHub README commit remains in main's ancestry. Main contains the complete game implementation;
earlier development and documentation states remain on `bootstrap/windows-recomp` and `archive/docs-main`.
The historical `TestRelease` tag retains its original documentation snapshot. The v0.1.21 Windows build corresponds
to `7c88cc997cd64b54d821f1f0c293f65e9d866ea4`, preserved as `v0.1.21`.

The published `TestRelease1` player ZIP has SHA-256
`2a4be02e8196700899c5df759d39335c75c82b1c2d19839dfd360be3322d5b6c` and has been downloaded and verified against
the tested v0.1.21 package. Its notes link to the matching source tag. New builds record GitHub provenance and their
exact source commit in `support/BUILD.json`.

GitHub uses a playtest issue template and source-only Actions checks. Every release upload or publication needs the
owner's explicit go-ahead, including a new draft upload. No scheduled, push-triggered or tag-triggered release upload
or publication is configured. See [manual publishing](publishing-releases.md).
