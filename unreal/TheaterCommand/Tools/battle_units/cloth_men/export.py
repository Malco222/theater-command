"""The dressed man as the game reads him: python3 export.py ARMY [folder] writes Content/Models/Soldiers/Cloth/
soldier_<ARMY>.json and his six pictures."""

import json
import os
import pickle
import sys

import numpy as np
from PIL import Image

from export_paints import NEW, new_paints
from faces import face, weathered
from man import NAMES, PROJECT, Man, paints
from outfit import EYES, SKIN, Outfit, gaits
from armies import body

ABOUT = (
    "Made by Tools/battle_units/cloth_men (22 December 2026) from soldier_{a}.json: cloth dropped on his body, sewn boots, belt and kit, "
    "his own rifle, at four sizes. A: near, B: close, C: middle, D: far (no picture: mul is tone, bleach, dirt, roughness at each point). "
    "Points in metres, x forward, y right, z up; part, part2 and w2 as the soldier files; kit: which piece of kit a point is of (kits; 255 "
    "always worn); kind: 1 cloth and canvas (his own shade), 2 skin (his face's tone). Pictures beside it: T_Cloth_{a}_<level>_N (relief x, y; "
    "weave; open sky) and _M (tone; bleach; dirt; roughness). clips: more gaits, laid on his file's own."
)
SAILOR = (
    "Made by Tools/battle_units/cloth_men (25 December 2026) on the soldier file's body and written on the bones of soldier_{a}.json, whose "
    "poses he moves by: cloth dropped on him, a stuffed life jacket with its ties, his hat and his helmet, at three sizes. A: near, B: "
    "close, C: middle; farther off he is the plain sailor. Lists and pictures as in soldier_USA.json here; paints are the plain file's."
)
KINDS = dict(cloth=1, board=1, wool=1, fur=1, canvas=1, kapok=1, skin=2, face=2)
PLACES = dict(at=4, facing=3, uv=5, part=0, part2=0, w2=3, paint=0, kit=0, kind=0, triangles=0, tint=3, mul=3)
BASE = ['at', 'facing', 'uv', 'part', 'part2', 'w2', 'paint', 'kit', 'kind', 'triangles']
ALWAYS = 255


def short(a, places):
    return [int(x) if float(x).is_integer() else x for x in np.round(np.asarray(a, float).ravel(), places).tolist()]


def put(o, keys):
    return {k: short(o[k], PLACES[k]) for k in keys}


class Export:
    def __init__(s, army):
        s.army, s.o = army, Outfit(army)
        s.L, s.man = s.o.L, s.o.man
        s.gun = [i for i, n in enumerate(s.man.names) if n in ('weapon', 'bolt', 'bipod')]
        s.turn, s.shift = s.other_bones()
        s.faces = [face(s.man, s.L, k, paints(army, s.man)[SKIN]) for k in range(len(s.man.d['faces']))]

    def other_bones(s):
        """a sailor moves on the plain sailor file's bones: (which of those each of his own is, how far off it stands)"""
        if body(s.army) == s.army:
            return None, None
        to = Man(s.army)
        turn = np.zeros(len(s.man.names), int)
        for i, n in enumerate(s.man.names):
            k = i
            while s.man.names[k] not in to.names:  # (a soldier's pouches: his thigh or hip carries them)
                k = s.man.parent[k]
            turn[i] = to.names.index(s.man.names[k])
        shift = np.array([to.head[t] - s.man.head[i] if s.man.names[i] in to.names else [0, 0, 0] for i, t in enumerate(turn)])
        return turn, shift

    def paint_of(s, e):
        if e['d'] is None:
            return s.L['paints'][e['old']['ids'][e['v']]]
        d = e['d']
        if d.get('ids') is not None:
            tri = d['ids'][d['t'][e['T']]]
            return s.L['paints'][tri[np.arange(len(tri)), e['B'].argmax(1)]][e['v']]
        p = d['paint']
        return np.full(len(e['p2']), p if not isinstance(p, str) else NEW[p] if p in NEW else NAMES.index(p))

    def shape(s, e, k):
        """points, facings and tint with face k on: only what is of his head changes"""
        P, N, T = e['p2'], e['n2'], np.ones((len(e['p2']), 3))
        fp, fn, ft = s.faces[k]
        if e['d'] is None:
            ids = e['old']['ids'][e['v']]
            return P + (fp - s.L['points'])[ids], fn[ids], ft[ids]
        if e['d'].get('ids') is None:
            return P, N, T
        tri, B, v = e['d']['ids'][e['d']['t'][e['T']]], e['B'], e['v']
        P = P + np.einsum('nk,nkj->nj', B, (fp - s.L['points'])[tri])[v]
        N = N + np.einsum('nk,nkj->nj', B, (fn - s.L['facings'])[tri])[v]
        return P, N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9), np.einsum('nk,nkj->nj', B, ft[tri])[v]

    def rows(s, pieces, k=0):
        """pieces joined: every list one entry a point"""
        o = {q: [] for q in BASE + ['tint', 'mul']}
        off = 0
        for e in pieces:
            W, n = e['w2'], len(e['w2'])
            two = np.argsort(-W, 1)[:, :2]
            i = np.arange(n)
            w = W[i, two[:, 1]] / (W[i, two[:, 0]] + W[i, two[:, 1]])
            both = w > 1e-3
            paint = s.paint_of(e)
            kind = np.full(n, 0 if e['name'].startswith('pipe_') else KINDS.get(e['kind'], 0))
            kind = np.where(paint == SKIN, 2, np.where(np.isin(paint, EYES), 0, kind))
            kit = s.o.kit_of(e['name'])
            P, N, T = s.shape(e, k)
            if s.turn is not None:
                share = np.where(both, w, 0)[:, None]
                P = P + s.shift[two[:, 0]] * (1 - share) + s.shift[two[:, 1]] * share
                two = s.turn[two]
            bare = paint == SKIN
            if bare.any():
                T = np.where(bare[:, None], T * weathered(e['p2'], s.man, k), T)
            for q, v in dict(
                at=P,
                facing=N,
                uv=e['uv'],
                part=two[:, 0],
                part2=np.where(both, two[:, 1], two[:, 0]),
                w2=np.where(both, w, 0),
                paint=paint,
                kit=np.full(n, s.o.kits.index(kit) if kit else ALWAYS),
                kind=kind,
                triangles=e['t2'][:, [0, 2, 1]] + off,
                tint=T,
                mul=e.get('mul', np.zeros((n, 4))),
            ).items():
                o[q].append(v)
            off += n
        o = {q: np.concatenate(v) for q, v in o.items()}
        if s.gun and 'weapon' in s.o.kits:
            o['kit'] = np.where((o['kit'] == ALWAYS) & np.isin(o['part'], s.gun), s.o.kits.index('weapon'), o['kit'])
        return o

    def level(s, lv, pieces):
        """one size; near ones keep the head apart, once a face"""
        head = [e for e in pieces if e['name'] in ('face', 'eyes')] if lv in 'AB' else []
        body = s.rows([e for e in pieces if not any(e is h for h in head)])
        q = put(body, BASE + ['tint'])
        if lv == 'D':
            q.pop('uv')
            q['mul'] = short(body['mul'], 3)
        if head:
            each = [s.rows(head, k) for k in range(len(s.faces))]
            q['head'] = dict(
                put(each[0], ['uv', 'part', 'part2', 'w2', 'paint', 'kind', 'triangles']),
                faces=[put(h, ['at', 'facing', 'tint']) for h in each],
            )
        print(
            s.army, lv, len(body['at']), 'points', len(body['triangles']), 'triangles', 'head', len(each[0]['at']) if head else 0
        )
        return q

    def write(s, folder):
        a, low = s.army, s.army.lower()
        made = pickle.load(open(low + '_levels.pkl', 'rb'))
        k = s.o.spec
        sailor = s.turn is not None
        d = dict(
            name=k['name'],
            about=(SAILOR if sailor else ABOUT).format(a=a),
            army=a,
            pictures={lv: f'T_Cloth_{a}_{lv}' for lv in 'ABC'},
        )
        if not sailor:
            barrel = next(e for e in made['A'] if e['name'] == 'barrel')['p2']
            d['muzzle'] = short(barrel[barrel[:, 0] > barrel[:, 0].max() - 0.002].mean(0), 4)
        d.update(
            kits=s.o.kits,
            issue=dict(own_helmet='helmet', bare='cap', **k['issue']),
            new_paints={str(i): dict(name=n, rgb=c) for i, (n, c) in new_paints(a).items()},
            levels={lv: s.level(lv, made[lv]) for lv in ('ABC' if sailor else 'ABCD')},
        )
        if not sailor:
            moves = gaits(a)
            d.update(clips=moves['clips'], pace=moves['pace_add'], about_gaits=moves['about_gaits'])
        os.makedirs(folder, exist_ok=True)
        with open(f'{folder}/soldier_{a}.json', 'w') as f:
            json.dump(d, f, separators=(',', ':'))
        for lv, stem in dict(A=low, B=low + '_b', C=low + '_c').items():
            for m in 'NM':
                Image.open(f'{stem}_{m}.png').save(f'{folder}/T_Cloth_{a}_{lv}_{m}.png', compress_level=9)


if __name__ == '__main__':
    Export(sys.argv[1]).write(sys.argv[2] if len(sys.argv) > 2 else PROJECT + '/Content/Models/Soldiers/Cloth')
