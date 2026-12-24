import math, os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join('preview', 'adsr-mockups')
os.makedirs(OUT, exist_ok=True)

BG='#23272e'; PANEL='#2d323b'; WELL='#20242b'; HAIR='#434a56'
WHITE='#d8dde6'; ACTIVE='#f0f3f8'; LABEL='#9aa3b2'; MUTED='#748091'
ACCENT='#d93b3b'; KNOB_CAP='#343b46'; KNOB_EDGE='#4a5363'; KNOB_SHADOW='#1a1e24'
SCALE=4

def px(v): return int(round(v*SCALE))
def font(size,bold=False):
    p=r'C:\Windows\Fonts\verdanab.ttf' if bold else r'C:\Windows\Fonts\verdana.ttf'
    return ImageFont.truetype(p, px(size))
def rrect(d,box,r,fill=None,outline=None,width=1):
    x0,y0,x1,y1=[px(v) for v in box]
    d.rounded_rectangle([x0,y0,x1,y1],radius=px(r),fill=fill,outline=outline,width=px(width) if outline else 0)
def text(d,xy,s,f,fill,anchor='la'):
    d.text((px(xy[0]),px(xy[1])),s,font=f,fill=fill,anchor=anchor)
def line(d,pts,fill,width=1.0,joint='curve'):
    d.line([(px(x),px(y)) for x,y in pts],fill=fill,width=max(1,px(width)),joint=joint)

def smooth_seg(x0,x1,n=24):
    return [x0 + (x1-x0)*i/(n-1) for i in range(n)]

def seg_progress(p, shape, rising, mode):
    p=max(0.0,min(1.0,p))
    if shape=='linear':
        sp=p
    elif shape=='up':
        sp=math.sqrt(p) if rising else 1.0-math.sqrt(1.0-p)
    else:
        sp=(p**3) if rising else 1.0-(1.0-p)**3
    if mode=='analog':
        # Analog Fast: rounded exponential-like shaping, softer than Digital.
        ab=(1.0-math.exp(-4.0*p))/(1.0-math.exp(-4.0))
        sp=0.58*sp + 0.42*ab
    return max(0.0,min(1.0,sp))

def dresser(d, box, p, lo, hi):
    x0,y0,x1,y1=box
    return (x0+p*(x1-x0), y1 - (lo + (hi-lo)*p)*(y1-y0))

def build_env_points(shape_a,shape_d,shape_r,mode,S=0.55):
    # Segment widths in plot-normalised x: A, D, S, R
    widths=[0.24,0.25,0.19,0.32]
    bounds=[0.0,widths[0],widths[0]+widths[1],widths[0]+widths[1]+widths[2],1.0]
    pts=[]
    # Attack 0 -> 1
    for p in [i/(47) for i in range(48)]:
        q=seg_progress(p,shape_a,True,mode)
        pts.append((bounds[0]+p*(bounds[1]-bounds[0]), q))
    # Decay 1 -> S
    for p in [i/(47) for i in range(1,48)]:
        q=seg_progress(p,shape_d,False,mode)
        pts.append((bounds[1]+p*(bounds[2]-bounds[1]), 1.0 + (S-1.0)*q))
    # Sustain
    for p in [i/(11) for i in range(1,12)]:
        pts.append((bounds[2]+p*(bounds[3]-bounds[2]), S))
    # Release S -> 0
    for p in [i/(47) for i in range(1,48)]:
        q=seg_progress(p,shape_r,False,mode)
        pts.append((bounds[3]+p*(bounds[4]-bounds[3]), S*(1.0-q)))
    return pts,bounds

def draw_graph(d, box, shape_a, shape_d, shape_r, mode, highlight=None, show_shape_tags=False):
    x0,y0,x1,y1=box
    rrect(d,box,5,fill=WELL,outline=HAIR,width=0.9)
    plot=(x0+7,y0+22,x1-7,y1-16)
    pts,bounds=build_env_points(shape_a,shape_d,shape_r,mode)
    # segment dividers and labels
    for i,b in enumerate(bounds):
        xx=plot[0]+b*(plot[2]-plot[0])
        if 0<i<4:
            line(d,[(xx,plot[1]),(xx,plot[3])],'#343b46',0.7)
    # highlight clickable segment
    if highlight in ('A','D','R'):
        idx={'A':0,'D':1,'R':3}[highlight]
        bx0=plot[0]+bounds[idx]*(plot[2]-plot[0])
        bx1=plot[0]+bounds[idx+1]*(plot[2]-plot[0])
        rrect(d,(bx0+1,plot[1]-2,bx1-1,plot[3]+2),4,fill=None,outline=ACCENT,width=1.1)
    # subtle baseline
    line(d,[(plot[0],plot[3]+1),(plot[2],plot[3]+1)],'#343b46',0.7)
    # mode chip
    text(d,(x0+9,y0+7),('ANALOG FAST' if mode=='analog' else 'DIGITAL FAST'),font(7.0,True),LABEL)
    # curve
    path=[]
    for nx,ny in pts:
        path.append((plot[0]+nx*(plot[2]-plot[0]), plot[3]-ny*(plot[3]-plot[1])))
    line(d,path,ACTIVE,1.55)
    # A D S R labels at bottom
    for i,lbl in enumerate(['A','D','S','R']):
        xx=plot[0]+(bounds[i]+bounds[i+1])*0.5*(plot[2]-plot[0])
        text(d,(xx,y1-11),lbl,font(6.6,True),MUTED,'ma')
    if show_shape_tags:
        for idx,lbl,sh in [(0,'A',shape_a),(1,'D',shape_d),(3,'R',shape_r)]:
            xx=plot[0]+(bounds[idx]+bounds[idx+1])*0.5*(plot[2]-plot[0])
            tag={'linear':'LIN','up':'UP','down':'DOWN'}[sh]
            text(d,(xx,plot[1]+2),tag,font(5.8,False),MUTED,'ma')

def draw_knob(d,cx,cy,radius,value,label,valueText):
    rrect(d,(cx-radius-2,cy-radius-2,cx+radius+2,cy+radius+2),radius+2,fill=KNOB_SHADOW)
    rrect(d,(cx-radius,cy-radius,cx+radius,cy+radius),radius,fill=KNOB_CAP,outline=KNOB_EDGE,width=0.8)
    rrect(d,(cx-radius+4,cy-radius+4,cx+radius-4,cy+radius-4),radius-4,fill='#39414d',outline='#434c5a',width=0.6)
    ang=math.radians(-135.0+270.0*max(0.0,min(1.0,value)))
    x2=cx+math.sin(ang)*(radius-5); y2=cy-math.cos(ang)*(radius-5)
    line(d,[(cx,cy),(x2,y2)],ACTIVE,1.6)
    text(d,(cx,cy+radius+7),label,font(6.6,True),WHITE,'ma')
    text(d,(cx,cy+radius+17),valueText,font(6.2,False),LABEL,'ma')

def draw_dropdown(d,box,caption,value):
    x0,y0,x1,y1=box
    text(d,(x0,y0-10),caption,font(7.2,True),LABEL)
    rrect(d,box,4,fill=WELL,outline=HAIR,width=0.9)
    text(d,(x0+8,(y0+y1)/2),value,font(8.4,False),WHITE,'lm')
    ax=x1-12; ay=(y0+y1)/2
    line(d,[(ax-4,ay-2),(ax,ay+2),(ax+4,ay-2)],ACCENT,1.3)

def make_panel(mode,shape_a,shape_d,shape_r,title='AMP ENVELOPE',highlight=None,show_tags=False):
    W,H=224,299
    im=Image.new('RGB',(px(W),px(H)),BG); d=ImageDraw.Draw(im)
    rrect(d,(0.5,0.5,W-0.5,H-0.5),6,fill=PANEL,outline=HAIR,width=0.9)
    text(d,(12,11),title,font(9.0,True),WHITE)
    # dim second page hint for envelope panels
    if title=='AMP ENVELOPE':
        text(d,(12+d.textlength(title,font=font(9.0,True))/SCALE+12,11),'SEQUENCER',font(8.4,True),MUTED)
    elif title.startswith('FILTER'):
        text(d,(12+d.textlength(title,font=font(9.0,True))/SCALE+12,11),'AUX ENVELOPE',font(8.4,True),MUTED)
    tw=d.textlength(title,font=font(9.0,True))/SCALE
    # small rule between/after titles? keep like screenshot title row
    # graph
    draw_graph(d,(12,34,212,144),shape_a,shape_d,shape_r,mode,highlight,show_tags)
    # 4 knobs
    ky=172; radius=18.5
    xs=[12+25,12+25+50,12+25+100,12+25+150]
    labels=['ATTACK','DECAY','SUSTAIN','RELEASE']
    values=['0.25 s','0.35 s','55 %','0.50 s']
    knobvals=[0.30,0.42,0.55,0.38]
    for x,l,v,kv in zip(xs,labels,values,knobvals):
        draw_knob(d,x,ky,radius,kv,l,v)
    # env mode dropdown
    disp={'analog':'Analog Fast','digital':'Digital Fast'}[mode]
    draw_dropdown(d,(12,244,212,274),'ENV MODE',disp)
    return im.resize((W*2,H*2),Image.Resampling.LANCZOS)

modes=[('analog','Analog Fast'),('digital','Digital Fast')]
shapes=[('linear','Linear'),('up','Curve Up'),('down','Curve Down')]
panel_cache={}
for mode,_ in modes:
    for sh,_ in shapes:
        panel_cache[(mode,sh)]=make_panel(mode,sh,sh,sh)

# Overview 3x2 at 2x
margin=24; labelh=34; cw,ch=224*2,299*2
sheet=Image.new('RGB',(margin+3*(cw+margin), margin+2*(ch+margin+labelh)), BG)
sd=ImageDraw.Draw(sheet)
for r,(mode,mlabel) in enumerate(modes):
    for c,(sh,slabel) in enumerate(shapes):
        x=margin+c*(cw+margin); y=margin+r*(ch+margin+labelh)
        sd.text((x,y),f'{mlabel} / {slabel}',font=ImageFont.truetype(r'C:\Windows\Fonts\verdanab.ttf',24),fill=WHITE)
        sheet.paste(panel_cache[(mode,sh)],(x,y+labelh))
sheet.save(os.path.join(OUT,'adsr-overview-middark.png'))

# Interaction mockup: highlight attack segment in curve up state + tags on A/D/R
p=make_panel('analog','up','linear','up',highlight='A',show_tags=True)
p.save(os.path.join(OUT,'adsr-click-attack-middark.png'))
p2=make_panel('digital','linear','down','up',highlight='D',show_tags=True)
p2.save(os.path.join(OUT,'adsr-click-decay-middark.png'))
p3=make_panel('digital','linear','linear','up',highlight='R',show_tags=True)
p3.save(os.path.join(OUT,'adsr-click-release-middark.png'))

# In-context: use latest screenshot with new filter panel if present, else docs screenshot
base_path=os.path.join('preview','filter-ui-build-middark.png')
if not os.path.exists(base_path): base_path=os.path.join('docs','screenshot-middark.png')
base=Image.open(base_path).convert('RGB')
# filter envelope frame 498,64 224x299; amp envelope frame 498,379 224x299
env_filter=make_panel('analog','linear','linear','linear',title='FILTER ENVELOPE').resize((224,299),Image.Resampling.LANCZOS)
env_amp=make_panel('analog','linear','linear','linear',title='AMP ENVELOPE').resize((224,299),Image.Resampling.LANCZOS)
base.paste(env_filter,(498,64))
base.paste(env_amp,(498,379))
base.save(os.path.join(OUT,'adsr-in-context-middark.png'))
print('generated adsr mockups in', OUT)
