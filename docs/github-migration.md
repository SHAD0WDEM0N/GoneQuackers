# GitHub migration provenance

GitHub is the primary home for source, player documentation, feedback and Windows test downloads.
The migration preserves all 33 pre-migration GitLab commits with their original commit IDs, authors, timestamps and trees.
All 360 distinct source blobs and the full reachable tree/parent graph are verified before import. No ROM,
generated game code, extracted game data, player saves or compiled binaries are part of the source migration.

The initial GitHub README commit is retained in main's ancestry. Main contains the complete game source from
GitLab's `bootstrap/windows-recomp` at `1dc6c686d9820b5b26700346592d637c814536b3`, plus GitHub documentation,
validation and manual publishing adaptations. The original development branch remains `bootstrap/windows-recomp`.
GitLab's documentation-only main at `e452ff49d67a3ab1ce5464e78e1ff322ea0fad85` remains `archive/gitlab-main`.
The legacy `TestRelease` tag retains its original documentation commit; it is not the Windows build's source tag.

The v0.1.21 Windows EXE was built from `7c88cc997cd64b54d821f1f0c293f65e9d866ea4`, preserved as `v0.1.21`.
The existing verified player ZIP is unchanged (SHA-256
`2a4be02e8196700899c5df759d39335c75c82b1c2d19839dfd360be3322d5b6c`). Its BUILD.json records the original GitLab
repository and that exact source commit, which is now also available on GitHub. New packages record GitHub provenance.

GitLab remains intact as historical context, including its draft merge request and source-check pipelines. That merge
request is not silently merged or deleted. GitHub uses a native playtest issue template and source-only Actions checks;
its publishing helper is manual. There is no scheduled, push-triggered or tag-triggered release upload/publication.
Each release needs the owner's explicit go-ahead, including a new draft upload. See [publishing releases](publishing-releases.md).

The existing published `TestRelease1` is retained. Its `GoneQuackers-windows-x64.zip` download has been downloaded
and verified against the exact tested v0.1.21 ZIP hash above. Its original tag is preserved; the release notes link
to the correct `v0.1.21` source tag for rebuilding. Only the migration's empty temporary draft is removed.
