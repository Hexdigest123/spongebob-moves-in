"""Rebuild Music Grove's RGBA atlas with Python, Pillow and rsvg-convert.

Rows follow the first-meeting bit order (HEX-439 through HEX-452).
Columns: resting, blink, short vowel, long vowel. All feet sit at y=212.
"""
import io
from pathlib import Path
import subprocess

from PIL import Image


ROOT = Path(__file__).resolve().parents[1]
W, H = 144, 216
INK = "#381d29"
CREAM = "#fff6cc"
GOLD = "#ffca31"
RED = "#fa4550"
MINT = "#62e7ba"
GREEN = "#65c436"
PINK = "#ff7497"


def path(d, fill, stroke=INK, width=4):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{width}"/>'


def oval(x, y, rx, ry, fill, stroke=INK, width=4):
    return (f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="{width}"/>')


def both(art):
    return art + f'<g transform="translate(144) scale(-1 1)">{art}</g>'


def wood(body, light, mid, dark):
    grain = "".join(path(d, "none", dark, 2.6) for d in (
        "M31 5Q17 33 32 61T29 126Q24 147 36 178", "M38 5Q51 26 41 36T33 65",
        "M109 11Q92 42 110 69T113 126Q98 161 111 195", "M78 4Q64 20 80 46L78 62",
        "M58 0Q41 52 62 68T54 138Q44 157 60 181", "M91 20Q74 37 92 66Q102 75 84 89",
        "M17 91Q45 125 15 170", "M80 132Q92 149 76 171"))
    return (f'<defs><clipPath id="log"><path d="{body}"/></clipPath></defs>'
            + path(body, mid) + '<g clip-path="url(#log)">'
            + path("M0 0H43Q6 110 48 200H0Z", light, "none")
            + path("M91 0H144V202H79Q131 150 91 0Z", dark, "none")
            + f'<g opacity=".6">{grain}</g></g>' + path(body, "none", INK, 5))


def eyes(pose, x=45, y=82, r=19, sleepy=False):
    if pose == 1:
        return both(path(f"M{x-r} {y}q{r} 12 {2*r} 0", "none", INK, 6))
    eye = oval(x, y, r, r, CREAM)
    eye += oval(x+3, y+2, r*.4, r*.53, INK, "none")
    eye += oval(x+5, y-2, 2.3, 3, "white", "none")
    if sleepy:
        eye += path(f"M{x-r} {y+1}a{r} {r} 0 0 1 {2*r} 0z", "#65ae35")
    return both(eye)


def lips(pose, color, teeth, *, angular=False, width=1, y=131):
    opening = (5, 5, 14, 24)[pose]
    h = opening
    wide = f"M-44 -9Q0 3 44-9Q39 {h+12} 0 {h+12}T-44 -9Z"
    if angular:
        wide = f"M-45-14L0-4L45-14L38 {h}L0 {h+14}L-38 {h}Z"
    cavity = f"M-33-4Q0 5 33-4Q30 {h+5} 0 {h+5}T-33-4Z"
    mouth = path(wide, color) + path(cavity, INK, INK, 2)
    if pose >= 2:
        mouth += oval(2, h, 15, 5, "#ee626b", "none")
    for left, size, drop in teeth:
        mouth += path(f"M{left} 0l1 {drop}h{size}l1-{drop}z", CREAM, INK, 2.25)
    return f'<g transform="translate(72 {y}) scale({width} 1)">{mouth}</g>'


def skirt(pose, straw=False):
    colors = ("#f19827", "#ffe34a", "#ffeeb2") if straw else ("#298b47", "#7bc22c", "#e0f558")
    swing = (0, 0, -5, 6)[pose]
    s = both(oval(50, 204, 19, 7, "#934228"))
    s += path(f"M32 169Q72 159 112 169L{129+swing} 195Q72 210 {15+swing} 195Z", colors[0])
    for j in range(9):
        x = 33+9*j
        s += path(f"M{x} 171l{(j-4)*3+swing} {23+j%3*3}l{-5-(j-4)*3-swing} -24",
                  colors[1+j%2], "none")
    s += path("M28 166Q68 176 116 166L113 177Q69 186 31 177Z", colors[0])
    return s


def horns(gold=True):
    return both(path("M40 43Q12 41 11 8Q0 46 27 64L45 59Z", GOLD if gold else CREAM)
                + path("M12 32Q17 45 30 47", "none", "#ffffb4", 4))


def gap(pose):
    body = "M18 45Q72 20 126 45L119 126L127 151L107 176H37L17 151L25 126Z"
    s = wood(body, "#e78947", "#ae5032", "#75332d") + horns()
    s += path("M26 56L66 44L72 52L80 44L117 56L97 68H43Z", "#e97432")
    s += eyes(pose, 43, 82, 20)
    s += path("M66 70L81 69L87 113L64 122L57 112Z", GOLD)
    s += path("M69 75L68 108L61 110Z", "#fff780", "none")
    s += lips(pose, RED, [(-28, 12, 9), (-11, 8, 6), (9, 14, 10)], angular=True)
    return s + skirt(pose)


def lead(pose):
    s = wood("M13 21Q73 3 131 21L109 172L72 188L34 172Z", "#a9b980", "#849777", "#506961")
    s += path("M13 19L72 30L131 19L129 47L72 53L16 47Z", "#29943c")
    for x in range(25, 126, 19):
        s += oval(x, 35-abs(72-x)//8, 6, 6, "#d7ef52", INK, 2.5)
    s += both(path("M13 55L62 47L67 93L52 114L43 105L34 112L29 98L20 101Z", CREAM))
    s += eyes(pose, 41, 77, 20)
    s += path("M24 113L72 125L120 113L118 125L72 141L26 125Z", GOLD)
    s += lips(pose, "#ff6253", [(-24, 10, 7), (12, 10, 7)], angular=True, y=139)
    s += path("M64 50L82 50L91 115L81 136L55 120Z", "#4ca838")
    s += path("M68 57H74L71 120L60 117Z", "#b8e63e", "none")
    return s + skirt(pose, True)


def collar():
    return both(path("M9 154Q28 151 71 170L91 166L65 193L51 181L37 189L31 176L18 178Z",
                     "#46ac45") + path("M17 159L36 168L47 182L47 170L65 181", "none", "#abeb4c", 5))


def sleepy(pose):
    s = wood("M24 28Q63 7 120 27L128 77L117 153L105 177H38L22 149L16 71Z",
             "#e0a653", "#b86435", "#874135")
    s += both(path("M10 69L25 61L28 114L10 106L5 94Z", GOLD))
    for y in (28, 42):
        s += path(f"M24 {y}Q70 {y+9} 120 {y}v10Q72 {y+16} 23 {y+8}Z", "#ffae49")
    s += eyes(pose, 45, 80, 20, True)
    s += path("M53 53H93L89 68H80L87 113L72 124L54 114L64 68H53Z", GREEN)
    s += path("M60 59H75L68 105", "none", "#beef41", 5)
    s += lips(pose, "#f63442", [(-27, 21, 7), (0, 25, 7)], width=1.1, y=127)
    return s + skirt(pose, True) + collar()


def specs(pose):
    s = wood("M18 18L41 8L72 14L110 6L127 16L121 176L29 174Z",
             "#a77459", "#724237", "#482632")
    s += path("M28 27L72 36L113 23", "none", "#db9850", 8)
    s += both(path("M10 41L67 47L73 63L64 106L12 97Z", MINT))
    s += eyes(pose, 40, 73, 18)
    s += lips(pose, PINK, [(-15, 11, 6), (0, 12, 6)], width=.81, y=136)
    s += both(path("M23 104Q12 152 45 169L42 146Z", CREAM))
    s += path("M61 49H83L92 119L74 136L55 120Z", GOLD)
    s += path("M65 55H70L66 118L59 116Z", "#fffccc", "none")
    for y in range(67, 117, 18):
        s += oval(75, y, 4, 4, "#83423a", "none")
    return s + skirt(pose, True)


def goggles(pose):
    s = wood("M16 50Q17 18 68 19Q126 15 129 51L117 140L124 171L21 173L25 146Z",
             "#e0a16b", "#af613c", "#763e31")
    s += both(path("M10 60Q32 24 72 56L75 91Q45 125 15 103Q1 92 10 60Z", "#41bc50"))
    s += eyes(pose, 41, 79, 21)
    s += path("M58 84L84 84L92 115L55 115Z", "#b46533")
    s += path("M61 86H80V109H62Z", "#e79a50", "none")
    s += lips(pose, PINK, [(x, 12, 10) for x in (-30, -15, 0, 15)], y=125, width=1.12)
    s += skirt(pose, True)
    s += path("M33 150Q72 179 110 150L120 170Q74 195 24 169Z", "#673024")
    for j in range(7):
        x = 35+j*12
        s += path(f"M{x} {171-abs(j-3)*3}l{j-3} -8", "none", "#ffa450", 5)
    return s


def chevrons():
    return "".join(path(f"M21 {y}l51 17l51-17v13L72 {y+32}L21 {y+13}Z", color)
                   for y, color in [(11, "#ce4435"), (26, GOLD), (41, "#e65c38")])


def stacked(pose):
    s = wood("M21 13Q72 5 123 13L115 172L71 186L33 173Z",
             "#ffd77d", "#e7a764", "#a96447")
    s += eyes(pose, 47, 86, 18, True) + chevrons()
    s += path("M66 70L82 68L86 113L64 130Z", "#cf703f")
    s += lips(pose, "#8c3d37", [], angular=True, y=138)
    return s + skirt(pose)


def coral(pose):
    s = wood("M21 11L58 21L72 45L85 21L121 9L111 54L129 93L113 165L36 179L12 87L31 48Z",
             "#e8a34f", "#b96732", "#77302b")
    s += both(path("M26 17L55 52L35 53Z", MINT) + path("M38 17L63 43", "none", GOLD, 6))
    s += path("M9 49Q45 50 72 66Q85 51 135 49L127 101L99 115L72 103L47 115L18 98Z", "#fe5a44")
    s += eyes(pose, 41, 82, 17)
    s += both(path("M70 73L70 116L52 125L64 80Z", "#ff8c65"))
    s += lips(pose, "#21d5ca", [(-11, 20, 12)], y=128)
    s += both(path("M18 105Q7 157 45 166Q24 130 33 109Z", CREAM))
    return s + skirt(pose)


def sunset(pose):
    s = wood("M18 45Q14 5 72 6Q126 4 126 43L118 157L96 177H41L23 150Z",
             "#e6af6b", "#bb6534", "#80412d")
    s += both(path("M19 97L56 108L65 148L27 129Z", "#ffebad"))
    s += path("M28 34Q66 17 115 34", "none", "#ffe29a", 5)
    s += '<g transform="translate(0 26) scale(1 .72)">' + chevrons() + "</g>"
    s += eyes(pose, 46, 89, 17)
    s += path("M70 77L91 117L70 128L57 117Z", "#f2832d")
    s += lips(pose, "#d84b36", [(x, 13, 9) for x in (-30, -15, 0, 15)], angular=True, y=136)
    return s + skirt(pose, True)


def skull(pose):
    s = wood("M19 54L50 40L75 46L90 32L125 53L114 178L42 173Z",
             "#7dbea5", "#288b86", "#12596c")
    s += horns(False)
    s += path("M13 67Q23 38 53 53L72 61L94 51Q129 45 131 75L118 109L98 112L93 131H52L44 108L21 106Z",
              "#e9e9cf")
    s += both(path("M19 62L34 44L45 51L34 59L25 84Z", "#06c5bc"))
    s += eyes(pose, 43, 82, 19)
    s += path("M70 84L86 112L72 107L59 112Z", "#362533")
    s += lips(pose, GREEN, [(-26, 13, 12), (-9, 14, 11), (11, 13, 13)], angular=True, y=131)
    return s + skirt(pose)


def blue(pose):
    s = wood("M19 11L43 26L56 10L78 21L100 6L122 16L113 170L29 175Z",
             "#e8a464", "#9d5940", "#723735")
    s += both(path("M9 49L28 56L31 115L12 122Z", GOLD)
              + path("M24 37L67 49L59 117L30 105Z", "#41bcff")
              + path("M28 49L52 54", "none", CREAM, 4))
    s += eyes(pose, 45, 80, 14)
    s += path("M65 47L79 47L87 113L64 122Z", "#2f7fdd")
    s += lips(pose, PINK, [(-15, 11, 6), (0, 12, 6)], y=126)
    return s + skirt(pose)


def seafoam(pose):
    s = wood("M13 18L47 42L66 8L80 35L114 11L110 42L133 24L118 162L82 177L30 165Z",
             "#b6f2c8", "#72c8ae", "#448c8c")
    s += path("M17 53Q70 65 127 49L125 63Q70 78 19 67Z", "#ffed74")
    s += both(oval(44, 85, 25, 26, "#858f9e"))
    s += eyes(pose, 44, 84, 18)
    s += path("M71 88L85 116L58 115Z", "#819b92")
    s += lips(pose, "#9fa3a8", [(-22, 16, 8), (1, 21, 7)], y=126, width=1.16)
    return s + skirt(pose) + collar()


def brim(pose):
    s = wood("M24 50H120L112 164L75 185L31 164Z", "#e79842", "#bd5e31", "#823626")
    s += path("M28 42L44 11Q72 1 101 12L114 42Z", GOLD)
    s += path("M38 26L107 27L113 42H30Z", "#e03457")
    s += oval(72, 46, 67, 13, "#ffde67")
    s += both(path("M9 65L70 70L58 102L35 101Z", "#25213d")
              + path("M21 71L33 89M34 73L39 81", "none", "#81e7e4", 5))
    s += path("M62 64L81 62L90 124L68 131L57 121Z", GOLD)
    s += lips(pose, PINK, [(0, 15, 11)], y=133, width=1.1)
    s += skirt(pose, True)
    cy = (150, 152, 142, 135)[pose]
    return s + both(path(f"M29 144Q8 154 12 {cy+15}L26 {cy-1}", "#b56839")
                    + oval(24, cy, 15, 12, "#ffae58")
                    + path(f"M24 {cy-8}v6m6-4v7", "none", "#a34529", 2))


def orange(pose):
    s = wood("M18 45L51 25L122 42L127 128L113 170H32L14 113Z",
             "#e6a14e", "#c66132", "#953831")
    s += both(path("M10 60L19 17L45 40L67 14L74 57L65 76L42 61Z", "#fe8317")
              + path("M17 86L55 103L42 133L16 116Z", "#f73b21")
              + path("M29 40L45 52L61 37", "none", "#ffe367", 6))
    s += '<g transform="translate(0 28) scale(1 .63)">' + eyes(pose, 43, 82, 19) + "</g>"
    s += path("M65 48L78 45L96 115L70 131L60 118Z", "#fdac3a")
    s += path("M71 56L73 115L86 112Z", "#f86723", "none")
    s += lips(pose, "#1ac3ae", [(-22, 14, 8), (0, 15, 9)], y=133, width=1.12)
    return s + skirt(pose, True)


def cap(pose):
    s = wood("M18 45Q72 18 123 48L130 133L110 177H29L13 129Z",
             "#e8ac62", "#bd7445", "#8e4731")
    s += path("M9 58L21 23L52 9L86 7L120 22L135 57Q83 41 9 58Z", "#9294a6")
    s += path("M52 11L43 50M86 10L97 49M18 37L126 34", "none", "#45415a")
    s += path("M62 15H78M55 39H82", "none", "#d0e3de", 6)
    s += both(oval(41, 83, 27, 33, "#269cea"))
    s += eyes(pose, 41, 83, 18)
    s += path("M74 68L90 119H52Z", "#b8ea36")
    s += lips(pose, "#ff8127", [(-22, 18, 12), (1, 18, 12)], angular=True, y=131)
    return s + skirt(pose, True)


SINGERS = [gap, lead, sleepy, specs, goggles, stacked, coral, sunset, skull, blue,
           seafoam, brim, orange, cap]


def render(singer, pose):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" '
           'stroke-linecap="round" stroke-linejoin="round">'
           + singer(pose) + '</svg>')
    result = subprocess.run(["rsvg-convert"], input=svg.encode(), stdout=subprocess.PIPE, check=True)
    return Image.open(io.BytesIO(result.stdout)).convert("RGBA")


if __name__ == "__main__":
    sheet = Image.new("RGBA", (W*4, H*len(SINGERS)))
    for row, singer in enumerate(SINGERS):
        for col in range(4):
            image = render(singer, col)
            left, top, right, bottom = image.getbbox()
            assert left > 0 and top > 0 and right < W and bottom < H, (row, col, image.getbbox())
            sheet.paste(image, (W*col, H*row))
    sheet.save(ROOT / "assets/desktop/tikis.png")
