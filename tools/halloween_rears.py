"""Rebuild the rears of the Halloween buildings from their supplied fronts (Pillow + rsvg-convert).

As with the fish houses, whatever isn't an entrance or a sign stays the front's
own art. The rest is taken out and the wall behind it drawn, in the front's
pixel coordinates and colors. Then the building is turned around.

The windows that light up at night are listed in rear_panes in
src/render/lighting.c. Whoever moves a window here has to move its entry there.
"""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps

ASSETS = Path(__file__).resolve().parents[1] / "assets"
FRAMES = ASSETS / "moves-in/shared/frames"


def double(image):
    return image.resize((image.width*2, image.height*2), Image.Resampling.LANCZOS)


def draw(back, shapes):
    """Paint SVG shapes, given at the front's size, over a picture of twice that size."""
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{back.width//2}" height="{back.height//2}" fill="none"
        stroke-linecap="round" stroke-linejoin="round">{shapes}</svg>'''
    png = subprocess.check_output(["rsvg-convert", "-z", "2"], input=svg.encode())
    back.alpha_composite(Image.open(BytesIO(png)).convert("RGBA"))


def area(back, points):
    mask = Image.new("L", back.size)
    ImageDraw.Draw(mask).polygon([(x*2, y*2) for x, y in points], fill=255)
    return mask


def clear(back, points):
    cut = area(back, points)
    back.paste((0, 0, 0, 0), mask=cut)
    return cut


def clone(back, points, dx, dy):
    """Cover a part with the picture's own wall from dx, dy further on."""
    wall = Image.new("RGBA", back.size)
    wall.paste(back, (round(-dx*2), round(-dy*2)))
    back.paste(wall, mask=area(back, points))


def keep(back, front, points):
    back.paste(front, mask=area(back, points))


def haze(back, cut, radius, gain):
    """Three houses stand in a green glow, a blurred copy of their outline. Renew it around a cut."""
    color = "#66ff00"
    near = ImageChops.difference(back.convert("RGB"), Image.new("RGB", back.size, color)).convert("L")
    old = ImageChops.multiply(near.point(lambda d: 255 if d < 24 else 0),
                              back.getchannel("A").point(lambda a: 255 if a < 245 else 0))
    figure = back.copy()
    figure.paste((0, 0, 0, 0), mask=old)
    pad = 6*radius
    glow = ImageOps.expand(figure.getchannel("A").point(lambda a: 255 if a > 245 else 0), pad)
    for _ in range(3):
        glow = glow.filter(ImageFilter.BoxBlur(2*radius))
    new = Image.new("RGBA", back.size, color)
    new.putalpha(ImageOps.crop(glow, pad).point(lambda a: min(204, int(a*gain))))
    new.alpha_composite(figure)
    # All of the cut, and a soft seam outside it, so that the old glow runs on into the new one.
    seam = ImageOps.crop(ImageOps.expand(cut, pad).filter(ImageFilter.GaussianBlur(radius)), pad)
    back.paste(new, mask=seam.point(lambda a: min(255, a*4)))


def outhouse(image):
    back = double(image)
    draw(back, '''
    <path d="M91 204H134.6V275L128 281.5L119 287L108 290.5H89L90 240Z" fill="#885588"/>
    <path d="M103 293.6Q123 291 135.6 275.4" stroke="#221122" stroke-width="3.8"/>
    <g stroke="#553366" stroke-width="4" stroke-linecap="butt">
        <path d="M124.4 200L125 233.5M110.2 236V289"/>
        <path d="M89.8 238.4Q113 238.4 134.6 228"/></g>
    <g fill="#553366"><circle cx="118.6" cy="228" r="1.9"/><circle cx="130.4" cy="223" r="1.7"/>
        <circle cx="104" cy="244.6" r="2"/><circle cx="116.6" cy="242.4" r="1.9"/>
        <circle cx="103.6" cy="282" r="1.8"/><circle cx="116.8" cy="279" r="1.8"/></g>
    <path d="M97.5 207.5L117 203.4V221L97.5 225.4Z" fill="#aa77aa" stroke="#442244" stroke-width="2.6"/>
    <path d="M101.4 212L113 209.5M101.4 216.4L113 213.9M101.4 220.8L113 218.3" stroke="#442244" stroke-width="2"/>
    <path d="M86 291.4Q94 287.2 101 287.7Q109 289 113.8 295.8Q105 291.8 96.5 291.6Q91 292 86 294Z
        M120.2 293.2Q122.5 284.4 131 277.4Q135.5 274.8 141 275.8Q145.5 276.6 148.4 278.4Q141 279.2 135.6 280.4
        Q128.5 284 125.4 288.4Q122.8 291 120.2 293.2Z" fill="#443300"/>''')
    return back


def fish_house(image):
    back = double(image)
    cut = clear(back, [(118, 424), (159.6, 424), (164, 418), (292, 418), (292, 532), (133, 532), (133, 514), (118, 513)])
    draw(back, '''
    <path d="M112 424H157V493Q151 507 134 514L113 517L112 490Z" fill="#448855"/>
    <path d="M157 397V493" stroke="#113311" stroke-width="5.4" stroke-linecap="butt"/>
    <path d="M161.8 404V488" stroke="#99ff66" stroke-width="4.4" stroke-linecap="butt"/>
    <path d="M163 488.2H170" stroke="#99ff66" stroke-width="3"/>
    <path d="M154.6 459.5Q147 463.6 136 465.4L112.4 466.6" stroke="#113311" stroke-width="4"/>
    <path d="M118 428.5L143 423.2V447L118 452.6Z" fill="#66bb88" stroke="#113311" stroke-width="4"/>
    <path d="M123.6 434L137.4 431M123.6 439.8L137.4 436.8M123.6 445.6L137.4 442.6" stroke="#113311" stroke-width="2.8"/>
    <path d="M170 490.2Q161.4 489 156.8 493Q153.4 497.4 150.6 503Q148 508.4 144.4 510.6Q138 509 133.6 512.6
        Q131.4 514.6 129.6 517M146.8 508.4Q147 511.4 149 513.2M135.6 511.4Q136.2 514.4 138.8 516.4"
        stroke="#664422" stroke-width="2.6"/>''')
    haze(back, cut, 19, 1.5)
    return back


def spooky_house(image):
    # The steps, their posts and the web on them go. The seams are those of the
    # front, carried on, and the ground follows the foot of the wall.
    back = double(image)
    cut = clear(back, [(166, 402), (188, 384), (188, 372), (214, 360), (234, 372), (246, 380), (246, 400), (262, 412),
                       (333, 412), (333, 520), (161.5, 520), (161.5, 466), (156.5, 462.5), (155, 457), (158, 450)])
    draw(back, '''
    <path d="M150 400L190 370V360H232V416L214 426L186 441L158 455L150 458Z" fill="#559955"/>
    <path d="M233 372H252V404L244 412L233 418Z" fill="#559955"/>
    <path d="M232 340V418" stroke="#225511" stroke-width="5" stroke-linecap="butt"/>
    <path d="M166.4 387L192 376.4L229 360.8M166.4 387V449M191.8 340V376M209 369.4V427" stroke="#226611" stroke-width="3.6"/>
    <path d="M166 397.6L145 406" stroke="#226611" stroke-width="2"/>
    <path d="M173.4 404L201.6 391.8V418.4L173.4 430.6Z" fill="#77bb77" stroke="#226611" stroke-width="3.8"/>
    <path d="M179 408.4L196 401M179 415L196 407.6M179 421.6L196 414.2" stroke="#226611" stroke-width="3"/>
    <path d="M147.6 460.4Q153.6 452.4 163.8 451.6Q170.6 451.6 174 456.4Q168.4 455 162.6 455.4Q154.6 456.4 147.6 460.4Z
        M165.4 452.6Q170 441.4 181 439.4Q190 438.4 195 444Q188 442.6 181.4 443.6Q172.6 445.6 165.4 452.6Z
        M184.6 440.4Q189.6 429.4 200.6 427.4Q209.6 426.6 214.4 432Q207.6 430.6 201 431.6Q192 433.6 184.6 440.4Z
        M205.4 428.4Q210.4 417.6 221.4 415.6Q230.6 414.8 235.4 420.2Q228.6 418.8 222 419.8Q212.8 421.6 205.4 428.4Z
        M225.6 417Q231.4 408.4 242 407.4Q250 407.2 254 412Q247.6 410.8 241.6 411.6Q233 413 225.6 417Z" fill="#443300"/>''')
    haze(back, cut, 19, 1.4)
    return back


def rib_eye(image):
    # The steak sign and the door go. The wall's plates carry on along their
    # seams, which fall by one pixel every two. The kitchen window stays.
    front = double(image)
    back = front.copy()
    clone(back, [(238, 271), (258.5, 261), (258.5, 300), (238, 300)], -30, 15)
    clone(back, [(256, 262), (314, 233), (314, 392), (256, 421)], -58, 29)
    clone(back, [(314, 233), (339, 220.5), (339, 379.5), (314, 392)], -115, 57.5)
    for x, end, dx in ((258, 279, -55), (279, 300, -76), (300, 321, -97), (321, 339, -118)):
        top = 421.5-(x-200)/2
        clone(back, [(x, top), (end, top-(end-x)/2), (end, 430), (x, 430)], dx, -dx/2)
    draw(back, '''
    <defs><linearGradient id="far"><stop stop-color="#114433" stop-opacity="0"/><stop offset="1" stop-color="#114433" stop-opacity=".42"/></linearGradient>
        <linearGradient id="gable" x2="0" y2="1"><stop stop-color="#224433"/><stop offset=".55" stop-color="#224433"/><stop offset="1" stop-color="#225533"/></linearGradient></defs>
    <path d="M257 263.5L339 222.5V400L257 430Z" fill="url(#far)"/>
    <path d="M259.4 263V410M312 236.6V356" stroke="#112211" stroke-width="3.4" stroke-linecap="butt"/>
    <path d="M262 282V384M314.6 256V354M309.4 258V357" stroke="#66ccaa" stroke-width="1.6" stroke-linecap="butt"/>
    <path d="M271 317.5L303 301.5V335.5L271 351.5Z" fill="#aabb33" stroke="#aacc22" stroke-width="6" stroke-linejoin="miter"/>
    <path d="M271 317.5L303 301.5V335.5L271 351.5Z" stroke="#112211" stroke-width="3" stroke-linejoin="miter"/>
    <path d="M276 320L298 309V333L276 344Z" fill="#113322" stroke="#112211" stroke-width="2.6" stroke-linejoin="miter"/>
    <path d="M279 324.4L295 316.4M279 331L295 323M279 337.6L295 329.6" stroke="#44aa88" stroke-width="2.6"/>
    <path d="M72.5 168L90 174.5L140 191.5L191 270L193.4 276V288.5H171L90 253.5V234H83V237L46.4 219V206L53 196.8Z" fill="url(#gable)"/>
    <path d="M123 187L140 191.5L191 270L193.4 276V288.5Z" fill="#113322"/>
    <path d="M79 149.4L50 184.6L43 193.4L49 198L61 185L77 165L85 155Z" fill="#222222"/>
    <path d="M81 154.6L85 155L77 165L69 175L61 185L53 195L46 203.4" stroke="#111100" stroke-width="2.8"/>
    <path d="M82 145.4L57.7 175L49.5 185L43 193" stroke="#111100" stroke-width="3.4"/>
    <path d="M89.6 174V202.4M85.4 232V200.4M61 188L167 241" stroke="#112211" stroke-width="3.2" stroke-linecap="butt"/>
    <path d="M92.2 175V201M88 231V205M61 191L165 243" stroke="#336655" stroke-width="1.7" stroke-linecap="butt"/>
    <g fill="#336655"><circle cx="99" cy="199" r="1.9"/><circle cx="118" cy="208.6" r="1.9"/><circle cx="137" cy="218" r="1.9"/>
        <circle cx="98" cy="217" r="1.9"/><circle cx="98" cy="244" r="1.9"/><circle cx="76" cy="203" r="1.9"/><circle cx="76" cy="225" r="1.9"/>
        <circle cx="126" cy="231" r="1.9"/><circle cx="150" cy="243" r="1.9"/><circle cx="55" cy="211" r="1.9"/></g>''')
    # The ground in front of the wall and the roof are the front's own again.
    keep(back, front, [(250, 412), (256, 406), (258, 404), (262, 400.3), (265, 398), (270, 395.5), (280, 395), (288, 394),
                       (291, 390), (296, 386), (304, 383), (312, 381), (316, 377.5), (320, 375), (328, 373), (339, 370.5),
                       (339, 456), (250, 456)])
    return back


def haunted_house(image):
    # Two doors go, on the balcony and under the porch. The floor in front of
    # the first runs on to the wall.
    back = double(image)
    for x, end, dx, dy in ((241, 257, 87, -15), (257, 273, 71, -7), (273, 286.5, 55, 1)):
        clone(back, [(x, 340.6-(x-241)/2), (end, 340.6-(end-241)/2), (end, 403.5-.52*(end-227)), (x, 403.5-.52*(x-227))], dx, dy)
    clone(back, [(80.5, 419.5), (84, 417.5), (84, 406.5), (100.5, 398.5), (104.4, 398.5), (104.4, 455.5), (100.4, 459.5),
                 (100.4, 466.2), (80.5, 457)], 214, -88)
    draw(back, '''
    <path d="M241 396.4L286.4 372.8L287 390.6L254 407L241 402Z" fill="#666644"/>
    <path d="M285.8 388.4L270 380.9M272 396.3L255 388.1M256.4 404.1L239.5 396" stroke="#443322" stroke-width="2" stroke-linecap="butt"/>
    <path d="M240 397L287 372.4" stroke="#443322" stroke-width="2.8" stroke-linecap="butt"/>''')
    return back


BUILDINGS = {
    "rib-eye": ("building/RibEyeShack.png", rib_eye),
    "haunted-house": ("building/HauntedHouse.png", haunted_house),
    "spooky-fish-house": ("obj_portraits/HauntedHouse3.png", spooky_house),
    "haunted-fish-house": ("building/HauntedFishHouse.png", fish_house),
    "haunted-outhouse": ("debrisdeco/HauntedOuthouse.png", outhouse),
}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("buildings", nargs="*", default=[*BUILDINGS])
    for name in parser.parse_args().buildings:
        source, rear = BUILDINGS[name]
        with Image.open(FRAMES / source) as front:
            ImageOps.mirror(rear(front.convert("RGBA"))).save(ASSETS / f"desktop/{name}-rear.png")
