// tc.Speed.StillShade (the 3D game's campaign map): a still model (UTheaterStillMesh) tells Unreal that its shape
// cannot change while it stands, so the shadows under it are kept from frame to frame and not drawn again every
// frame. That is true only because a still model's points are never changed under its proxy: the two calls that would
// (UpdateMeshSection, SetMeshSectionVisible) are forbidden on one. Were either used, its shadow would stay as it was
// while the model changed, so both halves are held here: what the proxy says, and that nobody breaks what it rests on.
// (A model made to turn, tc.Speed.MapRuns, throws no shadow, says that it changes, and has calls of its own for that.)
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const sources = (): string[] =>
  ['Campaign', 'Battle', 'Effects', 'Look']
    .flatMap((dir) => {
      try {
        return readdirSync(`${root}/${dir}`).filter((f: string) => /\.(cpp|h)$/.test(f)).map((f: string) => `${dir}/${f}`);
      } catch {
        return [];
      }
    });

describe('a still model\'s shadow is kept, and nothing changes the model behind its back', () => {
  it('the proxy says its shape stands, except where a paint moves the points or cuts the shape out', () => {
    const still = at('Campaign/TheaterStillMesh.cpp');
    const said = still.match(/bHasDeformableMesh\s*=\s*([^;]+);/g) ?? [];
    expect(said).toHaveLength(1);
    for (const flag of ['bUsesWorldPositionOffset', 'bUsesDisplacement', 'bUsesPixelDepthOffset', 'bMasked']) {
      expect(said[0]).toContain(`MaterialRelevance.${flag}`);
    }
    // (only under the switch: with it off the proxy is left saying yes, as before)
    expect(still).toMatch(/if \(bKeptShade\)\s*\{\s*bHasDeformableMesh\s*=/);
    expect(still).toMatch(/const bool bKeptShade = TheaterSpeed::StillShade\(\);/);
    expect(still.match(/new FTheaterStillProxy\(this, bKeptShade\)/g)).toHaveLength(2);
    expect(still).not.toMatch(/new FTheaterStillProxy\(this\)/);
  });

  it('the switch is read where a proxy is made, which may be off the game thread, and a change remakes every still model', () => {
    const speed = at('Campaign/TheaterSpeed.cpp');
    expect(speed).toMatch(/TEXT\("tc\.Speed\.StillShade"\), 1,/);
    expect(speed).toMatch(/bool StillShade\(\)\s*\{[^}]*CVarStillShade\.GetValueOnAnyThread\(\) != 0;\s*\}/);
    const seen = speed.slice(speed.indexOf('static int32 ShadeWas = -1;'));
    expect(seen.indexOf('ShadeNow != ShadeWas')).toBeGreaterThan(0);
    expect(seen.indexOf('UTheaterStillMesh::RemakeAll();')).toBeGreaterThan(seen.indexOf('ShadeNow != ShadeWas'));
    expect(at('Campaign/TheaterSpeed.h')).toMatch(/tc\.Speed\.StillShade\s+1 \(default/);
  });

  it('no still model is given UpdateMeshSection or SetMeshSectionVisible', () => {
    // The names still models are kept under: what UTheaterStillMesh::Make or the map's MakeStill is assigned to. A few
    // makers use a passing name that the same file also uses for plain models ("Mesh", "Made", "Sea"); those models
    // are handed on under one of the kept names or never touched again. "Twin" is looked at by itself below.
    const passing = new Set(['Mesh', 'Made', 'Sea', 'Twin']);
    const breaks: string[] = [];
    let kept = 0;
    for (const file of sources()) {
      const text = at(file);
      const names = new Set<string>();
      for (const made of text.matchAll(/([A-Za-z_][\w.]*)\s*=\s*(?:UTheaterStillMesh::Make|MakeStill)\(/g)) {
        if (!passing.has(made[1])) {
          names.add(made[1]);
        }
      }
      kept += names.size;
      for (const name of names) {
        const call = new RegExp(`(?<![\\w.])${name.replace(/\./g, '\\.')}(?:\\.Get\\(\\))?->(?:UpdateMeshSection(?:_LinearColor)?|SetMeshSectionVisible)\\(`);
        if (call.test(text)) {
          breaks.push(`${file}: ${name}`);
        }
      }
    }
    expect(kept).toBeGreaterThanOrEqual(20); // (23 on 24 December 2026: the map's ground, sea, lines and works, the pieces' camps, turf and flags)
    expect(breaks).toEqual([]);
  });

  it('a twin over the world\'s seam has its sections shown one by one only when it is a plain model', () => {
    const map = at('Campaign/CampaignMapActor.cpp');
    // (or one made to turn, tc.Speed.MapRuns, which goes by the still mesh's own ShowSection: tests/waste-map-runs.test.ts)
    expect(map).not.toMatch(/\bTwin->SetMeshSectionVisible\(/);
    const calls = [...map.matchAll(/\bUTheaterStillMesh::ShowSection\(Twin,/g)];
    expect(calls).toHaveLength(1);
    const before = map.slice(0, calls[0].index);
    const guard = before.lastIndexOf('if (!Twin->IsA<UTheaterStillMesh>() || UTheaterStillMesh::Turns(Twin))');
    expect(guard).toBeGreaterThan(0);
    // (the guard's block is still open at the call: no function has ended between them)
    expect(before.slice(guard)).not.toMatch(/\n\}\n/);
  });
});
