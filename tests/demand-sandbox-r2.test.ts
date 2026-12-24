// A neighbour's demand for ground of the player's where nothing is scripted (release 2, Anything goes; 24 December 2026,
// after the playtester's first years of that day, playtest/campaign-manage-1224/anything-goes/player-claims-b4de13e26).
// The owner picked "Yes, in most games": a neighbour about his size demands a border province in year one, warned
// first, and guarding that border can make it back down. Here, what makes that playable: the warning card sends him to
// his list, and the list says how many more divisions at the claimed ground hold the neighbour off, with a border watch
// and without (claims.ts claimGuard); bringing them does hold it off; a frontier already held makes the demand a card
// he reads all the same, one neighbour's at a time (asks); one neighbour at a time presses or fights him
// (anotherOnPlayer); a neighbour that had lost the odds gives notice afresh, and never marches on troops he had no turn
// to answer (flag amb:x); a neighbour gone to war elsewhere has its hands full; a demand put away is told; the alarm on
// his home ground does not say an army bound to stand still can reach his towns (danger.ts boundOff); the neighbour is
// about his size, never a great power on a small country (notOnPlayer); in the campaigns dealt no neighbour nobody
// comes in the first year, and in none does a country begin a war of its own choosing with his that year, or while its
// demand stands on his ground (noscript.ts playerSpared); and none of it reads at another stop of the dial or with the
// sandbox's switch off. Last, the repairs after the playtester's replay of that evening (player-demand-94afe7c0d): a
// demand for a colony or an island names its number and the watch that ends it; nobody demands his capital; and a
// neighbour that is at war with somebody else is not the one sent him, on the first day or later.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { claimGuard, claimsMonth, moment } from '../src/campaign/claims';
import { homeAlarms } from '../src/campaign/danger';
import { addCorps, atWar, capture, corpsBase, createGame, removeCorps, setWar } from '../src/campaign/game';
import { HISTORY, dialDraw } from '../src/campaign/history';
import { SANDBOX, claimKeys, dealtClaim, dealtClaims, mapStrength, matches, playerSpared, scriptDraw, type DealtClaim } from '../src/campaign/noscript';
import { pounceRead } from '../src/campaign/opening';
import { covets, markOf } from '../src/campaign/ownwars';
import { PARLEY, parleyMonth, parleyTaken, setParley } from '../src/campaign/parley';
import { setNoscript } from '../src/campaign/sandbox';
import { claimOnPlayer, demandOnPlayer, renewClaims } from '../src/campaign/sandclaims';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import { KIND, type Corps, type Game } from '../src/campaign/types';
import { WATCH, orderWatch, setWatch } from '../src/campaign/watch';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Page { sections: { heading: string; text?: string; rows: { nat: string; title?: string; lines: string[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; view(): { todo: Row[] }; page(id: string): Page | null } }).TC;

const C = HISTORY.claims, P = SANDBOX.claims.player;

/** A grand campaign on the whole world with Bolivia the player's (or another seat and seed), at a stop of the dial, the sandbox's switch on or off, the border watch and Peace by asking on in Options. */
function seated(stop = 5, sand = true, nat = 'BOL', seed = 17): Game {
  const g = startOpen(createGame(seed, nat));
  if (stop !== 3) g.flags.hist = stop;
  if (sand) setNoscript(g, true);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  setWatch(g, true);
  beginHuman(g);
  return g;
}
/** A claim on a province of Bolivia's as sandclaims.ts keeps one, awake from the first month. */
function claim(g: Game, by: string, ground: string): DealtClaim {
  const k = claimKeys(by);
  g.flags[k.at] = g.byName[ground].id; g.flags[k.on] = Object.keys(g.nations).indexOf('BOL') + 1; g.flags[k.nth] = 0; g.flags[k.wakes] = 1;
  return dealtClaim(g, by)!;
}
/** Bolivia seated, every claim the seed dealt on its ground asleep for the test's length, and Argentina's claim to Tarija awake: nobody stands at Tarija. */
function staged(): { g: Game; c: DealtClaim } {
  const g = seated();
  for (const x of dealtClaims(g)) if (x.on === 'BOL') g.flags[claimKeys(x.nat).wakes] = 999;
  return { g, c: claim(g, 'ARG', 'Tarija') };
}
/** Divisions of his brought to a province, each like the weakest of his field corps: any he has will do as well or better. */
function bring(g: Game, n: number, at = 'Tarija'): Corps[] {
  const worth = (u: Corps): number => (corpsBase(g, u) * KIND[u.kind].def) / u.divs;
  const weak = g.corps.filter((u) => u.nat === 'BOL' && !u.dead && u.kind !== 'fort').reduce((a, b) => (worth(a) <= worth(b) ? a : b));
  const out: Corps[] = [];
  for (let left = n; left > 0; left -= 3) out.push(addCorps(g, 'BOL', 'Reserve Corps', weak.kind, Math.min(3, left), at, { xp: weak.xp }));
  return out;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; claimsMonth(g); } };
const cards = (g: Game, title: string): string[] => g.headlines.filter((h) => h.warn === title).map((h) => h.text);
const news = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn && !h.warn).map((h) => h.text);
const twin = (g: Game): Game => loadGame(saveGame(g))!;
function war(g: Game, a: string, b: string): void { if (!atWar(g, a, b)) { setWar(g, a, b); g.flags[`war:${a}:${b}`] = g.turn; } }
/** His list as the screen has it, and the demand's row on it: one of the five rows the 3D game draws. */
function row(g: Game): Row | null {
  TC.load(saveGame(g));
  const all = TC.view().todo, i = all.findIndex((r) => /ARGENTINA|PARAGUAY|NEIGHBOUR/.test(r.t));
  expect(i).toBeLessThan(5);
  return i < 0 ? null : all[i];
}
/** The demand's row on ARMS AND THE BORDER, and the border watch's own words there. */
function page(g: Game): { text: string; lines: string[] | null } {
  TC.load(saveGame(g));
  const sec = TC.page('abroad')!.sections.find((s) => s.heading === 'THE BORDER WATCH')!;
  return { text: sec.text ?? '', lines: sec.rows.find((r) => /DEMANDS/.test(r.title ?? ''))?.lines ?? null };
}
const odds = (x: number): string => `${x >= 10 ? Math.round(x) : Math.round(x * 10) / 10} to 1`;
const divs = (n: number): string => (n === 1 ? '1 more division' : `${n} more divisions`);

describe('the warning and the list (claims.ts claimGuard, sandclaims.ts demandOnPlayer)', () => {
  it('the card sends him to his list, and the list and the border page say how many divisions would hold the neighbour off, with a watch and without', () => {
    const { g, c } = staged();
    expect(P).toMatchObject({ apart: 6, spare: 0.9 });
    expect(moment(g, c)).toBe('the frontier is thinly held');
    claimsMonth(g);
    expect(g.flags[`amb:${c.id}`]).toBe(g.turn);
    expect(g.flags[`amb:ask:${c.id}`]).toBe(g.turn);
    expect(cards(g, 'A claim on your ground')).toEqual(['Argentina presses its claim to Tarija: the frontier is thinly held. It says the ground was always its own. Bolivia is warned that it may march. It will not march for 2 months at least, and what it weighs is the troops you keep there. Your list says how many more would hold it off.']);
    const d = demandOnPlayer(g)!, G = d.guard!;
    expect(d).toMatchObject({ id: c.id, nat: 'ARG', ground: 'Tarija', region: g.byName.Tarija.id, state: 'pressing', why: 'the frontier is thinly held', busy: [], from: g.turn + C.notice });
    expect(G.want).toBe(C.odds);
    expect(G.near).toBeGreaterThan(C.odds);
    expect(G.watch).toBe(true);
    expect(G.watched).toBeGreaterThan(0);
    expect(G.more).toBeGreaterThan(G.watched);
    // (amber in the month of the warning: it may not march yet. A press opens the page where a watch is kept.)
    const needs = `As its army stands today, your staff reckons ${divs(G.more)} at Tarija would hold it off, or ${divs(G.watched)} with a border watch kept.`;
    expect(row(g)).toEqual({ k: 'page:abroad', t: 'ARGENTINA DEMANDS TARIJA', tone: 1, tip: `Argentina demands Tarija and may march for it from November 1939 on. ${needs} A press opens ARMS AND THE BORDER, where a watch is kept.` });
    const shown = page(g);
    expect(shown.text).toContain('a neighbour needs twice the odds before it marches for ground it demands of you');
    expect(shown.text).not.toContain('history dial');
    expect(shown.lines).toEqual([`It may march from November 1939 on. Its staff counts odds of ${odds(G.near)} on that frontier and wants 1.6 to 1 before it marches.`, needs]);
    // (a save keeps it all)
    expect(demandOnPlayer(twin(g))).toEqual(d);
    // (once its notice is over the row is red)
    const late = twin(g);
    late.turn += C.notice - 1;
    expect(row(late)).toMatchObject({ t: 'ARGENTINA DEMANDS TARIJA', tone: 2 });
    expect(row(late)!.tip).toContain('may march for it any month now');
  }, 600000);

  it('bringing what the list names holds it off, with no watch and with one, and the count is never short', () => {
    const { g, c } = staged();
    claimsMonth(g);
    const G = claimGuard(g, c)!;
    // (as things stand: every division short of the count leaves the list asking for more, and the count itself is enough)
    for (const n of [0, 3, 6, G.more - 1, G.more]) {
      const h = twin(g);
      bring(h, n);
      const now = claimGuard(h, c)!;
      if (moment(h, c) !== null) expect(now.more, `${n} brought`).toBeGreaterThan(0);
      if (n === G.more) { expect(now.more).toBe(0); expect(moment(h, c)).toBeNull(); expect(now.near).toBeLessThan(C.odds); }
    }
    const held = twin(g);
    bring(held, G.more);
    expect(demandOnPlayer(held)).toMatchObject({ state: 'eased', why: null, rests: C.lapse });
    expect(row(held)).toEqual({ k: 'page:abroad', t: 'ARGENTINA IS HELD OFF AT TARIJA', tip: 'Argentina still demands Tarija, and no longer has the odds to march for it. Hold that frontier as it is and it lets the demand rest in 4 months.' });
    expect(page(held).lines).toEqual([`It no longer has the odds to march. Its staff counts odds of ${odds(claimGuard(held, c)!.near)} on that frontier and wants 1.6 to 1 before it marches.`, 'Hold the frontier as it is and it lets the demand rest in 4 months.']);
    // (with a watch kept it wants twice the odds, and the smaller count the list named is enough)
    const w = twin(g);
    expect(orderWatch(w, 'BOL', true)).toBeNull();
    const W = claimGuard(w, c)!;
    expect(W).toMatchObject({ want: C.odds * WATCH.odds, more: G.watched, watched: G.watched, watch: false });
    expect(row(w)).toMatchObject({ k: `goto:${g.byName.Tarija.id}`, tone: 1, tip: `Argentina demands Tarija and may march for it from November 1939 on. As its army stands today, your staff reckons ${divs(W.more)} at Tarija would hold it off. A press shows you Tarija.` });
    expect(page(w).text).toContain('a neighbour needs twice the odds');
    bring(w, W.more);
    expect(moment(w, c)).toBeNull();
    expect(claimGuard(w, c)!.more).toBe(0);
    // (held for 'lapse' openings running, it lets the claim rest, and nothing stands on his list)
    opening(held, C.lapse - 1);
    expect(g.flags[`amb:${c.id}`]).toBe(1);
    expect(row(held)!.tip).toContain('lets the demand rest in a month');
    opening(held);
    expect(held.flags[`amb:${c.id}`]).toBeUndefined();
    expect(news(held)).toContain('Argentina lets its claim to Tarija rest for now.');
    expect(demandOnPlayer(held)).toMatchObject({ state: 'held' });
    expect(row(held)).toBeNull();
  }, 600000);
});

describe('a frontier that is held when its month comes (claims.ts asks)', () => {
  it('the demand is made all the same, on a card of its own and once; one neighbour\'s at a time; and with the troops gone it presses', () => {
    const { g, c } = staged();
    const brought = bring(g, claimGuard(g, c)!.more);
    const p = claim(g, 'PAR', 'Santa Cruz');
    expect(moment(g, c)).toBeNull();
    expect(moment(g, p)).toBeNull();
    claimsMonth(g);
    expect(cards(g, 'A neighbour demands your ground')).toEqual(['Argentina demands Tarija of you. It says the ground was always its own. It does not march while that frontier is held as it is today: what it weighs is the troops you keep there. Take them away and it will press the demand.']);
    expect(g.flags[`amb:ask:${c.id}`]).toBe(g.turn);
    expect(g.flags[`amb:${c.id}`]).toBeUndefined();
    expect(g.flags[`amb:ask:${p.id}`]).toBeUndefined();
    opening(g, 2);
    expect(cards(g, 'A neighbour demands your ground')).toHaveLength(1);
    expect(cards(g, 'A claim on your ground')).toEqual([]);
    // (no row on his list while the frontier holds it off; the border page says what it counts)
    expect(demandOnPlayer(g)).toMatchObject({ id: c.id, state: 'held', why: null });
    expect(row(g)).toBeNull();
    expect(page(g).lines).toEqual([`It does not march while the frontier is held as it is today. Its staff counts odds of ${odds(claimGuard(g, c)!.near)} on that frontier and wants 1.6 to 1 before it marches.`, 'Take troops away from there and it will press the demand.']);
    // (he takes them away: at the next opening it presses, with its notice)
    for (const u of brought) removeCorps(g, u);
    opening(g);
    expect(g.flags[`amb:${c.id}`]).toBe(g.turn);
    expect(cards(g, 'A claim on your ground')).toHaveLength(1);
    expect(g.flags[`amb:go:${c.id}`]).toBeUndefined();
    expect(row(g)).toMatchObject({ t: 'ARGENTINA DEMANDS TARIJA', tone: 1 });
  }, 600000);
});

describe('one neighbour at a time (claims.ts anotherOnPlayer)', () => {
  it('while one presses its demand no other does, nor for some months after a war for a claim on him', () => {
    const { g, c } = staged();
    const p = claim(g, 'PAR', 'Santa Cruz');
    // (Paraguay's frontier emptied until it has the odds too)
    for (const name of ['Santa Cruz', 'Camiri', 'Sucre', 'Cochabamba']) { if (moment(g, p) !== null) break; for (const u of [...g.byName[name].units]) if (u.nat === 'BOL') removeCorps(g, u); }
    expect(moment(g, p)).toBe('the frontier is thinly held');
    expect(moment(g, c)).toBe('the frontier is thinly held');
    claimsMonth(g);
    // (both awake in one month: the first in the order presses, the other says nothing)
    expect(g.flags[`amb:${c.id}`]).toBe(g.turn);
    expect(g.flags[`amb:${p.id}`]).toBeUndefined();
    expect(g.flags[`amb:ask:${p.id}`]).toBeUndefined();
    expect(cards(g, 'A claim on your ground')).toHaveLength(1);
    expect(moment(g, p)).toBeNull();
    expect(moment(g, c)).not.toBeNull();
    // (Argentina's put away: Paraguay's moment)
    const h = twin(g);
    delete h.flags[`amb:${c.id}`];
    h.flags[claimKeys('ARG').wakes] = 999;
    expect(moment(h, p)).toBe('the frontier is thinly held');
    // (and after a war for a claim on him, 'apart' months of nobody else)
    h.turn = 20;
    h.flags['ns:onme'] = h.turn - (P.apart - 1);
    expect(moment(h, p)).toBeNull();
    h.flags['ns:onme'] = h.turn - P.apart;
    expect(moment(h, p)).toBe('the frontier is thinly held');
  }, 600000);
});

describe('never a march he had no turn to answer', () => {
  const go = (g: Game, c: DealtClaim): number | undefined => g.flags[`amb:go:${c.id}`];

  it('a neighbour that had lost the odds and has them again gives its notice afresh', () => {
    const { g, c } = staged();
    claimsMonth(g);
    opening(g);
    // (he brings what the list names, and a month later takes it away again)
    const brought = bring(g, claimGuard(g, c)!.more);
    opening(g);
    expect(moment(g, c)).toBeNull();
    for (const u of brought) removeCorps(g, u);
    opening(g);
    // (its notice had long run out, and this month's dice would have sent it)
    expect(g.turn - 1).toBeGreaterThanOrEqual(C.notice);
    expect(dialDraw(g, 'march', c.id, g.turn)).toBeLessThan(C.chance);
    expect(go(g, c)).toBeUndefined();
    expect(g.flags[`amb:${c.id}`]).toBe(g.turn);
    expect(cards(g, 'A claim on your ground')[1]).toBe('Argentina presses its demand for Tarija again: the frontier is thinly held. It will not march for 2 months at least. Your list says how many more troops there would hold it off.');
    expect(row(g)).toMatchObject({ t: 'ARGENTINA DEMANDS TARIJA', tone: 1 });
    // (left unanswered it marches once that notice is over, and from then on nobody else comes for him)
    for (let k = 0; k < 8 && go(g, c) === undefined; k++) opening(g);
    expect(go(g, c)).toBeGreaterThanOrEqual(g.flags[`amb:${c.id}`] + C.notice);
    expect(atWar(g, 'ARG', 'BOL')).toBe(true);
    expect(g.flags['ns:onme']).toBe(g.turn);
    expect(demandOnPlayer(g)).toBeNull();
  }, 600000);

  it('troops he brought on the word of his list count although the neighbour\'s army grew before the next opening', () => {
    const { g, c } = staged();
    claimsMonth(g);
    opening(g, 2);
    // (the month its notice is over and its dice send it: a player who brought nothing is marched on)
    const idle = twin(g);
    opening(idle);
    expect(dialDraw(idle, 'march', c.id, idle.turn)).toBeLessThan(C.chance);
    expect(go(idle, c)).toBe(idle.turn);
    // (he brings what the list names; then Argentina's new corps come up, and it has the odds again)
    bring(g, claimGuard(g, c)!.more);
    expect(moment(g, c)).toBeNull();
    const base = g.regions.find((r) => r.ctrl === 'ARG' && r.nb.includes(g.byName.Tarija.id))!;
    for (let k = 0; k < 12 && moment(g, c) === null; k++) addCorps(g, 'ARG', `New Corps ${k}`, 'inf', 3, base.id, {});
    expect(moment(g, c)).toBe('the frontier is thinly held');
    opening(g);
    expect(go(g, c)).toBeUndefined();
    // (his list is red now, and says how many more)
    expect(row(g)).toMatchObject({ t: 'ARGENTINA DEMANDS TARIJA', tone: 2 });
    expect(row(g)!.tip).toMatch(/may march for it any month now\. As its army stands today, your staff reckons \d+ more divisions? at Tarija would hold it off/);
    // (he answers again, and is not marched on; he does not, and is, at the first opening its dice allow)
    const answered = twin(g);
    bring(answered, claimGuard(answered, c)!.more);
    opening(answered, 6);
    expect(go(answered, c)).toBeUndefined();
    for (let k = 0; k < 8 && go(g, c) === undefined; k++) opening(g);
    expect(go(g, c)).toBe(g.turn);
  }, 600000);
});

describe('a neighbour with other things to do', () => {
  it('gone to war with somebody else it has its hands full, says so on his list, and lets the claim rest', () => {
    const { g, c } = staged();
    claimsMonth(g);
    war(g, 'ARG', 'CHL');
    expect(demandOnPlayer(g)).toMatchObject({ state: 'eased', why: null, busy: ['CHL'] });
    expect(row(g)).toEqual({ k: `goto:${g.byName.Tarija.id}`, t: 'ARGENTINA HAS ITS HANDS FULL', tip: 'Argentina still demands Tarija, but it is at war with Chile now and marches on nobody else meanwhile. If that lasts 4 months it lets the demand rest.' });
    expect(page(g).lines).toEqual(['It is at war with Chile now, and marches on nobody else meanwhile.', 'If that lasts 4 months it lets the demand rest.']);
    opening(g, C.lapse);
    expect(news(g)).toContain('Argentina lets its claim to Tarija rest for now.');
    expect(g.flags[`amb:go:${c.id}`]).toBeUndefined();
    // (nothing of it on his screens while its war lasts)
    expect(demandOnPlayer(g)).toBeNull();
    expect(row(g)).toBeNull();
    expect(page(g).lines).toBeNull();
  }, 600000);

  it('a demand he was shown and that came to nothing is told him as it is put away (sandclaims.ts renewClaims)', () => {
    const { g, c } = staged();
    bring(g, claimGuard(g, c)!.more + 6);
    claimsMonth(g);
    expect(g.flags[`amb:ask:${c.id}`]).toBe(1);
    g.turn = 1 + SANDBOX.claims.stale - 1;
    claimsMonth(g);
    expect(news(g)).not.toContain('Argentina lets its demand for Tarija drop.');
    opening(g);
    expect(news(g)).toContain('Argentina lets its demand for Tarija drop.');
    expect(Object.keys(g.flags).filter((k) => k.startsWith('amb:') && k.endsWith(c.id))).toEqual([]);
    expect(dealtClaim(g, 'ARG')?.id).not.toBe(c.id);
  }, 600000);
});

describe('the alarm on his home ground (danger.ts boundOff)', () => {
  it('does not say an army that stands still for his answer can reach his towns; it says how long it waits', () => {
    const { g, c } = staged();
    war(g, 'ARG', 'BOL');
    g.flags[`amb:go:${c.id}`] = g.turn;
    // (Argentina has taken Tarija and stands on it; its offer is made as its month ends, parley.ts parleyTaken)
    const at = g.byName.Tarija;
    for (const u of [...at.units, ...(at.garr ?? [])]) if (u.nat !== 'ARG') removeCorps(g, u);
    capture(g, at, 'ARG');
    addCorps(g, 'ARG', 'Army of the frontier', 'inf', 4, 'Tarija', {});
    const free = twin(g);
    setParley(free, false);
    parleyTaken(g, 'ARG');
    const alarm = (h: Game) => homeAlarms(h, 'BOL').find((a) => a.region === at.id)!;
    expect(alarm(g).lines[0]).toBe('An Argentine corps has taken Tarija.');
    expect(alarm(g).reach).toEqual([]);
    expect(alarm(g).lines[1]).toBe(PARLEY.says.claimWaits);
    expect(PARLEY.says.claimWaits).toBe('Its army goes no further for now: PEACE TALKS says for how long.');
    // (with no offer to wait for, the same army can reach his towns, and the row says which)
    expect(alarm(free).reach.length).toBeGreaterThan(0);
    expect(alarm(free).lines[1]).toBe('Next month it can reach Potosi and 2 more towns of yours.');
    // (and once its stand is over)
    for (let i = 0; i < PARLEY.sand.stand; i++) { g.turn++; parleyMonth(g); }
    expect(alarm(g).reach.length).toBeGreaterThan(0);
    expect(alarm(g).lines[1]).toMatch(/^Next month (it|they) can reach /);
  }, 600000);
});

describe('a neighbour about his size, and a first year with nobody else (claims.ts notOnPlayer, noscript.ts playerSpared)', () => {
  it('a country far beyond his strength presses no claim on him, and no great power one on a country that is none', () => {
    // (Brazil holds a claim on an empty Beni. By the level deal it is under twice Bolivia's strength on the map, and may
    // press it; read with a bound it is beyond, it may not, and nothing is shown him)
    const { g } = staged();
    const b = claim(g, 'BRA', 'Beni');
    for (const u of [...g.byName.Beni.units]) removeCorps(g, u);
    const was = P.even, ratio = mapStrength(g, 'BOL') / mapStrength(g, 'BRA');
    expect(P.even).toBe(0.5);
    expect(ratio).toBeGreaterThan(P.even);
    expect(ratio).toBeLessThan(1);
    expect(moment(g, b)).toBe('the frontier is thinly held');
    P.even = ratio + 0.05;
    try {
      expect(moment(g, b)).toBeNull();
      claimsMonth(g);
      expect(g.flags[`amb:${b.id}`]).toBeUndefined();
      expect(g.flags[`amb:ask:${b.id}`]).toBeUndefined();
    } finally { P.even = was; }
    // (the playtester's Finland: the Soviet Union's claim, awake in month 5 on a thin frontier, is never pressed or shown;
    // Sweden's, a match for Finland, is)
    const f = seated(5, true, 'FIN', 23);
    const sov = dealtClaim(f, 'SOV')!, swe = dealtClaim(f, 'SWE')!;
    expect([sov.on, swe.on]).toEqual(['FIN', 'FIN']);
    expect(Math.max(sov.wakes, swe.wakes)).toBeLessThan(P.year);
    P.even = 0.01;
    try {
      opening(f, P.year);
      expect(f.flags[`amb:${sov.id}`]).toBeUndefined();
      expect(f.flags[`amb:ask:${sov.id}`]).toBeUndefined();
      expect(cards(f, 'A claim on your ground').concat(cards(f, 'A neighbour demands your ground')).filter((t) => t.includes('Soviet'))).toEqual([]);
      expect(f.flags[`amb:ask:${swe.id}`]).toBeGreaterThanOrEqual(swe.wakes);
    } finally { P.even = was; }
  }, 600000);

  it('in a campaign dealt no neighbour, nobody presses or shows a claim on him before the second year', () => {
    const { g, c } = staged();
    const was = P.share, drawn = scriptDraw(g, 'onplayer');
    // (the same campaign read as one of the two in three that are dealt a neighbour, and as one of the others)
    try {
      P.share = Math.min(1, drawn + 0.01);
      expect(moment(g, c)).toBe('the frontier is thinly held');
      P.share = drawn;
      expect(moment(g, c)).toBeNull();
      opening(g, P.year - 2);
      expect(g.turn).toBe(P.year - 1);
      expect(cards(g, 'A claim on your ground').concat(cards(g, 'A neighbour demands your ground'))).toEqual([]);
      expect(demandOnPlayer(g)).toBeNull();
      opening(g);
      expect(g.flags[`amb:${c.id}`]).toBe(P.year);
      expect(cards(g, 'A claim on your ground')).toHaveLength(1);
      // (with 'share' 0 the claims are left as they fell, as before)
      const h = staged();
      P.share = 0;
      expect(moment(h.g, h.c)).toBe('the frontier is thinly held');
    } finally { P.share = was; }
  }, 600000);

  it('no country begins a war of its own choosing with his in the first year, nor while its demand stands, nor while another presses or fights him for one', () => {
    const { g, c } = staged();
    expect(P.year).toBe(13);
    for (const t of [1, 6, P.year - 1]) { g.turn = t; expect(playerSpared(g, 'ARG', 'BOL'), `${t}`).toBe(true); expect(playerSpared(g, 'CHL', 'BOL'), `${t}`).toBe(true); }
    // (other countries are nobody's to spare, and at another stop or with the switch off nothing reads)
    expect(playerSpared(g, 'ARG', 'CHL')).toBe(false);
    expect(playerSpared(seated(4), 'ARG', 'BOL')).toBe(false);
    expect(playerSpared(seated(5, false), 'ARG', 'BOL')).toBe(false);
    g.turn = P.year;
    expect(playerSpared(g, 'ARG', 'BOL')).toBe(false);
    // (Argentina's demand stands, shown and held off: Argentina may not, Chile may)
    g.flags[`amb:ask:${c.id}`] = g.turn;
    expect(playerSpared(g, 'ARG', 'BOL')).toBe(true);
    expect(playerSpared(g, 'CHL', 'BOL')).toBe(false);
    // (pressed: nobody may; marched for: the war is on, and for 'apart' months after its last month nobody else comes)
    g.flags[`amb:${c.id}`] = g.turn;
    expect(playerSpared(g, 'CHL', 'BOL')).toBe(true);
    g.flags[`amb:go:${c.id}`] = g.turn;
    expect(playerSpared(g, 'CHL', 'BOL')).toBe(false);
    g.flags['ns:onme'] = g.turn - (P.apart - 1);
    expect(playerSpared(g, 'CHL', 'BOL')).toBe(true);
    g.flags['ns:onme'] = g.turn - P.apart;
    expect(playerSpared(g, 'CHL', 'BOL')).toBe(false);
  }, 600000);

  it('the staffs keep to it: a neighbour that would go for him on its own account does not in the first year (ownwars.ts covets, opening.ts pounceRead)', () => {
    const g = seated();
    for (const x of dealtClaims(g)) if (x.on === 'BOL') g.flags[claimKeys(x.nat).wakes] = 999;
    const near = [...new Set(g.regions.filter((r) => r.ctrl === 'BOL').flatMap((r) => r.nb.map((j) => g.regions[j].ctrl)))].filter((x) => x !== 'BOL').sort();
    expect(near.length).toBeGreaterThan(3);
    // (his army sent home, so that a neighbour has every reason: the first month past the first year one of them marks him)
    for (const u of g.corps.filter((x) => x.nat === 'BOL' && !x.dead && !g.regions[x.reg].cap)) removeCorps(g, u);
    let who: string | null = null;
    for (g.turn = P.year; g.turn < P.year + 60 && !who; g.turn++) who = near.find((x) => markOf(g, x) === 'BOL') ?? null;
    g.turn--;
    expect(who).not.toBeNull();
    expect(covets(g, who!, 'BOL', false)).toBe(true);
    expect(pounceRead(g, who!, 'BOL', false, true)).not.toBeNull();
    // (the same month read as one of the first year's: nobody marks him, by its own choice or as a chance)
    const turn = g.turn;
    for (const x of near) {
      g.turn = P.year - 1;
      expect(markOf(g, x), x).not.toBe('BOL');
      expect(covets(g, x, 'BOL', true), x).toBe(false);
      expect(pounceRead(g, x, 'BOL', false, true), x).toBeNull();
      expect(pounceRead(g, x, 'BOL', false, false), x).toBeNull();
    }
    g.turn = turn;
    // (and later, not while that neighbour's own demand stands on his ground)
    const ground = g.regions.find((r) => r.ctrl === 'BOL' && !r.cap && r.nb.some((j) => g.regions[j].ctrl === who))!.name;
    const d = claim(g, who!, ground);
    g.flags[claimKeys(who!).wakes] = 999;
    expect(covets(g, who!, 'BOL', false)).toBe(true);
    g.flags[`amb:ask:${d.id}`] = g.turn;
    expect(covets(g, who!, 'BOL', false)).toBe(false);
    expect(covets(g, who!, 'BOL', true)).toBe(false);
    expect(markOf(g, who!)).not.toBe('BOL');
  }, 600000);
});

describe('where none of it reads', () => {
  it('at another stop of the dial, and at Anything goes with the sandbox\'s switch off, no demand stands on his screens and the watch\'s words are the old ones', () => {
    for (const [stop, sand] of [[4, true], [5, false], [3, true]] as const) {
      const g = seated(stop, sand);
      g.flags['amb:ask:x'] = 1;
      expect(demandOnPlayer(g), `${stop} ${sand}`).toBeNull();
      expect(row(g), `${stop} ${sand}`).toBeNull();
      const shown = page(g);
      expect(shown.lines, `${stop} ${sand}`).toBeNull();
      expect(shown.text, `${stop} ${sand}`).toContain('a great power needs twice the odds before it presses a claim on your ground. Claims on a neutral\'s ground are pressed only at the Loose and Anything goes settings of the history dial.');
    }
  }, 600000);
});

describe('repairs after the playtester\'s replay of 24 December 2026 (player-demand-94afe7c0d)', () => {
  /** A seat with every claim the seed dealt on its ground asleep, and one country's claim to a province of it awake. */
  function stage(nat: string, seed: number, by: string, ground: string): { g: Game; c: DealtClaim } {
    const g = seated(5, true, nat, seed);
    for (const x of dealtClaims(g)) if (x.on === nat) g.flags[claimKeys(x.nat).wakes] = 999;
    const k = claimKeys(by);
    g.flags[k.at] = g.byName[ground].id; g.flags[k.on] = Object.keys(g.nations).indexOf(nat) + 1; g.flags[k.nth] = 0; g.flags[k.wakes] = 1;
    return { g, c: dealtClaim(g, by)! };
  }
  const rowOf = (g: Game, who: RegExp): Row | null => { TC.load(saveGame(g)); return TC.view().todo.find((r) => who.test(r.t)) ?? null; };

  it('a demand for a colony names the divisions that hold it off, and the border watch that ends it (claims.ts claimGuard, find 2)', () => {
    // (Portugal's Luso in Angola, beside the Belgian Congo: no front of Belgium's own army reaches it, so the claim goes by
    // the troops on the ground alone. The row said "It weighs the troops you keep at Luso", twice on the page, and no more.)
    const { g, c } = stage('POR', 4, 'BEL', 'Luso');
    for (const u of [...g.byName.Luso.units]) removeCorps(g, u);
    expect(g.byName.Luso.overseas).toBeTruthy();
    expect(C.thin).toBe(2);
    expect(claimGuard(g, c)).toEqual({ near: 0, want: 0, more: 3, watched: 0, watch: true, apart: { stand: 0, most: 2 } });
    expect(moment(g, c)).toBe('it is held by a handful of troops');
    claimsMonth(g);
    expect(g.flags[`amb:${c.id}`]).toBe(g.turn);
    const needs = 'It goes for Luso only while no more than 2 divisions stand there: your staff reckons 3 more divisions there would hold it off, or a border watch alone.';
    const shown = rowOf(g, /BELGIUM/)!;
    expect(shown).toMatchObject({ k: 'page:abroad', t: 'BELGIUM DEMANDS LUSO', tone: 1 });
    expect(shown.tip).toMatch(/^Belgium demands Luso and may march for it from \w+ \d{4} on\. /);
    expect(shown.tip.endsWith(`${needs} A press opens ARMS AND THE BORDER, where a watch is kept.`)).toBe(true);
    TC.load(saveGame(g));
    const lines = TC.page('abroad')!.sections.find((x) => x.heading === 'THE BORDER WATCH')!.rows.find((r) => /DEMANDS/.test(r.title ?? ''))!.lines;
    expect(lines.length).toBe(2);
    expect(lines[0]).toMatch(/^It may march from \w+ \d{4} on\. Its staff counts none of your divisions at Luso\.$/);
    expect(lines[1]).toBe(needs);
    // (two divisions there are still a handful; the third holds it off, and so does a watch with nobody there)
    const two = twin(g);
    addCorps(two, 'POR', 'Colonial Corps', 'inf', 2, 'Luso', {});
    expect(claimGuard(two, dealtClaim(two, 'BEL')!)).toMatchObject({ more: 1, apart: { stand: 2, most: 2 } });
    expect(moment(two, dealtClaim(two, 'BEL')!)).toBe('it is held by a handful of troops');
    const three = twin(g);
    addCorps(three, 'POR', 'Colonial Corps', 'inf', 3, 'Luso', {});
    expect(claimGuard(three, dealtClaim(three, 'BEL')!)).toMatchObject({ more: 0, watch: true, apart: { stand: 3, most: 2 } });
    expect(moment(three, dealtClaim(three, 'BEL')!)).toBeNull();
    const kept = twin(g);
    expect(orderWatch(kept, 'POR', true)).toBeNull();
    expect(claimGuard(kept, dealtClaim(kept, 'BEL')!)).toMatchObject({ more: 0, watch: false, apart: { stand: 0, most: 2 } });
    expect(moment(kept, dealtClaim(kept, 'BEL')!)).toBeNull();
    // (held off, the row and the page name the ground: there is no frontier, and no odds, to speak of)
    const eased = rowOf(kept, /BELGIUM/)!;
    expect(eased.t).toBe('BELGIUM IS HELD OFF AT LUSO');
    expect(eased.tip).toMatch(/^Belgium still demands Luso, and no longer finds it thinly held\. Hold it as it is and it lets the demand rest in (a month|\d+ months)\.$/);
    TC.load(saveGame(kept));
    const calm = TC.page('abroad')!.sections.find((x) => x.heading === 'THE BORDER WATCH')!.rows.find((r) => /DEMANDS/.test(r.title ?? ''))!.lines;
    expect(calm[0]).toBe('It no longer finds Luso thinly held. Its staff counts none of your divisions at Luso, and a border watch kept.');
    expect(calm[1]).toMatch(/^Hold Luso as it is and it lets the demand rest in /);
    // (a frontier at home reads as it did: Bolivia's Tarija has a front, and no count of that kind)
    const home = staged();
    expect(claimGuard(home.g, home.c)!.apart).toBeUndefined();
  }, 600000);

  it('nobody demands his capital: a country of one province is not asked for all it has (claims.ts notOnPlayer, find 4)', () => {
    // (Lithuania, one province: Poland is a match for it and under twice its strength, so nothing else bars the claim)
    const seat = seated(5, true, 'LIT', 3), at = seat.regions[seat.nations.LIT.capital].name;
    expect(seat.regions.filter((r) => r.owner === 'LIT').length).toBe(1);
    const { g, c } = stage('LIT', 3, 'POL', at);
    for (const u of [...g.byName[at].units]) removeCorps(g, u);
    expect(matches(g, 'POL', 'LIT')).toBe(true);
    expect(mapStrength(g, 'POL') * P.even).toBeLessThanOrEqual(mapStrength(g, 'LIT'));
    expect(moment(g, c)).toBeNull();
    opening(g, P.year + 3);
    expect(g.flags[`amb:${c.id}`]).toBeUndefined();
    expect(g.flags[`amb:ask:${c.id}`]).toBeUndefined();
    expect(cards(g, 'A claim on your ground').concat(cards(g, 'A neighbour demands your ground'))).toEqual([]);
    expect(atWar(g, 'POL', 'LIT')).toBe(false);
    // (a border province that is no capital is demanded as before: the staged Tarija)
    const b = staged();
    expect(moment(b.g, b.c)).toBe('the frontier is thinly held');
  }, 600000);

  it('a neighbour at war with somebody else is not the one sent him, on the first day or in the months after (sandclaims.ts claimOnPlayer and sendAgain, find 3)', () => {
    const was = P.share;
    P.share = 1;
    try {
      const g = seated(5, true, 'BOL', 17), onMe = (x: Game): DealtClaim[] => dealtClaims(x).filter((c) => c.on === 'BOL');
      const due = (x: Game): DealtClaim[] => onMe(x).filter((c) => c.wakes <= P.to && !x.nations[c.nat].atWar.length);
      // (the first day sent one, and kept the month it wakes)
      expect(g.nations.BOL.atWar).toEqual([]);
      const sent = due(g);
      expect(sent.length).toBeGreaterThan(0);
      const first = g.flags['ns:onp'];
      expect(first).toBeGreaterThanOrEqual(P.from);
      expect(first).toBeLessThanOrEqual(P.to);
      expect(Math.min(...sent.map((c) => c.wakes))).toBeLessThanOrEqual(first);
      // (while it may still come, the month's second look changes nothing)
      const calm = twin(g);
      renewClaims(calm);
      expect(onMe(calm)).toEqual(onMe(g));
      expect(calm.flags['ns:onp']).toBe(first);
      // (everybody due goes to war with somebody else: another neighbour at peace is turned his way, for a month still ahead)
      const busy = twin(g), third = (x: string): string => Object.keys(busy.nations).find((y) => y !== x && y !== 'BOL' && busy.nations[y].alive && !busy.nations[y].dormant && !atWar(busy, x, y) && !['ARG', 'BRA', 'CHL', 'PER', 'PAR'].includes(y))!;
      for (const c of sent) war(busy, c.nat, third(c.nat));
      busy.turn = 2;
      renewClaims(busy);
      const next = due(busy);
      expect(next.length).toBeGreaterThan(0);
      for (const c of next) { expect(sent.map((x) => x.nat)).not.toContain(c.nat); expect(c.wakes).toBeGreaterThan(busy.turn); expect(c.wakes).toBeLessThanOrEqual(P.to); expect(busy.byName[c.name].cap).toBeFalsy(); }
      expect(busy.flags['ns:onp']).toBe(first);
      // (and on the first day itself nobody at war is chosen, though it holds a claim on him already)
      const day = twin(g);
      for (const c of sent) war(day, c.nat, third(c.nat));
      for (const c of onMe(day)) if (!sent.some((x) => x.nat === c.nat)) for (const k of Object.values(claimKeys(c.nat))) delete day.flags[k];
      claimOnPlayer(day, 'BOL');
      for (const c of due(day)) expect(sent.map((x) => x.nat)).not.toContain(c.nat);
      for (const c of sent) expect(dealtClaim(day, c.nat)!.wakes).toBe(c.wakes);
      // (over for good once a demand has been shown him, once he is at war, and once the months have passed)
      const told = twin(g);
      told.flags[`amb:ask:${sent[0].id}`] = told.turn;
      renewClaims(told);
      expect(told.flags['ns:onp']).toBeUndefined();
      const late = twin(busy);
      for (const c of due(late)) war(late, c.nat, third(c.nat));
      late.turn = P.to;
      const n = onMe(late).length;
      renewClaims(late);
      expect(late.flags['ns:onp']).toBeUndefined();
      expect(due(late)).toEqual([]);
      expect(onMe(late).length).toBeLessThanOrEqual(n);
      const fought = twin(g);
      war(fought, 'BOL', 'PAR');
      renewClaims(fought);
      expect(fought.flags['ns:onp']).toBeUndefined();
    } finally { P.share = was; }
    // (in a campaign whose seed sends nobody, nothing is kept and nothing looked for)
    const none = Array.from({ length: 60 }, (_, i) => i + 1).find((seed) => scriptDraw({ seed } as Game, 'onplayer') >= P.share)!;
    const quiet = seated(5, true, 'BOL', none);
    expect(quiet.flags['ns:onp']).toBeUndefined();
  }, 600000);
});
