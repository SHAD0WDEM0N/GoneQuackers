# Comic launcher artwork and fonts

The native launcher adapts the project owner’s supplied `gonequackers_n64_static_recomp_frontend.html`
and reference recording (2 December 2026): blue sky, drifting clouds/gears/stars, comic wordmark,
duck medallion, and blue/gold cards. SVG artwork is bundled locally; no web/CDN connection is used.
`logo.svg` contains Bangers glyph outlines and adapted hat/feather decoration. The launcher code
and adapted vector assets are part of this GPL-3.0 project. This does not grant rights to Disney’s
characters or trademarks.

Bangers, Fredoka, and JetBrains Mono are distributed under their bundled SIL Open Font Licenses.
Exact font URLs, sizes, and SHA-256 digests are pinned in `dependencies.lock.json` to Google Fonts
commit `38f49ace70adb7c6cfa5953562eba3fd59a01cb7`. Run `python tools/bootstrap_assets.py` to hydrate
all launcher fonts. The generated Windows package includes the fonts and these license texts.
