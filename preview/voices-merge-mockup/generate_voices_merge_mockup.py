"""Generate a mockup of merged VOICES section (GLIDE + HOLD inside VOICES).

Composites existing UI snapshot pixels (Mid-Dark, 1220x696) to preview the
target layout before touching source code:
  VOICES [knobs, VOICE PHASE, STEAL MODE, GLIDE title+row, HOLD title+row]
  AMP (same natural content, stretched to bottom by column flex)
No build required.
"""
from pathlib import Path
from PIL import Image, ImageDraw

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode\klang_before.png")
OUT_DIR = Path(__file__).resolve().parent
OUT_DIR.mkdir(parents=True, exist_ok=True)

BG = (35, 39, 46)
FILL = (45, 50, 59)
BORDER = (67, 74, 86)
ACCENT = (240, 243, 248)

SCALE = 4  # supersample frame edges


def frame(im: Image.Image, box, radius=6):
    """Draw a panel frame matching the snapshot style."""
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


def copy_region(src: Image.Image, im: Image.Image, src_box, dst_xy):
    region = src.crop(src_box)
    im.paste(region, dst_xy)


def paste_glyphs(src: Image.Image, im: Image.Image, src_box, dst_xy, src_ink, dst_ink):
    """Copy text pixels, remapping anti-aliased coverage to another ink colour."""
    region = src.crop(src_box).convert("RGB")
    px = region.load()
    w, h = region.size
    mask = Image.new("L", (w, h))
    mp = mask.load()
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            # Per-channel coverage against FILL toward src_ink
            covs = []
            for ch in range(3):
                denom = src_ink[ch] - FILL[ch]
                covs.append(0.0 if denom == 0 else (c[ch] - FILL[ch]) / denom)
            cov = max(0.0, min(1.0, sum(covs) / 3.0))
            mp[x, y] = int(round(cov * 255))
    ink = Image.new("RGB", (w, h), dst_ink)
    im.paste(ink, dst_xy, mask)


src = Image.open(SRC).convert("RGB")
im = src.copy()
# Clear column 5 (section area) to background
im.paste(Image.new("RGB", (224, 614), BG), (978, 64))

# --- New layout geometry: mirror column 1 (OSC 436 / SCOPE 162) -----------
# VOICES = 436 px like the OSC section on the left. Equal visual gap before
# every title (~25 px from the control row above to the title text):
# spaceBefore: VOICE PHASE 15, STEAL MODE 19, GLIDE 19, HOLD 13
# 32 + 64 + 64 + (15+18+28) + (19+18+28) + (19+18+40) + (13+18+28) + 14 = 436
voices_top, voices_bottom = 64, 499
frame(im, (978, voices_top, 1201, voices_bottom))

# Section header band (title + rule)
copy_region(src, im, (979, 65, 1201, 96), (979, 65))
# Knob rows (unchanged position)
copy_region(src, im, (979, 96, 1201, 224), (979, 96))
# VOICE PHASE block (title + toggle), old top 242 -> new top 239 (-3)
copy_region(src, im, (979, 242, 1201, 288), (979, 239))
# STEAL MODE block (title + toggle), old top 294 -> new top 304 (+10)
copy_region(src, im, (979, 294, 1201, 340), (979, 304))

# GLIDE title (glyphs taken from old GLIDE section header, accent ink)
# title top 369 -> glyph rows 375..381 (dst region starts at top+5)
paste_glyphs(src, im, (990, 473, 1027, 482), (995, 374),
             (216, 221, 230), ACCENT)

# GLIDE row: old node top 492 (content pixels 492..539) -> new node top 387
copy_region(src, im, (990, 492, 1190, 540), (990, 387))

# HOLD title (glyphs "HOLD" from old "VOICE HOLD" header x=1031..1061)
# title top 440 -> glyph rows 446..452
paste_glyphs(src, im, (1031, 383, 1063, 392), (995, 445),
             (216, 221, 230), ACCENT)

# HOLD row (LATCH / KILL buttons): old node 402..430 -> new node 458..486
copy_region(src, im, (990, 402, 1190, 430), (990, 458))

# --- AMP section: flex-grown to 162 px like SCOPE ---------------------------
amp_top, amp_bottom = voices_bottom + 17, 677
frame(im, (978, amp_top, 1201, amp_bottom))
# Old AMP content/title interior y=563..669 shifted up by 46 px
copy_region(src, im, (985, 563, 1195, 670), (985, 517))

full_path = OUT_DIR / "voices-merge-mockup-v4.png"
im.save(full_path)

crop = im.crop((958, 48, 1220, 696)).resize((262 * 2, 648 * 2), Image.Resampling.NEAREST)
crop_path = OUT_DIR / "voices-merge-mockup-v4-crop.png"
crop.save(crop_path)
print("wrote", full_path)
print("wrote", crop_path)
