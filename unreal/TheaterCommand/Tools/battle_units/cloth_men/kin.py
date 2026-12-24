"""Men of an army who carry something else: its machine gunner, sergeant, rocket team, radio man, and its men in another
climate's colours. Each has a file of his own, of a man a little taller or shorter: here the army's dressed man is moved
onto his bones, his own weapon taken from his file, and he shares the army's pictures.

python3 kin.py NAME [folder] reads Cloth/soldier_<ARMY>.json (export.py) and writes Cloth/soldier_<NAME>.json.
"""

import json
import sys

import numpy as np
from scipy.spatial import cKDTree

from man import NAMES, PROJECT, Man
from arms import Patches, closed, outward
from outfit import EYES
from export import ALWAYS, put, short

BADGE = 17
PROUD = 0.0045  # metres a sewn badge stands off the cloth
COLUMNS = dict(A=12, B=8, C=4)
NEAR = 0.08  # the sleeve round a badge
TUNIC, TROUSERS = 0, 1
HELD = ('weapon', 'bolt', 'bipod', 'whip_1', 'whip_2', 'whip_3', 'whip_4')
SIZE = dict(A='near', B='near', C='mid', D='far')
FAR_WEAR = (1.0, 0.0, 0.3, 0.5)  # tone, bleach, dirt, roughness where there is no picture
STEEL, WOOD, LEATHER, STRAPS, PACK = (NAMES.index(n) for n in ('steel', 'wood', 'leather', 'straps', 'pack'))
# of: the dressed man he is made from, where that is not his army's rifleman; own: what of his old file goes with him
# beside his weapon (paint, bone); without: the army's kit he leaves behind; gun: he keeps the army's rifle; badge: he wears
# a sergeant's stripes; hung: the bone whose pieces lay on the old body and now go over his clothes
KIN = {
    'USA_bar': dict(name='The American automatic rifleman'),
    'USA_nco': dict(name='The American squad leader', badge=True),
    'USA_bazooka': dict(name='The American rocket gunner', own=((LEATHER, 'thigh_r'),), hung='thigh_r'),  # (his pistol)
    'USA_loader': dict(
        name="The American rocket gunner's loader", own=((PACK, 'chest'), (18, 'bolt')), without=('haversack', 'roll')
    ),
    'USA_radio': dict(
        name='The American radio man', own=((19, 'chest'), (STEEL, 'chest'), (LEATHER, 'chest')), without=('haversack', 'roll')
    ),
    'GER_lmg': dict(name='The German machine gunner (MG 42)', without=('shelter',)),
    'GER_lmg34': dict(name='The German machine gunner (MG 34)', without=('shelter',)),
    'CHN_lmg': dict(name='The Chinese machine gunner (ZB vz. 26)'),
    'FRA_lmg': dict(name='The French machine gunner (FM 24/29)'),
    'ITA_lmg': dict(name='The Italian machine gunner (Breda 30)'),
    'ITA_desert': dict(name='The Italian rifleman in his desert dress', gun=True),
    'ITA_desert_lmg': dict(name='The Italian machine gunner in his desert dress (Breda 30)', of='ITA_desert'),
    'JAP_lmg': dict(name='The Japanese machine gunner (Type 96)'),
    'POL_lmg': dict(name='The Polish machine gunner (Browning wz. 1928)'),
    'SOV_lmg': dict(name='The Soviet machine gunner (DP)', without=('sack',)),
    'SOV_winter_lmg': dict(name='The Soviet machine gunner in his winter dress (DP)', of='SOV_winter', without=('duffel',)),
    'UK_lmg': dict(name='The British machine gunner (Bren)'),
}


def moved(old, new, p, part, part2, w2):
    """points of the one man on the other's bones: each bone carries its own flesh, a little longer or shorter"""
    long = new.d['high'] / old.d['high'] if new.d['high'] < 2.5 else 1.0
    to = np.array([new.head[new.names.index(n)] for n in old.names])
    at = lambda b: to[b] + (p - old.head[b]) * long
    return at(part) * (1 - w2[:, None]) + at(part2) * w2[:, None]


def pick(q, keep):
    """the triangles whose points are all kept, and the kept points' new numbers"""
    t = np.array(q['triangles']).reshape(-1, 3)
    t = t[keep[t].all(1)]
    ids = np.unique(t)
    to = np.full(len(keep), -1)
    to[ids] = np.arange(len(ids))
    return ids, to[t]


# A sergeant's sleeve from the top down: (how wide each band is, whether it is a stripe); the stripes over the wide one are
# chevrons, those under it a rocker
BANDS = ((0.003, 0), (0.009, 1), (0.0035, 0), (0.009, 1), (0.0035, 0), (0.009, 1), (0.014, 0), (0.009, 1), (0.003, 0))
WIDE = 0.076


def badge(columns):
    """his stripes flat: (across, up) in metres round the middle, whether a stripe, triangles"""
    u = np.linspace(-1, 1, columns + 1)
    edge = np.r_[0, np.cumsum([w for w, _ in BANDS])]
    bend = np.clip((np.arange(len(edge)) - 5) / 2, 0, 1)[:, None]  # 0 a chevron's edge, 1 a rocker's
    v = -edge[:, None] + (1 - bend) * -0.026 * abs(u) + bend * (-0.026 + 0.022 * u**2)
    v -= (v.max() + v.min()) / 2
    at, stripe, tri = [], [], []
    for k, (_, on) in enumerate(BANDS):
        for row in (k, k + 1):
            at.append(np.stack([u * WIDE / 2, v[row]], 1))
            stripe += [on] * (columns + 1)
        a = np.arange(columns) + 2 * k * (columns + 1)
        b = a + columns + 1
        tri += [np.stack([a, b, a + 1], 1), np.stack([a + 1, b, b + 1], 1)]
    return np.concatenate(at), np.array(stripe, bool), np.concatenate(tri)


def sewn(o, p, up, columns):
    """his badge on the sleeve he has now, a side at a time. p: where the old one lay; up: along that arm"""
    way = np.linalg.svd(p - p.mean(0), full_matrices=False)[2][2]  # (across the badge)
    way = way * np.sign(way[1] * p[0, 1])
    up = up - way * (up @ way)
    up /= np.linalg.norm(up)
    flat, stripe, tri = badge(columns)
    q = p.mean(0) + flat[:, :1] * np.cross(up, way) + flat[:, 1:] * up
    t = o['triangles'][(o['paint'][o['triangles']] == TUNIC).all(1)]
    t = t[cKDTree(p).query(o['at'][t].mean(1))[0] < NEAR]
    a, b, c = (o['at'][t[:, k]] for k in range(3))
    w = np.linalg.solve(np.stack([b - a, c - a, np.broadcast_to(way, a.shape)], 2)[None], (q[:, None] - a)[..., None])[..., 0]
    hit = (w[..., 0] > -0.01) & (w[..., 1] > -0.01) & (w[..., 0] + w[..., 1] < 1.01)
    out = np.where(hit, -w[..., 2], -np.inf)
    k = out.argmax(1)
    far = out[np.arange(len(k)), k]
    far = np.where(np.isfinite(far), far, np.median(far[np.isfinite(far)]))
    n = o['facing'][t[k]].mean(1)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    bary = np.clip(np.stack([1 - w[..., 0] - w[..., 1], w[..., 0], w[..., 1]], 2)[np.arange(len(k)), k], 0, 1)
    bones = np.zeros((len(k), o['part'].max() + 1))
    for j in range(3):  # (it bends as the cloth just under it does)
        i = t[k, j]
        np.add.at(bones, (np.arange(len(k)), o['part'][i]), bary[:, j] * (1 - o['w2'][i]))
        np.add.at(bones, (np.arange(len(k)), o['part2'][i]), bary[:, j] * o['w2'][i])
    part = np.argsort(-bones, 1)[:, :2]
    most = np.take_along_axis(bones, part, 1)
    if (
        np.cross(q[tri[:, 1]] - q[tri[:, 0]], q[tri[:, 2]] - q[tri[:, 0]]) @ way
    ).sum() > 0:  # (the files wind their triangles inwards)
        tri = tri[:, ::-1]
    return dict(
        at=q + way * (far + PROUD)[:, None],
        facing=n,
        part=part[:, 0],
        part2=part[:, 1],
        w2=most[:, 1] / most.sum(1),
        paint=np.where(stripe, STRAPS, BADGE),
        triangles=tri,
    )


def hung(o, lot):
    """a piece that hung on the bare old body, moved out over the clothes he has now"""
    cloth = np.nonzero(np.isin(o['paint'], (TUNIC, TROUSERS)))[0]
    _, i = cKDTree(o['at'][cloth]).query(lot['at'])
    n = o['facing'][cloth[i]]
    way = n.mean(0) * [1, 1, 0]
    way /= np.linalg.norm(way)
    return dict(lot, at=lot['at'] + way * (0.004 - np.quantile((lot['at'] - o['at'][cloth[i]]) @ way, 0.12)))


class Kin:
    def __init__(s, name, folder):
        s.name, s.k = name, KIN[name]
        s.army = s.k.get('of', name.split('_')[0])
        s.d = json.load(open(f'{folder}/soldier_{s.army}.json'))
        s.old, s.man = Man(s.army), Man(name)
        s.bone = np.array([s.man.names.index(n) for n in s.old.names])
        s.bakelite = s.man.d.get('new_paints', {}).get('bakelite')
        s.gone = [] if s.k.get('gun') else ['weapon', 'bayonet', 'scabbard', *s.k.get('without', ())]

    def like(s, paint):
        """the paint of the army's picture that his own paint is laid in: wood in wood, canvas in canvas, the rest in steel"""
        return {WOOD: WOOD, s.bakelite: WOOD, LEATHER: LEATHER, STRAPS: STRAPS, PACK: PACK, BADGE: STRAPS}.get(paint, STEEL)

    def armys(s, q):
        """the army's dressed man on his bones, without what he leaves behind"""
        kit, part, part2, w2 = (np.array(q[k]) for k in ('kit', 'part', 'part2', 'w2'))
        ids, tri = pick(q, ~np.isin(kit, [s.d['kits'].index(k) for k in s.gone if k in s.d['kits']]))
        at = moved(s.old, s.man, np.array(q['at']).reshape(-1, 3), part, part2, w2)
        o = dict(
            at=at,
            facing=np.array(q['facing']).reshape(-1, 3),
            part=s.bone[part],
            part2=s.bone[part2],
            w2=w2,
            paint=np.array(q['paint']),
            kit=kit,
            kind=np.array(q['kind']),
        )
        for k, n in (('uv', 2), ('tint', 3), ('mul', 4)):
            if k in q:
                o[k] = np.array(q[k]).reshape(-1, n)
        return dict({k: v[ids] for k, v in o.items()}, triangles=tri)

    def his_own(s, size):
        """his weapon and what else of his old file goes with him"""
        L = s.man.lod(SIZE[size])
        part = np.array([s.man.names[i] for i in L['part']])
        held = np.isin(part, HELD) & (not s.k.get('gun'))
        for paint, bone in s.k.get('own', ()):
            held |= (L['paints'] == paint) & (part == bone)
        i, t = pick(L, held)
        if not len(i):
            return None
        o = {
            a: L[b][i]
            for a, b in dict(
                at='points', facing='facings', part='part', part2='part2', w2='w2', paint='paints', shade='shade_clean'
            ).items()
        }
        t = outward(o['at'], o['facing'], t)
        gun = np.isin(part[i], ('weapon', 'bolt', 'bipod'))
        return dict(o, kit=np.where(gun, s.d['kits'].index('weapon'), ALWAYS), triangles=np.concatenate([t, closed(o['at'], t)]))

    def badges(s, o, size):
        """his stripes, on both sleeves"""
        L = s.man.lod()
        was = L['points'][L['paints'] == BADGE]
        for side in 'lr':
            arm, elbow = (s.man.head[s.man.names.index(f'{b}arm_{side}')] for b in ('upper', 'lower'))
            q = sewn(o, was[was[:, 1] * arm[1] > 0], arm - elbow, COLUMNS[size])
            yield dict(q, kit=np.full(len(q['at']), ALWAYS), shade=np.ones(len(q['at'])))

    def join(s, o, q, more):
        """o with one piece more, laid in the army's picture q"""
        n = len(more['at'])
        more = dict(
            more, triangles=more['triangles'] + len(o['at']), kind=np.isin(more['paint'], (STRAPS, PACK, BADGE)).astype(int)
        )
        if 'uv' in o:
            patches, like, uv = Patches(q), np.array([s.like(x) for x in more['paint']]), np.zeros((n, 2))
            for x in set(like.tolist()):
                for bone in set(more['part'][like == x].tolist()):
                    k = (like == x) & (more['part'] == bone)
                    uv[k] = patches.lay(more['at'][k], more['facing'][k], next(p for p in (x, STEEL, TUNIC) if p in patches.of))
            more['uv'] = uv
        if 'mul' in o:
            more['mul'] = np.tile(FAR_WEAR, (n, 1))
        o.setdefault('tint', np.ones((len(o['at']), 3)))
        more['tint'] = np.repeat(more['shade'][:, None], 3, 1)
        return {k: np.concatenate([o[k], more[k]]) for k in o}

    def level(s, size):
        q = s.d['levels'][size]
        o = s.armys(q)
        n = len(o['at'])
        own = s.his_own(size)
        if own and s.k.get('hung'):
            k = own['part'] == s.man.names.index(s.k['hung'])
            own['at'][k] = hung(o, dict(at=own['at'][k]))['at']
        lots = ([own] if own else []) + (list(s.badges(o, size)) if s.k.get('badge') and size in COLUMNS else [])
        for more in lots:
            o = s.join(o, q, more)
        out = put(o, list(o))
        if 'head' in q:
            h = q['head']
            part, part2, w2 = (np.array(h[k]) for k in ('part', 'part2', 'w2'))
            out['head'] = dict(
                h,
                part=short(s.bone[part], 0),
                part2=short(s.bone[part2], 0),
                faces=[
                    dict(f, at=short(moved(s.old, s.man, np.array(f['at']).reshape(-1, 3), part, part2, w2), 4))
                    for f in h['faces']
                ],
            )
        print(s.name, size, len(o['at']), 'points', len(o['triangles']), 'triangles,', len(o['at']) - n, 'points his own')
        return out

    def gaits(s):
        """(clips, paces): his own by the gaits tool, or the army's where he stands and holds as they do"""
        try:
            g = json.load(open(f'gaits/soldier_{s.name}.gaits.json'))
            return g['clips'], g['pace_add']
        except FileNotFoundError:
            if s.k.get('gun') and np.allclose(s.old.head, s.man.head):
                return s.d['clips'], s.d['pace']
            print(s.name, 'has no gaits of his own')
            return {}, {c: v for c, v in s.d['pace'].items() if c in s.man.d['clips']}

    def write(s, folder):
        d = dict(
            s.d,
            name=s.k['name'] + ' dressed (our own design)',
            army=s.name,
            about=s.d['about'] + f' This one: Tools/battle_units/cloth_men/kin.py, from soldier_{s.name}.json.',
        )
        own = {str(i): dict(name=n, rgb=s.man.d['colours'][n]) for n, i in s.man.d.get('new_paints', {}).items() if i not in EYES}
        d['new_paints'] = {**s.d['new_paints'], **own}
        d['levels'] = {size: s.level(size) for size in s.d['levels']}
        i = s.d['issue']
        d['issue'] = dict(
            i,
            each={k: v for k, v in i['each'].items() if k not in s.gone},
            load=[k for k in i['load'] if k not in s.gone],
            one_of=[dict(c, kits=[k for k in c['kits'] if k not in s.gone]) for c in i['one_of']],
        )
        gun = s.his_own('A')
        if gun and not s.k.get('gun'):
            p = gun['at'][gun['part'] == s.man.names.index('weapon')]
            d['muzzle'] = short(p[p[:, 0] > p[:, 0].max() - 0.004].mean(0), 4)
        d['clips'], d['pace'] = s.gaits()
        with open(f'{folder}/soldier_{s.name}.json', 'w') as f:
            json.dump(d, f, separators=(',', ':'))


if __name__ == '__main__':
    folder = sys.argv[2] if len(sys.argv) > 2 else PROJECT + '/Content/Models/Soldiers/Cloth'
    Kin(sys.argv[1], folder).write(folder)
