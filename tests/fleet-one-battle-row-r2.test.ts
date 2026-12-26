// The fleet's page, ENEMY FLEETS TO ATTACK: forces at sea in one sea that are reported and not identified share one row,
// because an attack there meets them all (campaign-bridge.ts fleetPage, seaplan.ts). The Pacific, 25 December 2026: the
// saved game of the picture steps pacific-war had six rows alike, "Japanese ships reported. At sea, off the Bonins."
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { fleetOptions, previewFleetAttack } from '../src/campaign/turn';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
interface Row { title: string; lines: string[]; buttons: { label: string; act: string }[] }
const rows = (id: number): Row[] => (TC().page(`fleet:${id}`) as { sections: { heading: string; rows: Row[] }[] }).sections.find((s) => s.heading === 'ENEMY FLEETS TO ATTACK')!.rows;
beforeEach(() => { TC().load(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1943-09-fleet-front.json.gz', import.meta.url))).toString()); });

describe('one battle, one row', () => {
  it('six forces reported off the Bonins are one row, which says how many they are and that an attack meets them all', () => {
    const g = loadGame(TC().save().text)!;
    const attack = fleetOptions(g, 39)!.attack!;
    expect(attack).toHaveLength(6);
    // (one sea, all six at sea there, none identified, and each plan counts the six)
    const plans = attack.map((t) => previewFleetAttack(g, 39, t)!);
    expect(new Set(plans.map((p) => `${p.where} ${p.zone}`)).size).toBe(1);
    for (const p of plans) expect([p.theirs.fleets.length, p.theirs.fleets.every((x) => x.known === 'report')]).toEqual([6, true]);
    expect(rows(39)).toHaveLength(1);
    expect(rows(39)[0].title).toBe('Japanese ships reported');
    expect(rows(39)[0].lines).toEqual(['At sea, off the Bonins.', '6 forces are reported there, the largest a fleet. An attack meets them all.', 'Their strength is not known.']);
    expect(rows(39)[0].buttons.map((b) => [b.label, b.act])).toEqual([['ATTACK', `open:fleetattack:39:${attack[0]}`]]);
  });

  it('a single force reported at sea reads as before', () => {
    expect(rows(42).map((r) => [r.title, r.lines])).toEqual([['Japanese ships reported', ['At sea, in the Luzon Sea.', 'Its strength is not known.']]]);
  });
});
