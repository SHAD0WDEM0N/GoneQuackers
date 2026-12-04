# Comic duck app icon

`duck-master.png` is the approved launcher duck concept adapted into a blue/gold
app badge with Image Generation on 2 December 2026. `assets/launcher/duck.svg` is
the original vector medallion supplied in the project owner's HTML reference.
The wordmark remains `assets/launcher/logo.svg`.

Run `python -I tools/icon.py` with Pillow to reproduce `512.png`, `app.ico` and
`icon.bmp`. Windows embeds the ICO through `app.rc`; SDL uses that resource for
the window/taskbar. Linux embeds the BMP. The older `icon.svg` is retained as
historical source artwork and is no longer used by the icon build tool.
