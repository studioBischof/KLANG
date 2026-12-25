"""Refined section-highlight proposals v4 (no build).

Dark/Mid-Dark: main sections lighter with controls/buttons lifted by the same
delta (smooth, gradient-preserving).
Cream: secondary sections darker; buttons/knob faces use the same colour as
the darkened section panels, wells stay a touch darker for control structure.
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


def lift_surfaces(src_png, out_png, delta, rects):
    im = Image.open(src_png).convert("RGB")
    px = im.load()
    dr, dg, db = delta
    for (x, y, w, h) in rects.values():
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                r, g, b = px[xx, yy]
                # Lift dark neutral surface pixels (panel, caps, wells, rules),
                # leave bright ink, white pointers and the red accent alone.
                if max(r, g, b) < 120:
                    px[xx, yy] = (clamp(r + dr), clamp(g + dg), clamp(b + db))
    im.save(out_png)


def cream_secondary(src_png, out_png, rects):
    im = Image.open(src_png).convert("RGB")
    px = im.load()
    for (x, y, w, h) in rects.values():
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                r, g, b = px[xx, yy]
                neutral_warm = (r - b) <= 35 and (r - g) <= 18 and g >= b
                if neutral_warm and r >= 225:
                    # panel + button/knob faces collapse to the secondary panel
                    px[xx, yy] = (218, 213, 203)  # #DAD5CB
                elif neutral_warm and 160 <= r < 225:
                    px[xx, yy] = (clamp(r - 17), clamp(g - 19),
                                  clamp(b - 22))  # wells/rules/cap edges
    im.save(out_png)


# Dark main: panel #17191C -> #262C34 = +15/+19/+24
lift_surfaces(SRC / "theme_dark.png", OUT / "proposal-dark-v4.png",
              (15, 19, 24), MAIN)
# Mid-Dark main: panel #2D323B -> #3F4757 = +18/+21/+28
lift_surfaces(SRC / "theme_middark3.png", OUT / "proposal-middark-v4.png",
              (18, 21, 28), MAIN)
# Cream secondary
cream_secondary(SRC / "theme_cream2.png", OUT / "proposal-cream-v4.png", OTHER)
print("wrote v4 proposals to", OUT)
