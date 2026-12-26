"""The paints a dressed man has beyond his army's own (Content/Data/LandBattles/armies.json)"""

from armies import body
from man import NAMES, Man, hexrgb, paints

NEW = {
    'piping': 60,
    'star': 61,
    'can': 62,
    'tabs': 63,
    'badge': 64,
    'shelter': 65,
    'enamel': 66,
    'rice': 67,
    'steelhat': 68,
    'cotton': 69,
    'steel blade': 70,
    'fur': 71,
    'felt': 72,
}
OWN = {
    'GER': dict(piping='D8D6CC', can='454A40', tabs='8E9086', badge='A9A79C', shelter='5E5B40'),
    'USA': dict(shelter='6E6A48', badge='6A5A34'),
    # (brown enamel, the field service mug of the war's middle years: the white one was a scrap of paper on every man's back)
    'UK': dict(shelter='5C5A3E', enamel='5E4330', badge='7A6A3C'),
    'FRA': dict(badge='6A5A34'),
    'POL': dict(badge='A9A79C'),
    'ITA': dict(badge='6A5A34'),
    'JAP': dict(badge='A8803A'),
    'CHN': dict(badge='C8CCD2', rice='6F7680', steelhat='4A4F47', cotton='66717D'),
}

OWN['SOV'] = dict(piping='6B1A2B', star='9E1412')
OWN['SOV_winter'] = dict(cotton='4C4E37', star='7E1712', fur='564E42', felt='5A5449')
ALL = {'steel blade': '7C8084'}  # (a drawn bayonet: brighter than the blued rifle, or it reads as an aerial)


def new_paints(army):
    if body(army) != army:  # a sailor: all the colours of the plain sailor file
        d = Man(army).d
        ids = {**{n: i for i, n in enumerate(NAMES)}, **d['new_paints']}
        return {ids[n]: (n, c) for n, c in d['colours'].items() if n in ids}
    return {NEW[k]: (k, v) for k, v in {**OWN.get(army, {}), **ALL}.items() if k in NEW}


def paint_table(army, man):
    t = paints(army, man)
    for i, (k, v) in new_paints(army).items():
        t[k] = t[i] = hexrgb(v)
    return t
