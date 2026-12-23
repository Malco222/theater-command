import sys, pickle, time; sys.path.insert(0, '.')
import numpy as np, bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
import stage as G
from mesh import *
kit = pickle.load(open('/home/user/look/kit.pkl', 'rb'))
G.put(kit); G.materials()
import os
TEX = os.environ.get("TEX")
for n in ("skinA","skinB"): G.skin(n, TEX) if TEX else G.pbr(n, "5a5941", 0.38, 0.0)
G.sky(0.8, 40, -60, 3.5)
G.cycles(900, 506, 16, 5)
V = {"q": ((17, -15, 7), (1, 0, .3), 40), "nose": ((12.5, -4.5, 1.6), (6.5, 0, .3), 55), "chin": ((12, -3.0, -2.2), (6.8, 0, -.2), 50), "cock": ((9.0, -4.0, 3.2), (4.6, 0, 1.2), 55),
     "eng": ((8.6, -1.6, 1.0), (4.6, -4.4, -.05), 42), "waist": ((-4.2, -5.5, 1.6), (-5.0, 0, .2), 50), "tail": ((-18.5, -4, 2.0), (-12.6, 0, .6), 60), "under": ((4, -11, -7), (0, -1, -.4), 40),
     "corner": ((9.2, -3.4, 1.35), (5.3, -.6, 1.05), 70), "nose2": ((13.4, -5.2, 1.3), (5.6, -.4, .45), 60), "flap": ((1.6, -8.6, 2.6), (3.9, -6.1, .5), 60), "te": ((-3.6, -4.2, 1.0), (-1.9, -1.4, -.1), 60), "gunner": ((-4.9, -4.0, .7), (-5.3, -.5, .15), 70), "ball": ((-1.2, -3.2, -2.2), (-2.82, 0, -1.3), 55), "tailgun": ((-17.0, -2.4, 1.2), (-13.0, 0, .5), 60),
     "upper": ((6.2, -3.5, 3.6), (3, 0, 1.7), 55), "turbo": ((1.0, -7.5, -3.0), (2.4, -4.6, -.3), 45), "side": ((-3, -40, 1), (-3, 0, 1), 60), "front": ((30, 4, 1.5), (0, 0, .6), 42)}
for v in (sys.argv[1:] or V):
    c = G.camera(*V[v]); t = time.time(); G.shoot(f'/home/user/look/{'paint' if TEX else 'clay'}-{v}.jpg')
