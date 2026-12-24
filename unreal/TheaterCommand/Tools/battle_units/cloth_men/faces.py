"""The faces of a soldier file: his head's points, facings and tint with face k on"""

import numpy as np

import cloths
from man import hexrgb

GAMMA = 2.2  # (as the game makes a paint linear: LandClothChip.inl's Paint)
# Scalp and dust seen through cropped hair, laid on the file's hair colour. Its darkest is 1 in 100, and the battle
# camera's hard contrast draws anything under about 3 in 100 plain black in the shade.
CROPPED = np.array([0.034, 0.029, 0.022])
# Months in the open, laid over his skin: the sun and wind on all of it, blood near the skin of nose, ears and
# cheekbones, and the grime of a week in the line where it stays. The army's clean paint alone shone in low sun: the
# necks of men seen from behind were the brightest thing in the picture.
OUTDOORS = np.array([0.915, 0.890, 0.868])
RAW = np.array([1.05, 0.95, 0.93])
GRIME = np.array([0.70, 0.67, 0.62])


def hair_tint(man, L, k, skin):
    """(what his hair's colour is to his skin's, how much hair lies there) at each point of his head. A tint cannot make
    a paint lighter: hair fairer than the picture leaves room for is darkened whole, so that it stays fair and not pink"""
    f = man.d['faces'][k]
    colour = hexrgb(f['hair']) ** GAMMA + CROPPED
    under = np.clip(skin * np.array(f['tone']), 0, 1) ** GAMMA * cloths.HAIR_KEEPS
    ratio = colour / under
    return (ratio / max(1, ratio.max())) ** (1 / GAMMA), cloths.hair(L['points'], man)[0]


def face(man, L, k, skin=None):
    """skin: his army's skin paint, where his hair's colour is wanted in the tint"""
    p, n, tint = L['points'].copy(), L['facings'].copy(), np.ones((len(L['points']), 3))
    near = man.d['faces'][k]['near']
    at = np.array(near.get('at', []), int)
    if len(at):
        p[at] += np.array(near['move']).reshape(-1, 3)
        n[at] = np.array(near['facing']).reshape(-1, 3)
    fine = man.d.get('face_detail', {}).get('faces', {}).get(str(k), {}).get('near', {})
    at = np.array(fine.get('tint_at', []), int)
    if len(at):
        tint[at] = np.array(fine['tint']).reshape(-1, 3)
    if skin is not None:
        # (the file lays its hair on whole points, ears and all, and stops well above his nape: only his brows, stubble
        # and moustache are kept of it, and the hair goes where the picture draws it)
        x = L['points'][:, 0] - (man.head[man.names.index('head')][0] - 0.047)
        tint[(x < 0.105) & (L['points'][:, 2] > 1.605)] = 1
        colour, lies = hair_tint(man, L, k, skin)
        tint = tint + (colour - tint) * lies[:, None]
    return p, n, tint


def weathered(p, man, k):
    """what the weather and the dirt leave of his skin's colour at the points p of his standing body, man k: his hair,
    which has its own colour, is left as it is"""
    o = man.head[man.names.index('head')]
    x, y, z = p[:, 0] - (o[0] - 0.047), np.abs(p[:, 1]), p[:, 2]
    own = np.random.default_rng(900 + k)
    much, seed = 0.62 + 0.55 * own.random(), 700 + 10 * k
    near = lambda *at, r: np.exp(-(((x - at[0]) ** 2 + (y - at[1]) ** 2 + (z - at[2]) ** 2) / r**2))
    head = z > 1.44
    raw = head * np.clip(near(0.125, 0.0, 1.628, r=0.022) + near(0.098, 0.042, 1.625, r=0.026) + near(0.045, 0.078, 1.632, r=0.028), 0, 1)
    # (dirt lies in the folds of the neck, along the jaw, under the eyes and beside the nose, and all over the hands)
    lies = np.where(
        head,
        0.14
        + 0.38 * cloths.st(1.590, 1.545, z)
        + 0.30 * cloths.st(0.055, 0.015, x) * cloths.st(1.64, 1.60, z)
        + 0.30 * near(0.105, 0.032, 1.645, r=0.016)
        + 0.25 * near(0.105, 0.020, 1.612, r=0.018),
        0.42,
    )
    blots = 1 + 0.85 * cloths.fbm(p * [1, 1, 0.6], 0.034, 2, seed) + 0.45 * cloths.noise(p, 0.009, seed + 5)
    g = np.clip(lies * much * blots, 0, 1)[:, None]
    skin = OUTDOORS * (1 + (RAW - 1) * raw[:, None] * own.uniform(0.4, 1.0)) * (1 + (GRIME - 1) * g)
    # (on a darker man all of this shows less)
    skin = 1 + (skin - 1) * np.interp(tone(man, k).mean(), [0.62, 1.0], [0.35, 1.0])
    hair = cloths.hair(p, man)[0][:, None] * head[:, None]
    return skin + (1 - skin) * hair


def tone(man, k):
    """his skin's own tone: laid by the game, a man at a time"""
    return np.array(man.d['faces'][k]['tone'])
