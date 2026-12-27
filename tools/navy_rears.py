"""Rebuild the Convention Hall and navy locker backs from the two map frames."""

from pathlib import Path

from PIL import Image, ImageDraw, ImageOps


ASSETS = Path(__file__).resolve().parents[1] / "assets"
FRAMES = ASSETS / "moves-in/shared/frames/obj_portraits"


def hall():
    # Keep the fan, portholes, rivets and soil. Continue the curved plate
    # and the edge of the sand across the opening for the double doors.
    image = Image.open(FRAMES / "ConventionHall.png").convert("RGBA")
    assert image.size == (335, 576)
    wall = image.getpixel((200, 495))
    seam = image.getpixel((190, 490))
    sand = image.getpixel((175, 560))
    scale = 4
    patch = Image.new("RGBA", (80 * scale, 112 * scale))
    pen = ImageDraw.Draw(patch)

    def path(points):
        return [((x - 206) * scale, (y - 464) * scale) for x, y in points]

    edge = [(206, 556), (215, 556), (224, 557), (229, 559), (234, 554),
            (241, 550), (249, 547), (258, 546), (262, 547), (269, 540),
            (277, 533), (286, 527)]
    pen.polygon(path(edge + [(286, 533), (279, 538), (273, 544), (268, 552),
                            (269, 546), (263, 552), (254, 551), (246, 553),
                            (238, 557), (231, 563), (235, 567), (222, 562),
                            (215, 562), (206, 563)]), sand)
    pen.polygon(path(edge + [(286, 464), (206, 464)]), wall)
    patch = patch.resize((80, 112), Image.Resampling.LANCZOS)
    # Leave the higher plate joint and the intact mounds on either side.
    mask = Image.new("L", image.size)
    ImageDraw.Draw(mask).polygon([(206, 487), (246, 464), (285, 464), (285, 539),
                                  (270, 558), (241, 576), (206, 576)], 255)
    image.paste(patch, (206, 464), mask.crop((206, 464, 286, 576)))
    joint = Image.new("L", (110 * scale, 44 * scale))
    points = [(191, 526), (206, 525), (225, 522), (244, 517), (260, 511),
              (275, 504), (286, 497), (299, 487)]
    ImageDraw.Draw(joint).line([((x-190)*scale, (y-485)*scale) for x, y in points],
                               255, 2 * scale)
    image.paste(seam, (190, 485, 300, 529), joint.resize((110, 44), Image.Resampling.LANCZOS))
    return image


def locker():
    # Close the vented face with the steel of its surround. Keep all four
    # feet and the bevels, including the highlight on the near corner.
    image = Image.open(FRAMES / "KrabsNavyLocker.png").convert("RGBA")
    assert image.size == (101, 162)
    ImageDraw.Draw(image).polygon([(7, 34), (46, 53), (46, 135), (7, 116)],
                                  image.getpixel((47, 98)))
    return ImageOps.mirror(image)


if __name__ == "__main__":
    hall().save(ASSETS / "desktop/convention-hall-rear.png")
    locker().save(ASSETS / "desktop/krabs-locker-rear.png")
