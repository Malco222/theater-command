// Turning the history dial to Anything goes in the middle of a war takes nobody's aircraft away. Found by the break-it
// playtest of 26 December 2026: every command was read there at its size of September 1939, whatever month the dial came
// to it, so America lost 4,780 of 10,548 aircraft in the month after December 1944, and nothing said so.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { airUpkeep } from '../src/campaign/air';
import { createGame } from '../src/campaign/game';
import { noScript, scriptEnded } from '../src/campaign/noscript';
import { setNoscript } from '../src/campaign/sandbox';
import { startOpen } from '../src/campaign/staff';
import { orderHistory } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const NATS = ['UK', 'GER', 'SOV', 'USA'];
const war = (stop: number, on = true): Game => { const g = startOpen(createGame(3, 'UK')); if (stop !== 3) g.flags.hist = stop; if (on) setNoscript(g, true); return g; };
/** What the air staffs keep their groups at in the month it is, read as a month's end reads it. */
const kept = (g: Game): number[] => NATS.map((nat) => { airUpkeep(g, nat); return g.airFleets.filter((f) => f.nat === nat).reduce((n, f) => n + f.est.ftr + f.est.bmr, 0); });
const at = (g: Game, turn: number): Game => { for (const t of [2, 9, 16, 24, turn]) { g.turn = t; kept(g); } return g; };

describe('the history dial turned in the middle of a war', () => {
  it('leaves every air force as large as the month found it', () => {
    const g = at(war(3), 30), before = kept(g);
    expect(orderHistory(g, 5)).toBe(true);
    expect(noScript(g)).toBe(true);
    expect(scriptEnded(g)).toBe(30);
    expect(kept(g)).toEqual(before);
    g.turn = 40;
    expect(kept(g)).toEqual(before);
  }, 300000);

  it('does the same where the switch itself is put on in a war that stands at Anything goes', () => {
    const g = at(war(5, false), 30), before = kept(g);
    setNoscript(g, true);
    expect(kept(g)).toEqual(before);
  }, 300000);

  it('changes nothing in a campaign begun there, turned away and back within one month too', () => {
    const g = at(war(5), 30), before = kept(g);
    expect(scriptEnded(g)).toBeUndefined();
    orderHistory(g, 3); orderHistory(g, 5);
    setNoscript(g, false); setNoscript(g, true);
    expect(scriptEnded(g)).toBeUndefined();
    expect(kept(g)).toEqual(before);
  }, 300000);
});
