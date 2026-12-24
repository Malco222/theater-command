// The month that stops at sea (Rules/sea-offer.ts; Battle/SEA-LIVE.md): where a fleet of the player's meets the enemy as
// his month closes, TC.endMonth answers with a card in the month's place. Left to the staff, the month is the month it
// would have been, to the byte; fought by hand, his result stands in for the dice once, and the same action is never
// fought twice. With TC.seaMode at 'never', as the rules open, no month stops and nothing of it runs.
import { afterEach, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { fleetsOf, sail, seaField, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { seaMaybe } from '../src/battle/sea/handoff';
import { MOST, seaOfferCalls, staffSays, type SeaOffer } from '../unreal/TheaterCommand/Rules/sea-offer';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const text = (): string => TC().save().text as string;
const game = (): Game => loadGame(text())!;
type Answer = { steps: unknown[]; month: unknown; view?: unknown; sea?: SeaOffer };

/** A grand campaign at a country's first month of orders, with fleets sent to seas: [nation, fleet, sea]. */
function war(seed: number, human: string, moves: [string, string, string][]): string {
  const g = startOpen(createGame(seed, human));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  for (const [nat, name, sea] of moves) expect(sail(g, g.fleets.find((f) => f.nat === nat && f.name === name)!, zoneOf(g, sea), 'patrol')).toBe(true);
  return saveGame(g);
}
/** Britain's Home Fleet and Germany's Battle Fleet on patrol in one sea: they meet as the month closes. */
const MEET: [string, string, string][] = [['UK', 'Home Fleet', 'nsea'], ['GER', 'Battle Fleet', 'nsea']];

afterEach(() => { TC().seaMode('never'); });

/** The war at a month's start, laid on the table by itself: what the text says, read back once. */
function laid(w: string): string { TC().load(w); return text(); }

describe('the month that stops at sea', () => {
  it('starts at never: the month is the month, and never stops', () => {
    const w = laid(war(5, 'UK', MEET));
    const out = TC().endMonth() as Answer;
    expect(out.sea).toBeUndefined();
    expect(out.view).toBeTruthy();
    expect(game().turn).toBe(loadGame(w)!.turn + 1);
  }, 60_000);

  it('asked: it stops with the card, the table stands as he left it, and left to the staff it is the same month to the byte', () => {
    const w = laid(war(5, 'UK', MEET));
    const plain = JSON.stringify(TC().endMonth()), after = text();
    TC().load(w);
    TC().seaMode('ask');
    expect(TC().seaMaybe()).toBe(true);
    const out = TC().endMonth() as Answer;
    expect(out.steps).toEqual([]);
    expect(out.month).toBeNull();
    expect('view' in out).toBe(false);
    const sea = out.sea!;
    expect(Object.keys(sea)).toEqual(['key', 'title', 'date', 'zone', 'zoneName', 'words', 'mine', 'theirs', 'chance', 'staff']);
    expect(sea.words).toBe('The Home Fleet has met the German Battle Fleet in the North Sea.');
    expect(sea.title).toBe('The action in the North Sea');
    expect(sea.mine).toMatchObject({ nat: 'UK', adj: 'British', name: 'the Home Fleet' });
    expect(sea.theirs.line).toMatch(/^2 battleships, \d+ cruisers and \d+ destroyers$/);
    expect(sea.staff).toBe(staffSays(sea.chance));
    expect(text()).toBe(w);
    let left = TC().seaLeave(sea.key) as Answer;
    for (let k = 0; left.sea && k < MOST; k++) left = TC().seaLeave(left.sea.key) as Answer;
    expect(JSON.stringify(left)).toBe(plain);
    expect(text()).toBe(after);
    expect(TC().seaLeave(sea.key)).toBeNull();
  }, 60_000);

  it('fought: the month is played from the same moment with his result, once, and does not stop at it again', () => {
    TC().load(war(5, 'UK', MEET));
    TC().seaMode('ask');
    const { key, zoneName } = (TC().endMonth() as Answer).sea!;
    const start = TC().seaStart(key);
    expect(start.head.title).toBe('The action in the North Sea');
    expect(start.look.lat).toBeGreaterThan(50);
    TC().battleSpeed(4);
    let v = start.view;
    for (let k = 0; k < 600 && !v.over; k++) v = TC().battleTick(4);
    const end = TC().battleEnd();
    expect(end.key).toBe(key);
    expect(end.after.lines.length).toBeGreaterThan(0);
    let out = TC().endMonth() as Answer;
    const asked = new Set([key]);
    while (out.sea) { expect(asked.has(out.sea.key)).toBe(false); asked.add(out.sea.key); out = TC().seaLeave(out.sea.key); }
    expect(out.view).toBeTruthy();
    const g = game(), here = g.seaReports.filter((r) => r.zoneName === zoneName && r.turn === g.turn - 1 && r.att.concat(r.def).some((s) => s.fleet === 'Home Fleet'));
    expect(here.length).toBe(1);
    expect(here[0].odds).toBeCloseTo(end.R, 9);
    const booked = here[0].att.concat(here[0].def).reduce((n, s) => n + s.sunk.bb + s.sunk.cv + s.sunk.ca + s.sunk.dd, 0);
    const field = Object.values(end.sunk as Record<string, Record<string, number>>).reduce((n, s) => n + Object.values(s).reduce((x, y) => x + y, 0), 0);
    expect(booked).toBe(field);
  }, 90_000);

  it('a battle begun and never handed back is left to the staff', () => {
    const w = laid(war(5, 'UK', MEET));
    const plain = JSON.stringify(TC().endMonth());
    TC().load(w);
    TC().seaMode('ask');
    const { key } = (TC().endMonth() as Answer).sea!;
    TC().seaStart(key);
    TC().battleTick(4);
    let out = TC().seaLeave(key) as Answer;
    for (let k = 0; out.sea && k < MOST; k++) out = TC().seaLeave(out.sea.key) as Answer;
    expect(JSON.stringify(out)).toBe(plain);
  }, 60_000);

  it("don't ask again in this war: the month ends, later ones do not stop, and the war keeps it through a save until he turns the row on again", () => {
    TC().load(war(5, 'UK', MEET));
    TC().seaMode('ask');
    const { key } = (TC().endMonth() as Answer).sea!;
    const out = TC().seaLeave(key, { rest: true }) as Answer;
    expect(out.sea).toBeUndefined();
    expect(out.view).toBeTruthy();
    expect(TC().seaMode('ask')).toEqual({ mode: 'ask', rest: true });
    const kept = text();
    TC().load(kept);
    expect(TC().seaMode('ask').rest).toBe(true);
    expect(TC().seaMode('ask', true).rest).toBe(false);
    expect(text()).not.toContain('seaStaff');
  }, 60_000);

  it("don't ask again, ticked on a card he then commands: his battle counts, and no later action or month stops", () => {
    TC().load(war(5, 'UK', MEET));
    TC().seaMode('ask');
    const { key, zoneName } = (TC().endMonth() as Answer).sea!;
    TC().seaStart(key);
    TC().battleSpeed(4);
    for (let k = 0; k < 600 && !TC().battleTick(4).over; k++);
    const end = TC().battleEnd();
    expect(TC().seaMode('ask', false)).toEqual({ mode: 'ask', rest: true });
    const out = TC().endMonth() as Answer;
    expect(out.sea).toBeUndefined();
    expect(out.view).toBeTruthy();
    const g = game(), here = g.seaReports.filter((r) => r.zoneName === zoneName && r.turn === g.turn - 1 && r.att.concat(r.def).some((x) => x.fleet === 'Home Fleet'));
    expect(here.length).toBe(1);
    expect(here[0].odds).toBeCloseTo(end.R, 9);
    expect(TC().seaMode('ask').rest).toBe(true);
  }, 90_000);

  it('ended again with nothing decided, the month ends and does not stop there twice', () => {
    TC().load(war(5, 'UK', MEET));
    TC().seaMode('ask');
    const { key } = (TC().endMonth() as Answer).sea!;
    let out = TC().endMonth() as Answer, n = 0;
    while (out.sea && n++ < MOST) { expect(out.sea.key).not.toBe(key); out = TC().endMonth() as Answer; }
    expect(out.view).toBeTruthy();
  }, 90_000);

  it('another war opened while the card is up forgets it', () => {
    TC().load(war(5, 'UK', MEET));
    TC().seaMode('ask');
    const { key } = (TC().endMonth() as Answer).sea!;
    TC().load(war(6, 'SWE', []));
    expect(TC().seaLeave(key)).toBeNull();
    expect((TC().endMonth() as Answer).view).toBeTruthy();
  }, 60_000);
});

describe('whatever fails, the month ends', () => {
  /** The calls on a small war of their own, with the hooks as given: the month's end is Britain's own close. */
  const calls = (g: Game, o: Partial<Parameters<typeof seaOfferCalls>[0]>) => seaOfferCalls({
    game: () => g, endMonth: () => { stepAI(g); return { done: true }; }, before: () => () => true, after: () => () => {},
    door: { met: () => {}, played: new Map() }, ...o,
  });
  const at = (): Game => loadGame(war(5, 'UK', MEET))!;
  it.each([
    ['the war cannot be copied', { before: (): never => { throw new Error('no room'); } }],
    ['the war cannot be put back', { before: () => () => false }],
    ['the card cannot be laid', { door: { met: (): never => { throw new Error('no'); }, played: new Map() } }],
  ])('%s: the month as the staff fought it stands', (_, o) => {
    const g = at(), t = calls(g, o as never);
    t.seaMode('ask');
    expect(t.endMonth()).toEqual({ done: true });
    expect(seaField.fought).toBeTypeOf('function');
  });
});

describe('TC.seaMaybe', () => {
  it('is never false where the look ahead finds an action, over wars of several countries', () => {
    for (const [human, moves] of [['UK', MEET], ['GER', MEET], ['UK', [['UK', 'Mediterranean Fleet', 'emed']]], ['SWE', []], ['ITA', []], ['USA', []]] as [string, [string, string, string][]][]) {
      TC().load(war(5, human, moves));
      for (let k = 0; k < 5; k++) {
        const may = TC().seaMaybe() as boolean, found = (TC().seaLook() as { actions: unknown[] }).actions.length;
        if (!may) expect(found).toBe(0);
        TC().endMonth();
      }
    }
  }, 180_000);

  it('is false with his fleets in harbour, and costs nothing', () => {
    const g = loadGame(war(5, 'UK', []))!;
    for (const f of fleetsOf(g, 'UK')) sail(g, f, f.home, 'port');
    expect(seaMaybe(g)).toBe(false);
    const t = performance.now();
    for (let k = 0; k < 1000; k++) seaMaybe(g);
    expect(performance.now() - t).toBeLessThan(1000); // (a thousandth of a second each at the very most)
  });
});

describe("the staff's word on a chance", () => {
  it.each([[1, 'Your staff is all but certain of winning it.'], [0.72, 'The odds favour you: your staff would win it about 72 times in 100.'], [0.5, 'It could go either way: your staff would win it about 50 times in 100.'], [0.01, 'A long shot: your staff would win it about 1 time in 100.'], [0, 'Your staff sees no way to win it.']])('%f', (p, said) => { expect(staffSays(p)).toBe(said); });
});
