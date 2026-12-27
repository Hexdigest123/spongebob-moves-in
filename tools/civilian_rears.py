"""Rebuild fish house rear elevations from the supplied fronts (Pillow + rsvg-convert).

Keep the original roof, pipework and window art. Replace the entrance and
front steps in source coordinates, then turn the building around. The light
blue house has its own full drawing in assets/desktop/civilian-house-rear.svg,
which also serves for John's, Susie's and Lenny's.
Residents with a house of their own are listed separately from the civilian styles.
Kevin's stand is an open yard and gets a taller picture than its front.
The Salty Spitoon is round: its outline stays, only its lid, sign and chimney turn.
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


def bill(image):
    # Frank's building in green, the outline to within a pixel. On his front
    # the seams beside the door lie on one line, so draw it through behind the
    # door. The wall below has the vent and a riveted seam like the one higher
    # up. Every color is taken from his own front.
    return paint(image, 337, '''
    <path d="M151 312H217V330H236V369Q225 370 220 377.5Q208 378 203 386.5Q190 387 185 396
        Q174 396.5 170 403.5Q162 403.5 158 407.5Q155 411 151 411Z" fill="#99aa22"/>
    <path d="M214.5 311V378M221.5 329V376" stroke="#99bb33"/>
    <path d="M178.5 309V332" stroke="#556600" stroke-width="5"/>
    <path d="M152.3 344.3L216 316.5" stroke="#556600" stroke-width="3.7"/>
    <path d="M152.3 344.3V409" stroke="#556600" stroke-width="2"/>
    <path d="M203 323V386" stroke="#445500" stroke-width="2.6"/>
    <path d="M217.9 290V376" stroke="#112200" stroke-width="4.6"/>
    <g fill="#334400"><circle cx="197" cy="334" r="1.7"/><circle cx="197" cy="344.5" r="1.7"/>
        <circle cx="197" cy="355" r="1.7"/><circle cx="197" cy="365.5" r="1.7"/><circle cx="197" cy="376" r="1.7"/></g>
    <path d="M160 360L189 346.5V374L160 388Z" fill="#ccee55" stroke="#334400" stroke-width="3.6"/>
    <path d="M166 364.2L183 356.2M166 371.2L183 363.2M166 378.2L183 370.2" stroke="#334400" stroke-width="3.2"/>
    <path d="M146 411.5Q155 412 158 407.5Q162 403.5 170 403.5Q174 396.5 185 396Q190 387 203 386.5
        Q208 378 220 377.5Q225 370 236 369" fill="none" stroke="#443300" stroke-width="4"/>
    <path d="M166 401.5Q174 401.5 179 407.5Q173 405.5 166 405.5ZM181 394Q189 394 194 400Q188 398 181 398Z
        M199 384.5Q207 384.5 212 390.5Q206 388.5 199 388.5ZM216 375.5Q224 375.5 229 381.5Q223 379.5 216 379.5Z" fill="#443300"/>''',
        (233, 337, 300, 370), left=151)


def kevin(image):
    # An open yard, so turning it around moves everything to the other side.
    # The row of tall posts turns onto itself. Posts, rails, ropes, crate, net
    # rings and jellyfish are the front's own; only what it hides is drawn, in
    # its colors. Nothing is written on this side: facing 3 is its mirror image.
    # The tall posts now stand at the back and need 84 more pixels at the top.
    w, h = image.size
    art = BytesIO()
    image.resize((w*2, h*2), Image.Resampling.LANCZOS).save(art, "PNG")
    cuts = {
        "start": "M.2 179.4C.2 174.6 4 172.4 8 174.4L112.5 226.6V239.3L73 219.6V217.4L58.5 210.2V212.3L8 187C4 185.2 .2 183.6 .2 179.4Z",
        "length": "M17 178.9L107 223.9V236.6L73 219.6V217.4L58.5 210.2V212.3L17 191.5Z",
        "end": "M197 268.9L264 302.4Q271.4 306.2 271.2 310.9Q270.6 316.6 265 315.2L197 281.7Z",
        "leg": "M59.9 206L71.5 212V250.5Q71.5 254.5 65.7 254.5T59.9 250.5Z",
        "far-leg": "M73.1 142L84.7 136V181Q84.7 185 78.9 185T73.1 181Z",
        "stump": "M476.4 205H487.5V242Q487.5 248 481.9 248T476.4 242Z",
        "post-2": "M353.4 131.5Q353.4 125 358.9 125T364.5 131.5V304Q364.5 309.5 358.9 309.5T353.4 304Z",
        "post-3": "M476.4 70Q476.4 63.5 481.9 63.5T487.5 70V242Q487.5 248 481.9 248T476.4 242Z",
        "post-4": "M565.9 60Q565.9 53.4 571.5 53.4T577 60V198Q577 204 571.5 204T565.9 198V117H567.6V100H565.9Z",
        "joint": "M565.9 172H577V196H565.9Z",
        "string": "M262.3 239.5H274.6V241L352.8 198H366.9V209.2H355.3V216H353.4V257H330L318 268H300L291 281H285L274 251.2H262.3Z",
        "ties": """M352.6 137.6L364 137L377 143.4V148.4L366 146.6H352.6ZM352.6 225.5H362L373.5 209.5L377.2 209V214.6L366 231V236H352.6Z
            M488.2 78.6V89H480L468.5 100.3L464 97.7L475 84V78.6ZM464 162.5L475.8 167.5L489.4 166V172L488.5 178.2H475.8V174.5L464.5 168.5Z""",
        "crate": "M214.3 155L275 125V164.6L214.3 194.4Z",
        "net-1": "M175.5 55.5a13.8 20.6 0 1 1 27.6 0a13.8 20.6 0 1 1 -27.6 0ZM184.6 72H194.2V131H184.6ZM181.7 133.5a7.8 5 0 1 1 15.6 0a7.8 5 0 1 1 -15.6 0Z",
        "net-2": "M221.3 43.8a13.2 20.8 0 1 1 26.4 0a13.2 20.8 0 1 1 -26.4 0ZM229.3 60H238.8V110H229.3ZM226.2 111.8a7.8 5 0 1 1 15.6 0a7.8 5 0 1 1 -15.6 0Z",
        "net-3": "M202.2 94.5a13 20.8 0 1 1 26 0a13 20.8 0 1 1 -26 0ZM211.2 110H219.8V145H211.2ZM207.7 146.8a7.8 5 0 1 1 15.6 0a7.8 5 0 1 1 -15.6 0Z",
        "net-4": "M247.3 72.3a13 20.8 0 1 1 26 0a13 20.8 0 1 1 -26 0ZM255.3 88H263.8V122H255.3ZM251.7 124.3a7.8 5 0 1 1 15.6 0a7.8 5 0 1 1 -15.6 0Z",
        "jelly": "M286 58H292.1V50C292.1 36.9 303.7 26.3 318 26.3S343.9 36.9 343.9 50V58H347V114H286Z",
    }
    cutouts = "".join(f'''<clipPath id="{name}-cut"><path d="{path}"/></clipPath>
        <g id="{name}"><use href="#front" clip-path="url(#{name}-cut)"/></g>''' for name, path in cuts.items())
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h+84}"
        stroke-linecap="round" stroke-linejoin="round"><defs>
        <image id="front" width="{w}" height="{h}" href="data:image/png;base64,{b64encode(art.getvalue()).decode()}"/>{cutouts}
        <clipPath id="corner"><path d="M300 -84H571V354H300Z"/></clipPath>
        <clipPath id="near"><path d="M0 0H307.5V400H0Z"/></clipPath>
        <path id="mend" d="M58.5 210.7L73 218" stroke="#333311" stroke-width="1.9" stroke-linecap="butt"/>
        <g id="piece"><use href="#length"/><use href="#mend"/></g>
        <g id="rail"><use href="#start"/><use href="#mend"/><use href="#piece" transform="translate(90 45)"/></g>
        <g id="long"><use href="#rail"/><use href="#piece" transform="translate(180 90)"/><use href="#piece" transform="translate(270 135)"/></g>
        <g id="tall"><use href="#post-4"/><use href="#joint" transform="translate(0 -25)"/><use href="#joint" transform="translate(0 -74)"/></g>
        <g id="print"><path d="M-8 .6A8 8 0 0 1 8 0L7.3 12.4L-2.8 16.2L-6 8Z" fill="#cceeff"/>
            <circle r="5.6" fill="#d9c8dd"/><path d="M-3 5L-2 12M1 5L1.5 11M4 4L5 9.5" stroke="#d9c8dd" stroke-width="2"/></g>
        <g id="pennants"><use href="#string"/><use href="#print" transform="translate(287 250.5)"/>
            <use href="#print" transform="translate(314 236)"/><use href="#print" transform="translate(341.5 222.5)"/></g>
        <g id="bag" fill="none"><path d="M7 -14C14 -8 18.8 8 18.8 25C18.8 34 15.4 39 10 39C4.5 39 .5 33.5 -2.5 27C-4 23 -5 20 -4 17C2 17 7 10 8.4 0C8.8 -5 8.4 -10 7 -14Z"
                fill="#221100" stroke="#332211" stroke-width="2"/>
            <path d="M10 -6C14.6 2 16.6 12 16.6 25C16.6 32.6 14.2 36.8 10 36.8C5.6 36.8 2 32 -.6 26" stroke="#eeddaa" stroke-width="2.2"/>
            <path d="M8.6 5Q12 7 15.4 6M3 15.4Q10 18 16.6 15M-1.6 24.6Q8 29 16.8 25M4.6 13C5 22 7 30 10 36M10 3C10.6 14 12 26 12.6 35"
                stroke="#eeddaa" stroke-width="1.5"/></g>
        <g id="tube"><path d="M449.4 133.9L441.4 129.4L413.4 141.4Q410 144.5 411.9 148.5L413.5 156.5Q416 161.5 426.4 157.4L449.4 139.4Z"
                fill="#bbaa99" stroke="#7788cc" stroke-width="5"/>
            <path d="M449.4 133.9L426.4 151.9Q419 155.6 414 151V156.5Q417 161.5 426.4 157.4L449.4 139.4Z" fill="#bbaa99"/>
            <path d="M449.4 133.9L441.4 129.4L413.4 141.4Q409.5 145.5 413.5 150.5Q419 155.6 426.4 151.9Z" fill="#eeeeee"/>
            <path d="M441.4 129.4L449.4 133.9V139.4" fill="none" stroke="#ffffff" stroke-width="1.6"/>
            <ellipse cx="413.6" cy="153.8" rx="5.6" ry="5.2" fill="#223333"/><ellipse cx="412.8" cy="153.4" rx="3" ry="2.8" fill="#111111"/></g>
    </defs><g transform="translate(0 84)">
    <use href="#leg" transform="translate(316 -146.5)"/><use href="#leg" transform="translate(383 -113)"/><use href="#leg" transform="translate(446 -81)"/>
    <g clip-path="url(#corner)"><use href="#long" transform="translate(303.5 -152.5)"/></g>
    <g transform="translate(-263 -132.5)">
        <path d="M371.5 142.4L463 91.4Q470 89 470.6 93.5V166.4L377.5 214.6Q370.4 217.4 370 213V145Z" fill="#221166" stroke="#110055" stroke-width="1.8"/>
        <path d="M373 144L463 93.8Q468.6 91.6 469 95.5L373.6 148.6Z" fill="#4422bb"/>
        <path d="M374.5 153.5L465 104V161.6L376 207.5Z" fill="none" stroke="#331188" stroke-width="1.5"/>
        <path d="M373 149L399 141.5L375 153ZM374 156L379.5 170L372.6 160ZM468 98L450 110.5L466.4 103ZM467 107L461.5 124L465 107Z
            M374 207L375.6 193L371.8 203ZM377 211.4L390 201L377 206ZM467 161L455 153L466 164.6ZM464 168.6L445 173.5L462 165.6Z" fill="#4422bb"/>
        <use href="#tall" transform="translate(-302.5 150)"/><use href="#post-2"/><use href="#post-3"/><use href="#tall"/>
        <use href="#pennants"/><use href="#pennants" transform="translate(213 -106.5)"/><use href="#ties"/>
    </g>
    <path d="M379.6 134V172.4L403 184H406V148Z" fill="#bb6633" stroke="#883311" stroke-width="2"/>
    <path d="M388 139V177M397 143V181" stroke="#883311" stroke-width="1.6"/>
    <path d="M379.6 188V223L425.4 246.5L457.4 230.5V190L425.4 206Z" fill="#ff7744" stroke="#883311" stroke-width="2.4"/>
    <path d="M379.6 188V223L425.4 246V206Z" fill="#bb6633"/>
    <path d="M390 200V227M402 206V233.6M414 212V239.6" stroke="#883311" stroke-width="1.8"/>
    <path d="M426.6 212V244.6M438.5 206V239M455.4 198V230" stroke="#ff9966" stroke-width="2.4"/>
    <path d="M447.5 202V234.4" stroke="#bb5533" stroke-width="3"/>
    <path d="M417.4 111L459.4 132V197L425.4 214L377.4 190V185L405.4 171V150L377.4 136V131Z" fill="#221166" stroke="#112222" stroke-width="4"/>
    <path d="M417.4 111L459.4 132V192L425.4 209L377.4 185L405.4 171V145L377.4 131Z" fill="#4422bb"/>
    <path d="M378.6 131.6L404.6 144.6M378.6 185L425.4 208.4L458.4 191.9" fill="none" stroke="#7755ff" stroke-width="2"/>
    <use href="#tube" transform="translate(-23.5 -19)"/><use href="#tube"/><use href="#tube" transform="translate(2.5 32)"/>
    <g transform="translate(134.5 90)">
        <path d="M175 138L215 157V192.8L175 173.6Z" fill="#2288cc"/>
        <path d="M175 151.5L213 170.5M187 146V157" fill="none" stroke="#004499" stroke-width="2"/>
        <path d="M175 139V173.8L213.4 193" fill="none" stroke="#003366" stroke-width="2.6"/>
        <path d="M213.9 158V192" stroke="#004488" stroke-width="1.8"/>
        <path d="M179.5 147h2v2h-2ZM179.5 157h2v2h-2ZM179.5 170.5h2v2h-2ZM209.5 163.5h2v2h-2ZM209.5 171.8h2v2h-2ZM209.5 187h2v2h-2Z" fill="#004499"/>
        <use href="#crate"/>
        <path d="M173 134.5L234 104.3L276.4 124.4V130L213.5 160.4L173 140Z" fill="#221166" stroke="#112222" stroke-width="3.4"/>
        <path d="M173 134.5L234 104.3L276.4 124.4L213.5 155.4Z" fill="#4422bb"/>
        <path d="M174 134.8L213.5 154.7L275.4 124.6" fill="none" stroke="#7755ff" stroke-width="2"/>
        <use href="#net-3" transform="matrix(-1 0 0 1 449.5 -35)"/><use href="#bag" transform="translate(234.5 59.5)"/>
        <use href="#net-1" transform="matrix(-1 0 0 1 448.5 -9.5)"/><use href="#bag" transform="translate(259.2 46)"/>
        <use href="#net-4" transform="matrix(-1 0 0 1 449 9)"/><use href="#bag" transform="translate(188.7 81.3)"/>
        <use href="#net-2" transform="matrix(-1 0 0 1 449.5 35)"/><use href="#bag" transform="translate(215 78.8)"/>
    </g>
    <use href="#jelly" transform="translate(-153 105.5)"/><use href="#jelly" transform="translate(-59 123.5)"/><use href="#jelly" transform="translate(-114 150.5)"/>
    <use href="#leg" transform="translate(14.5 4.5)"/><use href="#leg" transform="translate(81.5 38)"/><use href="#leg" transform="translate(145 69.5)"/>
    <use href="#stump" transform="translate(87.5 -45)"/><use href="#far-leg" transform="translate(419.5 53.5)"/><use href="#far-leg" transform="translate(352.5 87)"/>
    <use href="#far-leg" transform="translate(285.5 120.5)"/><use href="#far-leg" transform="translate(231.5 147.5)"/><use href="#stump" transform="translate(-210.5 106)"/>
    <g transform="matrix(-1 0 0 1 576 -20.5)" clip-path="url(#near)"><use href="#long"/></g>
    <g transform="translate(2.5 -1)"><use href="#rail"/><use href="#end"/></g>
    </g></svg>'''
    return Image.open(BytesIO(subprocess.check_output(["rsvg-convert", "-z", "2"], input=svg.encode())))


def spitoon(image):
    # The drum and its lid are round, so turning them around leaves the outline
    # as it is. Only what stands on them moves: every point keeps its place
    # across the picture and swaps its depth. The chimney comes to the front,
    # 92 px lower, so its elbow meets the wall just below the rim. The posts
    # stand on this side of the board. The board itself is turned over
    # (x = 252-x) because the finished picture gets mirrored.
    w, h = image.size
    art = BytesIO()
    image.resize((w*2, h*2), Image.Resampling.LANCZOS).save(art, "PNG")
    face = """M54.5 71L55.5 62Q59 52.5 68 49L171.5 11.6Q181 12 184 20Q184 27 179 30.5C174 34.5 164 37 158 43.5
        C154.5 47.5 151.5 51 150 55Q152 62 160 64L172 64.8L184 69L189.5 68.5C194.5 76 196.6 84 196.6 93
        C195.6 108 190 121 184 132C176 144 162 158.5 148 169C132 179 112 187.6 100 191.6C88 195.4 74 196 62 192.8
        C52 188.5 47 181.5 44 173Q38.6 158 39.4 146Q42.5 118 65 102Q85 90 87 77L85.4 67.6Q78 66.6 66 70Z"""
    post = """<path d="M0 0V-146" stroke="#442222" stroke-width="18.4"/>
        <path d="M0 0V-146" stroke="#cc8800" stroke-width="9.6"/>
        <path d="M-2.4 1V-147" stroke="#886600" stroke-width="4.8"/>
        <path d="M0 -20Q3 -18.6 4.8 -20.4M0 -39Q3 -37.6 4.8 -39.4M0 -58Q3 -56.6 4.8 -58.4" stroke="#886600" stroke-width="1.6"/>"""
    strap = """<path d="M-13 6L13 -6" stroke="#334400" stroke-width="11"/><path d="M-13 6L13 -6" stroke="#99aa00" stroke-width="7"/>
        <circle cx="-12.4" cy="5.8" r="1.9" fill="#224400"/><circle cx="12.4" cy="-5.8" r="1.9" fill="#224400"/>"""
    return paint(image, 0, f'''<defs>
        <image id="front" width="{w}" height="{h}" href="data:image/png;base64,{b64encode(art.getvalue()).decode()}"/>
        <clipPath id="kept"><path d="M0 192H34L41 189L49.5 187.6L56 200H164V170H200V190L235 207.3L244.5 214.6L249.5 220.2L254.4 226.1L259.3 233L263.2 240.4
            L265.7 247.3L266.9 255L266.4 261L265.2 268L280 275V441H231V380L227 367L216 357.5L200 359H169L166 343H105L88.5 394
            L100 410H121.5V490H0Z"/></clipPath>
        <clipPath id="foot"><path d="M0 376H20.5V404L40 424L66 434.6L82 440.6L98 441.4L121 443V457H112V470H121V490H0Z"/></clipPath>
        <clipPath id="board"><path d="M20 -5H205V118L184 134.6L178 143.6L172 150.6L166 156.6L160 161.5L154 166.4L148 170.6
            L136 177.5L124 183.4L112 188.6L100 192.8L88 195.6L76 196.6L64 194.8L58 192.6L52 189.5L46 183.6L42 180L20 160Z"/></clipPath>
        <clipPath id="cap"><path d="M240 150H316V192L310 208.8L306 214.6L302 216.8L298 218.6H282L274 217.6L266 214.6L258 210.6
            L250 204.6L246 198.6L240 190Z"/></clipPath>
        <g id="post">{post}</g><g id="strap" stroke-linecap="butt">{strap}</g>
    </defs>
    <g fill="none">
    <path d="M88 340H234V430L200 455L150 470H88Z" fill="#117777"/>
    <path d="M219.6 364L232 358V380H219.6Z" fill="#66cccc"/>
    <use href="#front" clip-path="url(#foot)" transform="matrix(-1 0 0 1 240.2 0)"/>
    <path d="M227 410H232V423H227Z" fill="#66cccc"/>
    <use href="#front" clip-path="url(#kept)"/>
    <path d="M86 384.2C106 387.4 130 387.4 150 385.8C180 383 205 374.5 222 365.7C226 364 229 362.8 233 361.3
        M164 327L146.6 385M223 320L208 371.5M176 384V432.6"
        stroke="#004444" stroke-width="2.9"/>
    <g fill="#004444"><circle cx="163.3" cy="362" r="3.1"/><circle cx="164.5" cy="395" r="3.1"/>
        <circle cx="164.5" cy="413.5" r="3.1"/><circle cx="164.5" cy="432" r="3.1"/></g>
    <path d="M108 400.5L146 401V430L108 429.5Z" fill="#114477" stroke="#001144" stroke-width="4"/>
    <path d="M114 408L140 408.4M114 415.2L140 415.6M114 422.4L140 422.8" stroke="#001144" stroke-width="3.4"/>
    <path d="M114 410.6L140 411M114 417.8L140 418.2M114 425L140 425.4" stroke="#3377aa" stroke-width="1.2"/>
    <path d="M110.6 403.4L143.4 403.8" stroke="#88bbee" stroke-width="1.5"/>
    <path d="M39.6 213L36.5 205C38.5 201 41 197 45.5 192.5C58 180 88 170.5 126 173.3C139 174.3 151 176 163 178.5
        C176 181.2 188 185 198.5 189.5C214 196.2 230 205.7 242.5 215C251 221.5 258.5 231 262 241C264.5 249 264.5 262 259 273
        C250 281 232 290.6 215 294C196 297.6 170 297.6 135 291C100 280 70 262 50 243.6C43 232 40 222 39.6 213Z" fill="#776688"/>
    <path d="M160 252L146 259L64 257L50 243.6C43 232 40 222 39.6 213L43 207L92 206L112 217L150 239Z" fill="#554466"/>
    <path d="M62 187.5L250 279.5M42 222L186 295M160 235.5L227 204M95 248.9L140.5 225.9M132 267.6L104 281" stroke="#110011" stroke-width="2.7"/>
    <g fill="#110011"><circle cx="192" cy="236.6" r="3"/><circle cx="213" cy="247" r="3"/><circle cx="234" cy="257.2" r="3"/>
        <circle cx="183" cy="213" r="3"/><circle cx="205" cy="202.6" r="3"/><circle cx="172" cy="256" r="3"/>
        <circle cx="194" cy="266.8" r="3"/><circle cx="216" cy="277.6" r="3"/><circle cx="76" cy="250" r="3"/>
        <circle cx="98" cy="261.4" r="3"/><circle cx="144" cy="284" r="3"/></g>
    <path d="M39.6 213C40 222 43.5 232.5 50 243.6" stroke="#9988aa" stroke-width="2"/>
    <path d="M50 243.6C60 255 75 266 91 275C105 281.6 120 286.6 135 291C155 295.8 175 297.6 195 296.7C215 294.6 231 290.6 245 283.3
        C251 280 256 276.5 259 273" stroke="#bb99cc" stroke-width="3.4"/>
    <path d="M35.5 207.5C37.5 202.5 41 197 45.5 192.5C58 180 88 170.5 126 173.3C139 174.3 151 176 163 178.5
        C176 181.2 188 185 198.5 189.5C214 196.2 230 205.7 242.5 215C251 221.5 258.5 231 262 241C264.5 248 265 256 264 262"
        stroke="#110011" stroke-width="5"/>
    <g transform="matrix(-1 0 0 1 252 2)">
        <use href="#front" clip-path="url(#board)"/>
        <path d="{face}" fill="#ccdd00"/>
        <path d="M54.8 70.5Q54.6 53.5 68 49.2L171.5 12M87 69.5C89.5 87 77 96 65 102C46 113 36 137 40 158Q41 166 44.6 172.5" stroke="#ffff77" stroke-width="3"/>
        <path d="M182.5 14.5C186 19 185 26 180 29.8C174 34.5 164 37 158 43.5C155 47 153.4 50 152.8 53M181 60
            C192 69 196.6 81 196.6 93C195.6 108 190 121 184 132C176 144 162 158.5 148 169C132 179 112 187.6 100 191.6
            C88 195.4 74 196 62 192.8C52 188.5 46 181.5 42 176" stroke="#334400" stroke-width="3.6"/>
        <path d="M66 105V189M121.8 33V174M169.8 67V139" stroke="#eeff44" stroke-width="1.6"/>
        <path d="M68 104V190M124 32V175M172 67V138" stroke="#335500" stroke-width="2.7"/>
        <path d="M49 150L187 86M60 180L168 130" stroke="#334400" stroke-width="14" stroke-linecap="butt"/>
        <path d="M51 149.1L185 86.9M62 179.1L166 130.9" stroke="#aabb00" stroke-width="9.6" stroke-linecap="butt"/>
        <path d="M51 145.4L185 83.2M62 175.4L166 127.2" stroke="#eeff44" stroke-width="1.8" stroke-linecap="butt"/>
        <use href="#post" transform="translate(100 243)"/><use href="#post" transform="translate(148 219)"/>
        <use href="#strap" transform="translate(100 126.4)"/><use href="#strap" transform="translate(148 104.1)"/>
        <use href="#strap" transform="translate(100 161.5)"/><use href="#strap" transform="translate(148 139.2)"/>
    </g>
    <ellipse cx="229" cy="336" rx="8" ry="24" transform="rotate(8 229 336)" fill="#3388bb" stroke="#004455" stroke-width="4"/>
    <path d="M253.6 292L247 322Q246 325.5 241 324.6L230 321.6L227 353.6L253 360.6Q275 365.4 280.6 346L293 296Z" fill="#44aadd"/>
    <path d="M280 292L270.4 338Q267.4 349 257 347.6L228.6 340V353.6L253 360.6Q275 365.4 280.6 346L293 296Z" fill="#66ccee"/>
    <path d="M275.6 293L267 332" stroke="#66ccee" stroke-width="4.6"/><path d="M257.4 294L251 324" stroke="#66ccee" stroke-width="3"/>
    <path d="M280.2 293L270.6 338.4Q267.6 349.4 257 348L228.4 340.4" stroke="#004455" stroke-width="3.6"/>
    <path d="M253.6 292L247 322Q246 325.5 241 324.6L230 321.6M227 353.6L253 360.6Q275 365.4 280.6 346L293 296" stroke="#004455" stroke-width="4"/>
    <g fill="#004455"><circle cx="268.4" cy="325.6" r="2.6"/><circle cx="262" cy="339" r="2.6"/><circle cx="245" cy="335.4" r="2.6"/></g>
    <use href="#front" clip-path="url(#cap)" transform="translate(0 92)"/>
    </g>''')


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
    "bill": ("2_Green", bill),
}
# Not fish houses: the front's own file, and the name of the back.
BUILDINGS = {
    "kevin-stand": ("characters/kevin/frames/building/JellySpottersStand.png", kevin),
    "salty-spitoon": ("characters/reg/frames/building/SaltySpitoon.png", spitoon),
}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("houses", nargs="*", default=[*STYLES, *RESIDENTS, *BUILDINGS])
    for house in parser.parse_args().houses:
        if house in BUILDINGS:
            source, rear = BUILDINGS[house]
            name, path = house, ASSETS / "moves-in" / source
        else:
            source, rear = STYLES.get(house) or RESIDENTS[house]
            name = f"civilian-{house}" if house in STYLES else f"{house}-house"
            path = FRONTS / f"FishHouse{source}.png"
        with Image.open(path) as front:
            rear(front.convert("RGBA")).save(ASSETS / f"desktop/{name}-rear.png")
