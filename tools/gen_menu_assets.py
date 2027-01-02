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
    # the floating controller pieces are drawn by the menu (bg*.png), moving
    # a soft white glow from the bottom, like the menu's floor light
    glow = Image.new("L", (W, H), 0)
    ImageDraw.Draw(glow).ellipse((-200, 520, W + 200, H + 380), fill=120)
    glow = glow.filter(ImageFilter.GaussianBlur(60))
    white = Image.new("RGBA", (W, H), (255, 255, 255, 0))
    white.putalpha(glow)
    img = Image.alpha_composite(img, white)
    return img.convert("RGB")


# --------------------------------------------------------------------------------------
BG_KINDS = ["coinA", "coinB", "coinX", "coin2", "pillL", "pillR", "home", "gamepad", "remote",
            "dpad", "globe", "bubble", "bubbleLines", "wrench", "hand", "back", "diamondX", "bag",
            "screen", "at"]
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def bg_shape(kind, n):
    """Top face of a background piece: an L mask of n x n (own drawings of the menu's
    button and icon symbols)."""
    from PIL import ImageFont
    m = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(m)
    c = n / 2
    u = n / 100.0

    def letter(ch, size, fill=0, dy=0):
        f = ImageFont.truetype(BOLD, int(size * u))
        d.text((c, c + dy * u), ch, font=f, fill=fill, anchor="mm")

    if kind.startswith("coin"):
        d.ellipse((c - 44 * u, c - 44 * u, c + 44 * u, c + 44 * u), fill=255)
        d.ellipse((c - 34 * u, c - 34 * u, c + 34 * u, c + 34 * u), fill=0)
        d.ellipse((c - 28 * u, c - 28 * u, c + 28 * u, c + 28 * u), fill=255)
        letter(kind[4:], 46)
    elif kind.startswith("pill"):
        d.rounded_rectangle((c - 46 * u, c - 26 * u, c + 46 * u, c + 26 * u), radius=26 * u, fill=255)
        d.rounded_rectangle((c - 36 * u, c - 17 * u, c + 36 * u, c + 17 * u), radius=17 * u, fill=0)
        f = ImageFont.truetype(BOLD, int(30 * u))
        d.text((c, c), kind[4:], font=f, fill=255, anchor="mm")
    elif kind == "home":
        d.polygon([(c, c - 40 * u), (c + 42 * u, c), (c + 30 * u, c), (c + 30 * u, c + 36 * u), (c - 30 * u, c + 36 * u), (c - 30 * u, c), (c - 42 * u, c)], fill=255)
        d.rectangle((c - 9 * u, c + 8 * u, c + 9 * u, c + 36 * u), fill=0)
    elif kind == "gamepad":
        d.rounded_rectangle((c - 48 * u, c - 28 * u, c + 48 * u, c + 28 * u), radius=20 * u, fill=255)
        d.rounded_rectangle((c - 24 * u, c - 17 * u, c + 24 * u, c + 17 * u), radius=3 * u, fill=0)
        for x in (-38, 38):
            d.ellipse((c + (x - 5) * u, c - 14 * u, c + (x + 5) * u, c - 4 * u), fill=0)
    elif kind == "remote":
        d.rounded_rectangle((c - 12 * u, c - 48 * u, c + 12 * u, c + 48 * u), radius=10 * u, fill=255)
        d.rectangle((c - 5 * u, c - 38 * u, c + 5 * u, c - 28 * u), fill=0)
        for y in (-12, 10, 22, 34):
            d.ellipse((c - 3 * u, c + (y - 3) * u, c + 3 * u, c + (y + 3) * u), fill=0)
    elif kind == "dpad":
        d.rounded_rectangle((c - 44 * u, c - 15 * u, c + 44 * u, c + 15 * u), radius=5 * u, fill=255)
        d.rounded_rectangle((c - 15 * u, c - 44 * u, c + 15 * u, c + 44 * u), radius=5 * u, fill=255)
        d.rounded_rectangle((c - 36 * u, c - 7 * u, c + 36 * u, c + 7 * u), radius=2 * u, fill=0)
        d.rounded_rectangle((c - 7 * u, c - 36 * u, c + 7 * u, c + 36 * u), radius=2 * u, fill=0)
        d.rectangle((c - 5 * u, c - 5 * u, c + 5 * u, c + 5 * u), fill=255)
    elif kind == "globe":
        d.ellipse((c - 44 * u, c - 44 * u, c + 44 * u, c + 44 * u), fill=255)
        d.ellipse((c - 36 * u, c - 36 * u, c + 36 * u, c + 36 * u), fill=0)
        d.polygon([(c - 28 * u, c - 18 * u), (c - 4 * u, c - 30 * u), (c + 6 * u, c - 12 * u), (c - 10 * u, c + 4 * u), (c - 26 * u, c)], fill=255)
        d.polygon([(c + 8 * u, c + 2 * u), (c + 30 * u, c - 6 * u), (c + 26 * u, c + 22 * u), (c + 6 * u, c + 30 * u)], fill=255)
    elif kind == "bubble":
        d.ellipse((c - 44 * u, c - 32 * u, c + 44 * u, c + 28 * u), fill=255)
        d.polygon([(c - 10 * u, c + 20 * u), (c + 8 * u, c + 20 * u), (c - 14 * u, c + 40 * u)], fill=255)
    elif kind == "bubbleLines":
        d.rounded_rectangle((c - 44 * u, c - 32 * u, c + 44 * u, c + 26 * u), radius=12 * u, fill=255)
        d.polygon([(c - 8 * u, c + 20 * u), (c + 10 * u, c + 20 * u), (c, c + 40 * u)], fill=255)
        d.rounded_rectangle((c - 34 * u, c - 22 * u, c + 34 * u, c + 16 * u), radius=5 * u, fill=0)
        for y in (-13, -3, 7):
            d.rectangle((c - 26 * u, c + (y - 2.5) * u, c + 26 * u, c + (y + 2.5) * u), fill=255)
    elif kind == "wrench":
        d.line((c - 38 * u, c + 20 * u, c + 14 * u, c - 6 * u), fill=255, width=int(18 * u))
        d.ellipse((c + 2 * u, c - 36 * u, c + 46 * u, c + 8 * u), fill=255)
        d.polygon([(c + 20 * u, c - 14 * u), (c + 50 * u, c - 40 * u), (c + 50 * u, c - 6 * u)], fill=0)
        d.ellipse((c - 44 * u, c + 14 * u, c - 32 * u, c + 26 * u), fill=0)
    elif kind == "hand":
        d.rounded_rectangle((c - 26 * u, c - 4 * u, c + 30 * u, c + 42 * u), radius=12 * u, fill=255)
        d.rounded_rectangle((c - 26 * u, c - 46 * u, c - 8 * u, c + 10 * u), radius=9 * u, fill=255)
        for x in (-4, 10, 24):
            d.line((c + x * u, c + 2 * u, c + x * u, c + 18 * u), fill=0, width=int(3 * u))
    elif kind == "back":
        d.arc((c - 30 * u, c - 30 * u, c + 40 * u, c + 40 * u), start=-100, end=110, fill=255, width=int(16 * u))
        d.polygon([(c - 46 * u, c - 22 * u), (c - 6 * u, c - 46 * u), (c - 6 * u, c + 2 * u)], fill=255)
        d.line((c - 12 * u, c + 32 * u, c + 8 * u, c + 36 * u), fill=255, width=int(16 * u))
    elif kind == "diamondX":
        d.polygon([(c, c - 46 * u), (c + 46 * u, c), (c, c + 46 * u), (c - 46 * u, c)], fill=255)
        letter("X", 44)
    elif kind == "bag":
        d.polygon([(c - 34 * u, c - 16 * u), (c + 34 * u, c - 16 * u), (c + 40 * u, c + 42 * u), (c - 40 * u, c + 42 * u)], fill=255)
        d.arc((c - 18 * u, c - 44 * u, c + 18 * u, c - 4 * u), start=180, end=360, fill=255, width=int(8 * u))
    elif kind == "screen":
        d.rounded_rectangle((c - 42 * u, c - 32 * u, c + 42 * u, c + 22 * u), radius=6 * u, fill=255)
        d.rectangle((c - 32 * u, c - 23 * u, c + 32 * u, c + 13 * u), fill=0)
        d.rectangle((c - 6 * u, c + 22 * u, c + 6 * u, c + 34 * u), fill=255)
        d.rounded_rectangle((c - 22 * u, c + 32 * u, c + 22 * u, c + 40 * u), radius=3 * u, fill=255)
    elif kind == "at":
        d.ellipse((c - 44 * u, c - 44 * u, c + 44 * u, c + 44 * u), fill=255)
        letter("@", 60)
    return m


def bg_object(kind, tilt=0.62, yaw=0.0):
    """A white piece from the menu's background: the symbol as a thick white plate seen from
    above at an angle (its side a light grey), soft shading, slightly out of focus."""
    N = px(120)
    S = SS
    big = N * S
    top = bg_shape(kind, int(big * 0.78))
    top = top.rotate(yaw, resample=Image.BICUBIC, expand=False)
    # seen at an angle: the face is shorter, and the plate's thickness shows below it
    face = top.resize((top.width, max(1, int(top.height * tilt))), Image.LANCZOS)
    canvas_l = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    ox = (big - face.width) // 2
    oy = (big - face.height) // 2 - int(big * 0.03)
    thick = int(big * 0.07)
    side = Image.new("RGBA", face.size, (196, 204, 207, 255))
    for k in range(thick, 0, -1):
        shade = 196 - int(18 * k / thick)
        side = Image.new("RGBA", face.size, (shade, shade + 6, shade + 9, 255))
        side.putalpha(face)
        canvas_l.alpha_composite(side, (ox, oy + k))
    # the face: white, a little grey towards the far edge and where it meets its hollows
    facergb = vgrad(N, N, (236, 240, 242, 255), (255, 255, 255, 255)).crop((0, 0, face.width, face.height))
    ao = ImageChops.subtract(face, face.filter(ImageFilter.MinFilter(int(big * 0.012) * 2 + 1)))
    ao = ao.filter(ImageFilter.GaussianBlur(big * 0.01))
    shade = Image.new("RGBA", face.size, (175, 185, 190, 0))
    shade.putalpha(ImageChops.multiply(ao, face).point(lambda v: v * 120 // 255))
    facergb.putalpha(face)
    facergb = Image.alpha_composite(facergb, shade)
    canvas_l.alpha_composite(facergb, (ox, oy))
    canvas_l = canvas_l.filter(ImageFilter.GaussianBlur(px(1.2) * S))  # out of focus
    return down(canvas_l, N, N)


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
    import random
    rnd = random.Random(7)
    for kind in BG_KINDS:
        save(bg_object(kind, tilt=rnd.uniform(0.5, 0.8), yaw=rnd.uniform(-35, 35)), name("bg_" + kind + ".png"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    generate()
    K = 2.0 / 3.0  # the GamePad: 854 of 1280 layout pixels
    generate("_drc")
    K = 1.5
    bg = background()
    bg.save(os.path.join(OUT, "background.jpg"), quality=92)
    print("background.jpg", os.path.getsize(os.path.join(OUT, "background.jpg")), "bytes")
