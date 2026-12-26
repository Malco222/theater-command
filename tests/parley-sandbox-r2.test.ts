// Peace by asking where nothing is scripted (release 2, src/campaign/parley.ts 'sand'; 24 December 2026). At Anything
// goes with its switch on, the wars are dealt by the seed and any two countries may be in one, so the rule reads every
// war of the player's own country there, and three of its numbers are the sandbox's own: four months running, a navy
// of a few small ships (or any navy at a country with no shore) cannot come at you by sea, and every province counts as
// ground, with a small country asked for a share of what it owns. Here: Bolivia against Paraguay from the first claim
// to the peace and its truce, the sea read for a country with no shore and for small navies, the lead by a country's
// size, the words of the card, and that at every other stop, and at Anything goes with the switch off, the rule reads
// exactly as it did. And a war a neighbour began for a province it claims of the player's (sandclaims.ts): it offers
// peace for that province alone the month it takes it, or for nothing once its march has failed for a year, and while
// it fights him alone its army attacks nothing else of his and stands on the province for a season.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, atWar, capture, createGame, removeCorps, setWar } from '../src/campaign/game';
import { goalOf } from '../src/campaign/goals';
import { SANDBOX, claimKeys, dealtClaim, noScript } from '../src/campaign/noscript';
import {
  PARLEY, parleyAsk, parleyCard, parleyFoes, parleyGround, parleyLead, parleyMonth, parleyMonths, parleyNeed, parleyOffer, parleyOn, parleyRead,
  claimAims, claimShut, parleyAccept, parleySea, parleySettle, parleySigns, parleyTaken, parleyView, setParley, truceBars, truceLeft,
} from '../src/campaign/parley';
import { setNoscript } from '../src/campaign/sandbox';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { title: string; headline: string; note: string; sections: { heading: string; rows: { nat: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; view(): { pages: { id: string }[] }; page(id: string): Page | null; act(a: string): { ok: boolean; note: string } } }).TC;

/** A grand campaign on the whole world, seated as told, at a stop of the dial, the sandbox's switch on or off, Peace by asking on. */
function seated(nat: string, stop = 5, sand = true, seed = 17): Game {
  const g = startOpen(createGame(seed, nat));
  if (stop !== 3) g.flags.hist = stop;
  if (sand) setNoscript(g, true);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  return g;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
const worn = (g: Game, nat: string, str: number): void => { for (const c of g.corps) if (c.nat === nat && !c.dead) c.str = str; };
/** The ground taken and held: nobody of the old holder left on it, and a corps of the taker's standing there. */
function hold(g: Game, name: string, by: string): void {
  take(g, [name], by);
  const like = g.corps.find((c) => c.nat === by && !c.dead && c.kind !== 'fort')!;
  addCorps(g, by, 'Army of the frontier', like.kind, 4, name, {});
}
/** A country's provinces that are not its capital and have no worth of their own, those beside the other's ground first. */
const plain = (g: Game, of: string, beside: string): string[] =>
  g.regions.filter((r) => r.owner === of && r.ctrl === of && !r.cap && !r.vp).sort((a, b) => Number(b.nb.some((j) => g.regions[j].ctrl === beside)) - Number(a.nb.some((j) => g.regions[j].ctrl === beside)) || a.id - b.id).map((r) => r.name);
/** The war between two that the first day did not deal: at war as the campaign's own declaration leaves them. */
function war(g: Game, a: string, b: string): void { if (!atWar(g, a, b)) { setWar(g, a, b); g.flags[`war:${a}:${b}`] = g.turn; } }

describe('where it reads at Anything goes', () => {
  it('any war of the player\'s own country, with the sandbox\'s switch on; with it off, and at every other stop, only Japan\'s', () => {
    const g = seated('BOL');
    expect(noScript(g)).toBe(true);
    expect(parleyOn(g)).toBe(true);
    war(g, 'BOL', 'PAR');
    expect(parleyFoes(g)).toContain('PAR');
    expect(parleyCard(g, 'PAR')).not.toBeNull();
    expect(parleyNeed(g)).toBe(PARLEY.sand.months);
    for (const [stop, sand] of [[5, false], [3, true], [4, true]] as const) {
      const h = seated('BOL', stop, sand);
      war(h, 'BOL', 'PAR');
      expect(noScript(h), `${stop}`).toBe(false);
      expect(parleyFoes(h), `${stop}`).toEqual([]);
      expect(parleyCard(h, 'PAR'), `${stop}`).toBeNull();
      expect(parleyView(h), `${stop}`).toBeNull();
      expect(parleyNeed(h), `${stop}`).toBe(PARLEY.months);
      expect(parleyLead(h, 'PAR'), `${stop}`).toBe(PARLEY.lead);
      // (and a province with no worth counts for nothing there, as before)
      take(h, plain(h, 'PAR', 'BOL').slice(0, 1), 'BOL');
      expect(parleyGround(h, 'BOL', 'PAR')).toMatchObject({ lost: 0, taken: 0, met: false });
    }
  }, 600000);
});

describe('the three conditions where nothing is scripted', () => {
  it('by sea: no navy comes at a country with no shore, and a few small ships carry no army over', () => {
    const g = seated('BOL');
    // (Chile's navy is a small one, Britain's is not; Bolivia has no shore, Peru has one)
    const chile = parleySea(g, 'BOL', 'CHL'), britain = parleySea(g, 'BOL', 'UK');
    expect(chile.his).toBeGreaterThan(0);
    expect(chile.his).toBeLessThan(PARLEY.sand.fleet);
    expect(britain.his).toBeGreaterThan(PARLEY.sand.fleet);
    expect(chile.yours).toBe(0);
    expect(chile.met).toBe(true);
    expect(britain.met).toBe(true);
    expect(parleySea(g, 'PER', 'CHL').met).toBe(true);
    expect(parleySea(g, 'PER', 'UK').met).toBe(false);
    // (the same map with the switch off: the old reading, by which Bolivia could never have peace of Chile)
    setNoscript(g, false);
    expect(parleySea(g, 'BOL', 'CHL').met).toBe(false);
    expect(parleySea(g, 'BOL', 'UK').met).toBe(false);
    expect(parleySea(g, 'PER', 'CHL').met).toBe(false);
  }, 600000);

  it('ground: every province counts, and a small country is asked for a share of what it owns', () => {
    const g = seated('BOL');
    expect(parleyLead(g, 'PAR')).toBe(1);
    for (const big of ['USA', 'UK', 'SOV', 'JAP', 'GER']) expect(parleyLead(g, big), big).toBe(PARLEY.lead);
    const mid = ['BOL', 'PER', 'CHL', 'HUN', 'GRE'].map((n) => parleyLead(g, n));
    for (const k of mid) { expect(k).toBeGreaterThanOrEqual(1); expect(k).toBeLessThanOrEqual(PARLEY.lead); }
    expect(Math.max(...mid)).toBeGreaterThan(1);
    war(g, 'BOL', 'PAR');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 0, taken: 0, met: false });
    // (not yet: the card names what would count, each place with its number)
    const card = parleyCard(g, 'PAR')!;
    expect(card.rows[2].met).toBe(false);
    expect(card.rows[2].now).toMatch(/You are 1 short/);
    expect(card.rows[2].now).toMatch(/\(1\)/);
    expect(card.label).toContain(`${PARLEY.sand.months} months running`);
    const [chaco] = plain(g, 'PAR', 'BOL');
    take(g, [chaco], 'BOL');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 1, taken: 0, met: true });
    // (and what Paraguay takes of Bolivia's counts against it)
    take(g, plain(g, 'BOL', 'PAR').slice(0, 1), 'PAR');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 1, taken: 1, met: false });
  }, 600000);
});

describe('Bolivia against Paraguay: the ground won, and then a peace', () => {
  it('four months with the ground held and Paraguay\'s army beaten at the front, and Paraguay offers peace; asked, it signs, and a truce follows', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    const [chaco] = plain(g, 'PAR', 'BOL');
    hold(g, chaco, 'BOL');
    // (an army as strong as Bolivia's at the front: no peace, however long)
    opening(g, 6);
    const even = parleyRead(g, 'BOL', 'PAR');
    if (!even.land) { expect(parleyMonths(g, 'PAR')).toBe(0); expect(parleySigns(g, 'PAR')).toBe(false); expect(parleyAsk(g, 'PAR').ok).toBe(false); }
    worn(g, 'PAR', 0.15);
    expect(parleyRead(g, 'BOL', 'PAR')).toEqual({ sea: true, land: true, ground: true, all: true });
    const from = g.flags['parley:n:BOL:PAR'] ?? 0;
    if (!from) {
      opening(g, PARLEY.sand.months - 1);
      expect(parleySigns(g, 'PAR')).toBe(false);
      expect(parleyAsk(g, 'PAR').said).toMatch(/will not talk yet/);
      opening(g);
    }
    expect(parleyMonths(g, 'PAR')).toBeGreaterThanOrEqual(PARLEY.sand.months);
    expect(parleySigns(g, 'PAR')).toBe(true);
    expect(parleyOffer(g, 'PAR')).toBe(true);
    expect(g.headlines.some((h) => /Paraguay offers peace/.test(h.head ?? ''))).toBe(true);
    const card = parleyCard(g, 'PAR')!;
    expect(card.signs).toBe(true);
    expect(card.lines.join(' ')).toContain(`You would keep ${chaco}`);
    // (a save keeps the count and the offer)
    const again = loadGame(saveGame(g))!;
    expect(parleyCard(again, 'PAR')).toEqual(card);
    // (the bold goal asks for Paraguay beaten only where Paraguay is the quarrel; whichever it is, the short one is not undone by a peace)
    const short = goalOf(g, 'BOL', 'short');
    const said = parleyAsk(g, 'PAR');
    expect(said.ok).toBe(true);
    expect(said.said).toMatch(/makes peace with Paraguay and keeps/);
    expect(atWar(g, 'BOL', 'PAR')).toBe(false);
    expect(g.byName[chaco]).toMatchObject({ owner: 'BOL', ctrl: 'BOL' });
    expect(truceLeft(g, 'BOL', 'PAR')).toBe(PARLEY.truce);
    expect(truceBars(g, 'PAR', 'BOL')).toBe(true);
    expect(goalOf(g, 'BOL', 'short')).toEqual(short);
    expect(parleyView(g)!.truces.map((t) => t.nat)).toEqual(['PAR']);
  }, 600000);

  it('a Paraguay that has taken as much as it lost does not sign, and neither does one whose army still stands at the front', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    hold(g, plain(g, 'PAR', 'BOL')[0], 'BOL');
    take(g, plain(g, 'BOL', 'PAR').slice(0, 1), 'PAR');
    worn(g, 'PAR', 0.15);
    opening(g, 8);
    expect(parleySigns(g, 'PAR')).toBe(false);
    expect(parleyAsk(g, 'PAR').said).toMatch(/has not lost more ground to you than it has taken from you/);
    const h = seated('BOL');
    war(h, 'BOL', 'PAR');
    hold(h, plain(h, 'PAR', 'BOL')[0], 'BOL');
    worn(h, 'BOL', 0.15);
    opening(h, 8);
    expect(parleyRead(h, 'BOL', 'PAR').land).toBe(false);
    expect(parleySigns(h, 'PAR')).toBe(false);
    expect(parleyAsk(h, 'PAR').said).toMatch(/can still come at you by land/);
  }, 600000);
});

describe('what the player reads (campaign-bridge.ts)', () => {
  it('the room PEACE TALKS opens for a small war, says four months, and its button makes the peace', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    const [chaco] = plain(g, 'PAR', 'BOL');
    hold(g, chaco, 'BOL');
    worn(g, 'PAR', 0.15);
    opening(g, 2);
    TC.load(saveGame(g));
    expect(TC.view().pages.map((p) => p.id)).toContain('peace');
    let page = TC.page('peace')!;
    expect(page.note).toContain(`for ${PARLEY.sand.months} months running`);
    let row = page.sections[0].rows.find((r) => r.nat === 'PAR')!;
    expect(row.lines.join(' ')).toMatch(/It cannot come at you by sea: Yes\./);
    expect(row.lines.join(' ')).toContain(`2 of ${PARLEY.sand.months} months.`);
    expect(row.lines.join(' ')).not.toMatch(/undefined|NaN|\{|\}|\bPAR\b|\bBOL\b/);
    expect(TC.act('parley:ask:PAR')).toMatchObject({ ok: false });
    // (the Options switch says where it reads)
    expect(TC.act('parleyrule:on').note).toContain('At Anything goes it reads every war of yours');
    opening(g, PARLEY.sand.months - 2);
    TC.load(saveGame(g));
    page = TC.page('peace')!;
    row = page.sections[0].rows.find((r) => r.nat === 'PAR')!;
    expect(row.lines.join(' ')).toMatch(new RegExp(`You would keep (the )?${chaco}`));
    expect(row.buttons[0].act).toBe('parley:accept:PAR');
    const done = TC.act('parley:accept:PAR');
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/makes peace with Paraguay/);
    const after = loadGame(TC.save().text)!;
    expect(atWar(after, 'BOL', 'PAR')).toBe(false);
    expect(after.byName[chaco].owner).toBe('BOL');
  }, 600000);
});

describe('a war a neighbour began for a claim on the player (parley.ts parleySettle)', () => {
  /** Paraguay holds a claim on a province of the player's Bolivia along its border, and has marched for it: the claim as sandclaims.ts keeps it, the war as claims.ts leaves it. */
  function marched(stop = 5, sand = true, claim = true): { g: Game; id: string; ground: string } {
    const g = seated('BOL', stop, sand);
    const ground = plain(g, 'BOL', 'PAR')[0], k = claimKeys('PAR');
    expect(g.byName[ground].nb.some((j) => g.regions[j].ctrl === 'PAR')).toBe(true);
    g.flags[k.at] = g.byName[ground].id; g.flags[k.on] = Object.keys(g.nations).indexOf('BOL') + 1; g.flags[k.nth] = 0; g.flags[k.wakes] = 1;
    const id = dealtClaim(g, 'PAR')!.id;
    war(g, 'PAR', 'BOL');
    if (claim) g.flags[`amb:go:${id}`] = g.turn;
    return { g, id, ground };
  }
  const stand = PARLEY.sand.stand;

  it('offers peace for the province it claimed as its month ends, the month it takes it, and gives back the rest', () => {
    const { g, id, ground } = marched();
    expect(parleySettle(g, 'PAR')).toBeNull();
    // (Paraguay holds what it claimed and one province more; Bolivia has taken one of Paraguay's)
    const more = plain(g, 'BOL', 'PAR').filter((n) => n !== ground)[0], won = plain(g, 'PAR', 'BOL')[0];
    hold(g, ground, 'PAR');
    hold(g, more, 'PAR');
    hold(g, won, 'BOL');
    // (taken this month: it would sign for it if asked, and its offer is made as its own month ends, turn.ts; once only)
    expect(PARLEY.sand.held).toBe(0);
    expect(parleyRead(g, 'BOL', 'PAR').all).toBe(false);
    expect(parleySettle(g, 'PAR')).toMatchObject({ kind: 'claim', id });
    expect(parleySigns(g, 'PAR')).toBe(true);
    expect(parleyOffer(g, 'PAR')).toBe(false);
    const before = g.headlines.length;
    parleyTaken(g, 'ARG');
    expect(g.headlines.length).toBe(before);
    parleyTaken(g, 'PAR');
    expect(parleyOffer(g, 'PAR')).toBe(true);
    expect(g.headlines.length).toBe(before + 1);
    parleyTaken(g, 'PAR');
    opening(g);
    expect(g.headlines.length).toBe(before + 1);
    const news = g.headlines[g.headlines.length - 1];
    expect(news.head).toBe('Paraguay offers peace');
    expect(news.text).toContain(`it keeps ${ground}, the ground it claimed, and gives back everything else it has taken`);
    // (he holds ground of Paraguay's own: its army waits for nobody, and nothing says it does)
    expect(news.text).not.toContain('goes no further');
    const card = parleyCard(g, 'PAR')!;
    expect(card).toMatchObject({ signs: true, offer: true });
    // (and what that means is said with it: the war in full, and what of his its army can reach)
    expect(card.offered).toMatch(new RegExp(`^Paraguay has offered you peace\\. The offer stands while it holds ${ground}\\. Its army no longer waits for your answer\\. It fights the war in full now and can reach [^.]+\\.$`));
    expect(card.urgent).toBe(true);
    // (and the one he took of Paraguay's is named among what goes back)
    expect(card.terms).toEqual([`Paraguay would keep ${ground}, the ground it claimed. Everything else either side has taken goes back to its owner.`, `You would hand back ${won}.`]);
    expect(card.tips!.accept).toContain(`You would hand back ${won}.`);
    expect(card.tips!.accept).toContain(`Paraguay keeps ${ground}`);
    expect(card.lines.join(' ')).not.toMatch(/undefined|NaN|\{|\}|\bPAR\b|\bBOL\b|Each side keeps the ground it holds/);
    // (a save keeps the months held and the offer)
    expect(parleyCard(loadGame(saveGame(g))!, 'PAR')).toEqual(card);
    const said = parleyAccept(g, 'PAR');
    expect(said.ok).toBe(true);
    expect(said.said).toContain(`makes peace with Paraguay and gives up ${ground}. It hands back the ${won}. It gets back ${more}.`);
    expect(atWar(g, 'BOL', 'PAR')).toBe(false);
    expect(g.byName[ground]).toMatchObject({ owner: 'PAR', ctrl: 'PAR' });
    expect(g.byName[more]).toMatchObject({ owner: 'BOL', ctrl: 'BOL' });
    expect(g.byName[won]).toMatchObject({ owner: 'PAR', ctrl: 'PAR' });
    expect(truceLeft(g, 'BOL', 'PAR')).toBe(PARLEY.truce);
    expect(truceBars(g, 'PAR', 'BOL')).toBe(true);
    expect(g.flags[`amb:done:${id}`]).toBe(g.turn);
    expect(Object.keys(g.flags).filter((k) => /^parley:(offer|held|why|n):/.test(k))).toEqual([]);
  }, 600000);

  it('withdraws the offer when he takes the province back, and asked then it will not sign', () => {
    const { g, ground } = marched();
    hold(g, ground, 'PAR');
    parleyTaken(g, 'PAR');
    expect(parleyOffer(g, 'PAR')).toBe(true);
    expect(g.headlines[g.headlines.length - 1].text).toContain('Its army goes no further for now: PEACE TALKS says for how long.');
    // (taken back within the month: the offer he reaches for is gone, with its news)
    hold(g, ground, 'BOL');
    const h = loadGame(saveGame(g))!;
    const said = parleyAccept(h, 'PAR');
    expect(said.ok).toBe(false);
    expect(said.said).toContain(`Paraguay withdraws its offer of peace: it no longer holds ${ground}.`);
    expect(parleyOffer(h, 'PAR')).toBe(false);
    expect(atWar(h, 'BOL', 'PAR')).toBe(true);
    // (or as the month turns)
    opening(g);
    expect(parleyOffer(g, 'PAR')).toBe(false);
    expect(g.headlines[g.headlines.length - 1].text).toContain(`it no longer holds ${ground}`);
    expect(parleySettle(g, 'PAR')).toBeNull();
    expect(parleyCard(g, 'PAR')!).toMatchObject({ signs: false, offer: false });
    expect(parleyAsk(g, 'PAR').ok).toBe(false);
    // (and held again, its offer is made again as the month turns, where its own month did not say it)
    hold(g, ground, 'PAR');
    expect(parleyOffer(g, 'PAR')).toBe(false);
    opening(g);
    expect(parleyOffer(g, 'PAR')).toBe(true);
  }, 600000);

  it('asks for no ground once its march has failed for a year, but not while it stands on any ground of his', () => {
    const { g, id, ground } = marched();
    const more = plain(g, 'BOL', 'PAR').filter((n) => n !== ground)[0];
    opening(g, PARLEY.sand.tired - 1);
    expect(parleySettle(g, 'PAR')).toBeNull();
    hold(g, more, 'PAR');
    opening(g);
    expect(parleySettle(g, 'PAR')).toBeNull();
    expect(parleyOffer(g, 'PAR')).toBe(false);
    hold(g, more, 'BOL');
    opening(g);
    expect(parleySettle(g, 'PAR')).toMatchObject({ kind: 'tired', id });
    expect(parleyOffer(g, 'PAR')).toBe(true);
    expect(g.headlines[g.headlines.length - 1].text).toContain(`its march for ${ground} has come to nothing, and it asks for no ground`);
    const card = parleyCard(g, 'PAR')!;
    expect(card.terms).toEqual(['No ground would change hands: whatever either side has taken goes back to its owner.']);
    expect(card.offered).toBe('Paraguay has offered you peace. The offer stands while it holds no ground of yours.');
    const own = g.regions.filter((r) => r.owner === 'BOL').length;
    expect(parleyAccept(g, 'PAR')).toMatchObject({ ok: true });
    expect(atWar(g, 'BOL', 'PAR')).toBe(false);
    expect(g.regions.filter((r) => r.owner === 'BOL' && r.ctrl === 'BOL').length).toBe(own);
    expect(g.flags[`amb:done:${id}`]).toBe(g.turn);
    expect(truceBars(g, 'PAR', 'BOL')).toBe(true);
  }, 600000);

  it('says what he would hand back where it asks for no ground and he has taken some of its own', () => {
    // (Anything goes, Turkey, November 1941: Iran "asks for no ground", and signing it gave back eight provinces just taken.)
    const { g, ground } = marched(), won = plain(g, 'PAR', 'BOL')[0];
    // (taken late: held for its months of three times Yes, he would sign keeping it)
    opening(g, PARLEY.sand.tired - 1);
    hold(g, won, 'BOL');
    opening(g);
    expect(parleySettle(g, 'PAR')).toMatchObject({ kind: 'tired' });
    const told = g.headlines[g.headlines.length - 1].text, card = parleyCard(g, 'PAR')!;
    expect(told).toContain(`its march for ${ground} has come to nothing, and it asks for none of your ground. You would hand back the ${won}.`);
    expect(card.terms).toEqual([`You would hand back ${won}.`]);
    expect(card.tips!.accept).toContain(`you hand back ${won}, and a truce of ${PARLEY.truce} months follows`);
    expect(card.tips!.chip).toContain(`you would hand back ${won}`);
    expect([told, ...card.lines, ...Object.values(card.tips!)].join(' ')).not.toMatch(/undefined|NaN|\{|\}|\bPAR\b|\bBOL\b|o ground (would )?change/);
    expect(parleyAccept(g, 'PAR').said).toContain(`makes peace with Paraguay and hands back the ${won}.`);
    expect(g.byName[won]).toMatchObject({ owner: 'PAR', ctrl: 'PAR' });
  }, 600000);

  it('reads nothing of it at another stop, with the sandbox\'s switch off, or in a war that was nobody\'s claim', () => {
    for (const [stop, sand, claim] of [[3, true, true], [5, false, true], [5, true, false]] as const) {
      const { g, ground } = marched(stop, sand, claim);
      expect(claimAims(g, 'PAR'), `${stop} ${sand} ${claim}`).toBeNull();
      for (const r of g.regions) if (r.ctrl === 'BOL') expect(claimShut(g, 'PAR', r), `${stop} ${sand} ${claim} ${r.name}`).toBe(false);
      hold(g, ground, 'PAR');
      parleyTaken(g, 'PAR');
      expect(parleyOffer(g, 'PAR'), `${stop} ${sand} ${claim}`).toBe(false);
      opening(g, PARLEY.sand.tired + 2);
      expect(parleySettle(g, 'PAR'), `${stop} ${sand} ${claim}`).toBeNull();
      expect(parleySigns(g, 'PAR'), `${stop} ${sand} ${claim}`).toBe(false);
      expect(parleyOffer(g, 'PAR'), `${stop} ${sand} ${claim}`).toBe(false);
      expect(Object.keys(g.flags).filter((k) => /^parley:(held|why):/.test(k)), `${stop} ${sand} ${claim}`).toEqual([]);
    }
  }, 600000);

  it('PEACE TALKS says the offer and its terms, and its button makes that peace', () => {
    const { g, ground } = marched();
    const more = plain(g, 'BOL', 'PAR').filter((n) => n !== ground)[0];
    hold(g, ground, 'PAR');
    hold(g, more, 'PAR');
    parleyTaken(g, 'PAR');
    TC.load(saveGame(g));
    expect(TC.view().pages.map((p) => p.id)).toContain('peace');
    const page = TC.page('peace')!;
    expect(page.headline).toBe('Paraguay has offered you peace.');
    expect(page.note).toContain('A neighbour that marched on you for a province it claims will sign sooner: for that province alone as soon as it holds it');
    expect(page.note).toContain(`its army attacks nothing but that province, and stands for ${stand} months once it has it`);
    expect(page.note).toContain(`once its war is ${PARLEY.sand.tired} months old`);
    const row = page.sections[0].rows.find((r) => r.nat === 'PAR')!;
    const text = row.lines.join(' ');
    expect(text).toContain(`The offer stands while it holds ${ground}. Its army goes no further this month or the next ${stand - 1}.`);
    expect(text).toContain(`Paraguay would keep ${ground}, the ground it claimed.`);
    expect(text).not.toMatch(/undefined|NaN|\{|\}|\bPAR\b|\bBOL\b|Each side keeps the ground it holds|while all three hold/);
    expect(row.buttons[0]).toMatchObject({ act: 'parley:accept:PAR', ok: true });
    expect(row.buttons[0].tip).toContain(`Paraguay keeps ${ground}, everything else either side has taken goes back to its owner`);
    const done = TC.act('parley:accept:PAR');
    expect(done.ok).toBe(true);
    expect(done.note).toContain(`gives up ${ground}`);
    const after = loadGame(TC.save().text)!;
    expect(atWar(after, 'BOL', 'PAR')).toBe(false);
    expect(after.byName[ground].owner).toBe('PAR');
    expect(after.byName[more]).toMatchObject({ owner: 'BOL', ctrl: 'BOL' });
  }, 600000);

  it('while it fights him alone its army may attack only what it claimed, stands on it for a season, and then fights on (claimAims)', () => {
    const { g, ground } = marched();
    const mine = (): string[] => g.regions.filter((r) => r.ctrl === 'BOL').map((r) => r.name);
    const shut = (): string[] => mine().filter((n) => claimShut(g, 'PAR', g.byName[n]));
    // (before it has the province: that province and nothing else of his)
    expect(claimAims(g, 'PAR')).toEqual([ground]);
    expect(shut()).toEqual(mine().filter((n) => n !== ground));
    expect(shut().length).toBeGreaterThan(3);
    // (nobody else is held back, and no ground but his: Argentina's army, Paraguay's own provinces)
    for (const r of g.regions) if (r.ctrl !== 'BOL') expect(claimShut(g, 'PAR', r), r.name).toBe(false);
    for (const n of mine()) expect(claimShut(g, 'ARG', g.byName[n]), n).toBe(false);
    // (once it has it: nothing of his, for 'stand' openings of a month, and the card counts them down)
    hold(g, ground, 'PAR');
    parleyTaken(g, 'PAR');
    const said = (): string => parleyCard(g, 'PAR')!.offered.split('. ').slice(2).join('. ');
    expect(claimAims(g, 'PAR')).toEqual([]);
    expect(shut()).toEqual(mine());
    expect(said()).toBe(`Its army goes no further this month or the next ${stand - 1}.`);
    expect(parleyCard(g, 'PAR')!.tips!.chip).toContain('Its army goes no further this month or the next');
    expect(parleyCard(g, 'PAR')!.urgent).toBeUndefined();
    opening(g, stand - 2);
    expect(said()).toBe('Its army goes no further this month or the next.');
    opening(g);
    expect(claimAims(g, 'PAR')).toEqual([]);
    // (the last month it stands: what comes is said a month before it comes, and his list shows the offer in red)
    expect(said()).toMatch(/^Its army goes no further this month\. From next month it fights the war in full and can reach [^.]+\.$/);
    expect(said()).not.toContain('no longer signs');
    expect(parleyCard(g, 'PAR')!.urgent).toBe(true);
    for (const nm of said().replace(/^.* can reach /, '').replace(/\.$/, '').replace(/ and \d+ more$/, '').split(/, | and /)) expect(g.byName[nm], nm).toMatchObject({ ctrl: 'BOL' });
    // (a save keeps the count)
    expect(claimAims(loadGame(saveGame(g))!, 'PAR')).toEqual([]);
    opening(g);
    expect(claimAims(g, 'PAR')).toBeNull();
    expect(shut()).toEqual([]);
    expect(said()).toMatch(/^Its army no longer waits for your answer\. It fights the war in full now and can reach [^.]+\.$/);
    expect(parleyCard(g, 'PAR')!.urgent).toBe(true);
    expect(parleyOffer(g, 'PAR')).toBe(true);
    // (taken back, it is the province again; and held again the season is counted from the start)
    hold(g, ground, 'BOL');
    opening(g);
    expect(claimAims(g, 'PAR')).toEqual([ground]);
    hold(g, ground, 'PAR');
    opening(g);
    expect(claimAims(g, 'PAR')).toEqual([]);
    // (another war of its own, or ground of its own in his hands: it fights in full)
    const h = loadGame(saveGame(g))!;
    war(h, 'PAR', 'ARG');
    expect(claimAims(h, 'PAR')).toBeNull();
    hold(g, plain(g, 'PAR', 'BOL')[0], 'BOL');
    expect(claimAims(g, 'PAR')).toBeNull();
    // (and with Peace by asking switched off there is no offer, and nothing holds its army)
    const off = marched().g;
    setParley(off, false);
    expect(claimAims(off, 'PAR')).toBeNull();
  }, 600000);

  it('the computer\'s army keeps to it: with his frontier empty it walks into the province it claimed and no other while it stands', () => {
    const P = SANDBOX.claims.player, was = P.share;
    P.share = 0;
    try {
      /** Bolivia's army all in its capital, the player only ending his months: what Paraguay holds of his after each of its own. */
      const played = (claim: boolean, months: number): { ground: string; lost: string[][]; offer: boolean } => {
        const { g, ground } = marched(5, true, claim);
        const cap = g.regions[g.nations.BOL.capital];
        for (const c of g.corps.filter((x) => x.nat === 'BOL' && !x.dead && x.reg !== cap.id)) removeCorps(g, c);
        const lost: string[][] = [];
        for (let m = 0; m < months && g.nations.BOL.alive; m++) {
          endHuman(g);
          for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
          beginHuman(g);
          lost.push(g.regions.filter((r) => r.owner === 'BOL' && r.ctrl === 'PAR').map((r) => r.name).sort());
        }
        return { ground, lost, offer: parleyOffer(g, 'PAR') };
      };
      const with_ = played(true, stand), without = played(false, stand);
      // (a war that was nobody's claim: Paraguay takes what lies open)
      expect(without.lost[without.lost.length - 1].length).toBeGreaterThan(1);
      // (the claim's war: the province it marched for, and its offer on the table from the month it took it)
      for (const month of with_.lost) expect(month.filter((n) => n !== with_.ground), month.join(',')).toEqual([]);
      expect(with_.lost[with_.lost.length - 1]).toEqual([with_.ground]);
      expect(with_.offer).toBe(true);
    } finally { P.share = was; }
  }, 1200000);
});
