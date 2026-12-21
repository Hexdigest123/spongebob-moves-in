"""Draw articulated poses in cell coordinates for the Aseprite timelines."""
from math import cos, sin, pi, radians, hypot

from design import line, oval, path, tint, transform, turn

LAYERS = ('Far fin', 'Far leg', 'Near leg', 'Dorsal and tail', 'Body and clothes',
          'Eyes', 'Mouth', 'Details', 'Near fin')
TAGS = ('Idle', 'Walk', 'Eat', 'Sip')
DURATIONS = (3000, 600, 1667, 1667)

# Each meal starts with a small windup. A patty is lifted twice and finishes
# at tick 21; a straw stays at the lip through tick 24. Frames after that
# are follow-through: blink, swallow, exhale and return to the idle pose.
#           bend, drop, reach, mouth opening, lid closure, cheek fullness
BITE = [
    (-.4, 0, .08, .04, 0, 0), (1.3, 1, .52, .45, 0, 0),
    (3.4, 3.5, 1, 1, 0, 0), (4.2, 4.5, .96, .31, .75, .35),
    (1.6, 3, .73, 0, 1, 1), (.6, 1, .77, .12, .45, .6),
    (3, 3, 1, .84, 0, .12), (3.7, 4.2, 1, .5, 0, .21),
    (2, 3, .83, 0, .68, 1), (.3, 1, .54, .06, 1, .65),
    (-1, 0, .32, 0, .54, 1), (-2, -.8, .15, .12, 0, .4),
    (-1.6, -.4, .08, 0, .15, 0), (-.6, .9, .02, .07, .45, 0),
    (.8, 1.8, 0, .25, 0, 0), (.6, 1.1, 0, .17, 0, 0),
    (.2, .4, 0, .08, 0, 0), (0, .1, 0, 0, 0, 0),
]
DRINK = [
    (-.7, .1, .04, .02, 0, 0), (.8, .8, .4, .25, 0, 0),
    (2.1, 2, .94, .36, 0, 0), (2.6, 2.8, 1, .3, .25, .2),
    (2, 1.5, 1, .27, .7, .03), (1.3, .8, .98, .24, 1, .32),
    (2.6, 2.4, 1, .29, .72, .07), (1.8, 2, 1, .28, .36, .44),
    (.7, .9, 1, .2, .08, .27), (1.9, 1.4, .94, .24, 0, .58),
    (1.1, 1.9, .69, .2, 0, .81), (-.8, .6, .42, 0, .69, .94),
    (-2, -.7, .2, .04, 1, .38), (-1.7, -.5, .07, .1, .32, .06),
    (-.4, .45, .01, .11, 0, 0), (.4, 1.28, 0, .14, 0, 0),
    (.3, 1, 0, .05, 0, 0), (.1, .42, 0, 0, 0, 0),
]


def clamp(x, lo, hi):
    return max(lo, min(x, hi))


def limb(start, control, end, size, fill, ink, light=True, lines=False, bands=''):
    """Outline the two sides of a curved, tapering fin or bent leg."""
    x, y = start
    cx, cy = control
    ex, ey = end
    edges = [[], [], [], []]
    for i in range(17):
        t = i/16
        s = 1-t
        px, py = s*s*x+2*s*t*cx+t*t*ex, s*s*y+2*s*t*cy+t*t*ey
        dx, dy = s*(cx-x)+t*(ex-cx), s*(cy-y)+t*(ey-cy)
        length = max(.01, hypot(dx, dy))
        radius = size*(.61+.62*sin(t*pi*.94)) if lines else size*(.97+.1*sin(t*pi))
        for edge, k in zip(edges, (-1, 1, -.62, .39)):
            edge.append((px+k*dy*radius/length, py-k*dx*radius/length))
    def coords(points):
        return ' '.join('%.2f %.2f' % p for p in points)
    a, b, hi, lo = edges
    dx, dy = (ex-cx)/length, (ey-cy)/length
    d = (f'M{coords(a)}Q{ex+dx*size:.2f} {ey+dy*size:.2f} {coords(b[-1:])}'
         f'L{coords(b[::-1])}Q{x:.2f} {y-size:.2f} {coords(a[:1])}Z')
    art = path(d, fill, ink, 2.1)
    if size > 1.8:
        art += line('M'+coords(hi[2:-2]), tint(fill, .43 if light else -.26), min(1.7,size*.45))
    if lines:
        art += line('M'+coords(lo[7:-1]), tint(fill,-.36), 1.4)
        if size > 6:
            art += line('M'+coords([(p[0]*.5+q[0]*.5,p[1]*.5+q[1]*.5)
                                    for p,q in zip(a[10:-1],b[10:-1])]),tint(fill,-.35),1.25)
    if bands:
        for i in (4,8,12):
            art+=line('M'+coords((hi[i],lo[i])),bands,2.4)
    return art


def leg(f, side, hip, stride, lift, drop):
    x, y, gap = f.hips
    root = (x+gap*side, y)
    width = f.leg_width/2
    stretch = clamp((149-y)*.55, 11, 21)*f.step
    squat = f.key in ('28','29','102','16','24','24A','10','23','23A')
    if squat:
        stretch = max(15.6,stretch)
    # The feet pass under the center of gravity; the rear foot leaves the
    # ground, bends at the knee, and rolls down to its next contact.
    dx = (stride*stretch-gap*.62)*side if stride is not None else 0
    up = max(0,side*lift)*(10.6 if squat else clamp((149-y)*.35,6,12)*f.step)
    ankle_x = clamp(root[0]+dx, 13, 84)
    ankle_y = 148-up
    knee = ((hip[0]+ankle_x)/2+f.knee+up*(1.55 if squat else 1.25)+max(0,drop)*1.12,
            (hip[1]+ankle_y)*.5-2-up*.25)
    fill = f.legs or f.skin
    shoe = f.shoes or f.foot or f.skin
    if side > 0:
        fill, shoe = tint(fill,-.15), tint(shoe,-.14)
    r = max(3,width*.9)
    tip = min(19, r+11 if not f.shoes else r+12)
    ink = tint(shoe,-.65)
    outline = (f'M{-r} -3L{-r-1} 6Q{-r} 9 2 9H{tip-2}Q{tip+3} 8 {tip-1} 4'
               f'Q{tip-3} 1 {r} 1L{r} -3Z') if f.shoes else (
               f'M{-r} -3Q{-r} 1 {-r-1} 6Q{-r-2} 9 {r} 9L{tip} 9Q{tip+4} 8 {tip-1} 6'
               f'L{r} .5L{r} -3Z')
    foot = path(outline,shoe,ink,1.9)
    foot += line(f'M{-r+2} 6L{tip-3} 7',tint(shoe,-.27),1.7)
    foot += line(f'M2 2L{tip-5} 4',tint(shoe,.5),1.3)
    if not f.shoes:
        foot += line(f'M{tip-7} 5l-2 2M{tip-4} 6l-1 1.5',ink,1)
    if f.key in ('37B','37A','40','70','85','9','71','38','38A'):
        # Flexible flipper rather than a dress shoe. The toe stays level
        # through contact and curls downward on the passing foot.
        end=tip+up*.16
        foot=path(f'M{-r} -3Q{-r} 2 {-r-2} 7Q{-r} 9 2 9H{end}'
                  f'Q{end+2} 7 {end-2} 6L{r} 2L{r} -3Z',shoe,ink,1.9)
        foot+=line(f'M{-r+1} 6Q1 8 {end-3} 7',tint(shoe,.5),1.4)
        foot+=line(f'M{end-7} 6l-2 1.6M{end-4} 6.7l-1 1.2',ink,1)
    foot = transform(foot,f'translate({ankle_x} {ankle_y}) rotate({up*1.95})')
    outline = f.ink if not f.legs else tint(fill,-.65)
    art=foot+limb(hip,knee,(ankle_x,ankle_y),width,fill,outline,side<0)
    if f.key=='102':
        cuff=(path('M-5 -7Q-8 -5 -5 -3Q-7 1 -3 1Q1 3 6 0Q7 -2 5 -4Q7 -7 5 -8Q0 -5 -5 -7Z',
                   '#c6a9ec','#453460',1.8)+line('M-4 -5L-2 -3','#edddff',1.5))
        art+=transform(cuff,f'translate({ankle_x} {ankle_y}) rotate({up*1.95})')
    return art


def fin(f, side, shoulder, lip, swing, reach, lift, beat):
    sx, sy = shoulder
    fill = f.arm or f.skin
    scale = {'paddle':6.2,'fan':8.9,'long':4.7,'tiny':3.7,'muscle':9.2}[f.fin]
    if side > 0:
        fill = tint(fill,-.15)
    ink = f.ink if not f.arm else tint(fill,-.63)
    # In a stride the near fin swings against the near leg. The wrist leads
    # on the way up, then trails on release. The other fin cradles the meal.
    extension = -side*swing*f.length*.58
    x = sx + side*(6 + 2.8*beat) + extension
    y = sy + f.length - abs(extension)*.38 - lift
    rest_x = sx+side*(14+beat*2)+extension*.32
    rest_y = sy+f.length*.56
    if f.key in ('37B','38','38A','37A','70','109') and side > 0:
        # A wave with the far fin, easing down into the walk.
        wave = max(0,1-abs(swing)*.85-lift*.25)
        x += wave*(22+4*beat)
        height=17 if f.key=='37B' else 30
        y -= wave*(f.length+height+9*beat)
        rest_x += wave*12
        rest_y -= wave*5
    if f.key=='40':
        # Harold holds both arms up, with his elbows out.
        y -= max(0,1-lift*.25)*(f.length+3+beat*3)
        x += max(0,1-lift*.25)*(27 if side<0 else 21)
        rest_y += 16
    mx, my = lip
    # The stooped elder braces his wrist beneath the meal with the far fin.
    grip = -4 if f.key=='85' and side<0 else 15 if side>0 else 6
    target_x, target_y = mx+grip, my+(14 if side>0 else 19)
    if f.fin=='muscle':
        # Swing the whole fin below the shoulder. Leave room for the belly
        # on 71 and shorten the backswing as the tip nears the cell edge.
        span = 39 if f.key=='24A' else 36
        rest = (33 if side>0 else 21) if f.key=='71' else (20 if side>0 else 11)
        angle = radians(rest+2.6*beat-swing*(23+6*swing))
        dx = side*span*sin(angle)*(1-reach)+(min(target_x,103-scale)-sx)*reach
        dy = span*cos(angle)*(1-reach)+(target_y-sy)*reach
        # A continuous shoulder, broad upper arm and swept fin tip. Bend
        # the profile under the food as the tip turns toward the mouth.
        length = hypot(dx,dy)
        dx,dy = dx/length,dy/length
        width = 7.6 if f.key=='71' else 10.8
        bend = side*4*(1-reach)-(16 if side<0 else 9)*reach
        tip = .14+.23*reach
        def p(u,t):
            across = width*u + 4*t*(1-t)*bend
            return f'{across:.2f} {length*t:.2f} '
        shape = (f'M0 -5 C{width} -5 {p(1.45,.29)}{p(.84,.52)}'
                 f'C{p(.68,.62)}{p(.72,.86)}{p(tip,1)}Q0 {length+1+3*reach} {p(-tip,1)}'
                 f'C{p(-.68,.88)}{p(-.78,.7)}{p(-.9,.52)}'
                 f'C{p(-1.32,.26)}{-width} -5 0 -5Z')
        art = path(shape,fill,ink,2.1)
        art += line(f'M{p(-.29,.04)}Q{p(-.63,.16)}{p(-.53,.36)}',tint(fill,.48),2)
        art += line(f'M{p(-.26,.56)}Q{p(-.33,.75)}{p(-.09,.9)}'
                    f'M{p(.24,.6)}Q{p(.25,.74)}{p(.1,.82)}',tint(fill,-.35),1.35)
        return transform(art,f'matrix({dy} {-dx} {dx} {dy} {sx} {sy})')
    x = clamp(x*(1-reach)+target_x*reach,11+scale,103-scale)
    y = clamp(y*(1-reach)+target_y*reach,12,140)
    cx = rest_x*(1-reach)+(sx+(-5 if side<0 else 12))*reach
    cy = rest_y*(1-reach)+(max(sy,y)+21)*reach
    if f.key=='85' and side<0:
        cx+=12*reach
        cy-=10*reach
    cx = clamp(cx,7+scale,106-scale)
    bands={'107B':'#cfe581','107C':'#cd542f'}.get(f.key,'')
    art=limb((sx,sy),(cx,cy),(x,y),scale,fill,ink,side<0,True,bands)
    if f.sleeve:
        dx,dy=cx-sx,cy-sy
        length=max(hypot(dx,dy),1)
        a=27 if f.key=='66' else clamp(f.length*.39,8,15)
        ex,ey=sx+dx/length*a,sy+dy/length*a
        art+=limb((sx,sy-1),((sx+ex)/2,(sy+ey)/2),(ex,ey),
                  scale+1,f.sleeve,tint(f.sleeve,-.65),side<0)
    return art


def eyes(f, blink, gaze, down):
    art = ''
    for x,y,rx,ry in f.eyes:
        k = f.lids + (1-f.lids)*blink
        ink = '#222137'
        art += oval(x,y,rx,ry,f.whites,ink,1.9)
        cx = x + rx*(.25+gaze*.16)
        cy = y + ry*min(.92-f.pupil,down*.23+.09+f.lids*.51)
        art += oval(cx,cy,rx*f.pupil,ry*f.pupil*1.04,'#131323')
        if rx > 6:
            art += oval(cx-.95,cy-1.6,1,1.1,'#ffffff')
        if k>.015:
            # Individual lids, including the permanently half-closed poses.
            h=ry*(1-k*2)
            radius=rx*(max(0,1-(1-2*k)**2)**.5)
            arc=1 if k>.5 else 0
            lid = (f'M{x-radius} {y-h} A{rx} {ry} 0 {arc} 1 {x+radius} {y-h}'
                   f'Q{x} {y-h+1.6} {x-radius} {y-h}Z')
            art += path(lid,tint(f.skin,.08),ink,1.6)
            if k>.93:
                art += oval(x,y,rx,ry,tint(f.skin,.08),ink,1.9)
                art += line(f'M{x-rx+.5} {y}Q{x} {y+ry*.75} {x+rx-.5} {y}',ink,1.8)
        if f.lashes:
            art += line(f'M{x-rx*.62} {y-ry*.8}l-2 -3.2M{x} {y-ry}v-3.5M{x+rx*.57} {y-ry*.84}l1.5 -3',ink,1.55)
    return art


def mouth(f, opened, full, sip, beat):
    x, y, r = f.mouth
    color = f.lips or f.ink
    ink = tint(f.lips,-.6) if f.lips else f.ink
    # Both meal textures touch this same point near the forward lip.
    if sip:
        art = path('M-8 -2Q-4 -5 1 -3Q7 -7 8 -2Q9 0 7 1Q9 6 3 5Q-4 5 -8 2Z',
                   color if f.lips else tint(f.skin,-.18),ink,1.9)
        art += oval(5,0,2.1,1.7,'#361226')
        return transform(art,f'translate({x+r*.28} {y})'),(x+r*.28+5,y)
    curl = {'frown':-1,'grin':1,'smile':.88,'flat':0,'open':.46,'pursed':-.2}[f.expression]
    smile = max(opened, .72 if f.expression=='grin' else .58 if f.expression=='open' else 0)
    if opened < 0:
        # Closed on a chew, even for an open-mouthed default expression.
        smile = 0
    art=''
    if full>.1:
        # Round the eating cheek underneath the mouth. The crease follows
        # the bite, then disappears as the last swallow finishes.
        art+=path(f'M{x-r*.68} {y+2}q{-4*full} {6+full*2} {5+full*3} {7+full*3}'
                  f'q6 0 7 -6Z',tint(f.skin,.09))
        art+=line(f'M{x-r*.68} {y+3}q{-3*full} {4+full*2} {4+full*3} {5+full*2}',ink,1.4)
    if f.key=='27':
        # The grin climbs the left cheek. Fold it down on the chew, then
        # let the corner rise again as the small exhale subsides.
        gape=0 if opened<0 else max(opened,1-3*opened)
        bite=max(0,opened-.3)
        cx,cy=51+4.5*gape-2*full,42-14*gape+2*full
        y+=1.5*gape-full
        lip=x+r*.28+5+3*bite+full
        tip=y+5*bite
        contact=(lip-1,tip-.5)
        upper=f'C{cx-1-2*gape} {cy+7} {55+6*bite} {y-4*gape} {lip} {tip}'
        crease=line(f'M{cx-3} {cy+1}q3 -4 5.5 -1',ink,1.8)
        if not gape:
            return art+line(f'M{cx} {cy}'+upper,ink,2.3)+crease,contact
        chin=y+11*gape
        base=f'M60 {chin}C59 {y+16*gape} 50 {y+16*gape} {52-3*gape} {48+10*gape}'
        rim=base+f'Q{50-4*gape} {45-5*gape} {cx} {cy}'
        d=rim+upper+f'Q{63-2*gape+2*bite} {tip+3*gape} 60 {chin}Z'
        art=line(rim,'#908032',6.5)+path(d,'#522033')
        if gape>.4:
            art+=path(base+f'Q51 {48+6*gape} 54 {51+6*gape}Q59 {51+5*gape} 60 {chin}Z',
                      '#f69aa9')
        return art+line(d,'#391e23',2.2)+crease,contact
    if f.key in ('7','7A','85') and smile>.15:
        h=clamp(smile*(11 if f.key=='85' else 16),5,12)
        d=(f'M{x-5} {y-h*.86}Q{x+3} {y-h} {x+6} {y-h*.63}'
           f'Q{x+3} {y} {x+6} {y+h*.69}Q{x-8} {y+h} {x-5} {y-h*.86}Z')
        art+=path(d,'#6b201d',ink,2.5)
        art+=oval(x-1,y+h*.46,2.8,h*.21,'#fd8c7c')
        return art,(x+3,y)
    if f.key=='40' and smile>.15:
        # Only the lower jaw drops for a bite. Keep the throat recessed
        # behind both rows of teeth and leave the space between them open.
        h=(smile-.58)*10
        rim=f'M84 38C70 32 53 39 48 50C51 {60+h} 67 {64+h} 78 {57+h}'
        inside=f'67 {53+h}Q65 46 79 38'
        art+=path(rim+f'Q75 {54+h} {inside}Z','#622039',ink,1.8)
        art+=line('M'+inside,ink,4)+line('M'+inside,color,2.3)
        art+=path(f'M50 51Q55 46 60 50Q65 49 67 {55+h}Q56 {58+h} 50 51Z','#f4859b')
        art+=path('M59 39L62 44L66 42L70 43L73 42L78 44L81 38Q71 34 59 39Z','#fff8e6',ink,1.3)
        art+=path(f'M58 {59+h}Q60 {53+h} 65 {55+h}L69 {54+h}L70 {52+h}'
                  f'L76 {55+h}L77 {58+h}Q67 {63+h} 58 {59+h}Z','#fff8e6',ink,1.3)
        art+=line(rim,ink,6.2)+line(rim,color,4.2)
        # A quarter of the way along the inner lip, between the teeth.
        return art,(67,49.44+h*.5625)
    if f.key in ('38','38A') and smile>.15:
        # The high corner sits out on the cheek, clear of the lower lids.
        h=(smile-.72)*12
        d=(f'M43 40Q64 62 84 44Q79 53 85 {54+h}'
           f'C73 {72+h} 42 {65+h} 43 40Z')
        art+=path(d,color,ink,5)+path(d,'#55253b',color,3.6)
        art+=path(f'M50 {52+h*.5}Q55 {50+h*.5} 59 {54+h*.6}Q64 {54+h*.6} 69 {60+h*.8}'
                  f'Q57 {62+h} 50 {52+h*.5}Z','#ff98aa')
        return art,(82,50+h*.5)
    if f.key=='37B' and smile<=.15 and full<.1:
        art+=path('M55 51Q63 50 72 54Q84 59 78 61Q72 64 66 59L62 55L56 56Z',color,ink,1.65)
        art+=line('M65 55Q75 60 79 60',ink,1.35)
        return art,(76,59)
    if smile>.15:
        h=clamp(r*1.1,8,17)*smile
        ty=y-curl*2-h*.38
        d=(f'M{x-r} {ty}Q{x} {ty+curl*4-2} {x+r} {ty+1}'
           f'C{x+r-1} {y+h+5} {x-r+3} {y+h+6} {x-r} {ty}Z')
        if f.lips:art+=path(d,color,ink,5.6)
        art+=path(d,'#492037',color if f.lips else ink,3.8 if f.lips else 2.2)
        if r>7:
            art+=path(f'M{x-r+1.6} {ty+1}Q{x} {ty+curl*4-.7} {x+r-1.5} {ty+2}'
                      f'L{x+r-2.5} {ty+4.4}Q{x} {ty+curl*4+2} {x-r+3} {ty+4}Z','#fffbe8')
        if h>5:
            art+=path(f'M{x-r*.5} {y+h*.58}q2 -4 {r*.48} -2q{r*.46} -2 {r*.68} 2'
                      f'Q{x} {y+h+.7} {x-r*.5} {y+h*.58}Z','#f8979e')
        lip=(x+r*.64,y+1)
    else:
        rise=curl*r*.29
        d=f'M{x-r} {y-rise*.65}Q{x-1} {y+rise*1.6+beat} {x+r} {y-rise*.52}'
        if f.lips:
            art+=line(d,ink,7.9)+line(d,color,5.1)+line(d,ink,1.55)
        else:
            art+=line(d,ink,2.35)
            art+=line(f'M{x-r-.5} {y-rise*.65+1.8}l1.3 -3.6',ink,1.5)
        lip=(x+r*.68,y)
    return art,lip


def pose(f, row, frame):
    """Return individual SVG cels back to front and a mouth registration."""
    phase = frame*2*pi/18
    shift=sum(map(ord,f.key))%5
    breath = sin(phase)*(.72+.28*sin(phase)**2)
    stride = None
    blink = (0,0,0,0,0,0,0,0,0,0,0,0,.26,1,.28,0,0,0)[(frame+shift-2)%18]
    gaze = sin(phase-.9+shift*.43)
    drop = (1-cos(phase))*(.71+.075*shift)
    tilt = breath*(.67+.12*shift)
    lift = swing = reach = full = opened = 0
    if row==1:
        stride = cos(phase)
        lift = -sin(phase)
        swing = cos(phase-.08-.07*shift)
        blink = 0
        drop = 1.8+(1.43+shift*.09)*sin(2*phase)
        tilt = 1.15+.93*sin(phase+.25)
        gaze = .55
    elif row>=2:
        tilt,drop,reach,opened,blink,full=(BITE if row==2 else DRINK)[frame]
        tilt *= .8+shift*.11
        gaze = .8*reach
        if 3<=frame<=13 and opened<.18:opened=-1
    cx,cy,_=f.hips
    a=radians(tilt)
    # Breathe through the shoulders and compress the spine on contact.
    sx=1+.0035*drop
    sy=1-.004*drop
    def locate(pt):
        u,v=(pt[0]-cx)*sx,(pt[1]-cy)*sy
        return cx+u*cos(a)-v*sin(a),cy+drop+v*cos(a)+u*sin(a)
    def carry(art):
        return transform(art,f'translate({cx} {cy+drop}) rotate({tilt}) scale({sx} {sy}) translate({-cx} {-cy})')
    lips, point=mouth(f,opened,full,row==3 and 1<=frame<=10,breath*.8)
    lip=locate(point)
    layers=[]
    def arm(side):
        return fin(f,side,locate(f.near if side<0 else f.far),lip,swing,reach,
                   4 if row==1 else 0,breath)
    layers.append(arm(1))
    for side in (1,-1):
        hip=locate((cx+side*f.hips[2],cy))
        layers.append(leg(f,side,hip,stride,lift,drop))
    body=f.body
    if f.key=='40' and (opened<0 or (row==3 and 1<=frame<=10)):
        from surf import harold_body
        body=harold_body(f.ink,open_jaw=False)
    layers.extend([carry(turn(f.back,1.8*sin(phase-.6),cx,cy-32)),carry(body),
                   carry(eyes(f,blink,gaze,reach)),carry(lips),carry(f.detail),arm(-1)])
    return layers,lip
