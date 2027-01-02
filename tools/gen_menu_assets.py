#!/usr/bin/env python3
"""Draws launchiine's menu graphics (data/images) in the style of the Wii U Menu.

Everything here is drawn from scratch with simple shapes; no Nintendo files are used.
Textures are 1.5x the 1280x720 layout size, so they stay sharp on a 1080p TV.

    python3 tools/gen_menu_assets.py
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "images")
K = 1.5  # texture pixels per layout pixel
SS = 4   # supersampling for smooth edges


def px(v):
    return int(round(v * K))


def canvas(w, h):
    return Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))


def down(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def rrect_mask(w, h, box, radius):
    """L mask (supersampled size) with a rounded rectangle; box in final pixels."""
    m = Image.new("L", (w * SS, h * SS), 0)
    x0, y0, x1, y1 = [v * SS for v in box]
    ImageDraw.Draw(m).rounded_rectangle((x0, y0, x1, y1), radius=radius * SS, fill=255)
    return m


def vgrad(w, h, top, bottom):
    """RGBA vertical gradient, supersampled size."""
    g = Image.new("RGBA", (1, h * SS))
    for y in range(h * SS):
        t = y / max(1, h * SS - 1)
        g.putpixel((0, y), tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(4)))
    return g.resize((w * SS, h * SS))


def paste_masked(base, layer, mask):
    """layer over base where mask is set (alpha of layer times mask)."""
    a = ImageChops.multiply(layer.getchannel("A"), mask)
    layer = layer.copy()
    layer.putalpha(a)
    return Image.alpha_composite(base, layer)


def shadow(w, h, box, radius, offset, blur, alpha):
    m = rrect_mask(w, h, (box[0] + offset[0], box[1] + offset[1], box[2] + offset[0], box[3] + offset[1]), radius)
    m = m.filter(ImageFilter.GaussianBlur(blur * SS))
    s = Image.new("RGBA", m.size, (60, 70, 70, 0))
    s.putalpha(m.point(lambda v: v * alpha // 255))
    return s


def save(img, name):
    path = os.path.join(OUT, name)
    img.save(path, optimize=True)
    print(name, img.size, os.path.getsize(path), "bytes")


# --------------------------------------------------------------------------------------
# tile: the glass square behind every icon. Layout: 176 px canvas, tile 148, icon area 126.
TILE_CANVAS = 176
TILE = 148
ICON = 126


def tile(rim_top, rim_bottom, body_top, body_bottom, inner_alpha):
    n = px(TILE_CANVAS)
    t0 = (n - px(TILE)) / 2
    box = (t0, t0, n - t0, n - t0)
    r = px(24)
    img = canvas(n, n)
    img = Image.alpha_composite(img, shadow(n, n, box, r, (0, px(3)), px(4), 70))
    # rim: the whole tile
    img = paste_masked(img, vgrad(n, n, rim_top, rim_bottom), rrect_mask(n, n, box, r))
    # body, 3 px inside the rim
    b = px(3)
    body = (box[0] + b, box[1] + b, box[2] - b, box[3] - b)
    img = paste_masked(img, vgrad(n, n, body_top, body_bottom), rrect_mask(n, n, body, r - b))
    # the upper half a bit lighter (the glass reflection), split by a soft line
    upper = rrect_mask(n, n, body, r - b)
    cut = Image.new("L", upper.size, 0)
    ImageDraw.Draw(cut).rectangle((0, 0, upper.size[0], int(n * SS * 0.52)), fill=255)
    upper = ImageChops.multiply(upper, cut.filter(ImageFilter.GaussianBlur(2 * SS)))
    img = paste_masked(img, Image.new("RGBA", upper.size, (255, 255, 255, 60)), upper)
    # icon area: a slightly darker inset ring and a light floor
    i0 = (n - px(ICON)) / 2
    inner = (i0, i0, n - i0, n - i0)
    ring = rrect_mask(n, n, (inner[0] - px(3), inner[1] - px(3), inner[2] + px(3), inner[3] + px(3)), px(14))
    ring = ring.filter(ImageFilter.GaussianBlur(px(2) * SS))
    img = paste_masked(img, Image.new("RGBA", ring.size, (150, 165, 165, 70)), ring)
    img = paste_masked(img, Image.new("RGBA", ring.size, (246, 248, 248, inner_alpha)), rrect_mask(n, n, inner, px(12)))
    # thin light edge all around the top
    edge = rrect_mask(n, n, box, r)
    inside = rrect_mask(n, n, (box[0] + px(1.5), box[1] + px(1.5), box[2] - px(1.5), box[3] - px(1.5)), r)
    edge = ImageChops.subtract(edge, inside)
    img = paste_masked(img, vgrad(n, n, (255, 255, 255, 230), (200, 208, 208, 160)), edge)
    return down(img, n, n)


# --------------------------------------------------------------------------------------
def start_band():
    """The band at the bottom of the selected tile ("Start" / "Open" is written on it by the
    menu). Like the Wii U Menu: the cyan of the frame, slightly see-through so the bottom of
    the icon shows a little, joined to the frame below. Same canvas as tile.png; drawn over
    the icon."""
    n = px(TILE_CANVAS)
    img = canvas(n, n)
    # as wide as the inside of the frame and down to its bottom, so the band's edges fall
    # on the frame (same cyan) and no seam shows next to the icon's edge
    t0 = (n - px(TILE)) / 2 + px(3)
    box = (t0, px(129), n - t0, n - t0)
    m = rrect_mask(n, n, box, px(21))
    # square top corners: only the bottom is rounded, like the tile's inside
    top = Image.new("L", m.size, 0)
    ImageDraw.Draw(top).rectangle((box[0] * SS, box[1] * SS, box[2] * SS, (box[1] + px(22)) * SS), fill=255)
    m = ImageChops.lighter(m, top)
    img = paste_masked(img, vgrad(n, n, (72, 212, 232, 215), (66, 200, 222, 235)), m)
    return down(img, n, n)


def brackets():
    """Cyan corner brackets around the selected tile. Layout canvas 230: brackets on a 204
    square (the tile grown to 178 plus room)."""
    n = px(230)
    img = canvas(n, n)
    s0 = (n - px(204)) / 2
    outer = (s0, s0, n - s0, n - s0)
    th = px(11)
    arm = px(30)
    frame = rrect_mask(n, n, outer, px(16))
    hole = rrect_mask(n, n, (outer[0] + th, outer[1] + th, outer[2] - th, outer[3] - th), px(9))
    frame = ImageChops.subtract(frame, hole)
    keep = Image.new("L", frame.size, 0)
    d = ImageDraw.Draw(keep)
    S = SS
    for cx, cy in ((outer[0], outer[1]), (outer[2], outer[1]), (outer[0], outer[3]), (outer[2], outer[3])):
        x0 = cx if cx == outer[0] else cx - arm
        y0 = cy if cy == outer[1] else cy - arm
        d.rectangle((x0 * S, y0 * S, (x0 + arm) * S, (y0 + arm) * S), fill=255)
    frame = ImageChops.multiply(frame, keep)
    glow = frame.filter(ImageFilter.GaussianBlur(px(5) * SS))
    g = Image.new("RGBA", frame.size, (40, 200, 240, 0))
    g.putalpha(glow.point(lambda v: v * 150 // 255))
    img = Image.alpha_composite(img, g)
    img = paste_masked(img, vgrad(n, n, (60, 214, 240, 255), (0, 170, 215, 255)), frame)
    return down(img, n, n)


# --------------------------------------------------------------------------------------
def arrow():
    """Big white page arrow pointing right. Layout 112 x 200."""
    w, h = px(112), px(200)
    img = canvas(w, h)
    S = SS

    def shape(inset):
        pts = []
        # concave left edge from top to bottom, then the two straight edges to the tip
        top = (px(14) + inset, px(10) + inset * 1.6)
        bottom = (px(14) + inset, h - px(10) - inset * 1.6)
        tip = (w - px(8) - inset * 1.8, h / 2)
        for i in range(41):
            t = i / 40
            x = top[0] + math.sin(t * math.pi) * px(20)
            y = top[1] + (bottom[1] - top[1]) * t
            pts.append((x, y))
        for i in range(1, 21):
            t = i / 20
            pts.append((bottom[0] + (tip[0] - bottom[0]) * t, bottom[1] + (tip[1] - bottom[1]) * t))
        for i in range(1, 20):
            t = i / 20
            pts.append((tip[0] + (top[0] - tip[0]) * t, tip[1] + (top[1] - tip[1]) * t))
        return [(x * S, y * S) for x, y in pts]

    m = Image.new("L", (w * S, h * S), 0)
    ImageDraw.Draw(m).polygon(shape(0), fill=255)
    # round the corners, then a hard edge: the supersampling gives it a clean 1 px smoothing
    m = m.filter(ImageFilter.GaussianBlur(px(2.5) * S)).point(lambda v: 255 if v > 128 else 0)
    sh = m.filter(ImageFilter.GaussianBlur(px(4) * S))
    shl = Image.new("RGBA", m.size, (70, 80, 80, 0))
    shl.putalpha(ImageChops.offset(sh, px(2) * S, px(3) * S).point(lambda v: v * 90 // 255))
    img = Image.alpha_composite(img, shl)
    img = paste_masked(img, Image.new("RGBA", m.size, (205, 210, 210, 255)), m)  # outline
    inner = m.filter(ImageFilter.MinFilter(5))
    img = paste_masked(img, vgrad(w, h, (255, 255, 255, 255), (238, 240, 240, 255)), inner)
    # the crease: below a line from the middle of the left edge to the tip it is greyer
    low = Image.new("L", m.size, 0)
    ImageDraw.Draw(low).polygon([(0, h * 0.56 * S), (w * S, h * 0.47 * S), (w * S, h * S), (0, h * S)], fill=255)
    low = ImageChops.multiply(low.filter(ImageFilter.GaussianBlur(px(2) * S)), inner)
    img = paste_masked(img, vgrad(w, h, (226, 229, 229, 255), (244, 245, 245, 255)), low)
    return down(img, w, h)


# --------------------------------------------------------------------------------------
def dot(wl, hl, radius, color):
    w, h = px(wl), px(hl)
    img = canvas(w, h)
    img = paste_masked(img, vgrad(w, h, color, tuple(max(0, c - 18) if i < 3 else c for i, c in enumerate(color))),
                       rrect_mask(w, h, (0, 0, w - 1, h - 1), radius))
    return down(img, w, h)


# --------------------------------------------------------------------------------------
BUBBLE_H = 96   # layout height of the bubble body (the name bubble of the Wii U Menu)
BUBBLE_PAD = 8  # room for the shadow


def bubble_parts():
    h = px(BUBBLE_H + BUBBLE_PAD)
    r = px(30)
    capw = px(32)

    def part(kind):
        w = capw if kind != "mid" else px(4)
        full_w = capw * 2 + px(40)
        big = canvas(full_w, h)
        box = (0, px(2), full_w - 1, px(BUBBLE_H + 2))
        big = Image.alpha_composite(big, shadow(full_w, h, box, r, (0, px(2)), px(4), 55))
        # slightly see-through glass: a light grey edge, white on top, a bit greyer below
        big = paste_masked(big, Image.new("RGBA", big.size, (205, 212, 212, 235)), rrect_mask(full_w, h, box, r))
        inner = (box[0] + px(1.5), box[1] + px(1.5), box[2] - px(1.5), box[3] - px(1.5))
        big = paste_masked(big, vgrad(full_w, h, (255, 255, 255, 240), (228, 233, 233, 232)), rrect_mask(full_w, h, inner, r - px(1.5)))
        big = down(big, full_w, h)
        if kind == "left":
            return big.crop((0, 0, capw, h))
        if kind == "right":
            return big.crop((full_w - capw, 0, full_w, h))
        mid = full_w // 2
        return big.crop((mid - w // 2, 0, mid - w // 2 + w, h))

    def pointer(up):
        w, ph = px(30), px(18)
        img = canvas(w, ph)
        pts = [(0, 0), (w, 0), (w / 2, ph)] if not up else [(0, ph), (w, ph), (w / 2, 0)]
        ImageDraw.Draw(img).polygon([(x * SS, y * SS) for x, y in pts], fill=(254, 254, 254, 240) if up else (229, 234, 234, 232))
        return down(img, w, ph)

    return part("left"), part("mid"), part("right"), pointer(False), pointer(True)


# --------------------------------------------------------------------------------------
def folder_bar():
    """The bar with the folder's name at the bottom. Layout 646 x 56, drawn as caps + middle."""
    h = px(56 + 6)
    full_w = px(200)
    r = px(26)
    big = canvas(full_w, h)
    box = (0, 0, full_w - 1, px(54))
    big = Image.alpha_composite(big, shadow(full_w, h, box, r, (0, px(2)), px(2), 50))
    big = paste_masked(big, Image.new("RGBA", big.size, (190, 196, 196, 255)), rrect_mask(full_w, h, box, r))
    inner = (px(1.5), px(1.5), full_w - 1 - px(1.5), px(54) - px(1.5))
    big = paste_masked(big, vgrad(full_w, h, (243, 244, 244, 255), (226, 229, 229, 255)), rrect_mask(full_w, h, inner, r - px(1.5)))
    big = down(big, full_w, h)
    cap = px(30)
    return big.crop((0, 0, cap, h)), big.crop((full_w // 2 - 2, 0, full_w // 2 + 2, h)), big.crop((full_w - cap, 0, full_w, h))


def corner_button(flip):
    """The quarter circle in a bottom corner (back button). Layout 150 x 100."""
    w, h = px(150), px(100)
    img = canvas(w, h)
    S = SS
    m = Image.new("L", img.size, 0)
    cx = 0 if not flip else w
    ImageDraw.Draw(m).ellipse(((cx - px(150)) * S, (px(0)) * S, (cx + px(150)) * S, (px(200)) * S), fill=255)
    sh = m.filter(ImageFilter.GaussianBlur(px(4) * S))
    shl = Image.new("RGBA", m.size, (60, 70, 70, 0))
    shl.putalpha(sh.point(lambda v: v * 90 // 255))
    img = Image.alpha_composite(img, shl)
    img = paste_masked(img, vgrad(w, h, (255, 255, 255, 255), (240, 242, 242, 255)), m.filter(ImageFilter.MinFilter(3)))
    return down(img, w, h)


def back_icon():
    """Dark 'back' arrow (a curved arrow pointing left). Layout 64 x 56."""
    w, h = px(64), px(56)
    img = canvas(w, h)
    d = ImageDraw.Draw(img)
    S = SS
    col = (50, 52, 54, 255)
    # the curve: a thick arc on the right, open towards the left
    t = px(9) * S
    d.arc((px(14) * S, px(14) * S, px(56) * S, px(54) * S), start=-90, end=90, fill=col, width=t)
    d.line((px(22) * S, px(14) * S + t // 2, px(35) * S, px(14) * S + t // 2), fill=col, width=t)
    d.line((px(24) * S, px(54) * S - t // 2, px(35) * S, px(54) * S - t // 2), fill=col, width=t)
    # arrow head pointing left at the top end
    d.polygon([(px(4) * S, px(18.5) * S), (px(24) * S, px(4) * S), (px(24) * S, px(33) * S)], fill=col)
    return down(img, w, h)


# --------------------------------------------------------------------------------------
def background():
    """Light grey background with large, soft controller-like shapes (own drawings)."""
    W, H = 1280, 720
    img = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    base = Image.new("RGBA", (1, H))
    for y in range(H):
        t = y / (H - 1)
        c = (int(240 - 6 * t), int(243 - 5 * t), int(242 - 6 * t), 255)
        base.putpixel((0, y), c)
    img = base.resize((W, H))
    shapes = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(shapes)
    grey = (150, 160, 160, 48)
    light = (255, 255, 255, 150)

    def pill(x0, y0, x1, y1, width=10, letter=None):
        d.rounded_rectangle((x0, y0, x1, y1), radius=(y1 - y0) // 2, outline=grey, width=width)
        d.rounded_rectangle((x0 + width, y0 + width, x1 - width, y1 - width), radius=(y1 - y0) // 2 - width, outline=light, width=4)
        if letter == "L":
            cx = (x0 + x1) // 2
            d.line((cx - 12, y0 + 18, cx - 12, y1 - 18), fill=grey, width=9)
            d.line((cx - 12, y1 - 18, cx + 18, y1 - 18), fill=grey, width=9)
        if letter == "R":
            cx = (x0 + x1) // 2
            d.line((cx - 14, y0 + 16, cx - 14, y1 - 16), fill=grey, width=8)
            d.arc((cx - 14, y0 + 16, cx + 16, y0 + 40), start=-90, end=90, fill=grey, width=8)
            d.line((cx, y0 + 40, cx + 16, y1 - 16), fill=grey, width=8)

    def pad(x0, y0, x1, y1):
        d.rounded_rectangle((x0, y0, x1, y1), radius=30, outline=grey, width=12)
        d.rounded_rectangle((x0 + 40, y0 + 25, x1 - 40, y1 - 25), radius=8, outline=grey, width=8)

    def remote(x, y, angle, length=150, thick=26):
        a = math.radians(angle)
        dx, dy = math.cos(a) * length / 2, math.sin(a) * length / 2
        d.line((x - dx, y - dy, x + dx, y + dy), fill=grey, width=thick)
        d.line((x - dx, y - dy, x + dx, y + dy), fill=light, width=thick // 3)

    pill(455, 15, 630, 95, letter="L")
    pill(940, 335, 1065, 395, width=8, letter="R")
    pad(1185, 130, 1330, 240)
    remote(205, 140, -25)
    remote(80, 330, -60, 120, 22)
    remote(310, 420, -55, 130, 22)
    remote(720, 95, 30, 110, 18)
    remote(1180, 600, -35, 140, 20)
    remote(930, 690, 25, 120, 20)
    d.ellipse((-60, 180, 40, 280), outline=grey, width=10)
    shapes = shapes.filter(ImageFilter.GaussianBlur(8))
    img = Image.alpha_composite(img, shapes)
    # a soft white glow from the bottom, like the menu's floor light
    glow = Image.new("L", (W, H), 0)
    ImageDraw.Draw(glow).ellipse((-200, 520, W + 200, H + 380), fill=120)
    glow = glow.filter(ImageFilter.GaussianBlur(60))
    white = Image.new("RGBA", (W, H), (255, 255, 255, 0))
    white.putalpha(glow)
    img = Image.alpha_composite(img, white)
    return img.convert("RGB")


def folder_square():
    """One of the nine little squares of a folder icon, white (tinted in code). 128 px icon
    texture is drawn by the menu; this is only used by the TGA maker as a reference."""
    pass


def generate(suffix=""):
    """All pictures; suffix "_drc" for the GamePad's size (K = 2/3)."""
    def name(n):
        base, ext = os.path.splitext(n)
        return base + suffix + ext

    pass
    save(tile((255, 255, 255, 235), (214, 220, 220, 225), (238, 242, 242, 200), (224, 230, 230, 200), 150), name("tile.png"))
    # the selected tile: the flat cyan frame of the Wii U Menu, a bit darker at the bottom edge
    save(tile((96, 222, 240, 255), (44, 164, 192, 255), (72, 214, 233, 255), (66, 200, 222, 255), 170), name("tileSelected.png"))
    save(brackets(), name("selectionBrackets.png"))
    save(start_band(), name("tileBand.png"))
    a = arrow()
    save(a, name("rightArrow.png"))
    save(a.transpose(Image.FLIP_LEFT_RIGHT), name("leftArrow.png"))
    save(dot(12, 12, 3, (200, 202, 202, 255)), name("pageDot.png"))
    save(dot(26, 18, 5, (255, 255, 255, 255)), name("pageDotActive.png"))
    left, mid, right, pdown, pup = bubble_parts()
    save(left, name("bubbleLeft.png"))
    save(mid, name("bubbleMid.png"))
    save(right, name("bubbleRight.png"))
    save(pdown, name("bubblePointerDown.png"))
    save(pup, name("bubblePointerUp.png"))
    l, m, r = folder_bar()
    save(l, name("folderBarLeft.png"))
    save(m, name("folderBarMid.png"))
    save(r, name("folderBarRight.png"))
    save(corner_button(False), name("cornerButton.png"))
    save(back_icon(), name("backIcon.png"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    generate()
    K = 2.0 / 3.0  # the GamePad: 854 of 1280 layout pixels
    generate("_drc")
    K = 1.5
    bg = background()
    bg.save(os.path.join(OUT, "background.jpg"), quality=92)
    print("background.jpg", os.path.getsize(os.path.join(OUT, "background.jpg")), "bytes")
