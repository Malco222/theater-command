"""Every size of an army's man bound to his bones, two a point: python3 weigh.py ARMY writes <army>_levels.pkl"""

import pickle
import sys

from armies import ARMIES, body
from faces import face
from outfit import SKIN, Outfit, gaits
from ride import ride
from settle import CROWN, DROP, FLAT, bury, hang, over, sew_down, snug, tuck, under_hats


def main(army):
    low = army.lower()
    o = Outfit(army)
    o.man.d['clips'].update(gaits(army)['clips'])
    levels = {'A': pickle.load(open(low + '_fit.pkl', 'rb'))}
    for made in pickle.load(open(low + '_low.pkl', 'rb')).values():
        for e in made:
            e['name'] = e['name'].split('#')[0]
            levels.setdefault(e['level'], []).append(e)
    stiff = army == 'SOV' or ARMIES[army]['cut']['straps'] == 'board'  # (a strap of cloth bends with his shoulder)
    for pieces in levels.values():
        ride(o.man, pieces, o.bind, boards=stiff)
        for e in pieces:
            if e['d'] is not None:
                e['d'] = {k: e['d'][k] for k in ('name', 'paint', 't', 'ids', 'kind', 'kit') if k in e['d']}
    print(army, 'trousers through the tunic: %.3f of the hidden points, now %.3f' % tuck(o.man, levels))
    bury(levels)
    bury(levels, 'gaiters', 'trousers')
    if not stiff:
        sew_down(levels)
    over(levels, ('satchel_strap', 'can_strap'))
    hang(levels, 'scabbard', 'tunic', 'trousers', drop=DROP)
    for kind in ('spade_', 'shovel_'):
        hang(levels, kind, 'tunic', 'trousers', 'scabbard')
    hang(levels, 'bottle', 'tunic', 'trousers')
    under_hats(levels, CROWN if body(army) == army else FLAT)
    near = o.L['paints'] == SKIN
    snug(levels, [(p[near], n[near]) for p, n, _ in (face(o.man, o.L, k) for k in range(len(o.man.d['faces'])))])
    pickle.dump(levels, open(low + '_levels.pkl', 'wb'))
    print(army, {k: (sum(len(e['p2']) for e in v), sum(len(e['t2']) for e in v)) for k, v in levels.items()})


if __name__ == '__main__':
    main(sys.argv[1])
