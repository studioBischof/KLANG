from PIL import Image
import os
base = Image.open(r'docs/screenshot-middark.png').convert('RGB')
panel = Image.open(r'preview/filter-mockups/filter-lp-vintage-ladder.png').convert('RGB').resize((220,284), Image.Resampling.LANCZOS)
base.paste(panel, (260, 68))
out = r'preview/filter-mockups/filter-in-context-middark.png'
base.save(out)
print(out, base.size)
