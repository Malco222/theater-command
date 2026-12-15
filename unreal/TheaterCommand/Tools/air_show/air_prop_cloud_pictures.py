"""The sheet of Tools/air_show/air_prop_cloud_test's pictures (the row flyPropOverCloud): the B-17's airscrew square on,
behind a nacelle, over the cloud deck, blue sky and the sea, through the scene's chain (the grade, the tone curve and, in
the corner the Mac's stills agree with, the bloom). Columns: the film disc at strength 1.0 and 1.4 (the row off), the
disc with the row on. Usage: air_prop_cloud_pictures.py <picture folder>  (writes cloud-veil-sheet.png; needs PIL)."""
import os
import sys

from PIL import Image, ImageDraw


def main():
    folder = sys.argv[1]
    grounds = (("deck", "the cloud deck"), ("sky", "blue sky"), ("sea", "the sea"))
    looks = (("film10", "row off, film 1.0"), ("film14", "row off, film 1.4"), ("cloud", "row on"))
    corners = (("hard", "with the engine's bloom (as the Mac's stills)"), ("mild", "no bloom, contrast 1.42 (darkest)"))
    cell, head, side = 220, 22, 120
    sheet = Image.new("RGB", (side + cell * len(looks) * len(corners) + 20, head * 2 + cell * len(grounds)), (24, 22, 20))
    draw = ImageDraw.Draw(sheet)
    for c, (corner, corner_name) in enumerate(corners):
        x0 = side + c * (cell * len(looks) + 20)
        draw.text((x0 + 4, 4), corner_name, fill=(230, 220, 200))
        for l, (look, look_name) in enumerate(looks):
            draw.text((x0 + l * cell + 4, head + 4), look_name, fill=(230, 220, 200))
            for g, (ground, _) in enumerate(grounds):
                path = os.path.join(folder, f"cloud-veil-{ground}-{corner}-{look}.ppm")
                sheet.paste(Image.open(path).convert("RGB"), (x0 + l * cell, head * 2 + g * cell))
    for g, (_, ground_name) in enumerate(grounds):
        draw.text((6, head * 2 + g * cell + cell // 2), ground_name, fill=(230, 220, 200))
    out = os.path.join(folder, "cloud-veil-sheet.png")
    sheet.save(out)
    print(f"air_prop_cloud_pictures: {out}")


if __name__ == "__main__":
    main()
