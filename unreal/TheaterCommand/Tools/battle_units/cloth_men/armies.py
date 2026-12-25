"""What each army's rifleman wears: the cut of his clothes, his kit and how much of it is about, his rifle and hats.

The numbers are metres on the soldier file's own body (x forward, y to his right, z up); looks from regulations and
surviving kit, drawn our own way. dress.py, fit.py, levels.py and export.py all read this.
"""

BELT = (1.028, 1.082)  # where the belt holds the cloth in
PIPE = {'piping': (60, 'E6E4DA')}


def cut(**k):
    """The clothes: a jacket with a skirt to `hem` (or a blouse to the waist), trousers down to `leg_top`."""
    d = dict(
        hem=0.785,
        blouse=False,
        loose=False,  # a jumper worn outside his trousers
        neck=1.505,
        leg='boots',
        leg_top=0.452,
        full=1.0,
        collar='fold',
        tall=0.040,  # a collar that stands
        vest=None,  # his life jacket
        straps='loop',
        front=(1.462, 1.396, 1.330, 1.264, 1.198, 1.132, 0.965),
        pockets=(),
        cuff=0.056,
        patches=False,
        yoke=False,
        quilt=0,  # metres from one row of stitches to the next, where he is padded
        ease=1.0,  # how much of the cloth's own fullness is left to fall in folds
        stiff=2e-6,  # how easily it bends: ten times less for padding
        felt=False,  # boots pressed whole from felt
        sea=False,  # aboard: no mud, but grease where he wipes his hands
        knit=False,  # a jersey, not woven cloth
    )
    d.update(k)
    return d


BREAST = dict(y=0.092, z=1.318, w=0.058, h=0.066, flap=0.030, pleat=True)
HIP = dict(y=0.146, z=0.915, w=0.068, h=0.080, flap=0.036, pleat=False)

ARMIES = {
    'SOV': dict(  # (sewn before the others, by sov.py and dress_sov.py)
        name='The Soviet rifleman dressed (our own design)',
        cut=None,
        gun='mosin',
        kit_of=dict(
            roll=('roll',),
            sack=('duffel', 'duffel_tie', 'duffel_strap_l', 'duffel_strap_r'),
            cap=('cap', 'cap_turnup', 'cap_star'),
            spade=('spade_cover', 'spade_handle', 'spade_strap0.03', 'spade_strap-0.06'),
            bottle=('bottle', 'bottle_cap', 'bottle_strap_a', 'bottle_strap_b'),
            bag=('bag', 'bag_flap'),
        ),
        issue=dict(
            cap=0.22,
            one_of=[dict(share=0.52, kits=['roll']), dict(share=0.33, kits=['sack']), dict(share=0.15, kits=[])],
            each=dict(spade=0.62, bottle=0.72, bag=0.8, bayonet=0.3),
            load=['roll', 'sack'],
            own_finishes={'plain': 0, 'summer dust': 0.12, 'mud': 0.25},
        ),
    ),
    'SOV_winter': dict(
        name='The Soviet rifleman in his padded winter suit (our own design)',
        cut=cut(
            hem=0.800,
            leg='boots',
            collar='stand',
            straps=None,
            front=(1.440, 1.366, 1.292, 1.218, 1.144, 0.965),
            quilt=0.044,
            ease=0.45,
            stiff=2e-7,
            felt=True,
        ),
        gun='mosin',
        gaits='SOV',
        own_hats=True,
        gloves=13,
        hats=[dict(kind='fur', badge='star')],
        belt=dict(kind='leather', paint='straps', hw=0.0225, buckle='frame'),
        gear=['pouches2', 'duffel', 'bag', 'bottle', 'spade', 'roll'],
        paints={},
        issue=dict(
            cap=0.34,  # (here: his ear flaps let down)
            one_of=[dict(share=0.55, kits=['duffel']), dict(share=0.13, kits=['roll']), dict(share=0.32, kits=[])],
            each=dict(spade=0.6, bottle=0.6, bag=0.75, bayonet=0.35, star=0.85),
            load=['duffel', 'roll'],
            own_finishes={'red star': 0, 'red star, snow on top': 0, 'plain': 0},
        ),
    ),
    'GER': dict(
        name='The German rifleman dressed (our own design)',
        cut=cut(hem=0.790, leg='boots', leg_top=0.420, pockets=(BREAST, HIP), collar='fold', straps='board', tabs=True),
        gun='k98',
        hats=[dict(kind='sidecap', badge='disc', tilt=0.10)],
        belt=dict(kind='leather', paint='straps', hw=0.0225, buckle='plate', braces='y'),
        gear=['braces', 'pouches3', 'can', 'bag', 'bottle', 'spade', 'bayonet', 'shelter'],
        paints=PIPE,
        issue=dict(
            cap=0.24,
            one_of=[dict(share=0.55, kits=['shelter']), dict(share=0.45, kits=[])],
            each=dict(can=0.8, bag=0.8, bottle=0.72, spade=0.6, bayonet=0.25, braces=0.85),
            load=['shelter'],
            own_finishes={'plain': 0, 'road dust': 0.12, 'mud': 0.25},
        ),
    ),
    'USA': dict(
        name='The American rifleman dressed (our own design)',
        cut=cut(
            hem=0.875,
            leg='leggings',
            leg_top=0.335,
            pockets=(),
            collar='fold',
            straps='loop',
            cuff=0.045,
            front=(1.440, 1.372, 1.304, 1.236, 1.168, 1.100, 0.965),
            slash=True,
            yoke=True,
        ),
        gun='garand',
        hats=[dict(kind='cap', shape='knit', paint=1, tilt=0.02)],
        belt=dict(kind='canvas', paint='straps', hw=0.027, buckle='hook', braces='h'),
        gear=['braces', 'clips10', 'haversack', 'bottle', 'aid', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.10,
            one_of=[dict(share=0.62, kits=['haversack']), dict(share=0.18, kits=['roll']), dict(share=0.20, kits=[])],
            each=dict(bottle=0.9, aid=0.85, bayonet=0.25, braces=0.8),
            load=['haversack', 'roll'],
            own_finishes={'plain olive drab': 0, 'road dust': 0.12, 'mud': 0.25},
        ),
    ),
    'UK': dict(
        name='The British rifleman dressed (our own design)',
        cut=cut(
            blouse=True,
            hem=1.000,
            leg='anklets',
            leg_top=0.225,
            full=1.1,
            bag=0.09,
            pockets=(dict(BREAST, z=1.300),),
            collar='fold',
            straps='loop',
            front=(),
            map_pocket=True,
        ),
        gun='enfield',
        hats=[dict(kind='sidecap', badge='disc', tilt=0.26)],
        belt=dict(kind='canvas', paint='straps', hw=0.0285, buckle='hook', braces='x'),
        gear=['braces', 'pouches_big', 'smallpack', 'bottle', 'spade', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.16,
            one_of=[dict(share=0.66, kits=['smallpack']), dict(share=0.14, kits=['roll']), dict(share=0.20, kits=[])],
            each=dict(bottle=0.85, spade=0.6, bayonet=0.25, braces=0.95),
            load=['smallpack', 'roll'],
            own_finishes={'plain': 0, 'desert dust': 0.15, 'mud': 0.25},
        ),
    ),
    'FRA': dict(
        name='The French rifleman dressed (our own design)',
        cut=cut(hem=0.775, leg='puttees', leg_top=0.440, pockets=(HIP,), collar='fold', straps='loop'),
        gun='mas',
        hats=[dict(kind='sidecap', tilt=0.16)],
        belt=dict(kind='leather', paint='leather', hw=0.0225, buckle='frame', braces='y'),
        gear=['braces', 'pouches2', 'haversack2', 'bottle', 'satchel', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.16,
            one_of=[dict(share=0.50, kits=['haversack2']), dict(share=0.28, kits=['roll']), dict(share=0.22, kits=[])],
            each=dict(bottle=0.85, satchel=0.8, bayonet=0.35, braces=0.9),
            load=['haversack2', 'roll'],
            own_finishes={'plain': 0, 'road dust': 0.12, 'mud': 0.25},
        ),
    ),
    'POL': dict(
        name='The Polish rifleman dressed (our own design)',
        cut=cut(hem=0.785, leg='puttees', leg_top=0.440, pockets=(BREAST, HIP), collar='fold', straps='loop'),
        gun='k98',
        hats=[dict(kind='cap', shape='four', badge='disc', peak=0)],
        belt=dict(kind='leather', paint='leather', hw=0.0225, buckle='frame', braces='y'),
        gear=['braces', 'pouches3', 'haversack2', 'bag', 'bottle', 'spade', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.18,
            one_of=[dict(share=0.55, kits=['haversack2']), dict(share=0.25, kits=['roll']), dict(share=0.20, kits=[])],
            each=dict(bottle=0.6, bag=0.85, spade=0.6, bayonet=0.3, braces=0.9),
            load=['haversack2', 'roll'],
            own_finishes={'plain': 0, 'September dust': 0.12},
        ),
    ),
    'ITA': dict(
        name='The Italian rifleman dressed (our own design)',
        cut=cut(hem=0.780, leg='puttees', leg_top=0.445, pockets=(BREAST, HIP), collar='fold', straps='loop'),
        gun='carcano',
        hats=[dict(kind='sidecap', badge='disc', tilt=0.12)],
        belt=dict(kind='leather', paint='straps', hw=0.0225, buckle='frame', braces='y'),
        gear=['pouches2', 'satchel', 'bag', 'bottle', 'bayonet', 'roll', 'haversack2', 'packstraps'],
        paints={},
        issue=dict(
            cap=0.18,
            one_of=[dict(share=0.38, kits=['roll']), dict(share=0.32, kits=['haversack2']), dict(share=0.30, kits=[])],
            each=dict(bottle=0.8, bag=0.75, satchel=0.5, bayonet=0.35),
            load=['haversack2', 'roll'],
            own_finishes={'plain': 0, 'steppe dust': 0.12, 'Balkan mud': 0.25},
        ),
    ),
    'JAP': dict(
        name='The Japanese rifleman dressed (our own design)',
        cut=cut(hem=0.775, neck=1.490, leg='puttees', leg_top=0.432, pockets=(BREAST, HIP), collar='fold', straps=None),
        gun='arisaka',
        own_hats=True,
        hats=[dict(kind='dome', badge='star'), dict(kind='cap', shape='soft', badge='star', neck_flaps=True)],
        belt=dict(kind='leather', paint='leather', hw=0.0225, buckle='frame', braces='y'),
        gear=['pouches2', 'haversack2', 'packstraps', 'bag', 'bottle', 'spade', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.45,
            one_of=[dict(share=0.42, kits=['haversack2']), dict(share=0.30, kits=['roll']), dict(share=0.28, kits=[])],
            each=dict(bottle=0.9, bag=0.85, spade=0.35, bayonet=0.5),
            load=['haversack2', 'roll'],
            own_finishes={'yellow star': 0, 'brass star': 0},
        ),
    ),
    'CHN': dict(
        name='The Chinese rifleman dressed (our own design)',
        cut=cut(hem=0.775, neck=1.490, leg='puttees', leg_top=0.432, pockets=(BREAST, HIP), collar='fold', straps=None),
        gun='k98',
        hats=[dict(kind='cap', shape='soft', badge='disc', flapped=True)],
        helmet_from='GER',
        own_hats=True,
        belt=dict(kind='canvas', paint='straps', hw=0.0225, buckle='frame', braces='y'),
        gear=['bandolier', 'ricebag', 'bag', 'bottle', 'spade', 'bayonet', 'roll'],
        paints={},
        issue=dict(
            cap=0.58,
            one_of=[dict(share=0.45, kits=['ricebag']), dict(share=0.30, kits=['roll']), dict(share=0.25, kits=[])],
            each=dict(bottle=0.65, bag=0.65, spade=0.35, bayonet=0.25, bandolier=0.75),
            load=['ricebag', 'roll'],
            own_finishes={'sun badge': 0, 'khaki cap': 0, 'green cap': 0, 'no badge': 0},
        ),
    ),
}


# ---------------------------------------------------------------- the navies
# A sailor is cut on his own army's man (`body`: today's soldier file, whose painted clothes are the shape the cloth falls
# on, whose face, hands and helmet he keeps) and written on the bones of the plain sailor file, soldier_<ARMY>_sailor.json,
# whose poses the ships' crews move by (Battle/ShipCrewMen): export.py carries each point by the few millimetres the two
# skeletons differ. His paints are the plain file's numbers, so a crew's looks (ShipCrew::LooksOf) dress him alike.
HAT = 44
RENUMBERED = {0: 42, 1: 43}  # shirt, trousers
JUMPER = dict(blouse=True, loose=True, sea=True, hem=0.930, collar='stand', straps=None, front=(), cuff=0.050)


def sailor(name, body, vest, hat, legs, **k):
    c = dict(leg='slacks', leg_top=0.066, legs=legs, vest=vest, **{**JUMPER, **k.pop('cut', {})})
    return dict(
        name=name,
        body=body,
        cut=cut(**c),
        gun=None,
        hats=[hat, *k.pop('more_hats', [])],
        belt=k.pop('belt', None),
        gear=k.pop('gear', []),
        paints={},
        issue=dict(cap=0.5, one_of=[dict(share=1.0, kits=[])], each={}, load=[], own_finishes={}),
        **k,
    )


# legs: how far the cloth stands off his thigh, his calf and the hem (metres): dungarees hang straight, blues are bells
NAVIES = {
    'USA_sailor': sailor(
        'The American sailor in chambray, dungarees and kapok (our own design)',
        'USA',
        'kapok',
        dict(kind='white', paint=HAT, tilt=0.10, lean=0.05),
        (0.016, 0.026, 0.040),
        cut=dict(
            loose=False,
            hem=1.046,
            collar='fold',
            open=0.16,
            front=(1.440, 1.372, 1.304, 1.236, 1.168, 1.100),
            pockets=(dict(BREAST, pleat=False),),
        ),
        belt=dict(kind='canvas', paint='straps', hw=0.0165, buckle='plate', over=0.003),
        gear=['waistband'],
    ),
    'UK_sailor': sailor(
        'The British sailor in his blue jersey and lifebelt (our own design)',
        'UK',
        'lifebelt',
        dict(kind='round', paint=HAT, tilt=0.05, lean=0.03),
        (0.015, 0.030, 0.056),
        cut=dict(knit=True),
    ),
    'GER_sailor': sailor(
        'The German sailor in his pullover and life jacket (our own design)',
        'GER',
        'tubes',
        dict(kind='round', paint=HAT, wide=1.06, ribbons=True, tilt=0.05, lean=0.05),
        (0.015, 0.028, 0.050),
        cut=dict(knit=True),
    ),
    'ITA_sailor': sailor(
        'The Italian sailor in his working dress and cork jacket (our own design)',
        'ITA',
        'cork',
        dict(kind='round', paint=HAT, wide=0.97, tilt=0.06, lean=0.04),
        (0.015, 0.026, 0.044),
    ),
    'JAP_sailor': sailor(
        'The Japanese sailor in working whites and life jacket (our own design)',
        'JAP',
        'tubes',
        dict(kind='cap', shape='soft', paint=HAT, tilt=0.02, lean=0.02),
        (0.014, 0.022, 0.030),
        own_hats=True,
        more_hats=[dict(kind='dome')],
    ),
    'SOV_sailor': sailor(
        'The Soviet sailor in his flannel jumper and kapok bib (our own design)',
        'SOV',
        'bib',
        dict(kind='round', paint=HAT, wide=0.98, ribbons=True, tilt=0.08, lean=0.02),
        (0.015, 0.028, 0.050),
    ),
}

ARMIES.update(NAVIES)


def spec(army):
    return ARMIES[army]


def body(army):
    """the soldier file he is cut on"""
    return ARMIES[army].get('body', army)
