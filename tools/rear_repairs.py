"""Redraw damaged cells of the rear elevation atlas (Pillow + rsvg-convert).

Each building is rebuilt from its own front. The entrance is cut out, the wall
behind it is drawn here in the front's pixel coordinates, and the result is
fitted into its cell of assets/desktop/rear-views.png. Scale, position and foot
line stay as they were. All other cells keep every pixel, so the script can
run again at any time.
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


def repaint(front, cut, shapes, keep=None):
    """Cut the entrance out of the front and draw the wall behind it."""
    back = stencil(front, cut, invert=True)
    back.alpha_composite(draw(front.size, shapes))
    if keep:  # Original details that overlap the new wall.
        back.alpha_composite(stencil(front, keep))
    return back


def stamp(back, front, shape, dx, dy):
    """Repeat a part of the front dx, dy pixels further on."""
    part = Image.new("RGBA", back.size)
    part.paste(stencil(front, shape), (dx, dy))
    back.alpha_composite(part)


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


def seabed(cusps, color, weight=3.8, bend=(.36, .92)):
    """The wavy sand line at the foot of a wall and the path under it.

    Every arc rises from its cusp, levels out and ends in a thin tip beyond the
    next cusp. List the cusps from the lowest one upwards.
    """
    foot, sand, half = f"L{cusps[0][0]} {cusps[0][1]}", "", weight/2
    for (x, y), (end, top) in zip(cusps, cusps[1:]):
        w, h, side = end - x, top - y, 1 if end > x else -1
        arc = f"Q{x + bend[0]*w:.1f} {y + bend[1]*h:.1f} {end} {top}"
        foot += arc
        sand += f'''<path d="M{x} {y}{arc}" stroke="{color}" stroke-width="{weight}" stroke-linecap="butt"/>
        <path d="M{end - 2*side} {top - half + .2:.1f}L{end + 9*side} {top - .6:.1f}L{end - 2*side} {top + half + .2:.1f}Z
            M{x - 1.6*side:.1f} {y - 1.4:.1f}L{x + 3*side} {y - .6:.1f}L{x - 1.8*side:.1f} {y + 4}Z" fill="{color}"/>'''
    return foot, sand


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


# Cell in the order of load_rear_views in src/render/sprites.c, and the front
# from src/catalog.c. A turned building shows the mirrored front.
BUILDINGS = {
    "anchor": (4, "moves-in/characters/pearl/frames/building/MrKrabsHouse.png", anchor, True),
    "seed shop": (9, "moves-in/shared/frames/building/SeedShop.png", seed_shop, False),
    "police": (19, "moves-in/characters/police-fish/frames/building/PoliceStation.png", police, False),
    "jail": (22, "moves-in/characters/man-ray/frames/building/Jail.png", jail, False),
    "gym": (20, "moves-in/characters/larry/frames/building/Gym.png", gym, False),
    "museum": (23, "moves-in/characters/king-neptune/frames/building/FryCookMuseum.png", museum, True),
    "dave": (25, "desktop/daves-house.png", dave, True),
    "judy": (27, "moves-in/shared/frames/building_accents/FishHouse1_Rust.png", judy, True),
    "harry": (28, "moves-in/shared/frames/building_accents/FishHouse4_Green.png", harry, True),
}


def rear(building):
    """The finished back of one building, as large as its cell shows it."""
    _, source, paint, turned = BUILDINGS[building]
    with Image.open(ASSETS / source) as front:
        back = paint(front.convert("RGBA"))
    if turned:
        back = ImageOps.mirror(back)
    span = max(back.size)
    return back.resize([(SIDE*v + span//2)//span for v in back.size], Image.Resampling.LANCZOS)


def rebuild(buildings):
    with Image.open(ATLAS) as sheet:
        atlas = sheet.convert("RGBA")
    for building in buildings:
        cell = BUILDINGS[building][0]
        atlas.paste(rear(building), (cell % COLUMNS*SIDE, cell//COLUMNS*SIDE))
    atlas.save(ATLAS)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("buildings", nargs="*", metavar="building", help=f"all of {', '.join(BUILDINGS)} by default")
    chosen = parser.parse_args().buildings or list(BUILDINGS)
    for name in chosen:
        if name not in BUILDINGS:
            parser.error(f"unknown building {name}")
    rebuild(chosen)
