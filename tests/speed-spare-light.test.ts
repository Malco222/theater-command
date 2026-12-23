// The 3D game leaves out a piece of lighting that Unreal works out every frame for lit smoke and lit glass
// (tc.Speed.SpareLight, TheaterSpeed.cpp), because nothing in the game reads it: every see-through material is unlit.
// One made lit later would be drawn black, so the material script is held to it here.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8');

describe('the light left out of the air is read by nothing', () => {
  it('every see-through material the game builds is unlit', () => {
    const builders = at('Tools', 'build_content.py').split(/^(?=def )/m);
    const seeThrough = builders.filter((b) => /BLEND_(TRANSLUCENT|ADDITIVE|MODULATE|ALPHA)/.test(b));
    expect(seeThrough.length).toBeGreaterThan(10);
    // (a decal is laid into the picture's own paints before any light falls on it: it reads no light of the air)
    const lit = seeThrough.filter((b) => !b.includes('MSM_UNLIT') && !b.includes('MD_DEFERRED_DECAL'));
    expect(lit.map((b) => b.slice(0, b.indexOf(':')))).toEqual([]);
  });

  it('the light is left out by its switch, and only there', () => {
    const speed = at('Source', 'TheaterCommand', 'Campaign', 'TheaterSpeed.cpp');
    expect(speed).toMatch(/TEXT\("tc\.Speed\.SpareLight"\), 1,/);
    expect(speed.match(/r\.TranslucencyLightingVolume"/g)).toHaveLength(1);
  });
});
