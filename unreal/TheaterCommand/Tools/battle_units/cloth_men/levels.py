"""The dressed man for farther off: made again from the fine one at three smaller sizes, each with its own pictures"""

import pickle
import sys
import time

import fit
import numpy as np
import xatlas
from PIL import Image

from cloth import vert_n
from fit import DENS, Fit, WANT, flatter, near_on, one
from outfit import Outfit, budget, round_piece


class Low(Fit):
    def __init__(s, o, fine, A, levels):
        s.o = o
        s.man = o.man
        s.army = o.army
        s.L = o.L
        s.A = A
        s.wants = levels
        s.old = []
        s.P = [(lv, budget(d['name'])['ABCD'.index(lv)], d) for lv in levels for d in fine if budget(d['name'])['ABCD'.index(lv)]]

    def low(s):
        s.new = []
        t0 = time.time()
        for lv, n, d in s.P:
            WANT[d['name']] = n
            q, T, nn, hn = one(d)
            if 'n' in d:
                hn = d['n']
            s.new.append(dict(d=d, p=q, t=T, n=nn, hn=hn, kind=d['kind'], name=d['name'] + '#' + lv, level=lv))
        print('few', round(time.time() - t0, 1), flush=True)
        sh = []
        for e in s.new:
            if s.flat(e):
                e['T'], e['B'] = near_on(e['p'], e['n'], e['d'], e['hn'])
                z = 0.012
                sh.append(
                    (
                        np.array([[0, 0, 0], [z, 0, 0], [z, z, 0], [0, z, 0.0]]),
                        np.array([[0, 1, 2], [0, 2, 3]]),
                        np.tile([0, 0, 1.0], (4, 1)),
                    )
                )
                continue
            e['T'], e['B'] = near_on(e['p'], e['n'], e['d'], e['hn'])
            k = DENS[e['kind']] * (1.0 if e['level'] != 'D' else 0.6)
            q = flatter(e, e['d']['c0']) if e['name'].split('#')[0] in ('tunic', 'trousers', 'boots') else e['p']
            sh.append((q * k, e['t'], vert_n(q, e['t']) if q is not e['p'] else e['n']))
        print('found', round(time.time() - t0, 1), flush=True)
        at = unwrap(sh)
        print(
            {lv: sum(len(e['t']) for e in s.new if e['level'] == lv) for lv in s.wants},
            'cut',
            at.width,
            at.height,
            'charts',
            at.chart_count,
            'sheets',
            at.atlas_count,
            round(time.time() - t0, 1),
        )
        for i, e in enumerate(s.new):
            if s.flat(e):
                _, _, uv = at.get_mesh(i)
                u = np.array(uv, float) * [at.width / max(at.width, at.height), at.height / max(at.width, at.height)]
                e['cell'] = (u.min(0), u.max(0))
                e['v'] = np.arange(len(e['p']))
                e['t2'] = e['t']
                e['uv'] = np.tile(u.mean(0), (len(e['p']), 1))
                e['p2'], e['n2'] = e['p'], e['n']
                continue
            v, T, uv = at.get_mesh(i)
            v = v.astype(int)
            e['v'] = v
            e['t2'] = T.astype(int)
            e['uv'] = np.array(uv, float) * [at.width / max(at.width, at.height), at.height / max(at.width, at.height)]
            e['p2'] = e['p'][v]
            e['n2'] = e['n'][v]
        print({lv: sum(len(e['p2']) for e in s.new if e['level'] == lv) for lv in s.wants}, 'points')

    def flat(s, e):
        return e['level'] == 'C' and not round_piece(e['name'].split('#')[0])

    def fill(s, mean):
        """a small plain piece far off: one even patch of what it is on the average"""
        for e in s.new:
            if 'cell' in e:
                a, b = np.floor(e['cell'][0] * fit.N - 2).astype(int).clip(0), np.ceil(e['cell'][1] * fit.N + 2).astype(int)
                v = mean[e['name'].split('#')[0]]
                s.N[a[1] : b[1], a[0] : b[0]] = [0.5, 0.5, 0, 0.8]
                s.M[a[1] : b[1], a[0] : b[0]] = v


def samples(new, M, k=1):
    """what is painted where, piece by piece: places on the fine man, and his picture there"""
    o = {}
    r = np.random.default_rng(5)
    H = M.shape[0]
    for e in new:
        p, t, uv = e['p2'], e['t2'], e['uv']
        a = np.linalg.norm(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]), axis=1)
        n = int(np.clip(a.sum() / 2 / 0.00004, 200, 20000))
        i = r.choice(len(t), n, p=a / a.sum())
        b = r.dirichlet([1, 1, 1], n)
        q = np.einsum('nk,nkj->nj', b, p[t[i]])
        u = (np.einsum('nk,nkj->nj', b, uv[t[i]]) * H).astype(int).clip(0, H - 1)
        v = M[u[:, 1], u[:, 0]]
        k = e['name'].split('#')[0]
        o[k] = (np.r_[o[k][0], q], np.r_[o[k][1], v]) if k in o else (q, v)
    return o


def coarse(p, t, n):
    """a shape kept from afar, whatever its seams: used where the careful way cannot go so low"""
    import meshoptimizer as mo

    o = np.zeros(t.size, np.uint32)
    k = mo.simplify_sloppy(o, t.astype(np.uint32).ravel(), p.astype(np.float32), target_index_count=n * 3, target_error=0.2)
    k = o[:k].reshape(-1, 3).astype(int)
    u, i = np.unique(k, return_inverse=True)
    return p[u], i.reshape(-1, 3)


def farthest(items, S):
    """the man as a dash of colour: no picture, each corner its own shade"""
    from scipy.spatial import cKDTree

    out = []
    for d in items:
        n = budget(d['name'])[3]
        if not n:
            continue
        WANT[d['name']] = n
        q, T, nn, hn = one(d)
        if len(T) > 1.4 * n and n > 20:
            q, T = coarse(q, T, n)
            nn = vert_n(q, T)
        k, b = near_on(q, nn, d, d['n'] if 'n' in d else hn)
        g = np.einsum('nk,nkj->nj', b, (d['n'] if 'n' in d else hn)[d['t'][k]])
        g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-9
        P, V = S[d['name']]
        w, i = cKDTree(P).query(q, k=min(120, len(P)))
        f = np.exp(-((w / 0.05) ** 2)) + 1e-6
        v = np.einsum('nk,nkj->nj', f / f.sum(1, keepdims=True), V[i])
        out.append(
            dict(
                d=d,
                p=q,
                t=T,
                n=g,
                p2=q,
                n2=g,
                t2=T,
                v=np.arange(len(q)),
                T=k,
                B=b,
                kind=d['kind'],
                name=d['name'] + '#D',
                level='D',
                uv=np.zeros((len(q), 2)),
                mul=v,
            )
        )
    return out


def unwrap(parts):
    at = xatlas.Atlas()
    for p, t, n in parts:
        at.add_mesh(p.astype('f4'), t.astype('u4'), n.astype('f4'))
    co = xatlas.ChartOptions()
    co.max_cost = 8.0 if fit.N > 512 else 24.0
    co.max_iterations = 2 if fit.N > 512 else 5
    co.normal_seam_weight = 0.6
    co.normal_deviation_weight = 1.2 if fit.N > 512 else 0.5
    co.straightness_weight = 3.0 if fit.N > 512 else 1.0
    po = xatlas.PackOptions()
    po.padding = 2
    po.resolution = fit.N
    po.bilinear = True
    po.create_image = False
    at.generate(co, po)
    return at


if __name__ == '__main__':
    army = sys.argv[1]
    low = army.lower()
    t0 = time.time()
    o = Outfit(army)
    f = Fit(o)
    items = o.pieces + o.old_pieces()
    f.new = [
        dict(d=d, p=d['p'], t=d['t'], n=d.get('n'), hn=d['n'] if 'n' in d else vert_n(d['p'], d['t']), name=d['name'])
        for d in items
    ]
    A = f.sky()
    A = {e['name']: A[i] for i, e in enumerate(f.new)}
    print('sky', round(time.time() - t0, 1))
    res = {}
    fineM = np.asarray(Image.open(low + '_M.png')).astype(float) / 255
    S = samples(pickle.load(open(low + '_fit.pkl', 'rb')), fineM)
    mean = {k: v[1].mean(0) for k, v in S.items()}
    for lv, N in (('B', 1024), ('C', 512)):
        fit.N = N
        g = Low(o, items, A, lv)
        g.low()
        g.bake(N)
        g.fill(mean)
        g.save(f'{low}_{lv.lower()}')
        if lv == 'C':
            g.new += farthest(items, S)
        for e in g.new:
            e['d'] = {k: e['d'][k] for k in ('name', 'paint', 'W', 't', 'ids', 'kind', 'kit', 'rides') if k in e['d']}
            e.pop('hn', None)
        res[lv] = g.new
    pickle.dump(res, open(low + '_low.pkl', 'wb'))
    print('all', round(time.time() - t0, 1))
