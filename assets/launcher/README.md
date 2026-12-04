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

`theme.ogg` is the project owner's supplied `GoneQuackers-Theme.mp3` (2 December 2026), converted to 48000 Hz
stereo Ogg Vorbis at quality 6 for the existing pinned stb_vorbis decoder. It is supplied separately from the ROM;
no game audio is extracted. Original upload SHA-256:
`eb09b3554e1ce2e39c521a7a3861c4ff54d2cc074248bfd5c7631c5b022dd600`.
Converted asset SHA-256: `26515510a8352965705fc8edded11fd2ff82bd35b24e3690060bd72a7a304841`.
The asset is about 146 seconds long and is streamed/looped by `src/main/launcher_audio.cpp`. The decoder's
MIT/public-domain license remains in RT64's pinned `src/contrib/stb/stb_vorbis.c`; no extra audio DLL is needed.
The supplied music binary is distributed in the Windows bundle. For a source build, copy its
`assets/launcher/theme.ogg` into the same path in the checkout before packaging; the lock file verifies the copy.
