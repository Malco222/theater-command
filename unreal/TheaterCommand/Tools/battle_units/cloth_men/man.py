"""A soldier file of the game as numbers: his bones, his clips, his three sizes and his army's paints."""

import json
import os

import numpy as np

PROJECT = os.environ.get('TC_PROJECT') or os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..')
)  # unreal/TheaterCommand
ROOT = PROJECT + '/Content/Models/Soldiers/'
NAMES = [
    'tunic',
    'trousers',
    'boots',
    'lower',
    'straps',
    'helmet',
    'pack',
    'skin',
    'wood',
    'steel',
    'coat',
    'coat_dark',
    'leather',
    'blanket',
    'hoof',
]


def qmat(q):
    w, x, y, z = np.moveaxis(np.asarray(q, float), -1, 0)
    n = np.sqrt(w * w + x * x + y * y + z * z)
    w, x, y, z = w / n, x / n, y / n, z / n
    return np.stack(
        [
            np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], -1),
            np.stack([2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)], -1),
            np.stack([2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)], -1),
        ],
        -2,
    )


def slerp(a, b, f):
    a, b = np.array(a, float), np.array(b, float)
    if a @ b < 0:
        b = -b
    q = a + (b - a) * f
    return q / np.linalg.norm(q)


class Man:
    def __init__(s, name='SOV', path=None):
        s.d = json.load(open(path or ROOT + f'soldier_{name}.json'))
        s.bones = s.d['bones']
        s.names = [b['name'] for b in s.bones]
        s.head = np.array([b['head'] for b in s.bones])
        s.parent = [b['parent'] for b in s.bones]

    def lod(s, l='near'):
        n = s.d[l]
        r = {k: np.array(v) for k, v in n.items()}
        for k in ('points', 'facings', 'tint', 'triangles'):
            r[k] = r[k].reshape(-1, 3)
        return r

    def pose(s, clip, t):
        """bone matrices 3x4: G, X(head posed)"""
        c = s.d['clips'][clip]
        L = c['long']
        loop = c['loop']
        tr = c['tracks']
        t = t % L if loop else min(t, L)
        G = []
        X = []
        by = {k['part']: k for k in tr}

        def at(keys, mix):
            ts = [z[0] for z in keys]
            j = max(np.searchsorted(ts, t, side='right') - 1, 0)
            if j >= len(keys) - 1:
                return np.array(keys[-1][1:], float)
            return mix(keys[j][1:], keys[j + 1][1:], (t - ts[j]) / (ts[j + 1] - ts[j]))

        for i, b in enumerate(s.bones):
            k = by.get(i)
            q = np.array([1, 0, 0, 0.0])
            mv = np.zeros(3)
            if k:
                if k.get('rot'):
                    q = at(k['rot'], slerp)
                if k.get('move'):
                    mv = at(k['move'], lambda a, b, f: np.array(a) * (1 - f) + np.array(b) * f)
            p = s.parent[i]
            Gp = np.eye(3) if p is None else G[p]
            Xp = np.zeros(3) if p is None else X[p]
            hp = np.zeros(3) if p is None else s.head[p]
            X.append(Xp + Gp @ (s.head[i] - hp + mv))
            G.append(Gp @ qmat(q))
        return np.array(G), np.array(X)

    def skin(s, p, n, part, part2, w2, GX):
        G, X = GX
        h = s.head
        a = np.einsum('nij,nj->ni', G[part], p - h[part]) + X[part]
        b = np.einsum('nij,nj->ni', G[part2], p - h[part2]) + X[part2]
        w = w2[:, None]
        q = a * (1 - w) + b * w
        if n is None:
            return q
        m = np.einsum('nij,nj->ni', G[part], n) * (1 - w) + np.einsum('nij,nj->ni', G[part2], n) * w
        return q, m / np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9)


ARM = json.load(open(PROJECT + '/Content/Data/LandBattles/armies.json'))['armies']
ARM['POL'] = ARM.get('POL', ARM['_default'])


def hexrgb(h):
    h = h.strip('#')
    return np.array([int(h[i : i + 2], 16) for i in (0, 2, 4)]) / 255.0


def paints(army, man):
    t = {}
    for i, n in enumerate(NAMES):
        e = ARM[army.split('_')[0] if army not in ARM else army]['paints'].get(n, '808080')
        t[i] = hexrgb(e if isinstance(e, str) else e['rgb'])
    for k, i in man.d.get('new_paints', {}).items():
        t[i] = hexrgb(man.d['colours'][k])
    return t


def worn(m, base, W=0.8, soil=(0.60, 0.54, 0.43), rain=0):
    sc = m['shade_clean'][:, None]
    d = ((m['dirt'] + (m['dirt_wet'] - m['dirt']) * rain) * W)[:, None]
    b = base * sc * (1 - 0.35 * m['wet'][:, None] * rain)
    so = np.array(soil) * sc
    return np.clip(b + (so - b) * 0.85 * d, 0, 1)


def colours(man, army, m, W=0.8):
    t = paints(army, man)
    base = np.array([t.get(int(p), t[0]) for p in m['paints']])
    return worn(m, base, W)
