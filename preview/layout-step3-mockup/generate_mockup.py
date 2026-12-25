"""Mockup step 3: taller top row (338 px), compact bottom row (260 px).

  col2: FILTER 338 (graph 89 -> 128) / FILTER MODS 260
  col3: FILTER ENVELOPE 338 (graph 110 -> 164) / LFO 260 (4 knobs in one row)
  col4: AMP ENVELOPE 338 (graph 110 -> 164) / MOD MATRIX 260 (5 rows fit)

Base: preview/amp-layout-mockup/amp-layout-mockup.png (Mid-Dark, current build
state with merged VOICES and new AMP layout). Mod Matrix rows are tiled to 5
rows to match the user's state (full page).
"""
from pathlib import Path
from PIL import Image, ImageDraw

BASE = Path(r"C:\Users\bjoern\Documents\OpenCode\KLANG\preview\amp-layout-mockup\amp-layout-mockup.png")
OUT_DIR = Path(__file__).resolve().parent
OUT_DIR.mkdir(parents=True, exist_ok=True)

BG = (35, 39, 46)
FILL = (45, 50, 59)
BORDER = (67, 74, 86)
SCALE = 4

src = Image.open(BASE).convert("RGB")
im = src.copy()


def draw_frame(box, radius=6):
    x0, y0, x1, y1 = box
    w, h = x1 - x0 + 1, y1 - y0 + 1
    big = Image.new("RGBA", (w * SCALE, h * SCALE), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle(
        [0, 0, w * SCALE - 1, h * SCALE - 1],
        radius=radius * SCALE,
        fill=FILL + (255,),
        outline=BORDER + (255,),
        width=SCALE,
    )
    small = big.resize((w, h), Image.Resampling.LANCZOS)
    im.paste(small, (x0, y0), small)


def cp(sbox, dxy):
    im.paste(src.crop(sbox), dxy)


# Clear columns 2-4
im.paste(Image.new("RGB", (704, 614), BG), (258, 64))

# ======================== Column 2: FILTER / FILTER MODS ========================
# FILTER top 64 h338 (rows 64..401), graph 89 -> 128
draw_frame((258, 64, 481, 401))
cp((259, 65, 481, 96), (259, 65))  # header
graph = src.crop((270, 96, 470, 185)).resize((200, 128), Image.Resampling.BICUBIC)
im.paste(graph, (270, 96))
# lower rows shift +39
cp((259, 193, 481, 221), (259, 232))  # filter type
cp((259, 229, 481, 293), (259, 268))  # cutoff/res/drive
cp((259, 303, 481, 349), (259, 342))  # compensation subtype

# FILTER MODS bottom 418 h260
draw_frame((258, 418, 481, 677))
cp((259, 380, 481, 638), (259, 419))

# ======================== Column 3: FILTER ENV / LFO ========================
# FILTER ENVELOPE top 64 h338 (rows 64..401), graph 110 -> 164
draw_frame((498, 64, 721, 401))
cp((499, 65, 721, 96), (499, 65))
graph = src.crop((510, 96, 710, 206)).resize((200, 164), Image.Resampling.BICUBIC)
im.paste(graph, (510, 96))
# lower rows shift +54
cp((499, 214, 721, 278), (499, 268))  # ADSR knobs
cp((499, 288, 721, 334), (499, 342))  # Env Mode dropdown

# LFO bottom 418 h260 (rows 418..677): single 4-knob row, compact labels
draw_frame((498, 418, 721, 677))
cp((499, 380, 721, 411), (499, 419))   # header title switch band
cp((499, 411, 721, 457), (499, 450))   # Shape choice (46)
cp((499, 461, 721, 489), (499, 502))   # curve switch (28)
cp((499, 495, 721, 523), (499, 540))   # mode buttons (28)

# 4 small knobs in one row (centres 532, 583, 634, 685), visible block 39 px
centres = [532, 583, 634, 685]
# source LFO knobs in base (2x2 layout):
# row1 circles x 534..582 / 637..685, y 533..581
# row2 circles y 601..649
circle_src = [
    (534, 533, 583, 582),  # rate
    (637, 533, 686, 582),  # delay
    (534, 601, 583, 650),  # fade in
    (637, 601, 686, 650),  # fade out
]
for cx, box in zip(centres, circle_src):
    small = src.crop(box).resize((39, 39), Image.Resampling.LANCZOS)
    im.paste(small, (cx - 19, 587))

# Compact labels cropped from base LFO labels (same glyphs, no "LFO1 " prefix)
label_crops = [
    ((560, 584, 586, 595), 26),  # RATE
    ((660, 584, 693, 595), 33),  # DELAY
    ((552, 652, 594, 663), 42),  # FADE IN
    ((651, 652, 702, 663), 51),  # FADE OUT
]
for cx, (box, width) in zip(centres, label_crops):
    im.paste(src.crop(box), (cx - width // 2, 635))

# ======================== Column 4: AMP ENV / MOD MATRIX ========================
# AMP ENVELOPE top 64 h338 (rows 64..401), graph 110 -> 164
draw_frame((738, 64, 961, 401))
cp((739, 65, 961, 96), (739, 64 + 1))
graph = src.crop((750, 96, 950, 206)).resize((200, 164), Image.Resampling.BICUBIC)
im.paste(graph, (750, 96))
cp((739, 214, 961, 278), (739, 268))
cp((739, 288, 961, 334), (739, 342))

# MOD MATRIX bottom 418 h260
draw_frame((738, 418, 961, 677))
# header/title + column captions (base rows 380..428 -> new 419..467)
cp((739, 380, 961, 429), (739, 419))
# five mod rows tiled from base first row (base y 429..456, 28 high)
row = src.crop((739, 429, 961, 457))
for i in range(5):
    im.paste(row, (739, 419 + 49 + i * 42))

out = OUT_DIR / "step3-layout-mockup.png"
im.save(out)

crop = im.crop((246, 48, 974, 696))
crop = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
crop_path = OUT_DIR / "step3-layout-mockup-crop.png"
crop.save(crop_path)
print("wrote", out)
print("wrote", crop_path)
