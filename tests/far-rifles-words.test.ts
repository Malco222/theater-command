// China's rifles, stage B2: the words (the UI director's read of 25 November 2026, 19:15Z and 19:16Z, on
// pacific-japan/ui-ask-rifles-words-1125.md, lines 1 to 16). Her rule for all of them: numbers one to ten in words;
// men and rifles to the hundred everywhere, so a cost and the store add up. "Replacements" is the game's one word: no
// "drafts" in a sentence a player reads. Each built sentence is pinned whole here: line 2 (the arsenal page's sentence),
// line 4 (a road cut by the seller's war), line 7 (Japan's card), line 8 (the order's note), line 9 (the refusal, at
// the number rule's edges), line 12 (replacements held back by an empty store), lines 14 and 15 (China's men at its own
// scale, 67,000 men to a division's worth, laid in far-arms.json). Every other nation keeps today's sentences.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { ARMS, stockOf } from '../src/campaign/arms';
import { offers } from '../src/campaign/arsenal';
import { foldCardLines, foldCardWords, foldCorps, foldView, foldWords } from '../src/campaign/fold';
import { addCorps, createGame, setWar } from '../src/campaign/game';
import { MANPOWER, classNow, comesWords, corpsMenWords, levyMen, manpower, menPer, menScale, menWords, menWorth, noMenWords, reserveLevelWords, reserveWords } from '../src/campaign/manpower';
import { RIFLES, arsenalTop, carries, inWords, levelOf, riflesFoldGives, riflesRow, noRifles, riflesMonth, riflesSeen, riflesTakes, riflesView, riflesWait } from '../src/campaign/rifles';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { MEN_PER_DIV, type Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import foldText from '../src/campaign/fold.ts?raw';

const PER = 21300;
const undo: (() => void)[] = [];
afterEach(() => { while (undo.length) undo.pop()!(); });

const grand = (human: string | null = 'CHN', seed = 7): Game => startOpen(createGame(seed, human));
/** Sets China's rifles in store, in whole rifles. */
const store = (g: Game, rifles: number): void => { g.flags['sa:CHN'] = rifles / PER; };
const NONE = ' No rifles are coming in: it can be ordered only once a road runs again or an arsenal is back in your hands.';

describe('the number rule', () => {
  it('one to ten in words, any other in figures', () => {
    expect([1, 2, 3, 6, 7, 8, 10].map(inWords)).toEqual(['one', 'two', 'three', 'six', 'seven', 'eight', 'ten']);
    expect([0, 11, 14, 1000].map(inWords)).toEqual(['0', '11', '14', '1,000']);
  });
});

describe('the store', () => {
  it("2. the arsenal page's sentence says replacements", () => {
    const v = riflesView(grand(), 'CHN')!;
    expect(v.says).toBe('Your new corps and your replacements are armed from this store. It fills from your arsenals and from the roads you still hold.');
    expect(v.says).not.toMatch(/draft/i);
  });

  it("4. a road cut by the seller's war is told to the player's own seat as his war", () => {
    const g = grand();
    riflesMonth(g, 'CHN');
    const n = g.headlines.length;
    g.turn++;
    setWar(g, 'SOV', 'CHN');
    riflesMonth(g, 'CHN');
    expect(g.headlines.slice(n).map((h) => h.text)).toEqual(['The Sinkiang road is cut: you are at war with the Soviet Union, which sold you its rifles. 1,300 fewer rifles reach your store each month.']);
  });

  it("7. Japan's card: a new infantry corps about every eight months", () => {
    const g = grand('JAP', 17);
    expect(riflesSeen(g, 'CHN', 'JAP')!.card).toBe('China arms its new corps from its arsenals, the Burma Road and the Sinkiang road: about 8,300 rifles a month, a new infantry corps about every eight months.');
  });

  it('12. a line while the store holds back the replacements, and none otherwise', () => {
    const g = grand();
    const said = "No rifles for this month's replacements: your corps wait for the store to fill.";
    // The first day: every corps is armed to its strength, so nobody waits.
    expect(riflesWait(g, 'CHN')).toBeNull();
    const c = g.corps.find((x) => x.nat === 'CHN' && !x.dead && x.kind === 'inf')!;
    c.str = levelOf(g, c) - 0.1;
    store(g, 0);
    expect(riflesWait(g, 'CHN')).toBe(said);
    // A store that reads 0 to the hundred is empty; one that reads 100 is not.
    store(g, 49);
    expect(riflesWait(g, 'CHN')).toBe(said);
    store(g, 51);
    expect(riflesWait(g, 'CHN')).toBeNull();
    // A nation with no store says nothing.
    expect(riflesWait(g, 'JAP')).toBeNull();
  });
});

describe('the order', () => {
  it("8. the order's note: divisions' worth of men and the rifles to the hundred, a mountain corps exact", () => {
    const g = grand();
    const o = offers(g, 'CHN', g.nations.CHN.capital);
    expect(o.find((x) => x.key === 'corps:inf')!.takes).toBe("Takes three divisions' worth of men and 63,900 rifles.");
    expect(o.find((x) => x.key === 'corps:mtn')!.takes).toBe("Takes two divisions' worth of men and 42,600 rifles.");
    expect(riflesTakes(g, 'CHN', 1)).toBe("Takes one division's worth of men and 21,300 rifles.");
    // Every other nation's order keeps its note in men: no sentence of the store's.
    expect(riflesTakes(g, 'JAP', 3)).toBeNull();
    for (const x of offers(g, 'JAP', g.nations.JAP.capital)) expect(x.takes, x.key).toBeUndefined();
  });

  it('9. the refusal, at the number rule\'s edges', () => {
    const g = grand();
    // (The first day's inflow, 8,300 a month: the arsenals 4,500, the Burma Road 2,500, the Sinkiang road 1,300.)
    expect(Math.round(riflesView(g, 'CHN')!.inflow.total)).toBe(8300);
    store(g, 0);
    expect(noRifles(g, 'CHN', 3)).toBe('Not enough rifles: this corps takes 63,900 and 0 are in store. 8,300 come in each month, so it can be ordered in eight months.');
    // One month, in words and alone.
    store(g, 55700);
    expect(noRifles(g, 'CHN', 3)).toBe('Not enough rifles: this corps takes 63,900 and 55,700 are in store. 8,300 come in each month, so it can be ordered in one month.');
    // Ten in words, 11 in figures.
    store(g, 4260);
    expect(noRifles(g, 'CHN', 4)).toBe('Not enough rifles: this corps takes 85,200 and 4,300 are in store. 8,300 come in each month, so it can be ordered in ten months.');
    store(g, 2130);
    expect(noRifles(g, 'CHN', 4)).toBe('Not enough rifles: this corps takes 85,200 and 2,100 are in store. 8,300 come in each month, so it can be ordered in 11 months.');
    // The store to the hundred: 999 reads 1,000, 949 reads 900.
    store(g, 999);
    expect(noRifles(g, 'CHN', 3)).toMatch(/ and 1,000 are in store\. /);
    store(g, 949);
    expect(noRifles(g, 'CHN', 3)).toMatch(/ and 900 are in store\. /);
    // A store just short of the need never reads the need: 63,850 to 63,899.99 read 63,800 (the sceptic's S1).
    for (const r of [63850, 63899, 63899.99]) {
      store(g, r);
      expect(noRifles(g, 'CHN', 3)).toBe('Not enough rifles: this corps takes 63,900 and 63,800 are in store. 8,300 come in each month, so it can be ordered in one month.');
    }
    store(g, 63849);
    expect(noRifles(g, 'CHN', 3)).toMatch(/ and 63,800 are in store\. /);
    store(g, 63900);
    expect(noRifles(g, 'CHN', 3)).toBeNull();
    // Nothing coming in: the way out.
    const kept = RIFLES.roads.splice(0);
    undo.push(() => { RIFLES.roads.splice(0, RIFLES.roads.length, ...kept); });
    for (const place of ['Chungking', 'Changteh', 'Kweiyang']) g.byName[place].ctrl = 'JAP';
    expect(riflesView(g, 'CHN')!.inflow.total).toBe(0);
    store(g, 0);
    expect(noRifles(g, 'CHN', 3)).toBe(`Not enough rifles: this corps takes 63,900 and 0 are in store.${NONE}`);
    expect(stockOf(g, 'CHN', 'rifles')).toBe(0);
  });

  it('no sentence of the store\'s says "drafts"', () => {
    const g = grand();
    const c = g.corps.find((x) => x.nat === 'CHN' && !x.dead && x.kind === 'inf')!;
    c.str = levelOf(g, c) - 0.1;
    store(g, 0);
    const v = riflesView(g, 'CHN')!, o = offers(g, 'CHN', g.nations.CHN.capital);
    const all = [v.says, v.picture.line, riflesSeen(g, 'CHN', 'JAP')!.card, riflesSeen(g, 'CHN', 'JAP')!.line, noRifles(g, 'CHN', 3)!, riflesWait(g, 'CHN')!, ...o.map((x) => x.takes ?? ''), manpower(g, 'CHN')!.line, manpower(g, 'CHN')!.comes!];
    for (const s of all) expect(s).not.toMatch(/draft/i);
  });
});

describe("China's men at its own scale", () => {
  it('14 and 15. the reserve and the class, at 67,000 men a division\'s worth, the men to the thousand (her read of 26 November, point 1)', () => {
    const g = grand();
    expect([menScale('CHN'), menPer('CHN'), menScale('JAP'), menPer('JAP')]).toEqual([67000, 67000, null, MEN_PER_DIV]);
    const v = manpower(g, 'CHN')!;
    expect(v.divs).toBeCloseTo(7.4, 12);
    expect(v.line).toBe("About 496,000 men stand in reserve: about seven divisions' worth.");
    expect(v.comes).toBe('About 105,000 men come of age each month in the land you still hold.');
    expect([v.per, v.men, v.classMen]).toEqual([67000, 495800, 104816]);
    // Where a page shows the class before the share of the homeland held (167,500 men).
    expect(comesWords('CHN', MANPOWER.class.CHN, true)).toBe('About 168,000 men come of age each month with all your homeland held.');
    // The number rule at its edges.
    expect(reserveWords('CHN', 1)).toBe("About 67,000 men stand in reserve: about one division's worth.");
    expect(reserveWords('CHN', 10.4)).toBe("About 697,000 men stand in reserve: about ten divisions' worth.");
    expect(reserveWords('CHN', 11)).toBe("About 737,000 men stand in reserve: about 11 divisions' worth.");
  });

  it("16. the ledger's men block says a new corps in divisions' worth for a nation with its own scale", () => {
    const g = grand();
    const v = manpower(g, 'CHN')!;
    // (104,816 men a month on the first day: 201,000 men is two months of the class.)
    expect(Math.ceil((3 * v.per) / v.classMen)).toBe(2);
    expect(corpsMenWords(v, 3)).toBe("A new infantry corps takes three divisions' worth of men, about two months of the class.");
    // Every other nation as before, byte for byte (the sceptic's S5).
    const j = manpower(g, 'JAP')!;
    const months = Math.ceil((3 * MEN_PER_DIV) / j.classMen);
    expect(corpsMenWords(j, 3)).toBe(`A new infantry corps takes ${menWords(3 * MEN_PER_DIV)} men${months > 1 ? `, about ${months} months of the class` : ''}.`);
  });

  it('every nation without a scale of its own keeps its sentences', () => {
    const g = grand();
    const v = manpower(g, 'JAP')!;
    expect(v.line).toBe(`${(Math.round((v.divs * MEN_PER_DIV) / 10000) * 10000).toLocaleString('en-US')} men stand in reserve.`);
    expect([v.comes, v.per, v.men]).toEqual([null, MEN_PER_DIV, Math.round(v.divs * MEN_PER_DIV)]);
    expect([reserveWords('JAP', 3), comesWords('JAP', 1), comesWords('JAP', 1, true)]).toEqual([null, null, null]);
  });
});

describe('the 3D game says what the page says', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

  it("8 and 15. the bridge's order note and men panel, for a played China", () => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const a = TC().arsenal(-1) as { offers: { key: string; note: string }[] };
    expect(a.offers.find((o) => o.key === 'corps:inf')!.note).toContain("Takes three divisions' worth of men and 63,900 rifles.");
    expect(a.offers.find((o) => o.key === 'corps:inf')!.note).not.toContain('from the reserve');
    const v = TC().view() as { men: { tip: string } | null };
    // (Line 14 says the divisions' worth: the tip does not say it again in figures, the sceptic's S3.)
    expect(v.men!.tip.split('\n').slice(0, 2)).toEqual(["About 496,000 men stand in reserve: about seven divisions' worth.", "The reserve is full: this month's class stays at home. Raise units to use it."]);
    expect(v.men!.tip.split('\n')[2]).toMatch(/^Drawn since the campaign opened: /);
    expect(v.men!.tip).not.toContain('That is enough for');
    // A reserve of 7.6 divisions' worth: line 14 says eight, and nothing beside it says seven.
    const gg = loadGame((TC().save() as { text: string }).text)!;
    gg.flags['mp:CHN'] = 7.6;
    TC().load(saveGame(gg));
    const t = (TC().view() as { men: { tip: string } }).men.tip;
    expect(t.split('\n')[0]).toBe("About 509,000 men stand in reserve: about eight divisions' worth.");
    expect(t).not.toContain('That is enough for');
  });

  it("the 3D men page says China's men to the thousand in its headline and THE COUNT, as line 14 beside them does (the sceptic's S2)", () => {
    type P = { headline: string; note: string; sections: { heading: string; text: string }[] };
    const cnt = (p: P): string => p.sections.find((x) => x.heading === 'THE COUNT')!.text;
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const p = TC().page('men') as P;
    expect(p.headline).toBe('496,000 men in reserve  \u00B7  Ample');
    expect(p.note).toBe("About 496,000 men stand in reserve: about seven divisions' worth.");
    expect(cnt(p)).toBe(['At the start: 496,000', 'In reserve today: 496,000', "The reserve is full: this month's class stays at home. Raise units to use it."].join('\n')); // (nobody yet: no line of nought)
    // Thinning, at three divisions' worth: the headline and the count say the note's figure.
    const gg = loadGame((TC().save() as { text: string }).text)!;
    gg.flags['mp:CHN'] = 3;
    TC().load(saveGame(gg));
    const q = TC().page('men') as P;
    expect(q.headline).toBe('201,000 men in reserve  \u00B7  Thinning');
    expect(q.note).toBe('The reserve is thinning: about 201,000 men are left of about 496,000.');
    expect(cnt(q).split('\n').slice(-2)).toEqual(['In reserve today: 201,000', 'Come of age each month: +105,000']);
  });

  it("a nation without a scale of its own keeps its men page's figures whole", () => {
    TC().start({ human: 'JAP', seed: 17, view: 'grand', world: true });
    const p = TC().page('men') as { headline: string; sections: { heading: string; text: string }[] };
    // (The headline as the line beside it says it, 610,000; the count below to the man, so that it adds up.)
    expect(p.headline).toBe('610,000 men in reserve  \u00B7  Ample');
    expect(p.sections.find((x) => x.heading === 'THE COUNT')!.text).toBe(['At the start: 624,000', 'Called up so far: \u221218,619', 'In reserve today: 605,381', 'Come of age each month: +12,480'].join('\n'));
  });

  it("a nation without a scale of its own keeps its men tip's second line", () => {
    TC().start({ human: 'JAP', seed: 7, view: 'grand', world: true });
    const tip = (TC().view() as { men: { tip: string } }).men.tip.split('\n');
    expect(tip[1]).toMatch(/^That is enough for about \d+ divisions?\.$/);
  });
});

// ---- The UI director's second read (26 November 2026, 01:59Z, on pacific-japan/ui-ask-rifles-words-2-1126.md) ----------
// Point 1: a nation's men at its own scale to the thousand, with "about" (above). Point 2: line 1 says 63,900. Point 4:
// the fold's men at the nation's own scale, the rifles as a clause on the men sent back. Point 5: the reserve's levels.
// Point 6: the refusal for lack of men. Point 7: lines 1, 2 and 12 at the top of the arsenal, page and 3D card.

describe('the second read: the store at the top of the arsenal', () => {
  const LINE1 = "Rifles in store □□□□□□□□□□ 0 of the 63,900 an infantry corps takes · +8,300 a month: Chungking's arsenals 3,000 · Changteh's arsenals 1,000 · Kweiyang's arsenals 500 · the Burma Road 2,500 · the Sinkiang road 1,300";
  const LINE2 = 'Your new corps and your replacements are armed from this store. It fills from your arsenals and from the roads you still hold.';

  it('2. line 1 says what an infantry corps takes to the hundred, as lines 8 and 9 do', () => {
    expect(riflesView(grand(), 'CHN')!.picture.line).toBe(LINE1);
  });

  it('7. lines 1 and 2 at the top of the arsenal, line 12 under them while it is true; no other nation has them', () => {
    const g = grand();
    expect(arsenalTop(g, 'CHN')).toEqual([LINE1, LINE2]);
    const c = g.corps.find((x) => x.nat === 'CHN' && !x.dead && x.kind === 'inf')!;
    c.str = levelOf(g, c) - 0.1;
    store(g, 0);
    expect(arsenalTop(g, 'CHN')).toEqual([LINE1, LINE2, "No rifles for this month's replacements: your corps wait for the store to fill."]);
    expect(arsenalTop(g, 'JAP')).toBeNull();
    expect(arsenalTop(grand('JAP', 17), 'JAP')).toBeNull();
  });
});

describe('the second read: the reserve of men at a nation\'s own scale', () => {
  it('5. each level, "about" on each figure, to the thousand, months in words, beside line 15', () => {
    const g = grand();
    const at = (divs: number): { word: string; line: string; comes: string | null } => { g.flags['mp:CHN'] = divs; const v = manpower(g, 'CHN')!; return { word: v.word, line: v.line, comes: v.comes }; };
    const comes = 'About 105,000 men come of age each month in the land you still hold.';
    // Thinning (under half of the 7.4 it opened with): her example.
    expect(at(3)).toEqual({ word: 'Thinning', line: 'The reserve is thinning: about 201,000 men are left of about 496,000.', comes });
    // Spent (under the class of 2.5 a month at full homeland): the class figure is left to line 15 beside it.
    expect(at(2)).toEqual({ word: 'Spent', line: 'The reserve is spent. Only the men who come of age each month reach the armies, and no new corps can be raised: a new infantry corps is about two months of them.', comes });
    // Running short: a form she gave no words for, laid by the same rules. China's class (2.5) stands above a quarter
    // of what it opened with (1.85), so on this chart China passes from thinning to spent; the sentence is pinned here.
    expect(reserveLevelWords('CHN', 2, 1.8, 7.4, 1.5644)).toBe('The reserve is running short: about 121,000 men are left. Every loss made good and every new corps is taken from it.');
    // Spent with a class of a quarter of the full (a homeland mostly lost): twelve months, in figures.
    expect(reserveLevelWords('CHN', 3, 0.1, 7.4, 0.25)).toBe('The reserve is spent. Only the men who come of age each month reach the armies, and no new corps can be raised: a new infantry corps is about 12 months of them.');
    expect(reserveLevelWords('CHN', 3, 0.1, 7.4, 0.5)).toBe('The reserve is spent. Only the men who come of age each month reach the armies, and no new corps can be raised: a new infantry corps is about six months of them.');
    // Ample: line 14, as before.
    expect(reserveLevelWords('CHN', 0, 7.4, 7.4, 1.5644)).toBeNull();
    // Every nation without a scale of its own keeps its lines.
    expect([1, 2, 3].map((lv) => reserveLevelWords('JAP', lv, 1, 10, 1))).toEqual([null, null, null]);
    const j = grand('JAP', 17);
    j.flags['mp:JAP'] = 0;
    const jv = manpower(j, 'JAP')!;
    // (Since the update of 26 December a country whose class is under a division a month is told how far off its next
    // division is, not its next corps.)
    const cls = classNow(j, 'JAP'), months = Math.ceil(1 / cls);
    expect(cls).toBeLessThan(1);
    expect(months).toBeGreaterThan(1);
    expect(jv.line).toBe(`The reserve is spent. Only the ${menWords(cls * MEN_PER_DIV)} men who come of age each month reach the armies: the men for one new division are about ${months} months away.`);
  });

  it("6. the refusal for lack of men: divisions' worth, about one from half up, less than half, never the need", () => {
    const g = grand();
    const cap = g.nations.CHN.capital;
    const why = (left: number, key: string): string | null => { g.flags['mp:CHN'] = left; return offers(g, 'CHN', cap).find((o) => o.key === key)!.why; };
    const CLASS = ' About 105,000 men come of age each month in the land you still hold.';
    expect(why(1.4, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about one is left.${CLASS}`);
    expect(why(0.5, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about one is left.${CLASS}`);
    expect(why(0.49, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and less than half of one is left.${CLASS}`);
    expect(why(0, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and less than half of one is left.${CLASS}`);
    expect(why(1.5, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about two are left.${CLASS}`);
    // What is left never reads as what it takes: 2.5 to 2.99 of three read "about two", 1.5 to 1.99 of two "about one".
    expect(why(2.6, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about two are left.${CLASS}`);
    expect(why(2.99, 'corps:inf')).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about two are left.${CLASS}`);
    expect(why(1.5, 'corps:mtn')).toBe(`There are not enough men in the reserve: this takes two divisions' worth and about one is left.${CLASS}`);
    // An order of one division's worth with half of one or more left: China's engineer corps is offered, and this is its
    // live refusal (the sceptic's S3 of the second words round).
    expect(noMenWords('CHN', 1, 0.7, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes one division's worth and less than one is left.${CLASS}`);
    expect(noMenWords('CHN', 1, 0.2, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes one division's worth and less than half of one is left.${CLASS}`);
    expect(offers(g, 'CHN', cap).find((o) => o.key === 'corps:eng')!.takes).toBe("Takes one division's worth of men and 21,300 rifles.");
    expect(why(0.7, 'corps:eng')).toBe(`There are not enough men in the reserve: this takes one division's worth and less than one is left.${CLASS}`);
    expect(why(0.5, 'corps:eng')).toBe(`There are not enough men in the reserve: this takes one division's worth and less than one is left.${CLASS}`);
    expect(why(0.2, 'corps:eng')).toBe(`There are not enough men in the reserve: this takes one division's worth and less than half of one is left.${CLASS}`);
    // Every nation without a scale of its own: as before.
    expect(noMenWords('JAP', 3, 1, 1)).toBeNull();
    const j = grand('JAP', 17);
    j.flags['mp:JAP'] = 1;
    expect(offers(j, 'JAP', j.nations.JAP.capital).find((o) => o.key === 'corps:inf')!.why).toMatch(/^There are not enough men in the reserve: this takes 45,000 and 15,000 are left\. [\d,.]+( million)? come of age each month\.$/);
  });
});

describe('the second read: the fold', () => {
  /** Two corps of two divisions at the capital, at these strengths, with the reserve full enough for anything. */
  const two = (g: Game, nat: string, sa: number, sb: number) => {
    levyMen(g, nat, 30);
    const at = g.regions[g.nations[nat].capital].name;
    const a = addCorps(g, nat, 'Kept corps', 'inf', 2, at, {}), b = addCorps(g, nat, 'Folded corps', 'inf', 2, at, {});
    a.str = sa; b.str = sb;
    return { a, b, at };
  };
  const last = (g: Game): string => g.headlines[g.headlines.length - 1].text;

  it("11. China's men at her own scale with \"about\", and the rifles as a clause on the men sent back (the news re-pinned to the sixth read, point 3)", () => {
    const g = grand();
    const { a, b } = two(g, 'CHN', 0.6, 0.6);
    expect(foldWords(g, 'CHN', foldView(g, a, b))).toEqual({ men: 'about 134,000 men', back: 'about 27,000 sent back to the reserve, and their rifles to the store', over: 'About 27,000 men over go back to the reserve, and their rifles to the store.' });
    const s = stockOf(g, 'CHN', 'rifles');
    expect(foldCorps(g, a, b)).toBe(true);
    // (Both armed to their full, no flag: the 0.4 the kept corps' full cannot take go back with their rifles; the 0.8
    // moved in pass its full, 0.4 x 2, and the folded corps' worn part is (1 - 0.6) x 2: 1.6 more, 34,080 rifles.)
    expect(stockOf(g, 'CHN', 'rifles') - s).toBeCloseTo(0.4 + 0.8 + 0.8, 12);
    expect(last(g)).toBe('Folded corps is folded into Kept corps at Chungking: about 134,000 men in one corps, about 27,000 sent back to the reserve, and their rifles and 34,100 more to the store. Its cadre has gone home and can be raised again from the arsenal.');
  });

  it('11. no men sent back: the rifles the fold gave the store are said (re-pinned to the sixth read, point 3)', () => {
    const g = grand();
    // The kept corps is armed to its full (no flag) at strength 0.3: the 0.6 moved in bring rifles it already holds.
    const { a, b } = two(g, 'CHN', 0.3, 0.3);
    const s = stockOf(g, 'CHN', 'rifles');
    expect(foldCorps(g, a, b)).toBe(true);
    // (And the folded corps, at its full level and strength 0.3, sends its worn part to the store, (1 - 0.3) x 2 = 1.4:
    // the design director's ruling 1 of 06:04Z, 26 November 2026. 2.0 in all, 42,600 rifles.)
    expect(stockOf(g, 'CHN', 'rifles') - s).toBeCloseTo(0.6 + 1.4, 12);
    expect(last(g)).toBe('Folded corps is folded into Kept corps at Chungking: about 80,000 men in one corps, and 42,600 spare rifles to the store. Its cadre has gone home and can be raised again from the arsenal.');
    // Men sent back that round to no thousand (67 men): said as none, and their rifles counted with the spare ones.
    const h = grand();
    const p = two(h, 'CHN', 0.6, 0.4005);
    expect(foldView(h, p.a, p.b).back).toBeGreaterThan(0);
    const sh = stockOf(h, 'CHN', 'rifles');
    expect(foldCorps(h, p.a, p.b)).toBe(true);
    expect(Math.round(((stockOf(h, 'CHN', 'rifles') - sh) * PER) / 100) * 100).toBe(42600);
    expect(last(h)).toBe('Folded corps is folded into Kept corps at Chungking: about 134,000 men in one corps, and 42,600 spare rifles to the store. Its cadre has gone home and can be raised again from the arsenal.');
  });

  it("11. no men said sent back, the leftover men's rifles alone: their rifles are the spare ones said (the sceptic's S1 of the sixth read)", () => {
    // Both corps armed at their strength (flags), so nothing passes the kept corps' full and no worn part goes: the
    // fold gives the store only the rifles of the 67 men over, 0.001 of a division's worth, 21 rifles, which round to
    // no thousand of men and to no hundred of rifles. The news says them exactly, and the store gains them.
    const g = grand();
    const { a, b } = two(g, 'CHN', 0.6, 0.4005);
    g.flags[`rfa:${a.id}`] = 0.6; g.flags[`rfa:${b.id}`] = 0.4005;
    const v = foldView(g, a, b);
    expect(v.over).toBeGreaterThan(0);
    expect(Math.round((v.over * 67000) / 1000)).toBe(0);
    const s = stockOf(g, 'CHN', 'rifles');
    expect(foldCorps(g, a, b)).toBe(true);
    expect(Math.round((stockOf(g, 'CHN', 'rifles') - s) * PER)).toBe(21);
    expect(last(g)).toBe('Folded corps is folded into Kept corps at Chungking: about 134,000 men in one corps, and 21 spare rifles to the store. Its cadre has gone home and can be raised again from the arsenal.');
  });

  it("11. China's rifles row with no rifles shelf: a fold whose leftover men round to no thousand reads as built, with no rifles (the sceptic's S2 of the sixth read)", () => {
    // (The rifles' rule carries only where the row and the shelf both stand, rifles.ts carries: the shelf is taken
    // away by hand for this one fold, so China has its row and its men's scale but keeps no store.)
    const g = grand();
    const { a, b } = two(g, 'CHN', 0.6, 0.4005);
    const shelf = ARMS.nations.CHN.rifles;
    delete ARMS.nations.CHN.rifles;
    undo.push(() => { ARMS.nations.CHN.rifles = shelf; });
    expect(riflesRow(g, 'CHN')).not.toBeNull();
    expect(carries(g, 'CHN')).toBe(false);
    expect(foldView(g, a, b).over).toBeGreaterThan(0);
    expect(foldCorps(g, a, b)).toBe(true);
    expect(last(g)).toBe('Folded corps is folded into Kept corps at Chungking: about 134,000 men in one corps. Its cadre has gone home and can be raised again from the arsenal.');
  });

  it('11. a nation without a store or a scale of its own: as built, byte for byte', () => {
    const g = grand('JAP', 17);
    const { a, b, at } = two(g, 'JAP', 0.6, 0.6);
    expect(foldWords(g, 'JAP', foldView(g, a, b))).toEqual({ men: '30,000 men', back: '6,000 sent back to the reserve', over: '6,000 men over go back to the reserve.' });
    expect(foldCorps(g, a, b)).toBe(true);
    expect(last(g)).toBe(`Folded corps is folded into Kept corps at ${at}: 30,000 men in one corps, 6,000 sent back to the reserve. Its cadre has gone home and can be raised again from the arsenal.`);
    const h = grand('JAP', 17);
    const p = two(h, 'JAP', 0.3, 0.3);
    expect(foldCorps(h, p.a, p.b)).toBe(true);
    expect(last(h)).toBe(`Folded corps is folded into Kept corps at ${p.at}: 18,000 men in one corps. Its cadre has gone home and can be raised again from the arsenal.`);
  });
});

describe('the second read: the 3D game says what the page says', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  type Row = { lines: string[]; buttons: { act: string }[] };
  /** The 3D fold card's row for these two corps, laid at the capital of the seat being played. */
  const foldRow = (nat: string, sa: number, sb: number): Row => {
    const gg = loadGame((TC().save() as { text: string }).text)!;
    const cap = gg.nations[nat].capital, at = gg.regions[cap].name;
    const a = addCorps(gg, nat, 'Kept corps', 'inf', 2, at, {}), b = addCorps(gg, nat, 'Folded corps', 'inf', 2, at, {});
    a.str = sa; b.str = sb;
    TC().load(saveGame(gg));
    const p = TC().page(`fold:${cap}`) as { sections: { rows: Row[] }[] };
    return p.sections.flatMap((x) => x.rows).find((r) => r.buttons[0].act === `fold:${a.id}:${b.id}`)!;
  };

  it("7. lines 1 and 2 at the top of the 3D arsenal for China, and nothing new for Japan", () => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const a = TC().arsenal(-1) as { notes?: string[] };
    expect(a.notes).toEqual([
      "Rifles in store ■□□□□□□□□□ 8,300 of the 63,900 an infantry corps takes · +8,300 a month: Chungking's arsenals 3,000 · Changteh's arsenals 1,000 · Kweiyang's arsenals 500 · the Burma Road 2,500 · the Sinkiang road 1,300",
      'Your new corps and your replacements are armed from this store. It fills from your arsenals and from the roads you still hold.',
    ]);
    TC().start({ human: 'JAP', seed: 17, view: 'grand', world: true });
    expect('notes' in (TC().arsenal(-1) as object)).toBe(false);
  });

  it("11. the 3D fold card speaks China's men at her scale with the rifles' clause, and Japan's as built", () => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const c = foldRow('CHN', 0.6, 0.6);
    expect(c.lines[0]).toMatch(/^About 134,000 men in one corps at 100% of its strength, [a-z]+\.$/);
    // (Re-pinned to the seventh read, point 2: the kept corps laid at its full and the folded corps' worn part give the
    // store 34,100 besides the men's, the figure the news gives for the same fold, "and their rifles and 34,100 more".)
    expect(c.lines).toContain('About 27,000 men over go back to the reserve, and their rifles and 34,100 more to the store.');
    TC().start({ human: 'JAP', seed: 17, view: 'grand', world: true });
    const j = foldRow('JAP', 0.6, 0.6);
    expect(j.lines[0]).toMatch(/^30,000 men in one corps at 100% of its strength, [a-z]+\.$/);
    expect(j.lines).toContain('6,000 men over go back to the reserve.');
  });
});

// The UI director's second read of 26 November 2026, 03:16Z, point 1: the fold card at one scale. The heading of each
// pair says each corps' men at the nation's own scale with "about", to the thousand; the cadre line says the men in
// divisions' worth as line 8 says them, the treasury clause dropped where it is nothing. The months stay as each card
// says them (the lead's reading). One helper, fold.ts foldCardWords, read by both cards. Japan as built, byte for byte.
describe('the third read: the fold card at one scale', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  type Row = { lines: string[]; buttons: { act: string }[] };
  /** The 3D fold card's pair for two corps of this kind laid at the capital of the seat being played: its text, and the row that keeps the first. */
  const pair = (nat: string, seed: number, kind: string): { text: string; row: Row } => {
    TC().start({ human: nat, seed, view: 'grand', world: true });
    const gg = loadGame((TC().save() as { text: string }).text)!;
    const cap = gg.nations[nat].capital, at = gg.regions[cap].name;
    const a = addCorps(gg, nat, 'Central reserve', kind as 'inf', 2, at, {}), b = addCorps(gg, nat, `${at} garrison`, kind as 'inf', 2, at, {});
    a.str = 0.6; b.str = 0.6;
    TC().load(saveGame(gg));
    const p = TC().page(`fold:${cap}`) as { sections: { text: string; rows: Row[] }[] };
    const s = p.sections.find((x) => x.rows.some((r) => r.buttons[0].act === `fold:${a.id}:${b.id}`))!;
    return { text: s.text, row: s.rows.find((r) => r.buttons[0].act === `fold:${a.id}:${b.id}`)! };
  };
  /** Two corps of this many divisions at the capital, worn to 0.6, and the view of folding the second into the first. */
  const view = (g: Game, nat: string, divs: number, kind = 'inf') => {
    levyMen(g, nat, 30);
    const at = g.regions[g.nations[nat].capital].name;
    const a = addCorps(g, nat, 'Central reserve', kind as 'inf', divs, at, {}), b = addCorps(g, nat, `${at} garrison`, kind as 'inf', divs, at, {});
    a.str = 0.6; b.str = 0.6;
    return { a, b, v: foldView(g, a, b) };
  };

  it("1. China's 3D card: the pair's heading at her scale, and the cadre line in divisions' worth with no treasury clause", () => {
    const { text, row } = pair('CHN', 7, 'inf');
    expect(text).toBe('Central reserve: about 80,000 men, 60% of its strength. Chungking garrison: about 80,000 men, 60%.');
    expect(row.lines).toContain("Chungking garrison goes home as a cadre: it can be raised again under BUILD for two divisions' worth of men from the reserve, in five months.");
    expect(row.lines.join('\n')).not.toMatch(/15,000|18,000|30,000|from the treasury/);
  });

  it('2. a cadre whose treasury cost is not nothing (an artillery corps of China\'s): the treasury clause kept, before the men', () => {
    const { text, row } = pair('CHN', 7, 'art');
    expect(text).toBe('Central reserve: about 80,000 men, 60% of its strength. Chungking garrison: about 80,000 men, 60%.');
    expect(row.lines).toContain("Chungking garrison goes home as a cadre: it can be raised again under BUILD for 1,700 from the treasury and two divisions' worth of men from the reserve, in five months.");
  });

  it("3. a cadre of one division and of three: \"one division's worth\", \"three divisions' worth\"", () => {
    const w = foldCardWords('CHN');
    const one = view(grand(), 'CHN', 1), three = view(grand(), 'CHN', 3);
    expect(w.men(one.a)).toBe('about 40,000 men');
    expect(w.cadre(one.v, '0')).toBe("one division's worth of men from the reserve");
    expect(w.men(three.a)).toBe('about 121,000 men');
    expect(w.cadre(three.v, '0')).toBe("three divisions' worth of men from the reserve");
    // (A corps its row keeps at half a division comes back as half of one: said in men at her scale, with "about".)
    const g = grand();
    levyMen(g, 'CHN', 30);
    const at = g.regions[g.nations.CHN.capital].name;
    const a = addCorps(g, 'CHN', 'Small a', 'inf', 1, at, {}), b = addCorps(g, 'CHN', 'Small b', 'inf', 1, at, {});
    a.full = b.full = 0.5; a.str = b.str = 0.3;
    expect(w.cadre(foldView(g, a, b), '0')).toBe('about 34,000 men from the reserve');
  });

  it("4. Japan's 3D card: the pair's heading and the cadre line byte for byte as built", () => {
    const { text, row } = pair('JAP', 17, 'inf');
    expect(text).toBe('Central reserve: 18,000 men, 60% of its strength. Tokyo garrison: 18,000 men, 60%.');
    expect(row.lines).toContain('Tokyo garrison goes home as a cadre: it can be raised again under BUILD for 2,400 from the treasury and 30,000 men from the reserve, in 5 months.');
  });

  it("5. the page's forms from the same helper (the page's wiring in ui/main.ts foldCard is read, not run)", () => {
    const c = view(grand(), 'CHN', 2), art = view(grand(), 'CHN', 2, 'art');
    const w = foldCardWords('CHN');
    // The page's heading: "Central reserve (about 80,000 men, 60%) and Chungking garrison (about 80,000 men, 60%)".
    expect(`${c.a.name} (${w.men(c.a)}, 60%) and ${c.b.name} (${w.men(c.b)}, 60%)`).toBe('Central reserve (about 80,000 men, 60%) and Chungking garrison (about 80,000 men, 60%)');
    // The page's money() floors the treasury's figure: 17 points are 1,700, 0 is 0.
    expect(c.v.cadreCost).toBe(0);
    expect(w.cadre(c.v, '0')).toBe("two divisions' worth of men from the reserve");
    expect(art.v.cadreCost).toBe(17);
    expect(w.cadre(art.v, '1,700')).toBe("1,700 from the treasury and two divisions' worth of men from the reserve");
    const j = view(grand('JAP', 17), 'JAP', 2);
    const wj = foldCardWords('JAP');
    expect(wj.men(j.a)).toBe('18,000 men');
    expect(wj.cadre(j.v, '2,400')).toBe('2,400 from the treasury and 30,000 men from the reserve');
  });
});

// The words sceptic of the third round, F2 and F3, on China's live board (seed 7): a corps its row keeps small, the
// 10th Army Group (its own size 0.27 of a division), worn to 60% of that size beside the 23rd Army Group at Chuchow.
// F2: its cadre is part of a division's worth, so the order's note and the refusal say its men as the fold card does
// ("about 18,000 men"), never "0 divisions' worth" (manpower.ts menWorth, one form for all three). F3: at a nation's
// own scale a corps' strength on the fold card is read against its own size, as whyNotFold reads it, so the corps that
// is "already at full strength for its size" never reads "27% of its strength". Japan as built, byte for byte.
describe('a corps kept small: its cadre and its strength at one scale', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  type Row = { lines: string[] };
  const KEEP = '3rd War Area: 23rd Army Group and the New Fourth Army', GONE = '3rd War Area: 10th Army Group';
  const CLASS = ' About 105,000 men come of age each month in the land you still hold.';
  /** The Chuchow pair worn to 60% of its own size: the 3D fold card's section, then (folded, the reserve at 'mp' if given) the cadre's offer. */
  const chuchow = (mp: number | null): { text: string; rows: Row[]; note: string; why: string | null } => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const g = loadGame((TC().save() as { text: string }).text)!;
    const k = g.corps.find((c) => c.name === KEEP && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === GONE && c.nat === 'CHN')!;
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    TC().load(saveGame(g));
    const s = (TC().page(`fold:${k.reg}`) as { sections: { text: string; rows: Row[] }[] }).sections[0];
    expect(foldCorps(g, k, x)).toBe(true);
    if (mp !== null) g.flags['mp:CHN'] = mp;
    TC().load(saveGame(g));
    const o = (TC().arsenal(-1) as { offers: { key: string; note: string; why: string | null }[] }).offers.find((y) => y.key === `cadre:${x.id}`)!;
    return { text: s.text, rows: s.rows, note: o.note, why: o.why };
  };

  it("F2 and F3, the 3D card and the arsenal: the cadre's men as the fold card says them, each corps' strength against its own size", () => {
    const c = chuchow(null);
    expect(c.text).toBe(`${GONE}: about 11,000 men, 60% of its strength. ${KEEP}: about 40,000 men, 60%.`);
    expect(c.rows.map((r) => r.lines[0])).toEqual(['About 18,000 men in one corps at 100% of its strength, green.', 'About 51,000 men in one corps at 76% of its strength, green.']);
    expect(c.rows[1].lines).toContain(`${GONE} goes home as a cadre: it can be raised again under BUILD for about 18,000 men from the reserve, in five months.`);
    expect(c.note).toBe('Forms up at Chungking, for 50% of the price of a new corps. Takes about 18,000 men and 5,800 rifles.');
    expect(c.why).toBeNull();
    const short = chuchow(0.1);
    expect(short.why).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 7,000 are left.${CLASS}`);
  });

  it('F2, the helpers: part of a division\'s worth in men at the scale, whole counts as line 8 says them', () => {
    const g = grand();
    expect(riflesTakes(g, 'CHN', 0.5)).toBe('Takes about 34,000 men and 10,700 rifles.');
    expect(riflesTakes(g, 'CHN', 3)).toBe("Takes three divisions' worth of men and 63,900 rifles.");
    expect(noMenWords('CHN', 0.5, 0.2, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes about 34,000 men and about 13,000 are left.${CLASS}`);
    expect(noMenWords('CHN', 1.5, 1.2, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes about 101,000 men and about 80,000 are left.${CLASS}`);
    expect(noMenWords('CHN', 3, 0.2, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes three divisions' worth and less than half of one is left.${CLASS}`);
  });

  it('F3, Japan: a strength is shown as it stands, as built', () => {
    const w = foldCardWords('JAP');
    expect(w.share(0.27, { full: 0.27 } as never)).toBe(0.27);
    expect(foldCardWords('CHN').share(0.162, { full: 0.27 } as never)).toBeCloseTo(0.6, 10);
  });
});

// The UI director's third read of 26 November 2026, 04:58Z. A: the cadre line keeps its months clause, in words to ten,
// for a nation with a scale of its own (", in five months."), from the one helper both cards read (fold.ts
// foldCardWords.months); every other nation's card keeps its own dress (Japan's 3D card ", in 5 months."). C: in the
// refusal the need and what is left take one measure: a need in men takes a remainder in men, with "about", to the
// thousand, never the need's own figure or more, and "fewer than 1,000 are left" where it rounds to no thousand (the
// form nearest her words, for her); a need in divisions' worth keeps point 6's forms.
describe('the third read of 04:58Z: months in words, and the refusal in one measure', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  const CLASS = ' About 105,000 men come of age each month in the land you still hold.';
  const KEEP = '3rd War Area: 23rd Army Group and the New Fourth Army', GONE = '3rd War Area: 10th Army Group';
  /** The live Ningpo board (China, seed 7): the 10th Army Group (Taichow) folded into the 3rd War Area (the Chekiang coast), the reserve at 'men' men; the cadre's offer on the 3D arsenal. */
  const ningpo = (men: number): { g: Game; id: number; note: string; why: string | null } => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const g = loadGame((TC().save() as { text: string }).text)!;
    const k = g.corps.find((c) => c.name === '3rd War Area (the Chekiang coast)' && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === '10th Army Group (Taichow)' && c.nat === 'CHN')!;
    expect(g.regions[x.reg].name).toBe('Ningpo');
    expect(k.reg).toBe(x.reg);
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    expect(foldCorps(g, k, x)).toBe(true);
    g.flags['mp:CHN'] = men / menScale('CHN')!;
    TC().load(saveGame(g));
    const o = (TC().arsenal(-1) as { offers: { key: string; note: string; why: string | null }[] }).offers.find((y) => y.key === `cadre:${x.id}`)!;
    return { g, id: x.id, note: o.note, why: o.why };
  };
  /** The live Chuchow board: the 10th Army Group (0.27 of a division, 18,090 men) folded into the 23rd Army Group, the reserve at 'men' men; the cadre's refusal on the 3D arsenal. */
  const chuchowWhy = (men: number): string | null => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const g = loadGame((TC().save() as { text: string }).text)!;
    const k = g.corps.find((c) => c.name === KEEP && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === GONE && c.nat === 'CHN')!;
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    expect(foldCorps(g, k, x)).toBe(true);
    g.flags['mp:CHN'] = men / menScale('CHN')!;
    TC().load(saveGame(g));
    return (TC().arsenal(-1) as { offers: { key: string; why: string | null }[] }).offers.find((y) => y.key === `cadre:${x.id}`)!.why;
  };

  it("A. the helper's months: in words to ten at her scale, the speaker's own dress for every other nation (the page's wiring in ui/main.ts foldCard is read, not run)", () => {
    const w = foldCardWords('CHN'), j = foldCardWords('JAP');
    // The page's own dress is its monthsWord ("5 months"); the helper gives what the page prints after "in".
    expect(w.months(5, '5 months')).toBe('five months');
    expect(w.months(1, '1 month')).toBe('one month');
    expect(w.months(10, '10 months')).toBe('ten months');
    expect(w.months(11, '11 months')).toBe('11 months');
    expect(j.months(5, '5 months')).toBe('5 months');
    expect(j.months(1, '1 month')).toBe('1 month');
    // The page's cadre line for China, whole, as foldCard puts it together.
    const g = grand();
    levyMen(g, 'CHN', 30);
    const at = g.regions[g.nations.CHN.capital].name;
    const a = addCorps(g, 'CHN', 'Central reserve', 'inf', 2, at, {}), b = addCorps(g, 'CHN', `${at} garrison`, 'inf', 2, at, {});
    a.str = 0.6; b.str = 0.6;
    const v = foldView(g, a, b);
    expect(v.cadreMonths).toBe(5);
    expect(`${v.goneName} goes home as a cadre: it can be raised again under BUILD for ${w.cadre(v, '0')}, in ${w.months(v.cadreMonths, `${v.cadreMonths} months`)}.`)
      .toBe("Chungking garrison goes home as a cadre: it can be raised again under BUILD for two divisions' worth of men from the reserve, in five months.");
  });

  it("C. the 10th Army Group's cadre at Chuchow with about 9,000 men left: her sentence, on the live board", () => {
    TC().start({ human: 'CHN', seed: 7, view: 'grand', world: true });
    const g = loadGame((TC().save() as { text: string }).text)!;
    const k = g.corps.find((c) => c.name === KEEP && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === GONE && c.nat === 'CHN')!;
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    expect(foldCorps(g, k, x)).toBe(true);
    g.flags['mp:CHN'] = 9000 / menScale('CHN')!;
    TC().load(saveGame(g));
    const o = (TC().arsenal(-1) as { offers: { key: string; why: string | null }[] }).offers.find((y) => y.key === `cadre:${x.id}`)!;
    expect(o.why).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 9,000 are left.${CLASS}`);
  });

  it("C. the 10th Army Group (Taichow)'s cadre at Ningpo, under a tenth of a division's worth, with 6,500 men left: not refused (ruling 4 of 06:04Z), and below its own men refused with its own need", () => {
    // Re-pinned in round 5: round 4's mender read this refusal at the tenth-of-a-division floor ("this takes about 7,000
    // men and about 6,000 are left"); the design director's ruling 4 strikes that floor, so 6,500 raise the cadre's 6,030
    // and the refusal, where there is one, states the cadre's own need, as its card does.
    const x = ningpo(6500);
    expect(x.why).toBeNull();
    expect(x.note).toBe('Forms up at Chungking, for 50% of the price of a new corps. Takes about 6,000 men and 1,900 rifles.');
    expect(ningpo(5000).why).toBe(`There are not enough men in the reserve: this takes about 6,000 men and about 5,000 are left.${CLASS}`);
    // Wenchow's garrison (0.05, 3,350 men) through the function, with 3,000 and 2,000 left: its own need, never the floor's 7,000.
    // Re-pinned in round 6 to her fifth read of 14:08Z: the need at the card note's measure ("about 3,000 men"), and 3,000
    // left, read at that measure, is the need's figure, so the shortfall (round 5 had "about 3,300 men and about 3,000").
    expect(noMenWords('CHN', 0.05, 3000 / menScale('CHN')!, 1.5644171779141105)).toBe(`The reserve is 350 men short: this takes about 3,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.05, 2000 / menScale('CHN')!, 1.5644171779141105)).toBe(`There are not enough men in the reserve: this takes about 3,000 men and about 2,000 are left.${CLASS}`);
  });

  it("C. the edges through the function: never the need's figure, fewer than 1,000, and a whole count as built", () => {
    const per = menScale('CHN')!, cls = 1.5644171779141105, need = 0.27;
    expect(noMenWords('CHN', need, 9000 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 9,000 are left.${CLASS}`);
    // About 17,600 left of 18,090 would read "about 18,000", the need's own figure. Re-pinned in round 6 to her fifth read
    // of 14:08Z, her own sentence for this case: the shortfall (round 5 had both to the hundred, "about 18,000 men and
    // about 17,600 are left"; round 4 "about 17,000 are left").
    expect(noMenWords('CHN', need, 17600 / per, cls)).toBe(`The reserve is 490 men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', need, 300 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and fewer than 1,000 are left.${CLASS}`);
    expect(noMenWords('CHN', need, 0, cls)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and fewer than 1,000 are left.${CLASS}`);
    expect(noMenWords('CHN', 3, 0.2, cls)).toBe(`There are not enough men in the reserve: this takes three divisions' worth and less than half of one is left.${CLASS}`);
    expect(noMenWords('CHN', 3, 1.4, cls)).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about one is left.${CLASS}`);
    expect(noMenWords('JAP', 0.27, 0, 1)).toBeNull();
  });

  // Round 5. The design director's ruling 4 of 26 November 2026, 06:04Z: "The floor guards a divide only: an order needs
  // its own men, so Taichow's 6,000 are raised from 6,500; refusal and card then both read 6,000." Under the far switch
  // manpower.ts raisable divides by the order's own divisions (0.09 for Taichow, 6,030 men at 67,000 to a division);
  // the far-off test is in tests/rifles-taps-off.test.ts.
  it("R4. Taichow's cadre on the live Ningpo board: raised with 6,500 and with 6,030 in reserve, the reserve falling by its own 6,030 men; refused with 6,029", () => {
    for (const men of [6500, 6030]) {
      const b = ningpo(men);
      expect(b.why, `${men}`).toBeNull();
      const r = TC().order(`cadre:${b.id}`, -1) as { ok: boolean };
      expect(r.ok, `${men}`).toBe(true);
      const after = loadGame((TC().save() as { text: string }).text)!;
      expect(after.flags['mp:CHN'] * menScale('CHN')!, `${men}`).toBeCloseTo(men - 6030, 6);
      expect(after.nations.CHN.queue.some((q) => q.cadre === b.id), `${men}`).toBe(true);
    }
    const short = ningpo(6029);
    expect(short.why).not.toBeNull();
    expect((TC().order(`cadre:${short.id}`, -1) as { ok: boolean }).ok).toBe(false);
    expect(loadGame((TC().save() as { text: string }).text)!.flags['mp:CHN'] * menScale('CHN')!).toBeCloseTo(6029, 6);
  });

  // Round 5's ledger sceptic, L-F1: the order of a small corps' cadre draws its own share of men (cadreTerms, 0.09 of a
  // division for Taichow), and taking the order back gave back a whole division's worth for each of its divisions (the
  // Build's divs), 67,470 men from 6,500. Taken back, the order gives back the men it drew, and the rifles, to the man.
  it("L-F1. Taichow's cadre ordered and taken back on the live Ningpo board: the reserve is 6,500 again, and again after three more", () => {
    const b = ningpo(6500);
    const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
    const rifles0 = stockOf(read(), 'CHN', 'rifles');
    for (let i = 0; i < 4; i++) {
      expect((TC().order(`cadre:${b.id}`, -1) as { ok: boolean }).ok, `${i}`).toBe(true);
      expect(read().flags['mp:CHN'] * menScale('CHN')!, `${i}`).toBeCloseTo(470, 6);
      const q = read().nations.CHN.queue.find((y) => y.cadre === b.id)!;
      expect((TC().cancel(q.id) as { ok: boolean }).ok, `${i}`).toBe(true);
      const h = read();
      expect(h.flags['mp:CHN'] * menScale('CHN')!, `${i}`).toBeCloseTo(6500, 6);
      expect(stockOf(h, 'CHN', 'rifles'), `${i}`).toBeCloseTo(rifles0, 9);
    }
  });

  // Her fourth read of 06:02Z, point 2: "Not 1,000 less. Where what is left would round to the need's own figure, both go
  // to the hundred ... (the need also to the hundred if it is not a whole thousand ...)". Where they would still read the
  // same at the hundred, the ten, then the man without "about": the form nearest her rule, for her word.
  it("W2. the hundred, on the live boards: Chuchow at 17,600, 9,000 and 499 left; Taichow at 5,800, 5,000 and 6,029 (re-pinned in round 6 to the fifth read)", () => {
    // Her bold sentence for this live case, word for word: "this takes about 18,000 men and about 17,600 are left". The
    // need to the hundred is taken downward (18,090 -> 18,000, 6,030 -> 6,000, any 17,9xx -> 17,900, her three figures);
    // where what is left at the hundred would then read as the need or more, the ten (18,090 with 18,060 left).
    // Re-pinned in round 6 to her fifth read of 14:08Z (it replaces this read's point 2): where what is left, at the card
    // note's thousand, is the need's figure, the shortfall, exact; below it, as laid.
    expect(chuchowWhy(17600)).toBe(`The reserve is 490 men short: this takes about 18,000 men.${CLASS}`);
    expect(chuchowWhy(9000)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 9,000 are left.${CLASS}`);
    expect(chuchowWhy(499)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and fewer than 1,000 are left.${CLASS}`);
    expect(ningpo(5800).why).toBe(`The reserve is 230 men short: this takes about 6,000 men.${CLASS}`);
    expect(ningpo(5000).why).toBe(`There are not enough men in the reserve: this takes about 6,000 men and about 5,000 are left.${CLASS}`);
    expect(ningpo(6029).why).toBe(`The reserve is one man short: this takes about 6,000 men.${CLASS}`);
  });

  it('W2. the edges through the function: the ten, the man, a need under 1,000 men, and whole counts as built', () => {
    // Re-pinned in round 6 to her fifth read of 14:08Z: the need always at the card note's measure, the thousand
    // ("about 18,000 men", never "about 18,090" nor "18,090"); where what is left reads at that measure as the need's
    // figure, the shortfall, exact (round 5 had the hundred, the ten and the man here).
    const per = menScale('CHN')!, cls = 1.5644171779141105;
    expect(noMenWords('CHN', 0.27, 18000 / per, cls)).toBe(`The reserve is 90 men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 18060 / per, cls)).toBe(`The reserve is 30 men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 18088 / per, cls)).toBe(`The reserve is two men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 17400 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 17,000 are left.${CLASS}`);
    // A need under 1,000 men (no live order on China's map is one; 0.01 of a division is 670 men): the need at the card
    // note's own measure, as menWorth says it ("about 1,000 men"), and what is left below that figure as laid.
    expect(noMenWords('CHN', 0.01, 300 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 1,000 men and fewer than 1,000 are left.${CLASS}`);
    expect(noMenWords('CHN', 0.01, 30 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 1,000 men and fewer than 1,000 are left.${CLASS}`);
    expect(noMenWords('CHN', 0.01, 600 / per, cls)).toBe(`The reserve is 70 men short: this takes about 1,000 men.${CLASS}`);
    expect(noMenWords('CHN', 1, 0.7, cls)).toBe(`There are not enough men in the reserve: this takes one division's worth and less than one is left.${CLASS}`);
    expect(noMenWords('CHN', 3, 1.4, cls)).toBe(`There are not enough men in the reserve: this takes three divisions' worth and about one is left.${CLASS}`);
    expect(noMenWords('JAP', 0.09, 0, 1)).toBeNull();
  });

  // The UI director's fifth read of 26 November 2026, 14:08Z (it replaces point 2 of her fourth read, both to the
  // hundred): "1. The need always takes the card note's own figure ... 2. Where what is left, read at that same measure,
  // would equal the need's figure or pass it, say the shortfall: The reserve is {490} men short: this takes about
  // {18,000} men. About {105,000} men come of age each month in the land you still hold. The shortfall is exact, with no
  // 'about': numbers in words to ten, figures from 11. ... 3. At the last man: The reserve is one man short ...
  // Unchanged: where what is left reads below the need's figure, as laid." Her examples, each on its live board.
  it('W5. her example: Chuchow, 17,600 left: "The reserve is 490 men short: this takes about 18,000 men. ..."', () => {
    expect(chuchowWhy(17600)).toBe(`The reserve is 490 men short: this takes about 18,000 men.${CLASS}`);
  });

  it('W5. her example: Chuchow, 18,000 left: "The reserve is 90 men short: ..."', () => {
    expect(chuchowWhy(18000)).toBe(`The reserve is 90 men short: this takes about 18,000 men.${CLASS}`);
  });

  it('W5. her example: Taichow, 6,000 left: "The reserve is 30 men short: this takes about 6,000 men. ..."; the card\'s note gives the same figure', () => {
    const t = ningpo(6000);
    expect(t.why).toBe(`The reserve is 30 men short: this takes about 6,000 men.${CLASS}`);
    expect(t.note).toBe('Forms up at Chungking, for 50% of the price of a new corps. Takes about 6,000 men and 1,900 rifles.');
  });

  it('W5. her example: Taichow, 5,800 left: "The reserve is 230 men short: ..." (5,800 at the note\'s thousand is 6,000, the need\'s figure)', () => {
    expect(ningpo(5800).why).toBe(`The reserve is 230 men short: this takes about 6,000 men.${CLASS}`);
  });

  it('W5. her example, unchanged: below the need\'s figure, as laid ("about 18,000 men and about 9,000 are left"; "fewer than 1,000 are left")', () => {
    expect(chuchowWhy(9000)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 9,000 are left.${CLASS}`);
    expect(chuchowWhy(499)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and fewer than 1,000 are left.${CLASS}`);
  });

  it('W5. at the last man: "The reserve is one man short: this takes about 18,000 men. ..." (Chuchow 18,089 left; Taichow 6,029)', () => {
    expect(chuchowWhy(18089)).toBe(`The reserve is one man short: this takes about 18,000 men.${CLASS}`);
    expect(ningpo(6029).why).toBe(`The reserve is one man short: this takes about 6,000 men.${CLASS}`);
  });

  it('W5. the shortfall in words to ten and in figures from 11, through the function', () => {
    const per = menScale('CHN')!, cls = 1.5644171779141105;
    expect(noMenWords('CHN', 0.27, 18080 / per, cls)).toBe(`The reserve is ten men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 18079 / per, cls)).toBe(`The reserve is 11 men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 17500 / per, cls)).toBe(`The reserve is 590 men short: this takes about 18,000 men.${CLASS}`);
    expect(noMenWords('CHN', 0.27, 17499 / per, cls)).toBe(`There are not enough men in the reserve: this takes about 18,000 men and about 17,000 are left.${CLASS}`);
  });
});

// The UI director's sixth read (26 November 2026, 18:55Z), point 3: the rifles a fold gives the store are said in the
// fold's news, under the rifles switch (only where a store exists), at the store line's own measure (to the hundred,
// rifles.ts storeRifles), so the news and the store agree; where that reads 0, the exact figure in words to ten. On the
// round 6 builder's live boards (China seated, seed 7, the bridge's own start and the Play list, each pair worn to 0.6
// of its full by hand and folded through the 3D game's own action).
describe('the sixth read, point 3: the fold\'s news says the rifles it gives the store', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  // (The Play list, SHIP_PLAY_A15B57BEB of /mnt/project-files/gates/gamestart.ts, copied.)
  const SHIP_PLAY = ['nicknames', 'marked', 'taskforcerule', 'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule',
    'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule', 'columns',
    'logistics:lorryShift', 'logistics:wagons', 'logistics:dumps', 'seekoncerule'];
  const CADRE = ' Its cadre has gone home and can be raised again from the arsenal.';
  /**
   * The board: China's two corps by name (or, with no names, the first pair of whole-size infantry corps of one size in
   * one province), worn to 0.6 of their full; `worn`, if given, the folded corps' armed level above its strength in
   * whole rifles. Folded through TC.act; the news it wrote, and the store's gain in whole rifles.
   */
  const board = (keep: string, gone: string, worn?: number) => {
    TC().start({ view: 'grand', human: 'CHN', seed: 7, world: true });
    TC().r2Ship(SHIP_PLAY);
    const g = loadGame((TC().save() as { text: string }).text)!;
    let k = g.corps.find((c) => c.name === keep && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === gone && c.nat === 'CHN')!;
    if (!keep) {
      const cs = g.corps.filter((c) => c.nat === 'CHN' && !c.dead && (c.full ?? 1) === 1 && c.divs >= 1 && c.kind === 'inf');
      [k, x] = cs.flatMap((a) => cs.filter((y) => y !== a && y.reg === a.reg && y.divs === a.divs).map((y) => [a, y]))[0]!;
    }
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    if (worn !== undefined) g.flags[`rfa:${x.id}`] = x.str + worn / (x.divs * PER);
    TC().load(saveGame(g));
    const b = loadGame((TC().save() as { text: string }).text)!;
    const s0 = stockOf(b, 'CHN', 'rifles'), h0 = b.headlines.length;
    expect((TC().act(`fold:${k.id}:${x.id}`) as { ok: boolean }).ok).toBe(true);
    const a = loadGame((TC().save() as { text: string }).text)!;
    return { news: a.headlines.slice(h0).map((h) => h.text), gain: Math.round((stockOf(a, 'CHN', 'rifles') - s0) * PER), at: a.regions[k.reg].name, keep: k.name, gone: x.name, store: riflesView(a, 'CHN')!.stock - riflesView(b, 'CHN')!.stock };
  };
  const hundred = (x: number): string => (Math.round(x / 100) * 100).toLocaleString('en-US');

  it('no men sent back: Chuchow, "and 2,300 spare rifles to the store"; Ningpo, "1,900"', () => {
    const c = board('3rd War Area: 23rd Army Group and the New Fourth Army', '3rd War Area: 10th Army Group');
    expect(c.gain).toBe(2300);
    expect(c.news).toEqual([`3rd War Area: 10th Army Group is folded into 3rd War Area: 23rd Army Group and the New Fourth Army at Chuchow: about 51,000 men in one corps, and 2,300 spare rifles to the store.${CADRE}`]);
    const n = board('3rd War Area (the Chekiang coast)', '10th Army Group (Taichow)');
    // (Past the kept corps' full 1,150 and the folded corps' worn part 767: 1,917, the store's figure to the hundred.)
    expect(n.gain).toBe(1917);
    expect(hundred(n.store)).toBe('1,900');
    expect(n.news).toEqual([`10th Army Group (Taichow) is folded into 3rd War Area (the Chekiang coast) at Ningpo: about 9,000 men in one corps, and 1,900 spare rifles to the store.${CADRE}`]);
  });

  it('men sent back and nothing more: Changsha, as built', () => {
    const c = board('', '');
    expect(c.at).toBe('Changsha');
    expect(c.gain).toBe(8520);
    expect(c.news).toEqual([`${c.gone} is folded into ${c.keep} at Changsha: about 134,000 men in one corps, about 27,000 sent back to the reserve, and their rifles to the store.${CADRE}`]);
    expect(c.news[0]).toBe(`9th War Area: 27th Army Group is folded into 9th War Area: 15th Army Group at Changsha: about 134,000 men in one corps, about 27,000 sent back to the reserve, and their rifles to the store.${CADRE}`);
  });

  it('both: Changsha with the folded corps armed 1,200 rifles above its strength, "and their rifles and 1,200 more to the store"', () => {
    const c = board('', '', 1200);
    expect(c.gain).toBe(8520 + 1200);
    expect(c.news).toEqual([`9th War Area: 27th Army Group is folded into 9th War Area: 15th Army Group at Changsha: about 134,000 men in one corps, about 27,000 sent back to the reserve, and their rifles and 1,200 more to the store.${CADRE}`]);
  });

  it('spare rifles that read 0 at the hundred: the exact figure, in words to ten', () => {
    const K = '3rd War Area: 23rd Army Group and the New Fourth Army', G = '3rd War Area: 10th Army Group';
    const head = `${G} is folded into ${K} at Chuchow: about 51,000 men in one corps`;
    expect(board(K, G, 1).news).toEqual([`${head}, and one spare rifle to the store.${CADRE}`]);
    expect(board(K, G, 7).news).toEqual([`${head}, and seven spare rifles to the store.${CADRE}`]);
    expect(board(K, G, 30).news).toEqual([`${head}, and 30 spare rifles to the store.${CADRE}`]);
    // (Nothing given: as built.)
    expect(board(K, G, 0).news).toEqual([`${head}.${CADRE}`]);
    // And beside men sent back: "and one more".
    expect(board('', '', 1).news[0]).toMatch(/about 27,000 sent back to the reserve, and their rifles and one more to the store\. Its cadre/);
  });
});

// The UI director's sixth read (26 November 2026, 18:55Z), point 4: a need under 500 men (which reads no thousand) is
// said exactly, with no "about", in menWorth and in the refusal alike, so the two keep one figure: "The reserve is {69}
// men short: this takes {469} men." No order on China's map is one today, so through the functions.
describe('the sixth read, point 4: a need under 500 men, said exactly', () => {
  const CLASS = ' About 105,000 men come of age each month in the land you still hold.';
  const per = 67000, cls = 1.5644171779141105;

  it('menWorth, the order\'s note and the fold card say "469 men"; 500 and up as before', () => {
    expect(menScale('CHN')).toBe(per);
    expect(menWorth(per, 469 / per)).toBe('469 men');
    expect(menWorth(per, 469 / per, false)).toBe('469 men');
    expect(menWorth(per, 499 / per)).toBe('499 men');
    expect(menWorth(per, 7 / per)).toBe('seven men');
    expect(menWorth(per, 1 / per)).toBe('one man');
    expect(menWorth(per, 500 / per)).toBe('about 1,000 men');
    expect(menWorth(per, 0.27)).toBe('about 18,000 men');
    expect(menWorth(per, 3)).toBe("three divisions' worth of men");
    const g = grand();
    expect(riflesTakes(g, 'CHN', 469 / per)).toBe('Takes 469 men and 100 rifles.');
    expect(foldCardWords('CHN').cadre({ cadreCost: 0, cadreMen: (469 / per) * MEN_PER_DIV } as never, '0')).toBe('469 men from the reserve');
  });

  it('the refusal: "The reserve is 69 men short: this takes 469 men. ..."', () => {
    expect(noMenWords('CHN', 469 / per, 400 / per, cls)).toBe(`The reserve is 69 men short: this takes 469 men.${CLASS}`);
    expect(noMenWords('CHN', 469 / per, 0, cls)).toBe(`The reserve is 469 men short: this takes 469 men.${CLASS}`);
    expect(noMenWords('CHN', 469 / per, 468 / per, cls)).toBe(`The reserve is one man short: this takes 469 men.${CLASS}`);
    // (500 men and up: as laid in the fifth read.)
    expect(noMenWords('CHN', 0.01, 600 / per, cls)).toBe(`The reserve is 70 men short: this takes about 1,000 men.${CLASS}`);
  });
});

// The UI director's seventh read (26 November 2026, 22:58Z), point 2: "The card read before folding gives the spare
// rifles, from the same function as the news, so the two never differ. Under the rifles switch; off as today." Both
// cards take the line from fold.ts foldCardLines, which reckons what the fold would give by rifles.ts' own reckoning
// (riflesFoldGives, the reckoning riflesFold gives by) and hands it to foldWords, the news's own function. On the round 6
// builder's live boards (China seated, seed 7, the bridge's own start and the Play list, each pair worn to 0.6 of its
// full by hand): the 3D card is read through the bridge before the fold, the page's line from the same helper on the
// same board (the page's wiring in ui/main.ts foldCard is read, not run), and the news after the fold through TC.act.
describe("the seventh read, point 2: the card before the fold gives the spare rifles the news gives after it", () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
  type Row = { lines: string[]; buttons: { act: string }[] };
  // (The Play list, SHIP_PLAY_A15B57BEB of /mnt/project-files/gates/gamestart.ts, copied.)
  const SHIP_PLAY = ['nicknames', 'marked', 'taskforcerule', 'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule',
    'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule', 'columns',
    'logistics:lorryShift', 'logistics:wagons', 'logistics:dumps', 'seekoncerule'];
  const CADRE = ' Its cadre has gone home and can be raised again from the arsenal.';
  const K = '3rd War Area: 23rd Army Group and the New Fourth Army', G = '3rd War Area: 10th Army Group';
  /**
   * The board of the sixth read's point 3 (see there); `ask` times the 3D card is asked for before the fold. The 3D
   * card's lines and the page's helper lines before the fold, the news after it, the store's gain and the whole save.
   */
  const board = (keep: string, gone: string, worn?: number, ask = 1) => {
    TC().start({ view: 'grand', human: 'CHN', seed: 7, world: true });
    TC().r2Ship(SHIP_PLAY);
    const g = loadGame((TC().save() as { text: string }).text)!;
    let k = g.corps.find((c) => c.name === keep && c.nat === 'CHN')!, x = g.corps.find((c) => c.name === gone && c.nat === 'CHN')!;
    if (!keep) {
      const cs = g.corps.filter((c) => c.nat === 'CHN' && !c.dead && (c.full ?? 1) === 1 && c.divs >= 1 && c.kind === 'inf');
      [k, x] = cs.flatMap((a) => cs.filter((y) => y !== a && y.reg === a.reg && y.divs === a.divs).map((y) => [a, y]))[0]!;
    }
    for (const c of [k, x]) { c.str = 0.6 * (c.full ?? 1); c.supplied = true; }
    if (worn !== undefined) g.flags[`rfa:${x.id}`] = x.str + worn / (x.divs * PER);
    TC().load(saveGame(g));
    const b = loadGame((TC().save() as { text: string }).text)!;
    const cards: string[][] = [];
    for (let i = 0; i < ask; i++) {
      const p = TC().page(`fold:${k.reg}`) as { sections: { rows: Row[] }[] };
      cards.push(p.sections.flatMap((y) => y.rows).find((r) => r.buttons[0].act === `fold:${k.id}:${x.id}`)!.lines);
    }
    const bk = b.corps.find((c) => c.id === k.id)!, bx = b.corps.find((c) => c.id === x.id)!;
    const page = foldCardLines(b, 'CHN', foldView(b, bk, bx));
    const s0 = stockOf(b, 'CHN', 'rifles'), h0 = b.headlines.length;
    expect((TC().act(`fold:${k.id}:${x.id}`) as { ok: boolean }).ok).toBe(true);
    const text = (TC().save() as { text: string }).text, a = loadGame(text)!;
    return { card: cards[0] ?? [], cards, page, news: a.headlines.slice(h0).map((h) => h.text), gain: Math.round((stockOf(a, 'CHN', 'rifles') - s0) * PER), text, at: a.regions[k.reg].name };
  };
  /** The spare rifles' figure as the card says it and as the news says it. */
  const cardFigure = (lines: string[]): string | null => {
    for (const l of lines) {
      const m = /^(\S+) spare rifles? (?:goes|go) to the store\.$/.exec(l) ?? /, and their rifles and (\S+) more to the store\.$/.exec(l);
      if (m) return m[1].toLowerCase();
    }
    return null;
  };
  const newsFigure = (news: string): string | null => (/, and (\S+) spare rifles? to the store\./.exec(news) ?? /, and their rifles and (\S+) more to the store\./.exec(news))?.[1] ?? null;
  const rifleLines = (lines: string[]): string[] => lines.filter((l) => /to the store/.test(l));

  it('no men over, spare rifles: Chuchow, "2,300 spare rifles go to the store."; Ningpo, "1,900 ..."; the news after gives the same figure', () => {
    const c = board(K, G);
    expect(rifleLines(c.card)).toEqual(['2,300 spare rifles go to the store.']);
    expect(c.page.over).toBe('2,300 spare rifles go to the store.');
    expect(c.news).toEqual([`${G} is folded into ${K} at Chuchow: about 51,000 men in one corps, and 2,300 spare rifles to the store.${CADRE}`]);
    expect(cardFigure(c.card)).toBe(newsFigure(c.news[0]));
    expect(c.gain).toBe(2300);
    const n = board('3rd War Area (the Chekiang coast)', '10th Army Group (Taichow)');
    expect(n.at).toBe('Ningpo');
    expect(rifleLines(n.card)).toEqual(['1,900 spare rifles go to the store.']);
    expect(n.page.over).toBe('1,900 spare rifles go to the store.');
    expect(newsFigure(n.news[0])).toBe('1,900');
    expect(cardFigure(n.card)).toBe(newsFigure(n.news[0]));
  });

  it('men over, nothing more: Changsha, as built, "About 27,000 men over go back to the reserve, and their rifles to the store."', () => {
    const c = board('', '');
    expect(c.at).toBe('Changsha');
    expect(rifleLines(c.card)).toEqual(['About 27,000 men over go back to the reserve, and their rifles to the store.']);
    expect(c.page.over).toBe('About 27,000 men over go back to the reserve, and their rifles to the store.');
    expect(c.news[0]).toMatch(/, about 27,000 sent back to the reserve, and their rifles to the store\. Its cadre/);
    expect(cardFigure(c.card)).toBeNull();
    expect(newsFigure(c.news[0])).toBeNull();
  });

  it('both: Changsha with the folded corps armed 1,200 above its strength, "... and their rifles and 1,200 more to the store."', () => {
    const c = board('', '', 1200);
    expect(rifleLines(c.card)).toEqual(['About 27,000 men over go back to the reserve, and their rifles and 1,200 more to the store.']);
    expect(c.page.over).toBe('About 27,000 men over go back to the reserve, and their rifles and 1,200 more to the store.');
    expect(c.news[0]).toMatch(/, about 27,000 sent back to the reserve, and their rifles and 1,200 more to the store\. Its cadre/);
    expect(cardFigure(c.card)).toBe('1,200');
    expect(cardFigure(c.card)).toBe(newsFigure(c.news[0]));
  });

  it('small figures as the news: "One spare rifle goes to the store."; "Seven ..."; "Ten ..."; "30 ..."; at Changsha "and one more"', () => {
    for (const [worn, line, said] of [[1, 'One spare rifle goes to the store.', 'one spare rifle'], [7, 'Seven spare rifles go to the store.', 'seven spare rifles'], [10, 'Ten spare rifles go to the store.', 'ten spare rifles'], [30, '30 spare rifles go to the store.', '30 spare rifles']] as const) {
      const c = board(K, G, worn);
      expect(rifleLines(c.card), String(worn)).toEqual([line]);
      expect(c.page.over, String(worn)).toBe(line);
      expect(c.news, String(worn)).toEqual([`${G} is folded into ${K} at Chuchow: about 51,000 men in one corps, and ${said} to the store.${CADRE}`]);
      expect(cardFigure(c.card), String(worn)).toBe(newsFigure(c.news[0]));
    }
    const c = board('', '', 1);
    expect(rifleLines(c.card)).toEqual(['About 27,000 men over go back to the reserve, and their rifles and one more to the store.']);
    expect(cardFigure(c.card)).toBe(newsFigure(c.news[0]));
  });

  it('neither: no sentence, as today (Chuchow with the folded corps armed at its strength)', () => {
    const c = board(K, G, 0);
    expect(rifleLines(c.card)).toEqual([]);
    expect(c.page.over).toBeNull();
    expect(c.news).toEqual([`${G} is folded into ${K} at Chuchow: about 51,000 men in one corps.${CADRE}`]);
  });

  it('the preview is pure: asking for the card twice and then folding gives the same store and the same save as folding without asking', () => {
    for (const [keep, gone, worn] of [[K, G, undefined], ['', '', 1200], [K, G, 1]] as const) {
      const asked = board(keep, gone, worn, 2), plain = board(keep, gone, worn, 0);
      expect(asked.cards[0]).toEqual(asked.cards[1]);
      expect(asked.gain).toBe(plain.gain);
      expect(asked.text === plain.text, `${keep} ${worn}`).toBe(true);
    }
  });

  it("riflesFoldGives is riflesFold's own figure, and gives nothing", () => {
    const g = grand();
    levyMen(g, 'CHN', 30);
    const at = g.regions[g.nations.CHN.capital].name;
    const a = addCorps(g, 'CHN', 'Kept corps', 'inf', 2, at, {}), b = addCorps(g, 'CHN', 'Folded corps', 'inf', 2, at, {});
    a.str = 0.6; b.str = 0.6;
    const v = foldView(g, a, b), from = Math.max(0, v.str * a.divs - a.str * a.divs);
    const before = JSON.stringify(g.flags);
    const gives = riflesFoldGives(g, a, b, from);
    expect(JSON.stringify(g.flags)).toBe(before);
    expect(Math.round(gives * PER)).toBe(34080);
    expect(foldCardLines(g, 'CHN', v).over).toBe('About 27,000 men over go back to the reserve, and their rifles and 34,100 more to the store.');
    const s = stockOf(g, 'CHN', 'rifles');
    expect(foldCorps(g, a, b)).toBe(true);
    expect((stockOf(g, 'CHN', 'rifles') - s) * PER).toBeCloseTo((gives + v.over) * PER, 6);
    expect(g.headlines[g.headlines.length - 1].text).toBe('Folded corps is folded into Kept corps at Chungking: about 134,000 men in one corps, about 27,000 sent back to the reserve, and their rifles and 34,100 more to the store. Its cadre has gone home and can be raised again from the arsenal.');
  });

  it('no store (the rifles shelf taken away, China\'s row kept), and Japan: the card reads as today', () => {
    for (const [sa, sb] of [[0.6, 0.6], [0.3, 0.3], [0.6, 0.4005]]) {
      const g = grand();
      levyMen(g, 'CHN', 30);
      const at = g.regions[g.nations.CHN.capital].name;
      const a = addCorps(g, 'CHN', 'Kept corps', 'inf', 2, at, {}), b = addCorps(g, 'CHN', 'Folded corps', 'inf', 2, at, {});
      a.str = sa; b.str = sb;
      const shelf = ARMS.nations.CHN.rifles;
      delete ARMS.nations.CHN.rifles;
      try {
        expect(carries(g, 'CHN')).toBe(false);
        const v = foldView(g, a, b);
        expect(foldCardLines(g, 'CHN', v).over, `${sa} ${sb}`).toBe(foldWords(g, 'CHN', v).over);
      } finally { ARMS.nations.CHN.rifles = shelf; }
    }
    const j = grand('JAP', 17);
    levyMen(j, 'JAP', 30);
    const at = j.regions[j.nations.JAP.capital].name;
    const a = addCorps(j, 'JAP', 'Kept corps', 'inf', 2, at, {}), b = addCorps(j, 'JAP', 'Folded corps', 'inf', 2, at, {});
    a.str = 0.6; b.str = 0.6;
    expect(foldCardLines(j, 'JAP', foldView(j, a, b))).toEqual({ men: '30,000 men', one: 'in one corps', over: '6,000 men over go back to the reserve.' });
  });

  // (The sceptic's K4 of the seventh read: fold.ts' own words for foldWords must not say that nothing is said of rifles
  // where no men go back, now that the news and both cards say the spare rifles there.)
  it('fold.ts says what foldWords gives where no men go back: the spare rifles, on the news and on the cards', () => {
    const src = foldText as unknown as string;
    const overDoc = /\/\*\*((?:(?!\*\/)[\s\S])*)\*\/\s*over: string \| null;\n\s*\/\*\* The news' clause for the rifles/.exec(src)?.[1] ?? '';
    const block = /\/\*\*((?:(?!\*\/)[\s\S])*)\*\/\s*export function foldWords\(/.exec(src)?.[1] ?? '';
    const flat = (s: string): string => s.replace(/\s*\n\s*\*\s?/g, ' ');
    expect(flat(overDoc)).toContain('"2,300 spare rifles go to the store."');
    expect(flat(block)).not.toContain('nothing is said of men or rifles going back');
    expect(flat(block)).toContain('"..., and 2,300 spare rifles to the store."');
    expect(flat(block)).toContain('"2,300 spare rifles go to the store."');
  });
});
