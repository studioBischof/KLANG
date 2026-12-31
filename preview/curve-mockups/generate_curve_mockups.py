"""Generate concept mockups for the INPUT CURVES page inside the Mod Matrix section.

Concept phase only - composites over the real Film-theme headless snapshot
(KLANGRender --theme-snapshot base-film.png 0, 1388x748) and redraws the
column-4-bottom section (MOD MATRIX, x=834 y=436 260x288) in Film style.

Variants:
  A  recommended: title dropdown CURVES / source title value, transfer graph
     with draggable handle, 4-cell shape segment LIN|EXP|LOG|S, curve readout.
  B  graph + three 42px knobs CURVE / MIN / MAX (range trim).
  C  all four sources as compact rows with mini curve strips.
Plus a 4-source sheet (Velocity, Aftertouch, Mod Wheel, Pitch Bend) and the
open title dropdown list (MOD MATRIX 1 / MOD MATRIX 2 / CURVES).
"""
from pathlib import Path
import math

from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
BASE = OUT / "base-film.png"

PANEL = (834, 436, 260, 288)  # x, y, w, h of MOD MATRIX section
S = 4  # supersample factor (design px -> layer px)

# ---- Film tokens -----------------------------------------------------------
BG = (20, 21, 23)
SIDE = (116, 119, 124)       # sidePanel #74777C
WELL = (94, 97, 102)         # sideWell  #5E6166
INK = (245, 242, 237)        # textPrimary #F5F2ED
WHITE = (255, 255, 255)
OPEN_LIST = (36, 33, 34)     # openList #242122


def blend(bg, fg, a):
    return tuple(int(round(bg[i] * (1 - a) + fg[i] * a)) for i in range(3))


LBL90 = blend(SIDE, WHITE, 0.90)
MUTED60 = blend(SIDE, WHITE, 0.60)
FRAME42 = blend(SIDE, WHITE, 0.42)
INACTIVE82 = blend(SIDE, WHITE, 0.82)
ACTIVE_FILL = blend(SIDE, WHITE, 0.20)
UNDER48 = blend(SIDE, WHITE, 0.48)
DASH30 = blend(WELL, WHITE, 0.30)
GRID10 = blend(WELL, WHITE, 0.10)
RIM62 = blend(WELL, WHITE, 0.62)

FONT_REG = ROOT / "resources/fonts/IBMPlexSans-Regular.ttf"
FONT_MED = ROOT / "resources/fonts/IBMPlexSans-Medium.ttf"
FONT_SEMI = ROOT / "resources/fonts/IBMPlexSans-SemiBold.ttf"
FONT_NUM = ROOT / "resources/fonts/ChakraPetch-SemiBold.ttf"


def px(v):
    return int(round(v * S))


def font(path, size_px):
    return ImageFont.truetype(str(path), px(size_px))


def text_width(fnt, text, tracking_px=0.0):
    return sum(fnt.getlength(ch) for ch in text) + tracking_px * S * max(0, len(text) - 1)


def draw_text(draw, x, baseline, text, fnt, fill, tracking_em=0.0, size_px=14.0,
              align="left"):
    """Draw uppercase UI text with tracking (em fraction); x/baseline in design px."""
    tracking = tracking_em * size_px
    width = text_width(fnt, text, tracking)
    if align == "right":
        x = x - width / S
    elif align == "center":
        x = x - width / (2 * S)
    cx = x * S
    for ch in text:
        draw.text((cx, baseline * S), ch, font=fnt, fill=fill, anchor="ls")
        cx += fnt.getlength(ch) + tracking * S
    return width / S


def dashed_line(draw, a, b, fill, width_px, dash, gap):
    """Dashed line in design px between points a, b."""
    ax, ay = a[0] * S, a[1] * S
    bx, by = b[0] * S, b[1] * S
    total = math.hypot(bx - ax, by - ay)
    if total <= 0:
        return
    ux, uy = (bx - ax) / total, (by - ay) / total
    step = (dash + gap) * S
    w = max(1, int(round(width_px * S)))
    pos = 0.0
    while pos < total:
        end = min(pos + dash * S, total)
        draw.line([(ax + ux * pos, ay + uy * pos), (ax + ux * end, ay + uy * end)],
                  fill=fill, width=w)
        pos += step


def curve_xy(curve, x):
    """Transfer curve: curve in [-1,1], negative=concave(log), positive=convex(exp)."""
    p = 3.0 ** curve
    if x < 0:
        return -((-x) ** p)
    return x ** p


def draw_graph(layer, rect, *, bipolar=False, curve=0.6, shape=None):
    """Draw display well with transfer curve. rect = (x0, y0, x1, y1) design px."""
    d = ImageDraw.Draw(layer)
    x0, y0, x1, y1 = rect
    # well fill + 1px 30% white display frame
    d.rectangle([px(x0), px(y0), px(x1) - 1, px(y1) - 1], fill=WELL)
    frame = blend(WELL, WHITE, 0.30)
    d.rectangle([px(x0), px(y0), px(x1) - 1, px(y1) - 1], outline=frame, width=S)

    pad_x, pad_y = 12, 10
    gx0, gx1 = x0 + pad_x, x1 - pad_x
    gy0, gy1 = y0 + pad_y, y1 - pad_y

    def mapx(x):
        return gx0 + (x + (1 if bipolar else 0)) / (2 if bipolar else 1) * (gx1 - gx0)

    def mapy(y):
        return gy1 - (y + (1 if bipolar else 0)) / (2 if bipolar else 1) * (gy1 - gy0)

    # subtle grid at quarters
    gw = max(1, int(round(0.8 * S)))
    for t in (0.25, 0.5, 0.75):
        xv = gx0 + t * (gx1 - gx0)
        yv = gy1 - t * (gy1 - gy0)
        d.line([(px(xv), px(gy0)), (px(xv), px(gy1))], fill=GRID10, width=gw)
        d.line([(px(gx0), px(yv)), (px(gx1), px(yv))], fill=GRID10, width=gw)

    # identity diagonal (dashed, 30% white)
    if bipolar:
        dashed_line(d, (mapx(-1), mapy(-1)), (mapx(1), mapy(1)), DASH30, 1.0, 3.5, 3.5)
        # center crossing
        d.line([(px(gx0), px(mapy(0))), (px(gx1), px(mapy(0)))], fill=DASH30, width=gw)
        d.line([(px(mapx(0)), px(gy0)), (px(mapx(0)), px(gy1))], fill=DASH30, width=gw)
    else:
        dashed_line(d, (mapx(0), mapy(0)), (mapx(1), mapy(1)), DASH30, 1.0, 3.5, 3.5)

    # curve samples
    pts = []
    n = 96
    for i in range(n + 1):
        if bipolar:
            x = -1 + 2 * i / n
        else:
            x = i / n
        if shape == "s":
            if bipolar:
                t = abs(x)
                y = math.copysign(3 * t * t - 2 * t ** 3, x)
            else:
                y = 3 * x * x - 2 * x ** 3
        else:
            y = curve_xy(curve, x)
        pts.append((px(mapx(x)), px(mapy(y))))

    line_w = max(1, int(round(2.0 * S)))
    d.line(pts, fill=INK, width=line_w, joint="curve")

    # draggable handle(s)
    r = px(4.2)
    if bipolar:
        handles = [(-0.5, curve_xy(curve, -0.5) if shape != "s" else -0.5),
                   (0.5, curve_xy(curve, 0.5) if shape != "s" else 0.5)]
        if shape == "s":
            if curve >= 0:
                handles = [(-0.5, -(3 * .25 - 2 * .125)), (0.5, 3 * .25 - 2 * .125)]
            else:
                handles = [(-0.5, -0.5), (0.5, 0.5)]
    else:
        hx = 0.5
        if shape == "s":
            hy = 3 * hx * hx - 2 * hx ** 3
        else:
            hy = curve_xy(curve, hx)
        handles = [(hx, hy)]
    for hx, hy in handles:
        cx, cy = px(mapx(hx)), px(mapy(hy))
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=INK)


def draw_header(layer, title, source=None, *, underline_title=True):
    d = ImageDraw.Draw(layer)
    fh = font(FONT_SEMI, 16)
    tw = draw_text(d, 16, 31, title, fh, INK, tracking_em=0.08, size_px=16)
    if underline_title:
        d.rectangle([px(16), px(33), px(16 + tw), px(34.6) - 1], fill=UNDER48)
    if source:
        fv = font(FONT_SEMI, 16)
        vw = draw_text(d, 244, 31, source, fv, INK, tracking_em=0.08, size_px=16,
                       align="right")
        d.rectangle([px(244 - vw), px(33), px(244), px(34.6) - 1], fill=UNDER48)


def draw_segment(layer, rect, cells, active):
    d = ImageDraw.Draw(layer)
    x0, y0, x1, y1 = rect
    n = len(cells)
    cw = (x1 - x0) / n
    for i, label in enumerate(cells):
        cx0 = x0 + i * cw
        cx1 = cx0 + cw
        if i == active:
            d.rectangle([px(cx0), px(y0), px(cx1) - 1, px(y1) - 1], fill=ACTIVE_FILL)
        fill = INK if i == active else INACTIVE82
        f = font(FONT_SEMI if i == active else FONT_REG, 14)
        # vertical center text (cap height ~ 9.8)
        draw_text(d, (cx0 + cx1) / 2, (y0 + y1) / 2 + 5.0, label, f, fill,
                  tracking_em=0.02, size_px=14, align="center")
    # single outer frame + cell dividers
    d.rectangle([px(x0), px(y0), px(x1) - 1, px(y1) - 1], outline=FRAME42, width=S)
    for i in range(1, n):
        xv = x0 + i * cw
        d.line([(px(xv), px(y0)), (px(xv), px(y1))], fill=FRAME42, width=S)


def draw_knob(layer, cx, cy, caption, value, *, bipolar=False, diameter=42):
    d = ImageDraw.Draw(layer)
    R = diameter / 2 - 0.5
    cxs, cys, Rs = px(cx), px(cy), px(R)
    # screen coords (0 deg = top, clockwise): gap at bottom, 270 deg sweep
    start, end = math.radians(225), math.radians(495)

    def pt(r, a):
        return (cxs + math.sin(a) * r, cys - math.cos(a) * r)

    # rim arc 1.5 px 62% ink
    rim_w = max(1, int(round(1.5 * S)))
    steps = 72
    r_out, r_in = Rs + rim_w / 2, Rs - rim_w / 2
    for i in range(steps):
        a0 = start + (end - start) * i / steps
        a1 = start + (end - start) * (i + 1) / steps
        p = [pt(r_out, a0), pt(r_out, a1), pt(r_in, a1), pt(r_in, a0)]
        d.polygon(p, fill=RIM62)

    # value arc 3.2 px ink
    arc_w = max(1, int(round(3.2 * S)))
    a_val = start + (end - start) * value
    a_from = start + (end - start) * 0.5 if bipolar else start
    a_to = a_val
    if abs(a_to - a_from) > 0.02:
        lo, hi = min(a_from, a_to), max(a_from, a_to)
        ro, ri = Rs + arc_w / 2, Rs - arc_w / 2
        for i in range(steps):
            a0 = lo + (hi - lo) * i / steps
            a1 = lo + (hi - lo) * (i + 1) / steps
            p = [pt(ro, a0), pt(ro, a1), pt(ri, a1), pt(ri, a0)]
            d.polygon(p, fill=INK)

    # marker
    a = start + (end - start) * value
    p0 = pt(Rs * 0.48, a)
    p1 = pt(Rs * 0.84, a)
    mw = max(1, int(round(2.4 * S)))
    d.line([p0, p1], fill=INK, width=mw)
    r = mw / 2
    for p in (p0, p1):
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=INK)

    # caption 14 Medium centered below
    f = font(FONT_MED, 14)
    draw_text(d, cx, cy + diameter / 2 + 15, caption, f, LBL90, tracking_em=0.02,
              size_px=14, align="center")


def new_layer():
    return Image.new("RGB", (px(260), px(288)), SIDE)


def compose(layer):
    base = Image.open(BASE).convert("RGB")
    full = base.copy()
    small = layer.resize((260, 288), Image.Resampling.LANCZOS)
    full.paste(small, (PANEL[0], PANEL[1]))
    return full


def crop_section(full, zoom=2):
    x, y, w, h = PANEL
    crop = full.crop((x - 10, y - 10, x + w + 10, y + h + 10))
    return crop.resize((crop.width * zoom, crop.height * zoom), Image.Resampling.NEAREST)


def variant_a(*, source="VELOCITY", bipolar=False, curve=0.6, shape=None, active=1):
    layer = new_layer()
    draw_header(layer, "CURVES", source)
    draw_graph(layer, (16, 50, 244, 180), bipolar=bipolar, curve=curve, shape=shape)
    draw_segment(layer, (16, 192, 244, 218), ["LIN", "EXP", "LOG", "S"], active)

    d = ImageDraw.Draw(layer)
    fcap = font(FONT_MED, 14)
    draw_text(d, 16, 242, "CURVE", fcap, LBL90, tracking_em=0.02, size_px=14)
    fval = font(FONT_NUM, 15.5)
    if shape == "s":
        val_txt = "+0.60" if curve >= 0 else "-0.60"
    else:
        val_txt = f"{curve:+.2f}" if abs(curve) > 0.001 else "0.00"
    draw_text(d, 244, 243, val_txt, fval, INK, align="right")
    return layer


def variant_b(*, source="VELOCITY", bipolar=False, curve=0.6):
    layer = new_layer()
    draw_header(layer, "CURVES", source)
    draw_graph(layer, (16, 50, 244, 162), bipolar=bipolar, curve=curve)
    # three knobs: CURVE / MIN / MAX
    draw_knob(layer, 54, 194, "CURVE", 0.5 + curve / 2, bipolar=True)
    draw_knob(layer, 130, 194, "MIN", 0.15)
    draw_knob(layer, 206, 194, "MAX", 1.0)
    return layer


def variant_c():
    layer = new_layer()
    draw_header(layer, "CURVES")
    d = ImageDraw.Draw(layer)
    rows = [
        ("VELOCITY", False, 0.55, None),
        ("AFTERTOUCH", False, -0.45, None),
        ("MOD WHEEL", False, 0.0, "s"),
        ("PITCH BEND", True, 0.55, None),
    ]
    y = 48
    for label, bipolar, curve, shape in rows:
        f = font(FONT_MED, 14)
        draw_text(d, 16, y + 20, label, f, LBL90, tracking_em=0.02, size_px=14)
        # mini strip well
        rx0, ry0, rx1, ry1 = 112, y, 244, y + 32
        d.rectangle([px(rx0), px(ry0), px(rx1) - 1, px(ry1) - 1], fill=WELL)
        frame = blend(WELL, WHITE, 0.30)
        d.rectangle([px(rx0), px(ry0), px(rx1) - 1, px(ry1) - 1], outline=frame, width=S)
        gx0, gx1 = rx0 + 6, rx1 - 6
        gy0, gy1 = ry0 + 5, ry1 - 5

        def mapx(x, gx0=gx0, gx1=gx1, bipolar=bipolar):
            return gx0 + (x + (1 if bipolar else 0)) / (2 if bipolar else 1) * (gx1 - gx0)

        def mapy(v, gy0=gy0, gy1=gy1, bipolar=bipolar):
            return gy1 - (v + (1 if bipolar else 0)) / (2 if bipolar else 1) * (gy1 - gy0)

        dashed_line(d, (mapx(0 if not bipolar else -1), mapy(0 if not bipolar else -1)),
                    (mapx(1), mapy(1)), DASH30, 0.8, 2.5, 2.5)
        pts = []
        for i in range(49):
            x = (-1 + 2 * i / 48) if bipolar else i / 48
            if shape == "s":
                t = abs(x) if bipolar else x
                yy = 3 * t * t - 2 * t ** 3
                if bipolar:
                    yy = math.copysign(yy, x)
            else:
                yy = curve_xy(curve, x)
            pts.append((px(mapx(x)), px(mapy(yy))))
        d.line(pts, fill=INK, width=max(1, int(round(1.6 * S))), joint="curve")
        # handle
        if bipolar:
            hxs = [(-0.5, -curve_xy(curve, 0.5)), (0.5, curve_xy(curve, 0.5))]
        else:
            hxs = [(0.5, curve_xy(curve, 0.5))]
        rr = px(2.8)
        for hx, hy in hxs:
            cx, cy = px(mapx(hx)), px(mapy(hy))
            d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=INK)
        y += 54
    return layer


def variant_dropdown_open():
    layer = variant_a()
    # soft warm glow + list below the title
    list_x, list_y = 16, 39
    f = font(FONT_REG, 14)
    f_sel = font(FONT_SEMI, 14)
    entries = ["MOD MATRIX 1", "MOD MATRIX 2", "CURVES"]
    row_h = 28
    widest = max(text_width(f, t, 0.02 * 14) for t in entries) / S
    list_w = max(150, widest + 30)
    list_h = row_h * len(entries)

    # glow
    glow = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.rectangle([px(list_x - 10), px(list_y - 10), px(list_x + list_w + 10),
                  px(list_y + list_h + 10)], fill=(255, 244, 228, 50))
    glow = glow.filter(ImageFilter.GaussianBlur(px(9)))
    layer_rgba = layer.convert("RGBA")
    layer_rgba = Image.alpha_composite(glow, layer_rgba)
    layer = layer_rgba.convert("RGB")

    d = ImageDraw.Draw(layer)
    d.rectangle([px(list_x), px(list_y), px(list_x + list_w) - 1,
                 px(list_y + list_h) - 1], fill=OPEN_LIST)
    for i, name in enumerate(entries):
        ry = list_y + i * row_h
        selected = name == "CURVES"
        if selected:
            hl = blend(OPEN_LIST, WHITE, 0.16)
            d.rectangle([px(list_x), px(ry), px(list_x + list_w) - 1,
                         px(ry + row_h) - 1], fill=hl)
            # white marker bar full row height
            d.rectangle([px(list_x), px(ry), px(list_x + 3) - 1,
                         px(ry + row_h) - 1], fill=WHITE)
        draw_text(d, list_x + 14, ry + row_h / 2 + 4.8, name, f_sel if selected else f,
                  WHITE, tracking_em=0.02, size_px=14)
    return layer


def draw_value_dropdown(layer, x, baseline, text, *, align="left"):
    """Bare Film value dropdown: 14 Regular uppercase, 2px underline at centreY+8."""
    d = ImageDraw.Draw(layer)
    f = font(FONT_REG, 14)
    tw = draw_text(d, x, baseline, text, f, INK, tracking_em=0.02, size_px=14,
                   align=align)
    left = x if align == "left" else x - tw
    centre_y = baseline - 4.9
    uy = centre_y + 8
    d.rectangle([px(left), px(uy), px(left + tw), px(uy + 2) - 1], fill=UNDER48)
    return tw, left


def draw_open_list(layer, x, y, entries, selected_idx, *, width=None, row_h=28):
    d = ImageDraw.Draw(layer)
    f = font(FONT_REG, 14)
    f_sel = font(FONT_SEMI, 14)
    widest = max(text_width(f, t, 0.02 * 14) for t in entries) / S
    if width is None:
        width = max(130, widest + 30)
    height = row_h * len(entries)

    glow = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.rectangle([px(x - 10), px(y - 10), px(x + width + 10), px(y + height + 10)],
                 fill=(255, 244, 228, 50))
    glow = glow.filter(ImageFilter.GaussianBlur(px(9)))
    rgba = Image.alpha_composite(glow, layer.convert("RGBA"))
    layer.paste(rgba.convert("RGB"))

    d = ImageDraw.Draw(layer)
    d.rectangle([px(x), px(y), px(x + width) - 1, px(y + height) - 1], fill=OPEN_LIST)
    for i, name in enumerate(entries):
        ry = y + i * row_h
        selected = i == selected_idx
        if selected:
            hl = blend(OPEN_LIST, WHITE, 0.16)
            d.rectangle([px(x), px(ry), px(x + width) - 1, px(ry + row_h) - 1], fill=hl)
            d.rectangle([px(x), px(ry), px(x + 3) - 1, px(ry + row_h) - 1], fill=WHITE)
        draw_text(d, x + 14, ry + row_h / 2 + 4.8, name, f_sel if selected else f, WHITE,
                  tracking_em=0.02, size_px=14)
    return width, height


PRESETS = {
    "LINEAR": dict(curve=0.0, shape=None, active=0),
    "EXP": dict(curve=0.60, shape=None, active=1),
    "LOG": dict(curve=-0.60, shape=None, active=2),
    "S-CURVE": dict(curve=0.60, shape="s", active=3),
}


def variant_input_curves(*, source="VELOCITY", preset="EXP", bipolar=False):
    spec = PRESETS[preset]
    layer = new_layer()
    # Header: title dropdown INPUT CURVES (page switcher, no right value)
    draw_header(layer, "INPUT CURVES")
    # Source dropdown row directly above the graph
    draw_value_dropdown(layer, 16, 58, source)
    # Graph
    draw_graph(layer, (16, 70, 244, 188), bipolar=bipolar, curve=spec["curve"],
               shape=spec["shape"])
    # Shape toggle under the graph: LIN | EXP | LOG | S
    draw_segment(layer, (16, 198, 244, 224), ["LIN", "EXP", "LOG", "S"], spec["active"])
    # Readout row
    d = ImageDraw.Draw(layer)
    fcap = font(FONT_MED, 14)
    draw_text(d, 16, 248, "CURVE", fcap, LBL90, tracking_em=0.02, size_px=14)
    fval = font(FONT_NUM, 15.5)
    curve = spec["curve"]
    val_txt = f"{curve:+.2f}" if abs(curve) > 0.001 else "0.00"
    draw_text(d, 244, 249, val_txt, fval, INK, align="right")
    return layer


def main():
    full_a = compose(variant_a(source="VELOCITY", curve=0.60, active=1))
    full_a.save(OUT / "full-variant-a-velocity-exp.png")
    crop_section(full_a).save(OUT / "variant-a-velocity-exp-crop.png")

    states = [
        ("variant-a-aftertouch-log.png", dict(source="AFTERTOUCH", curve=-0.50, active=2)),
        ("variant-a-modwheel-s.png", dict(source="MOD WHEEL", curve=0.60, shape="s", active=3)),
        ("variant-a-pitchbend-bipolar.png", dict(source="PITCH BEND", bipolar=True, curve=0.55, active=1)),
    ]
    crops = [crop_section(full_a)]
    for fname, kw in states:
        full = compose(variant_a(**kw))
        full.save(OUT / ("full-" + fname))
        crop_section(full).save(OUT / fname)
        crops.append(crop_section(full))
    # 2x2 sheet
    cw, ch = crops[0].size
    gap = 16
    sheet = Image.new("RGB", (cw * 2 + gap, ch * 2 + gap), (20, 21, 23))
    for i, c in enumerate(crops):
        sheet.paste(c, ((i % 2) * (cw + gap), (i // 2) * (ch + gap)))
    sheet.save(OUT / "sheet-four-sources.png")

    full_b = compose(variant_b())
    full_b.save(OUT / "full-variant-b-knobs.png")
    crop_section(full_b).save(OUT / "variant-b-knobs-crop.png")

    full_c = compose(variant_c())
    full_c.save(OUT / "full-variant-c-rows.png")
    crop_section(full_c).save(OUT / "variant-c-rows-crop.png")

    full_drop = compose(variant_dropdown_open())
    full_drop.save(OUT / "full-title-dropdown-open.png")
    crop_section(full_drop).save(OUT / "title-dropdown-open-crop.png")

    # ---- Input Curves (updated Variante A) --------------------------------
    main_ic = compose(variant_input_curves(source="VELOCITY", preset="EXP"))
    main_ic.save(OUT / "full-input-curves-velocity-exp.png")
    crop_section(main_ic).save(OUT / "input-curves-velocity-exp-crop.png")

    # source dropdown open
    layer_so = variant_input_curves(source="VELOCITY", preset="EXP")
    draw_open_list(layer_so, 16, 64,
                   ["VELOCITY", "AFTERTOUCH", "MOD WHEEL", "PITCH BEND"], 0)
    full_so = compose(layer_so)
    full_so.save(OUT / "full-input-curves-source-open.png")
    crop_section(full_so).save(OUT / "input-curves-source-dropdown-open-crop.png")

    # page title dropdown open with INPUT CURVES entry
    layer_td = variant_input_curves(source="VELOCITY", preset="EXP")
    draw_open_list(layer_td, 16, 39, ["MOD MATRIX 1", "MOD MATRIX 2", "INPUT CURVES"], 2)
    full_td = compose(layer_td)
    full_td.save(OUT / "full-input-curves-title-open.png")
    crop_section(full_td).save(OUT / "input-curves-title-dropdown-open-crop.png")

    # four-source sheet (updated layout)
    states_v2 = [
        ("velocity", dict(source="VELOCITY", preset="EXP")),
        ("aftertouch", dict(source="AFTERTOUCH", preset="LOG")),
        ("modwheel", dict(source="MOD WHEEL", preset="S-CURVE")),
        ("pitchbend", dict(source="PITCH BEND", preset="EXP", bipolar=True)),
    ]
    crops_v2 = []
    for name, kw in states_v2:
        full = compose(variant_input_curves(**kw))
        full.save(OUT / f"full-input-curves-{name}.png")
        crop_section(full).save(OUT / f"input-curves-{name}-crop.png")
        crops_v2.append(crop_section(full))
    cw, ch = crops_v2[0].size
    gap = 16
    sheet = Image.new("RGB", (cw * 2 + gap, ch * 2 + gap), (20, 21, 23))
    for i, c in enumerate(crops_v2):
        sheet.paste(c, ((i % 2) * (cw + gap), (i // 2) * (ch + gap)))
    sheet.save(OUT / "sheet-four-sources-input-curves.png")

    print("mockups written to", OUT)


if __name__ == "__main__":
    main()
