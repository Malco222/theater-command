// Release 2, tc.UI.QuietMonths: the run stops only for what matters.
//
// The campaign playtest of 24 December 2026, second look, fix 1: RUN QUIET MONTHS "cures the clicking, not the
// emptiness". Ten of Greece's twelve stops were chores (a small directive newly set, a country ready to trade), and
// Britain from September 1939 pressed eight times for eight months, the first six for "Enemy aircraft came over London"
// or "Your ships fought: North Sea".
//
// 1. A raid or a sea fight that cost little does not stop the run. It is counted in one line under the stop.
// 2. The first raid of the war on his capital, a town newly damaged, a ship of the line sunk and dear losses do.
// 3. A directive that asks for no town is told when it is set, and stops the run in the month before it runs out.
// 4. A chance to trade that stands from month to month is told and does not stop the run.
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the ship list from the tree)
import { readFileSync } from 'node:fs';
import { QUIET_CHORES, QUIET_LITTLE, quietDear, quietFightsLine, quietRowClass, quietRowMark, quietRowSigns, quietRowsTold, type QuietFights, type QuietRow } from '../src/campaign/quiet';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Need { stop: boolean; why: string; key: string; reasons: { key: string; why: string }[]; full: boolean }
const TC = (globalThis as unknown as { TC: {
  starts: () => { level: string; depth: string; history?: string };
  start: (o: Record<string, unknown>) => unknown;
  r2Ship: (acts: string[]) => unknown;
  view: () => { date: string };
  endMonth: () => { fallen?: string };
  needsYou: () => Need;
  quietBegin: () => unknown;
  quietEnd: (cause?: string) => { line: string; list: string[]; to: string };
} }).TC;
const ship = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8') as string;
const SHIP: string[] = [];
for (const m of ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

interface Press { from: string; to: string; months: number; need: Need; list: string[] }
/** A country's war from September 1939 by RUN QUIET MONTHS alone, until so many months have passed. */
function run(human: string, months: number): Press[] {
  const door = TC.starts();
  TC.start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC.r2Ship(SHIP);
  const out: Press[] = [];
  for (let done = 0; done < months;) {
    const from = TC.view().date;
    TC.quietBegin();
    let n = 0, need: Need;
    for (;;) { const e = TC.endMonth(); n++; need = TC.needsYou(); if (need.stop || need.full || e.fallen) break; }
    const end = TC.quietEnd(need.stop ? 'need' : 'most');
    out.push({ from, to: end.to, months: n, need, list: end.list });
    done += n;
  }
  return out;
}
const none: QuietFights = { raided: [], lostHome: 0, downHome: 0, flown: 0, lostOut: 0, downOut: 0, seas: [], shipsLost: 0, shipsSunk: 0, shelled: 0 };

describe('what is little, as data', () => {
  it('twice Britain\'s dearest quiet month for a great power, a tenth of what it has for a small one, and never one loss', () => {
    expect(QUIET_LITTLE).toEqual({ aircraft: 25, ships: 4, share: 0.1, least: 2 });
    expect(quietDear('aircraft', 12, 1000)).toBe(false);
    expect(quietDear('aircraft', 24, 1000)).toBe(false);
    expect(quietDear('aircraft', 25, 1000)).toBe(true);
    expect(quietDear('aircraft', 5, 60)).toBe(false);
    expect(quietDear('aircraft', 6, 60)).toBe(true);
    expect(quietDear('ships', 3, 60)).toBe(false);
    expect(quietDear('ships', 4, 60)).toBe(true);
    expect(quietDear('ships', 2, 11)).toBe(true);
    expect(quietDear('ships', 1, 3)).toBe(false);
    expect(quietDear('aircraft', 0, 0)).toBe(false);
  });

  it('the line that counts what was skipped', () => {
    const m = (month: string, f: Partial<QuietFights> | null) => ({ month, fights: f ? { ...none, ...f } : null });
    expect(quietFightsLine([m('October 1939', {}), m('November 1939', null)])).toBe('');
    expect(quietFightsLine([
      m('October 1939', { raided: ['London'], lostHome: 6, downHome: 4, seas: ['in the North Sea'] }),
      m('November 1939', { raided: ['London', 'London'], lostHome: 8, downHome: 5 }),
      m('December 1939', { raided: ['London'], seas: ['in the North Sea'] }), m('January 1940', {}),
    ])).toBe('London was raided in three of these months: 14 aircraft lost, 9 shot down. Your ships fought twice in the North Sea: no ship lost.');
    expect(quietFightsLine([m('October 1939', { raided: ['the Ruhr', 'Hamburg'], lostHome: 1, flown: 2, downOut: 3, seas: ['in the North Sea', 'off the Azores'], shipsLost: 1, shipsSunk: 2, shelled: 1 })]))
      .toBe('The Ruhr and Hamburg were raided in October 1939: 1 aircraft lost, none shot down. Your own aircraft went out twice: no aircraft lost, 3 shot down. Your ships fought once in the North Sea and once off the Azores: one ship lost, two sunk. Your ships shelled an enemy coast once.');
  });
});

describe('the small jobs of the chief\'s list', () => {
  const names = (): boolean => false;
  const row = (t: string, sort?: string, tip = 'The war cabinet: Recruit an agent. By the end of June.'): QuietRow => ({ k: 'page:cabinet', t, tip, ...(sort ? { sort } : {}) });

  it('a directive that asks for no town is told when set and stops the run when due; one that asks for a town the other way round', () => {
    expect(QUIET_CHORES).toEqual(['raise', 'spare', 'trade', 'build', 'agent']);
    for (const sort of QUIET_CHORES) {
      expect(quietRowSigns([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual([]);
      expect(quietRowsTold([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual(['The cabinet set a new directive: Recruit an agent.']);
      const due = quietRowSigns([row('A DIRECTIVE IS DUE NEXT MONTH', sort, 'Recruit an agent. You have no agents.')], [], names);
      // ('spare the army' is kept by doing nothing: there is nothing to remind him of)
      expect(due, sort).toEqual(sort === 'spare' ? [] : [{ key: 'cabinet', why: 'A directive is due next month: Recruit an agent.' }]);
    }
    for (const sort of ['take', 'relief', 'hold']) {
      expect(quietRowSigns([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual([{ key: 'cabinet', why: 'The cabinet has set a new directive: Recruit an agent.' }]);
      expect(quietRowSigns([row('A DIRECTIVE IS DUE NEXT MONTH', sort)], [], names), sort).toEqual([]);
      expect(quietRowsTold([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual([]);
    }
    // Told once: what stood at the hand-over is not said again, set aside it asks nothing.
    const due = row('A DIRECTIVE IS DUE THIS MONTH', 'agent');
    expect(quietRowSigns([due], [quietRowMark(row('A DIRECTIVE IS DUE NEXT MONTH', 'agent'))], names)).toEqual([]);
    expect(quietRowClass(row('THE DIRECTIVE IS SET ASIDE', 'agent')).id).toBe('directive-due');
  });

  it('a country ready to trade is told once and does not stop the run; a trade route cut still does', () => {
    const house: QuietRow = { k: 'page:trade', t: 'A TRADING HOUSE STANDS IDLE', tip: '' };
    expect(quietRowSigns([house], [], names)).toEqual([]);
    expect(quietRowsTold([house], [], names)).toEqual(['A country was ready to sign a trade agreement, and a trading house of yours was free.']);
    expect(quietRowsTold([house], [quietRowMark(house)], names)).toEqual([]);
    expect(quietRowSigns([{ k: 'page:trade', t: 'A TRADE ROUTE IS CUT', tip: '' }], [], names)).toEqual([{ key: 'list', why: 'A trade route is cut.' }]);
  });
});

describe('Britain from September 1939, by the run alone', () => {
  let presses: Press[];
  beforeAll(() => { presses = run('UK', 12); }, 600_000);

  it('the first raid on London stops it, and the raids after it do not', () => {
    expect(presses[0]).toMatchObject({ months: 1, to: 'October 1939' });
    expect(presses[0].need.why).toBe('Enemy aircraft raided London, your capital, for the first time in this war.');
    for (const p of presses.slice(1)) expect(p.need.reasons.map((r) => r.why).join(' ')).not.toMatch(/London/);
  });

  it('a month of raids and a cheap fight in the North Sea is run past and counted; a battleship sunk stops it', () => {
    expect(presses[1]).toMatchObject({ from: 'October 1939', to: 'December 1939', months: 2 });
    expect(presses[1].need.why).toBe('Your ships fought in the North Sea: the German battleship Gneisenau went down.');
    expect(presses[1].list).toContain('London was raided in October 1939: no aircraft lost, 2 shot down. Your own aircraft went out three times: 11 aircraft lost, 4 shot down. Your ships fought once in the North Sea: one ship lost, six sunk.');
  });

  it('twelve months in fewer presses than months, and no stop says only that aircraft came or ships fought', () => {
    // (twelve presses for twelve months before the fix)
    expect(presses.length).toBeLessThanOrEqual(10);
    for (const p of presses) for (const r of p.need.reasons) expect(r.why).not.toMatch(/came over|Your ships fought: |Your aircraft flew against/);
  });

  it('a directive that asks for a town still stops the run when it is set', () => {
    const all = presses.flatMap((p) => p.need.reasons.map((r) => r.why));
    expect(all).toContain('The cabinet has set a new directive: Take Sidi Barrani.');
    expect(all.join(' ')).not.toContain('new directive: Build up the army');
  });
});

describe('Greece from September 1939, by the run alone', () => {
  let presses: Press[];
  beforeAll(() => { presses = run('GRE', 24); }, 600_000);

  it('no stop is a small directive newly set or a country ready to trade', () => {
    for (const p of presses) for (const r of p.need.reasons) expect(r.why).not.toMatch(/new directive|ready to sign/);
  });

  it('a small directive stops it while a month is left to do it, and is told where it was set in a month run past', () => {
    expect(presses[2]).toMatchObject({ from: 'December 1939', to: 'February 1940' });
    expect(presses[2].need.why).toBe('A directive is due next month: Build up a town.');
    const lines = presses.flatMap((p) => p.list);
    expect(lines).toContain('August 1940: The cabinet set a new directive: Recruit an agent.');
    expect(lines).toContain('July 1941: A country was ready to sign a trade agreement, and a trading house of yours was free.');
  });

  it('the list under a stop stays short', () => {
    for (const p of presses) expect(p.list.length, p.to).toBeLessThanOrEqual(8);
  });
});
