"""Mockup step 3 v3: top row 338 / bottom row 260, proportional graphs.

Feedback from v1:
- AMP/FILTER ENVELOPE graphs at 164 px were too tall/stretched.
- LFO was too tight; move knobs down and use the height for spacing.

v2:
  FILTER 338: graph 128 px (unchanged from v1)
  FILTER ENVELOPE / AMP ENVELOPE 338: graph 128 px (= Filter graph reference), gaps 27 px each
  LFO 260: gaps 12/16/20 px, 4 knobs row at the bottom (14 px margin)
  FILTER MODS 260, MOD MATRIX 260 (5 rows + 14 px margin)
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


im.paste(Image.new("RGB", (704, 614), BG), (258, 64))

# ---------------- Column 2: FILTER 338 / FILTER MODS 260 ----------------
draw_frame((258, 64, 481, 401))
cp((259, 65, 481, 96), (259, 65))
graph = src.crop((270, 96, 470, 185)).resize((200, 128), Image.Resampling.BICUBIC)
im.paste(graph, (270, 96))
cp((259, 193, 481, 221), (259, 232))
cp((259, 229, 481, 293), (259, 268))
cp((259, 303, 481, 349), (259, 342))

draw_frame((258, 418, 481, 677))
cp((259, 380, 481, 638), (259, 419))

# ---------------- Column 3: FILTER ENV 338 / LFO 260 ----------------
# FILTER ENVELOPE: graph 128 (= Filter reference), gap 27, knobs at 251, gap 27, dropdown at 342
draw_frame((498, 64, 721, 401))
cp((499, 65, 721, 96), (499, 65))
graph = src.crop((510, 96, 710, 206)).resize((200, 128), Image.Resampling.BICUBIC)
im.paste(graph, (510, 96))
cp((499, 214, 721, 278), (499, 251))
cp((499, 288, 721, 334), (499, 342))

# LFO 260: gaps 12/16/20, knobs row bottom at y=600..663, margin 14
draw_frame((498, 418, 721, 677))
cp((499, 380, 721, 411), (499, 419))
cp((499, 411, 721, 457), (499, 450))   # Shape
cp((499, 461, 721, 489), (499, 508))   # curve switch
cp((499, 495, 721, 523), (499, 552))   # mode buttons

centres = [532, 583, 634, 685]
circle_src = [
    (534, 533, 583, 582),
    (637, 533, 686, 582),
    (534, 601, 583, 650),
    (637, 601, 686, 650),
]
for cx, box in zip(centres, circle_src):
    small = src.crop(box).resize((39, 39), Image.Resampling.LANCZOS)
    im.paste(small, (cx - 19, 605))

label_crops = [
    ((560, 584, 586, 595), 26),  # RATE
    ((660, 584, 693, 595), 33),  # DELAY
    ((552, 652, 594, 663), 42),  # FADE IN
    ((651, 652, 702, 663), 51),  # FADE OUT
]
for cx, (box, width) in zip(centres, label_crops):
    im.paste(src.crop(box), (cx - width // 2, 652))

# ---------------- Column 4: AMP ENV 338 / MOD MATRIX 260 ----------------
draw_frame((738, 64, 961, 401))
cp((739, 65, 961, 96), (739, 65))
graph = src.crop((750, 96, 950, 206)).resize((200, 128), Image.Resampling.BICUBIC)
im.paste(graph, (750, 96))
cp((739, 214, 961, 278), (739, 251))
cp((739, 288, 961, 334), (739, 342))

draw_frame((738, 418, 961, 677))
cp((739, 380, 961, 429), (739, 419))
row = src.crop((739, 429, 961, 457))
for i in range(5):
    im.paste(row, (739, 419 + 49 + i * 42))

out = OUT_DIR / "step3-layout-mockup-v3.png"
im.save(out)
crop = im.crop((246, 48, 974, 696))
crop = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
crop_path = OUT_DIR / "step3-layout-mockup-v3-crop.png"
crop.save(crop_path)
print("wrote", out)
print("wrote", crop_path)
