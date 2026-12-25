"""One army's rifleman, all his pieces in one list: what was sewn (dress.py), his rifle and bayonet (rifles.py) and what
stays of today's file (face, hands, eyes, helmet and chin strap). fit.py, levels.py, weigh.py, squad.py and export.py
all start here, so none of them knows one army from another.
"""

import json
import pickle

import numpy as np

import rifles
from armies import RENUMBERED, body, spec
from export_paints import OWN
from man import Man

SKIN, STRAPS, HELMET, STEEL_HAT = 7, 4, 5, 'steelhat'
EYES = (46, 47)
KIND_OF_PAINT = {4: 'canvas', 6: 'canvas', 8: 'wood', 9: 'steel', 12: 'leather'}
BOLT = ('bolt', 'cock', 'handle', 'knob')

# How many triangles a piece may have at each of the four sizes (near, close, middle, far), by the start of its name.
BUDGET = {
    'tunic': (4400, 1500, 400, 170),
    'trousers': (2000, 720, 180, 80),
    'boots': (1800, 760, 190, 74),
    'gaiters': (900, 330, 90, 30),
    'collar': (420, 150, 36, 0),
    'cuff_': (120, 44, 0, 0),
    'tab_': (46, 10, 0, 0),
    'board_': (190, 26, 0, 0),
    'pipe_': (190, 26, 0, 0),
    'btn': (26, 0, 0, 0),
    'pocket': (110, 44, 0, 0),
    'flap': (90, 30, 0, 0),
    'map_pocket': (130, 44, 0, 0),
    'map_flap': (90, 24, 0, 0),
    'sole_': (236, 44, 14, 0),
    'belt': (874, 150, 44, 20),
    'buckle': (92, 12, 0, 0),
    'brace_': (420, 110, 22, 0),
    'pouch': (320, 40, 12, 0),
    'pouches_': (900, 150, 40, 14),
    'clips': (1200, 220, 60, 16),
    'smallpack': (800, 150, 40, 16),
    'haversack': (800, 150, 40, 16),
    'shelter': (540, 150, 40, 16),
    'pack_roll': (640, 150, 40, 14),
    'ricebag': (900, 260, 70, 26),
    'roll': (900, 300, 84, 30),
    'duffel': (1300, 420, 110, 40),
    'duffel_tie': (224, 70, 0, 0),
    'duffel_strap': (430, 110, 20, 0),
    'cape': (260, 70, 18, 0),
    'mug': (112, 36, 0, 0),
    'tin': (420, 70, 14, 0),
    'tin_pouch': (360, 70, 18, 0),
    'can': (504, 120, 26, 10),
    'bag': (420, 110, 28, 8),
    'satchel': (420, 110, 28, 8),
    'aid': (200, 40, 10, 0),
    'bandolier': (430, 110, 24, 0),
    'bandolier_pockets': (560, 130, 26, 0),
    'bottle': (260, 96, 24, 8),
    'spade_cover': (106, 40, 12, 0),
    'spade_handle': (160, 60, 14, 0),
    'shovel_cover': (90, 36, 12, 0),
    'shovel_handle': (200, 60, 14, 0),
    'scabbard': (70, 30, 8, 0),
    'cap': (440, 130, 44, 20),
    'cap_turnup': (440, 130, 44, 24),
    'cap_star': (30, 10, 0, 0),
    'badge': (50, 12, 0, 0),
    'helmet_star': (30, 10, 0, 0),
    'stock': (620, 260, 76, 24),
    'forestock': (420, 150, 40, 12),
    'wood_': (190, 70, 14, 0),
    'receiver': (300, 60, 12, 0),
    'barrel': (96, 40, 14, 8),
    'mag': (150, 40, 8, 0),
    'guard': (154, 50, 0, 0),
    'fore': (12, 12, 0, 0),
    'hood': (40, 20, 0, 0),
    'cover': (120, 24, 0, 0),
    'gas': (96, 20, 0, 0),
    'nose': (84, 24, 0, 0),
    'sling': (220, 70, 0, 0),
    'bolt': (70, 20, 0, 0),
    'cock': (48, 16, 0, 0),
    'handle': (80, 16, 6, 0),
    'knob': (60, 20, 0, 0),
    'bay_spike': (96, 30, 8, 0),
    'bay_socket': (100, 24, 0, 0),
    'vest': (3000, 900, 200, 60),
    'tape_': (420, 110, 16, 0),
    'bow_': (420, 110, 14, 0),
    'mouth_tube': (150, 40, 0, 0),
    'waistband': (420, 110, 20, 0),
    'belt_loops': (190, 0, 0, 0),
    'ribbons': (150, 60, 16, 0),
    'face': (None, 1500, 250, 50),
    'hands': (None, 420, 130, 26),
    'eyes': (None, 0, 0, 0),
    'chin': (None, 60, 0, 0),
    'helmet': (None, 280, 90, 54),
    'neckflap': (300, 70, 20, 8),
    'fur_crown': (420, 130, 44, 16),
    'fur_front': (560, 150, 44, 16),
    'fur_sides': (900, 260, 60, 24),
    'fur_down': (900, 260, 64, 26),
    'fur_cloth': (420, 120, 30, 0),
    'fur_ties': (170, 40, 0, 0),
    'fur_cords': (96, 30, 0, 0),
}
SMALL = {'strap': (300, 80, 0, 0), 'ties': (300, 70, 0, 0), 'band': (72, 24, 0, 0), 'flap': (82, 26, 0, 0), 'cap': (96, 16, 0, 0)}
# At the third size only these keep a picture of their own; the rest is one even patch of its mean tone.
ROUND = (
    'tunic',
    'trousers',
    'boots',
    'gaiters',
    'roll',
    'duffel',
    'smallpack',
    'haversack',
    'shelter',
    'pack_roll',
    'ricebag',
    'cap',
    'cap_turnup',
    'vest',
    'fur_crown',
    'fur_front',
    'fur_sides',
    'fur_down',
    'helmet',
    'face',
    'hands',
    'stock',
)


def budget(name):
    """(near, close, middle, far) triangles for a piece; None: as many as it has"""
    if name in BUDGET:
        return BUDGET[name]
    for end, b in SMALL.items():
        if name.rstrip('s0123456789.-').endswith(('_' + end, end)) and '_' in name or name.startswith(end) and end == 'band':
            return b
    k = max((k for k in BUDGET if name.startswith(k)), key=len, default=None)
    return BUDGET[k] if k else (None, 24, 0, 0)


def gaits(army):
    """his own ways of walking and running (run_styles' work); in another dress he moves as he did"""
    return json.load(open(f"gaits/soldier_{spec(army).get('gaits', body(army))}.gaits.json"))


def round_piece(name):
    return name in ROUND


def skull(man, L):
    """(least, most) of a man's bare head from the ears up"""
    p = L['points'][(L['part'] == man.names.index('head')) & (L['paints'] == SKIN)]
    p = p[p[:, 2] > 1.66]
    return np.array([p.min(0), p.max(0)])


class Outfit:
    """man, the pose his cloth fell in, sewn and rifle pieces, and what stays of today's file"""

    def __init__(s, army):
        s.army, s.spec = army, spec(army)
        s.man = Man(body(army))
        s.L = L = s.man.lod()
        s.cut = s.spec['cut']
        s.GX, sewn = pickle.load(open(f'{army.lower()}_dress.pkl', 'rb'))
        s.bind = s.weights()
        kit_of = {'scabbard': 'scabbard', **{n: k for k, v in s.spec.get('kit_of', {}).items() for n in v}}
        s.pieces = [
            dict(
                name=k,
                p=d['p'],
                t=d['t'],
                paint=d['paint'],
                W=d['W'],
                kind=d['kind'],
                c0=d['c0'] if d.get('c0') is not None else d['p'],
                kit=d.get('kit') or kit_of.get(k),
                rides=d.get('rides', k.startswith(('board_', 'pipe_', 'btn', 'duffel_strap'))),
            )
            for k, d in sewn.items()
        ]
        one = np.eye(len(s.man.names))
        for k, (paint, p, t) in (rifles.rifle(s.spec['gun']) if s.spec['gun'] else {}).items():
            bone = s.man.names.index('bolt' if k in BOLT and 'bolt' in s.man.names else 'weapon')
            s.pieces.append(
                dict(
                    name=k,
                    p=p,
                    t=t,
                    paint='steel blade' if k == 'bay_spike' else paint,
                    W=np.tile(one[bone], (len(p), 1)),
                    kind=KIND_OF_PAINT[paint],
                    c0=p,
                    kit='bayonet' if k.startswith('bay_') else None,
                    rides=False,
                )
            )
        if body(army) != army:
            for d in s.pieces:
                d['paint'] = RENUMBERED.get(d['paint'], d['paint'])
        if 'cotton' in OWN.get(army, {}):
            for d in s.pieces:
                d['paint'] = 'cotton' if d['kind'] == 'cloth' and d['paint'] in (0, 1) else d['paint']
        s.keep = s.kept(L)
        if s.spec.get('gloves'):
            s.put_on_gloves(s.spec['gloves'])
        if s.spec.get('helmet_from'):
            s.borrow_helmet(s.spec['helmet_from'])
        s.kits = s.kit_names()
        if 'scabbard' in s.kits:
            s.spec['issue']['each'].setdefault('scabbard', 0.95)

    def weights(s):
        """the old file's two bones a point as a full row"""
        L = s.L
        W = np.zeros((len(L['points']), len(s.man.names)))
        i = np.arange(len(W))
        np.add.at(W, (i, L['part']), 1 - L['w2'])
        np.add.at(W, (i, L['part2']), L['w2'])
        return W

    def kept(s, L):
        """{piece: (triangles of the old file, kind, kit)}"""
        t = L['triangles']
        paint, z = L['paints'][t[:, 0]], L['points'][t].mean(1)[:, 2]
        head = L['part'][t[:, 0]] == s.man.names.index('head')
        eyes = np.isin(L['paints'][t], EYES).any(1)
        skin = (paint == SKIN) & ~eyes
        o = dict(face=(skin & (z > 1.44), 'face', None), hands=(skin & (z < 1.25), 'skin', None), eyes=(eyes, 'flat', None))
        if not s.spec.get('own_hats'):
            o['chin'] = (head & (paint == STRAPS), 'leather', 'helmet')
            o['helmet'] = (head & (paint == HELMET), 'helmet', 'helmet')
        return {k: (np.nonzero(m)[0], kind, kit) for k, (m, kind, kit) in o.items() if m.any()}

    def put_on_gloves(s, paint, thick=0.0018):
        """knitted gloves: his own hands a little stouter, in the wool's colour"""
        tr, _, kit = s.keep['hands']
        i = np.unique(s.L['triangles'][tr])
        s.L['points'][i] += s.L['facings'][i] * thick
        s.L['paints'][i] = paint
        s.keep['hands'] = (tr, 'wool', kit)

    def borrow_helmet(s, army):
        """an ally's or a bought helmet, set on this head"""
        m = Man(army)
        L = m.lod()
        t = L['triangles']
        paint, head = L['paints'][t[:, 0]], L['part'][t[:, 0]] == m.names.index('head')
        own, his = skull(s.man, s.L), skull(m, L)
        big = 1.02 * max(np.max((own[1] - own[0]) / (his[1] - his[0])), 1.0)
        at, to = his.mean(0), own.mean(0) + [0, 0, 0.006]
        for name, p, kind, new in (('helmet', HELMET, 'helmet', STEEL_HAT), ('chin', STRAPS, 'leather', STRAPS)):
            i, k = np.unique(t[head & (paint == p)], return_inverse=True)
            q = (L['points'][i] - at) * big + to
            s.pieces.append(
                dict(
                    name=name,
                    p=q,
                    n=L['facings'][i],
                    t=k.reshape(-1, 3)[:, ::-1],
                    paint=new,
                    W=np.tile(np.eye(len(s.man.names))[s.man.names.index('head')], (len(q), 1)),
                    kind=kind,
                    c0=q,
                    kit='helmet',
                    rides=False,
                )
            )

    def kit_names(s):
        """bit k of a man's mask is kits[k]; the rifle last: put away when he is unarmed"""
        o = ['helmet', 'cap']
        for d in s.pieces:
            if d['kit'] and d['kit'] not in o:
                o.append(d['kit'])
        return o + ['weapon'] * bool(s.spec['gun'])

    def kit_of(s, name):
        """the kit a piece belongs to, or None"""
        if name in s.keep:
            return s.keep[name][2]
        return next(d['kit'] for d in s.pieces if d['name'] == name)

    def old_pieces(s):
        """the kept pieces with their own points: for thinning; ids say which points of the file they are"""
        o = []
        for name, (tr, kind, kit) in s.keep.items():
            ids = np.unique(s.L['triangles'][tr])
            r = np.full(len(s.L['points']), -1)
            r[ids] = np.arange(len(ids))
            o.append(
                dict(
                    name=name,
                    p=s.L['points'][ids],
                    n=s.L['facings'][ids],
                    t=r[s.L['triangles'][tr]][:, ::-1],
                    W=s.bind[ids],
                    kind=kind,
                    c0=s.L['points'][ids],
                    ids=ids,
                    paint=None,
                    kit=kit,
                    rides=False,
                    tr=tr,
                )
            )
        return o
