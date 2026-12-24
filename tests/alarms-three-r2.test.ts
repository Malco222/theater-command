// The red card's alarms (release 2; the campaign playtest of 24 December 2026, find 3; src/campaign/alarms.ts).
//
// "A wall of alarms for a big country": 29 rows on one card in December 1941, sorted by distance from Moscow alone, 47 of
// 123 of them with no army to send, and 16 of 41 that said "Right-click X to send it" under an even chance on the attack
// card. Now: three at most, by what is at stake, one row that counts the rest, and an army sent only from an even chance.
// homeAlarms itself, which the red band, the cabinet and the quiet run read, is as it was.
import { describe, expect, it } from 'vitest';
import { homeAlarms } from '../src/campaign/danger';
import { addCorps, atWar, createGame, ensureSupply, setWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { case: string; region: number; lines: string[]; help: number; pick: number[]; to: number; hand: string }
const TC = (globalThis as Record<string, unknown>).TC as {
  load(text: string): unknown; view(): { alarms: Row[] };
  previewAttack(ids: number[], to: number, open: boolean): { chance?: number; chanceWords?: string } | null;
};
const at = (g: Game, name: string): Region => g.byName[name];

/** The Soviet Union's own month, at war with Germany and nothing yet invaded. */
function soviet(): Game {
  const g = startOpen(createGame(7, 'SOV'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'SOV', 'GER')) setWar(g, 'SOV', 'GER');
  return g;
}
/** A German corps of so many divisions takes a province: whoever stood there is gone. */
function falls(g: Game, name: string, divs: number): Corps {
  const r = at(g, name);
  const gone = new Set([...r.units, ...(r.garr ?? [])]);
  for (const c of gone) c.dead = true;
  g.corps = g.corps.filter((c) => !gone.has(c)); // (a save would bring them back)
  r.units = []; r.garr = [];
  const c = addCorps(g, 'GER', `Test ${name}`, 'inf', divs, g.nations.GER.capital, {});
  const from = g.regions[c.reg];
  from.units.splice(from.units.indexOf(c), 1);
  c.reg = r.id; r.units.push(c); r.ctrl = 'GER'; r.since = g.turn - 1; r.prev = 'SOV';
  g.supplyDirty = true;
  return c;
}
const shown = (g: Game): Row[] => { TC.load(saveGame(g)); return TC.view().alarms; };
const rules = (g: Game) => { ensureSupply(g); return homeAlarms(g, 'SOV'); };

describe('at most three alarms, and one row for the rest', () => {
  const g = soviet();
  for (const [name, divs] of [['Latvia', 30], ['Minsk', 30], ['Vitebsk', 30], ['Polotsk', 12], ['Kiev', 30], ['Zhitomir', 12], ['Odessa', 20], ['Kaluga', 40]] as const) if (at(g, name)?.owner === 'SOV') falls(g, name, divs);
  const all = rules(g), rows = shown(g);

  it('the wall is there in the rules, and the card shows four rows', () => {
    expect(all.length).toBeGreaterThanOrEqual(6);
    expect(rows).toHaveLength(4);
    expect(rows.map((r) => r.case === 'more')).toEqual([false, false, false, true]);
    for (const r of rows.slice(0, 3)) expect(all.some((a) => a.region === r.region && a.lines[0] === r.lines[0])).toBe(true);
  });

  it('the army that can come to the capital next month stands first', () => {
    expect(rows[0].region).toBe(at(g, 'Kaluga').id);
    expect(rows[0].lines[1]).toContain('Moscow, your capital');
  });

  it('a row nobody can answer never stands before one he can act on', () => {
    const none = (r: Row): boolean => /No (other )?army of yours can/.test(r.lines[r.lines.length - 1]);
    const top = rows.slice(1, 3);
    const answered = all.filter((a) => a.help && a.region !== rows[0].region).length;
    expect(top.filter((r) => !none(r)).length).toBe(Math.min(2, answered));
  });

  it('the last row counts the rest, names the largest, picks up nobody and centres on a place of theirs', () => {
    const last = rows[3], left = all.filter((a) => !rows.slice(0, 3).some((r) => r.region === a.region));
    expect(last.lines[0]).toMatch(new RegExp(`^${left.length} more places on your home ground have the enemy in them or are in enemy hands: `));
    if (left.some((a) => a.region === at(g, 'Kiev').id)) expect(last.lines[0]).toContain('Kiev');
    expect(last).toMatchObject({ help: -1, pick: [], hand: '' });
    expect(left.some((a) => a.region === last.region)).toBe(true);
    expect(last.to).toBe(last.region);
    expect(last.lines[1]).toMatch(/^(Your best chances? among them this month: |An army of yours can march into |None of them asks for an order this month that the three above do not\.$)/);
  });
});

describe('three alarms or fewer', () => {
  it('are the rules\' own rows, nearest the capital first', () => {
    const g = soviet();
    for (const name of ['Minsk', 'Kiev', 'Latvia']) if (at(g, name).owner === 'SOV') falls(g, name, 30);
    const all = rules(g), rows = shown(g);
    expect(all.length).toBeGreaterThan(0);
    expect(all.length).toBeLessThanOrEqual(3);
    expect(rows.map((r) => r.region)).toEqual(all.map((a) => a.region));
    expect(rows.map((r) => r.lines[0])).toEqual(all.map((a) => a.lines[0]));
  });
});

describe('"send it" only from an even chance on the attack card', () => {
  it('over a range of enemy armies the row and its card agree', () => {
    let sent = 0, kept = 0, near = 0;
    for (const divs of [2, 4, 6, 8, 9, 10, 11, 12, 13, 14, 16, 20]) {
      const g = soviet();
      falls(g, 'Minsk', divs);
      const row = shown(g).find((r) => r.region === at(g, 'Minsk').id)!;
      const card = TC.previewAttack(row.pick, row.region, true);
      expect(card?.chance, `${divs}`).toBeDefined();
      if (/to send it\.$/.test(row.hand)) {
        sent++;
        expect(Math.round(card!.chance! * 100), `${divs}`).toBeGreaterThanOrEqual(50);
      } else {
        kept++;
        if (card!.chance! >= 0.3) near++;
        const words = card!.chanceWords === 'about 0%' ? 'no chance' : card!.chanceWords!;
        expect(Math.round(card!.chance! * 100), `${divs}`).toBeLessThan(50);
        expect(row.lines[row.lines.length - 1]).toContain(`in reach this month but too weak: its attack card gives ${words}. `);
        expect(row.hand).toContain(`is in hand. The attack card gives it ${words} at Minsk: `);
      }
    }
    expect(sent).toBeGreaterThan(0);
    expect(kept).toBeGreaterThan(0);
    expect(near, 'one between a third and an even chance, which was sent before').toBeGreaterThan(0);
  });
});
