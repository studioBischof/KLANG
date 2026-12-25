"""Mockup: Filter 299 px / Filter Mods 299 px; swap LFO and Amp Envelope.

Grid proposal (columns 2-4 rows aligned at 299/299):
  col2: FILTER (graph 80 -> 89 px)  / FILTER MODS
  col3: FILTER ENVELOPE (unchanged) / LFO (compacted to 299 px)
  col4: AMP ENVELOPE (moved up)     / MOD MATRIX (grown to 299 px)
  col5: VOICES / AMP unchanged from the post-merge build

Composited from the current headless snapshot (Mid-Dark 1220x696).
"""
from pathlib import Path
from PIL import Image, ImageDraw

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode\klang_after.png")
OUT_DIR = Path(__file__).resolve().parent
OUT_DIR.mkdir(parents=True, exist_ok=True)

BG = (35, 39, 46)
FILL = (45, 50, 59)
BORDER = (67, 74, 86)
SCALE = 4


def draw_frame(im: Image.Image, box, radius=6):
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


def cp(src: Image.Image, dst: Image.Image, sbox, dxy):
    dst.paste(src.crop(sbox), dxy)


src = Image.open(SRC).convert("RGB")
im = src.copy()

# Clear columns 2-4 (will rebuild them)
im.paste(Image.new("RGB", (704, 614), BG), (258, 64))

# ---------------- Column 2: FILTER 299 / FILTER MODS 299 ----------------
# FILTER (old x=258, top=64, h=290) -> h=299, graph 80 -> 89 px
draw_frame(im, (258, 64, 481, 362))
cp(src, im, (259, 65, 481, 96), (259, 65))  # header band
# filter graph: stretch old 200x80 node to 200x89
graph = src.crop((270, 96, 470, 176)).resize((200, 89), Image.Resampling.BICUBIC)
im.paste(graph, (270, 96))
# lower rows shifted down 9 px
cp(src, im, (259, 184, 481, 212), (259, 193))  # filter type choice
cp(src, im, (259, 220, 481, 284), (259, 229))  # cutoff/res/drive knobs
cp(src, im, (259, 294, 481, 340), (259, 303))  # subtype

# FILTER MODS (old top 370 h308 -> new top 379 h299)
draw_frame(im, (258, 379, 481, 677))
cp(src, im, (259, 371, 481, 668), (259, 380))

# ---------------- Column 3: FILTER ENVELOPE / LFO (compacted) -----------
# FILTER ENVELOPE unchanged (copy full frame)
cp(src, im, (498, 64, 722, 363), (498, 64))

# LFO (old x=738 top=64 h=316) -> moved to x=498 top=379 h=299
draw_frame(im, (498, 379, 721, 677))
cp(src, im, (739, 65, 961, 96), (499, 380))  # header title switch band

# Compact LFO rows: gaps 4 / 6 / 9 / 4 (natural height 299)
# src node tops (old LFO, frame top 64, content 96):
# choice 96, curve 148, buttons 186, knobs1 228, knobs2 302
cp(src, im, (739, 96, 961, 142), (499, 411))    # Shape
cp(src, im, (739, 148, 961, 176), (499, 461))   # curve switch
cp(src, im, (739, 186, 961, 214), (499, 495))   # Mono LFO / Synced / Free
cp(src, im, (739, 228, 961, 292), (499, 532))   # rate / delay knobs
cp(src, im, (739, 302, 961, 366), (499, 600))   # fade in / fade out knobs

# ---------------- Column 4: AMP ENVELOPE / MOD MATRIX -------------------
# AMP ENVELOPE moved up from col3 bottom (x=498 top=379 h=299) to x=738 top=64
cp(src, im, (498, 379, 722, 678), (738, 64))

# MOD MATRIX (old x=738 top=396 h=282 -> new top=379 h=299, content up 17)
draw_frame(im, (738, 379, 961, 677))
cp(src, im, (739, 397, 961, 677), (739, 380))

out = OUT_DIR / "step2-filter-lfo-mockup.png"
im.save(out)

# Detail crop for review (columns 2-4)
crop = im.crop((246, 48, 974, 696))
crop = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
crop_path = OUT_DIR / "step2-filter-lfo-mockup-crop.png"
crop.save(crop_path)
print("wrote", out)
print("wrote", crop_path)
