// A landing that never can sail, and the corps it keeps from the front (the second night of whole campaigns, 26 December
// 2026; src/campaign/waywaits.ts). Britain's war from September 1939: the plan of December 1939, Kent to Bremen, stood
// eighteen months, five corps of the British army beside it, while France fell and the corps in Languedoc asked for help.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atWar } from '../src/campaign/game';
import { marchOf } from '../src/campaign/marches';
import { plannedCrossing } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { planReserves } from '../src/campaign/reserves';
import { planSea } from '../src/campaign/seareserves';
import type { Game } from '../src/campaign/types';
import { WAYOVER } from '../src/campaign/wayoverrule';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string)
  .matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const SAVE = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/uk-1941-03-landing-never-sails.json.gz', import.meta.url))).toString() as string;
interface Row { t: string; tip: string; cls?: string }
interface Button { label: string; act: string; ok: boolean; tip: string }
const game = (): Game => loadGame(TC.save().text)!;
const rows = (): Row[] => TC.view().todo;
const keeps = (): Row | undefined => rows().find((r) => /^YOUR LANDING KEEPS/.test(r.t));
const buttons = (): Button[] => TC.page('moves').sections.flatMap((s: any) => s.rows ?? []).flatMap((r: any) => r.buttons ?? []);
const free = (): Button | undefined => buttons().find((b) => b.act === 'moves:way:free');
const load = (change?: (g: Game) => void): void => {
  TC.load(SAVE); TC.r2Ship(SHIP);
  if (change) { const g = game(); change(g); TC.load(saveGame(g)); }
};
/** The months the list has had a row for the landing. */
const stood = (n: number) => (g: Game): void => { (g.flags as Record<string, unknown>).todoStood = { landing: n }; };

describe('a landing that cannot sail', () => {
  beforeEach(() => load());

  it('is said to keep its corps idle once it has waited for months and a front wants them, and one press sends them there', () => {
    const r = keeps()!;
    expect(r.t).toBe('YOUR LANDING KEEPS 5 CORPS IDLE');
    expect(r.tip).toBe('Your landing at Bremen has waited for 16 months with five corps in Kent, and it still cannot sail. One corps holds Bremen, about three divisions. This force would have no chance against them. Meanwhile Languedoc, Poitou and Buta could use them: MOVE THE ARMY drops the plan and sends them there at one press.');
    const b = free()!;
    expect(b.label).toBe('SEND 5 CORPS TO FIGHT INSTEAD');
    expect(b.tip).toBe('Drops this plan and orders five corps from Kent to where the front wants them now: two corps to Languedoc, two corps to Poitou and one corps to Buta, by ship. You can plan the crossing again in any month.');
    // (Asking changed nothing: the plan stands, and nobody has an order.)
    const was = game(), kent = plannedCrossing(was, 'UK')!.from.id, five = was.corps.filter((c) => !c.dead && c.nat === 'UK' && c.reg === kent && marchOf(was, c) < 0).map((c) => c.id);
    expect(five.length).toBeGreaterThanOrEqual(5);
    const did = TC.act(b.act);
    expect([did.ok, did.note]).toEqual([true, 'The plan is dropped. Five corps go from Kent to Languedoc, Poitou and Buta, the last there in about two months.']);
    const g = game();
    expect(plannedCrossing(g, 'UK')).toBeNull();
    const sent = g.corps.filter((c) => five.includes(c.id) && (c.reg !== kent || marchOf(g, c) >= 0));
    expect(sent.length).toBe(5);
    expect(keeps()).toBeUndefined();
    expect(free()).toBeUndefined();
  }, 60_000);

  it('is told as before in its first months, with the button on the page all the same', () => {
    load(stood(WAYOVER.stood - 1));
    expect(keeps()).toBeUndefined();
    expect(rows().map((r) => r.t)).toContain('YOUR LANDING IS TOO WEAK');
    expect(free()?.ok).toBe(true);
  }, 60_000);

  it('is not given up for a front where only an ally fights', () => {
    // (America in October 1942: five corps in the Highlands were to go to Pskov and Kalinin, beside OBJECTIVE: AN ARMY
    // ASHORE. Here France holds every front, and Britain has only its five corps in Kent.)
    load((g) => {
      const kent = plannedCrossing(g, 'UK')!.from.id;
      for (const r of g.regions) {
        if (r.id !== kent) for (const c of [...r.units]) if (c.nat === 'UK') { r.units.splice(r.units.indexOf(c), 1); c.dead = true; }
        if (r.ctrl === 'UK' && r.nb.some((j) => atWar(g, 'UK', g.regions[j].ctrl))) r.ctrl = 'FRA';
      }
    });
    // (With no plan, MOVE THE ARMY would offer to ship them to France's fronts.)
    const g = game(), kent = plannedCrossing(g, 'UK')!.from.id;
    delete g.flags['st:aim:UK']; delete g.flags['st:quay:UK'];
    const goals = planSea(g, planReserves(g))!.goals.filter((x) => x.send.some((w) => w.c.reg === kent));
    expect(goals.some((x) => !x.own)).toBe(true);
    expect(free()).toBeUndefined();
    expect(keeps()).toBeUndefined();
  }, 60_000);

  it('counts its months on behind the row of its idle corps', () => {
    load(stood(WAYOVER.stood));
    expect(keeps()).toBeDefined();
    TC.endMonth();
    const months = (TC.save().text as string).match(/"todoStood":(\{[^}]*\})/)![1], n = JSON.parse(months) as Record<string, number>;
    // (Whichever row it has this month, alone or among the chores.)
    expect(rows().some((r) => /landing at Bremen/.test(r.tip))).toBe(true);
    expect(n.landing).toBe(WAYOVER.stood + 1);
  }, 120_000);
});
