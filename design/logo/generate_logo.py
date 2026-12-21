# -*- coding: utf-8 -*-
import os, math
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

OUT = r"C:\Users\bjoern\Documents\OpenCode\KLANG\design\logo"
os.makedirs(OUT, exist_ok=True)

VERDANA_B = r"C:\Windows\Fonts\verdanab.ttf"
VERDANA_R = r"C:\Windows\Fonts\verdana.ttf"

def fmt(v):
    return format(round(v, 2), 'g')

def text_path(fontfile, text, em_px):
    """Return SVG path d in px, origin at text start / baseline, y down."""
    t = TTFont(fontfile)
    upem = t["head"].unitsPerEm
    gs = t.getGlyphSet()
    cmap = t.getBestCmap()
    hmtx = t["hmtx"]
    s = em_px / upem
    out = SVGPathPen(gs, ntos=fmt)
    cursor = 0.0
    for ch in text:
        gname = cmap[ord(ch)]
        pen = TransformPen(out, (s, 0, 0, -s, cursor, 0.0))
        gs[gname].draw(pen)
        cursor += hmtx[gname][0] * s
    return out.getCommands(), cursor

# Plugin header metrics (1x px): JUCE default font on Windows = Verdana.
# JUCE font height 26 = (hhea ascent 2059 + descent 430)/2048 = 1.21484 em
LINE = (2059 + 430) / 2048.0
logo_em = 26.0 / LINE            # 21.401 px
sub_em  = 10.5 / LINE            # 8.642 px

word_d, word_w = text_path(VERDANA_B, "KLANG", logo_em)
sub_d,  sub_w  = text_path(VERDANA_R, "MI inspired polyphonic Synthesizer", sub_em)
print("logo em", logo_em, "width", word_w)
print("sub em", sub_em, "width", sub_w)

# Text origins as drawn by the plugin labels (Label border left = 5 px)
word_x, word_base = 23.0, 34.5
sub_x, sub_base   = 25.0, 50.4

# Sine waves (mark geometry, viewBox 204x222, center 111)
MW, MH, MID, X0, X1 = 204.0, 222.0, 111.0, 7.0, 197.0
def sine_path(x0, x1, mid_y, amp, quarters=4):
    W = x1 - x0
    h = W / quarters
    k = 2 * math.pi / W
    d = f"M {fmt(x0)} {fmt(mid_y)}"
    for i in range(quarters):
        t0, t1 = i / quarters, (i + 1) / quarters
        xa, xb = x0 + W * t0, x0 + W * t1
        ya = mid_y + amp * math.sin(2 * math.pi * t0)
        yb = mid_y + amp * math.sin(2 * math.pi * t1)
        ma = amp * k * math.cos(2 * math.pi * t0)
        mb = amp * k * math.cos(2 * math.pi * t1)
        d += f" C {fmt(xa + h/3)} {fmt(ya + ma*h/3)}, {fmt(xb - h/3)} {fmt(yb - mb*h/3)}, {fmt(xb)} {fmt(yb)}"
    return d

waves = [
    ("outer",  100.0, 0.38, 12.0),
    ("middle",  74.0, 0.62, 12.0),
    ("inner",   50.0, 1.00, 12.0),  # all three 12 units: legible at 24 px
]
wave_paths = [(name, sine_path(X0, X1, MID, amp), op, sw) for name, amp, op, sw in waves]
wave_inner = "\n".join(
    f'    <path d="{d}" stroke-opacity="{fmt(op)}"/>'
    for _, d, op, _ in wave_paths
)

# ---- 1) standalone mark -----------------------------------------------------
mark = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {fmt(MW)} {fmt(MH)}" width="{fmt(MW)}" height="{fmt(MH)}" role="img" aria-labelledby="kw-t kw-d">
  <title id="kw-t">KLANG waves</title>
  <desc id="kw-d">Three overlapping sine waves. The smallest wave is the highlight red; the middle and the highest wave are attenuated.</desc>
  <!--
    One full sine period, both ends anchored on the same point.
    Amplitudes (outer -&gt; inner): 100 / 74 / 50 units
    Attenuation: outer 38 %, middle 62 %, inner 100 % (highlight accent)
    Stroke 12 units for all three waves, round caps (soft ends, no glow).
  -->
  <g fill="none" stroke="#D93B3B" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">
{wave_inner}
  </g>
</svg>
'''
with open(os.path.join(OUT, "klang-waves.svg"), "w", encoding="utf-8") as f:
    f.write(mark)

# ---- 2) full lockups (outlined Verdana, 1x plugin geometry) ------------------
GAP = 1.1                       # G -> wave gap in plugin px (tight to the G)
WAVE_H = 24.0                   # 1.54 x Verdana cap height (15.6 px)
WAVE_W = WAVE_H * MW / MH
wave_x = word_x + word_w + GAP
wave_top = 26.7 - WAVE_H / 2.0  # centered on cap centre (cap top 18.9, baseline 34.5)
print("word right", word_x + word_w, "wave", wave_x, wave_top, wave_x + WAVE_W)
print("sub right", sub_x + sub_w)

PAD_X, PAD_TOP, PAD_BOT = 4.0, 4.0, 4.2
vx = word_x - PAD_X
vy = wave_top - PAD_TOP
vw = (sub_x + sub_w) - vx + PAD_X
vh = (sub_base + 2.2) - vy + PAD_BOT

def lockup(bg, word_col, sub_col, accent):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="{fmt(vx)} {fmt(vy)} {fmt(vw)} {fmt(vh)}" width="{fmt(vw*4)}" height="{fmt(vh*4)}" role="img" aria-labelledby="kl-t kl-d">
  <title id="kl-t">KLANG — MI inspired polyphonic Synthesizer</title>
  <desc id="kl-d">Wordmark in the synthesizer UI font (Verdana Bold), followed directly by three sine waves and the subtitle in Verdana Regular.</desc>
  <rect x="{fmt(vx)}" y="{fmt(vy)}" width="{fmt(vw)}" height="{fmt(vh)}" fill="{bg}"/>
  <g transform="translate({fmt(word_x)} {fmt(word_base)})" fill="{word_col}">
    <path d="{word_d}"/>
  </g>
  <g transform="translate({fmt(sub_x)} {fmt(sub_base)})" fill="{sub_col}">
    <path d="{sub_d}"/>
  </g>
  <g transform="translate({fmt(wave_x)} {fmt(wave_top)}) scale({fmt(WAVE_H / MH)})" fill="none" stroke="{accent}" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">
{wave_inner}
  </g>
</svg>
'''
with open(os.path.join(OUT, "klang-logo-dark.svg"), "w", encoding="utf-8") as f:
    f.write(lockup("#15171A", "#EEF0F4", "#989DA6", "#D93B3B"))
with open(os.path.join(OUT, "klang-logo-cream.svg"), "w", encoding="utf-8") as f:
    f.write(lockup("#EAE7E1", "#6D6962", "#9A958C", "#C8372D"))

# also remove superseded lockup files
for old in ("klang-waves-lockup-dark.svg", "klang-waves-lockup-cream.svg"):
    p = os.path.join(OUT, old)
    if os.path.exists(p):
        os.remove(p)

# ---- 3) header preview (actual plugin geometry, outlined text) ---------------
themes = {
    "dark":  dict(page="#0E0F11", bar="#15171A", hair="#2A2D32", word="#EEF0F4", sub="#989DA6",
                  accent="#D93B3B", btn="#22252A", btnLine="#2A2D32", label="#626770"),
    "cream": dict(page="#E5E2DC", bar="#EAE7E1", hair="#CFCAC0", word="#6D6962", sub="#9A958C",
                  accent="#C8372D", btn="#F6F4EF", btnLine="#C2BDB3", label="#9A958C"),
}

def header_svg(t, wave=None, label=""):
    th = themes[t]
    p = []
    p.append(f'<rect width="1220" height="64" fill="{th["bar"]}"/>')
    p.append(f'<line x1="0" y1="63.5" x2="1220" y2="63.5" stroke="{th["hair"]}"/>')
    p.append(f'<g transform="translate({fmt(word_x)} {fmt(word_base)})" fill="{th["word"]}"><path d="{word_d}"/></g>')
    p.append(f'<g transform="translate({fmt(sub_x)} {fmt(sub_base)})" fill="{th["sub"]}"><path d="{sub_d}"/></g>')
    p.append(f'<rect x="244" y="18" width="28" height="28" rx="4" fill="{th["btn"]}" stroke="{th["btnLine"]}"/>')
    p.append(f'<rect x="274" y="18" width="28" height="28" rx="4" fill="{th["btn"]}" stroke="{th["btnLine"]}"/>')
    p.append(f'<text x="258" y="35" text-anchor="middle" font-family="Verdana, sans-serif" font-size="11" fill="{th["label"]}">&#8249;</text>')
    p.append(f'<text x="288" y="35" text-anchor="middle" font-family="Verdana, sans-serif" font-size="11" fill="{th["label"]}">&#8250;</text>')
    p.append(f'<text x="258" y="56" text-anchor="middle" font-family="Verdana, sans-serif" font-size="6.5" fill="{th["label"]}">UNDO</text>')
    p.append(f'<text x="288" y="56" text-anchor="middle" font-family="Verdana, sans-serif" font-size="6.5" fill="{th["label"]}">REDO</text>')
    if wave:
        H = wave["h"]; Ww = H * MW / MH
        x = wave.get("x", wave_x)
        top = 26.7 + wave.get("dy", 0.0) - H / 2.0
        p.append(f'<g transform="translate({fmt(x)} {fmt(top)}) scale({fmt(H / MH)})" fill="none" stroke="{th["accent"]}" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">')
        p.append(wave_inner)
        p.append('</g>')
        p.append(f'<line x1="{fmt(x)}" y1="0" x2="{fmt(x)}" y2="64" stroke="{th["accent"]}" stroke-opacity="0.35" stroke-dasharray="2 3" stroke-width="0.5"/>')
        p.append(f'<line x1="{fmt(x + Ww)}" y1="0" x2="{fmt(x + Ww)}" y2="64" stroke="{th["accent"]}" stroke-opacity="0.35" stroke-dasharray="2 3" stroke-width="0.5"/>')
    return f'<svg class="hdr" viewBox="0 0 1220 64" width="1220" height="64" role="img" aria-label="{label}">\n' + "\n".join(p) + "\n</svg>"

variants = [
    ("A", "Empfehlung · 24 px, direkt am G",
     "Abstand G → Welle: 1,1 px (halbiert). Welle 24 px hoch (1,54 × Versalhöhe); Unterkante 38,7 px, Untertitel-Glyphen beginnen bei y ≈ 44 – 5,4 px Luft. Untertitel bleibt bei 10,5 px, unserer Verdana.",
     [("dark", dict(h=24.0)), ("cream", dict(h=24.0))]),
    ("B", "Größer · 26,5 px (Mockup-Proportion)",
     "Welle 26,5 px hoch (1,7 × Versalhöhe), Unterkante 40 px, 4 px Luft. Volle Mockup-Wirkung, ebenfalls kollisionsfrei.",
     [("dark", dict(h=26.5))]),
    ("C", "Zu groß · Welle läuft in den Untertitel",
     "Welle 32 px hoch und tiefer zentriert (wie im großen Mockup-Verhältnis 0,36 × Wortbreite): Unterkante 49 px, die Wellenspitze steht in „polyphonic“.",
     [("dark", dict(h=32.0, dy=2.0))]),
    ("D", "Abgesetzt hinter dem Untertitel",
     "Volle Größe (27 px), aber erst ab x = 183 (6 px nach Untertitel-Ende 177): kollisionsfrei, aber 78 px Abstand zum G und nur 20 px bis Undo.",
     [("dark", dict(h=27.0, x=(sub_x + sub_w + 6.0)))]),
]

cards = ""
for key, title, desc, rows in variants:
    cards += f'<section class="card"><div class="cardHead"><span class="tag">{key}</span><h2>{title}</h2></div><p class="desc">{desc}</p>\n'
    for theme, wv in rows:
        svg = header_svg(theme, wv, f"Variante {key} {theme}")
        zoom = svg.replace('viewBox="0 0 1220 64" width="1220" height="64"',
                           'viewBox="10 0 240 64" width="720" height="192"')
        cards += f'<div class="rowLabel">{theme.title()} · 1× (1220 × 64 px Header)</div>\n<div class="frame">{svg}</div>\n'
        cards += f'<div class="rowLabel">Zoom 3× · Schrift + Welle + Untertitel</div>\n<div class="frame zoom">{zoom}</div>\n'
    cards += "</section>\n"

html = f'''<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<title>KLANG · Sinus-Logo — Header-Mockups</title>
<style>
  :root {{ color-scheme: dark; }}
  * {{ box-sizing: border-box; }}
  body {{ margin: 0; padding: 28px; background: #0B0C0E; color: #D8DDE6; font: 14px/1.5 "Segoe UI", Verdana, sans-serif; }}
  h1 {{ font-size: 20px; margin: 0 0 4px; color: #EEF0F4; }}
  .lead {{ color: #989DA6; max-width: 980px; margin: 0 0 24px; }}
  .card {{ background: #101215; border: 1px solid #20242A; border-radius: 8px; padding: 18px 18px 22px; margin: 0 0 22px; }}
  .cardHead {{ display: flex; align-items: center; gap: 10px; }}
  .cardHead h2 {{ font-size: 15px; margin: 0; color: #EEF0F4; }}
  .tag {{ display: inline-block; width: 24px; height: 24px; line-height: 24px; text-align: center; border-radius: 5px; background: #D93B3B; color: #fff; font-weight: 700; font-size: 13px; flex: none; }}
  .desc {{ color: #989DA6; margin: 8px 0 14px; max-width: 1000px; }}
  .rowLabel {{ font-size: 11px; letter-spacing: .08em; text-transform: uppercase; color: #626770; margin: 14px 0 5px; }}
  .frame {{ display: block; width: fit-content; max-width: 100%; line-height: 0; border-radius: 6px; overflow: hidden; box-shadow: 0 0 0 1px #2A2D32; }}
  svg.hdr {{ display: block; max-width: 100%; height: auto; }}
  .markBox {{ display: flex; gap: 28px; align-items: flex-end; flex-wrap: wrap; padding: 20px; background: #15171A; border-radius: 8px; border: 1px solid #20242A; margin-bottom: 22px; }}
  .markBox .m {{ text-align: center; color: #626770; font-size: 11px; }}
  .markBox .m svg {{ display: block; margin: 0 auto 8px; }}
  .lockups {{ display: flex; gap: 20px; flex-wrap: wrap; margin-bottom: 22px; }}
  .lockups img {{ display: block; max-width: 100%; border-radius: 6px; box-shadow: 0 0 0 1px #2A2D32; }}
</style>
</head>
<body>
<h1>KLANG · Sinus-Logo — Header-Mockups in echten Plugin-Maßen</h1>
<p class="lead">Schrift = aktuelle Synthesizer-Schrift (JUCE-Standard auf Windows: Verdana; Logo 26 px Bold ≈ 82,2 px breit, Untertitel 10,5 px Regular ≈ 151,7 px breit). Glyphen links bei x = 23 / 25 (Label-Innenabstand 5 px), Undo/Redo bei x = 244. Der rote Vollpunkt entfällt; die Welle sitzt 1,1 px nach dem G. Gestrichelte Marken = linke/rechte Wellenkante.</p>

<div class="lockups">
  <img src="klang-logo-dark.svg" alt="KLANG Logo dunkles Theme" width="620">
  <img src="klang-logo-cream.svg" alt="KLANG Logo Cream-Theme" width="620">
</div>

<div class="markBox">
  <div class="m"><svg width="90" height="98" viewBox="0 0 204 222" fill="none" stroke="#D93B3B" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">{wave_inner}</svg>Mark · 204 × 222</div>
  <div class="m"><svg width="45" height="49" viewBox="0 0 204 222" fill="none" stroke="#D93B3B" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">{wave_inner}</svg>45 px</div>
  <div class="m"><svg width="24" height="26" viewBox="0 0 204 222" fill="none" stroke="#D93B3B" stroke-width="12" stroke-linecap="round" stroke-linejoin="round">{wave_inner}</svg>24 px (Header)</div>
</div>

{cards}
</body>
</html>
'''
with open(os.path.join(OUT, "header-preview.html"), "w", encoding="utf-8") as f:
    f.write(html)

print("viewBox", fmt(vx), fmt(vy), fmt(vw), fmt(vh))
print("files", sorted(os.listdir(OUT)))
