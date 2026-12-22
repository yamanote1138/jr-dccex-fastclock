# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow"]
# ///
"""Throwaway spike: preview the clock face at the CYD's 320x240 resolution.

Draws with the same primitives the firmware will use (filled polygons,
rounded rectangles, circles, text). Renders at 4x and downsamples to get
anti-aliasing similar to what LovyanGFX's smooth drawing gives on device.

Usage: uv run spike/render_face.py
"""

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W, H = 320, 240
SS = 4  # supersample factor

# Colors sampled from jr-east-station-clock.png
BEZEL_TOP = (0x2B, 0x30, 0x32)  # 0.40 of the first gray, chosen on the board
BEZEL_BOTTOM = (0x17, 0x1A, 0x1D)
FACE_RIM = (0x9C, 0xB2, 0x00)
FACE = (0xD0, 0xEB, 0x01)
INK = (0x16, 0x16, 0x14)
JR_GREEN = (0x00, 0x9A, 0x44)
CAP = (0xC8, 0xCC, 0xD0)
CAP_EDGE = (0x70, 0x74, 0x78)

# Geometry in screen pixels (320x240). Ratios measured from the photo.
CX, CY = W / 2, H / 2 + 1
FACE_BOX = (13, 11, W - 13, H - 11)
FACE_RADIUS = 28
TICK_RX, TICK_RY = 122, 96  # ellipse the tick marks sit on
NUM_RX, NUM_RY = 102, 76  # ellipse the numeral centers sit on
NUM_SIZE = 27

# Numeral font candidates: (path, ttc index, variable-font weight or None).
# Charter Black is the closest match on this Mac to the photo's numerals but
# is not openly licensed. Charter Bold has a free Bitstream release. Besley
# is an OFL Clarendon revival from Google Fonts.
FONTS = Path(__file__).parent / "fonts"
NUM_FONTS = {
    "charter_black": ("/System/Library/Fonts/Supplemental/Charter.ttc", 5, None),
    "charter_bold": ("/System/Library/Fonts/Supplemental/Charter.ttc", 3, None),
    "besley_800": (str(FONTS / "besley" / "Besley[wght].ttf"), 0, 800),
    "besley_900": (str(FONTS / "besley" / "Besley[wght].ttf"), 0, 900),
}
FONT_NUM = NUM_FONTS["charter_bold"]
FONT_LABEL = ("/System/Library/Fonts/Supplemental/Arial Bold.ttf", 0, None)

OUT = Path(__file__).parent / "out"


def font(spec, size):
    path, index, weight = spec
    f = ImageFont.truetype(path, size, index=index)
    if weight is not None:
        f.set_variation_by_axes([weight])
    return f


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


def rotated_poly(points, angle_deg):
    """Rotate (x, y) points given relative to the center with y pointing at 12."""
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    out = []
    for x, y in points:
        rx = x * ca + y * sa
        ry = x * sa - y * ca
        out.append((s(CX + rx), s(CY + ry)))
    return out


def hand(draw, angle, length, tail, base_w, tip_w, color, tip_round=0.0):
    """Tapered hand. tip_round rounds the two tip corners (0..1 of half the tip width)."""
    r = tip_round * tip_w / 2
    pts = [(-base_w / 2, -tail), (base_w / 2, -tail)]
    if r > 0:
        # right tip corner, then left, as small arcs
        for cx_, a0, a1 in ((tip_w / 2 - r, 0, 90), (-tip_w / 2 + r, 90, 180)):
            for i in range(9):
                a = math.radians(a0 + (a1 - a0) * i / 8)
                pts.append((cx_ + r * math.cos(a), length - r + r * math.sin(a)))
    else:
        pts += [(tip_w / 2, length), (-tip_w / 2, length)]
    draw.polygon(rotated_poly(pts, angle), fill=color)


def draw_face(hh, mm, ss, label, num_spec=None, hands=True, logo=True):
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
    num_font = font(num_spec or FONT_NUM, s(NUM_SIZE))
    for n in range(1, 13):
        px, py = ellipse_point(n * 30, NUM_RX, NUM_RY)
        d.text((s(px), s(py)), str(n), font=num_font, fill=INK, anchor="mm")

    # Logo and status label
    if logo:
        draw_jr_logo(d, CX, CY - 42, 19)
    if label:
        d.text((s(CX), s(CY + 36)), label, font=font(FONT_LABEL, s(9)), fill=INK, anchor="mm")

    if not hands:
        return img.resize((W, H), Image.LANCZOS)

    # Hands
    sec = ss
    minute = mm + sec / 60
    hour = (hh % 12) + minute / 60
    hand(d, hour * 30, length=60, tail=23, base_w=12, tip_w=9, color=INK, tip_round=0.45)
    hand(d, minute * 6, length=92, tail=29, base_w=9.5, tip_w=5.5, color=INK, tip_round=0.45)
    if label != "STOPPED":
        hand(d, sec * 6, length=94, tail=33, base_w=1.4, tip_w=1.2, color=INK)
        hand(d, sec * 6, length=-14, tail=33, base_w=3.2, tip_w=3.2, color=INK)

    # Center cap
    r = 5.5
    d.ellipse([s(CX - r), s(CY - r), s(CX + r), s(CY + r)], fill=CAP_EDGE)
    r = 4.5
    d.ellipse([s(CX - r), s(CY - r), s(CX + r), s(CY + r)], fill=CAP)

    return img.resize((W, H), Image.LANCZOS)


def _c_array(ctype, name, vals, fmt, per_line):
    lines = [", ".join(fmt.format(v) for v in vals[i:i + per_line]) for i in range(0, len(vals), per_line)]
    return f"const {ctype} {name}[] = {{\n  " + ",\n  ".join(lines) + "\n};\n"


def export_face_header(path):
    """Write C arrays for the teaser: the static face without hands, label or
    logo (RGB565), the logo as an alpha mask, and a per-pixel bezel weight.
    The board paints the logo and darkens the bezel itself, so both can be
    tuned live."""
    img = draw_face(0, 0, 0, "", hands=False, logo=False)
    px = img.load()
    face = []
    for y in range(H):
        for x in range(W):
            r, g, b = px[x, y]
            face.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))

    mask = Image.new("L", (s(W), s(H)), 0)
    draw_jr_logo(ImageDraw.Draw(mask), CX, CY - 42, 19, fill=255, hole=0)
    mask = mask.resize((W, H), Image.BOX)
    lx0, ly0, lx1, ly1 = mask.getbbox()
    logo = list(mask.crop((lx0, ly0, lx1, ly1)).tobytes())

    bez = Image.new("L", (s(W), s(H)), 255)
    x0, y0, x1, y1 = FACE_BOX
    ImageDraw.Draw(bez).rounded_rectangle([s(x0), s(y0), s(x1), s(y1)], radius=s(FACE_RADIUS), fill=0)
    bezel = list(bez.resize((W, H), Image.BOX).tobytes())

    path.write_text(
        "// Generated by spike/render_face.py. Do not edit.\n"
        "#pragma once\n#include <stdint.h>\n\n"
        f"constexpr int FACE_W = {W};\nconstexpr int FACE_H = {H};\n"
        f"constexpr float FACE_CX = {CX}f;\nconstexpr float FACE_CY = {CY}f;\n"
        f"constexpr int LOGO_X = {lx0};\nconstexpr int LOGO_Y = {ly0};\n"
        f"constexpr int LOGO_W = {lx1 - lx0};\nconstexpr int LOGO_H = {ly1 - ly0};\n\n"
        + _c_array("uint16_t", "FACE_RGB565", face, "0x{:04X}", 16) + "\n"
        + "// 0 = transparent, 255 = solid logo\n" + _c_array("uint8_t", "LOGO_ALPHA", logo, "{}", 32) + "\n"
        + "// 255 = fully bezel, 0 = fully face\n" + _c_array("uint8_t", "BEZEL_WEIGHT", bezel, "{}", 32)
    )


def main():
    import sys
    if len(sys.argv) == 3 and sys.argv[1] == "--export-header":
        export_face_header(Path(sys.argv[2]))
        print(f"wrote {sys.argv[2]}")
        return
    OUT.mkdir(exist_ok=True)
    cases = [
        ("photo_match", (12, 53, 23), ""),  # same time as the photo
        ("fast_x4", (6, 15, 42), "FAST ×4"),
        ("stopped", (10, 9, 0), "STOPPED"),
        ("real", (3, 40, 8), "REAL"),
    ]
    frames = []
    for name, (hh, mm, ss), label in cases:
        img = draw_face(hh, mm, ss, label)
        img.save(OUT / f"{name}.png")
        img.resize((W * 3, H * 3), Image.NEAREST).save(OUT / f"{name}_3x.png")
        frames.append(img)

    # 2x2 contact sheet at 2x so the pixels are visible
    sheet = Image.new("RGB", (W * 4 + 12, H * 4 + 12), (40, 40, 40))
    for i, f in enumerate(frames):
        big = f.resize((W * 2, H * 2), Image.NEAREST)
        sheet.paste(big, ((i % 2) * (W * 2 + 12), (i // 2) * (H * 2 + 12)))
    sheet.save(OUT / "contact_sheet.png")

    # Font candidates: full face at the photo's time, plus a numeral strip
    im = Image.open(Path(__file__).parent.parent / "jr-east-station-clock.png").convert("RGB")
    photo_strip = im.crop((180, 95, 720, 175))
    for key, spec in NUM_FONTS.items():
        draw_face(12, 53, 23, "", spec).save(OUT / f"font_{key}.png")
        strip = Image.new("RGB", photo_strip.size, FACE)
        sd = ImageDraw.Draw(strip)
        f = font(spec, 64)
        for text, x in (("11", 135), ("12", 270), ("1", 380), ("10", 45), ("2", 500)):
            sd.text((x, 52), text, font=f, fill=INK, anchor="mm")
        strip.save(OUT / f"strip_{key}.png")
    photo_strip.save(OUT / "strip_photo.png")

    # Logo check: big render next to the photo crop
    logo = Image.new("RGB", (s(120), s(60)), FACE)
    ld = ImageDraw.Draw(logo)
    global CX, CY
    saved = CX, CY
    CX, CY = 60, 30
    draw_jr_logo(ld, CX, CY, 46)
    CX, CY = saved
    logo.resize((480, 240), Image.LANCZOS).save(OUT / "logo_check.png")
    print(f"wrote {OUT}")


if __name__ == "__main__":
    main()
