// Peace by asking (release 2, src/campaign/parley.ts) as the 3D game is given it, through the bridge's own calls. The
// switch (act 'parleyrule:on|off', the picture's field `parley`, the ship list's road); the foreign office (TC.diplomacy:
// `parley` whole, a `parley` block on each enemy's row in the idiom of the terms card, a sentence in the row's note and
// at the head of the page); the room PEACE TALKS that the general panel draws with no new C++ (TC.page('peace'), on the
// list of rooms, a chip under END THE MONTH while an offer stands); the two acts 'parley:ask:<nat>' and
// 'parley:accept:<nat>'; the declare card's line about a truce. Every word a player is given is plain English: no key
// of the rules, no country's code, and never "VP". And the C++ rows that name the switch: the Options row, the
// picture's field, and the ship list's row, which ships ON.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import parleyData from '../data/campaign/parley.json';
import { atWar, createGame, declareWar, capture, removeCorps } from '../src/campaign/game';
import { CLASSES } from '../src/campaign/navy';
import { PARLEY, parleyGround, parleyMonth, parleyOffer, setParley, truceLeft } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string; danger?: boolean }
interface Row { nat: string; title: string; lines: string[]; tones?: string[]; buttons: Button[]; meter?: number }
interface Page { id: string; title: string; headline: string; note: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
interface Card { nat: string; name: string; label: string; rows: { text: string; met: boolean }[]; n: number; of: number; months: string; then: string; signs: boolean; offer: boolean; terms: string[]; lines: string[] }
interface Talks { cards: Card[]; truces: { nat: string; name: string; left: number; of: number; line: string }[] }
interface View { parley: boolean; pages: { id: string; label: string }[]; todo: { k: string; t: string; tip: string }[] }
interface Dip { wind: string; parley: Talks | null; powers: { nat: string; note: string; parley: Card | null }[] }
const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): View; diplomacy(): Dip | null; page(id: string): Page | null;
  act(a: string): { ok: boolean; note: string; open: string; view: View }; warPlan(on: string): { lines: string[] }; declare(on: string): { ok: boolean; note: string };
  r2Ship(ids: string[]): unknown;
} }).TC;

function seated(nat: string | null): Game {
  const g = startOpen(createGame(17, nat));
  if (nat) { for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g); beginHuman(g); }
  return g;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
const worn = (g: Game, nat: string, str: number): void => { for (const c of g.corps) if (c.nat === nat && !c.dead) c.str = str; };
/**
 * China losing the war the player fights: the rule has read the war once (what Japan held in China before the
 * campaign's first month stays out of the count), its armies are worn down, and five inland cities have fallen since.
 */
function chinaLosing(g: Game): void {
  parleyMonth(g);
  worn(g, 'CHN', 0.3);
  for (const name of ['Changsha', 'Kweilin', 'Foochow', 'Sian', 'Kunming']) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== 'JAP') removeCorps(g, c);
    capture(g, r, 'JAP');
  }
}
const now = (): Game => loadGame(TC.save().text)!;
/** No word of the rule's own book-keeping in what a player is given to read. */
const plainWords = (text: string): void => { expect(text, text).not.toMatch(/\bVP\b|victory point|parley|roused|\bflag|\b(USA|JAP|CHN|MAN|SOV)\b|undefined|NaN|\{|\}/); };
const pageWords = (p: Page): string[] => [p.title, p.headline, p.note, ...p.sections.flatMap((s) => [s.heading, s.text, ...s.rows.flatMap((r) => [r.title, ...r.lines, ...r.buttons.flatMap((b) => [b.label, b.tip])])])];

let japan: string;
beforeAll(() => { japan = saveGame(seated('JAP')); }, 300000);

describe('the switch', () => {
  it('is off in a new war: nothing of the rule is in the picture, the foreign office or the rooms', () => {
    TC.load(japan);
    expect(TC.view().parley).toBe(false);
    const d = TC.diplomacy()!;
    expect(d.parley).toBeNull();
    for (const p of d.powers) expect(p.parley, p.nat).toBeNull();
    expect(d.wind).not.toMatch(/peace/i);
    expect(TC.view().pages.map((p) => p.id)).not.toContain('peace');
    expect(TC.page('peace')).toEqual({ ok: false });
    expect(TC.act('parley:ask:CHN')).toMatchObject({ ok: false, note: 'There is nobody there to ask for peace.' });
    expect(atWar(now(), 'JAP', 'CHN')).toBe(true);
  });

  it('act parleyrule:on and :off switch it in any month, and say what it does', () => {
    TC.load(japan);
    const before = TC.save().text;
    const notes = TC.diplomacy()!.powers.map((p) => p.note);
    const on = TC.act('parleyrule:on');
    expect(on.ok).toBe(true);
    expect(on.view.parley).toBe(true);
    expect(on.note).toBe('Peace by asking is on: a country you are fighting signs a peace once it cannot come at you by sea or by land and has lost more ground to you than it has taken, for 6 months running. Ask in PEACE TALKS at any time; a beaten enemy offers peace itself. Each side keeps the ground it holds, and a truce of 24 months follows. It reads only wars Japan is in, on the whole-world map, at the history dial\'s stops that keep no book.');
    plainWords(on.note);
    expect(now().flags.parley).toBe(1);
    const off = TC.act('parleyrule:off');
    expect(off).toMatchObject({ ok: true, note: 'Peace by asking is off: no country signs a peace for the asking.' });
    expect(off.view.parley).toBe(false);
    expect(now().flags.parley).toBeUndefined();
    // Off again, the foreign office says exactly what it said before.
    expect(TC.diplomacy()!.powers.map((p) => p.note)).toEqual(notes);
    expect(TC.save().text).toBe(before);
  });

  it('the ship list\'s road switches it on for a new war when its row is turned on', () => {
    TC.load(japan);
    TC.r2Ship(['parleyrule']);
    expect(TC.view().parley).toBe(true);
  });
});

describe('a war older than the campaign', () => {
  it('is read the moment the switch goes on: what the player wins in the very first month counts toward a peace', () => {
    TC.load(saveGame(seated('JAP')));
    expect(now().flags['parley:base:JAP:CHN']).toBeUndefined();
    TC.r2Ship(['parleyrule']);
    const g = now(), base = g.flags['parley:base:JAP:CHN'], day1 = parleyGround(g, 'JAP', 'CHN');
    expect(g.turn).toBe(1);
    expect(base).toBe(day1.lost - day1.taken);
    expect(base).toBeGreaterThan(0);
    // Changsha, the prize of the first month's fighting, taken before the rule's first month opens.
    const r = g.byName.Changsha;
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== 'JAP') removeCorps(g, c);
    capture(g, r, 'JAP');
    opening(g);
    const after = parleyGround(g, 'JAP', 'CHN');
    expect(g.flags['parley:base:JAP:CHN']).toBe(base);
    expect(after.lost - after.taken - after.before).toBe(r.vp);
    // Switched off, what was read is struck; on again, the war is read anew from where it stands.
    setParley(g, false);
    expect(g.flags['parley:base:JAP:CHN']).toBeUndefined();
    setParley(g, true);
    expect(g.flags['parley:base:JAP:CHN']).toBe(base + r.vp);
  });
});

describe('the foreign office and the room', () => {
  it('each enemy the rule reads has its card: a label, three rows met or not, the months counted, what follows', () => {
    TC.load(japan);
    TC.act('parleyrule:on');
    const d = TC.diplomacy()!;
    expect(d.parley!.cards.map((c) => c.nat)).toEqual(['CHN']);
    expect(d.parley!.truces).toEqual([]);
    const china = d.powers.find((p) => p.nat === 'CHN')!;
    expect(china.parley).toEqual(d.parley!.cards[0]);
    expect(china.parley).toMatchObject({
      nat: 'CHN', name: 'China', label: 'China signs a peace when all three have held for 6 months running',
      // (Japan's war in China is older than the campaign: what it held on the first day is no ground lost in it.)
      rows: [{ text: 'It cannot come at you by sea', met: true }, { text: 'It cannot come at you by land', met: false }, { text: 'It has lost more ground to you since this campaign began than it has taken from you, by 5 or more', met: false }],
      n: 0, of: 6, months: '0 of 6 months', then: 'China will not talk yet.', signs: false, offer: false,
    });
    expect(china.note).toBe('At war with Japan and Manchukuo. China will not talk peace yet (0 of 6 months)');
    // Nobody else's row carries one: Japan's own never, and no war the computer fights on both sides.
    for (const p of d.powers) if (p.nat !== 'CHN') { expect(p.parley, p.nat).toBeNull(); expect(p.note, p.nat).not.toMatch(/peace|truce/i); }
    expect(d.wind).not.toMatch(/peace/i);
  });

  it('PEACE TALKS is on the list of rooms, and the general panel\'s page says it all', () => {
    TC.load(japan);
    TC.act('parleyrule:on');
    expect(TC.view().pages).toContainEqual({ id: 'peace', label: 'PEACE TALKS' });
    const p = TC.page('peace')!;
    expect(p).toMatchObject({ id: 'peace', title: 'PEACE TALKS', headline: 'Nobody you are fighting will talk yet.', top: [] });
    expect(p.note).toBe('An enemy signs a peace when it cannot come at you by sea, cannot come at you by land, and has lost more ground to you than it has taken from you, and all three have held for 6 months running. Each side then keeps the ground it holds, and a truce of 24 months follows. Asking costs nothing.');
    expect(p.sections.map((s) => s.heading)).toEqual(['AT WAR WITH YOU']);
    const row = p.sections[0].rows[0];
    expect(row).toMatchObject({ nat: 'CHN', title: 'China', meter: 0 });
    expect(row.lines).toEqual([
      'China signs a peace when all three have held for 6 months running:',
      'It cannot come at you by sea: Yes.',
      'It cannot come at you by land: Not yet. Where your armies meet, it has about as many men as you. It must have no more than three men for every five of yours.',
      'It has lost more ground to you since this campaign began than it has taken from you, by 5 or more: Not yet. You are 5 short; each place counts for the number beside it. Of its own ground, what lies beside ground your side holds: Changsha (1), Foochow (1). The place of its own that counts most is Chungking (4).',
      // (the count laid open, the Pacific playtest of December 2026: what counts for him, what against him, and the sum against the lead)
      'Counted for you, 20, its own ground that you or your allies hold: Nanking (3), Shanghai (3), Canton (2), Hankow (2), Peiping (2) and 7 more worth 8. Of no count: Amoy, Anking, Anyang and 24 more.',
      'Counted against you, 0: it and its allies hold none of your own ground that counts.',
      '20 for you less 0 against you, less 20 that stood for you on the first day of this campaign, leaves nothing either way. It takes 5 for you.',
      '0 of 6 months.',
      'China will not talk yet.',
    ]);
    expect(row.tones).toEqual(['muted', 'green', 'muted', 'muted', 'muted', 'muted', 'muted', '', '']);
    expect(row.buttons).toEqual([{ label: 'ASK FOR PEACE', act: 'parley:ask:CHN', ok: true, tip: 'Ask China for peace. It answers at once, and asking costs nothing.' }]);
    for (const w of pageWords(p)) plainWords(w);
    // No chip while nobody offers.
    expect(TC.view().todo.map((t) => t.k)).not.toContain('page:peace');
  });

  it('ASK FOR PEACE, refused: the answer is the act\'s note, and nothing has changed', () => {
    TC.load(japan);
    TC.act('parleyrule:on');
    const before = TC.save().text;
    const a = TC.act('parley:ask:CHN');
    expect(a).toMatchObject({ ok: false, open: '', note: 'China will not talk yet: it can still come at you by land and it has not lost more ground to you since this campaign began than it has taken from you by the 5 it takes (you are 5 short; what you held on the first day is not counted). All three must hold together for 6 months running: 0 of 6 months so far.' });
    expect(TC.save().text).toBe(before);
    expect(TC.act('parley:ask:GER')).toMatchObject({ ok: false, note: 'There is nobody there to ask for peace.' });
    expect(TC.act('parley:accept:CHN')).toMatchObject({ ok: false, note: 'China has made you no offer of peace.' });
    expect(TC.act('parley:burn:CHN')).toMatchObject({ ok: false, note: '' });
    expect(TC.save().text).toBe(before);
  });

  it('three times Yes and nothing counted yet: the line says when the count is taken', () => {
    const g = loadGame(japan)!;
    setParley(g, true);
    chinaLosing(g);
    TC.load(saveGame(g));
    const row = TC.page('peace')!.sections[0].rows[0];
    expect(row.tones?.slice(1, 4)).toEqual(['green', 'green', 'green']);
    expect(row.lines[4]).toBe('0 of 6 months. All three hold now. The count is taken as each month turns, before the armies move, and last time they did not all hold.');
    // (counted once, the months speak for themselves)
    opening(g, 1);
    TC.load(saveGame(g));
    expect(TC.page('peace')!.sections[0].rows[0].lines[4]).toBe('1 of 6 months.');
  });

  it('an offer: the chip, the head of the foreign office, ACCEPT on the page; accepted, the room shows the truce', () => {
    const g = loadGame(japan)!;
    setParley(g, true);
    chinaLosing(g);
    opening(g, 6);
    expect(parleyOffer(g, 'CHN')).toBe(true);
    TC.load(saveGame(g));
    const chip = TC.view().todo.find((t) => t.k === 'page:peace')!;
    expect(chip).toEqual({ k: 'page:peace', t: 'CHINA OFFERS PEACE', tip: 'China has offered you peace: each side keeps the ground it holds. The offer stands while it cannot come at you and has lost more than it has taken. Open PEACE TALKS.' });
    const d = TC.diplomacy()!;
    expect(d.wind).toMatch(/ China has offered you peace: open PEACE TALKS\.$/);
    expect(d.powers.find((p) => p.nat === 'CHN')!.note).toBe('At war with Japan and Manchukuo. China has offered you peace: open PEACE TALKS');
    expect(d.parley!.cards[0]).toMatchObject({ nat: 'CHN', n: 6, months: '6 of 6 months', signs: true, offer: true, then: 'China will sign if you ask.' });
    const p = TC.page('peace')!;
    expect(p.headline).toBe('China has offered you peace.'); // (one short line: the whole sentence stands in the card below)
    const row = p.sections[0].rows[0];
    expect(row.meter).toBe(1);
    // (the last line, in amber: what the peace costs in money where it ends his last war, warpurse.ts peacePurse)
    expect(row.lines.slice(4)).toEqual(['6 of 6 months.', 'China has offered you peace. The offer stands while all three hold.', 'Each side keeps the ground it holds.', 'You would keep Nanking, Shanghai, Canton and 41 more.', 'It would end your last war: your industry goes back to half speed, about 1,626 a month less.']);
    expect(row.tones).toEqual(['muted', 'green', 'green', 'green', '', 'amber', 'muted', 'muted', 'amber']);
    expect(row.buttons).toEqual([{ label: 'ACCEPT', act: 'parley:accept:CHN', ok: true, tip: 'Accept China\'s offer. Peace is made at once: each side keeps the ground it holds, and a truce of 24 months follows. It would end your last war: your industry goes back to half speed, about 1,626 a month less.', danger: true }]);
    for (const w of pageWords(p)) plainWords(w);
    const a = TC.act('parley:accept:CHN');
    expect(a).toMatchObject({ ok: true, open: '', note: 'Japan makes peace with China and keeps Nanking, Shanghai, Canton and 41 more.' });
    const after = now();
    expect(atWar(after, 'JAP', 'CHN')).toBe(false);
    expect(truceLeft(after, 'JAP', 'CHN')).toBe(24);
    // The room stays, with the truce; the chip is gone; the foreign office carries the truce.
    expect(a.view.pages).toContainEqual({ id: 'peace', label: 'PEACE TALKS' });
    expect(a.view.todo.map((t) => t.k)).not.toContain('page:peace');
    const q = TC.page('peace')!;
    expect(q.headline).toBe('You are at peace under a truce.');
    expect(q.sections.map((s) => s.heading)).toEqual(['TRUCES']);
    expect(q.sections[0].rows).toEqual([{ nat: 'CHN', title: 'China', lines: ['Truce with China: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.'], tones: [''], buttons: [] }]);
    expect(TC.diplomacy()!.parley).toEqual({ cards: [], truces: [{ nat: 'CHN', name: 'China', left: 24, of: 24, line: 'Truce with China: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.' }], falls: [] });
    // The declare card says what war on it would end, and the declaration's own answer says it was ended.
    expect(TC.warPlan('CHN').lines).toContain('You are in a truce with China, with 24 of its 24 months left. Declaring war ends it.');
    expect(TC.warPlan('SOV').lines.join(' ')).not.toMatch(/truce/);
    const w = TC.declare('CHN');
    expect(w.ok).toBe(true);
    expect(w.note).toContain('The truce is broken. Japan breaks its truce with China.');
    expect(atWar(now(), 'JAP', 'CHN')).toBe(true);
    expect(truceLeft(now(), 'JAP', 'CHN')).toBe(0);
  });

  it('ASK FOR PEACE where it will sign makes the peace at once: the button is marked as one that cannot be undone', () => {
    const g = loadGame(japan)!;
    setParley(g, true);
    declareWar(g, 'JAP', 'USA');
    for (const f of g.fleets) if (f.nat === 'USA') for (const k of CLASSES) f.ships[k] = Math.floor(f.ships[k] * 0.3);
    for (const name of ['Pearl Harbor', 'Honolulu', 'Wake', 'Guam', 'Lingayen', 'Manila', 'Bataan', 'Cebu', 'Davao']) {
      const r = g.byName[name];
      for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== 'JAP') removeCorps(g, c);
      capture(g, r, 'JAP');
    }
    opening(g, 6);
    delete g.flags['parley:offer:JAP:USA']; // (asked before any offer is on the table)
    TC.load(saveGame(g));
    const d = TC.diplomacy()!;
    expect(d.parley!.cards.map((c) => c.nat)).toEqual(['CHN', 'USA']);
    expect(d.powers.find((p) => p.nat === 'USA')!.note).toMatch(/\. America will sign a peace if you ask: open PEACE TALKS$/);
    expect(d.wind).toMatch(/ America will sign a peace if you ask: open PEACE TALKS\.$/);
    const p = TC.page('peace')!;
    expect(p.headline).toBe('America will sign if you ask.');
    const row = p.sections[0].rows.find((r) => r.nat === 'USA')!;
    expect(row.buttons).toEqual([{ label: 'ASK FOR PEACE', act: 'parley:ask:USA', ok: true, tip: 'America will sign. Peace is made at once: each side keeps the ground it holds, and a truce of 24 months follows.', danger: true }]);
    expect(row.lines.slice(-3)).toEqual(['America will sign if you ask.', 'Each side keeps the ground it holds.', 'You would keep Manila, Honolulu, Pearl Harbor and 6 more.']);
    for (const w of pageWords(p)) plainWords(w);
    const a = TC.act('parley:ask:USA');
    expect(a).toMatchObject({ ok: true, note: 'Japan makes peace with America and keeps Manila, Honolulu, Pearl Harbor and 6 more.' });
    const after = now();
    expect(atWar(after, 'JAP', 'USA')).toBe(false);
    expect(after.byName['Manila']).toMatchObject({ owner: 'JAP', ctrl: 'JAP' });
    // China's talks and America's truce stand in the room together.
    expect(TC.page('peace')!.sections.map((s) => [s.heading, s.rows.map((r) => r.nat)])).toEqual([['AT WAR WITH YOU', ['CHN']], ['TRUCES', ['USA']]]);
  });

  it('outside his own month every button is shut and the page says why', () => {
    const g = loadGame(japan)!;
    setParley(g, true);
    chinaLosing(g);
    opening(g, 6);
    // (The eve of war, when no order is given: a save taken in another country's month is played on to his own by the load.)
    g.flags.eve = 1;
    TC.load(saveGame(g));
    const p = TC.page('peace')!;
    expect(p.note.startsWith('Peace is asked for in your own month.\n')).toBe(true);
    expect(p.sections[0].rows[0].buttons[0]).toMatchObject({ label: 'ACCEPT', ok: false });
    expect(TC.act('parley:accept:CHN')).toMatchObject({ ok: false, note: 'Peace is asked for in your own month.' });
    expect(atWar(now(), 'JAP', 'CHN')).toBe(true);
    expect(TC.view().todo.map((t) => t.k)).not.toContain('page:peace');
  });

  it('with nobody at the table there is nothing to show', () => {
    const g = seated(null);
    setParley(g, true);
    TC.load(saveGame(g));
    expect(TC.view().parley).toBe(true);
    expect(TC.diplomacy()).toBeNull();
    expect(TC.view().pages.map((p) => p.id)).not.toContain('peace');
    expect(TC.page('peace')).toEqual({ ok: false });
  });
});

describe('the words and the C++ rows', () => {
  it('every word is in the data file, and every line of it is used', () => {
    const rule = readFileSync(new URL('../src/campaign/parley.ts', import.meta.url), 'utf8') as string;
    const bridge = readFileSync(new URL('../unreal/TheaterCommand/Rules/campaign-bridge.ts', import.meta.url), 'utf8') as string;
    const says = (parleyData as unknown as { says: Record<string, string> }).says;
    for (const [k, text] of Object.entries(says)) {
      expect(new RegExp(`\\b(?:S|P|says)\\.${k}\\b`).test(rule) || new RegExp(`\\b(?:P|says)\\.${k}\\b`).test(bridge), `'${k}' is read`).toBe(true);
      expect(text, k).not.toMatch(/\bVP\b|victory point|\b(USA|JAP|CHN)\b/);
    }
    expect(PARLEY).toMatchObject({ power: 'JAP', stops: [3, 4, 5], sea: 0.5, land: 0.6, lead: 5, months: 6, truce: 24, roused: 49 });
    // (No number of the rule is written in the rules file itself: they are read from the data.)
    expect(rule).not.toMatch(/[^.\w](0\.5|0\.6|24)[^\w]/);
  });

  it('how far off a condition is comes in words, from the most down, and says the rule\'s own numbers', () => {
    // (Each list runs down to 0, so every share has its line, and none is left that a condition already met would need.)
    for (const [rows, line] of [[PARLEY.far.sea, PARLEY.sea], [PARLEY.far.land, PARLEY.land]] as [[number, string][], number][]) {
      expect(rows.map(([from]) => from)).toEqual(rows.map(([from]) => from).sort((a, b) => b - a));
      expect(rows[rows.length - 1][0]).toBe(0);
      expect(rows[rows.length - 2][0]).toBeGreaterThan(line);
      for (const [, words] of rows) expect(words).toMatch(/^[a-z][^{}0-9]*\.$/);
    }
    expect(PARLEY.sea).toBe(0.5);
    expect(PARLEY.says.seaNow).toContain('no more than half of yours');
    expect(PARLEY.land).toBe(0.6);
    expect(PARLEY.says.landNow).toContain('no more than three men for every five of yours');
  });

  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("parley"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("parleyrule"\), true, TEXT\("Peace by asking [^\n]*Brian's choice 22 Dec 2026[^\n]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("parleyrule"), TEXT("Peace by asking")');
    expect(pc).toContain('Now.bParley ? TEXT("ON") : TEXT("OFF"), Now.bParley);');
    expect(pc).toContain('Id == TEXT("parleyrule") ? Now.bParley');
    expect(pc).toContain('|| Id == TEXT("parleyrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("parley"), Out.bParley)');
    expect(cv).toContain('bool bParley = false;');
    // The row's words say the rule's numbers as the data has them today.
    const blurb = pc.slice(pc.indexOf('Add(TEXT("parleyrule")'), pc.indexOf('Now.bParley ? TEXT("ON")'));
    expect(PARLEY.months).toBe(6);
    expect(blurb).toContain('for six months running');
    expect(PARLEY.truce).toBe(24);
    expect(blurb).toContain('a truce of two years follows');
    expect(blurb).not.toMatch(/\bVP\b|victory point/);
    // The page is drawn by the general panel: the 3D reads no field of the rule but the switch.
    expect((cs.match(/[Pp]arley/g) ?? []).length).toBe(3);
    expect((cv.match(/[Pp]arley/g) ?? []).length).toBe(2);
  });
});
