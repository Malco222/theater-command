"""The last touch before he is bound for good: his trousers drawn in where his tunic hides them, so a lifted knee doesn't push
through its skirt; what hangs from his belt laid close; his chin strap laid against his jaw"""

import numpy as np
import trimesh
from scipy.sparse import coo_matrix, diags
from scipy.spatial import cKDTree

from cloth import vert_n
from look2 import posed

STRIDES = (
    'idle',
    'fire_stand',
    'throw_grenade',
    'walk',
    'run',
    'run_b',
    'run_c',
    'advance',
    'advance_b',
    'creep',
    'sprint',
    'sprint_b',
    'dash',
    'dash_b',
    'jog_loaded',
    'run_tired',
    'limp_l',
    'kneel_down',
    'fire_kneel',
    'flee',
)
MOST = 0.045  # metres he may be drawn in
NEAR = 0.07  # a tunic further off than this doesn't hide him
DROP = 0.045  # the scabbard's mouth is under the belt, not on it
HANG = 0.006  # what hangs from the belt lies this far off him
SEAM = 0.022  # the length of a shoulder strap that goes down into the seam
BURIED = 0.007  # the sleeve is this deep under its cuff
SNUG = 0.002  # a chin strap's inside from the fullest of the faces
CROWN = {'B': 0.004, 'C': 0.007, 'D': 0.007}  # his skull this far under his hat, size by size
FLAT = {'A': 0.003, **CROWN}  # (a sailor's caps are lower than a head with its hair, at every size)


def neighbours(n, t):
    """each point's mean over itself and the points its triangles join it to"""
    i = np.r_[t[:, 0], t[:, 1], t[:, 2], np.arange(n)]
    j = np.r_[t[:, 1], t[:, 2], t[:, 0], np.arange(n)]
    m = coo_matrix((np.ones(len(i)), (i, j)), (n, n)).tocsr()
    m = ((m + m.T) > 0).astype(float)
    return diags(1 / np.asarray(m.sum(1)).ravel()) @ m


def drawn_in(man, tunic, legs):
    """how far in each point of the trousers goes (metres), and which way"""
    q, h = tunic['p2'], vert_n(tunic['p2'], tunic['t2'])
    p, n = legs['p2'], vert_n(legs['p2'], legs['t2'])
    far, i = cKDTree(q).query(p)
    off = p - q[i]
    deep = (off * h[i]).sum(1)
    hidden = (far < NEAR) & (deep < 0.009) & (np.linalg.norm(off - deep[:, None] * h[i], axis=1) < 0.018)
    out, most = [], np.zeros(len(p))
    for clip in STRIDES:
        if clip not in man.d['clips']:
            continue
        one = []
        for f in np.arange(8) / 8:
            pose = man.pose(clip, man.d['clips'][clip]['long'] * f)
            Q = posed(man, q, tunic['w2'], pose)
            one.append(((posed(man, p, legs['w2'], pose) - Q[i]) * vert_n(Q, tunic['t2'])[i]).sum(1))
        most = np.maximum(most, np.quantile(one, 0.8, axis=0) + 0.005)
        out += one
    need = np.where(hidden, np.clip(most, 0, MOST), 0)
    mean = neighbours(len(p), legs['t2'])
    for _ in range(6):
        need = np.where(hidden, np.maximum(need, mean @ need), 0)
    for _ in range(2):
        need = mean @ need  # (and a little of him below the hem, so that it isn't a step)
    return need, n, np.mean((np.array(out) > 0)[:, hidden]), np.mean((np.array(out) - need > 0)[:, hidden])


def carry(levels, name, move):
    """moves a piece alike at every size: move is a shift for each of its points when near"""
    at = cKDTree(first(levels['A'], name)['p2'].copy())
    for pieces in levels.values():
        for e in pieces:
            if e['name'].split('#')[0] == name:
                e['p2'] = e['p2'] + move[at.query(e['p2'])[1]]


def first(pieces, name):
    return next((e for e in pieces if e['name'].split('#')[0] == name), None)


def tuck(man, levels):
    """(share of the hidden points that came through the tunic before, and after)"""
    legs = first(levels['A'], 'trousers')
    need, n, before, after = drawn_in(man, first(levels['A'], 'tunic'), legs)
    carry(levels, 'trousers', -n * need[:, None])
    return before, after


def spread(p, t, fine=8):
    """points all over a surface, not its corners alone, and which way it faces there"""
    a, b = (x.ravel() / fine for x in np.meshgrid(np.arange(fine + 1), np.arange(fine + 1)))
    w = np.stack([a, b, 1 - a - b], 1)[a + b <= 1]
    g = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-12
    return np.einsum('kj,njd->nkd', w, p[t]).reshape(-1, 3), np.repeat(g, len(w), 0)


def bury(levels, name='tunic', under='cuff_'):
    """one cloth drawn in where another lies on it by a hair: his sleeve under its turned-back cuff"""
    cuffs = [e for e in levels['A'] if e['name'].startswith(under)]
    e = first(levels['A'], name)
    if not cuffs or e is None:
        return
    q, h = map(np.concatenate, zip(*(spread(c['p2'], c['t2']) for c in cuffs)))
    mine = vert_n(e['p2'], e['t2'])
    far, i = cKDTree(q).query(e['p2'], k=16)
    far = np.where((h[i] * mine[:, None]).sum(2) > 0.5, far, np.inf)  # (a cuff has an inside too)
    k = far.argmin(1)
    far, i = far[np.arange(len(k)), k], i[np.arange(len(k)), k]
    deep = ((e['p2'] - q[i]) * h[i]).sum(1)
    under = (far < 0.02) & (abs(deep) < 0.012)
    carry(levels, name, np.where(under[:, None], -h[i] * np.clip(deep + BURIED, 0, None)[:, None], 0))


def against(p, *under):
    """how far points hang off what he wears there, along the one way that is out for them all, and that way"""
    q, h = map(np.concatenate, zip(*((e['p2'], vert_n(e['p2'], e['t2'])) for e in under if e is not None)))
    _, i = cKDTree(q).query(p)
    out = h[i].mean(0) * [1, 1, 0]
    out /= np.linalg.norm(out)
    return (p - q[i]) @ out, out


def hang(levels, kind, *under, drop=0.0, most=0.06):
    """what hangs from his belt (each piece whose name starts with kind) laid along his hip as one stiff thing, its top and
    its foot each as close as they will go"""
    mine = [e for e in levels['A'] if e['name'].startswith(kind)]
    if not mine:
        return
    p = np.concatenate([e['p2'] for e in mine]) - [0, 0, drop]
    off, out = against(p, *(first(levels['A'], n) for n in under))
    z = p[:, 2]
    ends = [(z[k].mean(), off[k].min()) for k in (z < np.quantile(z, 0.3), z > np.quantile(z, 0.7))]
    slope = np.polyfit(*zip(*ends), 1)
    for e in mine:
        carry(
            levels,
            e['name'],
            np.array([0, 0, -drop]) - np.outer(np.clip(np.polyval(slope, e['p2'][:, 2] - drop) - HANG, -most, most), out),
        )


def sew_down(levels):
    """a cloth shoulder strap's outer end let into the sleeve's seam"""
    for name in ('board_l', 'board_r'):
        e = first(levels['A'], name)
        if e is None:
            continue
        tunic = first(levels['A'], 'tunic')
        q, h = tunic['p2'], vert_n(tunic['p2'], tunic['t2'])
        _, i = cKDTree(q).query(e['p2'])
        off = ((e['p2'] - q[i]) * h[i]).sum(1)
        y = abs(e['p2'][:, 1])
        end = np.clip((y - y.max() + SEAM) / SEAM, 0, 1)
        carry(levels, name, -h[i] * (np.clip(off + 0.003, 0, None) * end)[:, None])


def over(levels, names, under=('board_', 'brace_'), gap=0.0025):
    """a bag's strap goes over his shoulder strap and his braces, not through them"""
    flat = [spread(e['p2'], e['t2'], 5) for e in levels['A'] if e['name'].startswith(under)]
    if not flat:
        return
    q, h = map(np.concatenate, zip(*flat))
    tunic = first(levels['A'], 'tunic')
    out = vert_n(tunic['p2'], tunic['t2'])[cKDTree(tunic['p2']).query(q)[1]]
    q, h = (x[(h * out).sum(1) > 0.4] for x in (q, h))  # their upper side
    tree = cKDTree(q)
    for name in names:
        e = first(levels['A'], name)
        if e is None:
            continue
        p = e['p2']
        far, i = tree.query(p)
        off = p - q[i]
        high = (off * h[i]).sum(1)
        on = (np.linalg.norm(off - high[:, None] * h[i], axis=1) < 0.008) & (abs(high) < 0.02)
        up = np.where(on, np.clip(gap - high, 0, None), 0)
        _, by = cKDTree(p).query(p, k=24)  # (the strap has two sides: both go up)
        up = up[by].max(1)
        up = up[by].mean(1)
        way = np.where((up > 0)[:, None], h[i], 0)
        carry(levels, name, way * up[:, None])


def snug(levels, faces):
    """the chin strap against the jaw of the fullest of his faces; under the helmet's rim it stays"""
    e = first(levels['A'], 'chin')
    if e is None:
        return
    p = e['p2']
    clear, way = np.full(len(p), np.inf), np.zeros((len(p), 3))
    for at, facing in faces:
        far, i = cKDTree(at).query(p, k=4)
        n = facing[i].mean(1)
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        off = ((p[:, None] - at[i]) * facing[i]).sum(2).mean(1)
        clear, way = np.minimum(clear, off), way + n
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    tree = cKDTree(p)
    _, by = tree.query(p, k=12)
    gap = clear[by].min(1) - SNUG
    _, by = tree.query(p, k=20)
    gap = np.clip(gap[by].mean(1), -0.006, 0.016)
    ease = np.clip((np.quantile(p[:, 2], 0.97) - p[:, 2]) / 0.03, 0, 1)
    carry(levels, 'chin', -way * (gap * ease)[:, None])


def through(mid, way, e):
    """how far from the middle of his head a hat's outside lies, each way; nothing where the hat isn't"""
    hat = trimesh.Trimesh(e['p2'], e['t2'], process=False)
    hit, ray, _ = hat.ray.intersects_location(np.tile(mid, (len(way), 1)), way)
    far = np.zeros(len(way))
    np.maximum.at(far, ray, np.linalg.norm(hit - mid, axis=1))
    return far


def under_hats(levels, crown=CROWN, hats=('helmet', 'cap', 'cap_turnup', 'fur_crown', 'fur_front', 'fur_sides', 'fur_down')):
    """a hat in few triangles cuts its corners, and his crown would come through: at the smaller sizes the skull is drawn
    in towards its middle until it lies CROWN under every hat he may wear, wherever the fine hat covers him"""
    for level, clear in crown.items():
        head = first(levels.get(level, []), 'face')
        if head is None:
            continue
        p, t = head['p2'], head['t2']
        mid = np.array([np.median(p[p[:, 2] > 1.6][:, 0]), 0, 1.655])
        places, at = np.unique(p.round(5), axis=0, return_inverse=True)
        k = at.ravel()[t]
        w = np.array([(i, j, 6 - i - j) for i in range(7) for j in range(7 - i)]) / 6
        q = np.einsum('kj,njd->nkd', w, places[k]).reshape(-1, 3) - mid
        far = np.linalg.norm(q, axis=1)
        way = q / far[:, None]
        room = np.full(len(q), np.inf)
        for name in hats:
            fine, few = first(levels['A'], name), first(levels[level], name)
            if few is not None:
                off, whole = through(mid, way, few), through(mid, way, fine)
                steel = (whole > 0) & (off > 0.8 * whole)  # (and not the lid under it: fewer.py's helmet)
                room = np.where(steel, np.minimum(room, off), room)
        keep = np.ones(len(places))
        np.minimum.at(keep, k.ravel(), np.repeat(np.clip((room - clear) / far, 0.5, 1).reshape(len(k), -1).min(1), 3))
        head['p2'] = mid + (p - mid) * keep[at.ravel()][:, None]
