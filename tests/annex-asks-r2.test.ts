// The campaign playtest of 24 December 2026, second look, find 6: Estonia, Latvia, Lithuania, Bessarabia and Bukovina
// became a Soviet player's by dated events, unasked, and his diary told it as foreign news. His cabinet asks now
// (src/campaign/annexasks.ts, behind 'annexasksrule'). Played through the 3D game's own doorway.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own file reader: the rules build has no node types)
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { annexEvents, annexQuestions } from '../src/campaign/annexasks';
import { DIPLOMACY } from '../src/campaign/diplomacy';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Card { title: string; text: string; more?: string; kicker?: string; facts?: { label: string; value: string }[] }
interface Out { announce: Card[]; newsreel: { cards: { title: string }[] } | null; view: { turn: number; todo: Row[]; annexAsks: boolean } }
interface Shown { headline: string; sections: { rows: { title: string; lines: string[]; buttons: { act: string; ok: boolean }[] }[] }[] }
type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text()) as Game;
const endMonth = (): Out => TC().endMonth() as Out;
const act = (id: string): { ok: boolean; note: string; open: string } => TC().act(id) as { ok: boolean; note: string; open: string };
const annexRow = (): Row | undefined => (TC().view() as Out['view']).todo.find((r) => r.k === 'page:annex');
const holder = (g: Game, name: string): string => { const r = g.byName[name]; return `${r.owner}/${r.ctrl}`; };
const LAND = ['Estonia', 'Latvia', 'Courland', 'Lithuania', 'Bessarabia', 'Bukovina'];

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const WITHOUT = SHIP.filter((id) => id !== 'annexasksrule');

function start(human: string | null, ship: string[] = SHIP, seed = 1): void {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human, view: 'grand', seed, world: true, level: door.level, depth: door.depth, history: door.history, ship });
  TC().r2Ship(ship);
}

/** A Soviet player's war, ended month by month until his cabinet asks; kept, as every case below begins there. */
let kept: { save: string; out: Out } | null = null;
function asked(): { save: string; out: Out } {
  if (!kept) {
    start('SOV');
    for (let i = 0; i < 16 && !kept; i++) { const out = endMonth(); if (out.view.todo.some((r) => r.k === 'page:annex')) kept = { save: text(), out }; }
  }
  TC().load(kept!.save);
  return kept!;
}

describe('the switch', () => {
  it('ships on, and the view says how it stands', () => {
    expect(cpp).toMatch(/\{ TEXT\("annexasks"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("annexasksrule"\), true, TEXT\("His cabinet asks [^\n]*"\), false \},/);
    start('SOV');
    expect((TC().view() as Out['view']).annexAsks).toBe(true);
    expect(act('annexasksrule:off').ok).toBe(true);
    expect((TC().view() as Out['view']).annexAsks).toBe(false);
  }, 60000);

  it('knows the events by their shape: land for the player, by annex or cede', () => {
    const of = (human: string, open: number): string[] => annexEvents({ human, flags: { open } } as unknown as Game).map((e) => e.id);
    expect(of('SOV', 1)).toEqual(['baltic', 'bessarabia']);
    expect(of('HUN', 1)).toEqual(['vienna']);
    const all = DIPLOMACY.events.filter((e) => e.annex || e.cede).map((e) => e.id);
    expect(all).toEqual(['baltic', 'bessarabia', 'vienna', 'finland-armistice']); // (the last belongs to the history campaigns alone)
  });

  it('a war nobody plays is the same save with the row on the list and without it', () => {
    const saves = [SHIP, WITHOUT].map((ship) => { start(null, ship); for (let i = 0; i < 11; i++) endMonth(); return text(); });
    expect(saves[0]).toBe(saves[1]);
    expect(holder(loadGame(saves[0]) as Game, 'Estonia')).toBe('SOV/SOV');
  }, 240000);

  it('a computer Soviet Union takes the land as it did: the war differs by the switch\'s own two flags', () => {
    const saves = [SHIP, WITHOUT].map((ship) => {
      start('GRE', ship);
      for (let i = 0; i < 11; i++) endMonth();
      const x = JSON.parse(text()) as { flags: Record<string, unknown> };
      delete x.flags['annexask:on']; delete x.flags['r2:annexasksrule'];
      return JSON.stringify(x);
    });
    expect(saves[0]).toBe(saves[1]);
    expect(holder(loadGame(saves[0]) as Game, 'Estonia')).toBe('SOV/SOV');
  }, 240000);

  it('off, a Soviet player\'s events fire as they did', () => {
    asked();
    expect(act('annexasksrule:off').ok).toBe(true);
    expect(annexRow()).toBeUndefined();
    endMonth();
    const g = game();
    expect(LAND.map((nm) => holder(g, nm))).toEqual(LAND.map(() => 'SOV/SOV'));
    expect(g.headlines.some((h) => h.text === 'The Soviet Union occupies the Baltic states under the secret terms of its pact with Germany.')).toBe(true);
  }, 120000);
});

describe('a Soviet player is asked', () => {
  it('in the month the events would have fired: nothing has happened, two cards, one row, one page', () => {
    const { out } = asked();
    const g = game();
    expect(out.view.turn).toBeGreaterThanOrEqual(10);
    expect(LAND.map((nm) => holder(g, nm))).toEqual(['EST/EST', 'LAT/LAT', 'LAT/LAT', 'LIT/LIT', 'ROM/ROM', 'ROM/ROM']);
    const cards = out.announce.filter((c) => c.title === 'YOUR CABINET ASKS');
    expect(cards.map((c) => c.facts![0].value)).toEqual(['Estonia, Latvia and Lithuania', 'Bessarabia and Bukovina']);
    expect(cards[0].text).toBe('The war cabinet asks whether our troops should enter Estonia, Latvia and Lithuania. Estonia becomes part of your country, without a fight. Latvia becomes part of your country, without a fight: Latvia and Courland. Lithuania becomes part of your country, without a fight. New corps would form: 8th Army in Latvia and 11th Army in Lithuania, 3 divisions each. Finland may lean further toward the Axis in the months after, because of it.');
    expect(cards[1].text).toContain('Romania leans 35 points toward the Axis at once.');
    // (the questions are no story of the month's newsreel: the two cards carry one title, and the 3D game's banner finds
    // a story's film by its title, so the second question would have played the first one's film. With no film, the
    // banner's key opens the card itself)
    const reel = (out.newsreel?.cards ?? []).map((c) => c.title);
    expect(reel).not.toContain('YOUR CABINET ASKS');
    // (the month's other great stories are still in it: here a country's fall)
    const fell = out.announce.filter((c) => / HAS FALLEN$/.test(c.title)).map((c) => c.title);
    expect(fell.length).toBeGreaterThan(0);
    for (const t of fell) expect(reel).toContain(t);
    expect(annexRow()!.t).toBe('2 QUESTIONS FROM YOUR CABINET');
    const page = TC().page('annex') as Shown;
    expect(page.sections[0].rows.flatMap((r) => r.buttons.map((b) => [b.act, b.ok]))).toEqual([['annex:yes:baltic', true], ['annex:no:baltic', true], ['annex:yes:bessarabia', true], ['annex:no:bessarabia', true]]);
    // (told once: the month after, the row stands and no card comes again)
    expect(endMonth().announce.some((c) => c.title === 'YOUR CABINET ASKS')).toBe(false);
    expect(annexRow()).toBeDefined();
  }, 120000);

  it('yes: the event happens at once as the data has it, told as his own act in the news and the diary', () => {
    asked();
    const before = game(), month = before.turn;
    expect(act('annex:yes:baltic')).toMatchObject({ ok: true, note: 'Our troops entered Estonia, Latvia and Lithuania.', open: '' });
    expect(annexRow()!.t).toBe('A QUESTION FROM YOUR CABINET');
    expect(act('annex:yes:bessarabia')).toMatchObject({ ok: true, note: 'Our troops entered Bessarabia and Bukovina. Romania gave up the ground without a fight.', open: 'close' });
    const g = game();
    expect(LAND.map((nm) => holder(g, nm))).toEqual(LAND.map(() => 'SOV/SOV'));
    expect(['EST', 'LAT', 'LIT'].some((id) => g.nations[id].alive)).toBe(false);
    expect([g.flags['event:baltic'], g.flags['event:bessarabia']]).toEqual([month, month]);
    const corps = (x: Game): string[] => x.corps.filter((c) => !c.dead && c.nat === 'SOV').map((c) => c.name);
    expect(corps(g).length - corps(before).length).toBe(3);
    expect(g.nations.ROM.opinion).toBeCloseTo(Math.min(100, before.nations.ROM.opinion + 35), 6);
    expect(annexRow()).toBeUndefined();
    expect(act('annex:yes:baltic').ok).toBe(false);
    endMonth();
    const diary = game().stories.diary!.find((e) => e.t === month)!.text;
    expect(diary).toContain('Our troops entered Estonia, Latvia and Lithuania. Our troops entered Bessarabia and Bukovina.');
    expect(diary).not.toMatch(/fall of Estonia/);
    expect(game().headlines.some((h) => /secret terms|ultimatum/.test(h.text))).toBe(false);
  }, 120000);

  it('no: it never happens in this war, with one line of news, and what waited on the event does not follow', () => {
    asked();
    expect(act('annex:no:baltic')).toMatchObject({ ok: true, note: 'We let the hour pass: our troops do not enter Estonia, Latvia and Lithuania.' });
    expect(act('annex:no:bessarabia').ok).toBe(true);
    // (a no stands even where the switch is turned off after it)
    act('annexasksrule:off');
    for (let i = 0; i < 6; i++) endMonth();
    const g = game();
    expect(g.flags['event:baltic']).toBeUndefined();
    expect(g.flags['event:finland']).toBeUndefined();
    expect(g.nations.EST.alive).toBe(true);
    expect(annexRow()).toBeUndefined();
    expect(g.headlines.filter((h) => h.text.startsWith('We let the hour pass')).length).toBe(2);
  }, 120000);

  it('unanswered it lapses as a no in the month it can no longer be done, and only then', () => {
    asked();
    // (at war with Germany by his own order: the event asks for peace between the two, so it is off)
    endMonth();
    expect(annexQuestions(game()).length).toBe(2);
    TC().declare('GER');
    expect(game().nations.SOV.atWar).toContain('GER');
    expect(annexRow()).toBeUndefined();
    endMonth();
    const g = game();
    expect([g.flags['annexask:no:baltic'], g.flags['annexask:no:bessarabia']]).toEqual([g.turn, g.turn]);
    expect(g.headlines.some((h) => h.text === "The hour has passed: the cabinet's question about Estonia, Latvia and Lithuania was never answered, and it is not asked again.")).toBe(true);
  }, 120000);

  it('a run of quiet months stops for the question once', () => {
    start('SOV');
    let stopped = 0;
    TC().quietBegin();
    for (let i = 0; i < 16 && !stopped; i++) {
      endMonth();
      const need = TC().needsYou() as { reasons: { why: string }[] };
      if (need.reasons.some((r) => r.why === 'The war cabinet asks two things of you.')) stopped = game().turn;
    }
    expect(stopped).toBeGreaterThan(0);
    expect(annexRow()).toBeDefined();
    endMonth();
    expect((TC().needsYou() as { reasons: { why: string }[] }).reasons.some((r) => /war cabinet asks/.test(r.why))).toBe(false);
  }, 120000);
});
