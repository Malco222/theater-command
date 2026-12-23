"""Her markings, drawn fresh at high resolution: the star and bar, block letters and numbers, the group's triangle, small
stencils. Each returns an RGBA picture (uint8)."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from shapely.geometry import LineString, Polygon, Point, box
from shapely.ops import unary_union
from shapely import affinity

BLUE = (22, 32, 58); WHITE = (214, 213, 204); YELLOW = (205, 150, 24); BLACK = (24, 24, 24)


def draw(shapes, w, h, px):
    """shapes: [(geometry in metres, colour)], origin in the middle."""
    k = 3
    W, H = int(w * px), int(h * px)
    im = Image.new("RGBA", (W * k, H * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    f = lambda c: [((x + w / 2) * px * k, (h / 2 - y) * px * k) for x, y in c]
    for g, col in shapes:
        for p in (g.geoms if hasattr(g, "geoms") else [g]):
            if p.is_empty: continue
            layer = Image.new("L", im.size, 0); q = ImageDraw.Draw(layer)
            q.polygon(f(p.exterior.coords), fill=255)
            for r in p.interiors: q.polygon(f(r.coords), fill=0)
            im.paste(Image.new("RGBA", im.size, (*col, 255)), (0, 0), layer)
    a = np.asarray(im).astype(np.float32)
    al = a[..., 3:] / 255; rgb = a[..., :3] * al
    def sh(x): return x.reshape(H, k, W, k, -1).mean((1, 3))
    A = sh(al); C = sh(rgb) / np.maximum(A, 1e-4)
    return np.concatenate([C, A * 255], -1).clip(0, 255).astype(np.uint8)


def star_bar(R, px):
    """The star and bar: a white star in a blue disc, white bars half as deep as the disc's radius, all edged in blue."""
    a = np.radians(90 + 36 * np.arange(10))
    r = np.where(np.arange(10) % 2 == 0, R, R * 0.381966)
    st = Polygon(np.stack([r * np.cos(a), r * np.sin(a)], 1))
    top = R * np.sin(np.radians(18))
    bars = unary_union([box(R * 0.92, top - R / 2, 2 * R, top), box(-2 * R, top - R / 2, -R * 0.92, top)])
    disc = Point(0, 0).buffer(R, 96)
    e = R / 8
    edge = unary_union([disc, box(-2 * R, top - R / 2, 2 * R, top)]).buffer(e, join_style=2)
    w = 4 * R + 2 * e + 0.02
    h = 2 * R + 2 * e + 0.02
    return draw([(edge, BLUE), (bars.difference(disc), WHITE), (st, WHITE)], w, h, px), w, h


STROKES = {  # on a box one wide, one and a half tall, from the lower left
    "V": [[(0.02, 1.5), (0.5, 0.0), (0.98, 1.5)]], "K": [[(0.1, 0), (0.1, 1.5)], [(0.98, 1.5), (0.14, 0.62)], [(0.38, 0.86), (0.98, 0.0)]],
    "A": [[(0.02, 0), (0.5, 1.5), (0.98, 0)], [(0.18, 0.46), (0.82, 0.46)]], "C": [[(0.9, 1.08), (0.9, 1.22), (0.72, 1.4), (0.28, 1.4), (0.1, 1.22), (0.1, 0.28), (0.28, 0.1), (0.72, 0.1), (0.9, 0.28), (0.9, 0.42)]],
    "0": [[(0.28, 0.1), (0.72, 0.1), (0.9, 0.28), (0.9, 1.22), (0.72, 1.4), (0.28, 1.4), (0.1, 1.22), (0.1, 0.28), (0.28, 0.1), (0.5, 0.1)]],
    "1": [[(0.5, 0), (0.5, 1.5)], [(0.52, 1.38), (0.26, 1.12)]], "2": [[(0.1, 1.1), (0.1, 1.22), (0.28, 1.4), (0.72, 1.4), (0.9, 1.22), (0.9, 0.95), (0.12, 0.1), (0.98, 0.1)]],
    "3": [[(0.1, 1.22), (0.28, 1.4), (0.72, 1.4), (0.9, 1.22), (0.9, 0.94), (0.74, 0.78), (0.4, 0.78)], [(0.74, 0.78), (0.9, 0.62), (0.9, 0.28), (0.72, 0.1), (0.28, 0.1), (0.1, 0.28)]],
    "4": [[(0.72, 0), (0.72, 1.42), (0.08, 0.42), (0.98, 0.42)]]}


def word(text, height, stroke, px, col, gap=0.32, wide=0.62):
    """Block letters. height in metres; stroke width in metres."""
    s = height / 1.5
    wx = height * wide
    out, x = [], 0.0
    for ch in text:
        g = [LineString([(a * wx, b * s) for a, b in l]).buffer(stroke / 2, cap_style=2, join_style=2, mitre_limit=3) for l in STROKES[ch]]
        g = unary_union(g).intersection(box(-stroke, 0, wx + stroke, height))
        out.append(affinity.translate(g, x, 0)); x += wx + gap * wx + stroke * 0.2
    u = unary_union(out); a, b, c, d = u.bounds
    u = affinity.translate(u, -(a + c) / 2, -(b + d) / 2)
    w, h = c - a + 0.02, d - b + 0.02
    return draw([(u, col)], w, h, px), w, h


def triangle(w, h, letter, px):
    t = Polygon([(-w / 2, -h / 2), (w / 2, -h / 2), (0, h / 2)])
    H = h * 0.42; sx = H * 0.60
    g = unary_union([LineString([(a * sx - sx / 2, b * H / 1.5 - h * 0.41) for a, b in l]).buffer(H * 0.085, cap_style=2, join_style=2) for l in STROKES[letter]])
    return draw([(t, WHITE), (g, BLACK)], w + 0.02, h + 0.02, px), w + 0.02, h + 0.02


def stencil(lines, h, px, col=(20, 20, 18)):
    """Small lettering, h metres a line."""
    f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 60)
    w = max(f.getlength(t) for t in lines)
    im = Image.new("RGBA", (int(w) + 8, 66 * len(lines) + 8), (*col, 0)); d = ImageDraw.Draw(im)
    for i, t in enumerate(lines): d.text((4, 66 * i), t, font=f, fill=(*col, 255))
    k = h / 66
    return np.asarray(im), im.width * k * 0.8, im.height * k


def bombs(n, px, per=10):
    """The tally of raids: one small yellow bomb each."""
    s = 0.105
    out = []
    for i in range(n):
        x, y = (i % per) * 0.075, -(i // per) * 0.135
        b = unary_union([affinity.scale(Point(0, 0).buffer(0.5, 24), 0.038, 0.078), Polygon([(-0.020, 0.030), (0.020, 0.030), (0.024, 0.056), (-0.024, 0.056)])])
        out.append((affinity.translate(b, x, y), YELLOW))
    u = unary_union([g for g, _ in out]); a, b, c, d = u.bounds
    out = [(affinity.translate(g, -(a + c) / 2, -(b + d) / 2), q) for g, q in out]
    return draw(out, c - a + 0.02, d - b + 0.02, px), c - a + 0.02, d - b + 0.02
