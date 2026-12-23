"""Meshes, ground and camera of a picture, written as the JSON that render.cjs draws."""

import json

import base64
import numpy as np

b = lambda a, t: base64.b64encode(np.ascontiguousarray(a, dtype=t).tobytes()).decode()


def T(p):
    p = np.asarray(p, float)
    return np.stack([p[..., 1], p[..., 2], -p[..., 0]], -1)


lin = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def mesh(p, t, n=None, c=None, uv=None, **k):
    # the file's triangles are wound for a left-handed frame; T flips the hand
    m = dict(p=b(T(p), 'f4'), i=b(np.asarray(t)[:, k.pop('order', [0, 1, 2])], 'u4'), **k)
    if n is not None:
        m['n'] = b(T(n), 'f4')
    if c is not None:
        m['c'] = b(lin(np.asarray(c)), 'f4')
    if uv is not None:
        m['uv'] = b(uv, 'f4')
    return m


def ground(size=60, color='#cfc8ad'):
    p = np.array([[-size, -size, 0], [size, -size, 0], [size, size, 0], [-size, size, 0.0]])
    return mesh(p, np.array([[0, 1, 2], [0, 2, 3]]), np.tile([0, 0, 1.0], (4, 1)), color=color, order=[0, 2, 1], cast=False)


def view(path, meshes, eye, at, fov=30, w=900, h=1100, **k):
    json.dump(
        dict(
            w=w,
            h=h,
            fov=fov,
            eye=T(eye).tolist(),
            at=T(at).tolist(),
            sunFrom=T(k.pop('sun_from', [-0.45, 0.75, 0.8])).tolist(),
            meshes=meshes,
            **k
        ),
        open(path, 'w'),
    )
