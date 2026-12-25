// The ground count laid open (parley.ts groundLedger; words only, late December 2026). From the Pacific playtest played
// by hand as America: PEACE TALKS said "You are 2 short", two islands were taken, "1 short", another group taken,
// "3 short", and nothing on the page said what had been counted. And as Japan: "it has not lost more ground to you than
// it has taken from you", said of an America that had lost Guam and Manila and taken nothing. Here: under the ground's
// row, where it is not met, three lines say what counts for the player place by place, what counts against him, and
// the sum against the lead it takes; a place of no worth is named as of no count; an ally's gain counts for him; the
// row and the refusal name the lead; and none of it changes a number or a saved game.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { atWar, capture, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { parleyAsk, parleyCard, parleyGround, parleyLead, parleyMonth, parleyRead, setParley } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** A grand campaign on the whole world at the free stop, seated as told, with Peace by asking on. */
function seated(nat: string): Game {
  const g = startOpen(createGame(17, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  return g;
}
/** Ground taken as a war takes it: nobody of the old holder left on it, and the province in the taker's hands. */
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
/** No word of the rule's own book-keeping in what a player is given to read. */
const plainWords = (text: string): void => { expect(text, text).not.toMatch(/\bVP\b|victory point|parley|roused|\bflag|\b(USA|JAP|CHN|MAN|SOV|AUS)\b|undefined|NaN|\{|\}/); };
/** The number a card says he is short by. */
const short = (now: string): number => Number(/^You are (\d+) short/.exec(now)![1]);

let america: string, japan: string;
beforeAll(() => { america = saveGame(seated('USA')); japan = saveGame(seated('JAP')); }, 300000);

/** America seated and at war with Japan (Britain and its dominions with it), nothing yet taken either way. */
function war(): Game {
  const g = loadGame(america)!;
  declareWar(g, 'JAP', 'USA');
  declareWar(g, 'JAP', 'UK');
  return g;
}

describe('the count under the ground\'s row', () => {
  it('says what counts for him place by place, what against him, and the sum against the lead: the same numbers the rule counts', () => {
    const g = war();
    take(g, ['Truk', 'Saipan'], 'USA');
    take(g, ['Guam', 'Manila', 'Wake'], 'JAP');
    const q = parleyGround(g, 'USA', 'JAP'), lead = parleyLead(g, 'JAP'), card = parleyCard(g, 'JAP')!;
    expect(q.met).toBe(false);
    expect(card.ledger).toHaveLength(3);
    expect(card.ledger[0]).toBe(`Counted for you, ${q.lost}, its own ground that you or your allies hold: Saipan (1), Truk (1).`);
    expect(card.ledger[1]).toMatch(new RegExp(`^Counted against you, ${q.taken}, your own ground that it or its allies hold: Manila \\(3\\), `));
    expect(card.ledger[2]).toBe(`${q.lost} for you less ${q.taken} against you leaves ${q.taken - q.lost} against you. It takes ${lead} for you.`);
    // The row above it names the lead, and what he is short by is the lead less what the sum leaves.
    expect(card.rows[2].text).toBe(`It has lost more ground to you than it has taken from you, by ${lead} or more`);
    expect(short(card.rows[2].now)).toBe(lead - (q.lost - q.taken - q.before));
    // The lines stand under the rows and before the months, in the card's own lines.
    const at = card.lines.findIndex((l) => l.startsWith('It has lost more ground'));
    expect(card.lines.slice(at + 1, at + 4)).toEqual(card.ledger);
    expect(card.lines[at + 4]).toMatch(/^0 of 6 months\./);
    for (const l of card.ledger) plainWords(l);
  });

  it('names a place of no worth as of no count, so one more atoll is not mistaken for a step', () => {
    const g = war();
    take(g, ['Truk'], 'USA');
    const before = parleyGround(g, 'USA', 'JAP');
    expect(parleyCard(g, 'JAP')!.ledger[0]).toBe('Counted for you, 1, its own ground that you or your allies hold: Truk (1).');
    take(g, ['Eniwetok', 'Ponape'], 'USA');
    expect(parleyGround(g, 'USA', 'JAP')).toEqual(before);
    expect(parleyCard(g, 'JAP')!.ledger[0]).toBe('Counted for you, 1, its own ground that you or your allies hold: Truk (1). Of no count: Eniwetok, Ponape.');
    // With nothing that counts in his hands the line says so, and still names what counts for nothing.
    const h = war();
    take(h, ['Eniwetok'], 'USA');
    expect(parleyCard(h, 'JAP')!.ledger.slice(0, 2)).toEqual([
      'Counted for you, 0: you and your allies hold none of its own ground that counts. Of no count: Eniwetok.',
      'Counted against you, 0: it and its allies hold none of your own ground that counts.',
    ]);
    expect(parleyCard(h, 'JAP')!.ledger[2]).toBe(`0 for you less 0 against you leaves nothing either way. It takes ${parleyLead(h, 'JAP')} for you.`);
  });

  it('counts an ally\'s gain for him once that ally stands on his side; more places than it names are summed', () => {
    const g = war();
    expect(atWar(g, 'AUS', 'JAP')).toBe(true);
    take(g, ['Palau'], 'AUS');
    // (Fighting the same enemy is not yet standing beside him: America counts Australia's gain once it has joined its side.)
    expect(parleyGround(g, 'USA', 'JAP').lost).toBe(0);
    g.nations.USA.align = 'allies';
    expect(parleyGround(g, 'USA', 'JAP').lost).toBe(1);
    expect(parleyCard(g, 'JAP')!.ledger[0]).toBe('Counted for you, 1, its own ground that you or your allies hold: Palau (1).');
    // More places than the line names are summed at its end, and so are the places of no count (Japan's war in China, as its campaign opens).
    const j = loadGame(japan)!;
    parleyMonth(j);
    expect(parleyCard(j, 'CHN')!.ledger[0]).toBe('Counted for you, 20, its own ground that you or your allies hold: Nanking (3), Shanghai (3), Canton (2), Hankow (2), Peiping (2) and 7 more worth 8. Of no count: Amoy, Anking, Anyang and 24 more.');
  });

  it('is not shown where the row is met', () => {
    const g = war();
    take(g, ['Truk', 'Saipan', 'Kwajalein', 'Palau', 'Iwo Jima', 'Okinawa', 'Taihoku'], 'USA');
    expect(parleyRead(g, 'USA', 'JAP').ground).toBe(true);
    const card = parleyCard(g, 'JAP')!;
    expect(card.ledger).toEqual([]);
    expect(card.rows[2]).toEqual({ text: 'It has lost more ground to you than it has taken from you, by 5 or more', met: true, now: '' });
    expect(card.lines.some((l) => l.startsWith('Counted '))).toBe(false);
  });

  it('a war older than the campaign: what stood on the first day is taken off in the sum', () => {
    const g = loadGame(japan)!;
    parleyMonth(g);
    const q = parleyGround(g, 'JAP', 'CHN');
    expect(q.before).toBeGreaterThan(0);
    expect(parleyCard(g, 'CHN')!.ledger[2]).toBe(`${q.lost} for you less ${q.taken} against you, less ${q.before} that stood for you on the first day of this campaign, leaves nothing either way. It takes 5 for you.`);
  });
});

describe('the refusal', () => {
  it('names the lead it takes and how far short he is, of an enemy that has lost ground and taken none', () => {
    const g = loadGame(japan)!;
    declareWar(g, 'JAP', 'USA');
    take(g, ['Guam', 'Manila'], 'JAP');
    const q = parleyGround(g, 'JAP', 'USA');
    expect(q.lost).toBeGreaterThan(0);
    expect(q.taken).toBe(0);
    expect(q.met).toBe(false);
    const a = parleyAsk(g, 'USA');
    expect(a.ok).toBe(false);
    expect(a.said).toContain(`it has not lost more ground to you than it has taken from you by the 5 it takes (you are ${5 - q.lost} short)`);
    plainWords(a.said);
  });
});

describe('words only', () => {
  it('reading the card and the page changes nothing in the saved game, and the 3D game\'s page shows the three lines muted', () => {
    const g = war();
    take(g, ['Truk'], 'USA');
    take(g, ['Guam'], 'JAP');
    const text = saveGame(g);
    parleyCard(g, 'JAP');
    expect(saveGame(g)).toBe(text);
    const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
    TC.load(text);
    const loaded = TC.save().text as string;
    const row = (TC.page('peace').sections as { rows: { nat: string; lines: string[]; tones: string[] }[] }[]).flatMap((s) => s.rows).find((r) => r.nat === 'JAP')!;
    const at = row.lines.findIndex((l) => l.startsWith('Counted for you'));
    expect(at).toBe(4);
    expect(row.lines.slice(at, at + 3)).toEqual(parleyCard(loadGame(text)!, 'JAP')!.ledger);
    expect(row.tones.slice(at, at + 3)).toEqual(['muted', 'muted', 'muted']);
    expect(row.lines).toHaveLength(row.tones.length);
    expect(TC.save().text).toBe(loaded);
  });
});
