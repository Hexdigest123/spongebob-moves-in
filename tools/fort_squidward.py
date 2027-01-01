"""Rebuild Fort Squidward's still and tower from the supplied portrait (Pillow).

The atlas gives its true proportions, 146 x 408. The square export is stretched.
Keep the cloud for the still, replacing it and the falling snow in play with the
animated parts. The white sticker border belongs only on the portrait.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

root = Path(__file__).resolve().parents[1] / "assets"
portrait = Image.open(root / "moves-in/shared/obb/buildings/FortSquidwardPortrait.png").convert("RGBA")
assert portrait.size == (146, 408)
draw = ImageDraw.Draw(portrait)
draw.rectangle((0, 60, 145, 90), fill=0)
# Two flakes obscure the line across the dome. Continue the arc between the ends.
draw.ellipse((59, 95, 73, 110), fill="white")
draw.rectangle((78, 91, 87, 97), fill="white")
draw.line([(77, 92), (81, 93), (85, 94), (88, 95)], fill=(110, 178, 229), width=2)
draw.rectangle((78, 90, 87, 91), fill=0)
draw.rectangle((42, 52, 99, 59), fill=0)
draw.line([(42, 53), (55, 55), (67, 51), (75, 52), (99, 54)], fill=(86, 149, 166), width=2)
draw.polygon([(43, 48), (98, 48), (98, 53), (67, 50), (55, 54), (43, 52)], fill=(148, 202, 212))

border = Image.new("L", portrait.size)
border.putdata([255 if a > 90 and b-r > 23 else 0 for r, g, b, a in portrait.getdata()])
border = border.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3))
ImageDraw.floodfill(border, (0, 0), 127)
portrait.putalpha(border.point(lambda a: 0 if a == 127 else 255))
still = portrait.resize((292, 816), Image.Resampling.BICUBIC)
mask = still.getchannel("A")
still = still.filter(ImageFilter.UnsharpMask(radius=1.6, percent=75, threshold=4))
still.putalpha(mask)
still.save(root / "desktop/fort-squidward.png")
