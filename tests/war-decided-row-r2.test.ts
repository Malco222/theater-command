// The campaign playtest of 24 December 2026, second look, find 5: "After victory, nothing." The war between the
// alliances was decided, the to-do list said "7 TOWNS DAMAGED", and the choice of how it ends stood on one page among
// fourteen. Played through the 3D game's own doorway.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own file reader: the rules build has no node types)
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { signPeace } from '../src/campaign/diplomacy';
import { capitulate, setWar } from '../src/campaign/game';
import { quietRowMark, quietRowSigns } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Card { title: string; text: string; more?: string; kicker?: string; facts?: { label: string; value: string }[]; ending?: boolean }
interface Out { announce: Card[]; fallen: string | null; view: { turn: number; todo: Row[] } }
type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text()) as Game;
const endMonth = (): Out => TC().endMonth() as Out;
const list = (): Row[] => (TC().view() as Out['view']).todo;
const TITLE = 'THE WAR IS DECIDED: CHOOSE ITS END';

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** Britain's war after three months; then the powers named give in to Britain by the rules' own surrender, in Britain's month. */
function war(fall: string[]): void {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human: 'UK', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC().r2Ship(SHIP);
  for (let i = 0; i < 3; i++) endMonth();
  lose(fall);
}
function lose(fall: string[]): void {
  const g = game();
  for (const nat of fall) capitulate(g, nat, 'UK');
  TC().load(saveGame(g));
}

describe('the war between the alliances is decided', () => {
  it('while it is fought there is no row and no card', () => {
    war([]);
    expect(list().some((r) => r.k === 'page:lastact')).toBe(false);
    expect(endMonth().announce.some((c) => c.title === 'THE WAR IS DECIDED')).toBe(false);
  }, 120000);

  it('decided in the month the long campaign is won: one card, the campaign\'s own, says both, and the row leads the list', () => {
    war(['GER']);
    // (the row stands from the hour it is decided, first of all but what he loses this month)
    const row = list().find((r) => r.k === 'page:lastact')!;
    expect(row.t).toBe(TITLE);
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tip).toBe('The war between the alliances is over, and what follows is yours to choose: keep the peace and leave the world as it is, or turn on every nation still standing and fight for all of it. Nothing is lost by waiting: play on as you like, and choose when you are ready.');
    expect((TC().page('lastact') as { ok: boolean }).ok).toBe(true);
    const month = game().turn, out = endMonth();
    const cards = out.announce.filter((c) => c.ending);
    expect(cards.map((c) => c.title)).toEqual(['VICTORY: VICTORY IN EUROPE']);
    expect(cards[0].text).toBe('Beat Germany by the end of 1945 with London still yours. It is done. The long campaign is won. It is December 1939, and it took you 4 months. The war between the alliances is decided: the Axis is beaten. Your side has won.');
    expect(cards[0].more).toMatch(/^What is left is yours to choose, on the page THE LAST ACT: /);
    expect(game().flags['close:long']).toBe(month);
    const red = (r: Row): boolean => r.tone === 2 || /DUE THIS MONTH$/.test(r.t);
    expect(list().filter((r) => !red(r))[0].t).toBe(TITLE);
    // told once
    expect(endMonth().announce.some((c) => c.ending)).toBe(false);
    expect(list().some((r) => r.t === TITLE)).toBe(true);
  }, 120000);

  // (The third round of late wars, 26 December 2026: "VICTORY IN EUROPE \u00B7 December 1944" beside "Germany fell in the first week of January 1945".)
  it('an enemy that falls as the new month opens dates the victory, and never past the campaign\'s own last month', () => {
    war([]);
    const g = game();
    capitulate(g, 'GER', 'UK');
    g.nations.GER.fellOn!.turn = g.turn + 1; g.nations.GER.fellOn!.week = 1;
    TC().load(saveGame(g));
    const month = g.turn, card = endMonth().announce.find((c) => c.title === 'VICTORY: VICTORY IN EUROPE')!;
    expect(card.kicker).toBe('The long campaign \u00B7 January 1940');
    expect(card.text).toContain('It is January 1940, and it took you 5 months.');
    expect(game().flags['close:long']).toBe(month + 1);
  }, 120000);

  it('decided after the long campaign was won: a card of its own closes his war, once', () => {
    war([]);
    TC().endMonth(); // (the month is opened here, so the war is known to have stood undecided)
    const g = game();
    g.flags['goal:long'] = 1; g.flags['close:long'] = 4;
    TC().load(saveGame(g));
    lose(['GER']);
    const out = endMonth(), card = out.announce.find((c) => c.ending)!;
    expect(card.title).toBe('THE WAR IS DECIDED');
    expect(card.text).toBe('The war between the alliances is decided: the Axis is beaten. Your side has won. You won "Victory in Europe", your long campaign, in December 1939. You have led the United Kingdom for 5 months.');
    expect(card.facts).toEqual([{ label: 'The long campaign', value: 'won, December 1939' }]);
    expect(endMonth().announce.some((c) => c.title === 'THE WAR IS DECIDED')).toBe(false);
  }, 120000);

  it('the row goes once he has chosen to keep the peace', () => {
    war(['GER']);
    expect((TC().act('dom:peace') as { ok: boolean }).ok).toBe(true);
    expect(list().some((r) => r.k === 'page:lastact')).toBe(false);
    endMonth();
    expect(list().some((r) => r.k === 'page:lastact')).toBe(false);
  }, 120000);

  // (The small countries' playtest of 25 December 2026, finds 12 and 13: Turkey, at war with seven, took the victory.)
  it('says which wars of his go on, and counts whole divisions', () => {
    war(['GER']);
    type P = { note: string; top: { act: string; tip: string }[]; sections: { rows: { lines: string[] }[] }[] };
    const page = (): P => TC().page('lastact') as unknown as P, keep = (p: P): string => p.top.find((b) => b.act === 'dom:peace')!.tip;
    const g = game(), me = g.human!;
    const foes = g.nations[me].atWar.filter((x) => g.nations[x]?.alive);
    for (const x of foes) signPeace(g, me, x);
    TC().load(saveGame(g));
    expect(page().note).not.toContain('still at war');
    expect(keep(page())).toBe('The war is won. The world stays as it is, and the last act can still be chosen in a later month.');
    const h = game();
    setWar(h, me, 'ESP');
    for (const c of h.corps) if (c.nat === me && c.divs > 1) { c.divs = 1.3; break; }
    TC().load(saveGame(h));
    const said = 'You are still at war with Spain, and that war goes on.', p = page();
    expect(p.note).toContain(said);
    expect(keep(p)).toBe(`The war between the alliances is won, and the world stays as it is. ${said} The last act can still be chosen in a later month.`);
    for (const l of p.sections.flatMap((x) => x.rows).flatMap((r) => r.lines)) expect(l).not.toMatch(/\d\.\d+ divisions?/);
    expect((TC().act('dom:peace') as unknown as { note: string }).note).toBe(`You take the victory, and the world stays as it is. ${said}`);
  }, 120000);

  it('a run of quiet months stops the month the row comes, and never for the row alone', () => {
    const why = 'The war between the alliances is decided, and how it ends is yours to choose.';
    war(['GER']);
    const row = list().find((r) => r.k === 'page:lastact')!;
    expect(quietRowSigns([row], [], () => false)).toEqual([{ key: 'offer', why }]);
    expect(quietRowSigns([row], [quietRowMark(row)], () => false)).toEqual([]);
    // (played: the row stood when he pressed the run)
    TC().quietBegin();
    endMonth();
    expect(list().some((r) => r.t === TITLE)).toBe(true);
    expect((TC().needsYou() as { reasons: { why: string }[] }).reasons.some((r) => r.why === why)).toBe(false);
  }, 120000);
});
