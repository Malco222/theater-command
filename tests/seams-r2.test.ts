// No walls between armies (release 2; the computer opponent thread's find of 26 December 2026: North Africa and
// Egypt are the business of a country's own desert army and of nobody else, so an Italian army landed in Palestine
// stood for a year in Sinai beside an undefended Suez and Port Said, its desert army eleven marches away at Tripoli).
// src/campaign/seams.ts (behind g.flags.seams) and its readings in ai.ts (`seamNow`: ofTheatre, theatreOf, overseas).
// The gate: off, nothing is read and nothing is written. On, a side theatre's line is gone for the month on a piece
// of friendly ground where the country's free field corps beside the theatre's ground are a division or more and more
// than its corps on the theatre's ground there: that ground is then the main staff's, or its army apart's.
// The position is a whole war from 1939 with nobody playing, in December 1941 (tests/seams/
// italy-in-sinai-december-1941.save.gz): six Italian divisions in Sinai, Palestine and Transjordan, nobody in Suez
// or Port Said, one held British division each in Cairo and Alexandria.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { SEAMS, seamPieces, seamsHelp, seamsOn, seamsOpen, seamsWatch, setSeams, type SeamPiece } from '../src/campaign/seams';
import { setSideWar, sideWarWatch } from '../src/campaign/sidewar';
import { fieldCtrl } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./seams/italy-in-sinai-december-1941.save.gz', import.meta.url))).toString();
/** That war in December 1941 with nobody playing and every front its own commander; 'on' throws the switch. */
const war = (on: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  expect(setSideWar(g, true)).toBe(true);
  if (on) expect(setSeams(g, true)).toBe(true);
  return g;
};
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
/** The desert is the one theatre across the sea that keeps a staff in free play (theatres.json, 'open'), and it is the first. */
const desert = (r: Region): number => (r.theatre === 0 ? 0 : -1);
const names = (g: Game, ids: number[]): string[] => ids.map((id) => g.regions[id].name).sort();
const month = (g: Game): void => { const t = g.turn; while (g.turn === t) stepAI(g); };
const italians = (g: Game, name: string): number => at(g, name).units.filter((c) => c.nat === 'ITA' && !c.dead).length;

describe('No walls between armies: the switch', () => {
  it('is off in a new campaign, belongs to the open war, and leaves nothing in the save', () => {
    const g = startOpen(createGame(3, null));
    expect(seamsOn(g)).toBe(false);
    const plain = saveGame(g), quiet = seamsHelp(g);
    expect(setSeams(g, true)).toBe(true);
    expect(seamsOn(g)).toBe(true);
    const loud = seamsHelp(g);
    expect(loud).not.toBe(quiet);
    expect(loud).toMatch(/^No walls between armies/);
    expect(quiet + loud).not.toMatch(/—|flag|staff/);
    expect(setSeams(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setSeams(old, true)).toBe(false);
  });

  it('is in the ship list, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("seams"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("seamsrule"\), (true|false),/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("seamsrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('seamsrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("seams"), Out.bSeams)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bSeams = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().seams).toBe(false);
    const on = TC().act('seamsrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^No walls between armies/);
    expect(TC().view().seams).toBe(true);
    expect(TC().act('seamsrule:off').ok).toBe(true);
    expect(TC().view().seams).toBe(false);
    TC().r2Ship(['seamsrule']);
    expect(TC().view().seams).toBe(true);
  });
});

describe('No walls between armies: where a theatre\'s line is gone', () => {
  it('reads nothing with the switch off, and nothing for the country a player leads', () => {
    const off = war(false);
    expect(seamPieces(off, 'ITA', desert)).toEqual([]);
    expect(seamsOpen(off, 'ITA', desert).size).toBe(0);
    const led = war(true);
    led.human = 'ITA';
    expect(seamPieces(led, 'ITA', desert)).toEqual([]);
    expect(seamPieces(led, 'UK', desert)).toEqual([]);
  });

  it('opens Suez and Port Said to the Italians in Sinai, whose desert army is nowhere on that piece of ground', () => {
    const g = war(true);
    expect([fieldCtrl(g, at(g, 'Sinai')), fieldCtrl(g, at(g, 'Suez')), fieldCtrl(g, at(g, 'Port Said'))]).toEqual(['ITA', 'UK', 'UK']);
    expect([italians(g, 'Sinai'), at(g, 'Suez').units.length, at(g, 'Port Said').units.length]).toEqual([1, 0, 0]);
    const rows = seamPieces(g, 'ITA', desert);
    expect(rows.length).toBe(1);
    expect(rows[0].theatre).toBe(0);
    expect(rows[0].army).toBe(0);
    expect(rows[0].edge).toBeGreaterThan(2.5);
    expect(rows[0].ground).toEqual([]);
    expect(names(g, rows[0].foe)).toEqual(['Port Said', 'Suez']);
    expect(names(g, [...seamsOpen(g, 'ITA', desert)])).toEqual(['Port Said', 'Suez']);
    // Britain's own desert army holds Egypt and nobody of Britain's stands outside beside it: its line stays.
    expect(seamPieces(g, 'UK', desert)).toEqual([]);
    // Italy's own desert army at Tripoli is the only force on its piece: its line stays too.
    expect(italians(g, 'Tripoli')).toBeGreaterThan(0);
    expect(rows.some((p) => p.ground.includes(at(g, 'Tripoli').id) || p.foe.includes(at(g, 'Tripoli').id))).toBe(false);
  });

  it('keeps the line where the corps at the edge are held, a remnant, or no more than the theatre\'s own', () => {
    const held = war(true);
    for (const c of at(held, 'Sinai').units) if (c.nat === 'ITA') c.hold = true;
    expect(seamPieces(held, 'ITA', desert)).toEqual([]);
    const worn = war(true);
    for (const c of at(worn, 'Sinai').units) if (c.nat === 'ITA') c.str = 0.9 * SEAMS.least / c.divs;
    expect(seamPieces(worn, 'ITA', desert)).toEqual([]);
    const more = SEAMS.more;
    try {
      const g = war(true);
      const edge = seamPieces(g, 'ITA', desert)[0].edge;
      // The theatre's army on the far side of the Canal, as strong as the corps in Sinai: the line holds at 'more' to one and above.
      const c = at(g, 'Sinai').units.find((u) => u.nat === 'ITA')!;
      const twin = { ...c, id: g.nextCorps++, reg: at(g, 'Suez').id, hold: false };
      at(g, 'Suez').units.push(twin);
      g.corps.push(twin);
      at(g, 'Suez').ctrl = 'ITA';
      expect(fieldCtrl(g, at(g, 'Suez'))).toBe('ITA');
      expect(seamPieces(g, 'ITA', desert)).toEqual([]);
      SEAMS.more = 0.5;
      const rows = seamPieces(g, 'ITA', desert);
      expect(rows.length).toBe(1);
      expect([rows[0].army, rows[0].edge]).toEqual([edge, edge]);
      // Where the line is gone the theatre's own ground on the piece goes with it, and the enemy's that touches the piece.
      expect(names(g, rows[0].ground)).toEqual(['Suez']);
      expect(names(g, rows[0].foe)).toContain('Port Said');
      expect(names(g, rows[0].foe)).toContain('Cairo');
    } finally { SEAMS.more = more; }
  });
});

describe('No walls between armies: the month', () => {
  it('off, the army in Sinai has no ground in Egypt, stands on the defensive and the Canal stays empty', () => {
    const g = war(false);
    const told: SeamPiece[][] = [];
    const sides: { posture: string; ground: string[] }[] = [];
    seamsWatch.tell = (e) => { told.push(e.pieces); };
    sideWarWatch.tell = (e) => { if (e.nat === 'ITA' && e.turn === 28) sides.push({ posture: e.posture, ground: names(g, [...e.army.ground]) }); };
    try { month(g); } finally { seamsWatch.tell = null; sideWarWatch.tell = null; }
    expect(told).toEqual([]);
    expect(sides.length).toBe(1);
    expect(sides[0].posture).toBe('defend');
    expect(sides[0].ground).not.toContain('Suez');
    expect(sides[0].ground).not.toContain('Port Said');
    expect([italians(g, 'Suez'), italians(g, 'Port Said')]).toEqual([0, 0]);
    expect(g.flags.seams).toBeUndefined();
  });

  it('on, Suez and Port Said are ground of the army in Sinai, it attacks, and an Italian corps stands in Suez within the month', () => {
    const g = war(true);
    const told: { nat: string; pieces: SeamPiece[] }[] = [];
    const sides: { posture: string; ground: string[] }[] = [];
    seamsWatch.tell = (e) => { if (e.turn === 28) told.push({ nat: e.nat, pieces: e.pieces }); };
    sideWarWatch.tell = (e) => { if (e.nat === 'ITA' && e.turn === 28) sides.push({ posture: e.posture, ground: names(g, [...e.army.ground]) }); };
    try { month(g); } finally { seamsWatch.tell = null; sideWarWatch.tell = null; }
    expect(told.map((x) => x.nat)).toEqual(['ITA']);
    expect(names(g, told[0].pieces[0].foe)).toEqual(['Port Said', 'Suez']);
    expect(sides.length).toBe(1);
    expect(sides[0].posture).toBe('attack');
    expect(sides[0].ground).toContain('Suez');
    expect(sides[0].ground).toContain('Port Said');
    // (This war's own month, as this tree plays it: the four divisions from Sinai walk into the empty Suez.)
    expect(italians(g, 'Suez')).toBe(1);
    expect(fieldCtrl(g, at(g, 'Suez'))).toBe('ITA');
    // The corps that crossed is on the theatre's ground and the bigger force there: next month the theatre's line is back.
    expect(seamPieces(g, 'ITA', desert)).toEqual([]);
  });
});
