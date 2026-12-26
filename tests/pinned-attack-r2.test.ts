// THE ATTACK THE GUARD HIDES (the newcomer's playtest of 26 December 2026, night round). Italy stood at Salonika with three
// corps, its next aim Athens two marches on, and the province between was held by one Greek corps: 79% on the attack card.
// All three corps were the guard of Salonika, so the page of "every place your armies could take this month" did not name
// it, and whoever goes by that page stood there for good.
import { describe, expect, it } from 'vitest';
import { addCorps, computeSupply, declareWar } from '../src/campaign/game';
import { SURE, attacksNow } from '../src/campaign/goodattacks';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Page { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean }[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
/** Italy at Salonika with so many corps, and one Greek corps in Thessaly and one in Epirus. */
function salonika(corps: number): Game {
  TC().start({ human: 'ITA', view: 'grand', seed: 4, world: true, level: 'colonel', depth: 'theatre' });
  const g = war(), at = (n: string) => g.byName[n];
  declareWar(g, 'ITA', 'GRE');
  for (const c of g.corps) if (c.nat === 'GRE') c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  for (const r of g.regions) { r.units = r.units.filter((c) => !c.dead); if (r.garr) r.garr = r.garr.filter((c) => !c.dead); }
  at('Salonika').ctrl = 'ITA';
  for (let i = 0; i < corps; i++) addCorps(g, 'ITA', `Test corps ${i + 1}`, 'inf', 3, 'Salonika', {});
  for (const place of ['Thessaly', 'Epirus', 'Thrace']) addCorps(g, 'GRE', `Test guard of ${place}`, 'inf', place === 'Thessaly' ? 2 : 3, place, {});
  computeSupply(g);
  TC().load(saveGame(g));
  return war();
}

describe('an attack that would take the guard of the place it starts from', () => {
  it('stands on the page at its chance, says what it leaves behind, and is his to call', () => {
    const g = salonika(3), x = attacksNow(g).find((a) => a.at === g.byName.Thessaly.id)!;
    expect(x).toMatchObject({ what: 'attack', sure: false, post: [g.byName.Salonika.id] });
    expect(Math.round(x.chance * 100)).toBeGreaterThanOrEqual(SURE * 100);
    const row = (TC().page('moves') as Page).sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!.rows.find((r) => r.title.startsWith('Thessaly'))!;
    expect(row.lines.at(-1)).toMatch(/so it is yours to call\.$/);
    expect(row.buttons[0]).toMatchObject({ label: 'ATTACK', act: `strike:a${x.at}`, ok: true });
    // The press for all of them leaves it alone; its own button orders it.
    TC().act('strike:all', -1);
    expect(war().byName.Thessaly.ctrl).toBe('GRE');
    expect(TC().act(`strike:a${x.at}`, -1)).toMatchObject({ ok: true });
  }, 60000);
  it('with troops to spare it is an attack like any other', () => {
    const g = salonika(5), x = attacksNow(g).find((a) => a.at === g.byName.Thessaly.id)!;
    expect(x.post).toBeUndefined();
    expect(x.guard).toBeGreaterThan(0);
  }, 60000);
});
