#!/usr/bin/env python3
"""
A ship's hull plates turned to look outward (22 December 2026).

The hull is laid as rings of points, and each plate was told which way to look by the middle of the rings nearest to it.
Near a raked, flared bow the nearest ring's middle lies outside the plate, so those plates (a third of the bow of every
ship but the submarines, some under the counter too) were turned inward: the game draws a plate from its face only, so
from abeam one looked in through the bow and out at the sea beyond. Here the plates of the shell are walked from one to
the next over the edges they share: neighbours must go round a shared edge in opposite ways, so all of the shell faces
one way, and most of it, never wrong amidships, says which. The turned plates' points take new facings, and so do those
beside them, whose smooth shading had leaned on a wrong neighbour.

The American ships wear two paints, and the bow's plates above the line are in the upper one: left inward they were a hole
from the anchors to the stem, for the game does not draw them and shipfine.py had cleared some away as buried in her.

    python3 turnout.py <model.json> [more models]      mends finished files where they lie, every form in them
    python3 turnout.py --look <model.json> [more]      only says what is wrong

shipfine.py's finish() does the same to a raw model before anything is measured on it.
"""
import json
import os
import sys

import numpy as np

SHELL = ("hull", "hull.side", "boot", "antifoul")
BAND = ("upper",)                               # the pale band along the top of a hull in two paints; much else wears it too
CREASE = 38.0                                   # degrees: plates that meet more sharply keep an edge between them


def _unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def wrong_plates(P, T, shell, long, band=None):
    """Which of the faces T look inward: a bool for each. `shell`: which are of her shell; `long`: her length; `band`: which
    of the shell's plates belong to it only where they join the rest of it (a gun platform's edge in the same paint does not)."""
    turn = np.zeros(len(T), bool)
    at = np.flatnonzero(shell)
    if not len(at):
        return turn
    _, place = np.unique(np.round(P * 1000.0).astype(np.int64), axis=0, return_inverse=True)
    W = place.ravel()[T[at]]
    # each edge of each plate, by its two places, and which way round the plate goes along it
    a, b = W.ravel(), np.roll(W, -1, axis=1).ravel()
    face = np.repeat(np.arange(len(at)), 3)
    ok = a != b
    a, b, face = a[ok], b[ok], face[ok]
    key = np.minimum(a, b) * (int(W.max()) + 1) + np.maximum(a, b)
    order = np.argsort(key, kind="stable")
    key, face, up = key[order], face[order], (a < b)[order]
    first = np.flatnonzero(np.r_[True, key[1:] != key[:-1]])
    count = np.diff(np.r_[first, len(key)])
    beside = [[] for _ in at]
    for i in first[count == 2]:                 # (an edge three plates meet on says nothing)
        f, g = int(face[i]), int(face[i + 1])
        same = up[i] == up[i + 1]
        beside[f].append((g, same))
        beside[g].append((f, same))
    e = P[T[at]]
    n = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]) / 2.0
    mid = e.mean(1)
    seen, flip = np.zeros(len(at), bool), np.zeros(len(at), bool)
    for start in range(len(at)):
        if seen[start]:
            continue
        seen[start] = True
        piece, k = [start], 0
        while k < len(piece):
            f = piece[k]
            k += 1
            for g, same in beside[f]:
                if not seen[g]:
                    seen[g] = True
                    flip[g] = flip[f] != same
                    piece.append(g)
        q = np.array(piece)
        if np.ptp(mid[q, 0]) < 0.2 * long or (band is not None and band[at[q]].all()):   # (a pipe, a rail or a patch painted as her hull: as it was)
            flip[q] = False
            continue
        # which of the two ways is out: the way most of her plating already looks
        area = np.linalg.norm(n[q], axis=1)
        out = area[~flip[q]].sum() - area[flip[q]].sum()
        if out < 0:
            flip[q] = ~flip[q]
    turn[at] = flip
    return turn


def turned(P, N, T, turn, shell):
    """The mesh with those plates turned: (T, more), where `more` is (which old point each new one is a copy of, their
    facings), to be put after the old points; T names them."""
    T = T.copy()
    T[turn] = T[turn][:, ::-1]
    _, place = np.unique(np.round(P * 1000.0).astype(np.int64), axis=0, return_inverse=True)
    place = place.ravel()
    touched = np.zeros(place.max() + 1, bool)
    touched[place[T[turn]].ravel()] = True
    at = np.flatnonzero(shell & touched[place[T]].any(1))
    e = P[T]
    n = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
    way = _unit(n)
    round_ = {}
    for f in np.flatnonzero(shell):
        for c in place[T[f]]:
            if touched[c]:
                round_.setdefault(int(c), []).append(int(f))
    least = np.cos(np.radians(CREASE))
    made, like, facing = {}, [], []
    base = len(P)
    for f in at:
        for j in range(3):
            v, c = int(T[f, j]), int(place[T[f, j]])
            if not touched[c]:
                continue
            by = np.array(round_[c])
            by = by[way[by] @ way[f] >= least]
            m = _unit(n[by].sum(0))
            key = (v, *np.round(m * 100.0).astype(int).tolist())
            if key not in made:
                made[key] = base + len(like)
                like.append(v)
                facing.append(m)
            T[f, j] = made[key]
    return T, (np.array(like, np.int64), np.array(facing).reshape(-1, 3))


def mend(z, paint_names, long, look=False):
    """One mesh of a file (points, facings, paints, triangles and what else each point carries), mended where it lies.
    Returns (plates turned, their area in square metres)."""
    P = np.array(z["points"], float).reshape(-1, 3)
    N = np.array(z["facings"], float).reshape(-1, 3)
    T = np.array(z["triangles"], np.int64).reshape(-1, 3)
    names = np.array(paint_names)
    paint = names[np.array(z["paints"])[T[:, 0]]]
    band = np.isin(paint, BAND)
    shell = np.isin(paint, SHELL) | band
    turn = wrong_plates(P, T, shell, long, band)
    e = P[T[turn]]
    area = float(np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1).sum() / 2.0) if turn.any() else 0.0
    if turn.any() and not look:
        n = len(P)
        T, (like, facing) = turned(P, N, T, turn, shell)
        used = np.unique(T)
        to = np.full(n + len(like), -1, np.int64)
        to[used] = np.arange(len(used))
        frm = np.r_[np.arange(n), like][used]
        N = np.r_[N, np.round(facing, 3)][used]
        z["triangles"] = to[T].ravel().tolist()
        for k, v in list(z.items()):
            if k == "triangles" or not isinstance(v, list):
                continue
            if k == "facings":
                z[k] = N.ravel().tolist()
            elif len(v) == 3 * n:
                z[k] = [v[3 * i + j] for i in frm.tolist() for j in range(3)]
            elif len(v) == n:
                z[k] = [v[i] for i in frm.tolist()]
    return int(turn.sum()), area


def main(argv):
    look = "--look" in argv
    for path in [a for a in argv if not a.startswith("--")]:
        with open(path) as f:
            text = f.read()
        D = json.loads(text)
        said = []
        for form in ("near", "mid", "far"):
            if isinstance(D.get(form), dict) and D[form].get("triangles"):
                x = D[form]["points"][0::3]
                said.append("%s %d plates, %.0f m2" % ((form,) + mend(D[form], D["paint_names"], D.get("length") or max(x) - min(x), look)))
        print("%-20s %s" % (os.path.basename(path), "; ".join(said)), flush=True)
        if not look:
            with open(path + ".tmp", "w") as f:
                json.dump(D, f, separators=(",", ":"))
                f.write("\n" if text.endswith("\n") else "")
            os.replace(path + ".tmp", path)


if __name__ == "__main__":
    main(sys.argv[1:])
