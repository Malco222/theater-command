"""A man posed and drawn with his pictures as the game draws him: weave, stitching, open sky, wear and dirt (the shader of
js/view.html is given here)."""

import pickle

import numpy as np

from man import Man, colours, paints
from scene import ground, mesh, view

PATCH = """(mat,T)=>{mat.onBeforeCompile=s=>{s.uniforms.mk={value:mat.userData.mk};s.uniforms.wv={value:mat.userData.wv};
s.fragmentShader=s.fragmentShader.replace('#include <common>','#include <common>\\nuniform sampler2D mk,wv;vec4 MK;').replace('#include <color_fragment>','#include <color_fragment>\\nMK=texture2D(mk,vNormalMapUv);float tn=MK.r*2.;vec3 pc=diffuseColor.rgb;float gy=dot(pc,vec3(.3,.55,.15));pc=mix(pc,mix(pc,vec3(gy),.45)*1.35+.022,MK.g*BLEACH);pc=mix(pc,SOIL,MK.b*DIRT);diffuseColor.rgb=pc*tn*tn;')
.replace('float roughnessFactor = roughness;','float roughnessFactor = MK.a;')
.replace('#include <normal_fragment_maps>',`vec4 Nx=texture2D(normalMap,vNormalMapUv);vec2 a=Nx.xy*2.-1.;vec4 W4=texture2D(wv,vNormalMapUv*WS);vec2 d=(W4.xy*2.-1.)*Nx.z*WA;a+=d;vec3 q0=dFdx(-vViewPosition),q1=dFdy(-vViewPosition);vec2 s0=dFdx(vNormalMapUv),s1=dFdy(vNormalMapUv);vec3 N=normal;vec3 p1=cross(q1,N),p0=cross(N,q0);vec3 TT=p1*s0.x+p0*s1.x,BB=p1*s0.y+p0*s1.y;float dt=max(dot(TT,TT),dot(BB,BB));float sc=dt==0.?0.:inversesqrt(dt);sc*=sign(dot(cross(q0,q1),N));normal=normalize(TT*(a.x*sc)+BB*(a.y*sc)+N*sqrt(max(1.-dot(a,a),.03)));`).replace(/WS/g,'WSV').replace(/WA/g,'WAV');};}"""


def patch(ws=34.0, wa=0.55, bleach=0.55, dirt=0.8, soil=(0.165, 0.125, 0.075)):
    return (
        PATCH.replace('SOIL', 'vec3(%.4f,%.4f,%.4f)' % tuple(soil))
        .replace('BLEACH', f'{bleach:.3f}')
        .replace('DIRT', f'{dirt:.3f}')
        .replace('WSV', f'{ws:.1f}')
        .replace('WAV', f'{wa:.2f}')
    )


def posed(man, p, W, GX):
    G, X = GX
    A = np.einsum('nb,bij->nij', W, G)
    c = W @ (X - np.einsum('bij,bj->bi', G, man.head))
    return np.einsum('nij,nj->ni', A, p) + c


def turned(p, n, W, GX):
    q = np.einsum('nij,nj->ni', np.einsum('nb,bij->nij', W, GX[0]), n)
    return q / np.linalg.norm(q, axis=1, keepdims=True)


def weights(e, Wo):
    if e['d'] is None:
        return Wo[e['old']['ids']][e['v']]
    return np.einsum('nk,nkj->nj', e['B'], e['d']['W'][e['d']['t'][e['T']]])[e['v']]


def two(W):
    """as the game bends him: two bones a point"""
    o = np.argsort(-W, 1)[:, :2]
    w = np.take_along_axis(W, o, 1)
    w /= w.sum(1, keepdims=True)
    R = np.zeros_like(W)
    np.put_along_axis(R, o, w, 1)
    return R


def newman(man, new, Wo, GX=None, army='SOV', stem='sov', move=None, only=None, **wear):
    L = man.lod()
    K = colours(man, army, {**L, 'shade_clean': L['shade_clean'] * 0 + 1.0, 'dirt': L['dirt'] * 0, 'dirt_wet': L['dirt_wet'] * 0})
    c = paints(army, man)
    c['piping'] = np.array([0.42, 0.10, 0.17])
    c['star'] = np.array([0.62, 0.08, 0.07])
    ms = []
    for e in new:
        if only and e['name'] not in only:
            continue
        W = two(weights(e, Wo))
        p, n = e['p2'], e['n2']
        if GX:
            p, n = posed(man, p, W, GX), turned(p, n, W, GX)
        col = K[e['old']['ids']][e['v']] if e['d'] is None else np.tile(c[e['d']['paint']], (len(p), 1))
        if move is not None:
            p = p @ move[0].T + move[1]
            n = n @ move[0].T
        ms.append(
            mesh(p, e['t2'], n, col, e['uv'], order=[0, 2, 1], mk=f'/{stem}_M.png', nmap=f'/{stem}_N.png', patch=patch(**wear))
        )
    return ms


def oldman(man, GX=None, army='SOV', move=None):
    L = man.lod()
    K = colours(man, army, L)
    p, n = L['points'], L['facings']
    if GX:
        p, n = man.skin(p, n, L['part'], L['part2'], L['w2'], GX)
    if move is not None:
        p = p @ move[0].T + move[1]
        n = n @ move[0].T
    return [mesh(p, L['triangles'], n, K)]


if __name__ == '__main__':
    man = Man('SOV')
    GX, new, Wo = pickle.load(open('sov_fit.pkl', 'rb'))
    g = ground()
    kw = dict(w=1000, h=1300)
    rest = newman(man, new, Wo)
    run = newman(man, new, Wo, GX)
    view('s1.json', rest + [g], [2.6, -0.6, 1.4], [0, 0, 0.95], fov=40, sun_from=[0.45, -0.75, 0.8], **kw)
    view('s2.json', run + [g], [2.1, 1.5, 1.5], [0, 0.0, 1.0], fov=40, sun_from=[0.45, -0.75, 0.8], **kw)
    view('s3.json', rest + [g], [-2.6, 0.5, 1.35], [0, 0, 0.95], fov=40, **kw)
