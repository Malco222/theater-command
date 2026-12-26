#!/usr/bin/env python3
"""The order signs of the machine-gun, mortar and anti-tank brigades (Content/CityOrders/order-mg, -mor and -at.png).

The other kinds of unit had their sign already; these three stood without one on MONEY's list of what the savings buy.
Drawn like their neighbors: one white silhouette, broad enough to read at 14 pixels, on a clear ground of 192 by 128.
Only our own shapes. Run from anywhere: python3 Tools/order_signs/three_signs.py
"""
from pathlib import Path

from PIL import Image, ImageDraw

WIDE, HIGH, FINE = 192, 128, 4
OUT = Path(__file__).resolve().parents[2] / "Content" / "CityOrders"


def sign(name, draw):
    mask = Image.new("L", (WIDE * FINE, HIGH * FINE), 0)
    pen = ImageDraw.Draw(mask)

    def shape(points, ink=255):
        pen.polygon([(x * FINE, y * FINE) for x, y in points], fill=ink)

    def disc(x, y, radius, ink=255):
        pen.ellipse([(x - radius) * FINE, (y - radius) * FINE, (x + radius) * FINE, (y + radius) * FINE], fill=ink)

    def bar(x0, y0, x1, y1, width, ink=255):
        dx, dy = x1 - x0, y1 - y0
        long = (dx * dx + dy * dy) ** 0.5
        nx, ny = -dy / long * width / 2, dx / long * width / 2
        shape([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], ink)

    draw(shape, disc, bar)
    alpha = mask.resize((WIDE, HIGH), Image.LANCZOS)
    white = Image.new("L", (WIDE, HIGH), 255)
    Image.merge("RGBA", (white, white, white, alpha)).save(OUT / f"order-{name}.png")


def machine_gun(shape, disc, bar):
    """A heavy machine gun on its three legs, its belt hanging."""
    shape([(20, 26), (98, 26), (98, 58), (20, 58)])      # the receiver
    shape([(2, 30), (20, 30), (20, 54), (2, 54)])        # the grips
    shape([(98, 31), (158, 31), (158, 53), (98, 53)])    # the cooling jacket
    shape([(158, 37), (190, 37), (190, 47), (158, 47)])  # the muzzle
    bar(74, 58, 26, 126, 13)
    bar(78, 58, 134, 126, 13)
    bar(76, 58, 78, 122, 11)


def mortar(shape, disc, bar):
    """A mortar's tube on its plate, held up by its two legs, a bomb just out of the muzzle."""
    bar(50, 116, 118, 42, 25)                            # the tube
    shape([(16, 112), (84, 112), (92, 127), (8, 127)])   # the plate
    bar(106, 60, 132, 127, 10)
    bar(102, 62, 162, 127, 10)
    bar(130, 30, 146, 12, 17)                            # the bomb
    disc(146, 12, 8.5)


def anti_tank(shape, disc, bar):
    """An anti-tank gun: low, a long thin barrel, its shield sloped, its trail on the ground."""
    shape([(86, 48), (192, 48), (192, 60), (86, 60)])    # the barrel
    shape([(176, 43), (192, 43), (192, 65), (176, 65)])  # its muzzle brake
    shape([(92, 22), (106, 22), (92, 94), (78, 94)])     # the shield
    shape([(44, 44), (86, 44), (86, 66), (44, 66)])      # the breech
    bar(84, 88, 4, 118, 13)                              # the trail
    disc(96, 94, 33)
    disc(96, 94, 12, 0)


if __name__ == "__main__":
    sign("mg", machine_gun)
    sign("mor", mortar)
    sign("at", anti_tank)
