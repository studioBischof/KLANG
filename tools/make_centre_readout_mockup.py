from PIL import Image, ImageDraw, ImageFont
import math

S = 4  # zoom factor of the design-pixel mockup
BG = (172, 47, 37, 255)        # Film heroPanel #AC2F25
INK = (245, 242, 237, 255)     # Film textPrimary #F5F2ED
DIM = (245, 242, 237, 170)
FONT_CAPTION = r'C:\Users\bjoern\Documents\OpenCode\KLANG\resources\fonts\IBMPlexSans-Medium.ttf'
FONT_VALUE = r'C:\Users\bjoern\Documents\OpenCode\KLANG\resources\fonts\ChakraPetch-SemiBold.ttf'
FONT_HEADER = r'C:\Users\bjoern\Documents\OpenCode\KLANG\resources\fonts\IBMPlexSans-SemiBold.ttf'
FONT_SUB = r'C:\Users\bjoern\Documents\OpenCode\KLANG\resources\fonts\IBMPlexSans-Regular.ttf'
start_angle = math.radians(216.0)
end_angle = math.radians(504.0)


def pt(cx, cy, r, a):
    return (cx + math.sin(a) * r, cy - math.cos(a) * r)


def annular_sector_fill(draw, cx, cy, r_out, r_in, a0, a1, colour):
    steps = max(8, int(abs(a1 - a0) / math.radians(2.0)))
    pts = [pt(cx, cy, r_out, a0 + (a1 - a0) * i / steps) for i in range(steps + 1)]
    pts += [pt(cx, cy, r_in, a0 + (a1 - a0) * i / steps) for i in range(steps, -1, -1)]
    draw.polygon(pts, fill=colour)


def draw_knob(draw, cx, cy, value_text, value_prop, *, inner_factor, outer_factor,
              value_font_px, caption):
    diameter = 42.0
    R = diameter * 0.5 - 0.5
    cx *= S
    cy *= S
    R *= S

    rim_w = 1.5 * S
    rim_col = (245, 242, 237, int(255 * 0.62))
    annular_sector_fill(draw, cx, cy, R + rim_w / 2, R - rim_w / 2,
                        start_angle, end_angle, rim_col)

    arc_w = 3.2 * S
    angle = start_angle + value_prop * (end_angle - start_angle)
    if value_prop > 0.001:
        annular_sector_fill(draw, cx, cy, R + arc_w / 2, R - arc_w / 2,
                            start_angle, angle, INK)

    dirv = (math.sin(angle), -math.cos(angle))
    r0 = R * inner_factor - 1.0 * S
    r1 = R * outer_factor - 1.0 * S
    p0 = (cx + dirv[0] * r0, cy + dirv[1] * r0)
    p1 = (cx + dirv[0] * r1, cy + dirv[1] * r1)
    marker_w = 2.4 * S
    draw.line([p0, p1], fill=INK, width=int(round(marker_w)))
    for p in (p0, p1):
        rr = marker_w / 2
        draw.ellipse([p[0] - rr, p[1] - rr, p[0] + rr, p[1] + rr], fill=INK)

    f = ImageFont.truetype(FONT_VALUE, int(round(value_font_px * S)))
    bbox = draw.textbbox((0, 0), value_text, font=f, anchor='ls')
    ty = cy - 1.0 * S - (bbox[1] + bbox[3]) / 2.0
    tx = cx - (bbox[0] + bbox[2]) / 2.0
    draw.text((tx, ty), value_text, font=f, fill=INK, anchor='ls')

    fc = ImageFont.truetype(FONT_CAPTION, int(round(13 * S)))
    cap_y = cy + R + 16 * S
    track = 0.10 * 13 * S
    widths = [draw.textlength(ch, font=fc) for ch in caption]
    total = sum(widths) + track * (len(caption) - 1)
    x = cx - total / 2
    for ch, w in zip(caption, widths):
        draw.text((x, cap_y), ch, font=fc, fill=INK, anchor='ls')
        x += w + track


def render(path):
    width = 300
    rows = [
        ("BISHER", "Zeiger 0,48–0,84 R · dreistellige Werte 12,5 px",
         0.48, 0.84, "compact"),
        ("VORSCHLAG", "Zeiger 0,72–0,92 R · auch −13 / −24 in 16 px",
         0.72, 0.92, "normal"),
    ]
    vals = [("-13", (-13 + 24) / 48.0, "COARSE"),
            ("-24", 0.0, "COARSE"),
            ("-9", (-9 + 24) / 48.0, "COARSE"),
            ("12", 1.0, "BEND")]

    header_h = 30
    row_h = 94
    W = width * S
    H = (len(rows) * (header_h + row_h) + 8) * S
    img = Image.new('RGBA', (W, H), BG)
    d = ImageDraw.Draw(img, 'RGBA')
    fh = ImageFont.truetype(FONT_HEADER, int(11 * S))
    fs = ImageFont.truetype(FONT_SUB, int(9.5 * S))

    y = 10 * S
    for title, subtitle, inner, outer, mode in rows:
        d.text((12 * S, y), title, font=fh, fill=INK, anchor='la')
        d.text((12 * S, y + 13 * S), subtitle, font=fs, fill=DIM, anchor='la')
        y += header_h * S
        cx = 46 * S
        for text, prop, cap in vals:
            font_px = 12.5 if (mode == "compact" and len(text) >= 3) else 16
            draw_knob(d, cx / S, (y + 32 * S) / S, text, prop,
                      inner_factor=inner, outer_factor=outer,
                      value_font_px=font_px, caption=cap)
            cx += 68 * S
        y += row_h * S
    img.save(path)
    print('saved', path, img.size)


if __name__ == '__main__':
    render(r'C:\Users\bjoern\Documents\OpenCode\KLANG\preview\film-centre-readout-mockup.png')
