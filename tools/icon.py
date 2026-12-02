"""Build native icon sizes from the approved comic duck artwork. Needs Pillow.

Usage: python -I tools/icon.py
The master is icons/duck-master.png, adapted from the launcher's duck medallion.
The original vector concept remains in assets/launcher/duck.svg. This packages
artwork locally; the game never needs an image service or icon tool at runtime.
"""
from pathlib import Path
from PIL import Image


def main():
    icons = Path(__file__).resolve().parents[1] / 'icons'
    with Image.open(icons / 'duck-master.png') as source:
        image = source.convert('RGBA')
    image.resize((512, 512), Image.Resampling.LANCZOS).save(icons / '512.png', optimize=True)
    image.save(icons / 'app.ico', sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
    image.resize((128, 128), Image.Resampling.LANCZOS).save(icons / 'icon.bmp')


if __name__ == '__main__':
    main()
