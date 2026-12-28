#!/usr/bin/env python3
"""Makes the dark theme images (data/images/dark_*.png) from the light ones.

The light theme is mostly white/grey glass with dark grey symbols. The dark versions turn
the grey tones around (white surfaces become dark grey, dark symbols become light) and keep
the colored parts (the cyan and blue of the selection and the swap arrows) as they are.
Images that already look right on a dark background (arrows, pointers, colored badges,
the dark dialog header) have no dark version; the menu then uses the light one.

Run it again after changing one of the light images:  python3 tools/make_dark_images.py
Needs Pillow (pip install pillow).
"""
import colorsys
import os
import sys

from PIL import Image

IMAGES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "images")

#! name -> (darkest, range): a grey value v becomes darkest + (255 - v) * range
DARK = {
    "background.png": (16, 0.85),
    "tile.png": (30, 0.80),
    "iconEmpty.png": (30, 0.80),
    "noGameIcon.png": (30, 0.80),
    "bubbleLeft.png": (34, 0.80),
    "bubbleMid.png": (34, 0.80),
    "bubbleRight.png": (34, 0.80),
    "bubblePointerDown.png": (34, 0.80),
    "bubblePointerUp.png": (34, 0.80),
    "dialogMid.png": (36, 0.80),
    "dialogRow.png": (36, 0.80),
    "dialogBottom.png": (36, 0.80),
    "folderBar.png": (34, 0.80),
    "folderBack.png": (34, 0.80),
    "folderWrench.png": (34, 0.80),
    "swapButton.png": (34, 0.80),
    "swapTvCorner.png": (34, 0.80),
    "userFrame.png": (34, 0.80),
    "userPanel.png": (34, 0.80),
    "userTab.png": (34, 0.80),
    "buttonBadge.png": (34, 0.80),
    "settingsButton.png": (34, 0.80),
}


def convert(src, dst, darkest, span):
    image = Image.open(src).convert("RGBA")
    pixels = image.load()
    for y in range(image.height):
        for x in range(image.width):
            r, g, b, a = pixels[x, y]
            if a == 0:
                continue
            h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
            grey = darkest + (255 - (r * 0.299 + g * 0.587 + b * 0.114)) * span
            #! colored pixels keep their color, the edges between both blend smoothly
            keep = min(1.0, max(0.0, (s * v - 0.12) / 0.25))
            out = [c * keep + grey * (1.0 - keep) for c in (r, g, b)]
            pixels[x, y] = tuple(int(round(min(255.0, max(0.0, c)))) for c in out) + (a,)
    image.save(dst, optimize=True)


def main():
    for name, (darkest, span) in DARK.items():
        src = os.path.join(IMAGES, name)
        if not os.path.exists(src):
            print("missing", name, file=sys.stderr)
            continue
        convert(src, os.path.join(IMAGES, "dark_" + name), darkest, span)
        print("dark_" + name)


if __name__ == "__main__":
    main()
