// A corps bound overseas and a harbour that is full (release 2; the campaign playtest of 26 December 2026). America of
// July 1944 named Honolulu to Kushiro as its plan; four corps of the five were there by October, and the fifth stood in
// North Carolina until the war's test ended: five idle gun corps filled Norfolk, the harbour its order went by, and the
// order said "there in about a month" every month. Asked here on an Italy of September 1939 (tests/march-by-sea-r2):
//
// 1. An order over the sea goes by the nearest harbour on those seas that has room.
// 2. A harbour that fills after the order was given is passed over for another as the month turns, and the corps arrives.
// 3. Where no other harbour has room the order stands and waits, as before.
import { describe, expect, it } from 'vitest';
import { createGame, hasRoom } from '../src/campaign/game';
import { advanceMarches, farGround, marchOf, orderSeaMarch, planSeaMarch, settleMarches } from '../src/campaign/marches';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

const ME = 'ITA';
const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
const START = ((): string => { const g = startOpen(createGame(25, ME)); others(g); beginHuman(g); return saveGame(g); })();
const game = (): Game => loadGame(START)!;
const inland = (g: Game): Corps => g.corps.find((c) => c.nat === ME && !c.dead && c.kind !== 'fort' && c.town === undefined && !g.regions[c.reg].port && !g.regions[c.reg].overseas && c.ap >= 4)!;
/** Fills a harbour with idle corps of his, copies of the one that wants through it, until it has no room for that one. */
function fill(g: Game, r: Region, c: Corps): void {
  for (let k = 0; k < 30 && hasRoom(g, r, c); k++) {
    const more: Corps = { ...c, id: Math.max(...g.corps.map((x) => x.id)) + 1, name: `Harbour Corps ${k + 1}`, reg: r.id, general: null, hold: true };
    g.corps.push(more);
    r.units.push(more);
  }
  expect(hasRoom(g, r, c)).toBe(false);
}
function nextMonth(g: Game): ReturnType<typeof advanceMarches> { settleMarches(g); endHuman(g); others(g); beginHuman(g); return advanceMarches(g); }
/** The harbours on the same seas as this one that his corps can march to, the nearest first. */
const sisters = (g: Game, c: Corps, q: Region): Region[] => [...farGround(g, c)].filter(([id]) => id !== q.id && g.regions[id].port && g.regions[id].seas.join() === q.seas.join()).sort((a, b) => a[1].cost - b[1].cost).map(([id]) => g.regions[id]);

describe('a corps bound overseas and a full harbour', () => {
  it('is sent by another harbour on the same seas where the nearest is full, and by the nearest while it has room', () => {
    const g = game(), c = inland(g), to = g.byName['Tripoli'].id, near = g.regions[planSeaMarch(g, c, to).way!.quay];
    expect(near.id).not.toBe(c.reg);
    expect(sisters(g, c, near).length, 'another harbour on those seas').toBeGreaterThan(0);
    fill(g, near, c);
    const p = planSeaMarch(g, c, to);
    expect(p.ok).toBe(true);
    expect(p.way!.quay).not.toBe(near.id);
    expect(hasRoom(g, g.regions[p.way!.quay], c)).toBe(true);
    expect(p.line).toContain(`By road to ${g.regions[p.way!.quay].name}`);
  });

  it('takes another harbour as the month turns where its own has filled since, and arrives', () => {
    const g = game(), c = inland(g), to = g.byName['Tripoli'].id, near = g.regions[planSeaMarch(g, c, to).way!.quay];
    // (It has no move left this month, so the order is only kept: the harbour fills before it sets off.)
    c.ap = 0;
    expect(orderSeaMarch(g, c, to)).toMatchObject({ kept: true, moved: 0 });
    fill(g, near, c);
    const seen: number[] = [];
    for (let k = 0; k < 8 && marchOf(g, c) === to; k++) { nextMonth(g); seen.push(c.reg); }
    expect(seen).not.toContain(near.id);
    expect(c.reg, seen.map((x) => g.regions[x].name).join(', ')).toBe(to);
  });

  it('keeps its order and waits where no harbour on its way has room', () => {
    const g = game(), c = inland(g), to = g.byName['Tripoli'].id;
    c.ap = 0;
    orderSeaMarch(g, c, to);
    for (const [id] of farGround(g, c)) if (g.regions[id].port && id !== c.reg) fill(g, g.regions[id], c);
    const text = planSeaMarch(g, c, to);
    expect(text.ok).toBe(true);
    nextMonth(g);
    expect(marchOf(g, c)).toBe(to);
  });
});
