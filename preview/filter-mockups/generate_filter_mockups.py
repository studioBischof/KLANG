import math, os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join('preview', 'filter-mockups')
os.makedirs(OUT, exist_ok=True)

# Mid-Dark KLANG palette
BG = '#23272e'
PANEL = '#2d323b'
WELL = '#20242b'
HAIR = '#434a56'
WHITE = '#d8dde6'
ACTIVE = '#f0f3f8'
LABEL = '#9aa3b2'
MUTED = '#748091'
ACCENT = '#d93b3b'
KNOB_CAP = '#343b46'
KNOB_EDGE = '#4a5363'
KNOB_SHADOW = '#1a1e24'

SCALE = 4  # supersample; final PNG is 2x actual

def px(v): return int(round(v * SCALE))
def font(size, bold=False):
    path = r'C:\Windows\Fonts\verdanab.ttf' if bold else r'C:\Windows\Fonts\verdana.ttf'
    return ImageFont.truetype(path, px(size))

def rrect(d, box, r, fill=None, outline=None, width=1):
    x0,y0,x1,y1 = [px(v) for v in box]
    d.rounded_rectangle([x0,y0,x1,y1], radius=px(r), fill=fill, outline=outline, width=px(width) if outline else 0)

def text(d, xy, s, f, fill, anchor='la'):
    d.text((px(xy[0]), px(xy[1])), s, font=f, fill=fill, anchor=anchor)

def line(d, pts, fill, width=1.0, joint='curve'):
    d.line([(px(x), px(y)) for x,y in pts], fill=fill, width=max(1,px(width)), joint=joint)

def curve_response(kind, fc, res, drive, freq):
    # Plausible analog-style magnitude curves for the mockup.
    f = freq / fc
    Q = 0.5 + res * 7.0
    den = math.sqrt((1.0 - f*f)**2 + (f/Q)**2)
    if den < 1e-9: den = 1e-9
    if kind == 'lp2': mag = 1.0 / den
    elif kind == 'lp4': mag = (1.0 / den) ** 2
    elif kind == 'hp2': mag = (f*f) / den
    elif kind == 'hp4': mag = (f**4) / (den**2)
    elif kind == 'bp2': mag = (f/Q) / den
    elif kind == 'notch': mag = abs(1.0 - f*f) / den
    elif kind == 'peak':
        band = (f/Q) / den
        mag = math.sqrt(1.0 + (band * (1.0 + res*10.0))**2)
    elif kind == 'allpass':
        mag = 1.0
    else: mag = 1.0
    # Drive lifts the nonlinear filter's apparent input level.
    mag *= 1.0 + drive * 0.45
    return mag

def curve_points(kind, fc=1000.0, res=0.58, drive=0.35, n=160):
    out=[]
    for i in range(n):
        t = i/(n-1)
        hz = 20.0 * (1000.0 ** t)  # 20 Hz .. 20 kHz log
        mag = curve_response(kind, fc, res, drive, hz)
        db = 20.0 * math.log10(max(1e-4, mag))
        db = max(-30.0, min(24.0, db))
        norm = (db + 30.0) / 54.0
        out.append((t, norm))
    return out

def draw_curve(d, box, kind, fc=1000.0, res=0.58, drive=0.35, mini=False):
    x0,y0,x1,y1 = box
    rrect(d, box, 5 if not mini else 2.5, fill=WELL, outline=HAIR if not mini else None, width=0.8)
    if mini:
        pts = curve_points(kind, fc, res, drive, 48)
        pts = [(x0 + 2 + x*(x1-x0-4), y1 - 2 - y*(y1-y0-4)) for x,y in pts]
        if len(pts) > 1:
            line(d, pts, ACTIVE, 1.0)
        return
    pad = 5
    plot = (x0+pad, y0+pad, x1-pad, y1-pad)
    # 0 dB reference line (range -30 .. +24 dB)
    ref = plot[3] - ((30.0 / 54.0) * (plot[3]-plot[1]))
    line(d, [(plot[0], ref), (plot[2], ref)], HAIR, 0.7)
    # subtle frequency grid
    for hz in (100, 1000, 10000):
        t = math.log(hz/20.0) / math.log(1000.0)
        xx = plot[0] + t*(plot[2]-plot[0])
        line(d, [(xx, plot[1]), (xx, plot[3])], '#2a2f38', 0.5)
    pts = curve_points(kind, fc, res, drive, 160)
    path = [(plot[0] + x*(plot[2]-plot[0]), plot[3] - y*(plot[3]-plot[1])) for x,y in pts]
    line(d, path, ACTIVE, 1.55)

def draw_knob(d, cx, cy, radius, value, label, valueText):
    # recess
    rrect(d, (cx-radius-2, cy-radius-2, cx+radius+2, cy+radius+2), radius+2, fill=KNOB_SHADOW)
    # body
    rrect(d, (cx-radius, cy-radius, cx+radius, cy+radius), radius, fill=KNOB_CAP, outline=KNOB_EDGE, width=0.8)
    # inner cap highlight
    rrect(d, (cx-radius+4, cy-radius+4, cx+radius-4, cy+radius-4), radius-4, fill='#39414d', outline='#434c5a', width=0.6)
    # pointer: -135..+135 deg from top
    ang = math.radians(-135.0 + 270.0*max(0.0,min(1.0,value)))
    x2 = cx + math.sin(ang) * (radius-5)
    y2 = cy - math.cos(ang) * (radius-5)
    line(d, [(cx, cy), (x2, y2)], ACTIVE, 1.7)
    text(d, (cx, cy+radius+9), label, font(7.4, True), WHITE, 'ma')
    text(d, (cx, cy+radius+21), valueText, font(7.0, False), LABEL, 'ma')

def draw_dropdown(d, box, caption, value, kind):
    x0,y0,x1,y1 = box
    text(d, (x0, y0-10), caption, font(7.4, True), LABEL)
    rrect(d, box, 4, fill=WELL, outline=HAIR, width=0.9)
    # mini filter curve icon
    icon_w = 22
    if kind != 'folder':
        draw_curve(d, (x0+7, y0+7, x0+7+icon_w, y1-7), kind, mini=True)
    text(d, (x0+7+icon_w+6, (y0+y1)/2), value, font(8.6, False), WHITE, 'lm')
    # red arrow chevron at right
    ax = x1-12; ay=(y0+y1)/2
    line(d, [(ax-4, ay-2), (ax, ay+2), (ax+4, ay-2)], ACCENT, 1.4)

FILTERS = [
    dict(file='lp-k35', title='LP K35', kind='lp2', character='SATURATION', value='Moderate', cutoff='1.00 kHz', res='62 %', drive='35 %', curve_fc=1000),
    dict(file='lp-vintage-ladder', title='LP Vintage Ladder', kind='lp4', character='COMPENSATION', value='Type 1 Comp. (CPU++)', cutoff='1.00 kHz', res='62 %', drive='35 %', curve_fc=850),
    dict(file='lp-obxd-24db', title='LP OB-Xd 24 dB', kind='lp4', character='SLOPE', value='24 dB', cutoff='1.20 kHz', res='58 %', drive='35 %', curve_fc=1200),
    dict(file='lp-diode-ladder', title='LP Diode Ladder', kind='lp4', character='SLOPE', value='24 dB', cutoff='1.00 kHz', res='60 %', drive='40 %', curve_fc=950),
    dict(file='hp-k35', title='HP K35', kind='hp2', character='SATURATION', value='Moderate', cutoff='250 Hz', res='55 %', drive='35 %', curve_fc=250),
    dict(file='bp-obxd-12db', title='BP OB-Xd 12 dB', kind='bp2', character='TYPE', value='Standard', cutoff='1.20 kHz', res='62 %', drive='35 %', curve_fc=1200),
    dict(file='n-obxd-12db', title='N OB-Xd 12 dB', kind='notch', character='TYPE', value='Standard', cutoff='1.20 kHz', res='55 %', drive='35 %', curve_fc=1200),
    dict(file='peak-cascade-24db', title='Peak Cascade 24 dB', kind='peak', character='VARIANT', value='Standard', cutoff='1.20 kHz', res='55 %', drive='35 %', curve_fc=1200),
]

def make_panel(spec):
    W,H = 220,284
    im = Image.new('RGB', (px(W), px(H)), BG)
    d = ImageDraw.Draw(im)
    rrect(d, (0.5,0.5,W-0.5,H-0.5), 6, fill=PANEL, outline=HAIR, width=0.9)
    # section title FILTER + rule
    text(d, (11, 11), 'FILTER', font(9.6, True), WHITE)
    tw = d.textlength('FILTER', font=font(9.6, True)) / SCALE
    line(d, [(11+tw+8, 15.5), (W-11, 15.5)], HAIR, 0.8)
    # graph
    draw_curve(d, (10, 33, W-10, 115), spec['kind'], fc=spec['curve_fc'], res=0.58, drive=0.35)
    # tiny type chip inside graph top-left
    text(d, (16, 39), spec['title'], font(7.0, True), LABEL)
    # three knobs
    ky = 153
    draw_knob(d, 47, ky, 21, 0.55 if spec['kind'] not in ('hp2',) else 0.30, 'CUTOFF', spec['cutoff'])
    draw_knob(d, 110, ky, 21, 0.58, 'RESONANCE', spec['res'])
    draw_knob(d, 173, ky, 21, 0.35, 'DRIVE', spec['drive'])
    # character dropdown
    draw_dropdown(d, (10, 226, W-10, 258), spec['character'], spec['value'], spec['kind'])
    return im.resize((W*2, H*2), Image.Resampling.LANCZOS)

panels = []
for spec in FILTERS:
    p = make_panel(spec)
    p.save(os.path.join(OUT, f"filter-{spec['file']}.png"))
    panels.append(p)

# Overview sheet 4x2
margin = 26
label_h = 36
cell_w, cell_h = panels[0].size
cols, rows = 4, 2
sheet = Image.new('RGB', (margin + cols*(cell_w+margin), margin + rows*(cell_h+margin+label_h)), BG)
sd = ImageDraw.Draw(sheet)
for idx, (spec, p) in enumerate(zip(FILTERS, panels)):
    c, r = idx % cols, idx // cols
    x = margin + c*(cell_w+margin)
    y = margin + r*(cell_h+margin+label_h)
    sd.text((x, y), spec['title'], font=ImageFont.truetype(r'C:\Windows\Fonts\verdanab.ttf', 24), fill=WHITE)
    sheet.paste(p, (x, y+label_h))
sheet.save(os.path.join(OUT, 'filter-overview-middark.png'))

# Open dropdown mockup: folders first, then single entries; mini curves in rows.
DW,DH = 440, 430
im = Image.new('RGB', (px(DW), px(DH)), BG)
d = ImageDraw.Draw(im)
# background panel preview strip
rrect(d, (0.5,0.5,DW-0.5,DH-0.5), 8, fill=PANEL, outline=HAIR, width=0.9)
text(d, (16, 14), 'FILTER', font(11, True), WHITE)
text(d, (16, 34), 'Dropdown mit Filtertyp-Icons (Ordner zuerst, dann Einzeleinträge)', font(8, False), LABEL)
# two columns
lx0, ly0 = 16, 62
col_w = 196
row_h = 34
# Left column
rrect(d, (lx0, ly0, lx0+col_w, ly0+318), 5, fill=WELL, outline=HAIR, width=0.9)
# rows: folders Cascade 24 dB, K35, OB-Xd; singles LP Diode Ladder, LP Vintage Ladder, Multi Xpander
left_rows = [
    ('folder', 'Cascade 24 dB', ''),
    ('folder', 'K35', ''),
    ('folder', 'OB-Xd', ''),
    ('lp4', 'LP Diode Ladder', 'lp4'),
    ('lp4', 'LP Vintage Ladder', 'lp4'),
    ('peak', 'Multi Xpander', 'peak'),
]
for i,(k,label,kind) in enumerate(left_rows):
    y = ly0 + i*row_h
    if i == 2:
        rrect(d, (lx0+2, y+2, lx0+col_w-2, y+row_h-2), 4, fill='#313640')
    if k == 'folder':
        # folder chevron
        cx, cy = lx0+16, y+row_h/2
        line(d, [(cx-2, cy-4), (cx+3, cy), (cx-2, cy+4)], LABEL, 1.2)
        text(d, (lx0+30, y+row_h/2), label, font(9.2, True), WHITE, 'lm')
    else:
        draw_curve(d, (lx0+12, y+8, lx0+44, y+row_h-8), kind, mini=True)
        text(d, (lx0+52, y+row_h/2), label, font(9.0, False), WHITE, 'lm')
# Right column: OB-Xd entries sorted alphabetically
rx0 = lx0 + col_w + 8
rrect(d, (rx0, ly0, rx0+col_w, ly0+232), 5, fill=WELL, outline=HAIR, width=0.9)
text(d, (rx0+12, ly0+10), 'OB-Xd', font(8.6, True), LABEL)
right_rows = [
    ('bp2', 'BP OB-Xd 12 dB'),
    ('hp2', 'HP OB-Xd 12 dB'),
    ('lp2', 'LP OB-Xd 12 dB'),
    ('lp4', 'LP OB-Xd 24 dB'),
    ('notch', 'N OB-Xd 12 dB'),
]
for i,(kind,label) in enumerate(right_rows):
    y = ly0 + 28 + i*row_h
    if label == 'LP OB-Xd 24 dB':
        rrect(d, (rx0+2, y+2, rx0+col_w-2, y+row_h-2), 4, fill='#313640')
        # red selection bar
        d.rounded_rectangle([px(rx0+5), px(y+7), px(rx0+8), px(y+row_h-7)], radius=px(1.5), fill=ACCENT)
        text(d, (rx0+col_w-16, y+row_h/2), '✓', font(9, True), ACCENT, 'rm')
    draw_curve(d, (rx0+14, y+8, rx0+46, y+row_h-8), kind, mini=True)
    text(d, (rx0+54, y+row_h/2), label, font(9.0, False), WHITE, 'lm')
im.resize((DW*2, DH*2), Image.Resampling.LANCZOS).save(os.path.join(OUT, 'filter-dropdown-open-middark.png'))
print('generated', len(panels)+2, 'images in', OUT)
