// The row for a town of his that enemy bombers come back to (release 2, Rules/bombed-row.ts). The second night of whole
// campaigns, 26 December 2026, find 12: raids on his capital had no row, and nothing told him that guns can be built there.
import { beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { BOMBED, bombedRow, bombedTowns } from '../unreal/TheaterCommand/Rules/bombed-row';
import { gunsAt, gunsStop } from '../src/campaign/air';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import { orderArsenal } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
let g: Game;
const id = (name: string): number => g.regions.find((r) => r.name === name)!.id;
/** Raids on a town of Germany's as the air staff's book keeps them: by whom, how many turns ago, what each broke. */
function raids(name: string, by: string[], broken: number, ago = 1): void {
  for (const n of by) g.airReports.push({ id: 900 + g.airReports.length, turn: g.turn - ago, mission: 'night', region: id(name), zone: -1, place: name, attNat: n, defNat: 'GER', att: [], def: [], lines: [], odds: 0, level: '', won: true, sky: false, hold: 0, result: '', worth: 0, city: { region: id(name), added: broken, now: 9 } } as unknown as Game['airReports'][number]);
}
beforeEach(() => {
  TC().start({ view: 'grand', human: 'GER', seed: 5 });
  g = loadGame(TC().save().text)!;
  g.nations.GER.pp = 400;
});

describe('a town the bombers come back to', () => {
  it('has a row from the third raid on: who, how much, and what a battery there would stop', () => {
    raids('Berlin', ['UK', 'FRA'], 6);
    expect(bombedRow(g)).toBeNull();
    raids('Berlin', ['UK'], 6);
    const r = bombedRow(g)!;
    expect([r.k, r.t, r.n]).toEqual([`goto:${id('Berlin')}`, 'BOMBERS KEEP HITTING BERLIN', 18]);
    expect(r.t.length).toBeLessThanOrEqual(34);
    expect(r.tip).toMatch(/^Three raids by the United Kingdom and France have put 18% of Berlin in ruins in three months\. .+ of a raid's bombs.*, for [\d,]+ and in .+\. A press shows you Berlin: order anti-aircraft guns there in BUILD\.$/);
    expect(r.tip).toContain(`${Math.round(gunsStop(gunsAt(g, id('Berlin')) + 1) * 100)}%`);
    // On the list itself, and it stops no run of quiet months.
    TC().load(saveGame(g));
    const row = (TC().view().todo as { k: string; t: string; tip: string }[]).find((x) => x.t === r.t || x.tip.includes(r.said));
    expect(row).toBeDefined();
    expect(quietRowClass({ k: r.k, t: r.t, tip: r.tip })?.key).toBeNull();
  });
  it('names the town that lost most, and the others after it', () => {
    raids('Berlin', ['UK', 'UK', 'UK'], 4); raids('Hamburg', ['UK', 'UK', 'UK'], 7);
    expect(bombedTowns(g).map((t) => t.region)).toEqual([id('Hamburg'), id('Berlin')]);
    expect(bombedRow(g)!.tip).toMatch(/ Berlin is raided as often\.$/);
  });
  it('says nothing of old raids, of scratches, without the money, or while a battery is on order', () => {
    raids('Berlin', ['UK', 'UK', 'UK'], 6, BOMBED.months + 1);
    expect(bombedTowns(g)).toEqual([]);
    raids('Hamburg', ['UK', 'UK', 'UK'], 1);
    expect(bombedTowns(g)).toEqual([]);
    raids('Berlin', ['UK', 'UK', 'UK'], 6);
    expect(bombedRow(g)).not.toBeNull();
    g.nations.GER.pp = 0;
    expect(bombedRow(g)).toBeNull();
    g.nations.GER.pp = 400;
    expect(orderArsenal(g, 'work:aa', id('Berlin'))).not.toBeNull();
    expect(bombedRow(g)).toBeNull();
  });
});
