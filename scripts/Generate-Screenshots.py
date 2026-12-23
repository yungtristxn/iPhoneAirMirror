"""Compose the README images from generated UI artwork (development only; Pillow required).

First run: airmirror-lite.exe --ui-artwork <directory>. The controls sit where the
app places them: at the phone's right edge, 80 pixels below its top at 100%. The images
use the 200% artwork, so they stay sharp on high-density displays.
"""

from argparse import ArgumentParser
from pathlib import Path

from PIL import Image

ASSETS = Path(__file__).resolve().parent.parent / "assets/screenshots"
RAIL_TOP = 160


def compose(phone, controls):
    canvas = Image.new("RGBA", (phone.width + controls.width, phone.height))
    canvas.alpha_composite(phone)
    canvas.alpha_composite(controls, (phone.width, RAIL_TOP))
    return canvas.crop(canvas.getbbox())


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("artwork", type=Path, help="Directory written by --ui-artwork")
    artwork = parser.parse_args().artwork
    phone = Image.open(artwork / "startup-idle-200.png").convert("RGBA")
    for source, name in (("volume-200.png", "light.png"), ("dark-volume-200.png", "dark.png")):
        compose(phone, Image.open(artwork / source).convert("RGBA")).save(ASSETS / name, optimize=True)


if __name__ == "__main__":
    main()
