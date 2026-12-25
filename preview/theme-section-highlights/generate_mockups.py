"""Theme section-highlight proposals (no build): recolor section panel fills.

Main sections: macroOsc (OSC), filter, filterEnv, ampEnv.
Dark / Mid-Dark: main sections slightly lighter.
Cream: main sections stay; the other six sections become slightly darker.
"""
from pathlib import Path
from PIL import Image

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode")
OUT = Path(__file__).resolve().parent
OUT.mkdir(parents=True, exist_ok=True)

# Current layout frame rectangles (x, y, w, h): from the latest layout dump.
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


def recolor(src_png, out_png, old, new, rects):
    im = Image.open(src_png).convert("RGB")
    px = im.load()
    old_t = tuple(old)
    new_t = tuple(new)
    for name, (x, y, w, h) in rects.items():
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if px[xx, yy] == old_t:
                    px[xx, yy] = new_t
    im.save(out_png)


# Dark: normal panel #17191C -> highlighted #1F2328
recolor(SRC / "theme_dark.png", OUT / "proposal-dark.png",
        (23, 25, 28), (31, 35, 40), MAIN)

# Mid-Dark: normal panel #2D323B -> highlighted #353B46
recolor(SRC / "theme_middark3.png", OUT / "proposal-middark.png",
        (45, 50, 59), (53, 59, 70), MAIN)

# Cream: main keeps #EFECE6; other sections darker #E8E4DC (recommended)
recolor(SRC / "theme_cream2.png", OUT / "proposal-cream.png",
        (239, 236, 230), (232, 228, 220), OTHER)

# Cream alternative (stronger darkening #E4E0D7)
recolor(SRC / "theme_cream2.png", OUT / "proposal-cream-strong.png",
        (239, 236, 230), (228, 224, 215), OTHER)

print("wrote proposals to", OUT)
