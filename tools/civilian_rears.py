"""Rebuild fish house rear elevations from the supplied fronts (Pillow + rsvg-convert).

Keep the original roof, pipework and window art. Replace the entrance and
front steps in source coordinates, then turn the building around. The light
blue house has its own full drawing in assets/desktop/civilian-house-rear.svg,
which also serves for John's, Susie's and Lenny's.
Residents with a house of their own are listed separately from the civilian styles.
"""
import argparse
from base64 import b64encode
from io import BytesIO
from pathlib import Path
import re
import subprocess

from PIL import Image, ImageDraw, ImageOps

ASSETS = Path(__file__).resolve().parents[1] / "assets"
FRONTS = ASSETS / "moves-in/shared/frames/building_accents"

# The supplied fronts of one shape are one drawing in several colors. These are
# the shades of shapes 3 to 5 in one order: roof, lit edge, wall, shaded wall,
# seams on the roof, seams on the walls, outline.
LIGHT_BLUE = "#bbddee #eeffff #99ccdd #7799aa #7799cc #446688 #334455"
PURPLE = "#cc99ff #ddccff #bb77ee #9966bb #bb55cc #772288 #441155"
ORANGE = "#ffaa33 #ffdd88 #ee8822 #cc7711 #cc6611 #aa3300 #551111"
YELLOW = "#ffee55 #ffffcc #eecc11 #eebb00 #ddaa00 #997700 #664400"


def recolor(drawing, old, new):
    """Swap one list of colors for another. Pipes, windows and sand stay as they are."""
    colors = dict(zip(old.split(), new.split()))
    return re.sub("#[0-9a-f]{6}", lambda color: colors.get(color[0], color[0]), drawing)


def paint(image, cutoff, drawing, keep=None, left=0, oval=False, colors=None):
    """Keep the original above the cut and repaint the lower wall at 2x."""
    w, h = image.size
    if colors:
        drawing = recolor(drawing, *colors)
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}"
        stroke-linecap="round" stroke-linejoin="round">{drawing}</svg>'''
    overlay = subprocess.check_output(["rsvg-convert", "-z", "2"], input=svg.encode())
    back = image.resize((w*2, h*2), Image.Resampling.LANCZOS)
    back.paste((0, 0, 0, 0), (left*2, cutoff*2, w*2, h*2))
    back.alpha_composite(Image.open(BytesIO(overlay)))
    if keep:
        # A nearby porthole can project below the top of the old entrance.
        original = image.resize(back.size, Image.Resampling.LANCZOS)
        region = tuple(v*2 for v in keep)
        mask = None
        if oval:  # Follow the porthole, clear of the door arch beside it.
            mask = Image.new("L", (region[2]-region[0], region[3]-region[1]))
            ImageDraw.Draw(mask).ellipse((0, 0, mask.width-1, mask.height-1), fill=255)
        back.paste(original.crop(region), region, mask)
    return ImageOps.mirror(back)


def tower(image):
    return paint(image, 317, '''
    <path d="M30 315V389Q37 392 44 402Q54 400 62 409Q74 408 83 415Q92 408 100 407
        Q109 398 115 400Q120 390 128 391L127 315" fill="#556633" stroke="#223300" stroke-width="4"/>
    <path d="M86 315L86 411Q95 404 99 405Q110 396 114 398L126 389L125 315" fill="#889933"/>
    <path d="M63 321V374Q89 379 125 372" fill="none" stroke="#334411" stroke-width="3"/>
    <path d="M48 337L88 341V370L48 366Z" fill="#899b42" stroke="#223300" stroke-width="3"/>
    <path d="M53 344L83 347M53 352L83 355M53 360L83 363" stroke="#334411" stroke-width="4"/>
    <path d="M53 347L83 350M53 355L83 358M53 363L83 366" stroke="#c6d45e" stroke-width="1.7"/>
    <path d="M25 393Q37 382 47 403Q54 400 62 409Q74 407 83 415Q92 408 100 407
        Q109 398 115 400Q120 390 133 390" fill="none" stroke="#443300" stroke-width="3"/>''',
        (50, 312, 96, 330))


def bend(image):
    return paint(image, 392, '''
    <path d="M25 391V463Q34 468 38 480Q47 477 54 481Q68 481 85 488Q97 480 108 482
        Q121 475 127 473L127 390" fill="#ee8822" stroke="#551111" stroke-width="4"/>
    <path d="M27 390V462L39 477L52 478L51 390Z" fill="#cc7711"/>
    <path d="M51 390V478M75 438Q101 438 126 429" fill="none" stroke="#aa3300" stroke-width="4"/>
    <path d="M87 400L116 392V420L87 428Z" fill="#ffaa33" stroke="#873415" stroke-width="3"/>
    <path d="M92 405L111 400M92 412L111 407M92 419L111 414" stroke="#aa3300" stroke-width="4"/>
    <path d="M19 459Q31 461 38 480Q47 477 54 481Q68 481 85 488Q97 480 108 482
        Q121 475 133 471" fill="none" stroke="#553311" stroke-width="3"/>''',
        (25, 379, 85, 452))


def terrace(image):
    # From behind, the extension peeks out beyond the cylinder. Keep the
    # square lower window on the new wall, below the round roof overhang.
    back = paint(image, 299, '''
    <path d="M202 277L284 318V425L203 456Z" fill="#9966bb" stroke="#441155" stroke-width="4"/>
    <path d="M200 269L307 322V349L202 402Z" fill="#bb77ee" stroke="#441155" stroke-width="4"/>
    <path d="M201 272L304 322L207 371Z" fill="#cc99ff"/>
    <path d="M263 302L290 315V296H263Z" fill="#cc99ff"/>
    <path d="M213 368L305 322" stroke="#eee0ff" stroke-width="3"/>
    <path d="M251 295L225 308M221 410L282 380M262 391V433" stroke="#774488" stroke-width="3.5"/>
    <ellipse cx="249" cy="320" rx="20" ry="10" fill="#cc99ff" stroke="#9955bb" stroke-width="4"/>
    <path d="M249 319V312Q249 305 264 299Q276 295 276 275" fill="none" stroke="#004455" stroke-width="25"/>
    <path d="M249 319V312Q249 305 264 299Q276 295 276 275" fill="none" stroke="#55aabb" stroke-width="18"/>
    <path d="M244 317Q243 303 262 295Q272 291 272 277" fill="none" stroke="#88ccdd" stroke-width="5"/>
    <path d="M238 312Q247 317 259 313M265 279Q276 285 287 279" fill="none" stroke="#004455" stroke-width="3"/>
    <path d="M18 281H214V446Q210 455 196 460Q155 483 120 488
        Q58 470 18 440Z" fill="#9966bb" stroke="#441155" stroke-width="4"/>
    <path d="M109 285H212V447Q165 479 109 483Z" fill="#bb77ee"/>
    <path d="M18 399Q100 451 214 400M64 421V463M109 316V485M167 420V472"
        fill="none" stroke="#774488" stroke-width="3.8"/>
    <path d="M16 287Q115 348 220 283V292Q124 351 16 296Z" fill="#6c3e85" opacity=".55"/>
    <path d="M87 347L104 351V381L87 377Z" fill="#cc99ff" stroke="#663378" stroke-width="3"/>
    <path d="M91 355L100 357M91 363L100 365M91 371L100 373" stroke="#663378" stroke-width="3"/>
    <path d="M8 439Q20 436 28 448Q37 447 52 460Q59 458 72 470Q84 468 96 481
        Q110 481 120 491Q133 481 142 483Q152 473 168 473Q175 464 191 462
        Q203 451 214 451Q223 442 234 443Q245 432 256 436Q265 424 275 426Q285 418 294 420"
        fill="none" stroke="#553322" stroke-width="3"/>''')
    # Lay the drum rim over the far roof. The top of the original front
    # pipe interrupts the rim, so complete the short arc between the bands.
    wall = ImageOps.mirror(back)
    original = image.resize(wall.size, Image.Resampling.LANCZOS)
    rim = Image.new("L", wall.size)
    seam = [(0, 0), (235, 0), (235, 262), (225, 279), (207, 295), (185, 304),
            (164, 310), (133, 315), (104, 315), (66, 310), (38, 302), (10, 285), (0, 270)]
    ImageDraw.Draw(rim).polygon([(x*2, y*2) for x, y in seam], fill=255)
    wall.paste(original, mask=rim)
    draw = ImageDraw.Draw(wall)
    draw.polygon([(262, 595), (330, 591), (330, 620), (262, 629)], fill="#bb77ee")
    draw.line([(250, 631), (280, 629), (310, 625), (337, 619)], fill="#441155", width=7)
    frame = original.crop((44, 638, 172, 832))
    mask = Image.new("L", frame.size)
    points = [(2, 8), (17, 0), (62, 24), (62, 89), (49, 96), (2, 72)]
    ImageDraw.Draw(mask).polygon([(x*2, y*2) for x, y in points], fill=255)
    wall.paste(frame, (44, 638), mask)
    wall.paste(ImageOps.mirror(frame), (274, 642), ImageOps.mirror(mask))
    return ImageOps.mirror(wall)


def pier(image):
    return paint(image, 337, '''
    <path d="M151 312H217V375L204 383Q195 383 185 393Q175 391 166 402Q155 402 151 410Z"
        fill="#dd5511"/>
    <path d="M217 318L283 286V342L270 347Q260 348 256 354Q248 353 241 363
        Q230 361 217 375Z" fill="#dd5511"/>
    <path d="M218 306V374M283 286V341" stroke="#331100" stroke-width="5"/>
    <path d="M237 307V330L282 308M151 322L178 309V391M178 355L216 336"
        fill="none" stroke="#882200" stroke-width="4"/>
    <path d="M164 338L201 320V353L164 372Z" fill="#ff7733" stroke="#662211" stroke-width="4"/>
    <path d="M171 343L195 331M171 351L195 339M171 359L195 347" stroke="#662211" stroke-width="4"/>
    <path d="M146 410Q155 402 166 402Q175 391 185 393Q195 383 204 383L218 374Q230 361 241 363
        Q248 353 256 354Q260 348 270 347Q282 338 293 341" fill="none" stroke="#443300" stroke-width="4"/>''',
        left=151)


def frank(image, colors=None):
    # The red pier house in purple, pixel for pixel the same outline. Every
    # color is taken from his own front. The annex is in plain view there, so
    # keep it, and repaint only the stretch behind the door and the bridge.
    # Draw the panel seam at x=152 in full: it runs along the cut.
    return paint(image, 337, '''
    <path d="M151 312H217V330H236V369Q229 370 224 375Q212 376 207 384Q195 385 190 393
        Q177 394 172 403Q163 403 158 407.5Q155 411 151 411Z" fill="#cc77bb"/>
    <path d="M217.9 290V373" stroke="#440033" stroke-width="4.6"/>
    <path d="M152 322V408" stroke="#883377" stroke-width="3"/>
    <path d="M152 322L178 309M178.5 355L216 336" fill="none" stroke="#883377" stroke-width="4"/>
    <path d="M178.5 309V396" stroke="#883377" stroke-width="5"/>
    <path d="M164 338L201 320V353L164 372Z" fill="#ffaaee" stroke="#661155" stroke-width="4"/>
    <path d="M171 343L195 331M171 351L195 339M171 359L195 347" stroke="#661155" stroke-width="4"/>
    <path d="M146 411.5Q155 412 158 407.5Q163 403 172 403Q177 394 190 393Q195 385 207 384
        Q212 376 224 375Q229 370 236 369" fill="none" stroke="#443300" stroke-width="4"/>
    <path d="M168 401Q176 401 181 407Q175 405 168 405ZM186 391Q194 391 199 397Q193 395 186 395Z
        M203 382Q211 382 216 388Q210 386 203 386ZM220 373Q228 373 233 379Q227 377 220 377Z" fill="#443300"/>''',
        (233, 337, 300, 370), left=151, colors=colors)


def martha(image):
    # The same tower as Judy's in mustard. Every color is taken from her own
    # front, and the wall, panel and seabed left of the door stay as they are.
    # The ring around the tower sits lower on the right: so does the ground.
    return paint(image, 317, '''
    <path d="M84 313H127V397L118 405L104 411L91 414L84 412Z" fill="#aa9900"/>
    <path d="M83.5 330H85.6V412H83.5Z" fill="#887700"/>
    <path d="M126.5 313V397" stroke="#333300" stroke-width="4.4" stroke-linecap="butt"/>
    <path d="M125.5 313V396" stroke="#222200" stroke-width="1.2" stroke-linecap="butt"/>
    <path d="M83.5 373.8H92Q110 373.4 124.5 369" fill="none" stroke="#444400" stroke-width="2.5"/>
    <g fill="#444400"><circle cx="94" cy="367" r="1.7"/><circle cx="93" cy="380" r="1.7"/>
        <circle cx="106.5" cy="365.8" r="1.7"/><circle cx="105.5" cy="378.8" r="1.7"/>
        <circle cx="118" cy="363.6" r="1.7"/><circle cx="117" cy="376.6" r="1.7"/></g>
    <path d="M94 334L117 329.5V351.5L94 356Z" fill="#ccbb11" stroke="#333300" stroke-width="3"/>
    <path d="M99 338.7L112 336.2M99 344.2L112 341.7M99 349.7L112 347.2" stroke="#444400" stroke-width="2.8"/>
    <path d="M83.5 409.7Q88.5 410.4 91 412.2Q94.5 410.5 98 410.5Q103.5 411.5 108.3 418.4Q102.5 415 98 414.8
        Q94.5 415 92 417.4Q88.5 420 83.5 421.7V418.7Q86 417.4 86.6 416.6Q85.4 415.4 83.5 414.7Z
        M98 412Q103 407 109.5 407Q117 408.5 121.8 415.7Q114.5 410.6 109.5 410.6Q105.5 411 103 413Z
        M109.5 410Q117.5 399 126 399Q133.5 399.8 138 405.3Q131.5 403.4 126 403.4Q120.5 404 115 411Z
        M123 399Q126.5 390.5 132 390.2Q135 390.3 138 392.6Q130.5 392.6 126.5 399.5Z" fill="#443300"/>''',
        (52, 274, 103, 330), left=84, oval=True)


def box(image, left, colors, lit_seams=None):
    # The light blue house's own drawing in the colors of another front. That
    # front is trimmed closer: left is where its frame starts on the drawing.
    w, h = image.size
    svg = (ASSETS / "desktop/civilian-house-rear.svg").read_text(encoding="utf-8")
    svg = svg.replace('width="490" height="802" viewBox="0 0 245 401"',
                      f'width="{w*2}" height="{h*2}" viewBox="{left} .5 {w} {h}"')
    # The vent has two shades of its own. Give it the wall's and the outline's.
    svg = svg.replace("#99bbcc", "#99ccdd").replace("#334466", "#334455")
    svg = recolor(svg, LIGHT_BLUE, colors)
    back = Image.open(BytesIO(subprocess.check_output(["rsvg-convert"], input=svg.encode())))
    if lit_seams:
        # Some fronts have lighter seams on the lit wall than on the shaded one.
        # Join two paintings along the plain edge between the walls.
        shade, seams, outline = colors.rsplit(maxsplit=2)
        lit = box(image, left, f"{shade} {lit_seams} {outline}")
        edge = 221-2*left
        back.paste(lit.crop((edge, 0, *lit.size)), (edge, 0))
    return back


def john(image):
    return box(image, 0, PURPLE)


def susie(image):
    return box(image, 1, ORANGE, "#aa4400")


def lenny(image):
    return box(image, 1, YELLOW, "#cc9900")


def tyler(image):
    # Harry's house in light blue, so the wall behind the door is his as well,
    # from harry() in rear_repairs.py: the ring at the bend repeats 62 px lower
    # and passes behind the porthole.
    w, h = image.size
    art = BytesIO()
    image.resize((w*2, h*2), Image.Resampling.LANCZOS).save(art, "PNG")
    return paint(image, 0, f'''<clipPath id="kept"><path d="M0 0H231V386H85V433.5H80.2L78.7 436L75.1 440L74 441.2H85
        V481H100.5V483H104V496H0Z"/></clipPath>
    <g fill="none">
    <path d="M84 385H128.5V465.2Q126 466.6 124.6 468.9V468.4Q116.5 469.2 113 477.4V476.8Q105 477.3 100.5 483.7L97 482H84V442H73V433H84Z"
        fill="#99ccdd"/>
    <path d="M128.5 420.5Q120.5 429.4 107 434Q92 438.6 72 438.4" stroke="#446688" stroke-width="4.5"/>
    <path d="M129.3 385V463" stroke="#334455" stroke-width="5.5" stroke-linecap="butt"/>
    <path d="M100.5 483.7Q105 477.3 113.5 476.8M113 477.4Q116.5 469.2 125 468.4M124.5 469Q128 461.8 135 461.2"
        stroke="#665522" stroke-width="3"/>
    <path d="M102 481.2Q106 476.2 112.5 475.7M114 474.6Q117.4 468.2 124 467.3M126 465.6Q129 460.8 134.5 460.2"
        stroke="#664422" stroke-width="1.2"/>
    </g>
    <path d="M134 459.8Q140 459.4 145.5 460.6Q140 461.8 134 462.7ZM112 477.2L115 478.6Q111 480.7 109.3 485Q107.8 481 112 477.2Z
        M123.8 468.8L126.8 470.2Q122.6 472.2 120.6 476.6Q119.3 472.6 123.8 468.8ZM103.8 483.1L107 484.3Q105 485 103.8 486.7Z" fill="#665522"/>
    <image width="{w}" height="{h}" clip-path="url(#kept)" href="data:image/png;base64,{b64encode(art.getvalue()).decode()}"/>''')


def sophie(image):
    # Frank's house in gray, line for line.
    return frank(image, ("#ffaaee #cc77bb #883377 #661155 #440033", "#ccddbb #999988 #445533 #333322 #112200"))


def bob(image):
    # Tommy's house in light blue, with the browner sand of this front. It is
    # trimmed closer, so lay it where it belongs on Tommy's and cut the finished
    # back to its own frame.
    front = Image.new("RGBA", (311, 530))
    front.paste(image, (1, 2))
    return tommy(front, (YELLOW + " #665522", LIGHT_BLUE + " #664e23")).crop((2, 4, 620, 1060))


def tommy(image, colors=None):
    # The purple terrace in yellow, on his own outline. The roofs and the wall
    # on their left stay as they are; his second window and the roof pipe are
    # the front's own, turned around. The rest is drawn in its colors, and
    # every join runs inside a dark line or across a plain stretch of wall.
    w, h = image.size
    art = BytesIO()
    image.resize((w*2, h*2), Image.Resampling.LANCZOS).save(art, "PNG")
    rim = "C178.6 312.9 136 318.8 90 314.2"
    window = "M28.7 327.3L39.7 322L82.3 344V407.5L73 412.2L28.7 390Z"
    pipe = """M134.4 320V312Q134.4 301.8 144 301.8H153.5Q163 301.8 163 312L163.3 325L162.9 343
        Q163.4 344.8 168 347.1L177.7 352.2Q186.6 357.2 187.5 366L188 378Q188 388.1 180.3 388.1
        Q172.5 388.1 171.5 378L171.3 370Q171.2 367.3 168 365.5L150.1 354L140.5 347.3Q136.3 344 135.8 336Z"""
    return paint(image, 0, colors=colors, drawing=f'''<defs>
        <image id="front" width="{w}" height="{h}" href="data:image/png;base64,{b64encode(art.getvalue()).decode()}"/>
        <clipPath id="kept"><path d="M0 0H240V262L232 286L216 298L209.6 294.9{rim}V398L100.5 401V500H0Z"/></clipPath>
        <clipPath id="window"><path d="{window}"/></clipPath>
        <clipPath id="pipe"><path d="{pipe}"/></clipPath>
        <path id="sand" d="M0 -1C2 -5 7 -8 14 -9.6Q21 -11.2 29 -11V-9.8Q21 -9.4 14 -7Q6 -3.6 2.5 .8Q1 1.8 0 1Z"/>
    </defs>
    <g fill="none">
    <path d="M204 380L286.2 339V414.6L281.3 415.4Q271.3 416.9 268 422L261.9 423.5Q253 425.3 250 431.4L241.3 433.9
        Q228.7 436 224.5 443L218.1 444.3Q208.6 446 205.5 451.8H204Z" fill="#eecc11"/>
    <path d="M204 380L286.2 339V353L204 394Z" fill="#eebb00"/>
    <path d="M204 432L284 395.4M268 352V402" stroke="#997700" stroke-width="3.4"/>
    <path d="M286.2 336V412" stroke="#664400" stroke-width="4.3"/>
    <path d="M190 360.6L307.2 302V329L190 387.6Z" fill="#eecc11"/>
    <path d="M190 243.4L307.2 302L190 360.6Z" fill="#ffee55"/>
    <path d="M241 337V361" stroke="#997700" stroke-width="3.4"/>
    <path d="M190 361.6L305 304.1" stroke="#ffffcc" stroke-width="3.4"/>
    <path d="M214 292L230 300M269 311L278 315.5M271 303L290 294.1" stroke="#ddaa00" stroke-width="3.4"/>
    <path d="M190 243.4L307.2 302V329L190 387.6" stroke="#664400" stroke-width="3.7"/>
    <ellipse cx="250.3" cy="304.7" rx="22.3" ry="11" fill="#ffee55" stroke="#ddaa00" stroke-width="3.8"/>
    <g transform="matrix(-1 0 0 1 431.5 -80)"><use href="#front" clip-path="url(#pipe)"/>
        <path d="{pipe}" stroke="#004455" stroke-width="4.4"/></g>
    <path d="M88 310H104V487L97 484L88 481Z" fill="#eebb00"/>
    <path d="M102.5 290H209.6V450.7L205.5 451.8L197.7 453.9Q186.7 455.7 183 461.8L177.2 462.8Q168.8 464.3 166 469.4
        L157.1 470.8Q145 473 141 480.3L135 481.3Q124.5 483.2 121 489.6L115 491L109 490L102.5 486.5Z" fill="#eecc11"/>
    <path d="M102.5 308L209.6 290V304Q180 318 150 322Q128 324.2 102.5 324Z" fill="#eebb00"/>
    <path d="M88 376.5L93.5 379.2Q115 389.5 136 380.5L209 346.5M99 441.6Q116 449 136 440L209 406M103.2 384V443M183 306V340M146 436V476M178 421V461"
        stroke="#997700" stroke-width="3.4"/>
    <path d="M209.6 293V446" stroke="#664400" stroke-width="4.3"/>
    <path d="M112.5 347L129.5 339.5V366L112.5 373.5Z" fill="#ffee55" stroke="#664400" stroke-width="3"/>
    <path d="M116.5 353L125.5 349M116.5 360L125.5 356M116.5 367L125.5 363" stroke="#664400" stroke-width="2.8"/>
    <g transform="matrix(-1 0 0 1 223.5 2)"><use href="#front" clip-path="url(#window)"/>
        <path d="{window}" stroke="#004499" stroke-width="2.6"/></g>
    <use href="#front" clip-path="url(#kept)"/>
    <path d="M131.4 295H168.6V310.5Q150 314 131.4 315.6Z" fill="#eecc11"/>
    <path d="M209.6 294.9{rim}" stroke="#664400" stroke-width="3.8"/>
    </g>
    <g fill="#665522"><path d="M99.5 483.5L105 486.8L111 489.8L116 489.6H124Q131 489.8 135.3 493L134 494.3Q129.5 492 124 491.8H116Q109.5 492.7
        104.8 497.4Q101.8 498.2 102.4 496.4L107 492L104 490.2L99.5 487.1Z"/>
    <use href="#sand" transform="translate(121 489.6)"/>
    <use href="#sand" transform="translate(141 480.3) scale(1.15)"/>
    <use href="#sand" transform="translate(166 469.4) scale(.8)"/>
    <use href="#sand" transform="translate(183 461.8) scale(1.05 .95)"/>
    <use href="#sand" transform="translate(205.5 451.8) scale(.9)"/>
    <use href="#sand" transform="translate(224.5 443) scale(1.2 1.1)"/>
    <use href="#sand" transform="translate(250 431.4) scale(.85 .95)"/>
    <use href="#sand" transform="translate(268 422) scale(.95 .8)"/></g>''')


STYLES = {
    "tower": ("1_Green", tower),
    "bend": ("4_Orange", bend),
    "terrace": ("5_Purple", terrace),
    "pier": ("2_Red", pier),
}
RESIDENTS = {
    "john": ("3_Purple", john),
    "susie": ("3_Orange", susie),
    "tyler": ("4_LightBlue", tyler),
    "sophie": ("2_Gray", sophie),
    "lenny": ("3_Yellow", lenny),
    "bob": ("5_LightBlue", bob),
    "frank": ("2_Purple", frank),
    "martha": ("1_Mustard", martha),
    "tommy": ("5_Yellow", tommy),
}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("houses", nargs="*", default=[*STYLES, *RESIDENTS])
    for house in parser.parse_args().houses:
        source, rear = STYLES.get(house) or RESIDENTS[house]
        name = f"civilian-{house}" if house in STYLES else f"{house}-house"
        with Image.open(FRONTS / f"FishHouse{source}.png") as front:
            rear(front.convert("RGBA")).save(ASSETS / f"desktop/{name}-rear.png")
