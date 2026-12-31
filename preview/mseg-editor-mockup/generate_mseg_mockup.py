"""Concept mockup: MSEG editor overlay + LFO panel preview (Film theme).

Layout modelled on Bitwig's Curves editor (pop-out): title top-left, preset
dropdown top-right, big curve canvas, bottom tool row (TOOL icons + SNAP),
right-click context menu for selection/transform actions.
Concept phase only - no plugin code. Composites over the real Film editor
snapshot (`preview/curve-mockups/base-film.png`, 1388x748).

Outputs (written next to this script):
  mseg-editor-overlay.png         1388x748  full canvas, editor behind scrim
  mseg-editor-overlay-detail.png  1840x888  the overlay sheet alone at 2x
  mseg-editor-preset-menu.png     1840x888  preset dropdown open (top right)
  mseg-editor-context-menu.png    1840x888  marquee selection + context menu
  mseg-lfo-panel-preview.png       780x864  LFO section (col 3 bottom) at 3x

Film tokens (docs/film-design-system.md):
  sidePanel #74777C, sideWell #5E6166, textPrimary #F5F2ED, bg #141517,
  Scrim #141517 ~70 %, overlay content inset 28, sheet padding 24,
  buttons 26 px, title 16 SemiBold (tracking 0.08), labels 14 Medium,
  values 15.5 Chakra Petch SemiBold.
"""
from pathlib import Path
import math

from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
BASE = ROOT / "preview/curve-mockups/base-film.png"

# ---- Film tokens -----------------------------------------------------------
BG = (20, 21, 23)          # #141517
PANEL = (116, 119, 124)    # sidePanel #74777C
WELL = (94, 97, 102)       # sideWell  #5E6166
INK = (245, 242, 237)      # textPrimary #F5F2ED
WHITE = (255, 255, 255)
GLOW = (255, 244, 228)
OPENLIST = (36, 33, 34)    # #242122

FONT_REG = ROOT / "resources/fonts/IBMPlexSans-Regular.ttf"
FONT_MED = ROOT / "resources/fonts/IBMPlexSans-Medium.ttf"
FONT_SEMI = ROOT / "resources/fonts/IBMPlexSans-SemiBold.ttf"
FONT_NUM = ROOT / "resources/fonts/ChakraPetch-SemiBold.ttf"

S = 4  # supersample factor for the overlay sheet


def blend(bg, fg, a):
    return tuple(int(round(bg[i] * (1 - a) + fg[i] * a)) for i in range(3))


LBL90 = blend(PANEL, WHITE, 0.90)
MUTED60 = blend(PANEL, WHITE, 0.60)
FRAME42 = blend(PANEL, WHITE, 0.42)
ACTIVE_FILL = blend(PANEL, WHITE, 0.20)
INACTIVE82 = blend(PANEL, WHITE, 0.82)
UNDER48 = blend(PANEL, WHITE, 0.48)

WELL_FRAME = blend(WELL, WHITE, 0.30)
WELL_ZERO = blend(WELL, WHITE, 0.30)
WELL_GRID_MAJOR = blend(WELL, WHITE, 0.14)
WELL_GRID_MINOR = blend(WELL, WHITE, 0.065)
WELL_FILL = blend(WELL, WHITE, 0.09)
WELL_EDIT = blend(WELL, WHITE, 0.80)

MENU_TEXT = blend(OPENLIST, WHITE, 0.88)
MENU_MUTED = blend(OPENLIST, WHITE, 0.55)
MENU_DISABLED = blend(OPENLIST, WHITE, 0.38)
MENU_ACTIVE_FILL = blend(OPENLIST, WHITE, 0.20)
MENU_HAIRLINE = blend(OPENLIST, WHITE, 0.20)

# ---- MSEG curve (the example shown in the mockup) --------------------------
# (x in 0..1, y in -1..+1, curve of the outgoing segment in -1..+1)
POINTS = [
    (0.0000, 0.00, +0.55),
    (0.1875, 0.85, +0.45),
    (0.4375, -0.40, +0.30),
    (0.6875, 0.45, -0.55),
    (1.0000, 0.00, 0.00),
]
PLAYHEAD = 0.775      # phase 0..1
TOOLS = ["pointer", "pencil", "step", "halfstep", "sawup", "sawdown", "tri"]


def seg_progress(t, curve):
    """Same shaping as the LFO curve (exponent = 2^-curve, rising/falling)."""
    t = min(max(t, 0.0), 1.0)
    e = 2.0 ** (-max(-1.0, min(1.0, curve)))
    return t ** e


def curve_y(points, x):
    x = min(max(x, 0.0), 1.0)
    for i in range(len(points) - 1):
        x0, y0, c = points[i]
        x1, y1, _ = points[i + 1]
        if x <= x1 or i == len(points) - 2:
            if x1 <= x0:
                return y1
            t = (x - x0) / (x1 - x0)
            p = seg_progress(t, c)
            return y0 + (y1 - y0) * p
    return points[-1][1]


# ---- text helpers ----------------------------------------------------------
def font(path, size_px, scale=S):
    return ImageFont.truetype(str(path), int(round(size_px * scale)))


def text_w(fnt, text, tracking_em=0.0, size_px=14.0, scale=S):
    tr = tracking_em * size_px * scale
    return sum(fnt.getlength(ch) for ch in text) + tr * max(0, len(text) - 1)


def draw_text(draw, x, baseline, text, fnt, fill, tracking_em=0.0,
              size_px=14.0, scale=S, align="left"):
    """Uppercase UI text with tracking; x/baseline in design px."""
    tr = tracking_em * size_px * scale
    w = text_w(fnt, text, tracking_em, size_px, scale)
    if align == "right":
        x = x - w / scale
    elif align == "center":
        x = x - w / (2 * scale)
    cx = x * scale
    for ch in text:
        draw.text((cx, baseline * scale), ch, font=fnt, fill=fill, anchor="ls")
        cx += fnt.getlength(ch) + tr
    return w / scale


# ---- overlay sheet ---------------------------------------------------------
SHEET_W, SHEET_H = 920, 444
CANVAS = (28, 62, 892, 374)     # x0, y0, x1, y1 (design px, sheet-local)
PLOT = (34, 68, 886, 368)       # inset so endpoint markers fit
TOOLBAR_Y, TOOLBAR_H = 394, 26
BUTTON_H = 26
PRESET_NAME = "LFO DEFAULT*"


def draw_tool_icon(d, px, kind, cx, cy, col):
    w = max(1, int(round(1.5 * S)))

    def poly(pts):
        d.line([(px(cx + x), px(cy + y)) for x, y in pts], fill=col,
               width=w, joint="curve")

    if kind == "pointer":
        pts = [(-4.5, -6.5), (-4.5, 4.2), (-1.8, 1.8),
               (0.5, 6.5), (2.5, 5.6), (0.2, 1.0), (3.6, 0.8)]
        d.polygon([(px(cx + x), px(cy + y)) for x, y in pts], fill=col)
    elif kind == "pencil":
        d.line([(px(cx - 4.2), px(cy + 4.2)), (px(cx + 4.4), px(cy - 4.4))],
               fill=col, width=max(1, int(round(2.6 * S))))
        d.polygon([(px(cx - 6.4), px(cy + 6.4)),
                   (px(cx - 3.4), px(cy + 5.6)),
                   (px(cx - 5.6), px(cy + 3.4))], fill=col)
    elif kind == "step":
        poly([(-6, 4), (-2, 4), (-2, -4), (2, -4), (2, 4), (6, 4)])
    elif kind == "halfstep":
        poly([(-6, 4), (-4.5, 4), (-4.5, -4), (-1.5, -4), (-1.5, 4),
              (1.5, 4), (1.5, -4), (4.5, -4), (4.5, 4), (6, 4)])
    elif kind == "sawup":
        poly([(-5.5, 4), (5, -4), (5, 4)])
    elif kind == "sawdown":
        poly([(-5, -4), (4.5, 4), (4.5, -4)])
    elif kind == "tri":
        poly([(-6, 4), (0, -4), (6, 4)])


def draw_selection_marks(sheet, selected, marquee):
    """Rubber-band marquee over the plot (drag in empty canvas)."""
    layer = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)

    def px(v):
        return int(round(v * S))

    if marquee is not None:
        mx0, my0, mx1, my1 = marquee
        ld.rectangle([px(mx0), px(my0), px(mx1), px(my1)],
                     fill=(245, 242, 237, 16))
        ld.rectangle([px(mx0), px(my0), px(mx1), px(my1)],
                     outline=(245, 242, 237, 120),
                     width=max(1, int(round(1.0 * S))))
    return Image.alpha_composite(sheet, layer)


def draw_overlay_sheet(preset=PRESET_NAME, selected=(2,), readout="point",
                       marquee=None):
    selected = set(selected)
    sheet = Image.new("RGBA", (SHEET_W * S, SHEET_H * S), PANEL + (255,))
    d = ImageDraw.Draw(sheet)

    def px(v):
        return int(round(v * S))

    # ---- title row: title top-left, preset dropdown top-right (Bitwig) ----
    f_title = font(FONT_SEMI, 16)
    draw_text(d, 28, 40, "MSEG EDITOR", f_title, INK, 0.08, 16)

    if preset:
        f_preset = font(FONT_SEMI, 16)
        pw = draw_text(d, 892, 40, preset, f_preset, INK, 0.08, 16,
                       align="right")
        # dropdown underline (2 px), like the Film value dropdowns
        d.rectangle([px(892 - pw), px(43), px(892), px(45) - 1], fill=UNDER48)
        f_cap = font(FONT_MED, 14)
        draw_text(d, 892 - pw - 12, 40, "PRESET", f_cap, MUTED60, 0.02, 14,
                  align="right")

    # ---- canvas well + 30 % display frame ----
    x0, y0, x1, y1 = CANVAS
    d.rectangle([px(x0), px(y0), px(x1) - 1, px(y1) - 1], fill=WELL)
    d.rectangle([px(x0), px(y0), px(x1) - 1, px(y1) - 1], outline=WELL_FRAME,
                width=max(1, int(round(1.0 * S))))

    gx0, gy0, gx1, gy1 = PLOT
    zero_y = (gy0 + gy1) * 0.5

    # grid: 16 divisions, every 4th stronger
    for i in range(1, 16):
        gx = gx0 + (gx1 - gx0) * i / 16.0
        col = WELL_GRID_MAJOR if i % 4 == 0 else WELL_GRID_MINOR
        d.line([(px(gx), px(y0 + 1)), (px(gx), px(y1 - 2))], fill=col,
               width=max(1, int(round(1.0 * S))))

    # horizontal guides at +/-0.5
    for value in (-0.5, 0.5):
        gy = map_y(0, value, gy0, gy1)
        d.line([(px(gx0), px(gy)), (px(gx1), px(gy))],
               fill=blend(WELL, WHITE, 0.07), width=max(1, int(round(1.0 * S))))

    # zero line
    d.line([(px(gx0), px(zero_y)), (px(gx1), px(zero_y))], fill=WELL_ZERO,
           width=max(1, int(round(1.0 * S))))

    # ---- curve samples + area fill to zero ----
    samples = 400
    curve_pts = []
    for i in range(samples + 1):
        ph = i / samples
        val = curve_y(POINTS, ph)
        curve_pts.append((map_x(0, ph), map_y(0, val, gy0, gy1)))
    poly = [(px(gx0), px(zero_y))] + [(px(px_), px(py_)) for px_, py_ in curve_pts] \
        + [(px(gx1), px(zero_y))]
    d.polygon(poly, fill=WELL_FILL)

    # ---- glow layer (film bloom on white ink) ----
    glow = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.line([(px(x), px(y)) for x, y in curve_pts], fill=GLOW + (110,),
            width=max(1, int(round(5.0 * S))), joint="curve")
    glow = glow.filter(ImageFilter.GaussianBlur(px(2.6)))
    sheet = Image.alpha_composite(sheet, glow)
    d = ImageDraw.Draw(sheet)

    # ---- crisp curve ----
    d.line([(px(x), px(y)) for x, y in curve_pts], fill=INK + (255,),
           width=max(1, int(round(2.0 * S))), joint="curve")

    # ---- segment handles (open circles; selected outgoing = bright) ----
    for i in range(len(POINTS) - 1):
        xa, ya, c = POINTS[i]
        xb, yb, _ = POINTS[i + 1]
        mx = (xa + xb) * 0.5
        my = curve_y(POINTS, mx)
        hx, hy = map_x(0, mx), map_y(0, my, gy0, gy1)
        on = i in selected
        r = 4.0 if on else 3.6
        col = INK if on else blend(WELL, INK, 0.45)
        d.ellipse([px(hx - r), px(hy - r), px(hx + r), px(hy + r)],
                  outline=col,
                  width=max(1, int(round((1.8 if on else 1.4) * S))))

    # ---- points (squares, 0-px corners) ----
    for i, (x, y, _c) in enumerate(POINTS):
        cx, cy = map_x(0, x), map_y(0, y, gy0, gy1)
        half = 3.5
        if i in selected:
            ring = 6.5
            d.rectangle([px(cx - ring), px(cy - ring), px(cx + ring), px(cy + ring)],
                        outline=INK, width=max(1, int(round(1.3 * S))))
            d.rectangle([px(cx - half) - 1, px(cy - half) - 1,
                         px(cx + half) + 1, px(cy + half) + 1], fill=WELL)
            d.rectangle([px(cx - half), px(cy - half), px(cx + half), px(cy + half)],
                        fill=WHITE)
        else:
            d.rectangle([px(cx - half) - 1, px(cy - half) - 1,
                         px(cx + half) + 1, px(cy + half) + 1],
                        fill=blend(WELL, BG, 0.35))
            d.rectangle([px(cx - half), px(cy - half), px(cx + half), px(cy + half)],
                        fill=INK)

    # ---- playhead (line across the well + dot on the curve) ----
    ph_x = map_x(0, PLAYHEAD)
    ph_y = map_y(0, curve_y(POINTS, PLAYHEAD), gy0, gy1)
    d.line([(px(ph_x), px(y0 + 1)), (px(ph_x), px(y1 - 2))],
           fill=blend(WELL, WHITE, 0.50), width=max(1, int(round(1.0 * S))))
    glow2 = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    g2 = ImageDraw.Draw(glow2)
    r = 3.6
    g2.ellipse([px(ph_x - r - 1), px(ph_y - r - 1), px(ph_x + r + 1),
                px(ph_y + r + 1)], fill=GLOW + (150,))
    glow2 = glow2.filter(ImageFilter.GaussianBlur(px(2.0)))
    sheet = Image.alpha_composite(sheet, glow2)
    d = ImageDraw.Draw(sheet)
    d.ellipse([px(ph_x - r - 0.7), px(ph_y - r - 0.7),
               px(ph_x + r + 0.7), px(ph_y + r + 0.7)],
              fill=blend(WELL, BG, 0.45))
    d.ellipse([px(ph_x - r), px(ph_y - r), px(ph_x + r), px(ph_y + r)], fill=WHITE)

    if marquee is not None:
        sheet = draw_selection_marks(sheet, selected, marquee)
        d = ImageDraw.Draw(sheet)

    # ---- toolbar (Bitwig-like): TOOL group left, SNAP + buttons right ----
    ty = TOOLBAR_Y
    ty_mid = ty + TOOLBAR_H / 2.0
    base_mid = ty_mid + 4.8

    def framed_button(bx, bw, text, filled=False, semi=False):
        if filled:
            d.rectangle([px(bx), px(ty), px(bx + bw) - 1, px(ty + BUTTON_H) - 1],
                        fill=ACTIVE_FILL)
        d.rectangle([px(bx + 0.5), px(ty + 0.5), px(bx + bw - 0.5) - 1,
                     px(ty + BUTTON_H - 0.5) - 1],
                    outline=FRAME42, width=max(1, int(round(1.0 * S))))
        fnt = font(FONT_SEMI if semi else FONT_MED, 14)
        draw_text(d, bx + bw / 2.0, base_mid, text, fnt,
                  INK if semi else INACTIVE82, 0.02, 14, align="center")

    # left: TOOL label + 7 icon cells
    f_lbl = font(FONT_MED, 14)
    tool_label_w = draw_text(d, 28, base_mid, "TOOL", f_lbl, MUTED60, 0.02, 14)
    grp_x = 28 + tool_label_w + 12
    cell_w = 28
    grp_w = cell_w * len(TOOLS)
    # outer frame once around the whole group
    d.rectangle([px(grp_x + 0.5), px(ty + 0.5), px(grp_x + grp_w - 0.5) - 1,
                 px(ty + BUTTON_H - 0.5) - 1],
                outline=FRAME42, width=max(1, int(round(1.0 * S))))
    for idx, kind in enumerate(TOOLS):
        cx0 = grp_x + idx * cell_w
        active = idx == 0  # pointer
        if active:
            d.rectangle([px(cx0) + S, px(ty) + S, px(cx0 + cell_w) - S - 1,
                         px(ty + BUTTON_H) - S - 1], fill=ACTIVE_FILL)
        if idx > 0:
            d.line([(px(cx0), px(ty + 0.5)), (px(cx0), px(ty + BUTTON_H - 0.5) - 1)],
                   fill=FRAME42, width=max(1, int(round(1.0 * S))))
        draw_tool_icon(d, px, kind, cx0 + cell_w / 2.0, ty + BUTTON_H / 2.0,
                       INK if active else INACTIVE82)

    # right: SNAP caption + value, RESET, CLOSE
    close_w, reset_w = 110, 84
    close_x = 892 - close_w
    reset_x = close_x - 12 - reset_w
    framed_button(reset_x, reset_w, "RESET")
    framed_button(close_x, close_w, "CLOSE")

    f_val = font(FONT_NUM, 15.5)
    snap_txt = "16 × 4"
    vw = text_w(f_val, snap_txt, 0.01, 15.5) / S
    val_right = reset_x - 22
    val_x = val_right - vw
    draw_text(d, val_x, ty_mid + 5.4, snap_txt, f_val, INK, 0.01, 15.5)
    # value dropdown underline (2 px) at centreY + 8
    d.rectangle([px(val_x), px(ty_mid + 8), px(val_right), px(ty_mid + 10) - 1],
                fill=UNDER48)
    snap_lbl_w = draw_text(d, val_x - 8, base_mid, "SNAP", f_lbl, MUTED60,
                           0.02, 14, align="right")
    snap_start = val_x - 8 - snap_lbl_w

    # center: readout (point / multi selection / idle)
    f_cap = font(FONT_MED, 14)
    f_num = font(FONT_NUM, 15.5)
    g_point = [
        [("P3", f_cap, LBL90, 0.05, 14.0)],
        [("X", f_cap, LBL90, 0.06, 14.0), ("0.438", f_num, INK, 0.01, 15.5)],
        [("Y", f_cap, LBL90, 0.06, 14.0), ("-0.400", f_num, INK, 0.01, 15.5)],
        [("C", f_cap, LBL90, 0.06, 14.0), ("+0.300", f_num, INK, 0.01, 15.5)],
    ]
    g_multi = [
        [("2 POINTS", f_cap, LBL90, 0.05, 14.0)],
        [("X", f_cap, LBL90, 0.06, 14.0), ("0.188-0.438", f_num, INK, 0.01, 15.5)],
    ]
    g_idle = [
        [("5 POINTS", f_cap, LBL90, 0.05, 14.0)],
        [("LOOP", f_cap, LBL90, 0.05, 14.0)],
    ]
    groups = {"point": g_point, "multi": g_multi, "idle": g_idle}[readout]
    gap_pair, gap_group = 5.0, 16.0

    def run_w(txt, fnt, tr, sz):
        return text_w(fnt, txt, tr, sz) / S

    total = 0.0
    widths = []
    for grp in groups:
        gsum = 0.0
        for k, (txt, fnt, _col, tr, sz) in enumerate(grp):
            w = run_w(txt, fnt, tr, sz)
            widths.append(w)
            gsum += w + (gap_pair if k > 0 else 0.0)
        total += gsum
    total += gap_group * (len(groups) - 1)
    free_left = grp_x + grp_w
    free_right = snap_start
    cx = (free_left + free_right) * 0.5 - total * 0.5
    flat = [item for grp in groups for item in grp]
    wi = 0
    for gi, grp in enumerate(groups):
        if gi > 0:
            cx += gap_group
        for k, (txt, fnt, col, tr, sz) in enumerate(grp):
            if k > 0:
                cx += gap_pair
            base = ty_mid + (4.8 if sz <= 14.0 else 5.4)
            draw_text(d, cx, base, txt, fnt, col, tr, sz)
            cx += widths[wi]
            wi += 1

    return sheet


# ---- preset dropdown list (top right) --------------------------------------
def draw_preset_menu(sheet, active=PRESET_NAME, context_row=None):
    W, ROW = 236, 28
    entries = ["INIT", "BOUNCE", active, "PLUCK", "SWEEP"]
    h_entries = ROW * len(entries)
    gap = 6
    H = h_entries + gap + 1 + gap + ROW   # SAVE AS... footer only
    x0 = 892 - W
    y0 = 48

    layer = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    def px(v):
        return int(round(v * S))

    d.rectangle([px(x0), px(y0), px(x0 + W) - 1, px(y0 + H) - 1],
                fill=OPENLIST + (255,))

    f_reg = font(FONT_REG, 14)
    f_semi = font(FONT_SEMI, 14)
    f_med = font(FONT_MED, 14)
    hover_fill = blend(OPENLIST, WHITE, 0.08)

    for i, name in enumerate(entries):
        ry = y0 + i * ROW
        if context_row is not None and i == context_row:
            d.rectangle([px(x0), px(ry), px(x0 + W) - 1, px(ry + ROW) - 1],
                        fill=hover_fill + (255,))
        if name == active:
            d.rectangle([px(x0), px(ry), px(x0 + W) - 1, px(ry + ROW) - 1],
                        fill=MENU_ACTIVE_FILL + (255,))
            draw_text(d, x0 + 14, ry + ROW / 2.0 + 4.8, name, f_semi, WHITE,
                      0.02, 14)
        else:
            draw_text(d, x0 + 14, ry + ROW / 2.0 + 4.8, name, f_reg, MENU_TEXT,
                      0.02, 14)

    sep_y = y0 + h_entries + gap
    d.line([(px(x0 + 12), px(sep_y)), (px(x0 + W - 12), px(sep_y))],
           fill=MENU_HAIRLINE + (255,), width=max(1, int(round(1.0 * S))))

    a1 = sep_y + 1 + gap
    draw_text(d, x0 + 14, a1 + ROW / 2.0 + 4.8, "SAVE AS...", f_med, MENU_TEXT,
              0.02, 14)

    return Image.alpha_composite(sheet, layer)


# ---- context menu on a preset name (right-click, like the preset browser) --
def draw_preset_context_menu(sheet, x0, y0):
    W, ROW = 184, 28
    rows = [("RENAME", True), ("SHOW FILE IN OS", True), ("DELETE PRESET", True)]
    H = ROW * len(rows)

    layer = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    def px(v):
        return int(round(v * S))

    d.rectangle([px(x0), px(y0), px(x0 + W) - 1, px(y0 + H) - 1],
                fill=OPENLIST + (255,))
    f_reg = font(FONT_REG, 14)
    y = y0
    for label, enabled in rows:
        draw_text(d, x0 + 14, y + ROW / 2.0 + 4.8, label, f_reg,
                  MENU_TEXT if enabled else MENU_DISABLED, 0.02, 14)
        y += ROW
    return Image.alpha_composite(sheet, layer)


# ---- right-click context menu ----------------------------------------------
def draw_context_menu(sheet, x0, y0):
    W, ROW, SEP = 244, 28, 9
    rows = [
        ("COPY", "CTRL+C", True),
        ("DUPLICATE", "CTRL+D", True),
        ("PASTE AT PLAYHEAD", "CTRL+V", False),   # clipboard empty -> muted
        None,
        ("REPEAT ×2", "", True),
        ("REPEAT ×4", "", True),
        ("REPEAT TO END", "", True),
        None,
        ("DELETE", "DEL", True),
    ]
    H = sum(ROW if r is not None else SEP for r in rows)

    layer = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    def px(v):
        return int(round(v * S))

    d.rectangle([px(x0), px(y0), px(x0 + W) - 1, px(y0 + H) - 1],
                fill=OPENLIST + (255,))

    f_reg = font(FONT_REG, 14)
    y = y0
    for r in rows:
        if r is None:
            sy = y + SEP / 2.0
            d.line([(px(x0 + 12), px(sy)), (px(x0 + W - 12), px(sy))],
                   fill=MENU_HAIRLINE + (255,), width=max(1, int(round(1.0 * S))))
            y += SEP
            continue
        label, shortcut, enabled = r
        col = MENU_TEXT if enabled else MENU_DISABLED
        draw_text(d, x0 + 14, y + ROW / 2.0 + 4.8, label, f_reg, col, 0.02, 14)
        if shortcut:
            draw_text(d, x0 + W - 14, y + ROW / 2.0 + 4.8, shortcut, f_reg,
                      MENU_MUTED if enabled else MENU_DISABLED, 0.02, 14,
                      align="right")
        y += ROW

    return Image.alpha_composite(sheet, layer)


# ---- map helpers (need to exist before draw_overlay_sheet body runs) -------
def map_x(px_, phase, plot=PLOT):
    return plot[0] + phase * (plot[2] - plot[0])


def map_y(py_, value, plot_y0, plot_y1):
    return (plot_y0 + plot_y1) * 0.5 - value * (plot_y1 - plot_y0) * 0.5


# ---- LFO panel preview (MSEG selected) -------------------------------------
PANEL_ORIGIN = (564, 436)   # col 3 bottom
PANEL_SIZE = (260, 288)


def draw_panel_preview(base):
    factor = 3
    crop = base.crop((PANEL_ORIGIN[0], PANEL_ORIGIN[1],
                      PANEL_ORIGIN[0] + PANEL_SIZE[0],
                      PANEL_ORIGIN[1] + PANEL_SIZE[1]))
    img = crop.resize((PANEL_SIZE[0] * factor, PANEL_SIZE[1] * factor),
                      Image.LANCZOS).convert("RGB")
    d = ImageDraw.Draw(img)

    def px(v):
        return int(round(v * factor))

    # --- header: shape value SINE -> MSEG (cover old text + underline) ---
    d.rectangle([px(120), px(12), px(250), px(42)], fill=PANEL)
    f_val = font(FONT_SEMI, 16, factor)
    vw = draw_text(d, 244, 31, "MSEG", f_val, INK, 0.08, 16, scale=factor,
                   align="right")
    d.rectangle([px(244 - vw), px(33), px(244), px(34.6)], fill=UNDER48)

    # --- preview well 16..244 x 60..108 (replaces the 32 px curve strip) ---
    wx0, wy0, wx1, wy1 = 16, 60, 244, 108
    d.rectangle([px(wx0), px(wy0), px(wx1) - 1, px(wy1) - 1], fill=WELL)

    plot = (wx0 + 4, wy0 + 2, wx1 - 4, wy1 - 2)
    gx0, gy0, gx1, gy1 = plot
    zero_y = (gy0 + gy1) / 2.0

    d.line([(px(gx0), px(zero_y)), (px(gx1), px(zero_y))],
           fill=blend(WELL, WHITE, 0.26), width=max(1, factor // 2))

    samples = 200
    pts = []
    for i in range(samples + 1):
        ph = i / samples
        val = curve_y(POINTS, ph)
        pts.append((gx0 + ph * (gx1 - gx0),
                    zero_y - val * (gy1 - gy0) * 0.5))

    glow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.line([(px(x), px(y)) for x, y in pts], fill=GLOW + (90,),
            width=max(1, px(3.0)), joint="curve")
    glow = glow.filter(ImageFilter.GaussianBlur(px(1.6)))
    img = Image.alpha_composite(img.convert("RGBA"), glow).convert("RGB")
    d = ImageDraw.Draw(img)

    d.line([(px(x), px(y)) for x, y in pts], fill=INK,
           width=max(1, int(round(1.6 * factor))), joint="curve")

    h = 1.1
    for (x, y, _c) in POINTS:
        cx = gx0 + x * (gx1 - gx0)
        cy = zero_y - y * (gy1 - gy0) * 0.5
        d.rectangle([px(cx - h), px(cy - h), px(cx + h), px(cy + h)], fill=INK)

    ph_x = gx0 + PLAYHEAD * (gx1 - gx0)
    ph_val = curve_y(POINTS, PLAYHEAD)
    ph_y = zero_y - ph_val * (gy1 - gy0) * 0.5
    d.line([(px(ph_x), px(wy0)), (px(ph_x), px(wy1) - 1)],
           fill=blend(WELL, WHITE, 0.42), width=max(1, factor // 2))
    r = 2.4
    d.ellipse([px(ph_x - r), px(ph_y - r), px(ph_x + r), px(ph_y + r)], fill=WHITE)

    f_edit = font(FONT_SEMI, 14, factor)
    draw_text(d, 236, 76, "EDIT", f_edit, WELL_EDIT, 0.06, 14, scale=factor,
              align="right")

    return img


def main():
    base = Image.open(BASE).convert("RGB")

    # 1) default sheet (point selected)
    sheet = draw_overlay_sheet(preset=PRESET_NAME, selected=(2,), readout="point")

    scrim = Image.new("RGB", base.size, BG)
    ctx = Image.blend(base, scrim, 0.70).convert("RGBA")
    sheet_1x = sheet.resize((SHEET_W, SHEET_H), Image.LANCZOS)
    ox = (base.width - SHEET_W) // 2
    oy = (base.height - SHEET_H) // 2
    ctx.alpha_composite(sheet_1x, (ox, oy))
    ctx.convert("RGB").save(OUT / "mseg-editor-overlay.png")

    detail = sheet.resize((SHEET_W * 2, SHEET_H * 2), Image.LANCZOS)
    detail.convert("RGB").save(OUT / "mseg-editor-overlay-detail.png")

    # 2) preset dropdown open (top right) + right-click menu on a preset name
    sheet_preset = draw_overlay_sheet(preset=PRESET_NAME, selected=(2,),
                                      readout="point")
    sheet_preset = draw_preset_menu(sheet_preset, active=PRESET_NAME,
                                    context_row=3)  # PLUCK
    sheet_preset = draw_preset_context_menu(sheet_preset, 468, 48 + 3 * 28)
    sheet_preset.resize((SHEET_W * 2, SHEET_H * 2), Image.LANCZOS) \
        .convert("RGB").save(OUT / "mseg-editor-preset-menu.png")

    # 3) marquee selection (P2..P3) + right-click context menu
    sx1 = map_x(0, POINTS[1][0])
    sx2 = map_x(0, POINTS[2][0])
    sy_top = map_y(0, max(POINTS[1][1], POINTS[2][1]), PLOT[1], PLOT[3])
    sy_bot = map_y(0, min(POINTS[1][1], POINTS[2][1]), PLOT[1], PLOT[3])
    marquee = (sx1 - 14, sy_top - 14, sx2 + 14, sy_bot + 14)
    sheet_ctx = draw_overlay_sheet(preset=PRESET_NAME, selected=(1, 2),
                                   readout="multi", marquee=marquee)
    # anchor the context menu near the click point (right of the marquee)
    sheet_ctx = draw_context_menu(sheet_ctx, 436, 112)
    sheet_ctx.resize((SHEET_W * 2, SHEET_H * 2), Image.LANCZOS) \
        .convert("RGB").save(OUT / "mseg-editor-context-menu.png")

    # 4) LFO panel preview (MSEG selected)
    panel = draw_panel_preview(base)
    panel.save(OUT / "mseg-lfo-panel-preview.png")

    for name in ("mseg-editor-overlay.png", "mseg-editor-overlay-detail.png",
                 "mseg-editor-preset-menu.png", "mseg-editor-context-menu.png",
                 "mseg-lfo-panel-preview.png"):
        print("wrote", OUT / name)


if __name__ == "__main__":
    main()
