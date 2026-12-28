"""Redraw damaged cells of the rear elevation atlas (Pillow + rsvg-convert).

Each building is rebuilt from its own front. The entrance is cut out, the wall
behind it is drawn here in the front's pixel coordinates, and the result is
fitted into its cell of assets/desktop/rear-views.png. Scale, position and foot
line stay as they were. Where a cell had only one bad spot, only that spot is
replaced. Everything else keeps every pixel, so the script can run again at any
time, for all buildings or for single ones.

The windows that light up at night are listed in rear_panes in
src/render/lighting.c. Whoever moves a window here has to move its entry there.
"""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageOps

ASSETS = Path(__file__).resolve().parents[1] / "assets"
ATLAS = ASSETS / "desktop/rear-views.png"
SIDE, COLUMNS = 512, 6


def draw(size, shapes):
    """Render SVG shapes at the front's own resolution, smooth at the edges."""
    w, h = size
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" fill="none"
        stroke-linecap="round" stroke-linejoin="round">{shapes}</svg>'''
    png = subprocess.check_output(["rsvg-convert", "-z", "4"], input=svg.encode())
    return Image.open(BytesIO(png)).convert("RGBA").reduce(4)


def stencil(image, shapes, invert=False):
    """The image inside filled shapes only, or outside them."""
    mask = draw(image.size, f'<g fill="#fff">{shapes}</g>').getchannel("A")
    if invert:
        mask = ImageChops.invert(mask)
    image = image.copy()
    image.putalpha(ImageChops.multiply(image.getchannel("A"), mask))
    return image


def repaint(front, cut, shapes="", keep=None, behind=None):
    """Cut the entrance out of the front and draw the wall behind it.

    An image given as behind shows through the cut and wherever else the front
    is clear, so a wall in it has to end under the sand line. Shapes lie on top.
    """
    back = stencil(front, cut, invert=True)
    if behind:
        behind.alpha_composite(back)
        back = behind
    back.alpha_composite(draw(front.size, shapes))
    if keep:  # Original details that overlap the new wall.
        back.alpha_composite(stencil(front, keep))
    return back


def stamp(back, front, shape, dx, dy, mirror=False):
    """Repeat a part of the front dx, dy pixels further on, or its mirror image: x becomes dx - x."""
    part, moved = stencil(front, shape), Image.new("RGBA", back.size)
    if mirror:
        part, dx = ImageOps.mirror(part), dx - part.width
    moved.paste(part, (dx, dy))
    back.alpha_composite(moved)


def rivets(color, radius, points):
    """Round bolt heads. points lists x and y in turn."""
    xy = iter(points.split())
    return "".join(f'<circle cx="{x}" cy="{y}" r="{radius}" fill="{color}"/>' for x, y in zip(xy, xy))


def louvre(x, y, width, height, slope, slats, edge, frame, light, slot):
    """A vent flat on a wall. x, y is its upper left corner, slope the fall to the right."""
    pitch = (height - 9)/slats
    rows = "".join(f'''<path d="M6.5 {5.5 + pitch*i:.2f}H{width - 6.5}v{pitch*.6:.2f}H6.5Z" fill="{slot}"/>
        <path d="M6.5 {5.5 + pitch*(i + .72):.2f}H{width - 6.5}" stroke="{light}" stroke-width="1.1" stroke-linecap="butt"/>'''
                   for i in range(slats))
    return f'''<g transform="matrix(1 {slope} 0 1 {x} {y})">
        <path d="M0 0H{width}V{height}H0Z" fill="{frame}" stroke="{edge}" stroke-width="3.4"/>
        <path d="M2.6 {height - 3.5}V2.6H{width - 2.5}" stroke="{light}" stroke-width="1.5" stroke-linecap="butt"/>{rows}</g>'''


def fan(x, y, radius, slope, edge, frame, light, dark):
    """A round fan behind a grille. x, y is its center, slope the fall to the right."""
    inner = radius - 7.5
    blades = "".join(f'<path d="M0 0Q{inner*.35:.1f} {-inner*.75:.1f} 0 {-inner}Q{inner*.72:.1f} {-inner*.72:.1f} {inner*.8:.1f} {-inner*.3:.1f}Z" fill="{frame}" transform="rotate({90*i + 20})"/>'
                     for i in range(4))
    return f'''<g transform="matrix(.87 {.87*slope:.3f} 0 1 {x} {y})"><circle r="{radius}" fill="{frame}" stroke="{edge}" stroke-width="3"/>
        <path d="M{-radius + 3.6} 0A{radius - 3.6} {radius - 3.6} 0 0 1 0 {3.6 - radius}" stroke="{light}" stroke-width="2.4"/>
        <circle r="{inner}" fill="{dark}"/>{blades}<circle r="3.6" fill="{light}" stroke="{edge}" stroke-width="1.6"/>
        <circle r="{inner}" stroke="{edge}" stroke-width="2.6"/><circle r="{inner*.6:.1f}" stroke="{edge}" stroke-width="1.5"/>
        <path d="M0 {-inner}V-4M0 {inner}V4M{-inner} 0H-4M{inner} 0H4" stroke="{edge}" stroke-width="1.5"/></g>'''


def strut(x, top, foot, width, slope, edge, face, side, light, depth=5, weight=2.8):
    """A square post in front of a wall. x is the left edge of its face, slope the fall to the right."""
    u, v, w = depth, .45*depth, slope*width
    return f'''<path d="M{x} {top}L{x - u} {top - v:.1f}V{foot - v:.1f}L{x} {foot}Z" fill="{side}"/><path d="M{x} {top}L{x + width} {top + w:.1f}V{foot + w:.1f}L{x} {foot}Z" fill="{face}"/>
        <path d="M{x} {top}L{x - u} {top - v:.1f}L{x + width - u} {top + w - v:.1f}L{x + width} {top + w:.1f}Z" fill="{light}"/>
        <path d="M{x} {foot}L{x - u} {foot - v:.1f}V{top - v:.1f}L{x + width - u} {top + w - v:.1f}L{x + width} {top + w:.1f}V{foot + w:.1f}ZV{top}L{x + width} {top + w:.1f}M{x} {top}L{x - u} {top - v:.1f}" stroke="{edge}" stroke-width="{weight}"/>'''


def porthole(x, y, radius, squash, slope, edge, ring, light, glass, shade, width=5):
    """A round window on a wall that turns away. x, y is its center, slope the fall to the right."""
    rim, bolts = radius + width, " ".join(f"{(radius + width/2)*u:.1f} {(radius + width/2)*v:.1f}" for u, v in ((-.5, -.87), (.5, -.87), (1, 0), (.5, .87), (-.5, .87), (-1, 0)))
    return f'''<g transform="matrix({squash} {squash*slope:.3f} 0 1 {x} {y})"><circle r="{rim}" fill="{ring}" stroke="{edge}" stroke-width="3"/>
        <path d="M{1.8 - rim} 0A{rim - 1.8} {rim - 1.8} 0 0 1 0 {1.8 - rim}" stroke="{light}" stroke-width="1.6"/><circle r="{radius}" fill="{glass}"/>
        <path d="M{-radius} 0A{radius} {radius} 0 0 1 {.7*radius:.1f} {-.71*radius:.1f}A{1.4*radius:.1f} {1.4*radius:.1f} 0 0 0 {-radius} 0Z" fill="{shade}"/>
        <circle r="{radius}" stroke="{edge}" stroke-width="2.2"/>{rivets(edge, 1.3, bolts)}</g>'''


def seabed(cusps, color, weight=3.8, bend=(.36, .92), tip=True):
    """The wavy sand line at the foot of a wall and the path under it.

    Every arc rises from its cusp, levels out and ends in a thin tip beyond the
    next cusp. List the cusps from the lowest one upwards. Without tip the last
    arc ends at its cusp, where the front's own line goes on.
    """
    foot, sand, half = f"L{cusps[0][0]} {cusps[0][1]}", "", weight/2
    for (x, y), (end, top) in zip(cusps, cusps[1:]):
        w, h, side = end - x, top - y, 1 if end > x else -1
        arc = f"Q{x + bend[0]*w:.1f} {y + bend[1]*h:.1f} {end} {top}"
        foot += arc
        end_tip = f"M{end - 2*side} {top - half + .2:.1f}L{end + 9*side} {top - .6:.1f}L{end - 2*side} {top + half + .2:.1f}Z" if tip or (end, top) != cusps[-1] else ""
        sand += f'''<path d="M{x} {y}{arc}" stroke="{color}" stroke-width="{weight}" stroke-linecap="butt"/>
        <path d="{end_tip}
            M{x - 1.6*side:.1f} {y - 1.4:.1f}L{x + 3*side} {y - .6:.1f}L{x - 1.8*side:.1f} {y + 4}Z" fill="{color}"/>'''
    return foot, sand


def tufts(arcs, color, weight=4.2):
    """Grass along the foot of a wall. Each arc lists cusp, crest and the tip that curls down."""
    grass = ""
    for x, y, top_x, top_y, tip_x, tip_y in arcs:
        w, h, u, v, half, side = top_x - x, top_y - y, tip_x - top_x, tip_y - top_y, weight/2, 1 if top_x > x else -1
        grass += f'''<path d="M{x} {y}Q{x + .3*w:.1f} {y + .86*h:.1f} {top_x} {top_y}" stroke="{color}" stroke-width="{weight}" stroke-linecap="butt"/>
        <path d="M{top_x - side} {top_y - half:.1f}Q{top_x + .66*u:.1f} {top_y - half:.1f} {tip_x} {tip_y - .8:.1f}L{tip_x - 1.2*side} {tip_y + 1}Q{top_x + .4*u:.1f} {top_y + .45*v:.1f} {top_x - side} {top_y + half:.1f}Z" fill="{color}"/>'''
    return grass


def tower(front, wall, shade, edge, rim, line, vent):
    # Dave, Judy and Martha share one tower. The numbers are those of martha()
    # in civilian_rears.py: the panel ring and the ground sit lower on the right.
    return repaint(front, '<path d="M84 317H202V462H84Z"/>', f'''
    <path d="M84 313H127V397L118 405L104 411L91 414L84 412Z" fill="{wall}"/>
    <path d="M83 322H85.6V409H81V382H83Z" fill="{shade}"/>
    <path d="M83 410.5L91 412L104 409L118 403L126 396" stroke="{line}" stroke-width="2"/>
    <path d="M126.5 313V397" stroke="{edge}" stroke-width="4.4" stroke-linecap="butt"/>
    <path d="M125.5 313V396" stroke="{rim}" stroke-width="1.2" stroke-linecap="butt"/>
    <path d="M83.5 373.8H92Q110 373.4 124.5 369" stroke="{line}" stroke-width="2.5"/>
    {rivets(line, 1.7, '82 367.3  94 367  93 380  106.5 365.8  105.5 378.8  118 363.6  117 376.6')}
    <path d="M94 334L117 329.5V351.5L94 356Z" fill="{vent}" stroke="{edge}" stroke-width="3"/>
    <path d="M99 338.7L112 336.2M99 344.2L112 341.7M99 349.7L112 347.2" stroke="{edge}" stroke-width="2.8"/>
    <path d="M83.5 409.7Q88.5 410.4 91 412.2Q94.5 410.5 98 410.5Q103.5 411.5 108.3 418.4Q102.5 415 98 414.8
        Q94.5 415 92 417.4Q88.5 420 83.5 421.7V418.7Q86 417.4 86.6 416.6Q85.4 415.4 83.5 414.7Z
        M98 412Q103 407 109.5 407Q117 408.5 121.8 415.7Q114.5 410.6 109.5 410.6Q105.5 411 103 413Z
        M109.5 410Q117.5 399 126 399Q133.5 399.8 138 405.3Q131.5 403.4 126 403.4Q120.5 404 115 411Z
        M123 399Q126.5 390.5 132 390.2Q135 390.3 138 392.6Q130.5 392.6 126.5 399.5Z" fill="#443300"/>''',
        '<ellipse cx="77.5" cy="302" rx="25" ry="27.5"/>')


def dave(front):
    return tower(front, "#5599ee", "#4477cc", "#112277", "#112277", "#214499", "#77aaff")


def judy(front):
    return tower(front, "#cc7755", "#994422", "#662200", "#551100", "#772200", "#dd9966")


def harry(front):
    # The new ring repeats the one at the bend, 62 px lower, and passes behind the porthole.
    return repaint(front, '<path d="M85 386H170V496H104V483H100.5V481H85Z"/>', '''
    <path d="M84 385H128V463L124 469L113 477L101 484L97 482H84Z" fill="#77aa33"/>
    <path d="M128.5 420.5Q120.5 429.4 107 434Q92 438.6 72 438.4" stroke="#115500" stroke-width="4.5"/>
    <path d="M129.15 385V463" stroke="#003300" stroke-width="5.4" stroke-linecap="butt"/>
    <path d="M100.5 483.7Q105 477.3 113.5 476.8M113 477.4Q116.5 469.2 125 468.4M124.5 469Q128 461.8 135 461.2"
        stroke="#665522" stroke-width="3"/>
    <path d="M134 459.8Q140 459.4 145.5 460.6Q140 461.8 134 462.7ZM112 477.2L115 478.6Q111 480.7 109.3 485Q107.8 481 112 477.2Z
        M123.8 468.8L126.8 470.2Q122.6 472.2 120.6 476.6Q119.3 472.6 123.8 468.8Z" fill="#665522"/>
    <path d="M102 481.2Q106 476.2 112.5 475.7M114 474.6Q117.4 468.2 124 467.3M126 465.6Q129 460.8 134.5 460.2"
        stroke="#664422" stroke-width="1.2"/>''',
        '<path d="M60 381Q81.6 398 81.9 424Q80 446 60 448Z"/>')


def anchor(front):
    # Plain iron and an unbroken seabed line where the door was.
    back = repaint(front, '<path d="M292 477H345V555L327 568L292 580Z"/>', '''
    <path d="M291 476H346V545L336 547L325 556L316 564L300 568.5L291 573Z" fill="#222222"/>
    <path d="M346 543L340 543.2Q334 545 330 548.5Q324 554.5 316 562Q306 563.8 300 567L291 570.2V575.8
        Q297 571.5 301 569.6Q308 566.6 325.8 565.2V562L323.5 561Q329 553.5 338 549.5L346 547.6Z" fill="#442200"/>''')
    # The small window keeps its place. It is the large porthole at 62 %.
    window = stencil(front, '''<path d="M288 344H350V362H331V446H288Z"/>
        <circle r="41.5" transform="matrix(.712 -.356 0 1 330.3 394.3)"/>''').crop((286, 343, 364, 447))
    back.alpha_composite(window.resize((48, 64), Image.Resampling.LANCZOS), (289, 464))
    return back


def police(front):
    # One flat wall from corner to corner. Its two right windows were half
    # hidden and match the left ones. A third one and the vent sit between them.
    wall, line = "#446699", "#222248"
    vents = "".join(louvre(x, y, 40, 22, -.49, 3, "#222244", "#223377", "#5577aa", "#0c1238")
                    for x, y in ((193, 190.5), (268, 153.7), (343, 117)))
    bolts = rivets("#001111", 1.9, """247.5 245.4  258.6 223.6  258.6 235.6  278 227  289 210  339 184.5  339 196.5
        247.5 354.5  247.5 367.5  295 343  307 337.5  365 307.5  377 301  409.5 271.5  409.5 284.5""")
    foot, sand = seabed([(229.5, 402.5), (257, 387.5), (276, 378.5), (305.5, 361), (327.5, 350), (355.5, 333.5),
                         (374, 324.5), (406.5, 306)], "#443300", 4, (.2, 1.25))
    back = repaint(front, '''<path d="M236 222.1L262 209.4V192L374 137V154.9L426 129.6V285H407V330H446V438H229V392H236Z"/>''', f'''
    <path d="M182 190.2L392 85.8L394.5 86V120.4L182 224Z" fill="#112266"/>{vents}
    <path d="M261 191.6L375 135.6V151.8L261 207.2Z" fill="#7799dd"/>
    <path d="M427 128.1L375 153.4V151.4L261 206.9V208.8L235 221.5V391H228V402.5{foot}L408 303V286H427Z" fill="{wall}"/>
    <path d="M216 391H229V400H216Z" fill="{wall}"/>
    <path d="M261 206.87L375 151.42" stroke="#fff" stroke-width="2.25" stroke-linecap="butt"/>
    <g stroke="{line}" stroke-width="2.7" stroke-linecap="butt"><path d="M233 259.5L253 250.2M253 211.5V251.4M252 232.6L404 158
        M272 223V270M294 191.5V212M333 193V280M241.5 255.5V388M241.5 364L415.5 274.7M301 333V360M371 298V324M404.6 200V220M415.5 252V300"/></g>
    {bolts}
    <g fill="#293c60"><path d="M247 274V332L290.5 311V300ZM368 166V224L411.5 203V190ZM384.5 230V274L416.5 258V250Z"/>
        <path d="M307.5 278V319.5L351.5 298V290Z"/></g>
    {louvre(311, 272.8, 44, 42, -.489, 4, "#0c1038", "#334477", "#7799dd", "#111133")}{sand}''')
    upper = '<path d="M190.4 261L234.3 239.6V298.4L190.4 319.9Z"/>'
    lower = '<path d="M180.4 333.8L213.6 317.6V363L180.4 379.3Z"/>'
    stamp(back, front, upper, 60, 8)
    stamp(back, front, upper, 181, -100)
    stamp(back, front, lower, 207, -109)
    return back


def jail(front):
    # The lower wall runs on behind the entrance hut, with the vent in a plate
    # of its own. Both posts of the roof sign continue up the back of the board.
    wall, line, wood = "#556699", "#222248", "#553311"
    foot, sand = seabed([(456.5, 519), (482, 505.5), (504, 495), (534, 480), (556, 469), (585, 454.5), (609.5, 443.5)],
                        "#443300", 4.6, (.08, 1.08))
    posts = "".join(f'''<path d="M{x} {y}V{y - 81}L{x + 8.4} {y - 85.2}V{y}Z" fill="#666633"/>
        <path d="M{x + 2.4} {y}V{y - 81}" stroke="#665522" stroke-width="2.6" stroke-linecap="butt"/>
        <path d="M{x} {y}V{y - 81}L{x + 8.4} {y - 85.2}V{y}" stroke="{wood}" stroke-width="2.6" stroke-linecap="butt"/>'''
                    for x, y in ((408.1, 178.5), (533.4, 116.5)))
    return repaint(front, '''<path d="M478 505V446L550 416L593 437V440H607V449H616V560H456V505Z"/>''', f'''
    <path d="M607 444V437H595L550 413L477 444V504H456V519{foot}Z" fill="{wall}"/>
    <path d="M477 492L486.5 487M486.5 432V500M549 399V469M549 432.2L594 409M593.6 408V445" stroke="{line}" stroke-width="2.5" stroke-linecap="butt"/>
    {rivets("#111122", 2, '478 485.3  492.5 437.5  543 411  543 464  599.5 413.5')}
    <path d="M490 451V483.5L536 460.7V452Z" fill="#225577"/>
    {louvre(494, 445.5, 45, 33, -.495, 3, "#111133", "#555588", "#8899cc", "#151530")}{sand}
    <path d="M383 101.6L560 15.2V93L383 181Z" fill="#775533"/>{posts}''')


def museum(front):
    # The pot is an ellipse around 372,528. Its shading, rim light, lower plate
    # ring and outline run on where the oven door, levers and ramp were.
    back = repaint(front, '<path d="M480 0H670V756H429V646H431V603L437 600L443 591V541H524V300H480Z"/>', '''
    <path d="M442 541H519L511 570L495 598L470 623L430 646V602L436 599.5L442 590Z" fill="#334477"/>
    <path d="M442 541H482.4Q481 549 477.5 557Q470 573 459 590Q448 602.5 438 610.3L430 615V602L436 599.5L442 590Z" fill="#5566bb"/>
    <path d="M442 541H475.2Q473.8 549 471 554.5Q464.5 567 454 580Q447.5 588.5 437.5 595.8L436 596.5L441 590Z" fill="#6677ff"/>
    <path d="M510 541Q508.5 552 504.5 561Q499 575 492 587Q482 603 465 621L470 622.8A146.8 127.5 0 0 0 518.3 541Z" fill="#7788ee"/>
    <path d="M503.7 540Q502 561 496.5 578M440 607.4A137 62.3 0 0 0 501.5 574.3" stroke="#333344" stroke-width="3.4"/>
    <path d="M430 609.6A137 62.3 0 0 0 443 606.6" stroke="#444455" stroke-width="3"/>
    <circle cx="487" cy="580" r="1.7" fill="#333344"/>
    <path d="M518.3 541A146.8 127.5 0 0 1 427 646" stroke="#332211" stroke-width="4.6"/>''')
    # The third porthole keeps its place, now in the same red ring as its neighbors.
    window = stencil(front, '<circle cx="376" cy="548.5" r="24"/>').crop((350, 522, 402, 575))
    back.alpha_composite(window.resize((48, 53), Image.Resampling.LANCZOS), (430, 507))
    # The drain leaves the wall through a red collar and ends in the sand.
    back.alpha_composite(draw(front.size, '''
    <g transform="translate(439 606) rotate(26.5)"><ellipse rx="10" ry="19.4" fill="#441100"/>
        <ellipse rx="6.6" ry="16" fill="#cc1100"/><path d="M-5.6 -8.4Q-3 -16 0 -16Q4 -15 5.7 -8Z" fill="#ff6644"/>
        <path d="M-5.6 8.4Q-3 16 0 16Q4 15 5.7 8Z" fill="#880000"/></g>
    <path d="M441 607L449 611Q457.5 615.5 457.5 627V688" stroke="#332211" stroke-width="22.6" stroke-linecap="butt"/>
    <path d="M443 608L449 611Q457.5 615.5 457.5 627V688" stroke="#335599" stroke-width="15.4" stroke-linecap="butt"/>
    <path d="M441.4 610.9L447 613.8Q454.8 617.8 454.8 628V688" stroke="#224477" stroke-width="6.4" stroke-linecap="butt"/>
    <path d="M446 602.9L452.5 606.1Q463.6 612 463.6 627V688" stroke="#77aaee" stroke-width="3" stroke-linecap="butt"/>
    <path d="M447.5 629.5Q457 634.5 467.5 629.5" stroke="#332211" stroke-width="3"/>
    <path d="M435.5 689.5Q443 685.5 449 688.5L466 687.5Q471 683.5 479.5 686Q475 688.4 468.5 688.8Q472 691.2 471.5 696
        Q467 692.5 461 692.3L450.5 692.8Q446.5 694 445 698Q442.6 694.4 445.6 691.2Q440 691.4 435.5 689.5Z" fill="#443300"/>'''))
    return back


def gym(front):
    # Behind the sign the upper wall keeps its plates. The lower wall runs
    # straight through between the two windows, without door and pillars.
    vents = "".join(louvre(x, y, 72, 60, -.495, 5, "#111122", "#553344", "#aa77aa", "#222233")
                    for x, y in ((304, 276), (400, 228)))
    foot, sand = seabed([(329.5, 432), (355, 419.5), (381, 405), (401, 394.5), (424, 384.5), (449.5, 373.4)], "#442222")
    return repaint(front, '''<path d="M311 251.6L480 168.5V278L440.5 298V368H449V375.7L457 375.2V380L430 392L400 440H330.5V414H343.5
        V346.7L311 363Z"/>''', f'''
    <path d="M330 412V432{foot}H449V366H441V299.1L481 279V166.6L310 250.7V364.5L342 348.4V412Z" fill="#886688"/>
    <path d="M342 352.4L441 302.6V320L342 369Z" fill="#553344"/>
    <g stroke="#664466" stroke-width="4" stroke-linecap="butt"><path d="M309 309L482 218M314.8 247V306M409.5 201V257
        M335 295V353M473 223V284M335 319L473 248M342 398L391.5 373.7M391.5 344.6V399"/></g>
    {rivets("#cc5555", 2.2, '400.5 209.5  383.5 358  383.5 389')}{vents}{sand}''')


def seed_shop(front):
    # Without sign, tomato and door the green tank is round all the way. Rings,
    # base and roof rim are the front's own ellipses, only longer.
    def arc(cy, x0, x1, cx=396, rx=131, ry=59.5):
        y0, y1 = (cy + ry*(1 - min(1, abs(x - cx)/rx)**2)**.5 for x in (x0, x1))
        return f"{x0} {y0:.1f}A{rx} {ry} 0 0 {int(x1 < x0)} {x1} {y1:.1f}"
    def rim(cy, x0, x1):
        return arc(cy, x0, x1, 395.9, 135.2, 65.7)
    def band(cy, x0, x1, height):
        return f"M{arc(cy, x0, x1)}V{arc(cy + height, x1, x0).split('A')[0].split()[1]}L{arc(cy + height, x1, x0)}Z"
    rings = "".join(f'''<path d="M{arc(y, x0, x1)}" stroke="{dark}" stroke-width="2.7"/>
        <path d="M{arc(y + 3.4, x0, x1)}" stroke="{light}" stroke-width="2.6"/>''' for y in (211, 237.1, 262.6, 288.2)
                    for x0, x1, dark, light in ((300, 342, "#005500", "#77dd33"), (342, 514, "#006611", "#88ee33")))
    slots = "".join(f'<path d="{band(228.2 + 7.6*i, 415, 457, 4.2)}" fill="#223355"/>' for i in range(4))
    tank = draw(front.size, f'''
    <path d="M300 190H515.4V365L509 382L{arc(359.6, 490, 396)}V345H300Z" fill="#33bb11"/>
    <path d="M300 190H341.5V345H300Z" fill="#118800"/><path d="M342.8 200V340" stroke="#44cc11" stroke-width="1.6"/>
    <g stroke-linecap="butt">{rings}</g>
    <path d="M516 185V355C516 376.5 508 393 {arc(359.6, 490, 385)}" stroke="#004400" stroke-width="5.2" stroke-linecap="butt"/>
    <path d="{band(222.2, 408, 464, 37.5)}" fill="#7788bb" stroke="#334466" stroke-width="3.6"/>{slots}
    <path d="M{rim(126.4, 325, 531.1)}V159L{rim(159, 531.1, 325)}Z" fill="#446699"/>
    <path d="M{rim(126.4, 325, 531.1)}A135.2 65.7 0 0 0 516 96.5L325 174Z" fill="#7788bb"/>
    <path d="M334 185L375 164.2M398 155L457 184.5" stroke="#334466" stroke-width="3.6"/><circle cx="420.3" cy="155.7" r="2.9" fill="#334466"/>
    <path d="M{rim(126.4, 325, 530)}" stroke="#ccddff" stroke-width="3.4" stroke-linecap="butt"/>
    <path d="M517.5 98.3A135.2 65.7 0 0 1 531.1 126.4V159L{rim(159, 531.1, 325)}" stroke="#334466" stroke-width="5.4" stroke-linecap="butt"/>''')
    back = Image.new("RGBA", front.size)
    # Behind the tank the far fence runs on, one picket every 27 pixels.
    for dx, dy, foot in ((-82, -42, "V285H651"), (-109, -56, "V285H657V292H651"), (-136, -70, "V290H684V310H651")):
        stamp(back, front, f'<path d="M651 230H678{foot}Z"/>', dx, dy)
    back.alpha_composite(tank)
    back.alpha_composite(stencil(front, '''<path d="M331 181.5L340 183.6L350 185.4L359 185.7L517 106.5L527 102.5L545 100H606V165
        L603.5 180.6L596 195L589.3 204.4L580.5 212L572.3 217L562 221.7L549 225H547L541.6 257.5L522 267.5L518 269.7V288H512.5V376H522V395H543V505
        H409V440H398V336H350V333H316V250L331 235Z"/>''', invert=True))
    # The near fence closes the gap that led to the door.
    for dx, dy in ((27, -13), (54, -26), (80, -39), (107, -52), (134, -65)):
        stamp(back, front, '<path d="M382 440H409V491.5H414.5V498H409V510H382Z"/>', dx, dy)
    return back


def cinema(front):
    # Without sign and marquee the gable is one striped wall between two idols.
    # The far idol is the corner one again, 134 px further right and 66 px up;
    # only the dark side of its hats was never visible.
    stripes = "".join(f'''<path d="M{x} 190V{y}" stroke="#225555" stroke-width="3"/>
        <path d="M{x + 3.4} 190V{y}" stroke="#556666" stroke-width="3.8"/>''' for x, y in ((294.4, 426), (322.4, 412)))
    foot, sand = seabed([(285, 451), (312, 435.5), (338, 422.5), (354, 413)], "#443300", 3.4)
    side = "M359 220L356.8 231L359.8 236L356 254V259L359.2 265.5L355.4 286V292L359 298L355.8 304V307.5L359 312L355.2 317.5V322L358.4 327L355 337"
    hats = "".join(f'''<path d="M371 {band}L356 {band - 6}L359 {brim - 5.5}L371 {brim}Z" fill="#993300"/>
        <path d="M371 {band}L357 {band - 5.6}" stroke="#cc6622" stroke-width="1.5"/>
        <path d="M371 {brim}L359 {brim - 5}" stroke="#552200" stroke-width="1.8"/>'''
                   for band, brim in ((232, 239.4), (262.4, 270), (296.4, 303.8), (312.2, 317), (326, 331)))
    back = draw(front.size, f'''
    <path d="M268 190H372V402L268 453Z" fill="#aaaa88"/>{stripes}
    <path d="M266 270L298 190H400V250L300 206L282 250L268 285Z" fill="#777755"/>
    <path d="{side}V400" stroke="#777755" stroke-width="11"/>
    {louvre(300.5, 262.5, 36, 34, -.4925, 4, "#332211", "#884400", "#ff8833", "#331100")}
    <path d="M264 440V462L272 456Q278 451 {foot[1:]}L360 410V392.7Z" fill="#ddcc33"/><path d="M264 440L360 392.7" stroke="#aa7700" stroke-width="4.4"/>
    {sand}<path d="M268 459Q275 451.5 288 451.6" stroke="#443300" stroke-width="3.2"/>
    <path d="{side}L359 350V362H371V220Z" fill="#aa4411"/><path d="M371 331L358 326L355 337L359 350V362H371Z" fill="#993300"/>{hats}
    <path d="M359.5 335L365 337.5V345H359.5Z" fill="#dd7744"/><path d="{side}V342" stroke="#442200" stroke-width="4"/>''')
    stamp(back, front, """<path d="M218.5 402L223 401.5L226.5 408L232 410V424L274 444V447.5L271.5 449.5L269 454.5L267.5 457L270 459V466L273 476H252L235 482L219 474.5
        L218.5 462L221 442L225 436L224.5 425Z"/>""", 134, -66)
    return repaint(front, """<path d="M272 254L294.8 196.6L364 228.6H369V362L411 382H417V412L335 452L300 460L285 456L272 458V451
        L274.6 447V427L272 422Z"/>""", behind=back)


def puff(front):
    # The lawn stripes lie on parallels with y + x/2 constant and simply run on
    # where the porch and the path were. One picket was missing from the fence.
    stripes = "".join(f'<path d="M180 {a - 90}L345 {a - 172.5}V{b - 172.5}L180 {b - 90}Z" fill="#99ff00"/>' for a, b in ((280, 324.5), (368.5, 390.5), (434.5, 459.5), (502.5, 530)))
    skirt = "M224.4 200V274Q224.4 284 219 289.6Q213.5 294 205 296Q198 297.7 190 297.8"
    columns = "".join(f'<path d="M{x} 215V300" stroke="{color}" stroke-width="{width}"/>' for x, width, color in
                      ((195, 4, "#ff66cc"), (212.5, 14.6, "#ffaaee"), (218, 2, "#ffbbee"), (191.5, 2.8, "#cc0088")))
    back = draw(front.size, f'''
    <clipPath id="lawn"><path d="M185 212H230L244 236V290L342 339V345L313 356L230 398L185 380Z"/></clipPath><clipPath id="tower"><path d="{skirt}H170V200Z"/></clipPath>
    <g clip-path="url(#lawn)" stroke-linecap="butt"><path d="M180 190H345V400H180Z" fill="#ccff00"/>{stripes}</g>
    <g clip-path="url(#tower)" stroke-linecap="butt"><path d="M170 200H230V300H170Z" fill="#ff55cc"/>{columns}<path d="{skirt}" stroke="#ff66cc" stroke-width="7"/></g>
    <path d="M184 297Q206 299 219 291Q206 302 184 302Z" fill="#77dd00"/><path d="{skirt}" stroke="#d80096" stroke-width="3.9" stroke-linecap="butt"/>''')
    back = repaint(front, """<path d="M183.4 238.5L224 220.5L229 222L242.5 237V251L238 254.5H231V287L300 321.5L303.5 323.4L315 331L341 343V347H336L314.6 336.5
        V331.6L303 324.2L300 324.8L294 334L286 338.4L282 334.6H278.6L275.8 340.2L200 303.5L186 302.5V299.4L193 299V263L183.4 256Z"/>""", behind=back)
    stamp(back, front, """<path d="M284.5 340L294 334.5L300.5 324L304 324L314 331.5V361.5L304 362.5L297 366L292 371.5L289.5 372V344Z"/>""", 23, -11)
    stamp(back, front, """<path d="M352 306.5L363 300.5V335.5L358.5 336.5V310Z"/>""", -23, 11)
    stamp(back, front, '<path d="M315 256H322V271H315Z"/>', -88, -42)  # The tuft under the awning.
    back.alpha_composite(draw(front.size, '''<path d="M313.5 362.5Q319 354.5 328 351Q335 348.6 345 349" stroke="#332200" stroke-width="2.7"/>'''))
    return back


def ice_cream(front):
    # The patchwork runs on where awning, posts and doors were. Its seams are
    # the front's own, continued to the next one. The porthole sits where the
    # game lights it, 9 px further right and 16 px higher than in front.
    seam = "#880044"
    wall = draw(front.size, f'''
    <clipPath id="wall"><path d="M163 150H364.95V294.5L356 298.5L349 305L344 313L332 317L320 323L308 328L300 332L292 337L284 341L272 344L260 348L248 358L236 365L220 372L212 378L204 382H186L171 391H163Z"/></clipPath>
    <g clip-path="url(#wall)"><path d="M160 150H366V400H160Z" fill="#aa5599"/><path d="M190 229.7L267 192.9V306.4L190 342.6Z" fill="#ee8866"/>
    <path d="M190 342.6L267 306.4V400H190Z" fill="#8855aa"/><path d="M267 312L340 278V400H267Z" fill="#ee8866"/>
    <g stroke-linecap="butt" stroke="{seam}" stroke-width="2.9"><path d="M190 225V351.4M163 256.9L190 244.6M190 229.7L267 192.9V350M190 342.6L267 306.4M267 312L340 278M340 187V325"/></g>
    <path d="M357 150V310H363V150Z" fill="#dd99cc"/><path d="M357.5 150V310M362.5 150V310" stroke="#d580b3"/><path d="M358.5 150V310M361.5 150V310" stroke="#ee99cc"/>
    <path d="M340 187.1L364 176.1" stroke="{seam}" stroke-width="2.9" stroke-linecap="butt"/>
    <path d="M363 150H366V310H363Z" fill="{seam}"/>
    {rivets(seam, 2.2, """184.5 307  184.5 325  184.5 343  197 345.8  213 338.4  229 331  245 323.5  260 316.4  260.8 214  260.8 232  260.8 250  260.8 268  260.8 286
        346 206.5  346 224.5  346 242.5  346 260.5  346 278.5  346 296.5  334.3 290  334.3 306  273.5 316  289 308.8  304.5 301.5""")}</g>''')
    back = repaint(front, """<path d="M191.5 231L265.6 195.5L268 194.6L344 156L350 159L388 203V240H365V237L361 241.5L356 247.5L351.5 251V300.6L348 304.3L344.4 308.4L340 312.4L332 315.6L320 321.6
        L308 326.6L300 330.7L292 335.6L284 339.6L272 342.6L260 346.7L256 348.7L248 356.6L244 359.6L236 363.5L224 367.8L216 373.6L208 377.6L200 380V374L206 372V334L191.5 340.5V345.4L180 350.6V309L166 307L163 300V268L170 257.8L191.5 256Z"/>""", behind=wall)
    # Both boards and the cone show their plain backs: bare wood on two battens
    # each, and no letters.
    face, edge, dark = "#bb7733", "#551100", "#995522"
    battens = "".join(f'''<g transform="translate({x} {y}) rotate({turn})"><path d="M{-half} -4.4H{half}V4.4H{-half}Z" fill="{dark}" stroke="{edge}" stroke-width="2.4"/>
        <path d="M{3 - half} -2.2H{half - 3}" stroke="#dd9955" stroke-width="1.3"/>{rivets(edge, 1.5, f"{5 - half} .8  {half - 5} .8")}</g>'''
                      for x, y, turn, half in ((194, 187, 27, 19), (211, 151, 27, 17), (302, 112, 112, 16), (336, 126.5, 112, 16)))
    signs = draw(front.size, f'''
    <path d="M206 113L213 118L218 119L232.4 157L226.4 171.5L217.5 190L212.3 200Q206.5 209.5 199 212.9Q190 216.3 181 213.6Q168.4 208 168 190Q168.6 184 171 179.5Z" fill="{face}"/>
    <path d="M284 88H298.5L320 97.8L340 107.5Q358.8 116.5 358.8 130.5Q357.6 150.4 336 150.6Q327 150.2 320 147.5L275 128L284 89Z" fill="{face}"/>
    <path d="M211 122L176 191M222 133L190 203M288 98L349 124M281 115L343 141" stroke="{dark}" stroke-width="1.6"/>
    <path d="M331 107L341 111.7Q351 117 353.6 125M207.5 119L172.5 184" stroke="#dd9955" stroke-width="2"/>
    <path d="M232.4 157.6L226.4 171.5L217.5 190L212.3 200Q206.5 209.5 199 212.9Q190 216.3 181 213.6Q169.5 208.5 168.4 195M206 115L170.6 180.5Q168.6 184 168.6 190V197
        M284 87.2H298.5L320 97.8L340 107.5Q358.8 116.5 358.8 130.5Q357.6 150.4 336 150.6Q327 150.2 320 147.5L274 127.4" stroke="{edge}" stroke-width="2.7" stroke-linecap="butt"/>{battens}
    <path d="M224.6 114L284 86L256.5 187.5L252 189Z" fill="#554400"/>
    <path d="M238 115.6L240 112L250 106.2L262 100.8L282.2 93.5L258.6 180H255.5L247 151L241 130.6Z" fill="#886611"/>
    <path d="M275 96L271.4 104L267.6 120L259.6 160L257.4 172H258.4L261.4 160L271.6 120L275.7 104L278.2 94.9Z" fill="#eecc66"/>
    <path d="M238 115.6L240 112L250 106.2L262 100.8L280 94M238 115.6L241 130.6L247 151L255.5 180" stroke="#664400" stroke-width="1.2"/>''')
    back.alpha_composite(signs)
    stamp(back, front, """<path d="M164 289V281L166.8 271.8L172.6 264L180 260L187.4 259.8L195.4 263.2L200 268L202.2 275L201.6 282.6L197.8 291.6L191.8 298.8L184.6 303.8L177 304.6L169.8 301.4L165.6 295.4Z"/>""", 9, -16)
    back.alpha_composite(draw(front.size, fan(304, 229, 25, -.47, "#770000", "#cc5577", "#eeaabb", "#441133")))
    return back


def market(front):
    # Under skull, bones and doors the planks and both gold straps run through.
    # The second strap is the first one again, 124 px further right and 59 px up.
    seams = "".join(f'<path d="M222 {y}L478 {y - 128.5}"/>' for y in (498.6, 538.7, 572.8, 602.8, 636.8))
    def strap(light, lower):
        # Face, folded edge and outline. The bright upper end of the roof part stops at light.
        return f'''<path d="M60 301.7L312 420V560H271V446L60 347.8Z" fill="#ffcc11"/><path d="M279 548.6L310 535.8V560H279Z" fill="{lower}"/>
        <path d="M60 301.7L{light + 61} {302.2 + .469*light:.1f}L{light} {309 + .469*light:.1f}L60 337Z" fill="#ffee44"/><path d="M279 512L310 521V534L279 547Z" fill="#ffee44"/>
        <path d="M60 338L278 440V560H271V446L60 347.8Z" fill="#885500"/>
        <g stroke="#ffff99" stroke-width="2.1" stroke-linecap="butt"><path d="M60 337L278.9 440V547L279.6 550V560M278.9 440L311 422.4"/></g>
        <path d="M274 547.8L311 532.4" stroke="#885500" stroke-width="3"/><path d="M275 550.9L311 535.9" stroke="#ffff99" stroke-width="2.2"/>
        <path d="M60 301.7L312 420V560M60 347.8L271.1 446V560" stroke="#332200" stroke-width="5.4" stroke-linejoin="miter"/>'''
    foot = "M236 460L480 338V556L463 563.6L452 567.8L444 571.8L435 576V560H391V600.5L386.5 607L381 604L367 617L363 614L351 625L344 623L331 634L326 633L316 641V600H236Z"
    back = draw(front.size, f'''
    <path d="M196 330L236 265L312 228V248L464 324V342L270 446Z" fill="#cc5500"/><path d="{foot}" fill="#994400"/>
    <clipPath id="wall"><path d="{foot}"/></clipPath><g clip-path="url(#wall)" stroke="#331100" stroke-width="3.6">{seams}</g>
    <g stroke="#aa4400" stroke-width="3.5" stroke-linecap="butt"><path d="M196 326L240 306M196 346L262 311M204 366L275 326M226 379L290 338M244 389L310 345M267 399L333 356.6M289 409L355 366.4"/>
        <path d="M262 238.6L441 334.4M262 253.8L412 336.4M380 336.5H464M441 337L412 351.5M412 337L398 344"/></g>
    <path d="M240 455.5L476 338" stroke="#ff8833" stroke-width="5.4" stroke-linecap="butt"/>
    <path d="M242 268.6L300 239.6" stroke="#221100" stroke-width="4.6" stroke-linecap="butt"/><path d="M314 249L464 324.5" stroke="#221100" stroke-width="6.2" stroke-linecap="butt"/>
    <clipPath id="roof"><path d="M196 230H480V660H196Z"/></clipPath><g clip-path="url(#roof)">{strap(143, "#ffee44")}<g transform="translate(124 -59)">{strap(170, "#ffcc11")}</g></g>''')
    back = repaint(front, """<path d="M229 302V284L236 273L247 266L249 260L258 251L283 246L299 256V289L320 314L327 300L345 287L360 281L368 279L378 262L372 257L367 249L365 238L368 224L379 213L394 209L408 213L416 222L426 223.5L438 232
        L444 250L440 268L429 280L414 283L407 293L417 299L427 316L433 335L437 355V414L450 414.5L464 419.5L472.5 431L474.5 446L470 458L461 468.5L456 472V480L445 487L432 490.5L420 488L405 491.5L392 499L372 505H352L337 501.5
        L324 494L326 508L324 525L313 538L296 543L281 539L273 529L261 526L249 516L242.5 500L244.5 486L255 473.5L268 468L277 471L290 440L291 424L294 412L294.5 400L296.5 380L301 352L271 327L262 324L250 324L237 316Z
        M316.4 640V560L320 545L329 533L342 526L356 525L373 529.5L384.5 546L388.5 562V600L386.4 606L389 618L336 645L333 636L326 633Z
        M437.8 571V530L441 525L448 522L456 524.5L461.5 532L463.6 545V562.4L452 566L444 570.6Z"/>""", behind=back)
    # Bolts of the hidden upper pieces and near the fold of the second strap.
    bolt = '<ellipse cx="419" cy="514" rx="7.4" ry="10.2"/>'
    stamp(back, front, bolt, -124, -24)
    stamp(back, front, bolt, 0, -83)
    stamp(back, front, '<ellipse cx="267.4" cy="413.8" rx="9.4" ry="7.6"/>', 124, -59)
    # The scroll shows its blank back. Both posts run up behind it and hold it with two clamps each.
    posts = "".join(f'''<path d="M{x} {top}V{foot}" stroke="#222222" stroke-width="15.8"/><path d="M{x - 2.4} {top}V{foot - 1}" stroke="#444444" stroke-width="3.6" stroke-linecap="butt"/>
        <path d="M{x + 1.4} {top - 3}V{foot + 3}" stroke="#7799aa" stroke-width="4.4" stroke-linecap="butt"/>''' for x, top, foot in ((184.6, 160, 377.5), (306.6, 100, 317.5)))
    clamps = "".join(f'''<g transform="matrix(1 -.49 0 1 {x} {y})"><path d="M-17 -5.5H17V5.5H-17Z" fill="#667788" stroke="#222222" stroke-width="3.4"/>
        <path d="M-14.6 -2.6H14.6" stroke="#99bbcc" stroke-width="1.6" stroke-linecap="butt"/>{rivets("#222222", 1.7, "-11.6 1.2  11.6 1.2")}</g>'''
                     for x, y in ((184.6, 188), (184.6, 262), (306.6, 128), (306.6, 202)))
    back.alpha_composite(draw(front.size, f'''
    <path d="M123 171.6Q140 170 152 162L160 158.2L388.6 47V190L160 304L142 312L131 314.8H123Z" fill="#eeddcc"/>
    <path d="M262 253L290 94.4L322 79V223.4Z" fill="#ddddbb"/><path d="M334 73.4L388.6 47V190L334 217.4Z" fill="#eeeedd"/>
    <path d="M200 286.6L345 214.6" stroke="#222200" stroke-width="4.6" stroke-linecap="butt"/>{posts}{clamps}
    {tufts([(316, 641.6, 326, 633.6, 334.6, 640), (331, 634, 344, 624, 355, 630), (349, 627, 362, 615.4, 373, 621), (366, 618.4, 380, 606, 392, 613), (386.6, 606.4, 395, 598, 403, 604)], "#443300")}'''))
    return back


def flower_shop(front):
    # The door gives way to the pink wall with a downpipe. The window keeps its
    # place, and the last flower box now stands in front of plain wall.
    edge, dark, metal, light = "#335566", "#558899", "#88aabb", "#cceeee"
    clamps = "".join(f'''<g transform="matrix(1 -.3 0 1 412 {y})"><path d="M-9.5 -3.6H9.5V3.6H-9.5Z" fill="{dark}" stroke="{edge}" stroke-width="2.4"/>
        <path d="M0 -1H8" stroke="{light}" stroke-width="1.4" stroke-linecap="butt"/></g>''' for y in (286, 346))
    wall = draw(front.size, f'''
    <path d="M320 304L352 288L402 263L450 240H456V372L444 379L437 381L424 394L414 395L406 398L394 414L380 416L364 429L345 433L332 436H320Z" fill="#ffaa99"/>
    <path d="M320 435H333L342 431.8L362 428.2L371 419.6L380 415L392 413.4L402 401L410 395L423 393.6L433 382.6L440 379L450 376.4L456 371.6" stroke="#771100" stroke-width="1.8"/>
    <path d="M412 250V368Q412 379.5 421.5 382" stroke="{edge}" stroke-width="13.4" stroke-linecap="butt"/><path d="M412 250V368Q412 379.5 421.5 382" stroke="{metal}" stroke-width="8.6" stroke-linecap="butt"/>
    <path d="M409.2 250V368Q409.4 380.4 420.4 384.4" stroke="{dark}" stroke-width="3" stroke-linecap="butt"/><path d="M414.8 250V367Q415 376 421 378.4" stroke="{light}" stroke-width="1.8" stroke-linecap="butt"/>
    <ellipse cx="422" cy="382.2" rx="3" ry="6" fill="#112233" stroke="{edge}" stroke-width="2.4" transform="rotate(14 422 382.2)"/>{clamps}''')
    back = repaint(front, """<path d="M325 303.4L329 302.6L333 298.2L338 295.4L344 294.7L347.5 294.3L350.5 291.2L355 287.4L363 285.8L367 285.2L370 281.6L376 277.6L384 276.2L387 274.8L390 270.8L396 268L402 267.6L405 265.2L409 261.1L416 259.2
        L421.5 258.6L425 254.2L429 251L436 250.2L439 249.2L442 246.6L448 245L453.4 249V371.4L450 375.4L445 378L439 378.8L434 381.2L425 389.6L421 393.4L411 394.4L405 397.6L400 402.6L393 412.6L382 414.6L375 416.6L365 425.6L361 428.4L350 430.8
        L340 432L333 434.6H325Z M399 408L405 400L411 396.4L424 395.6L429 390L435 384L441 381H448V388L420 405L399 414Z"/>""",
        """<path d="M395 411.5Q402 397.6 412 395.4L423.6 394.6Q431 383.4 440 380L452 377.4" stroke="#443311" stroke-width="4.2" stroke-linecap="butt"/>""",
        """<path d="M324 371.6L326.6 372L329.2 374.2L331.6 377.2L333 378.6L334.4 377L335.9 374.4L335.2 371.8V366.6L334.2 364.6L333.3 362.6L334.2 360.6L336 359.9H345.6L348.6 361.9L350.4 365.6L353.6 368.9L355.9 371.8L356.8 374L356 375.9L354.3 377.3L353.3 380
        L351.8 381.4L349.6 381.8L346.4 380.4L344.2 378.2L341 377.2H338.8L337.3 380.8L337 382.4L340.2 384L341.8 386.6L343.2 388L346 389.8L347.8 393L348.2 396.4L347.4 398.8L345 400.8L344.4 405V409L343 411.2L340 412.4H337.1L336.8 416L335 418.4L333.2 419.6
        L333 423L331 425.2L325 428.4Z"/>""", behind=wall)
    # A blank board, held by both posts of the sign, which run on up its back.
    posts = "".join(f'''<path d="M{x - 9.4} {foot}L{x - 7} {top + 7}Q{x - 6.6} {top} {x} {top}Q{x + 6.6} {top} {x + 7} {top + 7}L{x + 9.4} {foot}Z" fill="#aa8800"/>
        <path d="M{x - 9.4} {foot}L{x - 7} {top + 7}Q{x - 6.6} {top} {x} {top}Q{x + 6.6} {top} {x + 7} {top + 7}L{x + 9.4} {foot}" stroke="#886600" stroke-width="2.6" stroke-linecap="butt"/>
        <path d="M{x - 6.6} {foot}L{x - 4.6} {top + 8}M{x + 6.4} {foot}L{x + 4.4} {top + 8}" stroke="#eecc33" stroke-width="2.2" stroke-linecap="butt"/>{rivets("#665500", 2.2, f"{x} {top + 10}  {x} {(top + foot)/2 + 4}")}'''
                    for x, top, foot in ((195.4, 104, 199), (289.6, 52, 155)))
    back.alpha_composite(draw(front.size, f'''<path d="M187.6 97L193 93L202 87L212 80L240 68L262 53L288 44L306 43L310 82L300 92L288 104L288 122L262 142L214 161.6L202 160L198 136L186 132Q189 114 187.6 97Z" fill="#552211"/>
    <path d="M160 152L322 71M184 168L312 104M212 92L326 50" stroke="#441100" stroke-width="2"/>{posts}'''))
    return back


def hospital(front):
    # Behind arch and anchor sign the beams run on to the far corner, and the
    # tower gets its rim, seams and outline back. One pipe breaks up the wall.
    grain = "".join(f'<path d="M{x} {y + 3}Q{x + w*.35:.0f} {y - w*.2:.0f} {x + w} {y - w*.43:.1f}Q{x + w*.6:.0f} {y - w*.14:.1f} {x} {y + 3}Z"/>'
                    for x, y, w in ((296, 247, 108), (384, 189, 46), (290, 301, 66), (346, 262, 84), (286, 364, 78), (352, 322, 74), (300, 344, 46), (284, 397, 78), (366, 345, 58)))
    joints = "".join(f'''<path d="M262 {y + 3.4}L434 {z + 3.4}" stroke="#dd9966" stroke-width="2.2"/><path d="M262 {y}L434 {z}" stroke="#221100" stroke-width="3.8"/>'''
                     for y, z in ((283.2, 196.5), (337.7, 248.9), (389.6, 298.6)))
    pipe = "M368 257L376 261Q385 265.6 385 276V322"
    wall = draw(front.size, f'''
    <clipPath id="wall"><path d="M262 186H434.7V326L262 419.4Z"/></clipPath><g clip-path="url(#wall)" stroke-linecap="butt"><path d="M262 180H436V420H262Z" fill="#886644"/>
    <path d="M290 180H436V160.5L290 232.5Z" fill="#aa7744"/><path d="M290 214.8L342 189.6" stroke="#dd9966" stroke-width="2"/><path d="M290 218L342 192.6" stroke="#221100" stroke-width="3.6"/>
    <path d="M290 232.4L432 162.6" stroke="#dd9977" stroke-width="4"/><g fill="#775533">{grain}</g>{joints}
    <path d="M430 200V330" stroke="#e8a470" stroke-width="2.6"/><path d="M433.1 200V330" stroke="#221100" stroke-width="3.4"/><path d="M262 417.5L434 325.2" stroke="#221100" stroke-width="3.8"/></g>
    {tufts([(290, 409, 305, 397.6, 317, 401), (318, 395, 336, 380.6, 350, 383), (343, 382, 356, 370, 367, 374), (372, 367, 391, 351, 405, 354), (397, 353, 410, 341.4, 421, 344), (414, 345, 429, 331.4, 444, 333)], "#553311", 3.4)}
    <path d="M290 170H304V193.4L290 188.6Z" fill="#4477cc"/><path d="M290 187.6Q297 191.4 305 193.4" stroke="#113377" stroke-width="3.6" stroke-linecap="butt"/>
    <path d="M230 170H239V280H230Z" fill="#4477cc"/><path d="M239 170H292.4V252L290 270L258 276H239Z" fill="#5599ee"/><path d="M257 231Q277 225 292 206V252L290 270L257 276Z" fill="#88bbff"/>
    <path d="M257 231Q277 225 292 206M256.5 190V280" stroke="#2233aa" stroke-width="2.6" stroke-linecap="butt"/>''')
    back = repaint(front, """<path d="M233.5 210L238 206L290 182L295 181L300.5 184L302.6 190V243L300 248.8L245 273.8H238L233.6 268Z
        M281.6 344V322L285.6 314V303L290 290L299 273L311 256L322 245L334 237.4L350 233.6L364 227.4L376 219.4L388 211.6L402 208L415 209L427.4 214V200H436V220L450 238L458 260L463 284V306L469 307V315L460 319L473 320V328L459 333V344L448 347L443 352V362L428 361
        L412 367L406 360L396 356L386 354L362 368L361 377L378 377V385L357 389L356 397L337 401L335 410L319 413L317 422L303 417L282 412V407L285.4 405V362L287 360L282.6 350Z"/>""", behind=wall)
    # The notches at the corner repeat the visible one. The hidden window box is the upper one again.
    for dy in (52, 102):
        stamp(back, front, '<path d="M427.6 191H437V206H427.6Z"/>', 0, dy)
    stamp(back, front, """<path d="M394.6 187Q395 184.6 397.4 183.6L409 179.8Q415.8 179.6 416 186V201.6Q415.4 204.4 412.4 205.6L402.6 209.6Q395.4 210 394.6 203Z"/>""", -104, 60)
    back.alpha_composite(draw(front.size, f'''<path d="M292.6 181V250Q292.4 257 290.8 264" stroke="#113377" stroke-width="3" stroke-linecap="butt"/>
    <circle r="12.5" fill="#55aabb" stroke="#004455" stroke-width="3" transform="matrix(.87 -.43 0 1 367 257)"/><circle r="9.4" stroke="#88ccdd" stroke-width="1.6" transform="matrix(.87 -.43 0 1 367 257)"/>
    <path d="{pipe}" stroke="#004455" stroke-width="16.4"/><path d="{pipe}" stroke="#88ccdd" stroke-width="10.6" stroke-linecap="butt"/>
    <path d="M369 260.4L374.6 263.2Q381.8 267 381.8 276V322" stroke="#55aabb" stroke-width="4.6" stroke-linecap="butt"/><path d="M388.4 274V322" stroke="#aaeeee" stroke-width="1.8" stroke-linecap="butt"/>
    <path d="M379.6 281Q385 284.4 390.4 281M379.6 303Q385 306.4 390.4 303" stroke="#007777" stroke-width="2"/>
    <path d="M373.6 316Q385 321.4 396.4 316V328Q385 336 373.6 328Z" fill="#88ccdd" stroke="#004455" stroke-width="3"/><path d="M375.2 318.6Q378.4 319.8 381.6 320.2V331.6Q378 330.6 375.2 328.6Z" fill="#55aabb"/>'''))
    return back


def boating_school(front):
    # Siding, base board and sand line close the gap of the door between the two
    # windows. The board on the roof loses its letters and shows two struts.
    seams = "".join(f'<path d="M294 {y + 3.1}L382 {z - 3}"/>' for y, z in ((349, 310.3), (374, 335.5), (399.8, 361), (424.8, 386), (450, 411.5)))
    wall = draw(front.size, f'''
    <path d="M296 340L380 300V434.9L296 477Z" fill="#eeee55"/><g stroke="#ccbb33" stroke-width="2.9" stroke-linecap="butt">{seams}</g>
    <path d="M296 477L380 434.9V446.5L370 450.5L364 455L358 461.5L350 464L343 467L334 474L328 476.5L318 479.5L308 485L300 489L296 490Z" fill="#dd9922"/>
    <path d="M296 474.5L380 432.4" stroke="#ffff66" stroke-width="1.6" stroke-linecap="butt"/><path d="M296 477.1L380 434.9" stroke="#7a4a00" stroke-width="3.2" stroke-linecap="butt"/>
    <path d="M206 131Q217 107 251 74L262 82L290 62H314L324 55L331.6 35Q356 33 382.4 40V148.4L206 236.5Z" fill="#88cc22"/>
    <path d="M285 80.8Q300 76.8 311 64.6" stroke="#335500" stroke-width="3" stroke-linecap="butt"/>''')
    back = repaint(front, """<path d="M301.6 387.5L377 350V445.4L371 447.4L366 450L362.6 456L357 465V483H330L318 486L310 488.4L304 490.4H301.6Z
        M207 132Q218 109 251 76Q262 87 284 86.4L287 78.4L290.4 71L298 66.4L307.6 65L313 70Q318 66 325 55.6L332.4 36.4Q356 34.4 381.4 41V147.6L207 234.6Z"/>""", behind=wall)
    stamp(back, front, """<path d="M243 507.6L301 478.5V488.4L306 495V498H301L297 495.4L286 497L278.4 503.4L282 507V511H278L271 507.6L258 511.6L248 517.4L243 519.6Z"/>""", 58, -29)
    back.alpha_composite(draw(front.size, '<path d="M352 460.6L359 454.4L365 451.2L367.4 452.2L363 457L359.4 463L354 462.8Z" fill="#443300"/>'))
    struts = "".join(strut(x, top, foot, 15, -.49, "#224400", "#77bb11", "#558811", "#99ee22", 6.5, 2.6) + rivets("#335500", 2.2, f"{x + 7} {top + 8}  {x + 7} {foot - 24}")
                     for x, top, foot in ((233, 108, 254), (347, 55, 199)))
    back.alpha_composite(draw(front.size, struts))
    return back


def bakery(front):
    # The round panel wall without letters and door. The upper seam ring peeked
    # out between the letters; it is the lower one again, 108 px higher.
    ring = "M144 281.6Q172 290.6 204 293.2Q240 295 272 288Q290 285.6 306 278.4Q330 267 354 250.4Q370 239 376 219"
    low = "M256 397.2Q286 395.4 306 386.8Q320 380.4 332 372.6"
    shade = "M148 190V271.4Q164 283 192 287Q228 290.6 262 284.6Q284 278.6 299 255.4L314 253Q342 245 366.6 208.4V190Z"
    foot = "M256 330H332V405.6L324.4 410L320.6 414.6L318.8 420.6L301 424L296 431L275 431.4L264 430.4V410L256 404Z"
    def seam(x, top, end, color="#997700", width=3.4):
        return f'<path d="M{x} {top}V{end}" stroke="{color}" stroke-width="{width}" stroke-linecap="butt"/>'
    def bands(box, *stops):
        return "".join(f'<path d="M{a} {box[0]}H{b}V{box[1]}H{a}Z" fill="{color}"/>' for a, b, color in stops)
    wall = draw(front.size, f'''
    <clipPath id="upper"><path d="{ring}V190H144Z"/></clipPath><clipPath id="shade"><path d="{shade}"/></clipPath>
    {bands((200, 326), (149, 163.5, "#bb6633"), (163.5, 255.5, "#dd9944"), (255.5, 368.5, "#eecc66"), (368.5, 376, "#dd9944"))}
    <g clip-path="url(#upper)">{bands((200, 300), (149, 184.3, "#bb6633"), (184.3, 249.5, "#dd9944"), (249.5, 368, "#eecc66"), (368, 376, "#dd9944"))}
        <g clip-path="url(#shade)">{bands((190, 300), (148, 184.3, "#884422"), (184.3, 249.5, "#996633"), (249.5, 368, "#998844"))}</g></g>
    {seam(148.4, 283, 316, "#aa1111")}{seam(268.5, 250, 286, "#664400")}{seam(360.3, 212, 220, "#664400")}{seam(360.3, 220, 246)}{seam(295.5, 284, 330)}{seam(353.3, 251, 288, "#996600", 4)}
    <clipPath id="dark"><path d="M140 200H255V310H140Z"/></clipPath><path d="{ring}" stroke="#997700" stroke-width="4.8" stroke-linecap="butt"/><path d="{ring}" stroke="#aa2211" stroke-width="4.8" clip-path="url(#dark)"/>
    {rivets("#bb3311", 1.9, "154.4 291.5")}{rivets("#665500", 1.9, "262.6 280.6  274.4 278.6")}{rivets("#aa7711", 1.9, "289.6 293.4  301.4 289  347.4 264.4  359.2 256.6")}
    <path d="{foot}" fill="#eecc66"/>{seam(295.5, 330, 391)}{seam(278.6, 395, 431)}{seam(322.6, 379, 411)}<path d="{low}" stroke="#997700" stroke-width="4.8" stroke-linecap="butt"/>
    {rivets("#aa7711", 1.9, "289.6 384.8  301.4 380.4  272.8 402.6  284.4 401  316.8 389")}
    <path d="M274 432Q282 430.8 297 430.6M296 431.4Q301 421.6 319 420.6" stroke="#443300" stroke-width="4.6" stroke-linecap="butt"/>
    <path d="M293 432.6L298.4 428.4L303 436.4Q298.6 434.6 293 432.6ZM315 422.4L320 417L324.4 426Q320 424.4 315 422.4Z" fill="#443300"/>''')
    hatch = f'''<g transform="matrix(1 -.56 0 1 307 310)"><path d="M-5 0H29V42H-5Z" fill="#998844"/>
        <path d="M0 0H34V38H0Z" fill="#6699ff" stroke="#222255" stroke-width="3.2"/><path d="M5 5H29V33H5Z" fill="#4477cc" stroke="#222255" stroke-width="1.8"/>
        <path d="M2.4 35.6V2.4H31.6" stroke="#99ccff" stroke-width="1.6" stroke-linecap="butt"/><path d="M24.4 14V24" stroke="#222255" stroke-width="4"/><path d="M24 14.4V23.4" stroke="#99ccff" stroke-width="1.5"/>
        <path d="M-1 11H8.5M-1 27H8.5" stroke="#222255" stroke-width="3.6" stroke-linecap="butt"/></g>'''
    return repaint(front, """<path d="M149.2 266L152 261.6L160 262L200 268.6L236 269.4L241 267.4L256 266.8L262 263.2L278 257.8L308 245.2L330 234.8L336 231.4L338.4 229.6L342 227L346 224.9L350 222.2L354 220L358 217L362 213.6L369.6 210.8H373.4L374.8 213V256L369 259.4
        L364 268V280.4L349.4 288L342 287.4L341.4 294.4L322 301.4L309 306.6L307 308.6L283 316.6L265 320L256 321.4L240 322.4L206 323.4L203 322.4L160 319L152 317L149.2 313Z
        M259.6 405.2V376L261 364L264 355L268.6 347.6L275 342L283 338L292 335.2L300 334.4L309 336L315.4 339.8L320.6 345.4L325.4 354L329 363.6L330 374V405.6L323 409.6L320 413.2L316.4 424V430L292 439L280 435.6L275 434.6V429.2L263.6 429L265.2 427.4L266.9 425
        L268 422L268.4 419L268 416L266.8 412L264.5 409L260.8 406Z"/>""", hatch, behind=wall)


def juice_bar(front):
    # Porch, posts and doorway go. Wall, plinth and deck close behind them, and
    # the porthole sits where the game lights it, just clear of the plinth.
    navy = "#112277"
    top, white = "244 383.3L252 383.2Q292 380 317 352.6Q329.6 338 334 325", "244 389.7L252 389.6Q294 385.6 320 363Q327 356.6 330 352.4Q334.6 345.6 337 337.6"
    foot, seam = "244 422.4L250 422Q292 414 318 391Q326 384.4 330 378.6", "228 326.8Q262 326 288 313.6Q305 305 318 294.6"
    shade = "M226 240V305.4L262 302.4L276 299.6L300 291.4L320 282L328 278L336 273.4V240Z"
    wall = draw(front.size, f'''<path d="M212 31H304V168H212Z" fill="#ee6600"/><path d="M250 368H342V432H250ZM335 302L342 305.6V340H335Z" fill="#887744"/>
    <path d="M334 301L343 305.4" stroke="#ccbb77" stroke-width="3" stroke-linecap="butt"/><path d="M255.4 417.6L265.6 432M336 331.2H343" stroke="#110000" stroke-width="3.2" stroke-linecap="butt"/>
    <path d="M259 416.8L269.4 431.6" stroke="#bbaa66" stroke-width="2.2" stroke-linecap="butt"/>
    <g stroke-linecap="butt"><path d="M226 240H264V330H226Z" fill="#3355bb"/><path d="M264 240H318V330H264Z" fill="#8866dd"/><path d="M318 240H328.5V350H318Z" fill="#3355bb"/><path d="M328.5 240H334.4V350H328.5Z" fill="#5599ff"/>
        <clipPath id="shade"><path d="{shade}"/></clipPath><g clip-path="url(#shade)"><path d="M226 240H264V310H226Z" fill="#224488"/><path d="M264 240H318V310H264Z" fill="#664499"/><path d="M318 240H328.5V300H318Z" fill="#224488"/><path d="M328.5 240H334.4V300H328.5Z" fill="#4466bb"/></g>
        <path d="M{seam}V390H228Z" fill="#4477cc"/><path d="M226 326.8H236L247 325.4V390H226Z" fill="#8888ee"/>
        <path d="M264 280V324M318 280V356" stroke="{navy}" stroke-width="3.6"/><path d="M247.2 325V388M{seam}" stroke="{navy}" stroke-width="3.4"/>
        <path d="M{top}L338 333V366L330 378.6L244 422.4Z" fill="#77aaff"/><path d="M{white}L338 340V366L330 378.6L318 391Q292 414 250 422L244 422.4Z" fill="#4477cc"/><path d="M329 353.6L337 339L338 340V366L329 380Z" fill="#5599ee"/>
        <path d="M{white}" stroke="#fff" stroke-width="2.8"/><path d="M{foot}" stroke="{navy}" stroke-width="3.4"/><path d="M334.3 240V326.4Q338.4 330 338.4 337V350" stroke="{navy}" stroke-width="3.2"/></g>
    {rivets("#112266", 2.5, "257 317  310.6 313.6  310.6 329.4  310.6 345  239.4 333.6  239.4 349.6  239.4 365.6")}
    {porthole(286, 349.4, 15.4, .82, -.42, "#112255", "#7755bb", "#aa99ee", "#22ffdd", "#22ccbb", 4.4)}''')
    back = repaint(front, """<path d="M231.6 356L231.2 345L232.2 340L234.2 334.6L236.4 329.6L239 324.6L243 319L248 314L254 308.8L262 303.6L272 298.6L284 293L296 287.2L303 283.6L309 281.2L315 280.8L321 282.2L327 285.4L332 289.4L336 293.6L338.4 297L342 303V328H340.2V338
        H336.8V345L330.6 352V378.6L332 379V391L323 397.6L311 397.4L305 402.6L297 407.8L288 412.6L280 415.8L273.4 418.6L273 422L262.6 431L257.6 430L250.4 424V374.4L247 373.2L239.4 370L235 366L232.4 361Z
        M217 60L236 44L250 36L262 31.6H284L303 42L304 47L296 54L292 73L284 74L276 66L262 68L246 72L240 78L225 92L219 90L216 78Z
        M227 135L232 128.4L240 120.6L244 116.7L248 114.7L254 112.1L260 110L266 108.5L272 106.9L278 106L283 105.3V114L280 142L270 143L258 144L250 150L236 163L230 160Z"/>""", behind=wall)
    stamp(back, front, '<path d="M337.4 268H345V291H337.4Z"/>', 0, 36)  # The bamboo joint behind the awning.
    return back


def net_store(front):
    # Planks close the stall between its two posts, from the counter up to the
    # fringe. The sign keeps its frame and shows bare boards on two battens.
    edge, face, light, dark = "#4d1e0e", "#bb7733", "#dd9955", "#995522"
    boards = "".join(f'<path d="M80 {y}L310 {y - 113.3:.1f}" stroke="{edge}" stroke-width="2"/><path d="M80 {y + 2.2}L310 {y - 111.1:.1f}" stroke="{light}" stroke-width="1.6"/>' for y in (142.6, 161.6, 180.6))
    battens = "".join(f'''<path d="M{x} {124.6 - .4925*(x - 74):.1f}L{x + 15} {124.6 - .4925*(x - 59):.1f}V{204.6 - .4925*(x - 59):.1f}L{x} {204.6 - .4925*(x - 74):.1f}Z" fill="{dark}" stroke="{edge}" stroke-width="2.6"/>
        <path d="M{x + 2.6} {127.4 - .4925*(x - 74):.1f}V{200 - .4925*(x - 74):.1f}" stroke="#bb7744" stroke-width="1.8"/>{rivets("#ffcc66", 2.3, f"{x + 8} {137 - .4925*(x - 67):.1f}  {x + 8} {191 - .4925*(x - 67):.1f}")}''' for x in (143, 257))
    fringe = """117 260.6H128L131 258.2L135 255.6L138.4 250.6L140.4 245.6L142 240.6L145 242.6L148 244.6H161L165 241.2L168 236.6L171 231.6L173 225.6L174.6 224.2L178 226.6L181 228.6H194L198 226.2L202 221.6L205 214.6L207 209.2L210 210L214 212.6
        H227L231 209.6L235 204L238 197.6L240 193.6L243 194.2L247 196.6H260L264 192.6L268 188.6L271 181.6L273 176.6L276 178L280 180.6H293L297 177.2L300 174.2"""
    planks = "".join(f'<path d="M{x} 170V290" stroke="#17485c" stroke-width="2.2"/><path d="M{x + 1.9} 170V290" stroke="#66bbd8" stroke-width="1.4"/>' for x in (137.4, 162.4, 187.4, 212.4, 237.4, 262.4))
    wall = draw(front.size, f'''<g stroke-linecap="butt"><path d="M84 119.2L297 14.3L303 15.6L308 22V78L304 86L297 93L290 98.4L104 190L98 192L84 179Z" fill="{face}"/>{boards}<path d="M86 122L306 13.7" stroke="{light}" stroke-width="3"/>{battens}
    <path d="M116 298V255L300 166V212Z" fill="#2f7d9c"/><clipPath id="panel"><path d="M116 288.4V230L292 160V212.8Z"/></clipPath>
    <g clip-path="url(#panel)"><path d="M116 170H292V290H116Z" fill="#3a8fb0"/>{planks}<path d="M{fringe}" stroke="#256a85" stroke-width="21" stroke-linejoin="round"/>
        {"".join(f'<path d="M{x} 170V290" stroke="#17485c" stroke-width="2.2"/>' for x in (137.4, 162.4, 187.4, 212.4, 237.4, 262.4))}</g>
    <path d="M114 289.2L292 212.8" stroke="#0d2c3a" stroke-width="3.4"/></g>''')
    # The brush hid part of the right post. It repeats from below up to the fringe.
    for dy in (-20, -14):
        stamp(wall, front, '<path d="M286.4 198H298V212H286.4Z"/>', 0, dy)
    wall.alpha_composite(draw(front.size, '<path d="M293 188.4L298 187.6" stroke="#145378" stroke-width="2.6" stroke-linecap="butt"/>'))
    return repaint(front, f"""<path d="M118.6 98L120.4 102L121.4 107L122.4 114L122.6 122L122.4 130L121.4 135L119.8 141.6L117.8 146.6L114.6 151.6L111 155.6L109.6 158.4L110.6 163L112 167L113.6 171.6L115 177L116.2 180.8L160 159.6L200 139.6L260 110.6L293 94.8L301 89L305 82.4L306.2 76V24
        L304.4 18.8L300 17.4L295 18L260 35.2L200 64.6L160 84.4L120 104.2ZM86 162L91 163.2L94 167L96 173L98 180L100 187.4L100.6 191.6L96.4 188.6L86 178.8Z
        M{fringe}L297.6 177V197L287.8 197.4V214.8L290 216.6L116.6 291Z"/>""", behind=wall)


def krusty_krab(front):
    # The barrel is planked down to the platform, which runs on where the doors
    # were. Shell and arrow show their backs, each held by its own post.
    dark, black, orange = "#332211", "#221111", "#cc8822"
    seams = "".join(f'<path d="M350 {y}L{x} {end}" stroke="{black}" stroke-width="3.8"/>' for y, x, end in ((301.4, 556.6, 195.9), (346.4, 564, 238.6), (396.4, 564, 290)))
    joints = "".join(f'<path d="M{x} {y}V{end}" stroke="{black}" stroke-width="3.4"/>' for x, y, end in ((450, 250, 296), (380, 331, 381), (474, 335, 388)))
    shell = """M56 40L95 38V58L128 50H138V60L120 110L121 118L120.5 128L119.3 140L117 148L112 155L105 160L95 163L88 175L78 179L74 184L62 191L52 190L49 160L45 146H30L28 100Z"""
    board = "M565 352.5L639 382V423L580 397L566 391.5Z"
    foot, sand = seabed([(447, 476), (480, 459.5), (514, 442), (552, 421.2)], "#443300", 4.8, tip=False)
    wall = draw(front.size, f'''<g stroke-linecap="butt"><path d="M546 180H572V345H546Z" fill="#553311"/><path d="M555.6 186Q561 198 562 208Q564.7 218 564.9 230V345" stroke="#663311" stroke-width="6"/>
    <path d="M346 296L540 200L554.6 188Q560 198 561 208Q563.7 218 563.9 230V346L346 452Z" fill="{orange}"/>{seams}{joints}
    <path d="M554.6 186Q560 198 561 208Q563.7 218 563.9 230V345" stroke="{black}" stroke-width="3.8"/>
    <path d="M380 433L548 351V392L430 453L380 477Z" fill="#ffbb44"/><path d="M428 453V474{foot}V391Z" fill="{orange}"/>
    <path d="M380 440.4L542 361.4M426 451.6L549 388.4" stroke="#ffaa33" stroke-width="1.5"/><path d="M426 458.8L549 395.6" stroke="#bb7722" stroke-width="1.6"/><path d="M426 455.3L549 392.1" stroke="#ffee55" stroke-width="5.4"/>
    <path d="M349 448.8L566 343" stroke="{black}" stroke-width="5.6"/><path d="M349 448.8L566 343" stroke="{dark}" stroke-width="2.4"/>
    <path d="M343 300.5Q348.8 315 349.4 326Q350 336 350 350V449" stroke="{black}" stroke-width="5.4"/><path d="M343 300.5Q348.8 315 349.4 326Q350 336 350 350V449" stroke="{dark}" stroke-width="2.4"/></g>{sand}
    <path d="{shell}" fill="#ffddff" stroke="#ffddff" stroke-width="3"/><path d="{board}" fill="#ccbb44" stroke="#ccbb44" stroke-width="3"/>''')
    # One roof bolt repeats beside the joints and along the far arch.
    for x, y in ((439, 267), (439, 290), (461, 256), (461, 279), (369.5, 348), (369.5, 375), (391, 337), (391, 364.6), (463, 351.6), (463, 381), (485, 340.4), (485, 370),
                 (556, 211), (557, 230), (557, 253.6), (557, 281), (557, 305), (557, 334)):
        stamp(wall, front, '<path d="M499 214L501 212.6H505L508 215V217.6L505.5 220.4L503 222H500L497.6 219.5V216Z"/>', round(x - 503), round(y - 217))
    wall.alpha_composite(draw(front.size, "".join(porthole(x, y, 14.6, .8, -.42, black, "#ddaa33", "#ffee55", "#99eeff", "#33bbff", 5.6) for x, y in ((428, 342.5), (521, 295.5)))))
    ribs = "".join(f'<path d="M{x} {y}Q{a} {b} {u} {v}Q{a - 5} {b + 4} {x} {y}Z" fill="#dd99dd" stroke="#ffeeff" stroke-width="2.4"/><path d="M{x} {y}Q{a} {b} {u} {v}Q{a - 5} {b + 4} {x} {y}Z" fill="#dd99dd"/>'
                   for x, y, a, b, u, v in ((22, 118, 40, 144, 58, 184), (28, 68, 52, 110, 67, 184), (87, 22, 92, 100, 80, 184), (125, 31, 118, 100, 92, 178), (141, 47, 130, 100, 105, 164)))
    clamps = "".join(f'''<g transform="matrix(1 -.2 0 1 94 {y})"><path d="M-17.6 -5H20V5H-17.6Z" fill="#4488dd" stroke="#002255" stroke-width="3.4"/>
        <path d="M-15.4 -2.2H17.8" stroke="#77ccff" stroke-width="1.8" stroke-linecap="butt"/>{rivets("#002255", 1.8, "-13.6 1  15.6 1")}</g>''' for y in (290, 322))
    back = repaint(front, f"""<path d="M350.6 304L353 302.5L530 212L538 208L545 199.5L550.5 196L551.5 193L554.3 190.4H561L563.6 194V198L561.6 201.6L558.6 203.6L560 210L562 220L562.8 230V236H565.6V342.6L564 343.6L552 349L540 354.9V376L543 380L547 384V431H484L449.5 474.6L446 472.6L441 471.6L434 472V446
        L426 447.5L420 444L400 436L386 442L384 431.7L356 445.4L352.7 446.9V367L347.2 366V330L347 322L346 316L345.4 310L346 308Z{shell}{board}"/>""", f'''{ribs}<path d="M84 357V271H104.2V357Z" fill="#886600"/><path d="M93.4 357V271H101.6V357Z" fill="#cc8800"/>
    <path d="M84 357V271M104 271V357" stroke="#554411" stroke-width="4.6" stroke-linecap="butt"/><ellipse cx="94.1" cy="271" rx="10.1" ry="5" fill="#ffcc44" stroke="#554411" stroke-width="4.4"/>{clamps}
    <path d="M552.5 361L640 395.5M559.5 378.5L640 412.5" stroke="#998833" stroke-width="1.8" stroke-linecap="butt"/>''', behind=wall)
    for dy in (-24, -48, -72, -90):
        stamp(back, front, '<path d="M588 433H620V457H588Z"/>', 0, dy)
    back.alpha_composite(draw(front.size, rivets("#443300", 3, "604 370  604 404") + rivets("#ddbb66", 1.4, "603.4 369.4  603.4 403.4")))
    return back


def squilliams_tower(front):
    # Below the nose the blue wall closes where the door was, with the shadow of
    # the nose on it and one more arc in the sand line.
    foot, sand = seabed([(216, 1231), (254, 1209)], "#443300", 3.6, tip=False)
    return repaint(front, """<path d="M209.4 1147.4L214 1150L219 1151.6L223 1150.6L240 1142.2L254 1135.2L258.6 1132.8L260.6 1150V1204.4L256 1206.9L254 1209.6L252.8 1212.6V1220L222 1235.6
        L219.6 1232.4L216 1229.8L212 1228.4L209.4 1227.4Z"/>""", behind=draw(front.size, f'''
    <path d="M262 1206V1130H205V1231{foot}Z" fill="#5566bb"/>
    <path d="M205 1138H247L205 1159.2Z" fill="#223366"/><path d="M205 1142.6L216 1149.4Q219 1151 222 1149.6L262 1127.6" stroke="#222244" stroke-width="4.2" stroke-linecap="butt"/>{sand}'''))


def workshop(front):
    # Plain plates close the shed and the round end of the boiler. The lamp over
    # the shutter gives way to the small porthole that the game lights there.
    navy, plate, shade = "#003377", "#7799ee", "#4466bb"
    ring = "M262 219.4Q284 213.6 301.6 224.6Q313 234 318.4 254Q322.6 278 316 299Q309 317 297 333"
    wall = draw(front.size, f'''<g stroke-linecap="butt"><path d="M30 284L79 309V338L88 346V375L85 376L73 366.4L66 366L55 357L46 357.4L36 350H30Z" fill="#334499"/>
    <path d="M22 283.6L79 311.6" stroke="#222266" stroke-width="2.8"/><path d="M34 315.2L81 341M37.8 316V351" stroke="#222266" stroke-width="2.4"/>
    <path d="M208 220H296L314 246V321L313 323.5L308 327L304.6 331L300 331.6L295 334.6L291 341.6L283 340Q270.4 342 265 354L262 353Q250 355 245 367.4L240 366.6L234 367.6L228 371.6H208Z" fill="{plate}"/>
    <path d="{ring}" stroke="{shade}" stroke-width="5" transform="translate(-2.6 1.6)"/><path d="{ring}M203 355.4L209.5 362L213.5 366.2L221 372.6" stroke="{navy}" stroke-width="4.4"/></g>
    {tufts([(66, 366.6, 55, 356.8, 42.6, 361.4), (84.6, 376.4, 73, 366.4, 61, 371)], "#443300", 3.4)}
    <path d="M304.6 331.6Q306.4 326 312 324.6" stroke="#443300" stroke-width="3.4"/>''')
    seams = "M267 243V351M196.8 331.5L317.4 272.3"
    back = repaint(front, """<path d="M35.6 290.6L77.4 311.4V339.2L80 340.4V369L86.4 372.6L85 374.4L78 377.4L44 361L46.8 357.8L44 353.4L40 350.4L35.6 349Z
        M213.6 274.6L265 249V244H270.4V236Q271 221.8 285 221.8Q295 222.4 299.4 230L301 239L312.4 245.4V290L310.8 299V323L310 330.4H305L300 330.4L296 332.8L290.6 336.8L238 364.2L232 366.6L227 370L222 371L216 370.6L213.6 368.6Z"/>""",
        f'''<path d="{seams}" stroke="#77aaee" stroke-width="4.6" stroke-linecap="butt"/><path d="{seams}" stroke="{navy}" stroke-width="2" stroke-linecap="butt"/>
        {rivets(navy, 2.3, "261.4 268  261.4 290  261.4 312  261.4 334  208 335  230 324.4  286 297  305 287.6")}
        {tufts([(245, 367.4, 262, 353, 277, 358.6), (265, 354, 283, 340, 298, 346)], "#443300", 3.6)}''', behind=wall)
    # It is the window of the shed at 60 %.
    window = stencil(front, """<path d="M132 303.4L137 302.4H142L147 304.8L151 307.9L153.6 311.8L155.6 316.2L156.5 321L156.2 326L154.6 331L152.2 335.2L148.7 339.1L144.7 342.6L140.7 345.6L136.8 347.4L133 347.6L129.2 346.6L125.3 344.1
        L121.4 340.7L118.8 336.2L117 331L116.5 325L117.5 319.2L119.5 313.4L123 308.9L127.2 305.4Z"/>""").crop((114, 300, 160, 350))
    back.alpha_composite(window.resize((28, 30), Image.Resampling.LANCZOS), (269, 220))
    return back


def chuminator(front):
    # Handle, hinges, dials and strainer belong to the front. The back keeps the
    # pink grille and gets one service plate.
    body, sheen = "#55aabb", "#77bbcc"
    screws = rivets("#114455", 1.5, "204 157.4  232.6 143.6  204 180.4  232.6 166.4")
    slots = "".join(f'<path d="M210 {y}L227 {y - 8.3:.1f}" stroke="#113344" stroke-width="2.6" stroke-linecap="butt"/><path d="M210 {y + 1.9:.1f}L227 {y - 6.4:.1f}" stroke="#77ccdd" stroke-width="1.1" stroke-linecap="butt"/>' for y in (160.6, 166.8, 173))
    back = repaint(front, """<path d="M203.5 84.8L237.2 68L238 70L248.4 102.8L247 103.5L203.5 125.2Z
        M166 147L173.4 146L179.4 150.4L183 156V196.6L179.4 201.6L172.6 205L162 206.4L160 199.6L160.4 192L164.6 187.6V167L161 162V150Z
        M247 109.8H252V122.6H244.4V112ZM200.6 156L206 146.6L212 135L221 126L225 124.9H235.6L237 120L252 122V172.6L246.4 172.4L240 174.6L214 187H206L200.6 176Z"/>""",
        f'''<path d="M197.6 154.6L238.4 134.7V168.6L197.6 188.5Z" fill="#4499aa" stroke="#2f7788" stroke-width="4"/><path d="M197.6 154.6L238.4 134.7V168.6L197.6 188.5Z" stroke="#ccffff" stroke-width="2"/>
        {screws}{slots}''', behind=draw(front.size, f'''<g stroke-linecap="butt"><path d="M200 80L238 62L252 106L200 130Z" fill="#8877bb"/>
    <path d="M200 126.4L250 101.4" stroke="#7766aa" stroke-width="2.4"/><path d="M237.6 69L249 104.6" stroke="#7777aa" stroke-width="2"/><path d="M158 146L250 104V172L158 216Z" fill="{body}"/>
    <path d="M201.2 130L238.3 118L236 124L208 195L168 212Z" fill="{sheen}"/><path d="M201.2 130L168 212M238.3 118L208 195" stroke="#88bbcc" stroke-width="1.3"/>
    <path d="M247.5 104V172" stroke="#88ccdd"/><path d="M249 104V172" stroke="#99ddee" stroke-width="2"/><path d="M251 107V172" stroke="#c4ffff" stroke-width="2.2"/></g>'''))
    # The game drops two loose parts from the corners and trims the empty rows.
    back.paste((0, 0, 0, 0), (0, 0, 71, 56))
    back.paste((0, 0, 0, 0), (209, 210, 256, 256))
    return back.crop((0, 19, 256, 242))


def stadium(front):
    # All towers are one model, and the walls mirror each other around x = 262.
    # The entrance tower becomes the center one, 126 px further right and 21 px
    # up, with the shell of its neighbor. Statues, sign and doorway are gone.
    lit, olive, sand = "#ffe69c", "#887744", "#443300"
    band = """M222 354L231 358.6L240 361.6L250 363.4L262 363.9L273 363.4L284 360.4L294 355.4L302 347.4L307 338.6H312.8V350L311 357.4L306.4 363.6L298 369.8L286 375L273 378.4L262 379L250 378.4L240 376.2L230 372.4L222 367.6Z"""
    tower = """M348 262H442.2L440.2 280L438.2 299L436.4 314.6L433.6 341L431.8 364L430.4 374.6L419.6 385L412 386L405 390.4L391 390.4L386.6 394L382 389.6L371 391L367 386.6L359 385L348 384.6Z"""
    wall = draw(front.size, f'''<path d="M452 200H502V312L487 318.4L452 320.4Z" fill="{lit}"/>''')
    stamp(wall, front, f'<path d="{band}"/>', 207, -95)
    wall.alpha_composite(draw(front.size, f'<path d="M489 318.4Q481 316.8 473.4 320.4M477.6 322.6L473.4 320.2Q464 318.4 451 321" stroke="{sand}" stroke-width="3.2"/>'))
    # The narrow wall repeats its pattern every 22.3 px.
    gap = draw(front.size, f'''<path d="M428 262H458V350H428Z" fill="{olive}"/><g stroke-linecap="butt"><path d="M444 316.4L430 302.4M444 338.6L430 324.6" stroke="#444411" stroke-width="3.6"/>
        <path d="M444 320.2L430 306.2M444 342.4L430 328.4" stroke="#e4bf62" stroke-width="1.7"/></g>''')
    for dy in (22, 45, 67, 89):
        stamp(gap, front, '<path d="M442 263H452V285.4H442ZM452 224H457V248H452Z"/>', 0, dy)
    wall.alpha_composite(stencil(gap, '<path d="M428 262H451V244H457V320L453.4 320.6L450 324L446.4 331.6L441 338.6L430 348Z"/>'))
    stamp(wall, front, "<path d='M69.4 318.6L72 320.6L75 324L77.8 329.6L81 334.6L86 340L91.6 345V349L74 347V340L61 334V328L69.4 326Z'/>", 524, 0, mirror=True)
    wall.alpha_composite(draw(front.size, f'''<clipPath id="tower"><path d="{tower}"/></clipPath><g clip-path="url(#tower)"><path d="M346 260H446V400H346Z" fill="{lit}"/>
        <path d="M346 260H366.4L369 400H346Z" fill="#e9ac5a"/><path d="M366.4 260H372.6L375.6 400H369Z" fill="#fff5bf"/></g>
    <path d="M442 262L440 280L438 299L436.2 314.6L433.4 341L431.6 364L430.2 375" stroke="#99622f" stroke-width="2" stroke-linecap="butt"/>'''))
    stamp(wall, front, f'<path d="{band}"/>', 126, -21)
    stamp(wall, front, """<path d="M80 371.6H88L93.4 373L97 376L101 379.4L104.6 382.8L106.4 385L112 384.8L116 386.6L119.6 389.4L126 388.6L132 389L135.6 391.4L137.5 392.6L140 389.8L142 388.2L147 387.6L152 388.6L154 389.6
        L156.6 386.6L160 384.4L165 383.6L170 382.8L174 382V402H78ZM81 361H92.6V367.4H81Z"/>""", 524, 0, mirror=True)
    stamp(wall, front, """<path d="M173.4 262H207L209 300L211.4 322L212 339.6H210.6V357L215.4 366L217.4 388L218.6 396L219 402H173.4Z"/>""", 524, 0, mirror=True)
    back = repaint(front, """<path d="M320 281L328.5 268L339 279.6L348.6 268.6H351.4V284H372L386 282.4L399 277.2L407 273.8L412 273.2L417 273L421 272L426 270L431.4 268.2H442V281L446 285.8L449.4 281.4L452 274V246H456V208.6H498V291L494.6 300L490.4 310L487.2 316V323L500 330H532
        V441H312V404H307.4L305.4 398.8L306 396L309 388L311 372L316 357L315.4 337L317 320L319.6 300Z"/>""", behind=wall)
    outline = """M440.5 273.5Q437 272 432 272.3Q427 274 423 279.3Q417.4 281 414.7 286.3Q409 290.4 409 297.5Q410 305.4 418 310.4L423.4 312.8L418 319Q417.4 321.6 420.4 321.6Q428 321 435 313.5V311.2L433 309.4Q440.8 295 442 279Z"""
    back.alpha_composite(draw(front.size, f'''<path d="{outline}" fill="#f5c06c"/><path d="M411.4 294Q411 303 420.4 309.6M423.6 314L420 319.4" stroke="#be813e" stroke-width="3"/>
    <path d="M427.6 277Q431 274.4 437 274.6M417.4 286Q419 283 422 281.8M411.8 293Q412.6 290 414.6 288.8M440.4 277Q439.6 291 434 303" stroke="#fffac3" stroke-width="1.8"/>
    <path d="M438 274.6Q438.6 281 437 287M423 279.3Q426.4 285 425 292.5M414.7 286.3Q419.4 290 418 298M423.4 312.8Q429 312.4 433 309.4" stroke="#6f3e12" stroke-width="1.7"/><path d="{outline}" stroke="#6f3e12" stroke-width="1.9"/>'''))
    return back


def castle(front):
    # The gate of the inner tower closes, and one slit like that of the front
    # tower takes its place.
    back = repaint(front, """<path d="M79.7 175L81.6 170.4L85.4 166.2L90 164.4H95.6L99.6 166.6L102 170L103.6 175V194H97L88 192L79.7 187.4Z"/>""", behind=draw(front.size, '''<path d="M77 160H106V196H77Z" fill="#c59d5d"/>
    <path d="M77 160H106V192.1Q91 192.2 79.4 184.9L77 183Z" fill="#e7be78"/>'''))
    stamp(back, front, '<path d="M128.6 190H138.4V206H128.6Z"/>', -41, -27)
    return back


def lighthouse(front):
    # The red wall and its bright edge run on where the door was, down to two
    # more arcs of sand.
    return repaint(front, """<path d="M154.6 565V508L156.6 499L160.6 492L167 485.4L175 482H189L198 485.4L204.6 492L208 500L209.4 512V535L207.2 540.6L206.9 549.6L200 553L180 563L170 568L165.6 569L161 568L158 566.6Z"/>""",
        behind=draw(front.size, f'''<path d="M150 478H212V540L207 551L194 549L187 552.6L181 562L172 561L159 568.4H150Z" fill="#cc3333"/><path d="M203 478H216V536L206.6 548L206.3 540Z" fill="#ff4444"/>
    <path d="M150 566.4Q157 565.4 160 565.2Q165.6 558.4 171.6 558.2Q176 558.4 180 559.6Q184 549 192 546.6Q199 546 206.4 549" stroke="#881818" stroke-width="1.8"/>
    <path d="M208.6 537Q207.4 543 207.4 551" stroke="#443300" stroke-width="2.4"/>
    {tufts([(180.4, 564, 192.6, 549, 207.6, 552.4), (158.4, 569.4, 171.6, 560.8, 187.6, 567.6)], "#443300", 4.6)}'''))


def cone(front):
    # The annex is a plain box down to the sand, with a small vent shaped like
    # the door arch in front. The base plate runs on behind its corner.
    foot, sand = seabed([(247.4, 385), (274, 371), (300, 357.6), (326, 344), (351, 331.4)], "#665522", 4)
    slats = "".join(f'<path d="M-16 {y}H16" stroke="#669999" stroke-width="3.6"/><path d="M-16 {y - 2.2}H16" stroke="#aaddee" stroke-width="1.2"/>' for y in (-11, -3, 5, 13))
    return repaint(front, """<path d="M249.8 402V386L246.4 382.6V290L262 268L300 260L336 270L344.4 281H349V296H351.4V300L354.6 306V320L364 326V402Z"/>""", f'''
    <clipPath id="vent"><path d="M-15.4 16.6V-4A15.4 15.4 0 0 1 15.4 -4V16.6Z"/></clipPath><g transform="matrix(1 -.515 0 1 296 291)"><path d="M-22 23V-4A22 22 0 0 1 22 -4V23Z" fill="#669999" stroke="#006666" stroke-width="3.4"/>
        <path d="M-19 21.4V-4A19 19 0 0 1 6 -22" stroke="#cceeff" stroke-width="2.2" stroke-linecap="butt"/><path d="M-15.4 16.6V-4A15.4 15.4 0 0 1 15.4 -4V16.6Z" fill="#224444"/>
        <g clip-path="url(#vent)" stroke-linecap="butt">{slats}</g><path d="M-15.4 16.6V-4A15.4 15.4 0 0 1 15.4 -4V16.6Z" stroke="#006666" stroke-width="2"/>
        {rivets("#224444", 1.5, "-18.4 9  18.4 9  -17.6 -9  17.6 -9  0 -21.6")}</g>''', behind=draw(front.size, f'''<g stroke-linecap="butt"><path d="M349 280H360V312.6L349 318.6Z" fill="#ffaa33"/><path d="M349 319L362 312.2" stroke="#cc3300" stroke-width="3"/>
    <path d="M351 256H245V385{foot}Z" fill="#ffaa33"/><path d="M346 262V333" stroke="#f7cc66" stroke-width="2"/><path d="M348.8 262V332" stroke="#cc3300" stroke-width="3.8"/></g>{sand}
    <path d="M351 321.4Q353.6 314.4 362 313" stroke="#665522" stroke-width="3.4"/>'''))


def chum_bucket(front):
    # Without letters and doors the dented wall runs around to its lit edge. One
    # pipe like those at the fist leads down into the sand.
    base, dent, lit, edge, line = "#4477cc", "#2255aa", "#5599ee", "#77aaff", "#003377"
    rim = "M176 300.6L180 299.9Q206 294.4 226 285.4Q240 278.6 248 272.3"
    pipe = "M134 352Q142 352.6 151 351.4Q159.6 350.4 159.6 359V492"
    clamps = "".join(f'<path d="M146.6 {y}Q160 {y + 1} 172.6 {y - 2.4}" stroke="#004455" stroke-width="6.6"/><path d="M148 {y - 1}Q160 {y - .2} 171 {y - 3.2}" stroke="#88ccdd" stroke-width="1.8"/>' for y in (396, 446))
    wall = draw(front.size, f'''<clipPath id="wall"><path d="{rim}L258 280L263.6 300L262 306L258.6 313L255.6 322L257 342L250 360L246 380L240 420L236 440L230 455L226 461L217 462L208 466L200 476L189 477L178 482L171 489L164 486V430L104 420V296Z"/></clipPath>
    <g clip-path="url(#wall)" stroke-linecap="butt"><path d="M100 260H270V500H100Z" fill="{base}"/><path d="M196.4 280H270V500H176.6Z" fill="{lit}"/>
        <path d="M100 290H187V301.5L100 320.4ZM187 380L211 348L224 365.6L204 394ZM104 379.4L112 381L145 386.6L110 404Z" fill="{dent}"/>
        <path d="M176 296L248 262V281L240 288.8L232 294.4L226 298.2L216 303.4L206 307.6L195 310.6ZM184 336L211 348L187 380Z" fill="{base}"/>
        <path d="M253 280L251.6 302L249.6 314L249 321L250.4 332L250.6 342L249.4 350L245.6 360H270V280Z" fill="{edge}"/>
        <path d="M150 476L165 473.4L174 471.8L186 469L198 465L210 460L222 453L228 449L236 441" stroke="{edge}" stroke-width="3.6"/></g>
    <path d="M263.8 298L262 306L258.6 313L256.2 319L255.4 325" stroke="{line}" stroke-width="5.6"/><path d="{rim}" stroke="{line}" stroke-width="5.2" stroke-linecap="butt"/>
    {tufts([(169.6, 490, 189, 475, 205, 482.6), (199, 478, 217, 460.8, 231.6, 467)], "#443300", 5)}''')
    return repaint(front, """<path d="M110.6 346L121 343.6V311L126 307L160 306.4L178 303.4L186 298.9L190 297.9L200 295.1L206 293.4L216 289.9L226 285.4L228.4 288V316L236 311.4L250 301.4L258 300.6L262 306L261.4 311L260 315L257 319L253.4 323L253 342L250.6 352L246 357L240 358L233.6 370
        V446L231.6 449.6L229.6 452L227.6 455.6L226.4 459L225 463.4V466L180 490.4H176.6L174 487.6L170.6 485L167.4 483.6V398L163 386L149.6 384L148.6 389.6L143 392L114 391.4L111.4 386Z"/>""", f'''
    <clipPath id="pipe"><path d="M120 330H180V486L171 485.6L167.6 484L163 483.6L158 485.4L154 488H120Z"/></clipPath><g clip-path="url(#pipe)"><path d="{pipe}" stroke="#004455" stroke-width="17.6"/><path d="{pipe}" stroke="#55aabb" stroke-width="9.4"/>
        <path d="M135 348.4Q142 349 151 347.8Q163.4 346.4 163.4 359V492" stroke="#88ddee" stroke-width="2.2"/><path d="M135 350Q142 350.6 151 349.4Q161.6 348.2 161.6 359V492" stroke="#fff" stroke-width="1.7"/>{clamps}</g>''', behind=wall)


def pineapple(front):
    # The bands of the skin cross behind the door as they do everywhere else,
    # with one dot in the middle of every diamond.
    back = repaint(front, """<path d="M170.4 462V390L171.4 382L174.4 374L179.6 365L186 358.4L193 353.6L199 351.4H208.4L215 354L220 359.4L223.4 365L224.8 371V440L219 441.4L215.6 444.4L213.8 448V451.6L192.4 461.8L189.6 460.4L186 459.2L180 459.4L176 460.8L172.4 462.6Z"/>""",
        behind=draw(front.size, f'''<clipPath id="skin"><path d="M166 346H228V440L222 443L216 450L208 452L201 455L195 462L189 461L182 460L166 464Z"/></clipPath>
    <g clip-path="url(#skin)" stroke-linecap="butt"><path d="M166 346H228V464H166Z" fill="#ffbb11"/><g stroke="#dd5511" stroke-width="7.6"><path d="M149.4 400Q165 418 174 432.6Q183 447 190.6 466"/>
        <path d="M196 334Q212 354 221 370Q229 384 236 398"/><path d="M238 380Q224 395 212 412Q192 440 182 464" stroke-width="7.2"/></g></g>
    <path d="M170 463.6Q177 459.8 183 459.8Q188 460 192.6 463" stroke="#443300" stroke-width="3.6"/>{tufts([(193.8, 463.4, 208, 451.6, 221.6, 457.2)], "#443300", 4.4)}'''))
    stamp(back, front, '<circle cx="94.8" cy="398" r="5.4"/>', 92, -11)
    # The small porthole is the large one at 80 %, a little turned away, with the same shadow below it.
    window = stencil(front, '<ellipse cx="112.2" cy="289.6" rx="35.6" ry="36.6"/>').crop((76, 252, 148, 327))
    back.alpha_composite(draw(front.size, '<path d="M66 379H98Q97 404 82 411Q72 414 66 410Z" fill="#ee5511"/>'))
    back.alpha_composite(window.resize((48, 60), Image.Resampling.LANCZOS), (50, 349))
    return back


def moai(front):
    # The right edge is one straight line again. Brow and eye hide its middle in
    # front, and the cell showed it thinner and 8 px too far in.
    return repaint(front, '<path d="M262 74H334V346H325.4V353H262Z"/>', """<path d="M262 74H277L320.6 353H262Z" fill="#24335e"/>
    <path d="M279.7 168.4L292 176.8M302.6 285.3L305.8 283L309.6 279.4" stroke="#171c45" stroke-width="3.6"/>
    <path d="M275.2 61.4L322.1 353" stroke="#222244" stroke-width="5.6" stroke-linecap="butt"/>""")


def rock(front):
    # The arrow turns around its post. The front's own post runs up to it.
    back = stencil(front, '<path d="M118 0H216V54H154V58H153V60.6H118Z"/>', invert=True)
    for dy in (-6, -12, -18, -24, -30):
        stamp(back, front, '<path d="M153 59H172V65H153Z"/>', 0, dy)
    back.alpha_composite(draw(front.size, '''<path d="M159 34L166 37.4V43.4L159 40Z" fill="#dd8800"/><path d="M162 41.6L166 43.4V50L162 46.4Z" fill="#ffaa00"/>'''))
    stamp(back, front, """<path d="M118 0H216V40H178L171.4 36.6L166.6 39V34.4L158 38.3L156 39.2V56H154V60.6H118Z"/>""", 325, 0, mirror=True)
    return back


def treedome(front):
    # The lawn is one ellipse. Its edge closes where the airlock stood.
    return repaint(front, '<path d="M388 262H592V494H388Z"/>', """<g stroke-linecap="butt"><path d="M404.6 280V443L395 445.6V280Z" fill="#77dd55"/><path d="M404.6 280H563.6V303A279.5 145.4 0 0 1 404.6 443.3Z" fill="#7dd957"/>
    <path d="M561.2 280V303A277 142.9 0 0 1 395 443" stroke="#88ee55" stroke-width="1.6"/><path d="M563.6 280V303A279.5 145.4 0 0 1 395 445.6" stroke="#117755" stroke-width="3.6"/></g>""")


def lifeguard_tower(front):
    # Both rails of the ladder lean against the plain wall, and the two extra
    # ones are gone.
    plates = "M158.9 188L167.1 184V221.9L158.9 225.9ZM218.4 160.9L226.7 156.9V193.8L218.4 197.8Z"
    rails = """<path d="M178 225L177.6 207.6Q178 206.9 179 206.9H183.4Q184.4 207 184.6 208L186 225"/><path d="M214.6 212L213 189Q213.4 188.1 214.4 188.1H218.8Q219.8 188.2 220 189.2L222 212"/>"""
    return repaint(front, "", f'''<path d="M145 197L241 150V192.3L145 238.1Z" fill="#868caf"/><path d="{plates}" fill="#b9bfce" stroke="#515469" stroke-width="1.5"/>
    <path d="M144 238.6L242 191.8" stroke="#25293b" stroke-width="2.7"/><g stroke="#442200" stroke-width="1.6" stroke-linecap="butt">{rails}</g>''', rails)


def same(front):
    """For a part that looks from behind as it does in front."""
    return front


# Cell in the order of load_rear_views in src/render/sprites.c, and the front
# from src/catalog.c. A turned building shows the mirrored front.
BUILDINGS = {
    "pineapple": (0, "moves-in/characters/spongebob/frames/building/PineappleHouse.png", pineapple, False),
    "moai": (1, "moves-in/characters/squidward/frames/building/EasterIslandHouse.png", moai, False),
    "rock": (2, "moves-in/characters/patrick/frames/building/PatricksRock.png", rock, False),
    "treedome": (3, "moves-in/characters/sandy/frames/building/Treedome.png", treedome, True),
    "anchor": (4, "moves-in/characters/pearl/frames/building/MrKrabsHouse.png", anchor, True),
    "puff": (5, "moves-in/characters/mrs-puff/frames/building/MrsPuffsHouse.png", puff, True),
    "cone": (6, "moves-in/shared/frames/building/ConeHouse.png", cone, False),
    "tower": (7, "moves-in/characters/squilliam/frames/building/SquilliamsHouse.png", squilliams_tower, True),
    "krusty krab": (8, "moves-in/characters/mr-krabs/frames/building/KrustyKrab.png", krusty_krab, False),
    "seed shop": (9, "moves-in/shared/frames/building/SeedShop.png", seed_shop, False),
    "bakery": (10, "moves-in/shared/frames/building/Bakery.png", bakery, False),
    "chum bucket": (11, "moves-in/characters/plankton/frames/building/ChumBucket.png", chum_bucket, False),
    "flower shop": (12, "moves-in/shared/frames/building/FlowerShop.png", flower_shop, False),
    "juice bar": (13, "moves-in/shared/frames/building/JuiceBar.png", juice_bar, False),
    "ice cream": (14, "moves-in/shared/frames/building/IceCreamStore.png", ice_cream, False),
    "market": (15, "moves-in/shared/frames/building/BargNMart.png", market, False),
    "boating school": (16, "moves-in/shared/frames/building/BoatingSchool.png", boating_school, False),
    "lighthouse": (17, "moves-in/shared/frames/building/BoatingSchool_Lighthouse.png", lighthouse, True),
    "hospital": (18, "moves-in/characters/mermaid-man/frames/building/Hospital.png", hospital, False),
    "police": (19, "moves-in/characters/police-fish/frames/building/PoliceStation.png", police, False),
    "gym": (20, "moves-in/characters/larry/frames/building/Gym.png", gym, False),
    "cinema": (21, "moves-in/characters/gene/frames/building/ReefCinema.png", cinema, False),
    "jail": (22, "moves-in/characters/man-ray/frames/building/Jail.png", jail, False),
    "museum": (23, "moves-in/characters/king-neptune/frames/building/FryCookMuseum.png", museum, True),
    "bubble stand": (24, "moves-in/shared/frames/building/BubbleStand.png", same, False),
    "dave": (25, "desktop/daves-house.png", dave, True),
    "net store": (26, "desktop/net-store.png", net_store, False),
    "judy": (27, "moves-in/shared/frames/building_accents/FishHouse1_Rust.png", judy, True),
    "harry": (28, "moves-in/shared/frames/building_accents/FishHouse4_Green.png", harry, True),
    "wishing well": (29, "moves-in/shared/frames/building/WishingWell.png", same, True),
    "workshop": (30, "moves-in/shared/frames/debrisdeco/PlanktonsWorkshop.png", workshop, True),
    "lifeguard tower": (31, "moves-in/shared/frames/debrisdeco/LifeGuardTower.png", lifeguard_tower, True),
    "chuminator": (32, "moves-in/shared/obb/decorations/Chuminator.png", chuminator, True),
    "castle": (34, "desktop/sand-castle.png", castle, True),
    "stadium": (35, "desktop/sand-stadium.png", stadium, True),
}

# Six cells had only one bad spot. These shapes mark it on the front, and the
# rest of the cell keeps every pixel.
SPOTS = {
    "moai": """<path d="M268.8 60.6H334V359.6H315.4V352.6L314.5 343.3L311.1 326.4L309.4 313.7L306 292.5L305.4 284.4L307.8 279.2L304.1 254.3L294.5 195L291.5 176.5
        L284 171.2L282.7 163.6L275.5 127.2L269.8 93.2L267 76.3L266 69.5Z"/>""",
    "rock": '<path d="M106 0H216V91H106Z"/>',
    "treedome": '<path d="M397 429H404L434 421L466 408L491 394L519 372.5L541 347.5L556.5 317L558.5 290V283H592V460H397Z"/>',
    "bubble stand": '<path d="M11 133.6L42.7 150L136 105.2" fill="none" stroke="#fff" stroke-width="4.6"/>',
    "wishing well": """<path d="M75 70L89.6 95M98 58.4L113 84M120.6 47L136 72.6" fill="none" stroke="#fff" stroke-width="3.4"/>
        <path d="M126.6 79.4L142 86.5V101" fill="none" stroke="#fff" stroke-width="8.4"/><circle cx="141.3" cy="102.8" r="5.6"/>""",
    "lifeguard tower": """<path d="M166.2 217.9L182 384.9M211.8 194.7L228 367.3" fill="none" stroke="#fff" stroke-width="14.6"/>
        <path d="M174.6 204H188V226H174.6ZM209.6 185H223.4V212H209.6Z"/>""",
}


def elf_apartments():
    """The atlas is full. Keep this elevation at the supplied frame size."""
    with Image.open(ASSETS / "moves-in/characters/stan/frames/building/sbmi_holiday_ElfApartment_2.png") as image:
        front = image.convert("RGBA")
    # Continue both courses of bricks to the corner behind the projecting arch.
    foot, sand = seabed([(186,485),(203,477),(221,469),(237,460),(254,452),(270,444)],
                        "#431710", 4, tip=False)
    back = repaint(front, '<path d="M189 420L216 406L269 401V452H280V504H189Z"/>', f'''
        <path d="M186 419{foot}V399L216 405L186 419Z" fill="#dd8888"/>
        <path d="M187 432L270 391M187 475L270 434M228 400V412M214 419V461M260 396V439M233 452V461"
              stroke="#bb6666" stroke-width="3.6"/>
        {sand}''')
    # A second bay below the gable, using the original window and gold trim.
    stamp(back, front, '<path d="M203 363L237 346L249 352V390L215 406L203 400Z"/>', -13, 61)
    back.paste((0, 0, 0, 0), mask=back.getchannel("A").point(lambda a: 0 if a else 255))
    back.save(ASSETS / "desktop/elf-apartments-rear.png")


def painting(building):
    """The back of one building in the pixels of its front."""
    _, source, paint, _ = BUILDINGS[building]
    with Image.open(ASSETS / source) as front:
        return paint(front.convert("RGBA"))


def fit(image, turned):
    """Bring something drawn on the front to the size and side its cell shows."""
    if turned:
        image = ImageOps.mirror(image)
    span = max(image.size)
    return image.resize([(SIDE*v + span//2)//span for v in image.size], Image.Resampling.LANCZOS)


def rear(building):
    """The finished back of one building, as large as its cell shows it."""
    return fit(painting(building), BUILDINGS[building][3])


def spot(building):
    """A hard-edged mask of the part to replace, or None for the whole cell."""
    if building not in SPOTS:
        return None
    _, source, _, turned = BUILDINGS[building]
    with Image.open(ASSETS / source) as front:
        mask = draw(front.size, f'<g fill="#fff">{SPOTS[building]}</g>').getchannel("A")
    return fit(mask, turned).point(lambda v: 255*(v > 127))


def rebuild(buildings):
    with Image.open(ATLAS) as sheet:
        atlas = sheet.convert("RGBA")
    for building in buildings:
        cell = BUILDINGS[building][0]
        atlas.paste(rear(building), (cell % COLUMNS*SIDE, cell//COLUMNS*SIDE), spot(building))
    atlas.save(ATLAS)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--elf-apartments", action="store_true", help="rebuild the separate Elf Apartments rear")
    parser.add_argument("buildings", nargs="*", metavar="building", help=f"all of {', '.join(BUILDINGS)} by default")
    args = parser.parse_args()
    chosen = args.buildings or ([] if args.elf_apartments else list(BUILDINGS))
    for name in chosen:
        if name not in BUILDINGS:
            parser.error(f"unknown building {name}")
    if chosen:
        rebuild(chosen)
    if args.elf_apartments:
        elf_apartments()
