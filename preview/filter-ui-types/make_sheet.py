from PIL import Image, ImageDraw, ImageFont
import os
out = os.path.join('preview','filter-ui-types')
names = ["LP K35","LP Vintage Ladder","LP OB-Xd 12 dB","LP OB-Xd 24 dB","LP Diode Ladder","HP K35","HP OB-Xd 12 dB","BP OB-Xd 12 dB","N OB-Xd 12 dB","Multi Xpander","LP Cascade 24 dB","HP Cascade 24 dB","BP Cascade 24 dB","N Cascade 24 dB","Peak Cascade 24 dB","AP Cascade 24 dB"]
imgs=[]
for t in range(16):
    im=Image.open(os.path.join(out,f'type{t}.png')).crop((260,68,480,352)).resize((440,568), Image.Resampling.LANCZOS)
    imgs.append(im)
margin=20; labelh=34; cols=4; rows=4
sheet=Image.new('RGB',(margin+cols*(440+margin), margin+rows*(568+margin+labelh)), '#23272e')
d=ImageDraw.Draw(sheet)
font=ImageFont.truetype(r'C:\Windows\Fonts\verdanab.ttf',22)
for t,im in enumerate(imgs):
    c=t%cols; r=t//cols
    x=margin+c*(440+margin); y=margin+r*(568+margin+labelh)
    d.text((x,y),names[t],font=font,fill='#d8dde6')
    sheet.paste(im,(x,y+labelh))
sheet.save(os.path.join(out,'filter-ui-all-types.png'))
print('ok')
