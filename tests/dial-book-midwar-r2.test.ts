// The history dial turned toward history in the middle of a war takes nobody's aircraft away. Found by the break-it
// playtest of 26 December 2026: a led Japan of June 1945, turned from History's shape to Close to history, had 2,000 of
// its 7,800 aircraft struck off the month after (America 277, Britain 98), nothing shot down and no word: the far side's
// commands whose falls are the record's own moves (far-air.json 'byBook') were read at the record's figure of that
// month, and every date that had passed while no book was kept was taken at once. Since then the month the book was
// taken up is kept (history.ts bookFrom), a command keeps what it stood at over the record's figure in that month, and
// the record's rows count from that month on. A campaign begun at such a stop reads as it did.
// The same playtest, later that night: a Japan led by a person at Close to history still lost 500 aircraft at month 59
// and 940 at month 65 by the record's dates. A country a person leads is not moved by the calendar at any stop: its
// commands keep the most the record has given them. The staffs' commands are read as above.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import farAir from '../data/campaign/far-air.json';
import { airUpkeep } from '../src/campaign/air';
import { createGame } from '../src/campaign/game';
import { bookFrom, setStop, stopOf } from '../src/campaign/history';
import { startOpen } from '../src/campaign/staff';
import { orderHistory } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Row = { nat: string; name: string; est: [number, number, number][]; byBook?: boolean };
const ROWS = (farAir as unknown as { air: { fleets: Row[] } }).air.fleets;
const NATS = ['JAP', 'USA', 'UK'];
/** A grand campaign on the whole world at a stop of the dial, as a new one starts there: Argentina's quiet seat unless told, so that the three are the staffs'. */
const war = (stop: number, human: string | null = 'ARG'): Game => { const g = startOpen(createGame(3, human)); if (stop !== 3) setStop(g, stop, true); return g; };
/** What the air staffs keep their groups at in the month it is, read as a month's end reads it. */
const kept = (g: Game): number[] => NATS.map((nat) => { airUpkeep(g, nat); return g.airFleets.filter((f) => f.nat === nat).reduce((n, f) => n + f.est.ftr + f.est.bmr, 0); });
/** The same war walked by hand to a month, the staffs reading their rows on the way as the months would have had them. */
const at = (g: Game, turn: number): Game => { for (const t of [2, 12, 28, 34, 44, 55, 60, 64, turn]) if (t <= turn) { g.turn = t; kept(g); } return g; };

describe('the history dial turned toward history in the middle of a war', () => {
  it('the far side has commands the record lowers by its dates, Japan\'s among them', () => {
    const falls = ROWS.filter((r) => r.byBook && r.est.some((x, i) => i > 0 && x[1] + x[2] < r.est[i - 1][1] + r.est[i - 1][2]));
    expect(falls.filter((r) => r.nat === 'JAP').length).toBeGreaterThanOrEqual(8);
  });

  it('a war at History\'s shape keeps more than the record does by June 1945, and keeps it when the dial comes to Close to history', () => {
    const loose = at(war(3), 70), before = kept(loose);
    const strict = kept(at(war(2), 70));
    // (What the fault took: the difference between the two readings, Japan's above all.)
    expect(before[0]).toBeGreaterThan(strict[0] + 100);
    expect(orderHistory(loose, 2)).toBe(true);
    expect([stopOf(loose), bookFrom(loose)]).toEqual([2, 70]);
    expect(kept(loose)).toEqual(before);
  }, 300000);

  it('from that month on the record\'s rows count: a later row moves a command by what it adds or takes, no more', () => {
    const g = at(war(3), 60), before = kept(g);
    orderHistory(g, 2);
    expect(kept(g)).toEqual(before);
    const strictThen = kept(at(war(2), 60)), strictLater = kept(at(war(2), 66));
    g.turn = 64; kept(g); g.turn = 66;
    const later = kept(g);
    // (Japan's record falls between months 60 and 66: the 2nd Air Fleet and the 4th Air Army are stood down. The turned
    // war falls with it and stays above the record by what it had over it in the month the book was taken up.)
    expect(strictLater[0]).toBeLessThan(strictThen[0]);
    expect(later[0]).toBeLessThan(before[0]);
    // (By as much as the record itself moves in those months, for each of the three: 600 fewer for Japan, more for America and Britain.)
    for (let i = 0; i < NATS.length; i++) expect(later[i] - before[i], NATS[i]).toBe(strictLater[i] - strictThen[i]);
    expect(strictLater[0] - strictThen[0]).toBe(-600);
  }, 300000);

  it('a campaign begun at a stop that keeps the book reads as it did, turned between the two such stops too', () => {
    const g = at(war(2), 70), before = kept(g);
    expect(bookFrom(g)).toBeUndefined();
    orderHistory(g, 1);
    expect(bookFrom(g)).toBeUndefined();
    expect(kept(g)).toEqual(kept(at(war(1), 70)));
    orderHistory(g, 2);
    expect(kept(g)).toEqual(before);
  }, 300000);

  it('a country a person leads keeps the most the record gave it at the stops that keep the book too: no aircraft leave by the calendar', () => {
    // (Japan led, America and Britain the staffs': Japan stands where History's shape has it, the other two at the record's figure.)
    const loose = kept(at(war(3, 'JAP'), 70));
    for (const stop of [1, 2]) {
      const led = kept(at(war(stop, 'JAP'), 70)), staff = kept(at(war(stop), 70));
      expect(led[0], `stop ${stop}`).toBe(loose[0]);
      expect(led[0]).toBeGreaterThan(staff[0] + 100);
      expect([led[1], led[2]]).toEqual([staff[1], staff[2]]);
    }
    // And month by month through the record's falls of 1944 and 1945 a led Japan's far commands never shrink.
    const g = war(2, 'JAP');
    let last = 0;
    for (const t of [44, 55, 58, 59, 60, 64, 65, 66]) { g.turn = t; const now = kept(g)[0]; expect(now, `month ${t}`).toBeGreaterThanOrEqual(last); last = now; }
  }, 300000);

  it('turned away from the book again, the month is forgotten and the commands stand at the most the record gave them', () => {
    const g = at(war(3), 70), before = kept(g);
    orderHistory(g, 2); orderHistory(g, 4);
    expect(bookFrom(g)).toBeUndefined();
    expect('hist:book' in g.flags).toBe(false);
    expect(kept(g)).toEqual(before);
  }, 300000);
});
