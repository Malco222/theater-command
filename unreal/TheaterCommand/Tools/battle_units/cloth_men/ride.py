"""Two bones a point, chosen over the poses he really takes, and what lies on his cloth bends as the cloth under it does"""

import itertools

import numpy as np
from scipy.spatial import cKDTree

from bake import closest
from cloth import vert_n
from look2 import posed, weights

CLIPS = (
    *('idle', 'walk', 'run', 'run_b', 'run_c', 'advance', 'advance_b', 'creep', 'flee', 'crawl', 'kneel_down', 'go_prone'),
    *('fire_stand', 'fire_kneel', 'fire_prone', 'throw_grenade', 'cower', 'sprint', 'sprint_b', 'dash', 'dash_b'),
    *('jog_loaded', 'run_tired', 'limp_l', 'die_back_a', 'die_side_b', 'stretcher_front', 'reel_walk'),
)
WHOLE = ('btn',)  # moves as one hard thing
SHEET = ('pocket', 'flap')  # its edge is sewn down into the cloth
TAPE = ('tape_',)  # goes over his shoulder in one line, whatever the cloth under it does
FAR = 0.05  # metres: further off the tunic than this a point keeps the bones it had
SHEET_OFF = 0.0016  # how far the middle of a pocket stands off
STIFF_OFF = 0.0015  # and a shoulder board, at the least, in any pose
MOST_UP = 0.009  # no piece is lifted further than this


def poses(man):
    return [man.pose(c, man.d['clips'][c]['long'] * f) for c in CLIPS if c in man.d['clips'] for f in (0.15, 0.5, 0.85)]


def fit(man, p, aim, cand, poses):
    """the best two of cand (points x k bones, -1 none) and their share, for points p to follow aim (points x poses x 3)"""
    turn, at = (np.array(x) for x in zip(*poses))
    n = len(p)
    best = np.full(n, 1e9)
    out = np.zeros((n, len(man.names)))
    has = np.zeros((n, len(man.names)), bool)
    gone = {}  # where each bone alone would take the points it may hold
    for b in np.unique(cand[cand >= 0]):
        i = np.nonzero((cand == b).any(1))[0]
        gone[b] = np.zeros((n, len(poses), 3), 'f4')
        gone[b][i] = np.einsum('sjk,nk->nsj', turn[:, b], p[i] - man.head[b]) + at[None, :, b]
        has[i, b] = True
    for a, b in itertools.combinations_with_replacement(gone, 2):
        i = np.nonzero(has[:, a] & has[:, b])[0]
        if not len(i):
            continue
        A, B = gone[a][i], gone[b][i]
        d = A - B
        w = np.clip((d * (aim[i] - B)).sum((1, 2)) / np.maximum((d * d).sum((1, 2)), 1e-9), 0, 1)
        miss = ((w[:, None, None] * A + (1 - w)[:, None, None] * B - aim[i]) ** 2).sum((1, 2))
        better = miss < best[i] - 1e-9
        j = i[better]
        best[j] = miss[better]
        out[j] = 0
        out[j, b] += 1 - w[better]
        out[j, a] += w[better]
    return out, np.sqrt(best / len(poses))


def top(W, k):
    """each point's k heaviest bones, -1 where it has no more"""
    o = np.argsort(-W, 1)[:, :k]
    return np.where(np.take_along_axis(W, o, 1) > 0.02, o, -1)


def frames(q, f):
    """each triangle's own axes: along its first side, across it, off it"""
    a, b, c = q[f[:, 0]], q[f[:, 1]], q[f[:, 2]]
    x = b - a
    n = np.cross(x, c - a)
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    x = x / (np.linalg.norm(x, axis=1, keepdims=True) + 1e-12)
    return np.stack([x, np.cross(n, x), n], 2)


class Under:
    """his tunic in every pose, and which place of it each point of a piece lies over"""

    def __init__(s, man, tunic, poses):
        s.q, s.t, s.w2 = tunic['p2'], tunic['t2'], tunic['w2']
        s.h = vert_n(s.q, s.t)
        s.tree = cKDTree(s.q)
        s.at = np.stack([posed(man, s.q, s.w2, g) for g in poses], 1).astype('f4')
        flat = s.t.ravel()
        s.inc = np.argsort(flat, kind='stable') // 3
        s.start = np.r_[0, np.cumsum(np.bincount(flat, minlength=len(s.q)))]

    def facing(s, p):
        n = s.h[s.tree.query(p, k=6)[1]].mean(1)
        return n / np.linalg.norm(n, axis=1, keepdims=True)

    def find(s, p, facing):
        """the triangle's corners and the shares of them that a point stands over"""
        c = s.tree.query(p, k=24)[1].astype(np.int64)
        k, share = closest(p, facing, s.q, s.t, s.h, c, s.start, s.inc)
        ok = k >= 0
        return s.t[np.where(ok, k, s.inc[s.start[c[:, 0]]])], np.where(ok[:, None], share, 1 / 3)

    def place(s, f, share, j):
        return np.einsum('nk,nkj->nj', share, s.at[:, j][f])


def stand_off(man, e, under, f, share, least, stiff, far, up, poses):
    """what still dips into the cloth in one pose or another stands off it by that much, eased along the piece"""
    most = np.zeros(len(e['p2']))
    for _ in range(2):
        dip = []
        for j, g in enumerate(poses):
            off = posed(man, e['p2'], e['w2'], g) - under.place(f, share, j)
            dip.append(least - (off * frames(under.at[:, j], f)[:, :, 2]).sum(1))
        lift = np.where(far, 0, np.clip(np.quantile(dip, 0.93, axis=0), 0, MOST_UP))
        by = cKDTree(e['p2']).query(e['p2'], k=min(60 if stiff else 14, len(lift)))[1]
        lift = 0.5 * lift[by].max(1) + 0.5 * lift[by].mean(1)
        e['p2'] = e['p2'] + up * lift[:, None] * 0.8
        most = np.maximum(most, lift)
    return most


def lay(man, e, under, poses, least, stiff):
    """binds a piece to the bones of the cloth beneath it; (how far off it is, how far it was lifted)"""
    p = e['p2'].copy()
    whole, sheet = e['name'].startswith(WHOLE), e['name'].startswith(SHEET)
    s = p.mean(0, keepdims=True) if whole else p
    f, share = under.find(s, e['n2'].mean(0, keepdims=True) if whole else under.facing(s))
    foot = np.einsum('nk,nkj->nj', share, under.q[f])
    R = frames(under.q, f)
    off = np.einsum('nij,ni->nj', R, s - foot)  # in the cloth's own axes
    far = np.linalg.norm(s - foot, axis=1) > FAR
    lifted = np.zeros(len(s))
    if sheet:
        lifted = np.where(off[:, 2] > 0.0002, np.clip(SHEET_OFF - off[:, 2], 0, None), 0)
        off[:, 2] += lifted
    elif not whole:
        lifted = np.where(far | stiff, 0, np.clip(least - off[:, 2], 0, None))
        off[:, 2] += lifted
        s = p = p + R[:, :, 2] * lifted[:, None]
    aim = [under.place(f, share, j) + np.einsum('nij,nj->ni', frames(under.at[:, j], f), off) for j in range(len(poses))]
    w2, miss = fit(man, s, np.stack(aim, 1), top(np.einsum('nk,nkj->nj', share, under.w2[f]), 6), poses)
    e['w2'] = np.repeat(w2, len(p), 0) if whole else np.where(far[:, None], e['w2'], w2)
    e['p2'] = p
    if not whole and not sheet:
        up = stand_off(man, e, under, f, share, STIFF_OFF if stiff else least * 0.8, stiff, far, R[:, :, 2], poses)
        lifted = np.maximum(lifted, up)
    return miss, lifted


def ride(man, new, Wo, least=0.0045, boards=True):
    """sets e['w2'] on every piece, and lifts what would sink in the cloth. boards: his shoulder straps are stiff"""
    S = poses(man)
    for e in new:
        W = weights(e, Wo)
        W = np.where(W < 1e-4, 0, W)
        W /= W.sum(1, keepdims=True)
        if (np.count_nonzero(W, 1) > 2).any():
            aim = np.stack([posed(man, e['p2'], W, g) for g in S], 1)
            W, _ = fit(man, e['p2'], aim, top(W, 5), S)
        e['w2'] = W
    under = Under(man, next(e for e in new if e['name'] == 'tunic'), S)
    was = {}
    for e in new:
        if not (e['d'] or {}).get('rides'):
            continue
        if e['name'].startswith('pipe_'):  # the piping goes where its board goes
            board, p0 = was[e['name'].replace('pipe', 'board')]
            i = cKDTree(p0).query(e['p2'])[1]
            e['p2'] = e['p2'] + (board['p2'] - p0)[i]
            e['w2'] = board['w2'][i]
            continue
        if e['name'].startswith(TAPE):
            f, share = under.find(e['p2'], under.facing(e['p2']))
            far = np.linalg.norm(e['p2'] - np.einsum('nk,nkj->nj', share, under.q[f]), axis=1) > FAR
            stand_off(man, e, under, f, share, 0.0012, False, far, frames(under.q, f)[:, :, 2], S)
            continue
        was[e['name']] = (e, e['p2'].copy())
        lay(man, e, under, S, least, boards and e['name'].startswith('board_'))
