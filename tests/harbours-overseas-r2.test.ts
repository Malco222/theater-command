// A beach without a harbour, on the page of the way to an enemy overseas (release 2, row wayover; src/campaign/wayover.ts
// NoHarbour, Rules/moves-way.ts). The second playtest of late wars, 26 December 2026: five corps put ashore on twelve
// such beaches in saved wars were all gone within three months, beaten or out of supplies; where they landed at a
// harbour eleven forces of eighteen still stood there whole. The page and the staff behind it knew no difference.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, setWar } from '../src/campaign/game';
import { planCrossing } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { starves, waysOver, type WayOver } from '../src/campaign/wayover';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { landingRow, wayHalf } from '../unreal/TheaterCommand/Rules/moves-way';

/** America beside Britain against a Germany that holds the west of Europe, with five corps in Cornwall and a clear look at the coast. */
function america(forts: Record<string, number> = {}): Game {
  const g = startOpen(createGame(7, 'USA'));
  for (let i = 0; !humanUp(g) && i < 400; i++) stepAI(g);
  beginHuman(g);
  g.flags.wayover = 1;
  for (const r of g.regions) if (['FRA', 'BEL', 'NED', 'LUX', 'DEN'].includes(r.ctrl) && !r.overseas) { r.ctrl = 'GER'; for (const u of r.units) u.dead = true; r.units = []; }
  for (const n of ['USA', 'UK']) { g.nations[n].align = 'allies'; if (!atWar(g, n, 'GER')) setWar(g, n, 'GER'); }
  g.nations.USA.sealift = 6;
  for (let i = 0; i < 5; i++) addCorps(g, 'USA', `Corps ${i} in Britain`, 'inf', 6, g.byName.Cornwall.id, {});
  for (const [at, n] of Object.entries(forts)) for (let i = 0; i < n; i++) addCorps(g, 'GER', `Fortress ${i} of ${at}`, 'fort', 8, g.byName[at].id, {});
  g.flags.nofog = 1;
  return g;
}
const plan = (g: Game, beach: string): WayOver => { if (!planCrossing(g, 'USA', g.byName.Cornwall, g.byName[beach])) throw new Error('no such crossing'); return waysOver(g).find((w) => w.planned)!; };

const row = (g: Game): { lines: string[]; tones: string[]; labels: string[] } => { const r = wayHalf(g, true).sections[0].rows[0]; return { lines: r.lines, tones: r.tones ?? [], labels: r.buttons.map((b) => b.label) }; };
const LIVES = 'There is no harbour at Normandy, so these corps would live on what they carry for about three months.';

describe('a beach without a harbour', () => {
  it('is no landing his staff would make where the harbours beside it cannot be taken: the page and the list say so, and name a better one', () => {
    const g = america({ Cotentin: 3, Rouen: 3 }), w = plan(g, 'Normandy'), r = row(g);
    // (Ashore for certain, and strong enough to stay: it is the empty stores that lose it.)
    expect([w.chance, w.after, starves(w.dry), w.fair]).toEqual([1, 'holds', true, false]);
    const at = r.lines.findIndex((l) => l.startsWith('There is no harbour'));
    expect([r.lines[at], r.tones[at]]).toEqual([`${LIVES} By then they must take Rouen next door, and your staff gives them no chance of it.`, 'amber']);
    const list = landingRow(g, true)!;
    expect([list.t, list.k, list.first]).toEqual(['YOUR LANDING HAS NO HARBOUR', 'page:moves', undefined]);
    expect(list.tip).toContain(LIVES);
    const better = w.better!;
    expect([better.fair, starves(better.dry), r.labels.includes(`PLAN FOR ${g.regions[better.beach].name.toUpperCase()} INSTEAD`)]).toEqual([true, false, true]);
  }, 60000);

  it('is one where the harbour next door is there for the taking, and the page says which', () => {
    const g = america({ Rouen: 3 }), w = plan(g, 'Normandy'), r = row(g);
    expect([g.regions[w.dry!.next].name, starves(w.dry), w.fair]).toEqual(['Cotentin', false, true]);
    const at = r.lines.findIndex((l) => l.startsWith('There is no harbour'));
    expect([r.lines[at], r.tones[at]]).toEqual([`${LIVES} By then they must take the Cotentin next door, and your staff is all but sure they would.`, '']);
    const list = landingRow(g, true)!;
    expect(list.t).toBe('THE LANDING AT NORMANDY IS READY');
    expect(list.tip).toContain('By then they must take the Cotentin next door');
  }, 60000);

  it('needs none where supplied ground of his side lies beside it, and a beach with a harbour of its own says nothing', () => {
    const g = america({ Rouen: 3 });
    expect([plan(g, 'Cotentin').dry, row(g).lines.some((l) => /harbour at the Cotentin,|no harbour/.test(l))]).toEqual([null, false]);
    const h = america({ Rouen: 3 }), c = h.byName.Cotentin;
    c.ctrl = 'UK'; h.supplyDirty = true;
    expect(plan(h, 'Normandy').dry).toBeNull();
  }, 60000);

  it('leads the landing card, with the harbours next door that would feed the force', () => {
    const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC, g = america();
    // (With his fleets in reach the worse warning leads: they can close the sea behind the beach.)
    g.fleets = g.fleets.filter((f) => f.nat === 'USA' || f.nat === 'UK'); g.airFleets = g.airFleets.filter((f) => f.nat === 'USA' || f.nat === 'UK');
    const card = (to: string): { verdict: string; [k: string]: unknown } => { TC.load(saveGame(g)); return TC.landingPlan(g.corps.filter((c) => c.name.endsWith('in Britain')).map((c) => c.id), g.byName[to].id); };
    const c = card('Normandy');
    expect(c.verdict).toBe('Ashore, with no harbour');
    expect(c.under).toMatch(/There is no harbour there for your supply ships\. What the men carry lasts until about the end of [A-Z][a-z]+: before that they must take one of (Rouen and the Cotentin|the Cotentin and Rouen|Cotentin and Rouen|Rouen and Cotentin) beside it\./);
    expect(card('Cotentin').verdict).not.toBe('Ashore, with no harbour');
  }, 60000);

  it('is not what his staff names while a beach with a harbour would do', () => {
    const g = america({ Cotentin: 3, Rouen: 3 }), w = waysOver(g).find((x) => x.foe === 'GER')!;
    expect([w.fair, g.regions[w.beach].port, w.dry]).toEqual([true, true, null]);
  }, 60000);
});
