"""A man drawn in the cloud straight from the file the game reads: what is drawn here is what the game is given.

python3 filed.py NAME [size] [clip] [kits] draws him from three sides to n1.json, n2.json and n3.json.
"""

import json
import sys

import numpy as np

from draw import Draw, rot
from export_paints import paint_table
from look2 import ground, mesh, patch, turned, posed, view
from man import ARM, PROJECT, Man, hexrgb

FOLDER = PROJECT + '/Content/Models/Soldiers/Cloth'
WEAPON = 'weapon'
OIL = (0.030, 0.026, 0.021)  # what a sailor is dirty with
CLOTH = 1
SKIN = 2


class Filed(Draw):
    def __init__(s, name, size='A', folder=FOLDER):
        s.d = json.load(open(f'{folder}/soldier_{name}.json'))
        s.name, s.army, s.size, s.man = name, name.split('_')[0], size, Man(name)
        s.man.d['clips'].update(s.d.get('clips', {}))
        s.tones = [f['tone'] for f in (s.man.d.get('faces') or Man(s.army).d['faces'])]
        q = s.d['levels'][size]
        s.body = s.arrays(q)
        s.head = s.arrays({**q['head'], 'at': [], 'facing': [], 'tint': []}) if 'head' in q else None
        s.faces = [{k: np.array(v).reshape(-1, 3) for k, v in f.items()} for f in q['head']['faces']] if 'head' in q else []
        row = name if name in ARM else s.army  # (a dress with colours of its own, ITA_desert, as Battle/LandMen picks them)
        s.colour = {**paint_table(row, Man(s.army)), **{int(i): hexrgb(p['rgb']) for i, p in s.d['new_paints'].items()}}
        for name, i in s.man.d.get('new_paints', {}).items():
            s.colour.setdefault(i, hexrgb(s.man.d['colours'][name]))

    @staticmethod
    def arrays(q):
        wide = dict(at=3, facing=3, uv=2, triangles=3, tint=3, mul=4)
        return {
            k: np.array(v).reshape(-1, wide[k]) if k in wide else np.array(v) for k, v in q.items() if k not in ('head', 'faces')
        }

    def weights(s, q):
        W = np.zeros((len(q['part']), len(s.man.names)))
        i = np.arange(len(W))
        W[i, q['part2']] += q['w2']
        W[i, q['part']] += 1 - q['w2']
        return W

    def soldier(s, m):
        GX = s.bent(m['clip'], m['t'], m.get('bearing', ()))
        high, wide = m.get('high', 1.0), m.get('wide', 1.0)
        Rz, S = rot('z', m['turn']), np.diag([high * wide, high * wide, high])
        worn = [s.d['kits'].index(k) for k in m['gear'] if k in s.d['kits']] + [255]
        o = []
        lots = [(s.body, s.body)] + ([(s.head, s.faces[m.get('face', 0) % len(s.faces)])] if s.head else [])
        for q, f in lots:
            t = q['triangles']
            if 'kit' in q:
                t = t[np.isin(q['kit'][t[:, 0]], worn)]
            col = np.array([s.colour[int(p)] for p in q['paint']]) * f.get('tint', np.ones((len(q['paint']), 3)))
            col = np.where(
                (q['kind'] == SKIN)[:, None], col * s.tones[m.get('face', 0) % len(s.tones)], col
            )
            col = np.where((q['kind'] == CLOTH)[:, None], col * m.get('tone', 1.0), col)
            W = s.weights(q)
            p, n = posed(s.man, f['at'], W, GX), turned(f['at'], f['facing'], W, GX)
            p, n = p @ (Rz @ S).T + m['at'], n @ (Rz @ np.linalg.inv(S)).T
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            picture = (
                dict(
                    uv=q['uv'],
                    mk=f'/cloth/{s.d["pictures"][s.size]}_M.png',
                    nmap=f'/cloth/{s.d["pictures"][s.size]}_N.png',
                    patch=patch(bleach=m.get('bleach', 0.5), dirt=m.get('dirt', 0.75), **({'soil': OIL} if s.name.endswith('_sailor') else {})),
                )
                if 'uv' in q
                else {}
            )
            col = np.clip(col * (q['mul'][:, :1] if 'mul' in q else 1), 0, 1)
            o.append(mesh(p, t, n, col, **picture))
        return o


SIDES = (([2.3, -0.9, 1.35], [0, 0, 0.90]), ([-2.3, 0.9, 1.4], [0, 0, 0.90]), ([0.9, 0.75, 1.45], [0.15, 0, 1.25]))

if __name__ == '__main__':
    name, size, clip = (sys.argv[1:] + ['A', 'idle'][max(len(sys.argv) - 2, 0) :])[:3]
    d = Filed(name, size)
    gear = (
        set(sys.argv[4].split(','))
        if len(sys.argv) > 4
        else {'helmet', *d.d['issue']['each'], *d.d['issue']['one_of'][0]['kits']} - {'bayonet'}
    )
    for i, (eye, at) in enumerate(SIDES):
        m = dict(at=[0, 0, 0], turn=0, clip=clip, t=0.2, gear=gear | {WEAPON}, face=i + 1)
        view(
            f'n{i + 1}.json',
            d.soldier(m) + [ground()],
            eye,
            at,
            fov=48,
            w=900,
            h=1150,
            sun_from=[-0.5 if i == 1 else 0.45, 0.7 if i else -0.75, 0.8],
        )
