#!/usr/bin/env python3
"""Makes the images of the user picker (own design, in the style of the Wii U Menu's):

- userPanel.png   white panel at the bottom with a curved top edge and a soft shadow
- userTab.png     white tab in the top right corner, rounded on its left side
- userSelect.png  the cyan selection corners of the icon grid without the "Start" band

All at 1.5x (1080p) like the other images. Then make the dark versions with
tools/make_dark_images.py (userPanel.png and userTab.png are in its list).
Needs Pillow (pip install pillow).
"""
import os

from PIL import Image, ImageDraw, ImageFilter

IMAGES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "images")
SS = 2  # supersampling for smooth edges


def panel():
    w, h = 1920, 360
    curve = 70  # the middle is this much higher than the corners
    big = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    shadow = Image.new("L", big.size, 0)
    body = Image.new("L", big.size, 0)
    # a very wide ellipse: its top is the curved edge
    top = 20 * SS
    box = [-w * SS * 0.6, top, w * SS * 1.6, top + curve * SS * 2 + h * SS * 4]
    ImageDraw.Draw(body).ellipse(box, fill=255)
    ImageDraw.Draw(shadow).ellipse([box[0], box[1] - 8 * SS, box[2], box[3]], fill=90)
    shadow = shadow.filter(ImageFilter.GaussianBlur(12 * SS))
    big.paste((120, 130, 140, 255), (0, 0), shadow)
    white = Image.new("RGBA", big.size, (250, 251, 252, 255))
    big.paste(white, (0, 0), body)
    # a light shine along the top edge
    img = big.resize((w, h), Image.LANCZOS)
    img.save(os.path.join(IMAGES, "userPanel.png"), optimize=True)


def tab():
    w, h = 540, 156
    big = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    shadow = Image.new("L", big.size, 0)
    r = 70 * SS
    ImageDraw.Draw(shadow).rounded_rectangle([14 * SS, -r, w * SS + r, h * SS - 14 * SS], r, fill=110)
    shadow = shadow.filter(ImageFilter.GaussianBlur(7 * SS))
    big.paste((110, 120, 130, 255), (0, 0), shadow)
    body = Image.new("L", big.size, 0)
    ImageDraw.Draw(body).rounded_rectangle([10 * SS, -r, w * SS + r, h * SS - 20 * SS], r, fill=255)
    big.paste(Image.new("RGBA", big.size, (250, 251, 252, 255)), (0, 0), body)
    big.resize((w, h), Image.LANCZOS).save(os.path.join(IMAGES, "userTab.png"), optimize=True)


def select():
    img = Image.open(os.path.join(IMAGES, "tileSelectedOverlay.png")).convert("RGBA")
    # clear the "Start" band between the lower corners
    ImageDraw.Draw(img).rectangle([66, 258, 318, 318], fill=(0, 0, 0, 0))
    img.save(os.path.join(IMAGES, "userSelect.png"), optimize=True)


if __name__ == "__main__":
    panel()
    tab()
    select()
