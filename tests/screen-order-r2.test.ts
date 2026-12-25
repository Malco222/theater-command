// Destroyers sent from one fleet to screen another, in one order (release 2, src/campaign/screenorder.ts; the Pacific
// playtest of 24 December 2026, America's sheet, find A51: "14 carriers sail with 7 destroyers while 172 and 184 sit
// elsewhere ... the only cure offered is SPLIT OFF on one fleet page, sail the piece to the other fleet's harbour, then
// join: three orders over two months, repeated as each carrier arrives. One button wanted."). The player's own three
// orders in one press: every step is a step his own orders could take, and nothing moves where he pressed nothing.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { atSea, inPassage, rebase, sail, shipCount } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { screenBound, screenBoundLine, screenComing, screenNeed, screenOffers, screenWanted, whyNotScreen } from '../src/campaign/screenorder';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, fleetKeptByHand, humanUp, orderFleet, orderScreen, screensFor, stepAI, whyNotSendScreen } from '../src/campaign/turn';
import type { Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A whole-world war with America's player at his first month, September 1939. */
function war(): Game {
  const g = startOpen(createGame(3, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
}
const fleet = (g: Game, name: string): Fleet => g.fleets.find((f) => f.nat === 'USA' && f.name === name)!;
const at = (g: Game, name: string): Region => g.byName[name];
const sea = (g: Game, name: string): number => g.seas.findIndex((z) => z.name === name);
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('screen'));
const news = (g: Game, re: RegExp): string[] => g.headlines.filter((h) => re.test(h.text)).map((h) => h.text);
const ships = (g: Game): number => g.fleets.filter((f) => f.nat === 'USA').reduce((n, f) => n + shipCount(f.ships), 0);

/** The carriers in harbour at San Diego beside the battle fleet, short of ten destroyers; the battle fleet with nineteen to spare. */
function scene(): { g: Game; cv: Fleet; pf: Fleet; af: Fleet; as: Fleet } {
  const g = war();
  const cv = fleet(g, 'Pacific Carrier Fleet'), pf = fleet(g, 'Pacific Fleet'), af = fleet(g, 'Atlantic Fleet'), as = fleet(g, 'Asiatic Fleet');
  expect(sail(g, cv, cv.home, 'port')).toBe(true);
  cv.ships.dd = 5;
  pf.ships.dd = 60;
  return { g, cv, pf, af, as };
}

describe('the screen a fleet wants', () => {
  it('is three destroyers for every two heavy ships, less those it has and those on their way', () => {
    const { g, cv, pf, af, as } = scene();
    expect([cv.ships.cv, cv.ships.ca, cv.ships.bb]).toEqual([4, 6, 0]);
    expect(screenNeed(cv)).toBe(15);
    expect(screenWanted(g, cv)).toBe(10);
    expect(screenNeed(pf)).toBe(41);
    expect(screenWanted(g, pf)).toBe(0);
    // The battle fleet beside it offers ten at once; the fleets oceans away offer what they can spare, later.
    const offers = screenOffers(g, cv);
    expect(offers.map((o) => o.donor.name)).toEqual(['Pacific Fleet', 'Asiatic Fleet', 'Atlantic Fleet']);
    expect(offers[0]).toMatchObject({ n: 10, spare: 19, how: 'now', due: g.turn, words: 'They join it at once.' });
    expect(offers[1]).toMatchObject({ n: 8, spare: 8, how: 'voyage' });
    expect(offers[2]).toMatchObject({ n: 6, spare: 6, how: 'voyage' });
    expect(offers[2].words).toMatch(/^They sail for San Diego, due in \w+ 19\d\d, and join it the month they are in\.$/);
    expect(offers[1].due).toBe(g.turn + 2);
    // A fleet with its screen whole is offered none, and offers none it needs itself.
    expect(screenOffers(g, pf)).toEqual([]);
    pf.ships.dd = 41;
    expect(whyNotScreen(g, cv, pf)).toBe('The Pacific Fleet has no destroyers beyond those its own heavy ships need.');
    expect(screenOffers(g, cv).map((o) => o.donor.name)).toEqual(['Asiatic Fleet', 'Atlantic Fleet']);
    expect(af.ships.dd).toBe(20);
    expect(as.ships.dd).toBe(13);
  });

  it('is not sent by a fleet at work with the convoys, on a voyage, or sent at the enemy this month', () => {
    const { g, cv, pf } = scene();
    pf.stance = 'hunt';
    expect(whyNotScreen(g, cv, pf)).toBe('The Pacific Fleet\'s destroyers are at work hunting submarines: give it another order first.');
    pf.stance = 'escort';
    expect(whyNotScreen(g, cv, pf)).toBe('The Pacific Fleet\'s destroyers are at work with the convoys: give it another order first.');
    pf.stance = 'port';
    pf.attacked = g.turn;
    expect(whyNotScreen(g, cv, pf)).toMatch(/^The Pacific Fleet was sent at the enemy this month/);
    delete pf.attacked;
    expect(whyNotScreen(g, cv, pf)).toBeNull();
    expect(rebase(g, pf, at(g, 'Manila'))).toBe(true);
    expect(inPassage(pf)).toBe(true);
    expect(whyNotScreen(g, cv, pf)).toBe('The Pacific Fleet is on a voyage: it is split once it is in.');
    expect(orderScreen(g, cv.id, pf.id)).toBeNull();
    expect(marks(g)).toEqual([]);
  });
});

describe('one order', () => {
  it('joins them at once where the two fleets lie in the same harbour', () => {
    const { g, cv, pf } = scene();
    const fleets = g.fleets.length, afloat = ships(g);
    const sent = orderScreen(g, cv.id, pf.id)!;
    expect(sent).toMatchObject({ n: 10, joined: true, made: -1 });
    expect(sent.text).toBe('10 destroyers leave the Pacific Fleet and join the Pacific Carrier Fleet: its heavy ships are fully screened.');
    expect([cv.ships.dd, pf.ships.dd]).toEqual([15, 50]);
    expect(g.fleets.length).toBe(fleets);
    expect(ships(g)).toBe(afloat);
    expect(marks(g)).toEqual([]);
    // Nothing more is wanted, so nothing more is offered or sent.
    expect(screensFor(g, cv.id)).toEqual([]);
    expect(whyNotSendScreen(g, cv.id, pf.id)).toBe('The Pacific Carrier Fleet has the destroyers its heavy ships need.');
    expect(orderScreen(g, cv.id, pf.id)).toBeNull();
  });

  it('puts them to sea where the fleet is, from the harbour both are based on, and joins them there', () => {
    const { g, cv, pf } = scene();
    const z = sea(g, 'Hawaiian Approaches');
    expect(sail(g, cv, z, 'patrol')).toBe(true);
    const o = screenOffers(g, cv)[0];
    expect(o).toMatchObject({ n: 10, how: 'now', words: 'They put to sea from San Diego and join it at once.' });
    const sent = orderScreen(g, cv.id, pf.id)!;
    expect(sent.joined).toBe(true);
    expect([cv.ships.dd, pf.ships.dd, cv.zone, cv.stance]).toEqual([15, 50, z, 'patrol']);
    // The battle fleet itself has not stirred.
    expect([pf.stance, pf.port]).toEqual(['port', 'San Diego']);
    expect(marks(g)).toEqual([]);
  });

  it('sends them on a voyage to a fleet oceans away, as a fleet of his own that joins the month it is in', () => {
    const { g, cv, pf } = scene();
    expect(rebase(g, cv, at(g, 'Manila'), true)).toBe(true);
    expect([cv.stance, cv.port]).toEqual(['port', 'Manila']);
    const afloat = ships(g), t0 = g.turn;
    const o = screenOffers(g, cv).find((x) => x.donor.id === pf.id)!;
    expect(o).toMatchObject({ n: 10, how: 'voyage', due: t0 + 2 });
    const sent = orderScreen(g, cv.id, pf.id)!;
    expect(sent).toMatchObject({ n: 10, joined: false });
    expect(sent.text).toMatch(/^10 destroyers leave the Pacific Fleet as the \d\w\w Escort Fleet, due at Manila in November 1939\. They join the Pacific Carrier Fleet the month they are in\.$/);
    const sq = g.fleets.find((f) => f.id === sent.made)!;
    expect([sq.ships.dd, shipCount(sq.ships), sq.stance, sq.port, pf.ships.dd, cv.ships.dd]).toEqual([10, 10, 'passage', 'Manila', 50, 5]);
    expect(fleetKeptByHand(g, sq.id)).toBe(true);
    expect(screenBound(g, sq)?.id).toBe(cv.id);
    expect(screenComing(g, cv).map((f) => f.id)).toEqual([sq.id]);
    expect(screenBoundLine(g, sq)).toBe('Sent to screen the Pacific Carrier Fleet: it joins the month it is in, due in November 1939. Any other order of yours ends that.');
    // With those on their way it wants no more: no second detachment is offered, from any fleet.
    expect(screenWanted(g, cv)).toBe(0);
    expect(screensFor(g, cv.id)).toEqual([]);
    expect(whyNotSendScreen(g, cv.id, pf.id)).toBe('The Pacific Carrier Fleet has the destroyers its heavy ships need, with those on their way.');
    // Nor does a detachment on its errand send destroyers on to a third fleet.
    month(g);
    expect(g.fleets.some((f) => f.id === sq.id)).toBe(true);
    expect(inPassage(sq)).toBe(true);
    expect(cv.ships.dd).toBe(5);
    month(g);
    expect(g.turn).toBe(t0 + 2);
    expect(g.fleets.some((f) => f.id === sq.id)).toBe(false);
    expect(cv.ships.dd).toBe(15);
    expect(ships(g)).toBe(afloat);
    expect(marks(g)).toEqual([]);
    expect(news(g, /join the Pacific Carrier Fleet/)).toEqual(['10 destroyers of the 1st Escort Fleet join the Pacific Carrier Fleet at Manila: its heavy ships are fully screened.']);
  });

  it('follows a fleet that has moved its base while they were on their way', () => {
    const { g, cv, af } = scene();
    expect(rebase(g, cv, at(g, 'Pearl Harbor'), true)).toBe(true);
    af.ships.dd = 30;
    const sent = orderScreen(g, cv.id, af.id)!;
    expect(sent).toMatchObject({ n: 10, joined: false });
    const sq = g.fleets.find((f) => f.id === sent.made)!;
    expect([sq.port, sq.stance]).toEqual(['Pearl Harbor', 'passage']);
    // The carriers go back to San Diego meanwhile.
    expect(rebase(g, cv, at(g, 'San Diego'), true)).toBe(true);
    for (let k = 0; k < 4 && g.fleets.some((f) => f.id === sq.id); k++) month(g);
    expect(g.fleets.some((f) => f.id === sq.id)).toBe(false);
    expect([cv.ships.dd, cv.port, af.ships.dd]).toEqual([15, 'San Diego', 20]);
    expect(marks(g)).toEqual([]);
    expect(news(g, /join the Pacific Carrier Fleet/)).toHaveLength(1);
  });

  it('ends with an order of his own for the detachment, which stays his', () => {
    const { g, cv, pf } = scene();
    expect(rebase(g, cv, at(g, 'Manila'), true)).toBe(true);
    const made = orderScreen(g, cv.id, pf.id)!.made;
    const sq = g.fleets.find((f) => f.id === made)!;
    // He turns it back the same month.
    expect(orderFleet(g, sq.id, sq.home, 'port')).toBe(true);
    month(g);
    month(g);
    month(g);
    expect(g.fleets.some((f) => f.id === sq.id)).toBe(true);
    expect([sq.ships.dd, cv.ships.dd, sq.port]).toEqual([10, 5, 'San Diego']);
    expect(marks(g)).toEqual([]);
    expect(screenBound(g, sq)).toBeNull();
    expect(screenBoundLine(g, sq)).toBe('');
    expect(news(g, /join the Pacific Carrier Fleet/)).toEqual([]);
    // And the carriers are offered destroyers again.
    expect(screenWanted(g, cv)).toBe(10);
  });

  it('is given up, and said so, when the fleet it was sent to is gone', () => {
    const { g, cv, pf } = scene();
    expect(rebase(g, cv, at(g, 'Manila'), true)).toBe(true);
    const made = orderScreen(g, cv.id, pf.id)!.made;
    const sq = g.fleets.find((f) => f.id === made)!;
    g.fleets.splice(g.fleets.indexOf(cv), 1);
    month(g);
    expect(marks(g)).toEqual([]);
    expect(g.fleets.some((f) => f.id === sq.id)).toBe(true);
    expect(news(g, /no longer there/)).toEqual([`The ${sq.name} was sent to screen a fleet that is no longer there: it sails on for Manila and awaits your order.`]);
  });

  it('leaves a war in which he pressed nothing exactly as it was', () => {
    const a = war(), b = war();
    month(a);
    // (The offers are read, month after month, and nothing is ordered.)
    for (const f of b.fleets.filter((x) => x.nat === 'USA')) { screenOffers(b, f); screenBoundLine(b, f); }
    month(b);
    for (const f of b.fleets.filter((x) => x.nat === 'USA')) screenOffers(b, f);
    expect(saveGame(b)).toBe(saveGame(a));
  });
});

describe('the fleet\'s page', () => {
  it('offers the destroyers under DESTROYERS FOR ITS SCREEN, and the press sends them', () => {
    const { g, cv, pf } = scene();
    expect(rebase(g, cv, at(g, 'Pearl Harbor'), true)).toBe(true);
    TC().load(saveGame(g));
    const before = TC().save().text;
    const page = TC().page(`fleet:${cv.id}`);
    expect(TC().save().text).toBe(before);
    expect(page.note).toContain('Badly short of destroyers: it has 5 destroyers where its heavy ships need 15. Another fleet can send them: DESTROYERS FOR ITS SCREEN, below.');
    const sec = page.sections.find((x: { heading: string }) => x.heading === 'DESTROYERS FOR ITS SCREEN');
    expect(page.sections.map((x: { heading: string }) => x.heading).indexOf('DESTROYERS FOR ITS SCREEN')).toBe(1);
    expect(sec.rows.map((r: { title: string }) => r.title)).toEqual(['Pacific Fleet', 'Asiatic Fleet', 'Atlantic Fleet']);
    const row = sec.rows[0];
    expect(row.lines).toEqual(['60 destroyers, 41 of them needed round its own heavy ships. In harbour at San Diego.', 'They come into Pearl Harbor this month and join it at once.']);
    expect(row.buttons).toHaveLength(1);
    expect(row.buttons[0]).toMatchObject({ label: 'SEND 10 DESTROYERS', act: `fleetscreen:${cv.id}:${pf.id}`, ok: true });
    expect(row.buttons[0].tip).toBe('One order for three: they are split off from the Pacific Fleet, brought to the Pacific Carrier Fleet and joined to it. They come into Pearl Harbor this month and join it at once. Until then they are a fleet of your own, and any other order you give them ends this one.');
    // The Atlantic Fleet's are a voyage away: pressed, they are a fleet of his own on its way, and the page says so.
    const out = TC().act(sec.rows[2].buttons[0].act);
    expect(out.ok).toBe(true);
    expect(out.note).toMatch(/^6 destroyers leave the Atlantic Fleet as the 1st Escort Fleet, due at Pearl Harbor in November 1939\. They join the Pacific Carrier Fleet the month they are in\.$/);
    expect(out.open).toBe(`fleet:${cv.id}`);
    expect(out.made).toBeGreaterThan(0);
    const after = TC().page(`fleet:${cv.id}`);
    const sec2 = after.sections.find((x: { heading: string }) => x.heading === 'DESTROYERS FOR ITS SCREEN');
    expect(sec2.text).toBe('6 destroyers of the 1st Escort Fleet are due at Pearl Harbor in November 1939 and join it then.');
    expect(after.note).toContain('it has 5 destroyers where its heavy ships need 15. 6 more are on their way. Another fleet can send the rest: DESTROYERS FOR ITS SCREEN, below.');
    // It still wants four, and the battle fleet still offers them.
    expect(sec2.rows[0].buttons[0].label).toBe('SEND 4 DESTROYERS');
    expect(TC().page(`fleet:${out.made}`).note).toContain('Sent to screen the Pacific Carrier Fleet: it joins the month it is in, due in November 1939. Any other order of yours ends that.');
    // A fleet with its screen whole has no such section.
    expect(TC().page(`fleet:${pf.id}`).sections.some((x: { heading: string }) => x.heading === 'DESTROYERS FOR ITS SCREEN')).toBe(false);
    // A press that cannot be carried out says why and changes nothing.
    const text = TC().save().text;
    const no = TC().act(`fleetscreen:${pf.id}:${cv.id}`);
    expect(no.ok).toBe(false);
    expect(no.note).toBe('The Pacific Fleet has the destroyers its heavy ships need.');
    expect(TC().save().text).toBe(text);
  });

  it('does not ask what destroyers on their way should do, while their errand stands', () => {
    const { g, cv, pf } = scene();
    expect(rebase(g, cv, at(g, 'Manila'), true)).toBe(true);
    const made = orderScreen(g, cv.id, pf.id)!.made;
    const sq = g.fleets.find((f) => f.id === made)!;
    expect(atSea(sq)).toBe(true);
    TC().load(saveGame(g));
    const rows = (TC().view().todo ?? []) as { k: string; t: string; tip: string }[];
    expect(rows.some((r) => r.k === `page:fleet:${sq.id}` || r.tip.includes(sq.name))).toBe(false);
  });
});
