// tc.Speed.TightFilm (the 3D game's battles on land, at sea and in the air): a near piece of filmed fire, smoke, water, burst
// or debris cut to the shape of what its picture shows, so the Mac's graphics chip does not work out its empty edges. In a
// sea battle's thickest smoke that is 7 layers over the screen in place of 11, and the picture is the same to one step of
// 255. It ships OFF until the Mac has timed it. That a cut piece lies on the whole one and loses nothing that showed is held
// by Tools/film_cuts (g++ and clang++, and the sheets under each piece); held here: off by default, turned only between two
// Draws, the old way whole behind it, both of the kit's ways to the mesh told the new places, and a table that fits the kit.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const speed = read('Source/TheaterCommand/Campaign/TheaterSpeed.cpp');
const kit = read('Source/TheaterCommand/Effects/BattleEffects.cpp');
const core = read('Source/TheaterCommand/Effects/TheaterFxCore.cpp');
const tight = read('Source/TheaterCommand/Effects/TheaterFxTight.inl');
const cuts = read('Source/TheaterCommand/Effects/TheaterFxCuts.inl');
const part = (text: string, from: string): string => {
  const at = text.indexOf(from);
  expect(at).toBeGreaterThan(-1);
  return text.slice(at, text.indexOf('\n}\n', at));
};

describe('filmed pieces cut to what their pictures show', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarTightFilm\(\s*TEXT\("tc\.Speed\.TightFilm"\), 0,/);
    expect(read('Source/TheaterCommand/Release2Ship.cpp')).not.toContain('tc.Speed.TightFilm');
    expect(read('Source/TheaterCommand/Effects/TheaterFxCore.h')).toMatch(/bool bTightFilm = false;/);
  });

  it('is turned on the game thread, between two Draws of the kit', () => {
    const at = kit.indexOf('Core.SetTightFilm(');
    expect(kit.lastIndexOf('Core.SetTightFilm(')).toBe(at);
    const ahead = kit.indexOf('bool FBattleEffects::Ahead(');
    expect(at).toBeGreaterThan(ahead);
    expect(at).toBeLessThan(kit.indexOf('\n}\n', ahead));
  });

  it('touches a frame only after it is laid, and only with the switch on and a film to show', () => {
    expect(core.match(/Tighten\(Slot, Eye\)/g)).toHaveLength(1);
    expect(core).toMatch(/LastDrawn = Slot;\s*if \(bTightFilm && HasFilm\(\)\)\s*\{\s*Tighten\(Slot, Eye\);\s*\}\s*return Slot;/);
    expect(core).toContain('#include "Effects/TheaterFxTight.inl"');
  });

  it('tells both ways to the mesh where each point lies in its picture', () => {
    // (the mesh by sections, and the frame handed over whole)
    expect(part(kit, 'void FBattleEffects::SendSection(')).toContain('FillSpots(Section) ? CutSpots : TArray<FVector2D>()');
    expect(part(kit, 'bool FBattleEffects::FillSpots(')).toContain('CutSpots = FilmSpots;');
    expect(part(kit, 'void FBattleEffects::FillFrame(')).toMatch(/Film\[0\] = CutAt \? .* : Spots\[Point\];/);
    // (a section that held cut pieces is given the usual places again once the switch is off)
    expect(part(kit, 'bool FBattleEffects::FillSpots(')).toMatch(/!bCut && !CutSections\[Section\]/);
  });

  it('has a corner for each point of a piece\'s rim, and a table of that many ways a picture', () => {
    const ways = Number(/constexpr int Ways = (\d+);/.exec(tight)?.[1]);
    const sides = Number(/"puff_sides": (\d+)/.exec(read('Content/Effects/battle-fx.json'))?.[1]);
    expect(ways).toBe(sides); // (with fewer points than ways no piece is cut, and nothing says so)
    expect(read('Tools/film_cuts/make_cuts.py')).toContain(`WAYS = ${ways}\n`);
    const rows = cuts.match(/"[0-9a-f]+"/g) ?? [];
    expect(rows.length).toBeGreaterThan(1000);
    expect(rows.every((row: string) => row.length === 3 * ways + 2)).toBe(true);
  });

  it('has its proof beside it, on both compilers, for land, air and sea', () => {
    const run = read('Tools/film_cuts/run.sh');
    expect(run).toContain('for BATTLE in land air sea');
    expect(run).toContain('g++ clang++');
    expect(run).toContain('make_cuts.py" --check');
    expect(run).toContain('check_cuts.py');
  });
});
