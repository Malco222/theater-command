import sys, time; sys.path.insert(0, '.')
import numpy as np, bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
from mesh import *; import airframe as A, details as D
kit = Kit(); t=time.time()
A.fuselage(kit); A.clear_nose(kit); A.wings(kit); A.tail(kit); A.engines_skin(kit); print('airframe', time.time()-t)
D.everything(kit)
n={}
for p in kit.pieces: n[p.name.split('.')[0]]=n.get(p.name.split('.')[0],0)+len(p.T); assert not np.isnan(p.P).any() and not np.isnan(p.N).any(), p.name
print(time.time()-t, sum(n.values()), n)
import pickle; pickle.dump(kit, open('/home/user/look/kit.pkl.part', 'wb')); import os; os.replace('/home/user/look/kit.pkl.part', '/home/user/look/kit.pkl')
