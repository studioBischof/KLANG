"""Stronger theme section-highlight proposals (no build).

Dark / Mid-Dark: main sections clearly lighter (frames stay defined).
Cream: secondary sections darker AND their controls darker so they recede.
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


def recolor(src_png, out_png, mapping, rects):
    im = Image.open(src_png).convert("RGB")
    px = im.load()
    m = {tuple(k): tuple(v) for k, v in mapping.items()}
    for (x, y, w, h) in rects.values():
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                c = px[xx, yy]
                if c in m:
                    px[xx, yy] = m[c]
    im.save(out_png)


# Dark: normal panel #17191C -> #242A31 (36/42/49)
recolor(SRC / "theme_dark.png", OUT / "proposal-dark-v2.png",
        {(23, 25, 28): (36, 42, 49)}, MAIN)

# Mid-Dark: normal panel #2D323B -> #3B4250 (59/66/80)
recolor(SRC / "theme_middark3.png", OUT / "proposal-middark-v2.png",
        {(45, 50, 59): (59, 66, 80)}, MAIN)

# Cream: secondary sections darker + controls darker
cream_mapping = {
    (239, 236, 230): (220, 215, 205),  # panel #DCD7CD
    (246, 244, 239): (234, 229, 220),  # controlCap / activeFill #EAE5DC
    (216, 212, 204): (203, 197, 186),  # controlWell / inactive #CBC5BA
    (207, 202, 192): (190, 184, 173),  # hairline #BEB8AD (secondary frames)
    (194, 189, 179): (178, 172, 162),  # capEdge #B2ACA2
    (183, 177, 166): (170, 164, 154),  # wellInner #AAA49A
}
recolor(SRC / "theme_cream2.png", OUT / "proposal-cream-v2.png",
        cream_mapping, OTHER)
print("wrote stronger proposals to", OUT)
