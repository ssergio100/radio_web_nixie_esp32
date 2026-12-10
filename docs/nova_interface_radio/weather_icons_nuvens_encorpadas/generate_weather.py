from pathlib import Path
import math, re, io, sys, shutil
from PIL import Image, ImageDraw, ImageFont
import numpy as np
import cairosvg

ROOT=Path(__file__).resolve().parent
OLD=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'original'/'weather_icons_complete.h'
source=OLD.read_text()
KINDS='SUN NIGHT_CLEAR PARTLY NIGHT_CLOUD CLOUD FOG DRIZZLE RAIN HEAVY_RAIN FREEZING SNOW STORM HAIL UNKNOWN'.split()
PALETTE={'TEXT':'#D9CFB7','AMBER':'#E8B104','ACCENT':'#F37736','BG':'#000000'}
CODE={'TEXT':'#ff0000','AMBER':'#00ff00','ACCENT':'#0000ff','BG':'#000000'}
CHANNEL={'TEXT':0,'AMBER':1,'ACCENT':2}
INKS={'SUN':['AMBER'],'NIGHT_CLEAR':['AMBER','TEXT'],'PARTLY':['AMBER','TEXT'],'NIGHT_CLOUD':['AMBER','TEXT'],'CLOUD':['TEXT'],'FOG':['TEXT'],'DRIZZLE':['TEXT','ACCENT'],'RAIN':['TEXT','ACCENT'],'HEAVY_RAIN':['TEXT','ACCENT'],'FREEZING':['TEXT','ACCENT'],'SNOW':['TEXT'],'STORM':['AMBER','TEXT','ACCENT'],'HAIL':['AMBER','TEXT'],'UNKNOWN':['TEXT']}
# Shared rounded cloud geometry, identical position in every icon.
CLOUD='M14 27 C8 27 3.8 23.5 3.8 18.5 C3.8 13.4 8.1 10 13.4 10 L14.4 10 C15.8 4 19.7 1 24 1 C29.5 1 33.7 5 35 10 C40.2 9.7 44.2 13.5 44.2 18.5 C44.2 23.5 40.1 27 34.4 27 Z'
CLOUD_TRANS='translate(0 4) scale(1 .85)'

def path(d,ink,**kw):
    attrs=' '.join(f'{k.replace("_","-")}="{v}"' for k,v in kw.items())
    return f'<path d="{d}" fill="@{ink}@" {attrs}/>'
def circle(x,y,r,ink): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="@{ink}@"/>'
def line(x1,y1,x2,y2,ink,w): return f'<path d="M{x1:.4f} {y1:.4f} L{x2:.4f} {y2:.4f}" fill="none" stroke="@{ink}@" stroke-width="{w}" stroke-linecap="round"/>'
def star(x,y,r):
    d=f'M{x} {y-r} Q{x+r*.20} {y-r*.20} {x+r} {y} Q{x+r*.20} {y+r*.20} {x} {y+r} Q{x-r*.20} {y+r*.20} {x-r} {y} Q{x-r*.20} {y-r*.20} {x} {y-r} Z'
    return path(d,'AMBER')
def sun(x,y,r,ri,ro,w):
    s=circle(x,y,r,'AMBER')
    for i in range(8):
        a=i*math.pi/4; c=math.cos(a); t=math.sin(a)
        s+=line(x+c*ri,y+t*ri,x+c*ro,y+t*ro,'AMBER',w)
    return s

def moon(x,y,r):
    # A true crescent: two circular arcs, no background-colored pixels.
    return f'<g transform="translate({x} {y}) scale({r/12})">'+path('M 0 -12 A12 12 0 1 0 10 6 A10.5 10.5 0 0 1 0 -12 Z','TEXT')+'</g>'

def cloud(behind=False):
    s=''
    if behind: s+=path(CLOUD,'BG',transform=CLOUD_TRANS,stroke='@BG@',stroke_width='2.8',stroke_linejoin='round')
    return s+path(CLOUD,'TEXT',transform=CLOUD_TRANS)

def drop(x,y,h,w):
    return path(f'M{x} {y-h/2} C{x-w*.12} {y-h*.18} {x-w/2} {y+h*.06} {x-w/2} {y+h*.19} C{x-w/2} {y+h*.62} {x+w/2} {y+h*.62} {x+w/2} {y+h*.19} C{x+w/2} {y+h*.06} {x+w*.12} {y-h*.18} {x} {y-h/2} Z','ACCENT')

def snow(x,y,r):
    # Compact six-point branched crystal, matching the first reference.
    s=f'<g transform="translate({x} {y})" stroke="@TEXT@" stroke-width="{r*.22}" stroke-linecap="round" stroke-linejoin="round" fill="none">'
    for angle in range(0,360,60):
        s+=f'<path transform="rotate({angle})" d="M0 0 V{-r} M{-r*.30} {-r*.74} L0 {-r*.44} L{r*.30} {-r*.74}"/>'
    return s+'</g>'

def bolt(x,y,w,h):
    return f'<g transform="translate({x} {y}) scale({w/10} {h/15})">'+path('M-2 -7.5 H5 L1 -1 H5 L-4 7.5 L-1 1 H-5 Z','AMBER')+'</g>'

def square(x,y,s): return f'<rect x="{x-s/2}" y="{y-s/2}" width="{s}" height="{s}" fill="@TEXT@"/>'

def shape(k):
    if k=='SUN': return sun(24,21,10.2,14,17.3,2.9)
    if k=='NIGHT_CLEAR': return moon(21,21,13)+star(34,9,4.2)+star(40,18,2.5)+star(31,21,2.5)
    if k=='PARTLY': return sun(34.5,10.8,6.8,9.3,10.3,2.4)+cloud(True)
    if k=='NIGHT_CLOUD': return moon(38.2,9.5,8.9)+star(16.5,5.8,3.1)+star(10,10.3,2.1)+cloud(True)
    s=cloud()
    if k=='FOG':
        s+=line(10,31,38,31,'TEXT',2.5)+line(13,35,35,35,'TEXT',2.5)+line(17,39,31,39,'TEXT',2.5)
    elif k=='DRIZZLE':
        for y,xs in [(30,[12,20,28,36]),(34,[8,16,24,32,40]),(38,[12,20,28,36])]:
            s+=''.join(circle(x,y,1.15,'ACCENT') for x in xs)
    elif k=='RAIN': s+=''.join(drop(x,33.8,9,5.6) for x in [13,24,35])
    elif k=='HEAVY_RAIN':
        s+=''.join(drop(x,30.7,6.5,4.8) for x in [13,24,35])+''.join(drop(x,37.1,6.5,4.8) for x in [18.5,29.5])
    elif k=='FREEZING': s+=drop(16,33.5,10,6.6)+snow(31.5,34,5.7)
    elif k=='SNOW': s+=snow(16.5,34,5.7)+snow(31.5,34,5.7)
    elif k=='STORM': s+=drop(12.5,34,8,5.1)+drop(35.5,34,8,5.1)+bolt(24,34.5,10,13)
    elif k=='HAIL':
        s+=''.join(square(x,y,3.2) for x,y in [(10,30),(18,30),(26,30),(14,36),(22,36)])+bolt(35.5,34,7.8,11.6)
    elif k=='UNKNOWN':
        s+='<path d="M21 16 C21 12.5 28 12.5 28 16 C28 18.4 24 18.5 24 21" fill="none" stroke="@BG@" stroke-width="2.6" stroke-linecap="round"/>'+circle(24,24,1.35,'BG')
    return s

def svg(k,palette,w=48,h=42):
    s=shape(k)
    for a,b in palette.items(): s=s.replace('@'+a+'@',b)
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 48 42" preserveAspectRatio="xMidYMid meet">{s}</svg>'

def raster(k,w,h):
    # Sample at 16x resolution then area-average color coverages (occlusion already applied).
    raw=svg(k,CODE,w,h)
    im=Image.open(io.BytesIO(cairosvg.svg2png(bytestring=raw.encode(),output_width=w*16,output_height=h*16,background_color='#000000'))).convert('RGB')
    pix=np.asarray(im,dtype=np.uint32).reshape(h,16,w,16,3).sum(axis=(1,3))
    # Largest remainder rounding with exact total coverage; never sum above 255.
    a=pix//256; rem=pix%256
    target=(pix.sum(axis=2)+128)//256
    residual=target-a.sum(axis=2)
    order=np.argsort(-rem.astype(np.int32),axis=2)
    for i in range(3):
        ys,xs=np.where(residual>i); a[ys,xs,order[ys,xs,i]]+=1
    assert a.max()<=255 and a.sum(axis=2).max()<=255
    ix=[CHANNEL[t] for t in INKS[k]]
    unused=set(range(3))-set(ix)
    assert all(not a[:,:,i].any() for i in unused)
    return a[:,:,ix].astype(np.uint8)

def descriptor(symbol,w,h,inks,a):
    vals=a.ravel().tolist()
    rows=['    '+', '.join(map(str,vals[i:i+24]))+',' for i in range(0,len(vals),24)]
    pad=inks+[inks[0]]*(3-len(inks))
    return f'static const uint8_t {symbol}_DATA[{len(vals)}] = {{\n'+'\n'.join(rows)+f'\n}};\nstatic constexpr WeatherIcon {symbol} = '+'{'+f'{w}, {h}, {len(inks)}, '+', '.join('WeatherInk::'+i for i in pad)+f', {symbol}_DATA'+'};\n\n'

def rgb(a,inks):
    c=np.array([list(bytes.fromhex(PALETTE[i][1:])) for i in inks],dtype=np.uint32)
    return Image.fromarray(((a.astype(np.uint32)@c+127)//255).astype(np.uint8),'RGB')

prefix=source[:source.index('static const uint8_t WEATHER_HEADER_SUN_DATA')]
suffix=source[source.index('static const uint8_t WEATHER_HEADER_HUMIDITY_DATA'):]
header=prefix
imgs={}
for folder in ('svg','png/forecast','png/header'): (ROOT/folder).mkdir(parents=True,exist_ok=True)
for k in KINDS:
    (ROOT/'svg'/f'{k}.svg').write_text(svg(k,PALETTE))
for name,w,h in [('HEADER',28,24),('FORECAST',48,42)]:
    for k in KINDS:
        a=raster(k,w,h)
        header+=descriptor(f'WEATHER_{name}_{k}',w,h,INKS[k],a)
        pic=rgb(a,INKS[k]); imgs[name,k]=pic
        pic.save(ROOT/'png'/name.lower()/f'{k}.png')
header+=suffix
(ROOT/'weather_icons_complete.h').write_text(header)
# Keep the original humidity bitmap byte-for-byte.
match=re.search(r'WEATHER_HEADER_HUMIDITY_DATA\[\d+\] = \{(.*?)\};',suffix,re.S)
hum=np.array([int(x) for x in re.findall(r'\d+',match.group(1))],dtype=np.uint8).reshape(20,16,1)
rgb(hum,['TEXT']).save(ROOT/'png/header/HUMIDITY.png')
# Preview exactly from generated A8 arrays (no AI-generated bitmap or interpolation).
fontpath='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
font=lambda n:ImageFont.truetype(fontpath,n)
W,H=1120,650
im=Image.new('RGB',(W,H),'#121212'); d=ImageDraw.Draw(im)
d.text((24,16),'NV3007 | Ícones meteorológicos • máscaras A8',font=font(22),fill='#D9CFB7')
d.text((24,49),'Previsão 48 × 42 (3×)   |   Header 28 × 24 (2×)   |   ambos em 1×',font=font(14),fill='#A9A18E')
for i,k in enumerate(KINDS):
    x=8+(i%7)*158; y=80+(i//7)*245
    d.rectangle((x,y,x+156,y+241),fill='black',outline='#333333')
    f=imgs['FORECAST',k]; h=imgs['HEADER',k]
    im.paste(f.resize((144,126),Image.Resampling.NEAREST),(x+6,y+4))
    im.paste(h.resize((56,48),Image.Resampling.NEAREST),(x+10,y+139))
    im.paste(f,(x+76,y+142)); im.paste(h,(x+123,y+153))
    d.text((x+78,y+200),k,font=font(12),anchor='mm',fill='#D9CFB7')
    d.text((x+78,y+220),'3× / 2× / 1×',font=font(10),anchor='mm',fill='#A9A18E')
for i,(key,col) in enumerate(PALETTE.items()):
    if key=='BG': continue
    x=24+i*290; d.rectangle((x,589,x+30,619),fill=col); d.text((x+40,594),f'{key}  {col}',font=font(15),fill='#D9CFB7')
im.save(ROOT/'mapa_visual.png')
print('Total bytes',sum((48*42+28*24)*len(INKS[k]) for k in KINDS)+320)
