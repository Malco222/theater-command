"""The faces of a soldier file: his head's points, facings and tint with face k on"""

import numpy as np


def face(man, L, k):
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
    return p, n, tint


def tone(man, k):
    """his skin's own tone: laid by the game, a man at a time"""
    return np.array(man.d['faces'][k]['tone'])
