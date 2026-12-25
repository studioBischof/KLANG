"""v5 proposals (no build):
Dark: main sections tinted subtly red (logo direction) instead of only brighter;
      buttons/controls receive the same warm shift.
Cream: secondary sections darkened by brightness reduction (same hue, clean),
      buttons/knob faces stay on the section panel colour (no muddy beige).
"""
from pathlib import Path
from PIL import Image

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode")
OUT = Path(__file__).resolve().parent
OUT.mkdir(parents=True, exist_ok=True)

MAIN = {
    "macroOsc": (18, 64, 224, 436),
    "filter": (258, 64, 224, 338),
    "filterEnv": (498, 64, 224, 338),
    "ampEnv": (738, 64, 224, 338),
}
OTHER = {
    "scope": (18, 516, 224, 162),
    "filterMods": (258, 418, 224, 260),
    "lfo": (498, 418, 224, 260),
    "modMatrix": (738, 418, 224, 260),
    "voices": (978, 64, 224, 436),
    "amp": (978, 516, 224, 162),
}


def clamp(v):
    return max(0, min(255, int(v)))


# ---- Dark: red-tinted main sections (add warm red shift to dark surfaces) ----
im = Image.open(SRC / "theme_dark.png").convert("RGB")
px = im.load()
for (x, y, w, h) in MAIN.values():
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            r, g, b = px[xx, yy]
            if max(r, g, b) < 120:
                px[xx, yy] = (clamp(r + 19), clamp(g + 5), clamp(b + 5))
im.save(OUT / "proposal-dark-v5-red.png")


# ---- Cream: brightness reduction, buttons = panel colour ----
def cream_secondary(src_png, out_png, panel_target, scale):
    im = Image.open(src_png).convert("RGB")
    px = im.load()
    for (x, y, w, h) in OTHER.values():
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                r, g, b = px[xx, yy]
                neutral_warm = (r - b) <= 35 and (r - g) <= 18 and g >= b
                if neutral_warm and r >= 225:
                    px[xx, yy] = panel_target
                elif neutral_warm and 160 <= r < 225:
                    px[xx, yy] = (clamp(r * scale), clamp(g * scale),
                                  clamp(b * scale))
    im.save(out_png)


# v5a: pure proportional brightness reduction (x0.90), keeps Cream warmth
cream_secondary(SRC / "theme_cream2.png", OUT / "proposal-cream-v5.png",
                (215, 212, 207), 0.90)
# v5b: slightly neutralised stone grey variant
cream_secondary(SRC / "theme_cream2.png", OUT / "proposal-cream-v5-neutral.png",
                (215, 214, 211), 0.90)
print("wrote v5 proposals to", OUT)
