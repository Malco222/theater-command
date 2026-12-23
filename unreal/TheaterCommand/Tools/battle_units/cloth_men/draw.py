"""An army's men drawn in the cloud: as they are in the game today, and dressed and told apart, in the same light.

python3 draw.py ARMY [ratio] draws a section running towards us before and after; the men's own kit, build, bearing and
gait are picked here by hand or by lot, much as Battle/LandMen picks them in the game.
"""

import json
import pickle
import sys

import numpy as np

from export_paints import paint_table
from faces import face, tone
from look2 import colours, ground, mesh, patch, posed, turned, two, view, weights
from outfit import SKIN, Outfit
from squad import field


def rot(ax, deg):
    a = np.radians(deg)
    c, s = np.cos(a), np.sin(a)
    return {
        'x': np.array([[1, 0, 0], [0, c, -s], [0, s, c]]),
        'y': np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]),
        'z': np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]),
    }[ax]


class Draw:
    def __init__(s, army, pieces=None, stem=None):
        s.army, s.stem, s.o = army, stem or army.lower(), Outfit(army)
        s.man, s.L = s.o.man, s.o.L
        try:
            s.man.d['clips'].update(json.load(open(f'gaits/soldier_{army}.gaits.json'))['clips'])
        except FileNotFoundError:
            print(army, 'has no gaits yet')
        if pieces is None:
            # (bound to his bones once weigh.py has run; till then by the old body's own weights)
            try:
                pieces = pickle.load(open(army.lower() + '_levels.pkl', 'rb'))['A']
            except FileNotFoundError:
                pieces = pickle.load(open(army.lower() + '_fit.pkl', 'rb'))
        s.pieces = pieces
        s.W = [e['w2'] if 'w2' in e else two(weights(e, s.o.bind)) for e in s.pieces]
        s.colour = paint_table(army, s.man)

    def under(s, j):
        o = []
        while s.man.parent[j] is not None:
            j = s.man.parent[j]
            o.append(j)
        return o

    def bent(s, clip, t, bearing):
        """his clip with his own bearing laid on it: {bone: (axis, degrees)} turned about the bone, and all it carries"""
        G, X = s.man.pose(clip, t)
        G, X = G.copy(), X.copy()
        for bone, ax, deg in bearing:
            i = s.man.names.index(bone)
            R = rot(ax, deg)
            for j in range(len(s.man.names)):
                if j == i or i in s.under(j):
                    X[j] = X[i] + R @ (X[j] - X[i])
                    G[j] = R @ G[j]
        return G, X

    def soldier(s, m):
        """one dressed man: m says where he stands, his clip and moment, size, kit, wear and face"""
        GX = s.bent(m['clip'], m['t'], m.get('bearing', ()))
        high, wide = m.get('high', 1.0), m.get('wide', 1.0)
        Rz, S = rot('z', m['turn']), np.diag([high * wide, high * wide, high])
        k = m.get('face', 0) % len(s.man.d['faces'])
        fp, fn, ft = face(s.man, s.L, k, s.colour[SKIN])
        skin = np.array([s.colour.get(int(p), s.colour[0]) for p in s.L['paints']]) * ft
        skin = np.where((s.L['paints'] == SKIN)[:, None], skin * tone(s.man, k), skin)
        o = []
        for e, W in zip(s.pieces, s.W):
            kit = s.o.kit_of(e['name'].split('#')[0])
            if kit and kit not in m['gear']:
                continue
            if e['d'] is None:
                ids = e['old']['ids'][e['v']]
                p, n, col = e['p2'] + (fp - s.L['points'])[ids], fn[ids], skin[ids]
            else:
                p, n, col = e['p2'], e['n2'], np.tile(s.colour[e['d']['paint']], (len(e['p2']), 1))
            if e['kind'] in ('cloth', 'board', 'wool', 'canvas') and not e['name'].startswith('pipe_'):
                col = col * m.get('tone', 1.0)
            p, n = posed(s.man, p, W, GX), turned(p, n, W, GX)
            p, n = p @ (Rz @ S).T + m['at'], n @ (Rz @ np.linalg.inv(S)).T
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            o.append(
                mesh(
                    p,
                    e['t2'],
                    n,
                    np.clip(col, 0, 1),
                    e['uv'],
                    order=[0, 2, 1],
                    mk=f'/{s.stem}_M.png',
                    nmap=f'/{s.stem}_N.png',
                    patch=patch(bleach=m.get('bleach', 0.5), dirt=m.get('dirt', 0.75)),
                )
            )
        return o

    def today(s, m):
        """the same man as the game draws him now: one body, one run"""
        L = s.L
        p, n = s.man.skin(L['points'], L['facings'], L['part'], L['part2'], L['w2'], s.man.pose(m.get('clip0', 'run'), m['t0']))
        R = rot('z', m['turn'])
        return [mesh(p @ R.T + m['at'], L['triangles'], n @ R.T, colours(s.man, s.army, L))]

    def kit(s, r):
        """what this man was issued, by lot"""
        k = s.o.spec['issue']
        o = {'cap' if r.random() < k['cap'] else 'helmet', 'weapon'}
        x = r.random()
        for c in k['one_of']:
            x -= c['share']
            if x < 0:
                o |= set(c['kits'])
                break
        return o | {n for n, share in k['each'].items() if r.random() < share}


RUNS = ('jog_loaded', 'dash', 'run_tired', 'sprint', 'run_c', 'advance_b', 'sprint_c', 'run_b')
PLACES = (
    [0, -0.55, 0],
    [0.55, 0.62, 0],
    [-1.35, 0.05, 0],
    [-2.5, -1.25, 0],
    [-2.9, 1.25, 0],
    [-4.4, -0.25, 0],
    [-6.0, 2.2, 0],
    [-6.6, -2.3, 0],
)


def section(d, seed=1, places=PLACES, runs=RUNS):
    """eight men, each his own"""
    r = np.random.default_rng(seed)
    runs = r.permutation(runs)
    o = []
    for i, at in enumerate(places):
        light = 1 + r.normal() * 0.055
        o.append(
            dict(
                at=at,
                turn=r.uniform(-9, 9),
                clip=runs[i % len(runs)],
                t=r.uniform(0.05, 0.5),
                high=1 + np.clip(r.normal() * 0.024, -0.055, 0.055),
                wide=1 + np.clip(r.normal() * 0.032, -0.07, 0.07),
                gear=d.kit(r),
                bleach=r.uniform(0.3, 0.9),
                dirt=r.uniform(0.55, 1.0),
                face=i + 1,
                tone=light * np.array([1.01, 1.0, 0.99]),
                bearing=(('spine_01', 'y', r.uniform(-3, 6)), ('head', 'z', r.uniform(-18, 18))),
                t0=(0.1 + 0.17 * i) % 0.8,
            )
        )
    return o


def picture(stem, meshes, men, eye, at, fov, w=1280, h=720, ratio=1, sun=(0.55, -0.8, 0.75), **k):
    view(
        f'{stem}.json',
        sum(meshes, []) + field(clear=[(m['at'][0], m['at'][1]) for m in men]),
        eye,
        at,
        fov=fov,
        w=w,
        h=h,
        sun_from=list(sun),
        shadowSpan=14,
        ratio=ratio,
        sky='#aab3b6',
        fog=[25, 150],
        **k,
    )


def close(army, gear=(), clip=None, stem='d'):
    """one man from three sides, near"""
    d = Draw(army)
    g = ground()
    for i, (eye, at, turn) in enumerate(
        (([2.3, -0.9, 1.35], [0, 0, 0.90], 0), ([-2.3, 0.9, 1.4], [0, 0, 0.90], 0), ([0.75, -0.42, 1.62], [0, 0, 1.52], 0))
    ):
        m = dict(
            at=[0, 0, 0],
            turn=turn,
            clip=clip or 'idle',
            t=0.2,
            gear=set(gear) | {'weapon'} if i < 2 else (set(gear) - {'helmet'}) | {'cap'},
            face=i + 1,
        )
        view(
            f'{stem}{i + 1}.json',
            d.soldier(m) + [g],
            eye,
            at,
            fov=48 if i < 2 else 42,
            w=900,
            h=1150,
            sun_from=[0.45 if i != 1 else -0.5, -0.75 if i != 1 else 0.7, 0.8],
        )


if __name__ == '__main__':
    army = sys.argv[1]
    if len(sys.argv) > 2 and sys.argv[2] == 'close':
        close(army, sys.argv[3].split(',') if len(sys.argv) > 3 else ('helmet',), sys.argv[4] if len(sys.argv) > 4 else None)
    else:
        d = Draw(army)
        men = section(d, int(sys.argv[3]) if len(sys.argv) > 3 else 1)
        ratio = float(sys.argv[2]) if len(sys.argv) > 2 else 1
        for name, how in (('before', d.today), ('after', d.soldier)):
            picture(f'{army}_{name}', [how(m) for m in men], men, [3.3, -1.0, 1.55], [-0.4, 0.05, 0.88], 35, h=620, ratio=ratio)
