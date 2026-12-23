"""One picture for all of him: where each texel lies on him, the finest point under it, and the open sky it sees."""

import numba as nb
import numpy as np
import trimesh


@nb.njit(cache=True)
def raster(uv, t, N):
    tid = np.full((N, N), -1, np.int32)
    bar = np.zeros((N, N, 3), np.float32)
    for k in range(len(t)):
        a, b, c = uv[t[k, 0]] * N - 0.5, uv[t[k, 1]] * N - 0.5, uv[t[k, 2]] * N - 0.5
        x0 = max(int(np.floor(min(a[0], b[0], c[0]))) - 1, 0)
        x1 = min(int(np.ceil(max(a[0], b[0], c[0]))) + 1, N - 1)
        y0 = max(int(np.floor(min(a[1], b[1], c[1]))) - 1, 0)
        y1 = min(int(np.ceil(max(a[1], b[1], c[1]))) + 1, N - 1)
        d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(d) < 1e-9:
            continue
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                w1 = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d
                w2 = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d
                w0 = 1 - w1 - w2
                m = min(w0, w1, w2)
                if m >= -1e-4 or (m > -0.6 and tid[y, x] < 0 and m * np.sqrt(abs(d)) > -1.0):
                    if tid[y, x] >= 0 and m < 0:
                        continue
                    tid[y, x] = k
                    bar[y, x, 0] = w0
                    bar[y, x, 1] = w1
                    bar[y, x, 2] = w2
    return tid, bar


@nb.njit(cache=True, parallel=True)
def closest(q, nq, p, t, n, cand, start, inc):
    """nearest place on the fine mesh among the triangles round the candidate points, facing the same way"""
    M = len(q)
    T = np.full(M, -1, np.int64)
    B = np.zeros((M, 3))
    for i in nb.prange(M):
        best = 1e9
        for c in cand[i]:
            for h in range(start[c], start[c + 1]):
                k = inc[h]
                a = p[t[k, 0]]
                b = p[t[k, 1]]
                d = p[t[k, 2]]
                ab = b - a
                ac = d - a
                f = np.cross(ab, ac)
                l = np.sqrt((f * f).sum()) + 1e-15
                if (n[t[k, 0]] * nq[i]).sum() + (n[t[k, 1]] * nq[i]).sum() < 0.3:
                    continue
                r = q[i] - a
                u = (np.cross(r, ac) * f).sum() / (l * l)
                v = (np.cross(ab, r) * f).sum() / (l * l)
                u = max(u, 0.0)
                v = max(v, 0.0)
                s = u + v
                if s > 1:
                    u /= s
                    v /= s
                e = a + u * ab + v * ac - q[i]
                dd = (e * e).sum()
                if dd < best:
                    best = dd
                    T[i] = k
                    B[i, 0] = 1 - u - v
                    B[i, 1] = u
                    B[i, 2] = v
    return T, B


def rays_ao(p, n, meshes, k=48, far=0.22, seed=0, up=0.35):
    """how open to the sky and field each point is"""
    m = trimesh.util.concatenate([trimesh.Trimesh(a, b, process=False) for a, b in meshes])
    r = np.random.default_rng(seed)
    o = np.zeros(len(p))
    s = np.zeros(len(p))
    from embreex.rtcore_scene import EmbreeScene
    from embreex.mesh_construction import TriangleMesh

    sc = EmbreeScene()
    TriangleMesh(sc, m.vertices[m.faces].astype('f4'))
    for _ in range(k):
        d = r.normal(size=p.shape)
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        d = n + d * 0.98
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        h = sc.run((p + n * 0.0015).astype('f4'), d.astype('f4'), query='DISTANCE')
        w = 1 + up * d[:, 2]
        o += w * np.where(h > far, 1, np.clip(h / far, 0, 1) ** 0.7 * 0.75)
        s += w
    return o / s
