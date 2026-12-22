"""Draws the static clock face (no hands, no label) at the CYD's 320x240.

The approved look comes from spike/render_face.py, previewed and tuned on the
board. Drawing is done at 4x and downsampled for anti-aliasing.
"""

import math
from PIL import Image, ImageDraw, ImageFont

W, H = 320, 240
SS = 4  # supersample factor

# Colors sampled from jr-east-station-clock.png, then tuned on the board.
BEZEL_TOP = (0x2B, 0x30, 0x32)
BEZEL_BOTTOM = (0x17, 0x1A, 0x1D)
FACE_RIM = (0x9C, 0xB2, 0x00)
FACE = (0xD0, 0xEB, 0x01)
INK = (0x16, 0x16, 0x14)
JR_GREEN = (0x00, 0x9A, 0x44)  # Yamanote greens look gray on this panel

# Geometry in screen pixels. Ratios measured from the photo.
CX, CY = W / 2, H / 2 + 1
FACE_BOX = (13, 11, W - 13, H - 11)
FACE_RADIUS = 28
TICK_RX, TICK_RY = 122, 96  # ellipse the tick marks sit on
NUM_RX, NUM_RY = 102, 76  # ellipse the numeral centers sit on
NUM_SIZE = 27

# Charter Bold from macOS (index 3 in Charter.ttc). The face is rendered once
# into assets/face.png and committed, so the font itself is not in the repo.
NUM_FONT = ("/System/Library/Fonts/Supplemental/Charter.ttc", 3)


def ellipse_point(angle_deg, rx, ry):
    """Where a ray from the center at a clock angle (0 = 12 o'clock, clockwise)
    meets the ellipse. Matches how the photo places ticks and numerals."""
    a = math.radians(angle_deg)
    dx, dy = math.sin(a), -math.cos(a)
    t = 1 / math.sqrt((dx / rx) ** 2 + (dy / ry) ** 2)
    return CX + dx * t, CY + dy * t


def s(v):
    return v * SS


def rounded_rect_points(x0, y0, x1, y1, tl=0, tr=0, br=0, bl=0, steps=12):
    """Outline of a rectangle with a separate radius for each corner."""
    pts = []

    def arc(cx, cy, r, a0, a1):
        if r <= 0:
            pts.append((cx, cy))
            return
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))

    arc(x0 + tl, y0 + tl, tl, 180, 270) if tl else pts.append((x0, y0))
    arc(x1 - tr, y0 + tr, tr, 270, 360) if tr else pts.append((x1, y0))
    arc(x1 - br, y1 - br, br, 0, 90) if br else pts.append((x1, y1))
    arc(x0 + bl, y1 - bl, bl, 90, 180) if bl else pts.append((x0, y1))
    return pts


def draw_jr_logo(d, cx, cy, height, fill=JR_GREEN, hole=FACE):
    """JR logo built from shapes traced off the photo.

    Units are photo pixels: the logo is 86 wide and 46 tall. The J's stem is
    also the R's stem, and the R's bowl opens at the bottom left along the
    line of its leg.
    """
    k = height / 46
    ox, oy = cx - 86 * k / 2, cy - 46 * k / 2

    def tx(pts):
        return [(s(ox + x * k), s(oy + y * k)) for x, y in pts]

    def leg_x(y):  # left edge of the R's leg
        return 51 + 0.78 * (y - 19)

    green = [
        rounded_rect_points(0, 18, 45, 46, tl=2, br=12, bl=20),  # J bowl
        rounded_rect_points(33, 0, 45, 30),  # shared stem
        rounded_rect_points(33, 0, 85, 27, tr=11, br=11),  # R bowl
        [(leg_x(15), 15), (leg_x(15) + 14, 15), (leg_x(46) + 14, 46), (leg_x(46), 46)],  # R leg, down to the J's bottom
    ]
    holes = [
        rounded_rect_points(11, 0, 33, 35, br=10, bl=10),  # inside the J
        rounded_rect_points(45, 10, 75, 17, tr=4, br=4),  # inside the R bowl
        [(45, 12), (leg_x(12), 12), (leg_x(46), 46), (45, 46)],  # R opens at bottom left
    ]
    for p in green:
        d.polygon(tx(p), fill=fill)
    for p in holes:
        d.polygon(tx(p), fill=hole)



def draw_face():
    """The static face: bezel, face, ticks, numerals and JR logo."""
    img = Image.new("RGB", (s(W), s(H)))
    d = ImageDraw.Draw(img)

    # Bezel: vertical gradient
    for y in range(s(H)):
        t = y / (s(H) - 1)
        c = tuple(round(a + (b - a) * t) for a, b in zip(BEZEL_TOP, BEZEL_BOTTOM))
        d.line([(0, y), (s(W), y)], fill=c)

    # Face with a darker rim
    x0, y0, x1, y1 = FACE_BOX
    d.rounded_rectangle([s(x0), s(y0), s(x1), s(y1)], radius=s(FACE_RADIUS), fill=FACE_RIM)
    d.rounded_rectangle(
        [s(x0 + 2.5), s(y0 + 2.5), s(x1 - 2.5), s(y1 - 2.5)],
        radius=s(FACE_RADIUS - 2.5),
        fill=FACE,
    )

    # Minute ticks: thin radial dashes; hour ticks: small squares
    for i in range(60):
        ang = i * 6
        if i % 5 == 0:
            px, py = ellipse_point(ang, TICK_RX, TICK_RY)
            half = 3.0
            sq = [(-half, -half), (half, -half), (half, half), (-half, half)]
            a = math.radians(ang)
            ca, sa = math.cos(a), math.sin(a)
            pts = [(s(px + x * ca - y * sa), s(py + x * sa + y * ca)) for x, y in sq]
            d.polygon(pts, fill=INK)
        else:
            ox, oy = ellipse_point(ang, TICK_RX + 2.5, TICK_RY + 2.5)
            ix, iy = ellipse_point(ang, TICK_RX - 2.5, TICK_RY - 2.5)
            d.line([(s(ix), s(iy)), (s(ox), s(oy))], fill=INK, width=round(s(1.3)))

    # Numerals
    num_font = ImageFont.truetype(NUM_FONT[0], s(NUM_SIZE), index=NUM_FONT[1])
    for n in range(1, 13):
        px, py = ellipse_point(n * 30, NUM_RX, NUM_RY)
        d.text((s(px), s(py)), str(n), font=num_font, fill=INK, anchor="mm")

    draw_jr_logo(d, CX, CY - 42, 19)
    return img.resize((W, H), Image.LANCZOS)
