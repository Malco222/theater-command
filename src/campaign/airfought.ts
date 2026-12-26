// A raid fought out as an air battle, handed back to the rules (src/battle/air).
//
// When the player fights a raid instead of letting the dice settle it, the battle reports what each air group lost,
// how many downed fighter pilots came back, and how many bombers dropped on the target. fly() then applies those
// numbers in place of its dice, and everything a raid does after that (output stopped, railways, factories, the sky
// won, the news) follows from them exactly as it does for a raid the dice settled.
//
// The field is the judge (the design director, b397): fly() books the very losses the field saw, so the after card
// never says other than the field (ruling 226, mark 6), and the bombers that bomb are those that reached the release.
// Whether the bombs cut the railway or wrecked a factory is decided on the field as the bombs fall, by the campaign's
// own law (BombLaw), with one throw for each drawn when the battle starts; fly() takes the same throws, so the line the
// field reports cut is the line the campaign cuts. Absent, fly() rolls its dice exactly as before.

import type { VictoryLevel } from '../core/ticket';
import type { KnownHulls } from './hulls';
import { fleetsNamed, keptAfloat, keptAfloatPast, shipCount, shipList } from './navy';
import { strafedLine } from './strafers';
import type { AirFleet, AirReport, BomberRow, BomberShot, Game, SeaSide, ShipClass, Ships } from './types';
import { placeName } from './game';

export interface FoughtAir {
  /** By campaign air group id: fighters and bombers lost, and downed fighter pilots who fly again. */
  lost: Record<number, { ftr: number; bmr: number; back: number }>;
  /** Bombers that dropped on the target. */
  dropped: number;
  /** Bombers that jettisoned their bombs and turned back. */
  jettisoned?: number;
  /** Bombers lost on the field before they reached the release, and after it (a bomber lost after bombing still bombed). */
  lostBefore?: number;
  lostAfter?: number;
  /** A side that broke off everything (BREAK OFF ALL): it gave the battle up, and the verdict goes against it. */
  gaveUp?: 'att' | 'def';
  /**
   * Handed to the staff partway (HAND IT TO THE STAFF): 'lost' and 'dropped' are what the battle had come to at the
   * press, and the rest is the rules' own dice (the design director, log b368): fly() rolls the raid exactly as it
   * does for a raid the dice settle, and books each pool's roll scaled by 'rest', the share of that pool's cost still
   * to come from where each side stood, on top of what was already lost. Pressed at once, rest is 1 and nothing is
   * lost yet, so it books exactly what the campaign would have rolled; it never books fewer than had happened.
   * 'away' are bombers still in the air that had turned back without bombing.
   */
  staff?: {
    rest: { foe: number; ftr: number; bmr: number }; away: number;
    /** The raider's chance as the staff weighed it at the press (AirSim.staffChance), and whether any group had met an enemy yet. */
    chance?: number; fired?: boolean;
  };
  /** By campaign air group id: the fighters and bombers it sent up into the battle, for the after card's roster. */
  flew?: Record<number, { ftr: number; bmr: number }>;
  /** The raid card's chance of success, for the after card's reckoning line. */
  chance?: number;
  /** What the raid card said, where it was the staff's guess at a defence out of its sight and another figure than 'chance' (fog on raids). */
  told?: number;
  /**
   * The field's throws for the railway and for a factory (b397): each is cut or wrecked when its chance, from the bombers
   * that dropped, comes above the throw. fly() uses them in place of its own, so it books what the field showed. Handed
   * to the staff before a bomb has fallen there are none, and fly() throws its own; once bombs have fallen the field's
   * throws stand for the rest of the raid too. (The staff threw afresh for all the bombs, so a player whose bombs had
   * missed got a second chance for the asking; the air battle tester, 26 December 2026.)
   */
  rolls?: { rail?: number; ruin?: number };
  /**
   * A strike on ships (ruling 238): by fleet id, the ships of each class the field sank as the bombers dropped, drawn by
   * the campaign's own law (shipHits). fly() books them in place of its own roll; handed to the staff, they stand and
   * the bombers still to drop may add to them: by the staff's dice, or, once bombs have fallen, by the field's own
   * throws ('throws', one for each class in each fleet; only on a battle handed over).
   */
  sunk?: Record<number, Partial<Record<ShipClass, number>>>;
  throws?: Record<number, Partial<Record<ShipClass, number>>>;
  /** By fleet id, the battleships and carriers the battle knew by name (ships.ts nameShips): those it sank and those it left afloat, for the names on the campaign's cards. */
  hulls?: Record<number, KnownHulls>;
  /** How many ships the battle showed hit, the sunk ones counted (ShipBook.struck): the card says no more and no less. */
  struck?: number;
  /**
   * Ruling 240 (C3; the design director, 13:38Z on step 9): where damage control is in play, by fleet id, the ships of
   * each class it kept afloat on the field: on the same throws, the plain law's sinkings less the eased law's (ShipBook
   * kept()). fly() tells them where the field's sinkings stand. Absent where no fleet's damage control is other than 1.
   */
  kept?: Record<number, Partial<Record<ShipClass, number>>>;
  /**
   * By campaign air group id, for a group whose bombers the battle knew by name (bombers.ts seatsOf): the bombers that
   * fell, each as the row the battle was handed, and what the battle saw each bomber's gunners shoot down. fly() makes
   * the group's roster up as the ticket did before it books the losses, and the stories strike off these very bombers
   * (stories.ts bombersFlew). Never a count: 'lost' is the count.
   */
  fell?: Record<number, BomberRow[]>;
  shot?: Record<number, BomberShot[]>;
  /**
   * By campaign air group id: the enemy fighters its bombers' gunners shot down, every loss the field booked to its
   * boxes (ruling 227), for the group's record (stories.ts bombersFlew). Never a count: the losses are in 'lost'.
   */
  guns?: Record<number, number>;
  /**
   * A raid on troops fought out (release 2; the design director, 24 November 2026 22:28Z): the fighters that went down
   * on the troops, each pass a group completed counting its part of the group (AirSim's strafing). fly() weighs them at
   * the campaign's own figure (airwar.json ground.fighters) in place of every fighter that came through, and the
   * fighters the ground fire brought down are already among 'lost'. Absent for any other raid.
   */
  strafed?: number;
  /**
   * With the strafers' rule on (strafers.ts): the groups that went down on the troops on the field and paid its ground
   * fire, by campaign group id, and the fighters that fire brought down (among 'lost'). Absent otherwise.
   */
  strafers?: number[];
  strafeFire?: number;
  /** With the strafers' rule on: by campaign group id, the fighters its passes counted on the troops (the report's words). */
  strafedBy?: Record<number, number>;
  /** With the strafers' rule on, only when not empty: by campaign group id, what ended its strafing short as the battle knows it (the report's words). */
  strafeEnd?: Record<number, 'short' | 'fuel' | 'caught'>;
  /**
   * (The air battle's switch 'day', battle/air/day.ts) The battle's day: the aim its cloud gave the bombs (fly() counts
   * each bomber that bombed x aim, as the field did), and the after card's lines on it. Absent with the switch off.
   */
  day?: { aim: number; told: string[] };
  /**
   * A night raid flown by the player (release 2, battle/air/night.ts): how its bombs counted, by the target flares they
   * fell on (fly() counts each bomber that bombed x aim, as the field did), and the after card's line on them.
   */
  night?: { aim: number; told: string[] };
  /**
   * (The air battle's switch 'aces', battle/air/aces.ts) The aces the battle saw, what each scored and whether he fell
   * (fly() keeps their records, aces.ts bookAces), and the after card's lines on them and the veteran crews.
   */
  aces?: { seen: { corps: number; slot: number; name: string; scored: number; fell: boolean; back: boolean }[]; told: string[] };
}

/**
 * How a raid on troops is weighed, from the bombers that drop and the fighters that strafe: fly()'s own law for the
 * raid (airwar.json "ground"; troopCut in air.ts), so the field can say as the bombs fall what the campaign will make of
 * them, and books no more wreckage than the campaign books men. The organisation cut is
 * min(max, (bomber x dropped + fighter x strafed) / (scale + perDiv x divs)) x cover.
 */
export interface TroopLaw {
  scale: number; perDiv: number; max: number;
  /** The cover the country gives (airwar.json ground.cover), and the enemy divisions in the province. */
  cover: number; divs: number;
  /** What one bomber that drops weighs (the day's aim, its research, the sky, its nation's weight row), and one fighter that strafes. */
  bomber: number; fighter: number;
  /** The share of the strafing fighters the ground fire brings down. */
  fire: number;
  /**
   * With the strafers' rule on (strafers.ts): the groups with the reach to strafe, by campaign group id; only they go
   * down on the troops, and each fighter of theirs that does pays 'fire'. Absent otherwise: every fighter may go down.
   */
  reach?: number[];
  /** What troops dug in keep of the cut; the cut's share lost in men and guns; what a point of the cut on one division is worth. */
  dug: number; str: number; value: number;
}
/** The organisation cut that many bombers dropping and that many fighters strafing earn. */
export const troopCutOf = (L: TroopLaw, dropped: number, strafed: number): number =>
  (L.divs > 0 ? Math.min(L.max, Math.max(0, L.bomber * dropped + L.fighter * strafed) / (L.scale + L.perDiv * L.divs)) * L.cover : 0);
/** What that cut is worth on the campaign's scale (aircraft), as fly() values it. */
export const troopWorth = (L: TroopLaw, dropped: number, strafed: number): number => troopCutOf(L, dropped, strafed) * L.divs * L.value;

/**
 * How a raid's bombs are weighed, from the bombers that drop: fly()'s own law for a raid on a province (b397), so the
 * field can say as the bombs fall what the campaign will make of them.
 */
export interface BombLaw {
  /** What each bomber that drops counts for on the target: by night fewer find it, and better bombers count for more. */
  hit: number;
  /** The share of the province's output stopped, min(most, hit x bombers / scale) x keep, worth 'worth' aircraft whole (0 where there is none). */
  out: { scale: number; most: number; keep: number; worth: number };
  /** The railway: cut with the chance min(most, hit x bombers / scale) x (1 - stop); null where it cannot be cut. */
  rail: { scale: number; most: number; stop: number } | null;
  /** A factory wrecked outright: the chance min(cap, stopped x chance) once the output stopped passes 'over'; null where none can be. */
  ruin: { over: number; chance: number; cap: number } | null;
}
/** The share of output the bombs of n bombers stop. */
export const bombStopped = (L: BombLaw, n: number): number => (n > 0 ? Math.min(L.out.most, (n * L.hit) / L.out.scale) * L.out.keep : 0);
/** The ships of a class that go down where the law expects 'due' and the throw is u: the whole ones, and one more where the odd share comes above the throw. */
export const downAt = (due: number, u: number): number => { const whole = Math.floor(due); return whole + (u < due - whole ? 1 : 0); };
/** What the bombs of n bombers are worth on the campaign's scale (aircraft), before a cut railway or a wrecked factory. */
export const bombWorth = (L: BombLaw, n: number): number => L.out.worth * bombStopped(L, n);
/** The chance that the bombs of n bombers cut the railway. */
export const railChanceOf = (L: BombLaw, n: number): number => (L.rail && n > 0 ? Math.min(L.rail.most, (n * L.hit) / L.rail.scale) * (1 - L.rail.stop) : 0);
/** The chance that the bombs of n bombers wreck a factory outright. */
export const ruinChanceOf = (L: BombLaw, n: number): number => {
  if (!L.ruin) return 0;
  const s = bombStopped(L, n);
  return s <= L.ruin.over ? 0 : Math.min(L.ruin.cap, s * L.ruin.chance);
};

/**
 * What fly() applies for a fought raid: each group's losses as the field saw them (the design director, b397: the card
 * takes the field's losses, so the tray, the card and the field never disagree), never past a group's own strength,
 * and the bombers that reached the release. `B` are the bombers that flew.
 */
export function settleFought(
  fought: FoughtAir,
  B: number,
): { ftr: (f: AirFleet) => number; bmr: (f: AirFleet) => number; back: (f: AirFleet, k: number) => number; through: () => number; strafed: () => number | null } {
  const row = (f: AirFleet): FoughtAir['lost'][number] => fought.lost[f.id] ?? { ftr: 0, bmr: 0, back: 0 };
  const whole = (n: number, most: number): number => Math.min(most, Math.max(0, Math.round(n)));
  return {
    ftr: (f) => whole(row(f).ftr, f.ftr),
    bmr: (f) => whole(row(f).bmr, f.bmr),
    back: (f, k) => Math.min(k, row(f).back),
    // The bombers that bomb: those that reached the release on the field, including any lost after it (b384(a)).
    through: () => Math.max(0, Math.min(B, fought.dropped)),
    // A raid on troops: the fighters that strafed on the field (null where the battle counted none: every fighter that came through, as the staff's raid).
    strafed: () => (fought.strafed === undefined ? null : Math.max(0, fought.strafed)),
  };
}

/** A nation's people as the after card names them, from the adjective the cards use: the French, the Germans, the Swiss. */
export function peopleOf(adj: string): string {
  const odd: Record<string, string> = { Luxembourg: 'Luxembourgers', Northern: 'Northern side', Southern: 'Southern side' };
  if (odd[adj]) return odd[adj];
  return /(ish|ch|ese|ss)$/.test(adj) ? adj : `${adj}s`;
}

type Bill = Record<'att' | 'def', { ftr: number; bmr: number }>;

/** How the staff took it over: before any shot, with the fight moved the player's way from where the card put it, or not. */
export type StaffHow = 'whole' | 'won' | 'rest';

/** The staff's line on the after card, in its three forms (the UI director's ruling 226 words, passed 19:48Z). */
function staffLine(w: { place: string; sky: boolean; how: StaffHow }): string {
  const what = w.sky ? 'fight for the sky over' : 'raid on';
  if (w.how === 'whole') return `The staff settled the whole ${what} ${placeName(w.place)}: no shot had been fired.`;
  return `The staff settled the rest of the ${what} ${placeName(w.place)} from where it stood${w.how === 'won' ? ': what you had won stays won' : ''}.`;
}

/** How far the fight must have moved his way before "what you had won stays won" is said (the design director, 20:51Z): 5 points. */
export const WON_BY = 0.05;

/** Which form: no group had met an enemy; or the staff's chance at the press, his side of it, 5 points or more above the raid card's. */
export function staffHow(me: 'att' | 'def', staff: { chance?: number; fired?: boolean }, card?: number): StaffHow {
  if (staff.fired === false) return 'whole';
  if (staff.chance === undefined || card === undefined) return 'rest';
  const mine = (p: number): number => (me === 'att' ? p : 1 - p);
  return mine(staff.chance) - mine(card) >= WON_BY - 1e-9 ? 'won' : 'rest';
}

/**
 * The air battle's after card, in the UI director's words (2026-11-17 18:45Z and 18:50Z): the staff's line when he
 * handed it over, whose bombers dropped, one bill (the one the campaign books, his own side first), and, handed over
 * partway, the part of it that came before the press. A kind at 0 is left out; a side that lost nothing lost "no
 * aircraft": under "One destroyer of the 2nd Fleet is sunk at anchor" the Italians "lost none" (26 December 2026).
 * 'bill' null leaves the bill out (the battle itself does not know it when the staff settle the rest).
 */
export function afterWords(w: {
  place: string; sky: boolean; me: 'att' | 'def'; adj: Record<'att' | 'def', string>;
  /** What the bombers dropped on, where it is not the place: a fleet at sea ("the Mobile Force"). The bombers line only. */
  target?: string;
  bombers: number; dropped: number; jettisoned: number; staff: boolean; bill: Bill | null; before: Bill | null;
  /** Bombers lost before the target. */
  lostBefore?: number;
  /** Handed to the staff: which of the staff line's three forms. */
  how?: StaffHow;
  /** A strike on ships, with damage control in play: the ships it kept afloat, told after the bombers line (keptLines). */
  kept?: string[];
}): string[] {
  const foe = w.me === 'att' ? 'def' : 'att', them = peopleOf(w.adj[foe]);
  const what = (b: Bill, s: 'att' | 'def'): string => {
    const f = b[s].ftr, k = b[s].bmr;
    return [f ? `${many(f)} ${f === 1 ? 'fighter' : 'fighters'}` : '', k ? `${many(k)} ${k === 1 ? 'bomber' : 'bombers'}` : ''].filter(Boolean).join(' and ');
  };
  const mine0 = w.before ? what(w.before, w.me) || 'none' : '';
  const theirs0 = w.before ? what(w.before, foe) : '';
  return [
    // "What you had won stays won" only when something was won before the press; pressed before anything happened,
    // the staff settled the whole of it (ruling 226, mark 5).
    ...(w.staff ? [staffLine({ place: w.place, sky: w.sky, how: w.how ?? 'rest' })] : []),
    ...(w.bombers > 0 ? [bombersLine(w)] : []),
    ...(w.kept ?? []),
    ...(w.bill ? [`The ${w.sky ? `fight for the sky over ${placeName(w.place)}` : 'raid'} cost you ${what(w.bill, w.me) || 'no aircraft'}, and the ${them} lost ${what(w.bill, foe) || (what(w.bill, w.me) ? 'no aircraft' : 'none')}.`] : []),
    // Two kinds of his own already carry an 'and', so a comma sets the enemy's part apart.
    // Nothing down on either side yet: the sea card's form (the UI director, air review 2).
    ...(w.before ? [mine0 === 'none' && !theirs0 ? 'Before you handed it to the staff, no aircraft had fallen on either side.'
      : `Before you handed it to the staff, you had lost ${mine0}${mine0.includes(' and ') ? ',' : ''} and the ${them} ${theirs0 || 'none'}.`] : []),
  ];
}

/** A number of aircraft as a line writes it: "2,338". */
const many = (n: number): string => n.toLocaleString('en-US');

/**
 * Whose bombers dropped, and what became of the rest, each bomber counted once (the UI director's newcomer review 5;
 * the design director, b384(a)): "36 of your 48 bombers dropped their bombs on Bremen; 8 jettisoned theirs, and 4 were
 * lost before the target." / "None of your 48 bombers dropped their bombs on Bremen: 41 jettisoned theirs, and 7 were
 * lost before the target." A bomber shot down after bombing bombed; a kind at 0 is left out. When he defends, the
 * raiders' bombers by their adjective (18:50Z).
 */
function bombersLine(w: { place: string; target?: string; me: 'att' | 'def'; adj: Record<'att' | 'def', string>; bombers: number; dropped: number; jettisoned: number; lostBefore?: number }): string {
  const B = w.bombers, dropped = Math.max(0, Math.min(B, w.dropped)), on = w.target ?? placeName(w.place);
  const lost = Math.max(0, Math.min(B - dropped, w.lostBefore ?? 0));
  const jett = Math.max(0, Math.min(B - dropped - lost, w.jettisoned));
  const whose = w.me === 'att' ? `your ${many(B)}` : `${many(B)} ${w.adj.att}`;
  const rest = [jett ? `${many(jett)} jettisoned ${jett === 1 ? 'its bombs' : 'theirs'}` : '', lost ? `${many(lost)} ${lost === 1 ? 'was' : 'were'} lost before the target` : ''].filter(Boolean).join(', and ');
  if (!dropped) return `None of ${w.me === 'att' ? whose : `the ${whose}`} bombers dropped their bombs on ${on}${rest ? `: ${rest}` : ''}.`;
  return `${many(dropped)} of ${whose} bombers dropped their bombs on ${on}${rest ? `; ${rest}` : ''}.`;
}

/**
 * How the raid went against the chance the raid card gave it: the land and sea cards' one line under AGAINST THE
 * STAFF'S RECKONING (the UI director, air review 1; the design director, 19:29Z). No dice on the player's page.
 */
export function reckoned(carried: boolean, chance: number): string {
  if (chance >= 0.995) return carried ? 'As the staff expected: they were sure of it.' : 'Worse than the staff expected: they were sure of it.';
  if (chance <= 0.005) return carried ? 'Better than the staff expected: they gave it no chance.' : 'As the staff expected: they gave it no chance.';
  const p = `they gave you about ${Math.round(chance * 100)}% to win it.`;
  if (carried) return chance < 0.5 ? `You did better than the staff expected: ${p}` : `As the staff expected: ${p}`;
  return chance >= 0.5 ? `You did worse than the staff expected: ${p}` : `As the staff feared: ${p}`;
}

/** A roster row: what a group lost of what it sent up, one form for every row (the design director, 19:29Z). */
export function rosterWords(lost: number, flew: number): string {
  // A lone aircraft is spelled (the UI director, 19:36Z): "lost none of the one that flew", "lost the one that flew".
  if (flew === 1) return lost ? 'lost the one that flew' : 'lost none of the one that flew';
  return `lost ${lost === 0 ? 'none' : lost} of the ${flew} that flew`;
}

/** The after card of a raid fought out as an air battle, written from what the campaign booked. */
export interface AfterCard {
  lines: string[];
  /** The verdict as the player reads it (the report's own is the raider's). */
  level: VictoryLevel;
  /**
   * The card's stamp where the verdict's own words would say something else than what happened (the air battle tester, 26
   * December 2026: 688 of 700 bombers bombed Vitebsk, 12 were lost, and the card said DECISIVE DEFEAT): the raid came
   * through, and there was little to hit. 'level' is still what was booked. Absent, the level is the stamp.
   */
  stamp?: string;
  /** The one line under AGAINST THE STAFF'S RECKONING, when the battle handed back the raid card's chance. */
  reckoning?: string;
  /**
   * The groups' cards at the card's foot: each group's end, as booked. 'flew' are the aircraft it sent up into the
   * battle (what the top bar counted), and 'words' its row: "lost 25 of the 175 that flew".
   */
  groups: { name: string; side: 'att' | 'def'; ftr: number; bmr: number; lostFtr: number; lostBmr: number; flew?: number; words: string }[];
}

/** Each side's aircraft lost on an after card, fighters and bombers apart. */
export type AfterLost = Record<'att' | 'def', { ftr: number; bmr: number }>;

/**
 * The totals of an after card's rows, each side's fighters and bombers lost: the one place they are summed, so the
 * totals the 3D game reads (AirFeed.cpp ReadAfter, after.lost) are always the rows' own sums (the lead, 09:12Z).
 */
export function afterLost(card: Pick<AfterCard, 'groups'>): AfterLost {
  const out: AfterLost = { att: { ftr: 0, bmr: 0 }, def: { ftr: 0, bmr: 0 } };
  for (const x of card.groups) { out[x.side].ftr += x.lostFtr; out[x.side].bmr += x.lostBmr; }
  return out;
}

/** A verdict as the other side reads it. */
export const FLIP: Record<VictoryLevel, VictoryLevel> = {
  'Heroic victory': 'Crushing defeat', 'Decisive victory': 'Decisive defeat', 'Close victory': 'Close defeat', 'Pyrrhic victory': 'Close defeat',
  'Close defeat': 'Close victory', 'Decisive defeat': 'Decisive victory', 'Crushing defeat': 'Heroic victory',
};


/**
 * Ruling 240 (C3; the design director, 13:38Z on step 9): the ships damage control kept afloat in a fought strike, from
 * the report's rows, for the after card. The card tells what happened, so the line is in the past (the UI director's
 * rider 3: the saved sentence takes the tense of the one before it). Where the strike sank nothing, rider 2's one
 * sentence, as the strike's report has it: "Ships of the Home Fleet were hit, but none was sunk: the repair parties kept
 * a badly hit cruiser afloat." Where it sank some, the fleet form, a line for each fleet that has any: "A cruiser of the
 * Home Fleet was badly hit, but the repair parties kept the ship afloat."
 *
 * To the fleets' owner (`owner`, the player reading his own fleets struck), the UI director's rider 6 (13:47Z): one of
 * his fleets struck, his own ("One of your destroyers was badly hit, ..."); two or more, each by name, so the lines do
 * not read alike ("A destroyer of your Battle Fleet was badly hit, ..."). None sunk: "Your ships were hit, but none
 * was sunk: ..."; with two or more of his fleets, "Ships of your Battle Fleet and your 2nd Fleet were hit, ...". Empty
 * where none was kept, always with the switch off.
 */
export function keptLines(rows: SeaSide[], owner: string | null): string[] {
  const kept = rows.filter((x) => x.kept && shipCount(x.kept));
  if (!kept.length) return [];
  const mine = rows.filter((x) => owner !== null && x.nat === owner).length;
  if (!rows.some((x) => shipCount(x.sunk))) {
    const all: Ships = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 };
    for (const x of kept) for (const c of Object.keys(all) as ShipClass[]) all[c] += x.kept![c];
    // (One fleet as the strike's report names it, "the Home Fleet"; several by name, three and then "and N more"; the
    // owner's own as "your Battle Fleet", and his one fleet struck alone as "Your ships".)
    const names = rows.map((x) => (x.nat === owner ? `your ${x.fleet}` : fleetsNamed([{ name: x.fleet }])));
    const who = !mine ? (rows.length === 1 ? `Ships of ${fleetsNamed([{ name: rows[0].fleet }])}` : `Ships of ${fleetsNamed(rows.map((x) => ({ name: x.fleet })))}`)
      : rows.length === 1 ? 'Your ships'
      : `Ships of ${names.length <= 3 ? andNames(names) : `${names.slice(0, 3).join(', ')} and ${names.length - 3} more`}`;
    return [`${who} were hit, but none was sunk: ${keptAfloatPast(all)}.`];
  }
  return kept.map((x) => keptAfloat({ name: x.fleet }, x.kept!, x.nat !== owner ? 'fleet' : mine > 1 ? 'your fleet' : 'yours', true));
}
/** What the bombers of a fight for the sky go for, in the middle of a line: "the airfields of Luxembourg". */
export const airfieldsOf = (place: string): string => `the airfields of ${placeName(place)}`;
const andNames = (xs: string[]): string => (xs.length === 1 ? xs[0] : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

/** The stamp of a raid that came through and gained little, and how well it must have come through: the share of its bombers that bombed, and of its aircraft it lost; from how many % more damage on the town is hurt. */
export const LITTLE = { stamp: 'Little gained', bombed: 0.75, lost: 0.05, hurt: 3 };

/**
 * A fight for the sky in which nobody was shot down on either side and nobody gave up: the sky is the raider's where his
 * fighters stand at two or more to each of the defenders'. The tie went to the defender, so 408 fighters whose three
 * enemies kept out of their way read as a close defeat, though the raid card gave them 96% (the air tester, 26 December
 * 2026). The dice and the staff always counted such a tie as won.
 */
export const sweptSky = (att: number, def: number): boolean => att > 0 && att >= 2 * def;

/**
 * The ships a strike sank with the great ones by name, as the battle and the card that marks them have it: "The
 * battleship North Carolina and 3 destroyers of the Pacific Fleet are sunk." for "One battleship and 3 destroyers of the
 * Pacific Fleet are sunk." More than three of them, or none known, and the sentence stays as it is.
 */
function byName(rep: AirReport, line: string): string {
  const named = rep.ships!.flatMap((x) => (x.hulls ?? []).filter((h) => h.name && !h.pair)), at = line.indexOf(' of ');
  if (!named.length || named.length > 3 || at < 0) return line;
  const rest = rep.ships!.reduce((n, x) => { for (const c of Object.keys(n) as ShipClass[]) n[c] += x.sunk[c]; return n; }, { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 } as Ships);
  for (const h of named) rest[h.cls]--;
  const parts = [...named.map((h) => `the ${h.type ?? (h.cls === 'cv' ? 'carrier' : 'battleship')} ${h.name}`), ...(shipCount(rest) ? shipList(rest).split(/, | and /) : [])];
  const list = parts.length === 1 ? parts[0] : `${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}`;
  return `${list[0].toUpperCase()}${list.slice(1)}${line.slice(at)}`;
}

/**
 * What the bombs of a raid on a province did, for the after card, in the campaign's own words (AirReport.result), and,
 * for the raider whose raid came through well and is booked as a loss all the same, why: the verdict weighs the aircraft
 * it cost against what the bombs were worth. The card counted only aircraft, so a good raid on a place with little in it
 * read as a defeat without a reason. Nothing where no bombs fell, and nothing for any other kind of raid but a strike on
 * ships and a fight for the sky with bombers in it: 44 bombers lost for 3 fighters over Luxembourg read DECISIVE VICTORY,
 * and the card said nothing of the 36 aircraft burned on the ground and the field shut.
 */
export function bombsDid(rep: AirReport, me: 'att' | 'def', w: { bombers: number; dropped: number; flew: number; lost: number }): { lines: string[]; stamp?: string } {
  // A strike on ships: which ships are sunk, or that none is, which the card told as a bare number. The ships damage
  // control kept afloat have lines of their own there (keptLines), one of which already says that none was sunk.
  if ((rep.mission === 'fleet' || rep.mission === 'harbour') && w.dropped > 0 && rep.ships?.length) {
    const sunk = rep.ships.some((x) => shipCount(x.sunk)), kept = rep.ships.some((x) => x.kept && shipCount(x.kept));
    const lines = sunk ? [byName(rep, /^.*? sunk(?: at anchor)?\./.exec(rep.result)?.[0] ?? rep.result)] : kept ? [] : [rep.result];
    if (sunk || !rep.won) return { lines };
    // (Won with nothing sunk: 175 bombers over the China Fleet hit no ship, and 12 fighters shot down for 7 aircraft read
    // "A narrow victory" over it without a reason.)
    if (lines.length) lines.push(`It counts as ${me === 'att' ? 'won' : 'lost'} for the aircraft shot down alone.`);
    return { lines, ...(me === 'att' ? { stamp: LITTLE.stamp } : {}) };
  }
  if ((rep.mission !== 'bomb' && rep.mission !== 'night' && rep.mission !== 'superiority') || w.dropped <= 0) return { lines: [] };
  // (The town's sentence without its tail, "its factories and its pay are down by as much until it is repaired", which the
  // month's report keeps: the card is read in seconds.)
  const lines = rep.result ? [rep.result.replace(/ in ruins: its factories and its pay are down by as much until it is repaired\./, ' in ruins.')
    // (And without the names of every squadron based there.)
    .replace(/^The airfields of .+? were bombed: readiness cut by (\d+%)/, 'The bombs hit the airfields: the squadrons there are $1 less ready to fly')] : [];
  const well = me === 'att' && !rep.won && w.bombers > 0 && w.dropped >= LITTLE.bombed * w.bombers && w.lost <= LITTLE.lost * w.flew;
  if (!well) return { lines };
  // (A town hit hard is no place with little to hit: there the staff only weighs the damage against the cost.)
  const cost = w.lost === 1 ? 'one aircraft' : `${w.lost} aircraft`, hurt = Number(/ took (\d+)% more damage\b/.exec(rep.result)?.[1] ?? 0) >= LITTLE.hurt;
  lines.push(w.lost <= 0 ? 'There was little there to hit, so it counts for little.'
    : hurt ? `The staff counts that damage as worth less than the ${cost} it cost you.`
    : `There was little there to hit: the staff counts the damage as worth less than the ${cost} it cost you.`);
  return { lines, stamp: LITTLE.stamp };
}

/**
 * The after card from the raid report the campaign wrote for a fought raid, so the card's bill is the campaign's
 * bill, whether the battle was fought to the end or handed to the staff partway (whose rest the campaign's own dice
 * settled). 'Before you handed it to the staff' is the battle's own part, from what it handed back.
 */
export function afterCard(g: Game, rep: AirReport, fought: FoughtAir): AfterCard {
  const me: 'att' | 'def' = g.human !== null && g.human === rep.defNat && g.human !== rep.attNat ? 'def' : 'att';
  const adj = (n: string): string => g.nations[n]?.adj ?? n;
  const sum = (rows: AirReport['att'], k: 'lostFtr' | 'lostBmr' | 'bmr'): number => rows.reduce((t, x) => t + x[k], 0);
  const had = (rows: AirReport['att'], k: 'ftr' | 'bmr'): number => rows.reduce((t, x) => t + (x.id !== undefined ? fought.lost[x.id]?.[k] ?? 0 : 0), 0);
  // Each bomber once: those that bombed (the report's count), those lost before the target (as booked, and fought to
  // the end no more than fell on the way in on the field), and the rest turned back.
  // (The bombers that flew, as the battle counted them: where its airfields are crowded a raid leaves some of a group's
  // bombers behind, and those were told as having jettisoned their bombs.)
  const flewB = fought.flew ? rep.att.reduce((t, x) => t + (x.id !== undefined ? fought.flew![x.id]?.bmr ?? 0 : x.bmr), 0) : 0;
  const B = flewB || sum(rep.att, 'bmr'), dropped = rep.dropped ?? fought.dropped, lostB = sum(rep.att, 'lostBmr');
  const lostBefore = fought.staff ? Math.max(0, lostB - (fought.lostAfter ?? 0)) : Math.min(lostB, fought.lostBefore ?? lostB);
  // (A fight for the sky flown by bombers alone is told as the raid on the airfields it was: AirPlace.fields.)
  const fields = rep.mission === 'superiority' && B > 0, alone = fields && rep.att.every((x) => x.ftr <= 0);
  const lines = afterWords({
    place: rep.place, sky: rep.mission === 'superiority' && !alone, ...(rep.mission === 'fleet' && rep.ships?.length ? { target: fleetsNamed(rep.ships.map((x) => ({ name: x.fleet }))) } : {}), ...(fields ? { target: airfieldsOf(rep.place) } : {}), me, adj: { att: adj(rep.attNat), def: adj(rep.defNat) },
    bombers: B, dropped, jettisoned: Math.max(0, B - dropped - lostBefore), lostBefore, staff: !!fought.staff,
    ...(fought.staff ? { how: staffHow(me, fought.staff, fought.chance) } : {}),
    ...(rep.ships ? { kept: keptLines(rep.ships, me === 'def' ? g.human : null) } : {}),
    bill: { att: { ftr: sum(rep.att, 'lostFtr'), bmr: sum(rep.att, 'lostBmr') }, def: { ftr: sum(rep.def, 'lostFtr'), bmr: sum(rep.def, 'lostBmr') } },
    before: fought.staff ? { att: { ftr: had(rep.att, 'ftr'), bmr: had(rep.att, 'bmr') }, def: { ftr: had(rep.def, 'ftr'), bmr: had(rep.def, 'bmr') } } : null,
  });
  // (Two allies' groups of one name, "1st Fighter Group" of Britain's and of Norway's: each is told with its country.)
  const nameOf = (x: AirReport['att'][number], rows: AirReport['att']): string => (rows.some((y) => y.fleet === x.fleet && y.nat !== x.nat) ? `${adj(x.nat)} ${x.fleet}` : x.fleet);
  const card = (side: 'att' | 'def') => (x: AirReport['att'][number]) => {
    const up = x.id !== undefined ? fought.flew?.[x.id] : undefined;
    const flew = up ? up.ftr + up.bmr : undefined;
    return { name: nameOf(x, side === 'att' ? rep.att : rep.def), side, ftr: x.ftr, bmr: x.bmr, lostFtr: x.lostFtr, lostBmr: x.lostBmr, flew,
      // (A group whose field was hit and that never took off lost its aircraft on the ground.)
      words: fought.flew && x.id !== undefined && !up && x.lostFtr + x.lostBmr > 0 ? `lost ${x.lostFtr + x.lostBmr} of its ${x.ftr + x.bmr} on the ground` : rosterWords(x.lostFtr + x.lostBmr, flew ?? x.ftr + x.bmr) };
  };
  // The raid card's chance was the raider's: a defender reads the other side of it.
  const won = me === 'att' ? rep.won : !rep.won;
  // (And what that card said: under fog on raids it is the staff's guess at the defence, not the chance as it was.)
  const said = fought.told ?? fought.chance;
  const reckoning = said !== undefined ? reckoned(won, me === 'att' ? said : 1 - said) : undefined;
  // (Release 2, a raid on troops with the strafers' rule on; the UI director's words of 15:04Z: the report says who went
  // down, after what the bombers did and before the bill, to the side that flew it only. '' for anyone else, and for a
  // report without the field; a raid on troops strikes no ships, so no kept lines stand between.)
  const strafe = strafedLine(rep, g.human);
  // What the bombs did, after whose bombers dropped (and the ships' lines, which no raid on a province has).
  const lostA = sum(rep.att, 'lostFtr') + lostB;
  const flewA = rep.att.reduce((t, x) => { const up = x.id !== undefined ? fought.flew?.[x.id] : undefined; return t + (up ? up.ftr + up.bmr : x.ftr + x.bmr); }, 0);
  const did = bombsDid(rep, me, { bombers: B, dropped, flew: flewA, lost: lostA });
  if (did.lines.length) lines.splice((fought.staff ? 1 : 0) + (B > 0 ? 1 : 0), 0, ...did.lines);
  if (strafe) lines.splice((fought.staff ? 1 : 0) + (B > 0 ? 1 : 0), 0, strafe);
  // (The air battle's switch 'day': what the day did, after the rest.)
  if (fought.day?.told.length) lines.push(...fought.day.told);
  // (A night raid flown by the player: the flares its bombs fell on.)
  if (fought.night?.told.length) lines.push(...fought.night.told);
  // (The air battle's switch 'aces': its aces and veteran crews, last.)
  if (fought.aces?.told.length) lines.push(...fought.aces.told);
  return {
    lines, level: me === 'att' ? rep.level : FLIP[rep.level], ...(did.stamp ? { stamp: did.stamp } : {}), ...(reckoning ? { reckoning } : {}),
    groups: [...rep.att.map(card('att')), ...rep.def.map(card('def'))],
  };
}
