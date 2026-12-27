"""Draw the backs for the Halloween cast from the supplied fronts (Pillow + rsvg-convert).

As on the other backs, whatever isn't an entrance or a sign stays the front's
own art. The rest is cut out and the wall behind it drawn, in the front's pixel
coordinates and colors. On a square lot the building is then turned around. On
the 3x2 lots the long side has to keep its edge, so those two aren't mirrored.

The windows that light up at night are listed in rear_panes in
src/render/lighting.c. Whoever moves a window here has to move its entry there.
"""
import argparse

from PIL import Image, ImageOps

from rear_repairs import ASSETS, draw, fan, louvre, repaint, rivets, seabed, stamp, stencil, strut, tufts

FRONTS = ASSETS / "moves-in"


def jenkins(front):
    # Awning, deck, chairs and doorway go. The planks of the long wall run on to
    # the post of the terrace and get one more of the small portholes.
    line, trim = "#220000", "#cc6644"
    # Streaks along the wall: x, and the drop below the edge of the terrace.
    streaks = """<path d="M50 -6H166V84H50Z" fill="#ccbb99"/><path d="M50 -6H166V52L146 57L158 60L128 64L112 58L90 66L74 60L50 66Z" fill="#ccaa77"/>
        <path d="M50 -6H166V34L153 41L161 50L143 54L136 47L120 50L128 42L104 47L88 43L96 52L72 50L80 44L50 50Z" fill="#cc9955"/>
        <path d="M60 15L104 11L86 18ZM104 27L139 21L126 30ZM62 33L92 29L78 37ZM106 8L139 5L124 11ZM66 24L88 21L78 26ZM108 38L139 33L128 41Z" fill="#ccaa77"/>
        <path d="M82 73L118 68L104 76ZM62 60L84 57L74 63ZM104 60L139 55L122 63ZM70 70L92 66L82 72Z" fill="#ccbb88"/><path d="M60 42L78 39L70 45ZM112 50L132 46L122 53Z" fill="#cc9966"/>"""
    wall = draw(front.size, f'''<clipPath id="wall"><path d="M54 293.8L164 349V430L161.5 433L147 424.2L141.5 424.6L126 414.2L120.5 414.4L107 405L101.5 405L86 394.8L80 395.2L66.5 386L54 384Z"/></clipPath>
    <g clip-path="url(#wall)" stroke-linecap="butt"><g transform="matrix(1 .503 0 1 0 268.6)">{streaks}</g>
        <path d="M54 372.6L144 416.6" stroke="#ddccaa" stroke-width="1.4"/><path d="M54 374.6L144 418.6L166 429.4V445H54Z" fill="{trim}"/><path d="M54 374.2L144.4 418.4" stroke="{line}" stroke-width="2.2"/>
        <path d="M139 330V416.6" stroke="{line}" stroke-width="1.9"/><path d="M140.5 330V417" stroke="#664422" stroke-width="1.2"/></g>''')
    post = f'''<g stroke-linecap="butt"><path d="M46.4 318L48 360H53L51.3 318Z" fill="#bb4422"/><path d="M51.3 318L53 360H59L58.4 318Z" fill="{trim}"/>
        <path d="M46.4 318L48.1 360M51.4 318L53 360M58.5 318L59 360" stroke="{line}" stroke-width="1.9"/><path d="M72 303.2L163 349.6" stroke="{line}" stroke-width="2.4"/></g>'''
    sand = tufts([(179.5, 442, 167, 431.6, 153.6, 435.4), (161.5, 433.4, 147, 424.2, 133, 428.6), (141.5, 424.6, 126, 414.2, 112, 418.4), (120.5, 414.4, 107, 405, 93.5, 409),
                  (101.5, 405, 86, 394.8, 72, 399), (80, 395.2, 66.5, 386, 55, 390), (61, 387.6, 51, 383.8, 41, 387.4)], "#443300", 3.3)
    back = repaint(front, """<path d="M74.6 304.2L161.8 348V356.4L156 359.8L151.6 365L140.8 376.6V388L143.6 390V419.6L160 427.7L165.6 430.2L166 436L152 446.5L84 477L-1 435V428L47 405.5L60 399V358.8L44 353.6L38 349
        V341L45 338.4L60 322.6Z"/>""", post + sand, behind=wall)
    stamp(back, front, '<ellipse rx="11.8" ry="14.2" transform="matrix(1 .35 0 1 232.8 407)"/>', -134, -67)
    return back


def angler(front):
    # The projector points the other way: its lens goes, and so do both doors.
    # A fan cools the lamp, and a smaller square window lights the balcony.
    line, dark, wall, light, seam = "#220000", "#551100", "#dd4433", "#ff8866", "#992211"
    foot, sand = seabed([(351, 551.4), (376, 540.4), (399, 529.5), (420.5, 515)], "#443300", 3.6, tip=False)
    back = repaint(front, '''<path d="M277.5 269L332 240.5L345 262L420 262V365.3H372L364 363.4L354 357L347 348L334.5 339L333 336.6L276 363.5Z"/>
        <path d="M359 440L372 408L384 401H396L413.8 412V492L413 512.5L418 515.5L425 516.5L441 528V562H352V521L359 519Z"/>
        <path d="M168.5 271L182.5 274.5L187.5 289L198 293.4L208.4 289.8V352L168.5 334Z"/><path d="M4 520H20V534H4Z"/>''', f'''
    <path d="M276 268.6L334 239.6V336.6L272.5 365.4L276 350Z" fill="{wall}"/>
    <path d="M273 363L333 335" stroke="{light}" stroke-width="3" stroke-linecap="butt"/>
    <path d="M277.4 271L331 243.8V322" stroke="{light}" stroke-width="2.2"/>
    <path d="M277 312.6L332 286.6M305 256V336" stroke="{seam}" stroke-width="1.7" stroke-linecap="butt"/>
    {rivets("#661100", 1.5, "284 274  284 304  284 317  284 341  326 254  326 284  326 298  326 321")}
    <path d="M276 350L334 322.6M272 365.8L334 337.2" stroke="{line}" stroke-width="3.2"/>
    <path d="M334.2 238V337" stroke="{line}" stroke-width="3.4"/>
    {fan(304.6, 299.4, 23, -.47, dark, "#cc6644", "#ffbb99", "#440a00")}
    <clipPath id="end"><path d="M358 440L371 407L383 400H397L415 412V494L358 522Z"/></clipPath><g clip-path="url(#end)" stroke-linecap="butt">
        <path d="M350 400H416V525H350Z" fill="{wall}"/><path d="M350 398H416V392L350 428.6Z" fill="{light}"/>
        <path d="M341 438.6L416 398.6" stroke="{light}" stroke-width="2.2"/>
        <path d="M358 451.5L399 432M399 461.5L416 453.6M358 497.5L399 478M399 404V500" stroke="{seam}" stroke-width="1.8"/></g>
    <path d="M350 531V551.4{foot}L418 511L415.6 499Z" fill="#cc4444"/>
    <path d="M351 527.7L416 495.5" stroke="#ff8877" stroke-width="3" stroke-linecap="butt"/>
    <path d="M351 523.7L415 492.1M351 531L417 499.4" stroke="{line}" stroke-width="2.8" stroke-linecap="butt"/>
    {rivets("#661100", 1.5, "363 442.6  363 489  393.6 428.4  393.6 473.6  404.4 451.6  404.4 465.6  409.6 432  409.6 486")}
    {louvre(365, 459.4, 29, 31, -.475, 4, dark, "#cc6644", "#ffbb99", "#440a00")}{sand}
    <path d="M167.6 270L183 273.6L187 288.6L198 293.4L209.4 289V353L167.6 334.6Z" fill="#993322"/>
    <path d="M190 292V343" stroke="#771111" stroke-width="1.7" stroke-linecap="butt"/>
    <path d="M168.8 272V334.4L209.4 353M183.4 274L187.6 288.6L197.6 293L208 289.4" stroke="{line}" stroke-width="2.2"/>{rivets("#661100", 1.4, "174 282  174 326  204 298  204 340")}''')
    # A copy of the front's square window, at 72 %.
    window = stencil(front, '<path d="M232.6 388.6L275 409.6V460L232.6 438.6Z"/>').crop((232, 388, 276, 461))
    back.alpha_composite(window.resize((32, 53), Image.Resampling.LANCZOS), (173, 284))
    return back


def slasher(front):
    # The cellar hatch goes, and every plank runs down to the sand. Their grain
    # is that of the one whole plank in front, each piece at another height.
    wall = draw(front.size, '''<path d="M40 280H156V390H40Z" fill="#553322"/><g stroke-linecap="butt"><path d="M47.2 280V390M101.8 280V390M127 280V390" stroke="#332211" stroke-width="3.6"/>
        <path d="M150.4 280V390" stroke="#664433" stroke-width="3.2"/><path d="M153 280V390" stroke="#442211" stroke-width="2"/></g>''')
    for y, height, dx, dy in ((207, 60, -52, 83), (235, 70, -25, 54), (205, 72, 0, 101)):
        stamp(wall, front, f'<path d="M103.6 {y}H126.6V{y + height}H103.6Z"/>', dx, dy)
    stamp(wall, front, '<path d="M104 231H120.6V298H104Z"/>', 252, 86, mirror=True)
    foot = """<path d="M43 285H157V382L154 381.4L138 371.4L132 370.4L115 360L108 358.6L93 349L88 348.4L72 338.6L66 337.4L52 328.6L43 325Z"/>"""
    sand = tufts([(166, 383.6, 157, 381.4, 144, 385.4), (154, 381.6, 138, 370.4, 123, 374.6), (132, 370.4, 115, 359, 99, 363.4), (108, 358.6, 93, 348, 79, 352.2),
                  (88, 348.4, 72, 337.6, 57, 342), (66, 337.4, 52, 327.6, 38, 331.4)], "#443300", 4.6)
    return repaint(front, """<path d="M58.4 299L61 294.4L66 295.2L98.6 287.8L102.6 290V307.4L127 317.6L133.4 320L134 327L139.6 331.4L146.8 333.8L153.4 335.6V380H158L160 385L158 392L137 400L100 402L76 390L44 372L14 357V350L24 349L39.6 325.4L43.4 320.6Z"/>""",
        sand, behind=stencil(wall, foot))


def tent(front):
    # Canopy, poles and opening go. The cloth hangs from corner to corner in two
    # swags; the second is the first one mirrored within the wall, without the
    # crystal ball and the stars. The board shows a plain back on two battens.
    cloth, fold, gold, violet, edge, sand = "#aa00bb", "#990099", "#eeaa00", "#553399", "#221144", "#443300"
    swag = front.copy()
    swag.alpha_composite(draw(front.size, f'''<path d="M146 228H225V274L222 270L219 269.6L215 264L213 257L208 254.6L204 251L199.6 257L194 251L187 258L180 255L170 266.4L162 262L153 268L166 332L181 325.6L182 331L178.4 345.6L146 361Z" fill="{cloth}"/>
    <path d="M176 228H203L198 252L195 262L187 260L180 257L170 266L166 262Z" fill="{fold}"/><path d="M180 270.6H188L193 270.6A11.8 18 0 1 1 182.6 281ZM195.6 259H208.4V275H193.4ZM167 295H182V309H167ZM204 296H219V309H204Z" fill="{cloth}"/>
    <path d="M176 279.5Q184 285 192 285.4Q200 283 204 276L207 284.6Q201 292 193 292.6Q184 291.6 176 285ZM160 294H168.6L171.4 300L176.4 309H160ZM203 310Q211 303 215.6 291L217.4 291Q213 303 206.4 309ZM207 270C209 262 213 250 217 230H219.6
        C216.4 250 213.4 262 211.4 270ZM217.4 274Q218.4 255 220.6 230H221.8Q220.6 255 220.4 274Z" fill="{fold}"/>'''))
    swag = stencil(swag, '<path d="M150 228H222.6V332L214 334.6L210 339.4L200 341L196 348L178 349L150 357Z"/>')
    wall = draw(front.size, f'<path d="M200 226H330V292L200 334Z" fill="{cloth}"/><path d="M208 331L274 298L300 280L330 292L208 342Z" fill="{gold}"/>')
    wall.alpha_composite(swag)
    wall.alpha_composite(swag.transform(front.size, Image.Transform.AFFINE, (-1, 0, 444, 1.01, 1, -224.2), Image.Resampling.BICUBIC))
    # The far corner is the left one seen in the light.
    wall.alpha_composite(draw(front.size, f'''<path d="M282.6 196L284.6 226Q288 247 292 262L298 275.6L283.6 277.6L297.6 284.4L300 300H330V196Z" fill="{gold}"/>
    <path d="M291 289.4L297.4 285.4L299.6 279.6Q304.4 279 305.4 283.4Q304 288.6 298 288.8Z" fill="#cc8800"/><path d="M285 196L287.4 226Q293 250 301 267L309 284L312 290H330V196Z" fill="#553300"/>'''))
    wall = stencil(wall, """<path d="M200 228L283 187.6L285.4 198L288.4 200.6Q291 226 296 245Q302 262 314 282.6L319.6 288.6L312 290L306 292L303.6 295.6L296 293L290 296L285 302L279 303L272 306L270 314L259.6 314.8L252.6 318.6L248.6 324.6
        L240 324.4L233 328.4L229.6 333.6L220 333.4L212 340L200 334Z"/>""")
    lobes = "Q207 252 209.6 236.4Q212 243.6 216.4 243.2Q223.4 241.6 225.6 227.5Q228 234 232.4 233.6Q239.4 232 241.5 218.6Q244 225 248.3 224.7Q255.4 223 257.3 210Q259.8 216.8 264 216.4Q271 214.6 273 201.4"
    star = "M-3.8 -5L-.4 -2.2L3.2 -5L2.6 -.8L6.6 1L2.4 2.2L1 6.6L-1.4 2.6L-5.8 2.8L-2.6 -.6Z"
    stars = "".join(f'<path d="{star}" fill="{gold}" transform="translate({x} {y}) rotate({turn})"/>' for x, y, turn in ((243, 259, 0), (262.6, 275, 24), (270, 236, -14)))
    grass = tufts([(212, 339.8, 220.4, 333.4, 231, 339.4), (229.6, 333.4, 240, 323.6, 250.6, 329.6), (248.6, 324.6, 259.6, 314.2, 270.4, 319.2)], sand, 3.6)
    back = repaint(front, """<path d="M198.4 228.6L273 191.6V200.6L274.6 205L279 209.6L282.4 207L283.6 226.4L292 225.4L327 241V373H250L234 346L222.6 334.6V270.6L218.6 269.4L215 264L213 257.4L209 255L206.6 246.6L205 250.4L199.6 255.2L198.4 254.6Z"/>""",
        f'''{stars}<path d="M197.6 228V253.2L199.8 253.4{lobes}L274 189.4Z" fill="{violet}"/><path d="M197.4 253L199.8 253.4{lobes}" stroke="{edge}" stroke-width="2.3" stroke-linecap="butt"/>
        <path d="M196 228.4L275 189.2" stroke="#8877cc" stroke-width="2.5" stroke-linecap="butt"/>{grass}<path d="M304 295.8Q307 290.6 312 289.8L319.6 288.6" stroke="{sand}" stroke-width="2.6"/>''',
        '<path d="M271.4 317V299.4L290 290.4L306.6 290.6V296L300 308H290Z"/>', behind=wall)
    planks = "".join(f'<path d="M112 {y}L199 {y - 39}" stroke="#443388" stroke-width="1.9"/><path d="M112 {y + 1.9}L199 {y - 37.1}" stroke="#7755bb" stroke-width="1.3"/>' for y in (82.2, 105, 127.8, 150.6))
    battens = "".join(strut(x, top, foot, 12, -.449, "#440044", "#880099", "#660066", "#cc33cc", 3.4, 2.2) + rivets("#440044", 1.8, f"{x + 6} {top + 8}  {x + 6} {foot - 13}")
                      for x, top, foot in ((130, 60, 160), (171, 41.6, 141.6)))
    back.alpha_composite(draw(front.size, f'<path d="M110.6 60L201.4 19.4V135.4L110.6 175Z" fill="#880099"/><path d="M112 59.4L199 20.4V136.4L112 174.4Z" fill="#6644aa"/><g stroke-linecap="butt">{planks}</g>{battens}'))
    return back


def clock_tower(front):
    # Bricks, plinth and fence close where the door was. The gap in the fence is
    # just one spike wide.
    stone, light, bar, rim = "#665555", "#aa8877", "#333333", "#777777"
    def course(y, slope):
        return f'''<path d="M190 {y - 10*slope:.1f}L243 {y - 63*slope:.1f}" stroke="#443322" stroke-width="3.4"/>
        <path d="M190 {y + 3.9 - 10*slope:.1f}L243 {y + 3.9 - 63*slope:.1f}" stroke="{light}" stroke-width="2.9"/>'''
    foot = "L275 698.6L265 698.8L257 702L252 710.4L243 708.8L235 712L229.6 720.6L221 719L213 722.4L207.4 730L200 726"
    wall = draw(front.size, f'''<g stroke-linecap="butt"><path d="M196 556H243V660L196 682Z" fill="{stone}"/>{course(595, .39)}{course(630, .41)}{course(661, .42)}
    <path d="M221.4 582.6V612" stroke="{light}" stroke-width="3"/><path d="M224.7 579V609.6" stroke="#443322" stroke-width="3.6"/>
    <path d="M200 667L276 632.8V651L200 687.8Z" fill="#666666"/><path d="M200 667L276 632.8" stroke="#443333" stroke-width="3"/>
    <path d="M200 687.8L280 650.6V686L276.8 692{foot}Z" fill="#444444"/></g>''')
    back = repaint(front, """<path d="M219.4 559.6L225 566L232 579L238.6 597L241.8 611V645.6L246 646.4L262.8 652.4L274.6 650.6V686.6H279L276.4 692L275 700.6H248L241 690.6L223.4 699V724.6L211.6 730.6V683.6L203.6 671V664.6L206 662L206.4 621L213 617.8L206.4 604.6L211 584L216 566Z"/>""",
        f'''<path d="M206 685L276 652.4" stroke="{rim}" stroke-width="3.4" stroke-linecap="butt"/>{tufts([(207.4, 731, 221, 718.6, 232.6, 723.4), (229.6, 720.6, 243, 708.4, 255, 713.4), (252, 710.4, 265, 698.4, 277, 702.6)], "#443300", 4.8)}''', behind=wall)
    stamp(back, front, '<path d="M195.8 586.4L212.6 617.6L202.8 621.4V678L200.6 681.8H192L190.4 678.6V625.4L183.2 629.8V627L188 610Z"/>', 36, -17)
    back.alpha_composite(draw(front.size, "".join(f'''<path d="M{x + 6} {y - 2.6:.1f}L{x + 30.6} {y - 13.4:.1f}" stroke="{rim}" stroke-width="11.8" stroke-linecap="butt"/>
    <path d="M{x} {y}L{x + 37} {y - 16.2:.1f}" stroke="{bar}" stroke-width="7.2" stroke-linecap="butt"/>''' for x, y in ((196.6, 640), (233, 624)))))
    return back


BUILDINGS = {
    "jenkins-house": ("characters/hillbilly-fish/frames/building/HillbillyHouse.png", jenkins, False),
    "angler-house": ("characters/angler-fish/frames/building/AnglerFishHouse.png", angler, False),
    "slasher-house": ("characters/slasher-mcgee/frames/building/SlasherMcGeeHouse.png", slasher, False),
    "fortune-tent": ("shared/frames/building/FortuneTellerTent.png", tent, False),
    "clock-tower": ("shared/frames/debrisdeco/ClockTower.png", clock_tower, False),
}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("buildings", nargs="*", default=[*BUILDINGS])
    for name in parser.parse_args().buildings:
        source, rear, turned = BUILDINGS[name]
        with Image.open(FRONTS / source) as front:
            back = rear(front.convert("RGBA"))
            (ImageOps.mirror(back) if turned else back).save(ASSETS / f"desktop/{name}-rear.png")
