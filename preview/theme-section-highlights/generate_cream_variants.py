"""Cream test variants (no build):
  1) top graph displays (Filter, Filter Envelope, Amp Envelope) with a lighter
     background in the Cream theme.
  2) secondary sections darker background, but buttons/dropdowns/knobs stay as
     bright as in the top/main sections.
"""
from pathlib import Path
from PIL import Image

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode")
OUT = Path(r"C:\Users\bjoern\Documents\OpenCode\KLANG\preview\theme-section-highlights")

OTHER = {
    "scope": (18, 516, 224, 162),
    "filterMods": (258, 418, 224, 260),
    "lfo": (498, 418, 224, 260),
    "modMatrix": (738, 418, 224, 260),
    "amp": (978, 516, 224, 162),
}
GRAPHS = {
    "filterGraph": (270, 96, 200, 128),
    "filterEnvGraph": (510, 96, 200, 128),
    "ampEnvGraph": (750, 96, 200, 128),
}


def replace_in_rect(px, rect, old, new):
    x0, y0, w, h = rect
    for y in range(y0, y0 + h):
        for x in range(x0, x0 + w):
            if px[x, y] == old:
                px[x, y] = new


# Variant 1: current final Cream + lighter graph wells (#D8D4CC -> #E4E1DB)
im1 = Image.open(OUT / "final-cream.png").convert("RGB")
px1 = im1.load()
for rect in GRAPHS.values():
    replace_in_rect(px1, rect, (216, 212, 204), (228, 225, 219))
im1.save(OUT / "cream-variant1-graphs-lighter.png")

# Variant 2: baseline Cream + secondary section background only darker
# (#EFECE6 -> #D7D4CF); controls keep their full brightness.
im2 = Image.open(SRC / "theme_cream2.png").convert("RGB")
px2 = im2.load()
for rect in OTHER.values():
    replace_in_rect(px2, rect, (239, 236, 230), (215, 212, 207))
im2.save(OUT / "cream-variant2-controls-bright.png")

print("wrote cream variants")
