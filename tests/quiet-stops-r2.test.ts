// Release 2, tc.UI.QuietMonths: the run stops only for what matters.
//
// The campaign playtest of 24 December 2026, second look, fix 1: RUN QUIET MONTHS "cures the clicking, not the
// emptiness". Ten of Greece's twelve stops were chores (a small directive newly set, a country ready to trade), and
// Britain from September 1939 pressed eight times for eight months, the first six for "Enemy aircraft came over London"
// or "Your ships fought: North Sea".
//
// 1. A raid or a sea fight that cost little does not stop the run. It is counted in one line under the stop.
// 2. The first raid of the war on his capital, a town newly damaged, a ship of the line sunk and dear losses do.
// 3. A directive stops the run once, when it is set, and never when it falls due: one left unmet costs the cabinet's
//    trust, and a town or an army is not built up in the month before. (A stop when a small one falls due was built
//    and measured first: Greece pressed 14 times where it had pressed 15.) "Spare the army" is kept by doing nothing,
//    and is only told.
// 5. An aim he let pass, with the next one laid in its place, is told and does not stop the run: it stopped a quiet
//    Greece once a year. An aim won, or set aside because a war came, still does.
// 4. A chance to trade that stands from month to month is told and does not stop the run.
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the ship list from the tree)
import { readFileSync } from 'node:fs';
import { QUIET_KEPT, QUIET_LITTLE, quietDear, quietFightsLine, quietRowClass, quietRowMark, quietRowSigns, quietRowsTold, type QuietFights, type QuietRow } from '../src/campaign/quiet';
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

  it('every directive stops the run once, when it is set, and never when it falls due; "spare the army" is only told', () => {
    // (A stop when a small directive falls due was built and measured: Greece pressed 14 times where it had pressed 15.
    // One left unmet costs the cabinet's trust, and a town or an army is not built up in a month: so it is said when set.)
    expect(QUIET_KEPT).toEqual(['spare']);
    for (const sort of ['raise', 'trade', 'build', 'agent', 'take', 'relief', 'hold']) {
      expect(quietRowSigns([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual([{ key: 'cabinet', why: 'The cabinet has set a new directive: Recruit an agent.' }]);
      expect(quietRowsTold([row('A NEW DIRECTIVE', sort)], [], names), sort).toEqual([]);
      expect(quietRowSigns([row('A DIRECTIVE IS DUE NEXT MONTH', sort, 'Recruit an agent. You have no agents.')], [], names), sort).toEqual([]);
    }
    // ('spare the army' is kept by doing nothing: it asks nothing of him, set or due)
    expect(quietRowSigns([row('A NEW DIRECTIVE', 'spare')], [], names)).toEqual([]);
    expect(quietRowsTold([row('A NEW DIRECTIVE', 'spare')], [], names)).toEqual(['The cabinet set a new directive: Recruit an agent.']);
    expect(quietRowSigns([row('A DIRECTIVE IS DUE NEXT MONTH', 'spare')], [], names)).toEqual([]);
    // Told once: what stood at the hand-over is not said again, set aside it asks nothing.
    const set = row('A NEW DIRECTIVE', 'agent');
    expect(quietRowSigns([set], [quietRowMark(set)], names)).toEqual([]);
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
    expect(presses[1].list).toContain('London was raided in October 1939: no aircraft lost, 2 shot down. Your own aircraft went out three times: 10 aircraft lost, 4 shot down. Your ships fought once in the North Sea: one ship lost, six sunk.');
  });

  it('twelve months in fewer presses than months, and no stop says only that aircraft came or ships fought', () => {
    // (twelve presses for twelve months before the fix)
    expect(presses.length).toBeLessThanOrEqual(10);
    for (const p of presses) for (const r of p.need.reasons) expect(r.why).not.toMatch(/came over|Your ships fought: |Your aircraft flew against/);
  });

  it('a directive stops the run when it is set, whether it asks for a town or for an army', () => {
    const all = presses.flatMap((p) => p.need.reasons.map((r) => r.why));
    expect(all).toContain('The cabinet has set a new directive: Take Sidi Barrani.');
    expect(all).toContain('The cabinet has set a new directive: Build up the army.');
    expect(all.join(' ')).not.toMatch(/directive is due/i);
  });
});

describe('Greece from September 1939, by the run alone', () => {
  let presses: Press[];
  beforeAll(() => { presses = run('GRE', 33); }, 600_000);

  it('no stop is a country ready to trade, an aim he let pass or a directive falling due; a directive stops it once, when set', () => {
    for (const p of presses) for (const r of p.need.reasons) expect(r.why).not.toMatch(/ready to sign|was not taken up|directive is due/i);
    expect(presses[4]).toMatchObject({ from: 'March 1940', to: 'June 1940', months: 3 });
    expect(presses[4].need.reasons.map((r) => r.why)).toEqual(['11,032 lies idle: it would pay for an artillery corps, or a market hall at Salonika.']);
    // (Eleven presses, where eight ran through two years before Quick building shipped on. That pays a small country about
    // 1,000 a month in place of 235, and a Greece that orders nothing is told that its money lies idle once it has grown
    // for three months, and again only when it has doubled. The goods nobody has bought since October 1939 and the
    // cabinet's directives, find 6 and the fifth round of 24 December 2026, stop it as they did.)
    // (The run goes on past these eleven, the two years this case was written on, to the first chance to trade: see the next case.)
    // (The eleventh stop, the cabinet's "Build up a town", goes with the war around Greece: May 1942 until four Pacific
    // rows shipped on, 26 December 2026 (harbour cities, grounded aircraft, the carriers' wait, the way overseas), March
    // 1942 since. The ten before it and the money that lies idle are as they were.)
    const two = presses.slice(0, 11);
    expect(two.map((p) => p.to)).toEqual(['November 1939', 'December 1939', 'February 1940', 'March 1940', 'June 1940', 'August 1940', 'November 1940', 'June 1941', 'July 1941', 'August 1941', 'March 1942']);
    expect(two[10].need.reasons.map((r) => r.why)).toEqual(['The cabinet has set a new directive: Build up a town.']);
    const idle = two.flatMap((p) => p.need.reasons.map((r) => r.why)).filter((w) => / lies idle: /.test(w)).map((w) => Number(w.split(' ')[0].replace(',', '')));
    expect(idle).toEqual([5167, 11032, 22761]);
    idle.slice(1).forEach((x, k) => expect(x).toBeGreaterThanOrEqual(2 * idle[k]));
    expect(presses.flatMap((p) => p.need.reasons.map((r) => r.why))).toContain('Countries at war still bid for your goods, and nothing is sold until you choose.');
  });

  it('what did not stop it is told under the next stop, each with its month', () => {
    const lines = presses.flatMap((p) => p.list);
    // (The third round's find 8, the same day: a league with a neighbour that says yes comes before one more building.)
    expect(lines).toContain("September 1940: Greece's next aim was not taken up: New research. Greece's next aim is set: A league with Yugoslavia.");
    // (The month a country is ready to sign goes with the war around Greece: April 1942 until countries under attack
    // struck back sooner, rows hitback and ownarmy shipped on, 25 December 2026, and January 1943 since. So the run goes
    // on for a third year, and the line is known by its words, whatever its month.)
    expect(lines.filter((l) => /^[A-Z][a-z]+ 19\d\d: A country was ready to sign a trade agreement, and a trading house of yours was free\.$/.test(l)).length).toBeGreaterThanOrEqual(1);
  });

  it('the list under a stop stays short', () => {
    for (const p of presses) expect(p.list.length, p.to).toBeLessThanOrEqual(8);
  });
});
