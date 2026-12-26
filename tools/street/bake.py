"""Draw the nine layers, then assemble and export with Aseprite (see INDEX)."""
import argparse
import importlib
import json
import re
from concurrent.futures import ThreadPoolExecutor
from io import BytesIO
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from motion import DURATIONS, LAYERS, TAGS, pose

ROOT = Path(__file__).resolve().parents[2]
ORDER = ('37B 38 38A 39 40 37A 25 26 27 28 29 22 23 23A 24 24A 12 13 14 15 16 17 18 '
         '7 7A 8 9 10 66 68 69 70 71 83 85 96 97 98 99 100 101 102 106 107 107B 107C '
         '108 109 110').split()
W, H, N = 112, 160, 18


def raster(page, row):
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="2016" height="640" '
           'stroke-linecap="round" stroke-linejoin="round">'+''.join(page)+'</svg>')
    data = subprocess.check_output(['rsvg-convert','-z','2'],input=svg.encode())
    image = Image.open(BytesIO(data)).convert('RGBA')
    image = image.resize((N*W, H*4),Image.Resampling.LANCZOS)
    image.putalpha(image.getchannel('A').point(lambda a: 0 if a<16 else 255 if a>245 else a))
    for r in range(4):
        image.paste((0,0,0,0),(0,r*H+158,image.width,(r+1)*H))
    image.save(row)
    return image


def draw(f, directory):
    d=directory/f.key
    d.mkdir(exist_ok=True,parents=True)
    pages=[[] for _ in LAYERS]
    points=[]
    for r in range(4):
        for i in range(N):
            layers,lip=pose(f,r,i)
            for page,art in zip(pages,layers):
                page.append(f'<g transform="translate({W*i} {H*r})">{art}</g>')
            points.append(lip)
    master=Image.new('RGBA',(W*N,H*4))
    for j,page in enumerate(pages):
        layer=raster(page,d/f'{j}.png')
        # A grin can climb into an eye during a bite. Check the actual cels
        # before the mouth covers the evidence in the flattened sheet.
        if f.key in ('27','38','38A','40') and LAYERS[j] in ('Eyes','Mouth'):
            mask=layer.getchannel('A').point(lambda a: 255 if a>=48 else 0)
            if LAYERS[j]=='Eyes':
                eye_margin=mask.filter(ImageFilter.MaxFilter(3))
            else:
                overlap=ImageChops.multiply(eye_margin,mask).getbbox()
                if overlap:
                    raise ValueError(f'{f.key}: eye and mouth touch near {overlap[:2]}')
        master.alpha_composite(layer)
    master.save(d/'proof.png')
    preview=Image.new('RGB',(W*10,H*3),'#e1f4ef')
    title=ImageDraw.Draw(preview)
    title.rectangle((0,H,W*10,H*2),fill='#f8eaca')
    for j,(r,i) in enumerate([(0,0),(0,5),(0,13),(1,0),(1,2),(1,4),(1,9),(1,11),(1,14),(1,16)]+
                             [(r,i) for r in (2,3) for i in (0,1,2,4,6,8,10,11,13,16)]):
        cell=master.crop((W*i,H*r,W*(i+1),H*(r+1)))
        preview.paste(cell,(W*(j%10),H*(j//10)),cell)
    preview.save(d/'motion.png')
    sockets(f,master,points)


def assets(modules):
    designs={}
    for name in modules:
        for f in importlib.import_module(name).FISH:
            if f.key not in ORDER or f.key in designs:
                raise ValueError(f'Bad or duplicated design {f.key}')
            designs[f.key]=f
    return designs


def sockets(f,sheet,points):
    # Frame 0 is the standing anchor. Small forward toes do not turn the
    # figure around a different axis in a walk or when a patty is held.
    xs=[x for x in range(3,109) if any(sheet.getpixel((x,y))[3]>128 for y in range(148,158))]
    center=round((min(xs)+max(xs)+1)/2)
    rows=[]
    for r in range(4):
        positions=[]
        for i,(u,v) in enumerate(points[r*N:(r+1)*N]):
            x,y=round(u),round(v)
            if sheet.getpixel((i*W+x,r*H+y))[3]<160:
                near=[(abs(u-a)**2+abs(v-b)**2,a,b) for a in range(x-3,x+4) for b in range(y-3,y+4)
                      if sheet.getpixel((i*W+a,r*H+b))[3]>160]
                if not near:
                    raise ValueError(f'{f.key}: check contact at {r}/{i} ({u:.1f}, {v:.1f})')
                _,x,y=min(near)
            positions.append(f'{{{x},{y}}}')
        rows.append('        {'+','.join(positions)+'},')
    return f'    {{{center},{f.width},{{ // {f.key}\n'+'\n'.join(rows)+'\n    }},\n'


def setup(directory, designs):
    def strings(values):
        return '{'+','.join(f'"{v}"' for v in values)+'}'
    settings=(f'local folder="{directory.resolve()}"\n'
              f'local output="{ROOT}/assets/desktop/civilian-crowd-"\n'
              f'local cast={strings(ORDER)}\nlocal layers={strings(LAYERS)}\n'
              f'local tags={strings(TAGS)}\nlocal times={{{",".join(map(str,DURATIONS))}}}\n')
    script=Path(__file__).with_name('timeline.lua').read_text(encoding='utf-8')
    (directory/'timeline.lua').write_text(settings+script,encoding='utf-8')
    if set(designs)==set(ORDER):
        rows=['// Generated alongside the Aseprite timelines by tools/street/bake.py.\n']
        for key in ORDER:
            f=designs[key]
            pts=[pose(f,r,i)[1] for r in range(4) for i in range(N)]
            with Image.open(directory/key/'proof.png') as im:
                rows.append(sockets(f,im,pts))
        (ROOT/'src/render/crowd.inc').write_text(''.join(rows),encoding='utf-8')
        # Offline gallery: the same registrations used by the game. Keep
        # the two meal tracks only, since the gallery needs no hover mask.
        original=(ROOT/'src/render/civilian.c').read_text(encoding='utf-8')
        original=original.split('static const Lip lips',1)[1].split('};',1)[0]
        def contacts(text):
            return [(int(x),int(y)) for x,y in re.findall(r'\{(\d+),(\d+)\}',text)]
        old=contacts(original)
        assert len(old)==4*72
        gallery=[]
        for i,key in enumerate(['fred','yellow','spotted','salmon']+ORDER):
            if i<4:
                w,pts=53,old[i*72:(i+1)*72]
            else:
                w,pts=designs[key].width,contacts(rows[i-3])
            assert len(pts)==72
            gallery.append(json.dumps([w,pts[36:54],pts[54:]],separators=(',',':')))
        (ROOT/'docs/fish-poses.js').write_text(
            '// Generated by tools/street/bake.py: width, bite and sip contact points.\n'
            'const fishPoses = [\n  '+',\n  '.join(gallery)+'\n];\n',encoding='utf-8')


def proof(directory, keys):
    font=ImageFont.truetype(str(ROOT/'assets/fonts/lilita-one.ttf'),17)
    result=Image.new('RGB',(7*144,((len(keys)+6)//7)*188),'#e2f5ef')
    pen=ImageDraw.Draw(result)
    for j,key in enumerate(keys):
        x,y=j%7*144,j//7*188
        if j%2:pen.rectangle((x,y,x+143,y+187),fill='#fbebca')
        with Image.open(directory/key/'proof.png') as sheet:
            cell=sheet.crop((0,0,W,H))
            result.paste(cell,(x+16,y+2),cell)
        pen.text((x+72,y+173),key,fill='#143b5a',font=font,anchor='mm')
    result.save(directory/'cast.png')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory',type=Path)
    parser.add_argument('--modules',nargs='+',default=['surf','bathers','beach','neighbors','downtown'])
    parser.add_argument('--only',nargs='+')
    parser.add_argument('--jobs',type=int,default=5)
    options=parser.parse_args()
    designs=assets(options.modules)
    with ThreadPoolExecutor(options.jobs) as pool:
        list(pool.map(lambda f: draw(f,options.directory),
                      [designs[k] for k in (options.only or designs)]))
    setup(options.directory,designs)
    proof(options.directory,[key for key in ORDER if key in designs])
