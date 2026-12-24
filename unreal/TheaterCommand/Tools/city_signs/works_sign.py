"""
The factory as a solid sign (release 2, tc.Map.FactorySign; Brian, 24 December 2026: "Make factories more noticeable on
the map because they are strategic assets to attack or try to capture"). A works seen from the side: two saw-teeth of
roof, two lit windows cut out of the wall and one great stack, the same as the great works stand on the map. Solid and
not in strokes, as glance-factory.png is, because it is drawn as small as 13 px high on a town's sign. White on a clear
192 px ground, to be tinted.

    python3 unreal/TheaterCommand/Tools/city_signs/works_sign.py
"""
import os
from PIL import Image, ImageDraw

SIDE, FINER = 192, 6
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Content', 'CityGlance', 'glance-works.png')


def works():
    k = SIDE * FINER / 96  # (the shape is set out in a box of 96)
    shape = Image.new('L', (SIDE * FINER, SIDE * FINER), 0)
    d = ImageDraw.Draw(shape)
    for body in (((6, 88), (6, 46), (32, 62), (32, 46), (58, 62), (58, 88)), ((58, 88), (62, 8), (82, 8), (88, 88))):
        d.polygon([(x * k, y * k) for x, y in body], fill=255)
    d.rectangle((4 * k, 80 * k, 92 * k, 90 * k), fill=255)
    for x in (15, 33):
        d.rectangle((x * k, 67 * k, (x + 9) * k, 76 * k), fill=0)
    return shape.resize((SIDE, SIDE), Image.LANCZOS)


if __name__ == '__main__':
    sign = Image.new('RGBA', (SIDE, SIDE), (255, 255, 255, 0))
    sign.putalpha(works())
    sign.save(OUT)
    print(os.path.normpath(OUT), sign.size)
