"""The faces of a soldier file: his head's points, facings and tint with face k on"""

import numpy as np

import cloths
from man import hexrgb

GAMMA = 2.2  # (as the game makes a paint linear: LandClothChip.inl's Paint)
# Scalp and dust seen through cropped hair, laid on the file's hair colour. Its darkest is 1 in 100, and the battle
# camera's hard contrast draws anything under about 3 in 100 plain black in the shade.
CROPPED = np.array([0.034, 0.029, 0.022])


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


def tone(man, k):
    """his skin's own tone: laid by the game, a man at a time"""
    return np.array(man.d['faces'][k]['tone'])
