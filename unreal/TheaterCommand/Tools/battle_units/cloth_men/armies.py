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
        neck=1.505,
        leg='boots',
        leg_top=0.452,
        full=1.0,
        collar='fold',
        straps='loop',
        front=(1.462, 1.396, 1.330, 1.264, 1.198, 1.132, 0.965),
        pockets=(),
        cuff=0.056,
        patches=False,
        yoke=False,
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


def spec(army):
    return ARMIES[army]
