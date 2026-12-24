// tc.Speed.KeepShade (the 3D game's land battles): the field's standing trees and hedges keep their shadows while
// vehicles knock some of them down, because their copies are told to say nothing of a change
// (EShadowCacheInvalidationBehavior::Static, LandBattle.cpp LayThings) and the one that falls has its shadow wiped by
// hand (WipeShade, LandBattleTopple.cpp). Whoever moves or hides a standing copy anywhere else would leave its shadow on
// the ground, so that is held here.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle';
const at = (file: string): string => readFileSync(`${battle}/${file}`, 'utf8');
const sources = (): string[] => readdirSync(battle).filter((f: string) => f.endsWith('.cpp'));

describe('the woods keep their shadows when one tree falls', () => {
  it('the field\'s standing copies are changed in one place only, and there the shadow is wiped first', () => {
    const users = sources().filter((f) => /\bToppleStanding\b/.test(at(f)));
    // (the opening's shelf reads them, to hang a fallen copy of each kind: through a pointer it cannot change them by)
    expect(users).toEqual(['LandBattleTopple.cpp', 'LandBattleWarm.cpp']);
    const warm = at('LandBattleWarm.cpp');
    expect(warm.match(/\bToppleStanding\b/g)).toHaveLength(1);
    expect(warm).toMatch(/for \(const TWeakObjectPtr<UInstancedStaticMeshComponent>& Standing : ToppleStanding\)\s*\{\s*WarmCopy\(Standing\.Get\(\), true\);\s*\}/);
    expect(warm).toContain('bool ALandBattle::WarmCopy(const UInstancedStaticMeshComponent* Like, bool bFelled)');
    const topple = at('LandBattleTopple.cpp');
    expect(topple.match(/Standing->UpdateInstanceTransform\(/g)).toHaveLength(1);
    const raise = topple.slice(topple.indexOf('void ALandBattle::RaiseFelled('));
    expect(raise.indexOf('WipeShade(')).toBeGreaterThan(0);
    expect(raise.indexOf('WipeShade(')).toBeLessThan(raise.indexOf('Standing->UpdateInstanceTransform('));
  });

  it('nothing reaches them by the list of the field\'s things either', () => {
    // (that list is kept so that Unreal does not throw them away, and is only added to)
    const uses = sources().flatMap((f) => at(f).match(/\bThingCopies\b[^;\n]*/g) ?? []);
    expect(uses.length).toBeGreaterThan(0);
    expect(uses.filter((u) => !/^ThingCopies\.Add\(/.test(u))).toEqual([]);
  });

  it('they are told to say nothing before they enter the field, and only with the switch and the knocking down on', () => {
    const land = at('LandBattle.cpp');
    const lay = land.slice(land.indexOf('NewObject<UHierarchicalInstancedStaticMeshComponent>(this, FName(*Name))'));
    const said = lay.indexOf('Copies->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;');
    expect(said).toBeGreaterThan(0);
    expect(said).toBeLessThan(lay.indexOf('Copies->RegisterComponent();'));
    expect(lay.slice(0, said)).toMatch(/if \(bKnockDown && bKeepShade && !bClutter\)\s*\{\s*$/);
  });
});
