"""Mockup: AMP section with two stacked small knobs left, VOLUME right.

Uses the current headless snapshot (Mid-Dark 1220x696, klang_after2.png).
VOICES/AMP column unchanged; only the AMP section content is recomposed:
  left column center x=1030: VEL > AMP (top), LFO1 > AMP (bottom), 28 px knobs
  right center x=1135: VOLUME unchanged (current 44 px circle + ring)
"""
from pathlib import Path
from PIL import Image

SRC = Path(r"C:\Users\bjoern\AppData\Local\Temp\opencode\klang_after2.png")
OUT_DIR = Path(__file__).resolve().parent
OUT_DIR.mkdir(parents=True, exist_ok=True)

FILL = (45, 50, 59)

src = Image.open(SRC).convert("RGB")
im = src.copy()

# Clear AMP content area below the title band (frame border + title stay)
im.paste(Image.new("RGB", (222, 128), FILL), (979, 549))

# --- VOLUME: copy current cell unchanged (66x72, circle + ring + caption) ---
# Old cell3: x=1124..1189, y=548..619; new center x=1135, y=572
vol_cell = src.crop((1124, 548, 1190, 620))
im.paste(vol_cell, (1035 - 1053, 0)) if False else None
# component width 66 centered at x=1135 -> left 1102
im.paste(vol_cell, (1102, 572))

# --- Small knobs: scale current standard knob visual block 48x49 -> 32x33 ---
knob_block = src.crop((999, 553, 1047, 602)).resize(
    (32, 33), Image.Resampling.LANCZOS
)

# item1 component y=554 -> circle/recess visual top y=555
# item2 component y=610 -> visual top y=611
for cy in (555, 611):
    im.paste(knob_block, (1014, cy))

# Labels copied from the current AMP row (same font/size), centered at x=1030
# label cell rows 606..620 (14 px) -> new label rows 588..602 and 644..658
label1 = src.crop((992, 606, 1054, 620))   # "VEL > AMP", crop width 62
label2 = src.crop((1059, 606, 1121, 620))  # "LFO1 > AMP", crop width 62
im.paste(label1, (1030 - 31, 588))
im.paste(label2, (1030 - 31, 644))

out = OUT_DIR / "amp-layout-mockup.png"
im.save(out)

crop = im.crop((958, 496, 1220, 696))
crop = crop.resize((crop.width * 2, crop.height * 2), Image.Resampling.NEAREST)
crop_path = OUT_DIR / "amp-layout-mockup-crop.png"
crop.save(crop_path)
print("wrote", out)
print("wrote", crop_path)
