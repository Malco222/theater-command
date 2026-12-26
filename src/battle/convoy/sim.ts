// A wolf pack's night against a convoy, fought out on the field (release 2; ruling 241 D2, the design director's rider
// of 24 November 12:34Z under Units decide; Brian's asks of 20 November 23:29Z and 23 November 06:36Z: wolf packs,
// destroyers chasing them with depth charges, boats forced up that fight with the deck gun, dive again or are given up).
//
// The convoy steams north in columns through one night, sunset to sunrise. Its escorts keep a screen around it. The
// boats come up through the night, homed from ashore or alone as their navy's habits are, close on the surface in the
// dark, fire a salvo into the columns and turn away to reload and come again. An escort that finds a boat (sea-search
// radar or its lookouts on the surface, sonar below) runs her down, drives her under and attacks with patterns of
// depth charges or ahead-throwing weapons until she is killed, slips away or the escort must go back to the screen.
// A boat hurt enough is forced up: her crew fight with the deck gun, dive again when they can, or abandon and scuttle
// her. Every boat, escort and merchant lost is counted for the campaign by its fleet.
//
// Abstract by design (ruling 217(1)): contacts, hits and kills are rolls on the battle's own stream at convoy.json's
// rates, and a kill's chance is the card's own (convoycause.json through navy.ts incidentRate), by the hunter's kit.
// Nothing is aimed; the courses, depths and looks act it out. The field's clock is worked once a battle second; the
// screens step it by the core's DT. Same ticket, same orders, same night.

import { Rng } from '../../core/rng';
import { bearing, clamp, dist, turn, DT, TAU } from '../core';
import type { VictoryLevel } from '../../core/ticket';
import type { BattleSim, Command, FieldEvent, FieldResult, Side, Zone } from '../core/types';
import { attackKills, CONVOY, gunMmOf } from './numbers';
import type {
  BoatDoing, ConvoyClass, ConvoyCommand, ConvoyCounts, ConvoyFleet, ConvoyKit, ConvoyOverExtra, ConvoyPlan, ConvoyPlanView, ConvoySpot, ConvoyTempo, ConvoyTally, ConvoyTicket, ConvoyUnit, ConvoyView, Dive, Echo, EscortDoing,
} from './types';

const B = CONVOY.boat, E = CONVOY.escort, D = CONVOY.detect, T = CONVOY.torpedo, H = CONVOY.hunt, S = CONVOY.surface, P = CONVOY.scope;
/** A number from 0 to under 1 fixed by a whole number: looks only, never the battle's dice (as the fleet action's mix). */
export const mix = (n: number): number => { let h = n >>> 0; h ^= h >>> 16; h = Math.imul(h, 0x85ebca6b); h ^= h >>> 13; h = Math.imul(h, 0xc2b2ae35); h ^= h >>> 16; return (h >>> 0) / 4294967296; };
const chanceIn = (mean: number, dt: number): number => 1 - Math.exp(-dt / Math.max(1e-6, mean));
/** Battle seconds within which an escort finding again the boat it lost holds the same contact (no new report, no new line). */
const AGAIN = 120;
/**
 * Battle seconds with no escort holding a boat after which a contact on her is news to the escorts' side, and after
 * which her loss is told: the rules owner's quiet spell (round 3), the same one that lets a new contact slow the
 * page's clock (the design director's R2 (a), 26 Nov 03:54Z: on a radar night a boat ducks and comes up every few
 * minutes, and each of those is the same fight). Words only: no choice in the fight reads it.
 */
export const QUIET = 300;
/** Battle seconds a side keeps a piece it has lost touch with at her last known spot (the faded mark; a hunt may still be sent there). */
const LAST_SEEN = 180;
/** The page's own notes, never the scene's: an order answered, a boat of the pack found, the first salvo, a contact sure lost, a duck's dive said late. Left out of the whole picture. */
const PAGE_ONLY = new Set(['sea:order', 'sea:found', 'sea:attack', 'sea:lost', 'sea:depth', 'sea:plan']);
/** What Dive and Go deep do to a boat's attack, in each reply (the design director's R6 (a), 26 Nov 03:54Z). */
const OUT = 'out of the attack until your next order';
/** A captain's reason for keeping his boat down, as it reads after 'with': 'an escort is closing' -> 'an escort closing on her'. */
const WITH: Record<string, string> = { 'an escort is closing': 'an escort closing on her', 'an escort holds her': 'an escort holding her', 'an escort is in her sight': 'an escort in her sight' };
/**
 * A boat her commander ordered to evade goes back in once she has been unheard PRESS: under water where she is within
 * PRESS_AT of her firing station and can get within firing reach of a ship dived within DIVED_IN (acrossTrack). A boat
 * ordered to attack submerged comes up to run on the surface once she is farther than SURFACE_RUN from her station, or
 * once she cannot get in dived within DIVED_IN and no escort is near, or she has been down that long. (M.) Her captain's
 * own dives are the rules owner's (round 3, the radar nights' dive loop): found while no escort runs in on her, she
 * dives only to periscope depth, keeps closing and comes up again once free (boatHelm); hunted, she goes deep and waits
 * out the long quiet (E.lostFor).
 */
const PRESS = 600, PRESS_AT = 4750, SURFACE_RUN = 7000;
/** Metres a second a boat's keel rises (boatHelm), so the seconds a boat forced up takes to reach the surface. */
const RISE = 2;
/** Metres ahead of the ship she makes for that a boat ordered to attack submerged takes her place on the surface, to dive there (M). */
const UNDER_AHEAD = 1500;
/** Battle seconds a dived boat may take to get within firing reach of a ship, at her best heading, before she runs round on the surface instead (M). */
const DIVED_IN = 3600;
/** A battle second as the night's clock reads it, from dusk: '0:15', '2:56'. */
/**
 * A smart night's figures (ConvoyPlace.smart; judgment, M: nothing here is read on an old night). THINK: the seconds
 * between a staff's looks at its plan. The share of a screen that may be away hunting at once, by its plan (balanced is
 * convoy.json's keepAway), and the share that may go when a boat is found within NEAR of the convoy's edge, about to
 * fire. A screen kept close hunts only what it finds within CLOSE_OUT of its ring, for CLOSE_FOR, and comes back from
 * LEASH off its station; one hunting to the kill stays twice as long on a contact. STAY: how long an escort ordered
 * back keeps her station before she hunts by herself again. GATHER_FOR: the longest a pack waits to gather before the
 * boats in place go in; GATHER_MOST: the most it waits for. PICK: the seconds between a captain's looks at where to go in.
 */
const THINK = 60, AWAY = { close: 0.34, balanced: E.keepAway, hard: 0.67 } as const, AWAY_NEAR = 0.75, NEAR = B.fireAt * 2;
const CLOSE_OUT = 1500, CLOSE_FOR = 1200, LEASH = { close: 6000, balanced: 12000, hard: 20000 } as const, STAY = 900;
const GATHER_FOR = 2700, GATHER_MOST = 5, PICK = 300;
/** A dived boat hears an escort's screws within HEARS (a smart night's steering only: no contact, no roll), and edges up to EDGE off her course away from them. */
const HEARS = 3200, EDGE = 1400;
/** A boat within PATH ahead of the convoy's front and in the way of its columns is hunted first; one left ASTERN of its rear and under is let go. */
const PATH = 6000, ASTERN = 1500;
const SCOPE_VIS = 2200, SCOPE_LEAST = 0.4;
/** What the screen remembers of where it met the pack fades by this each THINK (half gone in about an hour and a half). */
const FADE = 0.992;
export const PACK_WORDS = {
  will: 'The pack attacks at will: each boat goes in as soon as she is ready.',
  together: 'The pack gathers out of the escorts\' reach and goes in together.',
  hold: 'The pack holds off, out of the escorts\' reach, until your word.',
} as const;
export const DEPTH_WORDS = {
  captain: 'Each captain picks his own depth: on the surface, and submerged once the pack learns that the escorts have radar.',
  surface: 'Captains attack on the surface.',
  under: 'Captains attack submerged, from ahead of the convoy.',
} as const;
export const SCREEN_WORDS = {
  close: 'The escorts stay close: one in three may leave the screen, and only for a short hunt near the convoy.',
  balanced: 'The escorts hunt what they find: half of them may leave the screen at once.',
  hard: 'The escorts hunt to the kill: two in three may leave the screen, two to a boat, and they stay on her twice as long.',
} as const;

/**
 * What the 3D game's clock slows to real time for, and for how many battle seconds after it (tempo(); looks only, the
 * night itself never reads it): a salvo fired, a hit, a ship going down, a pattern dropped, guns opening, a boat forced up.
 */
const SCENE_FOR: Record<string, number> = {
  'sea:torpedo': 8, 'sea:torpedoHit': 20, 'sea:sunk': 10, 'sea:depthCharge': 18, 'sea:depthChargeHit': 12, 'sea:gun': 10, 'sea:surrender': 20, 'sea:starshell': 6, 'sea:scopeSeen': 8,
};
/** A boat forced to the surface: longer, it is the hunt's end. */
const SCENE_FORCED = 30;
/** A long hunt drops pattern after pattern: the clock slows for a hunt's first SCENE_PATTERNS and for every one that hits. */
const SCENE_PATTERNS = 1;

const clockOf = (sec: number): string => `${Math.floor(sec / 3600)}:${String(Math.floor((sec % 3600) / 60)).padStart(2, '0')}`;
/** A count as the screens write it in a sentence: one to ten in words, figures from 11 up (the UI director's marks of 25 November). */
export function countWords(k: number): string { return k >= 1 && k <= 10 && Number.isInteger(k) ? ['one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten'][k - 1] : String(k); }
/**
 * The share of the usual tonnage a night books, and the two bounds beside it, as the card prints them, in per cent (the
 * UI director, round 5, 5): whole figures, but never a bound the share did not reach. A share short of the high (or above
 * the low) that rounds onto it is printed to a tenth rounded away from it, '119.6' beside '120', never '120'; a bound that
 * is not a whole figure and rounds onto the share's whole figure is printed to a tenth as well.
 */
export function sharesOf(swing: number, high: number, low: number): { share: string; high: string; low: string } {
  const raw = swing * 100, hi = high * 100, lo = low * 100;
  const bound = (b: number): string => Math.abs(b - Math.round(b)) < 1e-9 ? String(Math.round(b)) : Math.round(b) === Math.round(raw) ? (Math.round(b * 10) / 10).toFixed(1) : String(Math.round(b));
  const up = bound(hi), down = bound(lo);
  // (a share at a bound prints as the bound does)
  const share = Math.abs(raw - hi) < 1e-9 ? up : Math.abs(raw - lo) < 1e-9 ? down
    : raw < hi && Math.round(raw) >= hi ? (Math.floor(raw * 10 + 1e-9) / 10).toFixed(1)
    : raw > lo && Math.round(raw) <= lo ? (Math.ceil(raw * 10 - 1e-9) / 10).toFixed(1) : String(Math.round(raw));
  return { share, high: up, low: down };
}
/** A sentence's first word with its capital: 'Three of the 15 boats ...'. */
export const capital = (s: string): string => s ? s[0].toUpperCase() + s.slice(1) : s;
/** A battle second as words from dusk, the way the after card says it: 'dusk', 'three minutes after dusk', '2:56 after dusk'. */
export function afterDusk(sec: number): string {
  const m = Math.floor(sec / 60);
  return m < 1 ? 'dusk' : m < 60 ? `${countWords(m)} ${m === 1 ? 'minute' : 'minutes'} after dusk` : `${clockOf(sec)} after dusk`;
}
/** Metres as the screens write them (3,200 m). */
const metres = (m: number): string => `${String(Math.round(m)).replace(/\B(?=(\d{3})+(?!\d))/g, ',')} m`;
/** One piece's name, or several of one kind in one phrase: 'Escort 5', 'Escorts 2 and 5', 'Boats 1, 3 and 4'. */
export function namesOf(names: string[]): string {
  if (names.length <= 1) return names[0] ?? '';
  const head = names[0].replace(/ \d+$/, '');
  const same = names.every((n) => n.replace(/ \d+$/, '') === head && n !== head);
  const parts = same ? names.map((n) => n.slice(head.length + 1)) : names;
  return `${same ? `${head}s ` : ''}${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}`;
}

/**
 * How the night's boats lost went, and those forced up, in plain words (the after card's fate lines), counts of one to
 * ten in words: 'None of the six boats was lost.', 'Three of the 15 boats were lost: two sunk by depth charges and one
 * after she was forced to the surface.', 'One of the six boats was lost, sunk by depth charges.' A boat forced up is told
 * once, on the line of those forced up, with what became of her: 'One boat was forced to the surface and scuttled by
 * her crew.' Every way but depth charges below is a boat's forced up first (rammed, shelled, scuttled, taken): the rest
 * of those forced up dived again and got away, or were still up at dawn; on a night handed to the staff, still up when
 * the staff took over, the staff's dice deciding no fate of theirs (the design director's C5 (a)). One already on the
 * surface when gunfire left her unable to dive was kept there, not forced up ('kept'), and the two are counted apart on
 * both lines: '... two after they were forced to the surface and one after she was kept on the surface by gunfire.',
 * 'One boat was forced to the surface and one kept there by gunfire; both were rammed.'
 */
export function fateWords(tally: ConvoyTally, lost: number, of: number, handed = false): string[] {
  const w = countWords;
  const n = (k: number, one: string, many: string): string => `${w(k)} ${k === 1 ? one : many}`;
  const and = (xs: string[]): string => xs.length > 1 ? `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}` : xs[0] ?? '';
  const surfaced = tally.rammed + tally.shelled + tally.scuttled + tally.captured;
  const below = Math.max(0, lost - surfaced), after = Math.min(lost, surfaced);
  // (those lost after they were up: forced there, or kept there by gunfire)
  const keptLost = Math.min(after, tally.keptLost ?? 0), forcedLost = after - keptLost;
  const she = (k: number): string => k === 1 ? 'she was' : 'they were';
  // (one way only: said without its count, 'was lost, sunk by depth charges')
  const ways: [number, string][] = [[below, 'sunk by depth charges'], [forcedLost, `after ${she(forcedLost)} forced to the surface`], [keptLost, `after ${she(keptLost)} kept on the surface by gunfire`]];
  const how = below && after ? `: ${and(ways.filter(([k]) => k > 0).map(([k, how]) => `${w(k)} ${how}`))}`
    : below ? `, ${below === 1 ? '' : lost === of ? 'each ' : 'all '}sunk by depth charges` : '';
  const lines = [of === 1 ? (lost ? `The boat was lost${how}.` : 'The boat was not lost.')
    : lost === 0 ? `None of the ${w(of)} boats was lost.` : `${lost === of ? `All ${w(of)} boats were` : `${capital(w(lost))} of the ${w(of)} boats ${lost === 1 ? 'was' : 'were'}`} lost${how}.`];
  const up = Math.max(tally.forcedUp, surfaced + tally.escaped);
  if (!up) return lines;
  // What became of those forced up, each way said after 'forced to the surface and' where all went one way, else counted.
  const was = (k: number): string => k === 1 ? 'was' : 'were';
  const still = handed ? 'when the staff took over' : 'at dawn';
  const fates: [number, (k: number) => string, (k: number) => string][] = [
    [tally.scuttled, (k) => `scuttled by ${k === 1 ? 'her crew' : 'their crews'}`, (k) => `${was(k)} scuttled by ${k === 1 ? 'her crew' : 'their crews'}`],
    [tally.captured, (k) => `taken by ${k === 1 ? 'an escort' : 'escorts'}`, (k) => `${was(k)} taken by ${k === 1 ? 'an escort' : 'escorts'}`],
    [tally.rammed, () => 'rammed', (k) => `${was(k)} rammed`],
    [tally.shelled, () => 'sunk by gunfire', (k) => `${was(k)} sunk by gunfire`],
    [tally.escaped, () => 'dived again to get away', () => 'dived again and got away'],
    [up - surfaced - tally.escaped, (k) => `${was(k)} still there ${still}`, (k) => `${was(k)} still on the surface ${still}`],
  ];
  const had = fates.filter(([k]) => k > 0);
  const kept = Math.min(up, tally.kept), forced = up - kept;
  // (the two kinds counted apart: 'One boat was forced to the surface and one kept there by gunfire; both were rammed.')
  const head = capital(kept === 0 ? `${n(up, 'boat was', 'boats were')} forced to the surface` : forced === 0 ? `${n(up, 'boat was', 'boats were')} kept on the surface by gunfire`
    : `${n(forced, 'boat was', 'boats were')} forced to the surface and ${w(kept)} kept there by gunfire`);
  const list = `${and(had.map(([k, , many]) => `${w(k)} ${many(k)}`))}.`;
  lines.push(had.length > 1 ? `${head}: ${list}` : kept && forced ? `${head}; ${up === 2 ? 'both' : `all ${w(up)}`} ${had[0][2](up)}.` : `${head} and ${had[0][1](up)}.`);
  return lines;
}

/**
 * How far the night went the winner's way, as the pack reads it (words only, as the winner is: the campaign books the
 * night by its ranks). The pack's score is the ships it sank, the escorts' three for each boat sunk and two for each
 * escort; the pack wins where its score is the higher and it sank more than a twentieth of the convoy (the rules owner,
 * round 3: a night that sinks fewer is the convoy getting through, the escorts' night). Its win is overwhelming where
 * it sank three tenths of the convoy and three times the escorts' score, clear at three twentieths and twice, costly
 * where it lost half its boats or more, else close. The escorts' win is overwhelming where the convoy came through
 * untouched, or nearly (a twentieth), and two boats or more were sunk; clear where the convoy came through untouched,
 * or the escorts' score is twice the pack's; else close.
 */
export function levelOfNight(sunk: number, ships: number, lostB: number, pack: number, lostE: number): VictoryLevel {
  const p = sunk, q = 3 * lostB + 2 * lostE;
  if (p > q && sunk > 0.05 * ships) return sunk >= 0.3 * ships && p >= 3 * q ? 'Heroic victory' : sunk >= 0.15 * ships && p >= 2 * q ? 'Decisive victory' : lostB * 2 >= pack ? 'Pyrrhic victory' : 'Close victory';
  if (sunk <= 0.05 * ships && lostB >= 2) return 'Crushing defeat';
  return sunk === 0 || q >= 2 * p ? 'Decisive defeat' : 'Close defeat';
}

interface Boat {
  u: ConvoyUnit; fleet: number; nat: string;
  doing: BoatDoing; arrive: number; from: number; homed: boolean;
  dive: Dive; keel: number; keelTo: number; under: number;
  tubes: number; load: number; reloadAt: number;
  harm: number; doomed: boolean; repairAt: number; scuttleAt: number; struck: number; nextGun: number; gunOn: number;
  side: number; ahead: number; until: number; lastHeard: number;
  sees: Set<number>; order: 'attack' | 'under' | 'dive' | 'deep' | 'surface' | 'evade' | 'gun' | 'leave' | null; target: number;
  /** The depth her commander last chose to attack at (Attack, Attack submerged, Dive, Surface), or none yet. */
  depth: 'surface' | 'under' | null;
  /** Her crew have left her (abandoned or given up): she fights no more and is no gun's target. */
  abandoned: boolean;
  /** Her change of depth still to be said: a boat coming up is said to be there only once her keel is (setDive); 'cut', a rise to the surface cut short at periscope depth. */
  saying: { dive: Dive; why: string; reason?: string; override: boolean; rising: boolean; quiet: boolean; cut: boolean; note?: 'look' | 'mended' | 'stay' } | null;
  /** Whether she is down on a duck (her captain's own, to periscope depth, for an escort that found her or is closing), whether its line went unsaid, and its reason. */
  ducking: boolean; duckQuiet: boolean; duckWhy: string;
  /** The battle second she last came back up to the surface from a duck, and the second her keel last left the surface. */
  duckUp: number; downAt: number;
  /** Kept on the surface by gunfire (a shell left her unable to dive while she was up): a loss of hers after it is told so. */
  kept: boolean;
  /** Kept down by an escort in her sight where she cannot get in dived: drawing off out of its sight (boatHelm). */
  off: boolean;
  /** Why a rise of hers to attack on the surface stopped at periscope depth, while she keeps there ('an escort holds her'), else ''. */
  stopped: string;
  /** The battle second her keel came to periscope depth and has stayed there since, or -1: her look round (C1) runs from it. */
  scopeAt: number;
  /** A rise of hers to the surface held at periscope depth for her look round, where no gate of its own sends her on up (a Surface order, her own under an order to evade). */
  rise: { why: string; reason?: string; held?: boolean } | null;
  /** Whether, this second, her look round is all that keeps her from going on up (the page's words). */
  looking: boolean;
  /**
   * Whether her keel has got into periscope depth's band on this dive, since it last left the surface (C1b (a)): a rise
   * to the surface from such a dive waits for her look round, though she is above the band again by then.
   */
  band: boolean;
  /** A smart night: gathered and waiting to go in with the pack; sent in (the pack's word, or her own under 'will'); the second she next looks at where to go in. */
  wait: boolean; sent: boolean; pickAt: number;
  /** A smart night: the second until which she keeps her periscope down (it was seen), and the second her keel last came out on the surface (-1 while it is under): her gun's crew are at it S.manIn later. */
  scopeDown: number; surfAt: number;
}
interface Escort {
  u: ConvoyUnit; fleet: number; nat: string; kit: ConvoyKit;
  doing: EscortDoing; sx: number; sy: number;
  holds: number; echo: Echo | null; seenAt: number; huntFrom: number; dx: number; dy: number;
  openTo: number; nextGun: number; nextShell: number; harm: number;
  order: 'hunt' | 'screen' | 'rescue' | 'move' | null; target: number; tx: number; ty: number; until: number;
  attacks: number;
  /** The boat she was sent after and does not hold herself (-1 none): she makes for where her side knows her. */
  chase: number;
  /** The boat her hunt is after (-1 none): the one she was sent after or began on, kept while she searches for her after losing her. */
  prey: number;
  /** When she last lost each boat (found again within AGAIN, it is the same contact). */
  lostAt: Map<number, number>;
  /** A smart night: her first bearing round the ring, and the second until which she keeps her station (ordered back to it). */
  th: number; stay: number;
}
/** An order's answer for the page's log: taken, in words said of one piece and of several ('hunts', 'hunt'); or a whole sentence (a refusal and why). */
interface Reply { ok: boolean; u: ConvoyUnit; does?: [string, string]; says?: string }

interface Merchant { u: ConvoyUnit; dx: number; dy: number; armed: boolean; nextGun: number; lost: boolean }
/** 'aim': the share of a salvo's usual chance it runs at (a smart night's periscope shot in the dark, scopeSight; 1 where left out). */
interface Torp { by: number; at: number; aims: number[]; escort: boolean; x: number; y: number; aim?: number }
interface Burst { at: number; by: number; on: number; x: number; y: number; ahead: boolean; group: boolean; kit: ConvoyKit }
/** A thing to do at a later battle second. 'words': it only says something (a line, a sinking shown, the men in the
 *  water), so it never holds the clock in a quiet spell (quiet). */
interface Later { at: number; run: () => void; words?: true }

const live = (u: ConvoyUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn';
/** What an escort is about while she hunts a boat. */
const HUNTING = new Set<EscortDoing>(['run', 'search', 'attack', 'open']);

export class ConvoySim implements BattleSim<ConvoyUnit> {
  readonly domain = 'sea' as const;
  readonly ticket: ConvoyTicket;
  t = 0;
  units: ConvoyUnit[] = [];
  over: FieldResult | null = null;
  ai: Record<Side, boolean>;
  /** The night's length in battle seconds: dawn ends it. */
  readonly limit: number;
  /** What the night has cost each side so far, by fleet: what the campaign books (calibrate.ts). */
  readonly counts: ConvoyCounts = { ss: {}, dd: {}, mv: 0 };
  /** Measured only, for the tables (nothing reads them back): attacks made on boats, incidents begun, salvoes fired, torpedoes that hit. */
  readonly tally: ConvoyTally = { attacks: 0, hunts: 0, salvoes: 0, hits: 0, forcedUp: 0, kept: 0, keptLost: 0, escaped: 0, scuttled: 0, rammed: 0, shelled: 0, crushed: 0, captured: 0 };
  /** Battle seconds each side was commanded by its player rather than the staff (0: the staff had it all night). */
  readonly steered: Record<Side, number> = { att: 0, def: 0 };
  private readonly rng: Rng;
  private sec = 0;
  private cx = 30000;
  private cy = 20000;
  private readonly halfW: number;
  private readonly halfL: number;
  private readonly boats: Boat[] = [];
  private readonly escorts: Escort[] = [];
  private readonly merchants: Merchant[] = [];
  private readonly byId = new Map<number, ConvoyUnit>();
  private readonly boatOf = new Map<number, Boat>();
  private readonly escortOf = new Map<number, Escort>();
  private torps: Torp[] = [];
  /** Until when each side's player has something to watch (noteScene, tempo): the 3D game's clock alone reads it. */
  private sceneTo: Record<Side, number> = { att: -1, def: -1 };
  private bursts: Burst[] = [];
  private later: Later[] = [];
  private events: FieldEvent[] = [];
  private zones: Zone[] = [];
  private zoneId = 0;
  private contactAt: number | null = null;
  /** Whether the convoy has been told it is under attack (the first salvo fired, not an escort's first sighting). */
  private attackSaid = false;
  /** The boats each side's pieces know where they are now (the player sees only his own side's contacts, ruling 241 Q6). */
  private readonly known: Record<Side, Set<number>> = { att: new Set(), def: new Set() };
  /** Where and when each side last knew each piece of the other's (kept a while once lost, LAST_SEEN). */
  private readonly spots: Record<Side, Map<number, ConvoySpot>> = { att: new Map(), def: new Map() };
  /** The battle second any escort last held each boat: a contact on a boat none held for newsFor is news to the side. */
  private readonly heldAt = new Map<number, number>();
  /** The boats whose contact the side was told of and not yet told lost; the second the side last lost each (no escort holding her), and the line of it still to be told. */
  private readonly reported = new Set<number>();
  private readonly goneAt = new Map<number, number>();
  private readonly losing = new Map<number, () => void>();
  /** The news window (QUIET): words only, a test runs the night on another to show nothing in the fight moves with it. */
  private newsFor = QUIET;
  /** The battle second each gun last fired at each piece ('<gun>:<target>'): one that opens fire again within AGAIN says nothing new. */
  private readonly firedAt = new Map<string, number>();
  /** The live merchants of the outermost column on each side (-1 west, 1 east), kept until a merchant is lost. */
  private outerCols: Map<number, Merchant[]> | null = null;
  /** A smart night (ConvoyPlace.smart): both sides fight to a plan; off, nothing below is read and the night is the old one. */
  private readonly smart: boolean;
  /** Which sides fight to it: both, or the one the ticket names (the tables' own, to set one side's wits against the other's old play). */
  private readonly wit: Record<Side, boolean>;
  private readonly plans: ConvoyPlan = { pack: 'will', depth: 'captain', screen: 'balanced' };
  /** Who set each side's plan: the staff (it follows the night) until the player gives one of his own. */
  private readonly planBy: Record<Side, 'staff' | 'player'> = { att: 'staff', def: 'staff' };
  /** Whether the pack has learnt that the escorts find surfaced boats from beyond sight (a boat found so, hold). */
  private radarKnown = false;
  /** The second the first boat of this gathering came to her place (-1: none waits), and the second the gathered boats were last sent in. */
  private waitFrom = -1;
  private strikeAt = -1;
  /** The escorts on the screen when its stations were last shared out. */
  private screenKey = '';
  /**
   * Where the screen has met the pack lately, fading over an hour or two: boats first found ahead of the convoy's front,
   * and boats first found anywhere else. While most come from ahead, the screen leans forward (respace).
   */
  private metAhead = 0;
  private metElse = 0;
  private handed = false;
  /** How the last boat to leave the night left it: gone home, or lost (the after card's 'when the last boat ...'). */
  private lastOut: 'home' | 'sunk' | null = null;
  private handedAt = -1;
  private staffPart: { counts: ConvoyCounts; tally: ConvoyTally } | undefined;
  /** The rest of the night as the staff would settle it, from the computer's own nights (calibrate.ts), for 'dice': its counts, and its measures' means to split them by. */
  rest: ((sec: number) => ConvoyCounts & { tally?: Partial<ConvoyTally> }) | null = null;

  constructor(ticket: ConvoyTicket) {
    this.ticket = ticket;
    this.rng = new Rng(ticket.seed);
    this.limit = Math.round(ticket.place.light.hours * 3600);
    this.ai = { att: !ticket.att.human, def: !ticket.def.human };
    const p = ticket.place;
    this.wit = { att: p.smart === true || p.smart === 'att', def: p.smart === true || p.smart === 'def' };
    this.smart = this.wit.att || this.wit.def;
    // The convoy in columns, ships one hull each.
    const n = Math.max(1, Math.min(CONVOY.convoy.most, p.ships));
    const cols = Math.max(1, Math.ceil(n / CONVOY.convoy.perColumn)), rows = Math.ceil(n / cols);
    this.halfW = ((cols - 1) / 2) * CONVOY.convoy.columnGap;
    this.halfL = ((rows - 1) / 2) * CONVOY.convoy.shipGap;
    let id = 1;
    const defNat = ticket.def.nat;
    for (let k = 0; k < n; k++) {
      const c = k % cols, r = Math.floor(k / cols);
      const dx = (c - (cols - 1) / 2) * CONVOY.convoy.columnGap, dy = ((rows - 1) / 2 - r) * CONVOY.convoy.shipGap;
      const u = this.unit(id++, 'def', 'mv', `Merchant ${k + 1}`, defNat, 0, 'Convoy', 1, this.cx + dx, this.cy + dy);
      u.extra.column = c;
      this.merchants.push({ u, dx, dy, armed: mix(ticket.seed ^ (k * 7919)) < S.merchantGuns, nextGun: 0, lost: false });
    }
    // The escorts: one piece a ship up to sixteen, several to a piece in a bigger guard (the card says how many).
    const escortFleets = p.fleets.filter((f) => f.side === 'def' && f.n > 0);
    const ships = escortFleets.reduce((s, f) => s + f.n, 0);
    const pieces = Math.min(16, ships), per = Math.max(1, Math.ceil(ships / Math.max(1, pieces)));
    const slots = this.shares(escortFleets, pieces, per);
    let k = 0;
    for (const [f, count] of slots) {
      for (let j = 0; j < count.length; j++) {
        const th = (2 * Math.PI * k) / Math.max(1, pieces);
        const sx = Math.sin(th) * (this.halfW + E.station), sy = Math.cos(th) * (this.halfL + E.station);
        const u = this.unit(id++, 'def', 'dd', `Escort ${k + 1}`, f.nat, f.id, f.name, count[j], this.cx + sx, this.cy + sy);
        const e: Escort = { u, fleet: f.id, nat: f.nat, kit: p.kit[f.nat] ?? { asdic: true, radar: false, hedgehog: false, groups: false }, doing: 'screen', sx, sy,
          holds: -1, echo: null, seenAt: -1, huntFrom: -1, dx: 0, dy: 0, openTo: 0, nextGun: 0, nextShell: 0, harm: 0, order: null, target: -1, tx: 0, ty: 0, until: 0, attacks: 0,
          chase: -1, prey: -1, lostAt: new Map(), th, stay: 0 };
        this.escorts.push(e);
        this.escortOf.set(u.id, e);
        k++;
      }
    }
    // The boats: one a piece, up to twenty, shared over the raiders by their boats.
    const raiders = p.fleets.filter((f) => f.side === 'att' && f.n > 0);
    let b = 0;
    for (const f of raiders) {
      const habits = p.habits[f.nat] ?? { home: false, warships: false };
      for (let j = 0; j < f.n && b < 20; j++, b++) {
        const homed = habits.home;
        // When she comes up and from where: homed boats in the night's first half (the first, the shadower, at once);
        // a boat alone finds the convoy at the 'alone' share, at any time in the night's first 85%.
        const finds = homed || this.rng.chance(CONVOY.arrive.alone);
        const arrive = !finds ? Infinity : homed ? (b === 0 ? 0 : this.rng.range(0, CONVOY.arrive.home) * this.limit) : this.rng.range(0, 0.85) * this.limit;
        const from = this.rng.range(-2.6, 2.6);
        const u = this.unit(id++, 'att', 'ss', `Boat ${b + 1}`, f.nat, f.id, f.name, 1, 0, 0);
        u.state = 'withdrawn';
        const boat: Boat = { u, fleet: f.id, nat: f.nat, doing: 'out', arrive, from, homed,
          dive: 'surfaced', keel: 0, keelTo: 0, under: 0, tubes: B.tubes, load: B.load, reloadAt: Infinity,
          harm: 0, doomed: false, repairAt: Infinity, scuttleAt: Infinity, struck: -1, nextGun: 0, gunOn: -1,
          side: Math.sin(from) >= 0 ? 1 : -1, ahead: this.rng.range(-0.3, 0.7), until: 0, lastHeard: -Infinity, sees: new Set(), order: null, target: -1, depth: null,
          abandoned: false, saying: null, ducking: false, duckQuiet: false, duckWhy: '', duckUp: -Infinity, downAt: -Infinity, kept: false, off: false, stopped: '',
          scopeAt: -1, rise: null, looking: false, band: false, wait: false, sent: false, pickAt: 0, scopeDown: -Infinity, surfAt: -1 };
        u.extra.dive = 'surfaced'; u.extra.keel = 0; u.extra.scope = false; u.extra.tubes = B.tubes; u.extra.heard = []; u.extra.gunMm = gunMmOf(f.nat);
        this.boats.push(boat);
        this.boatOf.set(u.id, boat);
      }
    }
    // Every merchant the boats can see once one is in touch; the convoy's own see nothing of the boats until found.
  }

  /** The escort pieces each fleet gets, and the ships in each, by its share of the guard. */
  private shares(fleets: ConvoyFleet[], pieces: number, per: number): [ConvoyFleet, number[]][] {
    const total = fleets.reduce((s, f) => s + f.n, 0);
    const out: [ConvoyFleet, number[]][] = [];
    let given = 0;
    fleets.forEach((f, i) => {
      const want = i === fleets.length - 1 ? pieces - given : Math.min(pieces - given, Math.max(1, Math.round((f.n / Math.max(1, total)) * pieces)));
      const list: number[] = [];
      let left = f.n;
      for (let k = 0; k < want; k++) { const s = Math.max(1, Math.min(per, Math.ceil(left / (want - k)))); list.push(s); left -= s; }
      if (want > 0) out.push([f, list]);
      given += want;
    });
    return out;
  }

  private unit(id: number, side: Side, cls: ConvoyClass, name: string, nat: string, corps: number, fleet: string, ships: number, x: number, y: number): ConvoyUnit {
    const len = cls === 'ss' ? B.len : cls === 'dd' ? E.len : 135, beam = cls === 'ss' ? B.beam : cls === 'dd' ? E.beam : 17.5;
    const u: ConvoyUnit = {
      id, side, corps, nat, kind: cls, name, x, y, face: 0, str: 1, mor: 1, state: 'steady', men0: cls === 'ss' ? CONVOY.crew.ss : cls === 'mv' ? CONVOY.crew.mv : 150 * ships,
      figures0: ships, figures: ships, w: beam, d: len, act: 'march', speed: cls === 'mv' ? CONVOY.convoy.speed : 0, engaged: -1,
      extra: { cls, ships0: ships, ships, sunk: 0, fleet },
    };
    this.units.push(u);
    this.byId.set(id, u);
    return u;
  }

  // ---- The clock --------------------------------------------------------------------------------------------------

  step(): void {
    if (this.over) return;
    this.t = Math.round((this.t + DT) * 1000) / 1000;
    while (!this.over && this.sec + CONVOY.tick <= this.t + 1e-9) this.tick();
  }

  /** Runs the night to its end at once (the computer's own nights, tests). */
  runOut(): FieldResult {
    while (!this.over) { this.t = this.sec + CONVOY.tick; this.tick(); }
    return this.over!;
  }

  /** Works one battle second at once (the computer's own nights, the tables). */
  advance(): void { if (!this.over) { this.t = this.sec + CONVOY.tick; this.tick(); } }

  /** The battle seconds worked so far. */
  get worked(): number { return this.sec; }

  private tick(): void {
    this.quiet();
    this.sec += CONVOY.tick;
    const dt = CONVOY.tick, now = this.sec;
    for (const side of ['att', 'def'] as const) if (!this.ai[side] && this.ticket[side].human) this.steered[side] += dt;
    this.cy += CONVOY.convoy.speed * dt;
    for (const m of this.merchants) if (!m.lost) { m.u.x = this.cx + m.dx; m.u.y = this.cy + m.dy; }
    for (const b of this.boats) if (b.doing === 'out' && b.arrive <= now) this.comeUp(b);
    const checking = now % CONVOY.check < CONVOY.tick;
    if (this.smart && now % THINK < CONVOY.tick) this.think();
    for (const e of this.escorts) if (e.doing !== 'lost') this.escortHelm(e, dt, checking);
    for (const b of this.boats) if (b.doing !== 'out' && b.doing !== 'left' && b.doing !== 'lost') this.boatHelm(b, dt, checking);
    if (checking) { this.seek(); this.look(); }
    if (this.smart) this.scopes(dt);
    this.landTorps();
    this.burstCharges();
    if (now % S.gunEvery < CONVOY.tick) this.guns();
    if (this.later.length) {
      const due = this.later.filter((l) => l.at <= now);
      if (due.length) { this.later = this.later.filter((l) => l.at > now); for (const l of due) l.run(); }
    }
    if (this.zones.length && this.zones[0].until <= now) this.zones = this.zones.filter((z) => z.until > now);
    const pack = this.packLeft();
    if (now >= this.limit || !pack) this.finish(now >= this.limit ? 'time' : 'withdrew');
  }

  /** Whether any boat of the pack is still in the night or still to come up: with none, the night is over. */
  private packLeft(): boolean { return this.boats.some((b) => b.doing !== 'left' && b.doing !== 'lost' && b.arrive !== Infinity); }

  /** Whether the pack came and is gone: every boat that came up has left or been lost, and none is still to come. */
  private packGone(): boolean { return !this.packLeft() && this.boats.some((b) => b.doing !== 'out'); }

  /**
   * While no boat is up with the convoy and nothing is in the water, the convoy and its screen only steam on: the clock
   * runs on to a second before the next boat comes up (no roll is thrown in such seconds, so nothing moves but time).
   */
  private quiet(): void {
    // (nor once the pack is gone: the night ends at the tick, not at dawn)
    // (a line still to be said holds nothing: said at its own second as the clock runs on, so neither the news window
    // nor the lines' timing reaches the fight; the code audit of round 7)
    if (this.torps.length || this.bursts.length || this.later.some((l) => !l.words) || this.packGone()) return;
    let next = Infinity;
    for (const b of this.boats) {
      if (b.doing === 'out') { if (b.arrive < next) next = b.arrive; } else if (b.doing !== 'left' && b.doing !== 'lost') return;
    }
    for (const e of this.escorts) if (e.doing !== 'screen' && e.doing !== 'lost') return;
    const to = Math.min(next === Infinity ? this.limit : Math.ceil(next), this.limit) - 1;
    const gap = to - this.sec;
    if (gap < 10) return;
    const shift = CONVOY.convoy.speed * gap;
    this.cy += shift;
    for (const e of this.escorts) if (e.doing !== 'lost') e.u.y += shift;
    // (the seconds run on count as commanded by whoever commanded each side, as the ticks' own do)
    for (const side of ['att', 'def'] as const) if (!this.ai[side] && this.ticket[side].human) this.steered[side] += gap;
    const said = this.later.filter((l) => l.words && l.at <= to);
    if (said.length) {
      this.later = this.later.filter((l) => !(l.words && l.at <= to));
      for (const l of said.sort((a, b) => a.at - b.at)) { this.sec = Math.max(this.sec, Math.floor(l.at)); l.run(); }
    }
    this.sec = to;
    if (this.t < this.sec) this.t = this.sec;
  }

  // ---- The boats ---------------------------------------------------------------------------------------------------

  private comeUp(b: Boat): void {
    const r = B.home;
    b.u.x = this.cx + Math.sin(b.from) * r;
    b.u.y = this.cy + Math.cos(b.from) * r;
    b.u.state = 'steady';
    b.doing = 'close';
    if (b.homed && !this.boats.some((o) => o !== b && o.doing !== 'out' && o.homed && o.nat === b.nat)) {
      const near = this.nearestMerchant(b.u.x, b.u.y);
      this.say('sea:report', b.u, `${b.u.name} reports the convoy.`, { at: near?.u.id ?? -1 });
    }
  }

  /**
   * A boat's depth changed. 'reason' is her captain's, in plain words, where he took her down himself; where that goes
   * against what her commander ordered her to do (attack on the surface, fire her deck gun, keep at periscope depth),
   * the event says so ('override'), and the order stands for when the danger has passed. It is said by her keel and
   * where she is going: going down ('dives', 'goes deep') at once, coming up ('surfaces', 'comes up to periscope
   * depth') once her keel is there (boatHelm), so that no line has her up before she is.
   *
   * A duck ('duck': her captain takes her to periscope depth from the surface for an escort that found her or is
   * closing, and up again once free) is told in words only where it is news: not within AGAIN of her coming back up from
   * her last duck (on a radar night she may duck every minute while the escorts' radar keeps finding her), and then only
   * while it is brief: once she has been down AGAIN, or at once where she fires dived, is held by sonar or is kept down
   * (at periscope depth with an escort in her sight, or drawing off out of it), the dive is said after all (sayDuck).
   * Its coming up is told where its going down was, and a turn back down before she was up is no line at all: the log
   * never has her up when it said nothing of it. The scene's 'sea:dive' goes out all the same, at the dive. A rise to the surface cut short at periscope
   * depth for a reason says so: 'comes up only to periscope depth: an escort is closing'. One cut short against an order
   * to attack on the surface is said only once she is there and the order's gate keeps her there, with its reason as it
   * is then ('an escort holds her', 'an escort is in her sight'); where nothing does, she goes on up unsaid (boatHelm).
   *
   * Before surfacing she looks round at periscope depth (the design director's C1 (a)): from periscope depth or below,
   * a rise to the surface goes only as far as periscope depth until she has been there her lookouts' time (looked),
   * and is said so, 'Boat 1 comes up to periscope depth to look round.'; the gate that sent her up sends her on up
   * after it, and where none would (a Surface order, her own under an order to evade) she keeps the rise in hand
   * ('rise'). A boat blown to the surface ('forced') does not stop; nor does one called back up on a dive on which her
   * keel never got into periscope depth's band, who was never under (C1b (a), the design director, 26 November 00:44Z):
   * one whose keel got there looks round first, though she is above the band again by then, back down to it. 'note' is
   * the line's own words: 'mended', a boat forced up that dives again once her damage is made good.
   */
  private setDive(b: Boat, dive: Dive, why: string, reason?: string, duck = false, note?: 'look' | 'mended' | 'stay'): boolean {
    if (dive !== 'surfaced') b.rise = null;
    if (dive === 'surfaced' && why !== 'forced' && b.dive !== 'surfaced' && (b.band || b.keel >= B.scope - 0.5) && !this.looked(b)) {
      // (already at periscope depth, or making for it: she looks round there first, and the gate sends her on)
      const moved = b.dive === 'periscope' ? false : this.setDive(b, 'periscope', why, undefined, false, 'look');
      b.rise = { why, reason };
      return moved;
    }
    if (b.dive === dive) {
      // (forced up while already coming up to the surface: the line she will say there is the forced one)
      if (why === 'forced' && b.saying) b.saying = { ...b.saying, why, reason: undefined, override: false, quiet: false };
      return false;
    }
    if (dive === 'surfaced') b.rise = null;
    // (a turn back down to periscope depth before her rise to the surface was said, a duck's or Attack submerged's: she
    // is still down as far as the log goes)
    const unsaid = dive === 'periscope' && !!b.saying?.rising && b.saying.dive === 'surfaced' && b.keel < B.scope;
    const back = duck && unsaid;
    // (sent deep again on her way up from below periscope depth, before her rise was said: the log has her deep still,
    // so she stays deep, said so, never 'goes deep' twice)
    if (dive === 'deep' && !!b.saying?.rising && b.saying.dive !== 'deep' && b.keel > B.scope + 0.5) note = 'stay';
    // (the second her keel leaves the surface: how long she has been down, for a duck left unsaid)
    if (dive !== 'surfaced' && b.keel <= 0) b.downAt = this.sec;
    b.dive = dive;
    b.keelTo = dive === 'surfaced' ? 0 : dive === 'periscope' ? B.scope : B.deep;
    if (dive !== 'surfaced' && b.under === 0) b.under = this.sec;
    if (dive === 'surfaced') b.under = 0;
    const override = !!reason && (b.order === 'attack' || b.order === 'gun' || b.order === 'surface' || (b.order === 'dive' && dive === 'deep'));
    // (a rise to periscope depth for a reason is a rise to the surface cut short there: the reason is why she stops)
    const rising = b.keelTo < b.keel, cut = rising && dive === 'periscope' && !!reason;
    let quiet = false;
    // (turned back down against her commander's order before her rise was said: still down as the log goes, but he was
    // told she would attack, so it is said that she stays at periscope depth, and why, m14)
    if (back) { quiet = !override; b.ducking = true; if (override) { note = 'stay'; b.duckQuiet = false; } }
    else if (unsaid && why === 'attack') quiet = true;
    // (a duck that overrides her commander's order is always said: he must hear why his order was not done, m14)
    else if (duck && !rising) { b.ducking = true; quiet = b.duckQuiet = !override && this.sec - b.duckUp < AGAIN; }
    else if (dive === 'surfaced') quiet = why === 'attack' && b.ducking && b.duckQuiet;
    else b.ducking = b.duckQuiet = false;
    // (held at periscope depth for her look round by her commander's Surface: his order's reply says so, not a line that
    // she 'stays at periscope depth', 6a's review)
    if (note === 'look' && !rising && why === 'ordered') quiet = true;
    if (quiet && dive !== 'surfaced') b.duckWhy = reason ?? '';
    b.stopped = cut && why === 'attack' ? reason! : '';
    b.saying = { dive, why, reason, override, rising, quiet, cut, ...(note ? { note } : {}) };
    if (!rising) this.sayDive(b);
    return true;
  }

  /** The line of a boat's change of depth (the scene's 'sea:dive'), said when it is true: at once going down, once there coming up. */
  private sayDive(b: Boat): void {
    const s = b.saying;
    if (!s) return;
    b.saying = null;
    const n = b.u.name;
    const words = s.dive === 'surfaced' ? (s.why === 'forced' ? `${n} is forced to the surface` : `${n} surfaces`)
      : s.note === 'mended' ? `${n} has made good her damage and dives`
      : s.dive === 'deep' ? `${n} ${s.note === 'stay' ? 'stays' : 'goes'} deep` : s.rising ? `${n} comes up ${s.cut ? 'only ' : ''}to periscope depth${s.note === 'look' && !s.cut ? ' to look round' : ''}` : b.keel < b.keelTo && s.note !== 'stay' ? `${n} dives` : `${n} stays at periscope depth`;
    // (down by her commander's Dive or Go deep: out of the attack until his next order, said with it, R6 (a))
    const out = s.why === 'ordered' && !s.rising && s.dive !== 'surfaced' && (b.order === 'dive' || b.order === 'deep') ? `, ${OUT}` : '';
    // (up from a duck: the second it ended, from which the next is no news for AGAIN)
    if (s.dive === 'surfaced') { if (b.ducking) b.duckUp = this.sec; b.ducking = b.duckQuiet = false; }
    // (her captain turning back her commander's Attack order is said as his, with what she does instead (the UI director,
    // round 7 W2, the playtester's night3-4 and night3-9): 'Boat 3's captain will not come up with an escort closing on
    // her: she keeps to periscope depth and attacks from there if the convoy comes within reach.' Not coming up where her
    // rise was cut short or turned back before it was said, not staying up where she dives from the surface)
    const against = s.override && b.order === 'attack' && s.dive === 'periscope' ? WITH[s.reason ?? ''] : undefined;
    const line = against ? `${n}'s captain will not ${s.rising || s.note === 'stay' ? 'come' : 'stay'} up with ${against}: she keeps to periscope depth and attacks from there if the convoy comes within reach.`
      : `${words}${out}${s.reason ? `: ${s.reason}` : ''}.`;
    this.say('sea:dive', b.u, s.quiet ? '' : line, { dive: s.dive, keel: b.keelTo, why: s.why, ...(s.reason ? { reason: s.reason } : {}), ...(s.override ? { override: true } : {}) });
  }

  /**
   * A duck left unsaid that has stopped being brief (setDive): her dive said now, on the page only ('sea:depth': the
   * scene had its 'sea:dive' at the dive), as it is true now: 'Boat 5 dives: an escort has found her.' within its first
   * minute, 'Boat 5 dived 2 minutes ago: an escort has found her.' after. Her coming up is said from then on, one on its
   * way already too.
   */
  private sayDuck(b: Boat): void {
    if (!b.ducking || !b.duckQuiet) return;
    b.duckQuiet = false;
    if (b.saying?.quiet) b.saying = { ...b.saying, quiet: false };
    const m = Math.floor((this.sec - b.downAt) / 60), n = b.u.name;
    const words = m < 1 ? `${n} dives` : `${n} dived ${m === 1 ? 'a minute' : `${countWords(m)} minutes`} ago`;
    this.say('sea:depth', b.u, `${words}${b.duckWhy ? `: ${b.duckWhy}` : ''}.`, { dive: b.dive === 'surfaced' ? 'periscope' : b.dive, keel: Math.round(b.keel), at: b.downAt, ...(b.duckWhy ? { reason: b.duckWhy } : {}) }, undefined, 'att');
  }

  /** Whether an escort holds her by sonar now. */
  private onSonar(b: Boat): boolean { return this.escorts.some((e) => e.holds === b.u.id && e.echo?.kind === 'asdic' && e.doing !== 'lost'); }

  /** Whether she is on the surface, keel and all: only there do radar and lookouts find her, her deck gun fire, or a gun hit her. */
  private atSurface(b: Boat): boolean { return b.dive === 'surfaced' && b.keel <= 0; }

  /** Whether her lookouts (or her periscope) have an escort in sight now. */
  private seesEscort(b: Boat): boolean { return !!this.seenEscort(b); }

  /** The nearest escort her lookouts (or her periscope) have in sight now, or none. */
  private seenEscort(b: Boat): Escort | null {
    // (none below periscope depth's band: what her lookouts saw before she went down is not in her sight now, D (a))
    if (b.keel > B.scope + 0.5) return null;
    let best: Escort | null = null, bd = Infinity;
    for (const id of b.sees) { const e = this.escortOf.get(id); if (!e || e.doing === 'lost') continue; const d = dist(e.u.x, e.u.y, b.u.x, b.u.y); if (d < bd) { bd = d; best = e; } }
    return best;
  }

  /**
   * Whether she is hunted, and so why her captain takes her deep (the rules owner, round 3, (ii)): an escort holds her
   * by sonar, depth charges are falling round her, or an escort after her is running in on her within its attack run
   * (closing within its sonar's reach, E.asdic). Found by radar or lookouts with none of these, she is not hunted.
   */
  private hunted(b: Boat): string | null {
    const id = b.u.id;
    if (this.bursts.some((x) => x.on === id)) return 'depth charges are falling round her';
    for (const e of this.escorts) if (e.doing !== 'lost' && e.holds === id && e.echo?.kind === 'asdic') return 'an escort has found her';
    for (const e of this.escorts) {
      if ((e.doing !== 'run' && e.doing !== 'attack') || (e.holds !== id && e.prey !== id && e.chase !== id)) continue;
      if (dist(e.u.x, e.u.y, b.u.x, b.u.y) <= E.asdic && Math.abs(turn(e.u.face, bearing(e.u.x, e.u.y, b.u.x, b.u.y))) < 0.6) return 'an escort is running in on her';
    }
    return null;
  }

  /** Her captain takes her deep because she is hunted: she lies deep and quiet until the long quiet has passed (E.lostFor). */
  private goDeep(b: Boat, reason: string): void {
    b.doing = 'deep';
    b.until = this.sec + 300;
    // (the hunt is what she hears: the quiet she waits out runs from now)
    b.lastHeard = this.sec;
    this.setDive(b, 'deep', 'evade', reason);
  }

  /** A rise to periscope depth for her look round that an order has made a plain rise to periscope depth: said without 'to look round'. */
  private unlook(b: Boat): void { if (b.saying?.note === 'look') b.saying = { ...b.saying, note: undefined }; }

  /** Whether her keel is at periscope depth (the Attack gate's own test, C1's 'free()' mend: never any depth below it). */
  private atScope(b: Boat): boolean { return Math.abs(b.keel - B.scope) <= 0.5; }

  /** Whether she has had her look round (C1 (a)): at periscope depth, without a break, for her lookouts' time (detect.boat). */
  private looked(b: Boat): boolean { return b.scopeAt >= 0 && this.sec - b.scopeAt >= D.boat; }

  /** The last of a gate's tests before she leaves periscope depth for the surface: her look round had. Short of it, she is looking round (the page says so). */
  private lookedRound(b: Boat): boolean { if (this.looked(b)) return true; b.looking = true; return false; }

  /** At periscope depth with no escort holding her and none in her sight, her look round had: free to come up again. */
  private free(b: Boat, heard: number): boolean { return this.atScope(b) && heard < 0 && !this.seesEscort(b) && this.lookedRound(b); }

  private boatHelm(b: Boat, dt: number, checking: boolean): void {
    const u = b.u, now = this.sec;
    // Keel toward her depth (a look: a crash dive to periscope depth in diveTime, deeper at a metre a second, up at RISE).
    const rate = b.keelTo > b.keel ? (b.keel < B.scope ? B.scope / B.diveTime : 1) : RISE;
    b.keel = b.keel < b.keelTo ? Math.min(b.keelTo, b.keel + rate * dt) : Math.max(b.keelTo, b.keel - rate * dt);
    // (at periscope depth since when, for her look round: any break starts it again; and whether this dive has had her
    // keel in its band, C1b (a), from her keel leaving the surface to its coming back to it)
    if (this.atScope(b)) { if (b.scopeAt < 0) b.scopeAt = now; } else b.scopeAt = -1;
    if (b.keel <= 0) b.band = false; else if (b.keel >= B.scope - 0.5) b.band = true;
    if (this.atSurface(b)) { if (b.surfAt < 0) b.surfAt = now; } else b.surfAt = -1;
    b.looking = false;
    // (a rise to attack on the surface cut short at periscope depth waits for the order's gate below: she may go on up)
    if (b.saying && b.keel === b.keelTo && !(b.saying.cut && b.saying.why === 'attack')) this.sayDive(b);
    if (b.tubes < B.tubes && b.load > 0 && now >= b.reloadAt) { const k = Math.min(B.tubes - b.tubes, b.load); b.tubes += k; b.load -= k; b.reloadAt = b.load > 0 && b.tubes < B.tubes ? now + B.reload : Infinity; }
    const heard = this.firstHeard(b);
    if (heard >= 0) b.lastHeard = now;
    // (on the surface's speeds only once she is there: a boat coming up makes her dived speed until her keel is out)
    const up = b.dive === 'surfaced' && b.keel <= 1;
    let goX = u.x, goY = u.y, speed = 0;
    b.off = false;
    switch (b.doing) {
      case 'close': {
        if (this.boatWantsDown(b, heard)) break;
        // (a smart night, her captain's own: she gathers with the pack, runs round the screen's reach and goes in
        // submerged, as the pack's plan has it (closeOwn); 'surface' is the old way in, below)
        if (this.wit.att && b.order === null) {
          const own = this.closeOwn(b, heard, up);
          if (own === null) break;
          if (own !== 'surface') { [goX, goY, speed] = own; break; }
        }
        const under = b.order === 'under';
        const [gx, gy] = this.station(b);
        const far = dist(u.x, u.y, gx, gy);
        const across = this.acrossTrack(b);
        if (under && far < 5000 && b.dive === 'surfaced' && across.reach) this.setDive(b, 'periscope', 'attack');
        goX = gx; goY = gy;
        let off: Escort | null = null;
        // (under an order to evade and below the surface, her rise held at periscope depth for her look round: hunted, she
        // goes deep as her captain's own would; free, the held rise sends her on up, below)
        if (b.dive !== 'surfaced' && b.order === 'evade') { const hunt = this.hunted(b); if (hunt) { this.goDeep(b, hunt); break; } }
        if (b.dive !== 'surfaced' && b.order === null) {
          // (her captain's own: down for being found, she keeps closing at periscope depth; hunted, she goes deep; free
          // again, at periscope depth with no escort holding her and none in her sight, she comes up. Unheard but kept
          // down by an escort in her sight where she cannot close dived, far off her station or unable to get within reach
          // of a ship dived within DIVED_IN, she draws off out of its sight, to come up and run round on the surface: she
          // never comes up in an escort's sight, and never creeps in astern)
          const hunt = this.hunted(b);
          if (hunt) { this.goDeep(b, hunt); break; }
          if (this.free(b, heard)) this.setDive(b, 'surfaced', 'attack');
          else if (heard < 0 && now - b.lastHeard > CONVOY.check * 20 && (far > SURFACE_RUN || !across.reach)) off = this.seenEscort(b);
        } else if (b.dive !== 'surfaced' && (b.order === 'attack' || b.order === 'gun' || (b.order === 'surface' && !b.rise))) {
          // (forced down against an order to attack: she keeps at periscope depth, attacks dived if the columns come
          // within her reach, and comes up to press in on the surface once no escort holds her and none is in her sight,
          // and she has had her look round. Brought up from below only to periscope depth, she goes on up from there by the
          // same gate, never on the way)
          if (this.atScope(b) && heard < 0 && !this.seesEscort(b) && this.lookedRound(b)) this.setDive(b, 'surfaced', 'attack');
        } else if (b.order === 'attack' && b.keel > B.scope + 0.5 && b.saying?.rising && (heard >= 0 || this.seesEscort(b))) {
          // (ordered up to attack on the surface from below periscope depth while an escort holds her or is in her sight:
          // she comes up only to periscope depth, and on up once none is, as one forced down against the order)
          this.setDive(b, 'periscope', 'attack', heard >= 0 ? 'an escort holds her' : 'an escort is in her sight');
        } else if (b.dive !== 'surfaced' && under && heard < 0 && now - b.lastHeard > CONVOY.check * 20
          && (far > SURFACE_RUN || (!across.reach && (now - b.under > DIVED_IN || !this.escorts.some((e) => e.doing !== 'lost' && dist(e.u.x, e.u.y, u.x, u.y) < E.radar))))) {
          // (ordered to attack submerged, dived and unheard: she comes up to run on the surface far off, or where she cannot
          // get in dived within DIVED_IN and no escort is near enough to find her there, or she has been down DIVED_IN
          // already; said why, since the order was to go in submerged. As her captain's own: only from periscope depth,
          // after her look round there, and never in an escort's sight: one in her sight, she draws off out of it first)
          if (b.keel <= B.scope + 0.5) {
            if (this.seesEscort(b)) off = this.seenEscort(b);
            else if (this.atScope(b) && this.lookedRound(b)) this.setDive(b, 'surfaced', 'attack', far > SURFACE_RUN ? 'too far off to get in submerged, she runs in on the surface' : 'unable to get within reach submerged, she runs round on the surface');
          }
        }
        // (dived she is barely faster than the convoy: she closes across its track, and the columns come to her)
        if (off) { const a = bearing(off.u.x, off.u.y, u.x, u.y); goX = u.x + Math.sin(a) * 1000; goY = u.y + Math.cos(a) * 1000; b.off = true; }
        else if (b.dive !== 'surfaced') { goX = across.x; goY = across.y; }
        speed = !up ? B.dived : far > 4000 ? B.surfaced : B.cruise;
        // (The nearest ship is sought only once she is within firing reach of the convoy's box: the night's own cost.)
        const bx = Math.max(0, Math.abs(u.x - this.cx) - this.halfW), by = Math.max(0, Math.abs(u.y - this.cy) - this.halfL);
        const m = bx * bx + by * by <= (B.fireAt + 300) * (B.fireAt + 300) || b.order === 'attack' || b.order === 'under' || this.ticket.place.habits[b.nat]?.warships ? this.targetFor(b) : null;
        // (she fires only from periscope depth or the surface, the design director's C3 (a): deeper, or on her way between
        // them, she holds her salvo until she is at one or the other)
        // (a smart night: nor dived while she keeps her periscope down because it was seen, scopeSeen)
        if (m && dist(u.x, u.y, m.x, m.y) <= B.fireAt && b.tubes > 0) { if (this.atSurface(b) || (this.atScope(b) && now >= b.scopeDown)) this.fire(b, m); }
        else if (b.tubes === 0 && b.load === 0) this.leave(b, 'spent');
        break;
      }
      case 'away': {
        const a = bearing(this.cx, this.cy, u.x, u.y);
        goX = u.x + Math.sin(a) * 1000; goY = u.y + Math.cos(a) * 1000 + 500;
        speed = up ? B.surfaced : B.dived;
        if (this.boatWantsDown(b, heard)) break;
        // (down on her way out, as closing: hunted she goes deep, free she comes up)
        if (b.dive !== 'surfaced' && b.order === null) {
          const hunt = this.hunted(b);
          if (hunt) { this.goDeep(b, hunt); break; }
          // (a smart night: where the screen finds boats on the surface from afar she keeps under until she is out of its reach)
          if ((!this.wit.att || !this.goesUnder(b) || this.offBox(u.x, u.y) > this.screenReach()) && this.free(b, heard)) this.setDive(b, 'surfaced', 'attack');
        } else if (b.dive !== 'surfaced' && b.order === 'gun' && this.atScope(b) && !this.seesEscort(b) && this.lookedRound(b)) this.setDive(b, 'surfaced', 'attack');
        if (now >= b.until) {
          if (b.tubes === 0 && b.load === 0) this.leave(b, 'spent');
          // (a smart night, where she must run round the screen to go in submerged: she comes again only with a whole
          // salvo loaded, or all she has left; the long way round is not worth one torpedo)
          else if (this.wit.att && b.order === null && this.goesUnder(b) ? b.tubes >= Math.min(B.salvo, b.tubes + b.load) : b.tubes > 0) b.doing = 'close';
        }
        if (this.wit.att && b.order === null && b.doing === 'away') {
          // (a smart night: dived inside the screen's reach she draws out and astern, and lets the convoy pass; clear of
          // it on the surface she runs up its side, to be off its bow again when her tubes are loaded)
          const reach = this.screenReach(), off = this.offBox(u.x, u.y);
          if (b.dive !== 'surfaced' && off <= reach && this.goesUnder(b)) { goX = u.x + b.side * 1000; goY = u.y - 1000; }
          else if (off > reach + 800) [goX, goY] = this.lead(u, ...this.gatherAt(b, reach), speed);
        }
        break;
      }
      case 'evade':
      case 'deep': {
        const near = this.nearestEscort(u.x, u.y);
        if (near) { const a = bearing(near.u.x, near.u.y, u.x, u.y); goX = u.x + Math.sin(a) * 500; goY = u.y + Math.cos(a) * 500; }
        speed = b.doing === 'deep' ? B.creep : B.dived;
        // (found again below, by sonar: the radar or lookouts' contact that sent her down ended as she went under, and is no reason to go deep)
        if (b.doing === 'evade' && this.escorts.some((e) => e.holds === b.u.id && e.echo?.kind === 'asdic' && e.doing !== 'lost')) { b.doing = 'deep'; this.setDive(b, 'deep', 'evade', 'an escort has found her'); }
        // (deep and still hunted, though no escort holds her: the charges falling or an escort running in restart her wait)
        if (b.doing === 'deep' && heard < 0 && this.hunted(b)) b.lastHeard = now;
        const quiet = now - b.lastHeard;
        // (ordered to periscope depth and taken deep by her captain: she comes back up to it once the danger has passed,
        // after the same quiet as a boat whose captain took her down against an order to attack)
        if (b.order === 'dive' && b.dive === 'deep' && quiet >= E.lostFor && now >= b.until) { this.setDive(b, 'periscope', 'ordered'); b.doing = 'evade'; }
        if (b.order === 'dive' || b.order === 'deep') break;
        // (her captain's own evasion, nothing hunting near her: she goes in at periscope depth once near enough)
        if (b.doing === 'evade' && (b.order === null || b.order === 'evade') && heard < 0 && quiet >= PRESS && now >= b.until && b.tubes > 0 && b.harm < 0.5
          && dist(u.x, u.y, ...this.station(b)) < PRESS_AT && this.acrossTrack(b).reach && !this.escorts.some((e) => e.doing !== 'screen' && e.doing !== 'back' && e.doing !== 'lost' && dist(e.u.x, e.u.y, u.x, u.y) < E.asdic * 1.5)) {
          b.doing = 'close'; b.order = null;
          // (pressing in from below periscope depth: she comes up, by way of her look round there (C1 (a)), as round 5's
          // free() sent her up at once; the close case's own gate takes her on up once she is free)
          if (b.dive === 'deep') this.setDive(b, 'surfaced', 'attack');
          break;
        }
        if (quiet >= E.lostFor && now >= b.until) {
          if (b.harm >= 0.5 || (b.tubes === 0 && b.load === 0)) { this.leave(b, b.harm >= 0.5 ? 'hurt' : 'spent'); break; }
          this.setDive(b, 'surfaced', 'attack');
          b.doing = b.tubes > 0 ? 'close' : 'away';
          b.until = now + 600;
        }
        break;
      }
      case 'up':
      case 'gun': {
        speed = b.doomed ? 0 : 2;
        const a = bearing(this.cx, this.cy, u.x, u.y); goX = u.x + Math.sin(a) * 1000; goY = u.y + Math.cos(a) * 1000;
        if (!b.doomed && now >= b.repairAt) {
          const near = this.nearestEscort(u.x, u.y);
          if (b.harm < 2 && (!near || dist(near.u.x, near.u.y, u.x, u.y) > S.escape)) {
            this.setDive(b, 'deep', 'evade', undefined, false, 'mended');
            this.tally.escaped++;
            this.leave(b, 'hurt');
            break;
          }
          b.repairAt = now + S.repair / 2;
        }
        break;
      }
      default:
        break;
    }
    // (a rise to the surface held for her look round that no gate of its own sends on: a Surface order's once she has
    // looked round, whatever is about; her own under an order to evade, as her captain's own, once she is free)
    if (b.rise && b.dive === 'periscope' && (b.doing === 'close' || b.doing === 'away')
      && (b.order === 'surface' || (b.order === 'attack' && b.rise.held) ? this.atScope(b) && this.lookedRound(b) : b.order === 'evade' && this.free(b, heard))) this.setDive(b, 'surfaced', b.rise.why, b.rise.reason);
    // (a rise to attack on the surface cut short at periscope depth and not sent on up: said now she is there, with its
    // reason as it is now, 'Boat 1 comes up only to periscope depth: an escort holds her.')
    if (b.saying?.cut && b.saying.why === 'attack' && b.keel === b.keelTo) {
      const why = heard >= 0 ? 'an escort holds her' : this.seesEscort(b) ? 'an escort is in her sight' : undefined;
      // (free there, she looks round before she goes on up, and is said to, as any other rise for her look: 'Boat 5 comes
      // up to periscope depth to look round.', never the bare line beside another boat's)
      b.saying = { ...b.saying, reason: why, cut: !!why, override: b.saying.override && !!why, ...(why || this.looked(b) ? {} : { note: 'look' as const }) };
      b.stopped = why ?? '';
      this.sayDive(b);
    }
    // Player orders that override the captain's course.
    if (b.order === 'leave' && b.doing !== 'up' && b.doing !== 'gun') this.leave(b, 'ordered');
    // (gone from the night: she lies stopped where she left it, and is told so)
    if (b.doing === 'left') return;
    // (a duck left unsaid is said once it is no longer brief: down AGAIN, held by sonar, or kept down, at periscope depth
    // with an escort in her sight or drawing off out of it)
    if (b.ducking && b.duckQuiet && (now - b.downAt >= AGAIN || b.off || this.onSonar(b) || (b.keel >= B.scope - 0.5 && this.seesEscort(b)))) this.sayDuck(b);
    // (a smart night, her captain's own care: while he looks through the periscope with an escort near, she creeps, to
    // show less of a feather; never while he aims, when the columns would pass her by)
    if (this.wit.att && speed > B.creep) {
      const why = this.scopeUp(b);
      if (why === 'round' || why === 'look') { const near = this.nearestEscort(u.x, u.y); if (near && dist(near.u.x, near.u.y, u.x, u.y) <= P.careful) speed = B.creep; }
    }
    this.steer(u, goX, goY, speed, dt);
    void checking;
  }

  /**
   * A boat on the surface (or coming up to it) that sees an escort closing on her, or is held, goes under (her captain's
   * call). Hunted (the rules owner, round 3, (ii): hunted), she goes deep; else she dives only to periscope depth and
   * keeps on as she was, closing or turning away, to come up again once free (boatHelm). One her commander ordered to
   * attack on the surface or to fire her deck gun stays up while she is only held, and goes under only for an escort
   * she sees closing on her: forced down, with the reason said, she keeps at periscope depth and the order stands. One
   * ordered to dive or evade does as ordered.
   */
  private boatWantsDown(b: Boat, heard: number): boolean {
    if (b.dive !== 'surfaced') return false;
    const u = b.u;
    // (ordered to attack on the surface, to fire her deck gun or to the surface: she stays up while she is only held, and
    // goes under only for an escort she sees closing on her, the rules owner's round 3 (iii); the Surface order's too, as
    // the captain's own rule whoever gave it, the design director's R5 (a), 26 Nov 03:54Z)
    const stay = b.order === 'attack' || b.order === 'gun' || b.order === 'surface';
    let why: string | null = null, reason: string | undefined;
    if (heard >= 0 && !stay) { why = this.escortOf.get(heard)!.echo?.kind === 'radar' ? 'radar' : 'evade'; reason = 'an escort has found her'; }
    if (!why) {
      for (const id of b.sees) {
        const e = this.escortOf.get(id);
        if (!e || e.doing === 'lost') continue;
        const d = dist(e.u.x, e.u.y, u.x, u.y);
        const closing = Math.abs(turn(e.u.face, bearing(e.u.x, e.u.y, u.x, u.y))) < 0.6 && e.u.speed > E.screen * 0.9;
        if (d < this.ticket.place.light.vis * B.lookout * 0.8 && closing) { why = 'evade'; reason = 'an escort is closing'; break; }
      }
    }
    if (b.order === 'dive' || b.order === 'deep') { why = 'ordered'; reason = undefined; }
    if (!why) return false;
    if (why === 'ordered' || b.order === 'evade') {
      this.setDive(b, b.order === 'deep' ? 'deep' : 'periscope', why, reason);
      b.doing = 'evade';
      b.until = this.sec + 300;
      return true;
    }
    const hunt = b.order === null ? this.hunted(b) : null;
    if (hunt) { this.goDeep(b, hunt); return true; }
    this.setDive(b, 'periscope', why, reason, true);
    if (b.doing !== 'close' && b.doing !== 'away') b.doing = 'close';
    return true;
  }

  private leave(b: Boat, why: 'spent' | 'hurt' | 'ordered'): void {
    if (b.doing === 'left' || b.doing === 'lost') return;
    b.doing = 'left';
    this.lastOut = 'home';
    b.u.state = 'withdrawn';
    b.u.act = 'idle'; b.u.speed = 0;
    b.u.extra.gun = undefined;
    this.dropContacts(b.u.id);
    this.say('withdrawn', b.u, why === 'spent' ? `${b.u.name} has fired her last torpedo and turns for home.` : why === 'hurt' ? `${b.u.name} slips away, damaged.` : `${b.u.name} leaves the night and turns for home.`, { why });
  }

  /** The live merchants of the outermost column on a side of the convoy as it stands now (-1 west, 1 east): the columns thin as ships are sunk. */
  private outerColumn(side: number): Merchant[] {
    if (!this.outerCols) {
      this.outerCols = new Map();
      for (const k of [-1, 1]) {
        let edge = -Infinity;
        for (const m of this.merchants) if (!m.lost && k * m.dx > edge + 1) edge = k * m.dx;
        this.outerCols.set(k, this.merchants.filter((m) => !m.lost && Math.abs(k * m.dx - edge) <= 1));
      }
    }
    return this.outerCols.get(side) ?? [];
  }

  /**
   * Where a boat closing to attack makes for: firing reach off the ship she was ordered to attack, or else off the
   * outermost ship on her side of the convoy as it stands now (the one in that column nearest her place along it). One
   * ordered to attack submerged makes on the surface for a place ahead of it, to dive there and let the columns come on.
   */
  private station(b: Boat): [number, number] {
    const u = b.u;
    const t = (b.order === 'attack' || b.order === 'under') && b.target >= 0 ? this.byId.get(b.target) : undefined;
    if (t && live(t)) {
      if (b.order === 'under') return [t.x + (u.x >= t.x ? 1 : -1) * B.fireAt * 0.8, t.y + UNDER_AHEAD];
      const d = Math.max(1, dist(u.x, u.y, t.x, t.y)), r = Math.min(d, B.fireAt * 0.8);
      return [t.x + ((u.x - t.x) / d) * r, t.y + ((u.y - t.y) / d) * r];
    }
    const col = this.outerColumn(b.side);
    if (!col.length) return [this.cx + b.side * (this.halfW + B.fireAt * 0.9), this.cy + b.ahead * this.halfL + 400];
    const want = b.ahead * this.halfL;
    let m = col[0];
    for (const o of col) if (Math.abs(o.dy - want) < Math.abs(m.dy - want)) m = o;
    return [m.u.x + b.side * B.fireAt * 0.9, m.u.y + (b.order === 'under' ? UNDER_AHEAD : 400)];
  }

  /**
   * A dived boat's way in. She is barely faster than the convoy (3.9 m/s to 3.6): seen from the convoy she closes
   * fast on a ship abeam or astern of her and only crawls up on one ahead, so she makes for the ship she can get within
   * firing reach of soonest (the one she was ordered to attack, else any), on the heading that gets her there soonest,
   * and the columns come down on a boat lying ahead of them. 'reach': whether she can get there within DIVED_IN; a
   * boat that cannot would only trail the convoy, and must first run round on the surface.
   */
  private acrossTrack(b: Boat): { x: number; y: number; reach: boolean } {
    const u = b.u, v = CONVOY.convoy.speed, V = B.dived, r = B.fireAt * 0.9;
    const t = (b.order === 'attack' || b.order === 'under') && b.target >= 0 ? this.byId.get(b.target) : undefined;
    const ships = t && live(t) ? [t] : this.merchants.filter((m) => !m.lost).map((m) => m.u);
    let best = Infinity, hx = 0, hy = v;
    for (const m of ships) {
      const dx = m.x - u.x, dy = m.y - u.y, d = Math.hypot(dx, dy);
      if (d <= r) { best = 0; hx = 0; hy = 0; break; }
      // (her speed toward the ship as the convoy sees it, on the heading that holds that bearing: the convoy's way added back)
      const sin = dy / d, s = -v * sin + Math.sqrt(v * v * sin * sin + V * V - v * v);
      const time = (d - r) / Math.max(1e-6, s);
      if (time < best) { best = time; hx = (dx / d) * s; hy = (dy / d) * s + v; }
    }
    return { x: u.x + hx * 60, y: u.y + hy * 60, reach: best <= DIVED_IN };
  }

  /** The merchant (or escort, by her navy's habit) a boat would fire at now: the nearest she can reach. */
  private targetFor(b: Boat): ConvoyUnit | null {
    const u = b.u;
    if (b.order === 'attack' || b.order === 'under') { const t = this.byId.get(b.target); if (t && live(t) && t.side === 'def') return t; }
    const habits = this.ticket.place.habits[b.nat];
    if (habits?.warships) {
      let best: ConvoyUnit | null = null, bd = B.fireAt * 1.3;
      for (const id of b.sees) { const e = this.escortOf.get(id); if (!e || e.doing === 'lost') continue; const d = dist(e.u.x, e.u.y, u.x, u.y); if (d < bd) { bd = d; best = e.u; } }
      if (best) return best;
    }
    return this.nearestMerchant(u.x, u.y)?.u ?? null;
  }

  private fire(b: Boat, target: ConvoyUnit): void {
    const n = Math.min(b.tubes, B.salvo);
    if (n <= 0) return;
    // (fired below the surface from a duck left unsaid, her captain's rise from it under way too: her dive is said first)
    if (b.dive !== 'surfaced' || b.keel > 0) this.sayDuck(b);
    b.tubes -= n;
    if (b.reloadAt === Infinity && b.load > 0) b.reloadAt = this.sec + B.reload;
    const range = dist(b.u.x, b.u.y, target.x, target.y);
    const running = Math.max(10, Math.round(range / T.speed));
    // Where the salvo meets the target's way: ahead of her by her speed over the run.
    const ax = target.x, ay = target.y + (target.kind === 'mv' ? CONVOY.convoy.speed * running : 0);
    const escort = target.kind === 'dd';
    const aims: number[] = [];
    for (let k = 0; k < n; k++) aims.push(target.id);
    // (a smart night: fired through the periscope in the dark, a salvo is a poorer one, scopeSight)
    const aim = this.smart && (b.dive !== 'surfaced' || b.keel > 0) ? this.scopeSight() : 1;
    this.torps.push({ by: b.u.id, at: this.sec + running, aims, escort, x: ax, y: ay, ...(aim < 1 ? { aim } : {}) });
    this.tally.salvoes++;
    this.noteContact('torpedo');
    // (with the salvo's running time: the screens hold their slow-down until its torpedoes are home)
    if (!this.attackSaid) { this.attackSaid = true; this.events.push({ t: this.sec, what: 'sea:attack', text: 'The convoy is under attack.', extra: { by: b.u.id, running } }); }
    // (a salvo is the whole of one: fewer said by their number, one torpedo never a salvo, the playtester's repro-extra-2
    // and the UI director's round 7 W4)
    const fires = n >= B.salvo ? 'fires a salvo' : n === 1 ? 'fires a single torpedo' : `fires ${countWords(n)} torpedoes`;
    // (which tubes, a look: the four forward; the one aft where she fires a single torpedo at a ship abaft her beam)
    const tube = n === 1 && Math.abs(turn(b.u.face, bearing(b.u.x, b.u.y, ax, ay))) > Math.PI / 2 ? 'stern' : 'bow';
    b.sent = false; b.wait = false;
    this.say('sea:torpedo', b.u, `${b.u.name} ${fires} at ${escort ? target.name : 'the convoy'}.`, {
      target: target.id, x: Math.round(ax), y: Math.round(ay), running, fish: n, spread: 10, wakeless: CONVOY.wakeless.includes(b.nat), tube,
      // (fired below the surface on her way up to it: dived, as her keel is)
      dive: b.dive === 'surfaced' && b.keel > 0 ? 'periscope' : b.dive,
    }, 'torpedo_launch');
    b.doing = 'away';
    b.until = this.sec + 600;
    // (her commander's attack order ends with the salvo, and his boat is her captain's again: said so, since dived she then
    // comes up by her captain's own rule, which nothing on the page had said, the playtester's night0-5. On the page only)
    if (b.order === 'attack' || b.order === 'under') {
      const dived = b.dive !== 'surfaced' || b.keel > 0;
      this.say('sea:order', b.u, `${b.u.name} has fired, and her attack order with it: she turns away to reload${dived ? ', and her captain brings her up once no escort holds her and none is in her sight' : ''}.`, { ok: true, do: 'fired' });
    }
    b.order = b.order === 'attack' || b.order === 'under' ? null : b.order;
  }

  private landTorps(): void {
    if (!this.torps.length) return;
    const now = this.sec, due = this.torps.filter((t) => t.at <= now);
    if (!due.length) return;
    this.torps = this.torps.filter((t) => t.at > now);
    for (const t of due) {
      const by = this.byId.get(t.by)!;
      const struck = new Set<number>();
      for (let k = 0; k < t.aims.length; k++) {
        if (t.escort) {
          const e = this.escortOf.get(t.aims[k]);
          if (!e || e.doing === 'lost' || struck.has(e.u.id) || !this.rng.chance(T.escortHit * (t.aim ?? 1))) continue;
          struck.add(e.u.id);
          this.tally.hits++;
          this.say('sea:torpedoHit', e.u, `A torpedo hits ${e.u.name}.`, { from: t.by }, 'torpedo_hit', 'att');
          if (this.rng.chance(T.escortSinks)) this.escortShipLost(e, 'torpedo');
          else { e.harm = Math.max(e.harm, 0.6); this.say('sea:burning', e.u, `${e.u.name} is hit and falls out, burning.`, { cls: 'dd', fleet: e.fleet, hull: 0.4, limp: { course: Math.PI, speed: 2 } }); }
          continue;
        }
        // Into the columns: each fish that runs true takes any ship within its reach of the aim.
        if (!this.rng.chance(T.hit * (t.aim ?? 1))) continue;
        const near = this.merchants.filter((m) => !m.lost && !struck.has(m.u.id) && dist(m.u.x, m.u.y, t.x, t.y + (k - (t.aims.length - 1) / 2) * 120) <= T.column);
        if (!near.length) continue;
        near.sort((a, b2) => dist(a.u.x, a.u.y, t.x, t.y) - dist(b2.u.x, b2.u.y, t.x, t.y) || a.u.id - b2.u.id);
        const m = near[0];
        struck.add(m.u.id);
        this.tally.hits++;
        this.merchantLost(m, t.by);
      }
      void by;
    }
  }

  private merchantLost(m: Merchant, by: number): void {
    // (a smart night: a ship torpedoed by a boat no escort holds tells the screen where she came from, by the ship's place in her column)
    if (this.wit.def && !this.known.def.has(by)) { if (m.dy > this.halfL * 0.4) this.metAhead++; else this.metElse += 0.5; }
    m.lost = true;
    this.outerCols = null;
    this.counts.mv++;
    this.say('sea:torpedoHit', m.u, `A torpedo hits ${m.u.name}.`, { from: by }, 'torpedo_hit', 'att');
    // (her crew leave her at once, as the scene reads it: out of the fight from the hit, her wreck there for her men)
    this.say('sea:abandon', m.u, '', { ship: 1 }, undefined, 'def');
    const how = ['settle', 'break', 'burn', 'capsize'][Math.floor(mix(this.ticket.seed ^ (m.u.id * 104729)) * 4)];
    const u = m.u;
    u.state = 'gone';
    u.figures = 0; u.str = 0;
    u.extra.ships = 0; u.extra.sunk = 1; u.extra.gun = undefined;
    u.speed = 0;
    const at = this.sec + 60 + Math.round(mix(m.u.id * 31 + this.ticket.seed) * 240);
    this.later.push({ words: true, at, run: () => this.say('sea:sunk', u, `${u.name} goes down.`, { cls: 'mv', how, ship: 1 }, 'ship_sinking', 'def') });
    this.later.push({ words: true, at: at - 30, run: () => this.say('sea:men', u, '', { ship: 1, men: CONVOY.crew.mv, dead: Math.round(CONVOY.crew.mv * mix(u.id * 13 + 7) * 0.6) }, undefined, 'def') });
  }

  // ---- The escorts ------------------------------------------------------------------------------------------------

  /** Whether the staff commands this piece: its side is the computer's, or it is an ally's under the player's side (he commands only his own, ruling 241 Q4). */
  private staffRuns(u: ConvoyUnit): boolean { return this.ai[u.side] || (this.ticket.place.mine !== undefined && u.nat !== this.ticket.place.mine); }

  private awayCount(): number { let n = 0; for (const e of this.escorts) if (e.doing !== 'screen' && e.doing !== 'lost') n++; return n; }

  private escortHelm(e: Escort, dt: number, checking: boolean): void {
    const u = e.u, now = this.sec;
    const groupsKit = e.kit.groups;
    let goX = this.cx + e.sx, goY = this.cy + e.sy, speed = E.screen;
    const target = e.holds >= 0 ? this.boatOf.get(e.holds) : undefined;
    if (target && (target.doing === 'lost' || target.doing === 'left')) this.drop(e, 'ended');
    const huntCap = this.huntCapOf(e);
    // Sent after a boat she does not hold: her datum follows the boat while another of the side holds her.
    if (e.chase >= 0 && e.holds < 0 && this.known.def.has(e.chase)) { const k = this.boatOf.get(e.chase)!; e.dx = k.u.x; e.dy = k.u.y; e.seenAt = now; }
    switch (e.doing) {
      case 'screen': {
        const off = Math.sin(now / 240 + u.id) * 400;
        goX += off; goY += Math.cos(now / 300 + u.id) * 200;
        const want = dist(u.x, u.y, goX, goY);
        speed = clamp(CONVOY.convoy.speed + want / 60, 0, E.top);
        // (a smart night: the player's own escorts hunt by their side's plan too, as the staff's do, wantsHunt)
        if (this.wit.def) { if (e.holds >= 0 && this.wantsHunt(e)) this.beginHunt(e); }
        else if (this.staffRuns(u) && e.holds >= 0 && (this.awayCount() < Math.ceil(E.keepAway * this.escorts.length) || e.u.extra.ships > 1)) this.beginHunt(e);
        break;
      }
      case 'run': {
        const b = target;
        if (!b) {
          // (sent after a boat she does not hold: at full speed to where her side last knew the boat, then search there)
          goX = e.dx; goY = e.dy; speed = E.top;
          if (dist(u.x, u.y, goX, goY) < 600) { e.doing = 'search'; e.seenAt = now; }
          if (now - e.huntFrom > huntCap) this.goBack(e, true);
          break;
        }
        goX = e.echo && e.echo.kind !== 'asdic' && b.dive === 'surfaced' ? b.u.x : e.dx; goY = e.echo && e.echo.kind !== 'asdic' && b.dive === 'surfaced' ? b.u.y : e.dy;
        speed = E.top;
        const d = dist(u.x, u.y, goX, goY);
        if ((b.doing === 'up' || b.doing === 'gun') && this.atSurface(b) && !b.abandoned && d <= E.ram && checking && this.staffRuns(u) && b.struck < 0 && this.rng.chance(S.ramShare)) { this.ram(e, b); break; }
        if (b.dive !== 'surfaced' && d < 600) { e.doing = 'search'; e.seenAt = now; }
        if (now - e.huntFrom > huntCap) this.goBack(e, true);
        break;
      }
      case 'search': {
        // Round the datum, widening, at the speed the sonar can hear at.
        const r = 300 + Math.min(1500, (now - e.seenAt) * 2);
        const a = now / 90 + u.id;
        goX = e.dx + Math.sin(a) * r; goY = e.dy + Math.cos(a) * r;
        speed = E.hunt;
        if (e.holds >= 0 && e.echo?.kind === 'asdic') e.doing = 'attack';
        else if (target && target.dive === 'surfaced' && e.echo && e.echo.kind !== 'asdic') e.doing = 'run';
        if (now - e.seenAt > E.lostFor || now - e.huntFrom > huntCap) this.goBack(e, true);
        break;
      }
      case 'attack': {
        const b = target;
        if (!b || !e.echo) { e.doing = 'search'; break; }
        goX = b.u.x; goY = b.u.y; speed = E.hunt;
        const d = dist(u.x, u.y, b.u.x, b.u.y);
        if (b.dive === 'surfaced') { e.doing = 'run'; break; }
        if (e.kit.hedgehog && d <= E.ahead && d > 120) this.chargeAhead(e, b);
        else if (d <= 60) this.chargePattern(e, b);
        if (now - e.huntFrom > huntCap) this.goBack(e, true);
        break;
      }
      case 'open': {
        goX = u.x + Math.sin(u.face) * 500; goY = u.y + Math.cos(u.face) * 500;
        speed = E.hunt;
        if (dist(u.x, u.y, e.dx, e.dy) >= e.openTo) e.doing = e.holds >= 0 && e.echo?.kind === 'asdic' ? 'attack' : 'search';
        if (now - e.huntFrom > huntCap) this.goBack(e, true);
        break;
      }
      case 'back': {
        speed = E.top;
        if (dist(u.x, u.y, goX, goY) < 400) { e.doing = 'screen'; e.order = null; }
        break;
      }
      case 'rescue': {
        goX = e.tx; goY = e.ty; speed = dist(u.x, u.y, goX, goY) < 300 ? 0 : E.top;
        if (speed === 0 && now >= e.until) this.goBack(e);
        break;
      }
      case 'move': {
        goX = e.tx; goY = e.ty; speed = E.top;
        if (dist(u.x, u.y, goX, goY) < 300) { e.dx = e.tx; e.dy = e.ty; e.doing = 'search'; e.seenAt = now; e.huntFrom = now; }
        break;
      }
      default:
        break;
    }
    // (a smart night: a hunt of her own with nothing held ends where it has taken her too far from her station for her side's plan)
    if (this.wit.def && e.order === null && HUNTING.has(e.doing) && e.holds < 0 && dist(u.x, u.y, this.cx + e.sx, this.cy + e.sy) > LEASH[this.plans.screen]) this.goBack(e, true);
    if (e.harm >= 0.6) speed = Math.min(speed, 3);
    this.steer(u, goX, goY, speed, dt);
  }

  private beginHunt(e: Escort, by: 'staff' | 'order' = 'staff'): void {
    const b = this.boatOf.get(e.holds);
    if (!b) return;
    // (to the datum at full speed where she is on the surface or the datum is far, and searches from there; held by
    // sonar, she works the contact at once: m22, a hunt sent from far off no longer creeps the whole way at E.hunt)
    e.doing = e.echo?.kind !== 'asdic' && (b.dive === 'surfaced' || dist(e.u.x, e.u.y, b.u.x, b.u.y) >= 600) ? 'run' : 'search';
    e.huntFrom = this.sec;
    e.seenAt = this.sec;
    e.dx = b.u.x; e.dy = b.u.y;
    e.attacks = 0;
    e.prey = b.u.id;
    this.tally.hunts++;
    // A group trained to hunt sends a second ship to work the contact with the first (escortgroups): the creeping attack.
    // (a smart night: so does a screen that hunts to the kill, trained for it or not, and the player's own as the staff's)
    const pair = this.wit.def ? e.kit.groups || this.plans.screen === 'hard' : e.kit.groups && this.staffRuns(e.u);
    let with2: Escort | undefined;
    if (by === 'staff' && pair) {
      const mate = this.escorts.filter((o) => o !== e && o.doing === 'screen' && (o.kit.groups || (this.wit.def && this.plans.screen === 'hard')) && o.holds < 0 && this.sec >= o.stay)
        .sort((a, c) => dist(a.u.x, a.u.y, b.u.x, b.u.y) - dist(c.u.x, c.u.y, b.u.x, b.u.y) || a.u.id - c.u.id)[0];
      if (mate && this.awayCount() < (this.wit.def ? this.mostAway() : Math.ceil(E.keepAway * this.escorts.length))) {
        mate.holds = b.u.id; mate.echo = e.echo ? { ...e.echo } : null; mate.prey = b.u.id; mate.doing = 'search'; mate.huntFrom = this.sec; mate.seenAt = this.sec; mate.dx = b.u.x; mate.dy = b.u.y; mate.attacks = 0;
        with2 = mate;
      }
    }
    // (a smart night: the player's own escort that leaves the screen by her side's plan says so, on his page)
    if (this.wit.def && by === 'staff' && !this.staffRuns(e.u)) {
      const who = with2 && !this.staffRuns(with2.u) ? [e.u, with2.u] : [e.u];
      this.say('sea:order', e.u, `${namesOf(who.map((w) => w.name))} ${who.length === 1 ? 'leaves' : 'leave'} the screen to hunt ${b.u.name}.`, { ok: true, do: 'hunt', own: true, units: who.map((w) => w.id), target: b.u.id }, undefined, 'def');
    }
  }

  private goBack(e: Escort, gaveUp = false): void {
    // (an escort her commander sent to hunt or search that gives it up says so, m9: the staff's own go back unsaid)
    // (a smart night: so does the player's own escort that gives up a hunt she began by her side's plan)
    const own = this.wit.def && e.order === null && e.prey >= 0 && HUNTING.has(e.doing) && !this.staffRuns(e.u);
    if (gaveUp && (e.order === 'hunt' || e.order === 'move' || own)) {
      const prey = e.order === 'hunt' || own ? this.boatOf.get(e.prey >= 0 ? e.prey : e.chase) : undefined;
      this.say('sea:order', e.u, prey ? `${e.u.name} gives up the hunt for ${prey.u.name} and goes back to the convoy.` : `${e.u.name} has found nothing there and goes back to the convoy.`, { ok: true, do: 'back', units: [e.u.id] }, undefined, 'def');
    }
    if (e.holds >= 0) this.drop(e, 'left');
    e.doing = 'back';
    e.order = null;
    e.chase = -1;
    e.prey = -1;
  }

  /** The escorts hunting a boat now (a group where two or more work her, or one piece of several ships). */
  private huntersOf(b: Boat): Escort[] { return this.escorts.filter((e) => e.holds === b.u.id && e.doing !== 'lost' && e.doing !== 'screen' && e.doing !== 'back'); }

  private chargePattern(e: Escort, b: Boat): void {
    const group = this.huntersOf(b).length >= 2 || e.u.extra.ships > 1;
    const set = Math.max(15, Math.round(b.keel + (mix(this.sec * 7 + e.u.id) - 0.5) * 30));
    const sinking = Math.round((set / 3) * 10) / 10;
    const x = Math.round(b.u.x), y = Math.round(b.u.y);
    this.say('sea:depthCharge', e.u, `${e.u.name} drops a pattern of ${countWords(E.pattern)} on ${b.u.name}.`, { on: b.u.id, x, y, n: E.pattern, set, sinking, spread: E.spread, kind: 'pattern' }, 'depth_charge', 'def', x, y);
    this.zones.push({ id: ++this.zoneId, kind: 'pattern', x, y, r: E.spread / 2, until: this.sec + sinking + 30, side: 'def', unit: e.u.id });
    this.bursts.push({ at: this.sec + Math.ceil(sinking), by: e.u.id, on: b.u.id, x, y, ahead: false, group, kit: e.kit });
    this.attacked(e);
  }

  private chargeAhead(e: Escort, b: Boat): void {
    const group = this.huntersOf(b).length >= 2 || e.u.extra.ships > 1;
    const x = Math.round(b.u.x), y = Math.round(b.u.y);
    const sinking = Math.round((8 + b.keel / 7) * 10) / 10;
    this.say('sea:depthCharge', e.u, `${e.u.name} fires its ahead-throwers at ${b.u.name}.`, { on: b.u.id, x, y, n: 24, set: Math.round(b.keel), sinking, spread: 40, kind: 'ahead' }, 'ahead_thrower', 'def', x, y);
    this.bursts.push({ at: this.sec + Math.ceil(sinking), by: e.u.id, on: b.u.id, x, y, ahead: true, group, kit: e.kit });
    this.attacked(e);
  }

  private attacked(e: Escort): void {
    e.attacks++;
    this.tally.attacks++;
    e.doing = 'open';
    e.dx = e.u.x; e.dy = e.u.y;
    e.openTo = E.open;
    if (e.echo) e.u.extra.huntPhase = 'open';
  }

  private burstCharges(): void {
    if (!this.bursts.length) return;
    const now = this.sec, due = this.bursts.filter((x) => x.at <= now);
    if (!due.length) return;
    this.bursts = this.bursts.filter((x) => x.at > now);
    for (const x of due) {
      const b = this.boatOf.get(x.on);
      if (!b || b.doing === 'lost' || b.doing === 'left') continue;
      // (a boat already blown to the surface is out of the pattern set for her below: one boat is forced up once)
      if (b.doing === 'up' || b.doing === 'gun') continue;
      // A boat that has run out of the pattern's reach since it was laid is missed.
      if (dist(b.u.x, b.u.y, x.x, x.y) > E.spread + 60) continue;
      const kit: ConvoyKit = x.ahead ? x.kit : { ...x.kit, hedgehog: false };
      const p = attackKills(kit, x.group);
      const u = this.rng.next();
      if (u < p) {
        this.say('sea:depthChargeHit', b.u, `${b.u.name} is hit hard.`, { from: x.by, harm: 1, keel: Math.round(b.keel) }, undefined, 'def');
        if (this.rng.chance(H.forced)) this.forcedUp(b, true, x.by);
        else this.boatLost(b, 'crushed', x.by);
      } else if (!x.ahead && u < p + H.hurt) {
        b.harm += H.harm;
        this.say('sea:depthChargeHit', b.u, `${b.u.name} is damaged.`, { from: x.by, harm: Math.round(H.harm * 100) / 100, keel: Math.round(b.keel) }, undefined, 'def');
        if (b.harm >= 1) this.forcedUp(b, false, x.by);
      }
    }
  }

  /**
   * Forced to the surface: doomed (her crew will give her up), or hurt and trying to make good her damage. Her keel
   * takes a while to come up (RISE): her crew give her up, abandon her and take to the water only once she is there.
   */
  private forcedUp(b: Boat, doomed: boolean, by: number): void {
    if (b.doing === 'up' || b.doing === 'gun') return;
    this.tally.forcedUp++;
    b.doing = 'up';
    b.doomed = doomed;
    this.setDive(b, 'surfaced', 'forced');
    b.repairAt = doomed ? Infinity : this.sec + S.repair;
    b.u.act = 'idle';
    const near = this.nearestEscort(b.u.x, b.u.y);
    const close = near ? dist(near.u.x, near.u.y, b.u.x, b.u.y) : Infinity;
    if (!doomed) return;
    const rise = Math.ceil(b.keel / RISE);
    // Her crew's call: fight with the deck gun while she floats, strike to an escort (subSurrender), or abandon her.
    if (this.ticket.place.surrender && near && close <= 1500 && this.rng.chance(S.strike)) {
      b.struck = near.u.id;
      const to = near.u.id;
      this.later.push({ at: this.sec + rise, run: () => { if (b.doing === 'lost' || b.doing === 'left') return; this.crewLeave(b); this.say('sea:surrender', b.u, `${b.u.name}'s crew give her up.`, { ship: 1, how: 'scuttle', by: to }, undefined, 'att'); } });
    } else if (near && close <= S.gunAt && this.rng.chance(S.fight)) {
      b.doing = 'gun'; b.gunOn = near.u.id;
    }
    const [lo, hi] = S.scuttleIn;
    b.scuttleAt = this.sec + rise + lo + Math.round(this.rng.range(0, hi - lo));
    const at = b.scuttleAt;
    this.later.push({ at: at - 50, run: () => { if (b.doing === 'lost' || b.doing === 'left') return; this.say('sea:abandon', b.u, `${b.u.name}'s crew abandon her.`, { ship: 1 }, undefined, 'att'); this.crewLeave(b); } });
    this.later.push({ at: at - 45, run: () => { if (b.doing === 'lost' || b.doing === 'left') return; this.say('sea:men', b.u, '', { ship: 1, men: CONVOY.crew.ss, dead: Math.round(CONVOY.crew.ss * mix(b.u.id * 17 + this.ticket.seed) * 0.4) }, undefined, 'att'); } });
    this.later.push({ at, run: () => { if (b.doing === 'lost' || b.doing === 'left') return; this.boatLost(b, b.struck >= 0 && this.boarded(b) && this.rng.chance(S.taken) ? 'captured' : 'scuttled', by); } });
  }

  /**
   * Her crew leave her (abandoned, or given up): she is out of the fight from that moment, as the scene reads it: no
   * ship of her fighting, her gun silent and no one's target. She is sunk (sunk 1) only when she goes down (boatLost).
   */
  private crewLeave(b: Boat): void {
    b.abandoned = true;
    b.gunOn = -1;
    b.doing = 'up';
    const u = b.u;
    u.extra.ships = 0; u.figures = 0; u.str = 0; u.extra.gun = undefined;
    // (no one's target from that moment: a gun laid on her stops with her crew, not at its own next 10 s look)
    for (const p of [...this.escorts.map((e) => e.u), ...this.merchants.map((m) => m.u)]) if (p.extra.gun === u.id) p.extra.gun = undefined;
  }

  /** A struck boat is taken where an escort lies within boarding distance of her as she would have gone down. */
  private boarded(b: Boat): boolean {
    const e = this.escortOf.get(b.struck);
    return !!e && e.doing !== 'lost' && dist(e.u.x, e.u.y, b.u.x, b.u.y) <= S.board;
  }

  private ram(e: Escort, b: Boat): void {
    e.harm = Math.max(e.harm, 0.3);
    this.say('sea:burning', e.u, `${e.u.name} rams ${b.u.name}.`, { cls: 'dd', fleet: e.fleet, hull: 0.7 }, undefined, 'def');
    this.boatLost(b, 'rammed', e.u.id);
  }

  private boatLost(b: Boat, how: 'crushed' | 'scuttled' | 'shelled' | 'rammed' | 'captured', by: number): void {
    if (b.doing === 'lost') return;
    b.doing = 'lost';
    this.lastOut = 'sunk';
    this.counts.ss[b.fleet] = (this.counts.ss[b.fleet] ?? 0) + 1;
    this.tally[how]++;
    if (b.kept && how !== 'crushed') this.tally.keptLost++;
    const u = b.u;
    u.state = 'gone'; u.figures = 0; u.str = 0; u.speed = 0; u.act = 'down';
    u.extra.ships = 0; u.extra.sunk = 1; u.extra.gun = undefined;
    this.dropContacts(u.id);
    const x = Math.round(u.x), y = Math.round(u.y);
    if (how === 'captured') {
      this.say('sea:surrender', u, `${u.name} is taken.`, { ship: 1, how: 'captured', by: b.struck }, undefined, 'att');
      return;
    }
    const words = how === 'crushed' ? `${u.name} is destroyed.` : how === 'scuttled' ? `${u.name} is scuttled by her crew.` : how === 'shelled' ? `${u.name} goes down under gunfire.` : `${u.name} is rammed and sunk.`;
    this.say('sea:sunk', u, words, { cls: 'ss', fleet: b.fleet, how, ship: 1, from: by }, 'ship_sinking', 'att', x, y);
    this.zones.push({ id: ++this.zoneId, kind: 'oil', x, y, r: 200, until: this.sec + 1800, side: 'att', unit: u.id });
    if (how === 'crushed') this.say('sea:oil', u, '', { r: 200, until: this.sec + 1800 }, undefined, 'att', x, y);
  }

  private escortShipLost(e: Escort, why: 'torpedo' | 'gun'): void {
    this.counts.dd[e.fleet] = (this.counts.dd[e.fleet] ?? 0) + 1;
    const u = e.u;
    u.extra.ships = Math.max(0, (u.extra.ships as number) - 1);
    u.extra.sunk = (u.extra.sunk as number) + 1;
    u.figures = u.extra.ships as number;
    u.str = u.figures / Math.max(1, u.figures0);
    this.say('sea:sunk', u, why === 'torpedo' ? `${u.name} is torpedoed and sinks.` : `${u.name} sinks under the boat's gunfire.`, { cls: 'dd', fleet: e.fleet, how: why === 'torpedo' ? 'break' : 'shelled', ship: u.extra.sunk }, 'ship_sinking', 'att');
    if (u.figures === 0) {
      e.doing = 'lost';
      if (e.holds >= 0) this.drop(e, 'ended');
      u.state = 'gone'; u.speed = 0;
    } else {
      e.harm = 0;
    }
  }

  // ---- Guns ---------------------------------------------------------------------------------------------------------

  private guns(): void {
    // A boat on the surface fighting with her deck gun, or ordered to: on the surface, keel and all, and her crew aboard.
    for (const b of this.boats) {
      if (b.doing === 'lost' || b.doing === 'left' || b.doing === 'out') continue;
      if (!this.atSurface(b) || b.abandoned) { b.u.extra.gun = undefined; continue; }
      // (a smart night: forced up, her crew man the gun and fight whatever lies within its reach while they are aboard,
      // the nearest escort first; and no gun opens fire before they have had time to get to it, S.manIn)
      if (this.smart && (b.doing === 'up' || b.doing === 'gun') && b.struck < 0) { const g = this.gunTarget(b); if (g) { b.doing = 'gun'; b.gunOn = g.id; } }
      if (this.smart && this.sec - b.surfAt < S.manIn) { b.u.extra.gun = undefined; continue; }
      let on = b.doing === 'gun' ? b.gunOn : b.order === 'gun' ? b.target : -1;
      const t = on >= 0 ? this.byId.get(on) : undefined;
      if (!t || !live(t) || dist(b.u.x, b.u.y, t.x, t.y) > S.gunAt) { b.u.extra.gun = undefined; continue; }
      if (b.u.extra.gun !== t.id) this.say('sea:gun', b.u, this.opens(b.u, t) ? `${b.u.name} opens fire on ${t.name} with her deck gun.` : '', { on: t.id, why: b.doing === 'gun' ? 'fight' : 'attack' }, 'deck_gun', 'att');
      b.u.extra.gun = t.id;
      this.firedAt.set(`${b.u.id}:${t.id}`, this.sec);
      on = t.id;
      if (!this.rng.chance(S.boatHits)) continue;
      this.say('sea:gunHit', t, `A shell from ${b.u.name}'s deck gun hits ${t.name}.`, { n: 1, from: b.u.id }, undefined, 'att');
      if (t.kind === 'dd') {
        const e = this.escortOf.get(t.id)!;
        e.harm += S.boatHarm;
        if (e.harm >= 1) this.escortShipLost(e, 'gun');
      } else if (t.kind === 'mv') {
        const m = this.merchants.find((x) => x.u.id === t.id)!;
        const h = ((m.u.extra.harm as number | undefined) ?? 0) + S.boatHarm;
        m.u.extra.harm = h;
        if (h >= 1 && !m.lost) this.merchantShelled(m, b.u.id);
      }
    }
    // Escorts' guns on a surfaced boat they hold in reach; armed merchants on one the convoy has found.
    for (const e of this.escorts) {
      if (e.doing === 'lost' || e.holds < 0) { e.u.extra.gun = undefined; continue; }
      const b = this.boatOf.get(e.holds)!;
      if (!this.atSurface(b) || b.abandoned || dist(e.u.x, e.u.y, b.u.x, b.u.y) > S.gunAt || b.struck >= 0) { e.u.extra.gun = undefined; continue; }
      if (e.u.extra.gun !== b.u.id) this.say('sea:gun', e.u, this.opens(e.u, b.u) ? `${e.u.name} opens fire on ${b.u.name}.` : '', { on: b.u.id, why: 'attack' }, 'naval_gun', 'def');
      e.u.extra.gun = b.u.id;
      this.firedAt.set(`${e.u.id}:${b.u.id}`, this.sec);
      if (this.rng.chance(S.escortHits)) this.shellBoat(b, e.u.id);
    }
    for (const m of this.merchants) {
      if (m.lost || !m.armed) continue;
      let best: Boat | null = null, bd = 2000;
      for (const id of this.known.def) { const b = this.boatOf.get(id); if (!b || !this.atSurface(b) || b.abandoned || b.doing === 'lost' || b.doing === 'left') continue; const d = dist(m.u.x, m.u.y, b.u.x, b.u.y); if (d < bd) { bd = d; best = b; } }
      if (!best) { m.u.extra.gun = undefined; continue; }
      if (m.u.extra.gun !== best.u.id) this.say('sea:gun', m.u, this.opens(m.u, best.u) ? `${m.u.name}'s gunners open fire.` : '', { on: best.u.id, why: 'defend' }, 'deck_gun', 'def');
      m.u.extra.gun = best.u.id;
      this.firedAt.set(`${m.u.id}:${best.u.id}`, this.sec);
      if (this.rng.chance(S.merchantHits)) this.shellBoat(best, m.u.id);
    }
  }

  /** A smart night: what a boat forced up turns her gun on: the nearest escort afloat within its reach, else the nearest merchant. */
  private gunTarget(b: Boat): ConvoyUnit | null {
    const e = this.nearestEscort(b.u.x, b.u.y);
    if (e && dist(e.u.x, e.u.y, b.u.x, b.u.y) <= S.gunAt) return e.u;
    const m = this.nearestMerchant(b.u.x, b.u.y);
    return m && dist(m.u.x, m.u.y, b.u.x, b.u.y) <= S.gunAt ? m.u : null;
  }

  /** Whether a gun opening fire on a piece is news: not where it fired at her within AGAIN (a boat ducking under its fire and up again). */
  private opens(gun: ConvoyUnit, on: ConvoyUnit): boolean { return this.sec - (this.firedAt.get(`${gun.id}:${on.id}`) ?? -Infinity) > AGAIN; }

  private shellBoat(b: Boat, by: number): void {
    b.harm += S.escortHarm;
    // (a boat on the surface hurt past diving is kept there: no change of depth to say, so the hit says it)
    const kept = b.harm >= 1 && b.harm < 2 && b.doing !== 'up' && b.doing !== 'gun';
    this.say('sea:gunHit', b.u, `A shell hits ${b.u.name}${kept ? ': she cannot dive until the damage is made good' : ''}.`, { n: 1, from: by }, undefined, 'def');
    if (b.harm >= 2) { this.boatLost(b, 'shelled', by); return; }
    if (kept) { this.tally.kept++; b.kept = true; this.forcedUp(b, false, by); }
  }

  private merchantShelled(m: Merchant, by: number): void {
    m.lost = true;
    this.outerCols = null;
    this.counts.mv++;
    const u = m.u;
    this.say('sea:abandon', u, '', { ship: 1 }, undefined, 'def');
    u.state = 'gone'; u.figures = 0; u.str = 0; u.extra.ships = 0; u.extra.sunk = 1; u.speed = 0; u.extra.gun = undefined;
    this.later.push({ words: true, at: this.sec + 120, run: () => this.say('sea:sunk', u, `${u.name} goes down under the boat's gunfire.`, { cls: 'mv', how: 'shelled', ship: 1, from: by }, 'ship_sinking', 'att') });
  }

  // ---- A smart night (ConvoyPlace.smart): both sides fight to a plan ---------------------------------------------

  /** The escorts still afloat. */
  private guard(): number { let n = 0; for (const e of this.escorts) if (e.doing !== 'lost') n++; return n; }

  /** The boats still in the night or still to come up, fit to attack. */
  private packFit(): number { let n = 0; for (const b of this.boats) if (b.doing !== 'left' && b.doing !== 'lost' && b.arrive !== Infinity && b.harm < 0.5) n++; return n; }

  /**
   * How well a captain aims through his periscope tonight, as a share of a salvo's usual chance (a smart night's own
   * rule; judgment, M): a periscope gathers little light, so in the dark a dived salvo is fired half blind, and only
   * under a bright moon in clear weather is it as good as one aimed from the bridge. From SCOPE_LEAST on the darkest
   * night to 1 where an escort's lookouts would see a surfaced boat at SCOPE_VIS. It is what radar costs a pack: driven
   * under, it shoots worse.
   */
  private scopeSight(): number { return clamp(this.ticket.place.light.vis / SCOPE_VIS, SCOPE_LEAST, 1); }

  /** How far a point lies outside the convoy's box of columns (0 inside it). */
  private offBox(x: number, y: number): number {
    const dx = Math.max(0, Math.abs(x - this.cx) - this.halfW), dy = Math.max(0, Math.abs(y - this.cy) - this.halfL);
    return Math.sqrt(dx * dx + dy * dy);
  }

  /**
   * How far outside the convoy's box the screen finds a boat on the surface, as the pack reckons it: the ring's
   * stations and its radar's reach once the pack has learnt of it (hold), else a lookout's sight on this night.
   */
  private screenReach(): number { return E.station + (this.radarKnown ? E.radar + 500 : this.ticket.place.light.vis * 1.2 + 300); }

  /**
   * Whether her captain, left to his own call, attacks submerged: where the pack's plan says so; by his own, once the
   * pack has learnt that the escorts find boats on the surface from afar (radar). Until then he goes in on the surface,
   * where he aims best (scopeSight) and is fastest; measured over the practice nights, going under for a bright moon
   * alone cost the pack ships.
   */
  private goesUnder(b: Boat): boolean {
    void b;
    const d = this.plans.depth;
    return d === 'under' || (d === 'captain' && this.radarKnown);
  }

  /**
   * Where a boat waits for the pack, or runs to while her tubes are loaded: on the surface out of the screen's reach.
   * One that will go in submerged waits ahead of the convoy, across the track of the columns on her side; one that
   * will go in on the surface waits off its bow, on her side.
   */
  private gatherAt(b: Boat, reach: number): [number, number] {
    const front = this.cy + this.halfL;
    if (this.goesUnder(b)) {
      // (not yet ahead of the convoy: up its side first, outside the screen's reach, never across its front)
      const y = front + reach + 300;
      if (b.u.y < y - 400) return [this.cx + b.side * (this.halfW + reach + 400), y + 600];
      return [this.cx + b.side * (this.halfW * 0.45 + b.ahead * 1300), y];
    }
    return [this.cx + b.side * (this.halfW + reach + 400), front + reach * 0.5 + b.ahead * 1500];
  }

  /** Where to steer to meet a place that steams with the convoy, at a speed: the place led by the convoy's way over her run to it. */
  private lead(u: ConvoyUnit, x: number, y: number, speed: number): [number, number, number] {
    const v = CONVOY.convoy.speed, dx = x - u.x, dy = y - u.y;
    const a = speed * speed - v * v;
    if (a <= 1e-6) return [x, y + 1000, speed];
    const t = (dy * v + Math.sqrt(dy * dy * v * v + a * (dx * dx + dy * dy))) / a;
    return [x, y + v * Math.min(t, 3600), speed];
  }

  /**
   * A boat closing by her captain's own on a smart night. Held by the pack's plan ('together' until the gathered boats are sent in, 'hold'
   * until the word) she makes for her waiting place and keeps it. Sent in, a captain who attacks submerged runs on the
   * surface round the screen's reach to a place ahead of the convoy, with a whole salvo loaded (or all she has left),
   * dives there and lets the columns come down on her: dived she listens for the escorts' screws and edges away from the nearest as she closes, fires from periscope
   * depth, and never comes up inside the screen's reach. One who attacks on the surface picks the side of the convoy
   * the pack has seen fewest escorts on, and goes in as on any other night ('surface': boatHelm's own way).
   * Null: she is no longer closing (gone deep, turned away, fired, or spent).
   */
  private closeOwn(b: Boat, heard: number, up: boolean): [number, number, number] | 'surface' | null {
    const u = b.u, now = this.sec;
    if (b.tubes === 0 && b.load === 0) { this.leave(b, 'spent'); return null; }
    const under = this.goesUnder(b);
    if (under && b.tubes < Math.min(B.salvo, b.tubes + b.load)) { b.doing = 'away'; b.wait = false; b.until = Math.min(b.until, now); return null; }
    if (b.dive !== 'surfaced') { const hunt = this.hunted(b); if (hunt) { b.wait = false; this.goDeep(b, hunt); return null; } }
    const holds = this.plans.pack !== 'will' && !b.sent;
    if (!holds && !under) { b.wait = false; this.pickSide(b); return 'surface'; }
    const reach = this.screenReach(), off = this.offBox(u.x, u.y);
    const [gx, gy] = this.gatherAt(b, reach);
    const away = dist(u.x, u.y, gx, gy);
    // (a rise held for her look round is hers to take or leave from here: the page says nothing of it)
    b.rise = null;
    if (b.dive !== 'surfaced') {
      const across = this.acrossTrack(b);
      if (!holds && across.reach) {
        // Sent in and dived: across the track of the ship she can reach soonest, edging away from the nearest screws she hears.
        b.wait = false;
        let x = across.x, y = across.y;
        const near = this.nearestEscort(u.x, u.y);
        if (near && near.holds !== u.id) {
          const d = dist(near.u.x, near.u.y, u.x, u.y);
          if (d < HEARS) {
            // (to the side of her course the escort is not on, the harder the nearer it is)
            const hx = x - u.x, hy = y - u.y, h = Math.max(1, Math.sqrt(hx * hx + hy * hy));
            const side = (near.u.x - u.x) * (hy / h) - (near.u.y - u.y) * (hx / h) >= 0 ? -1 : 1;
            const push = EDGE * (1 - d / HEARS);
            x += (hy / h) * side * push; y += (-hx / h) * side * push;
          }
        }
        if (off <= B.fireAt + 300 && b.tubes > 0 && this.atScope(b)) {
          const m = this.targetFor(b);
          if (m && dist(u.x, u.y, m.x, m.y) <= B.fireAt) { this.fire(b, m); return null; }
        }
        return [x, y, B.dived];
      }
      // Dived and held back, or unable to get in from here: out of the screen's reach below, and up there to run round on the surface.
      if (off > reach) { if (this.free(b, heard)) this.setDive(b, 'surfaced', 'attack'); return this.lead(u, gx, gy, B.dived); }
      b.wait = false;
      return [u.x + b.side * 1000, u.y + (u.y > this.cy ? 600 : -600), B.dived];
    }
    // On the surface: to her place out of the screen's reach.
    const there = away < 1500 && off > reach - 300;
    if (holds) {
      b.wait = there;
      if (there && this.waitFrom < 0) this.waitFrom = now;
      return this.lead(u, gx, gy, up ? (away > 2500 ? B.surfaced : B.cruise) : B.dived);
    }
    b.wait = false;
    // (sent in: down at her place ahead of the convoy; or at once where she is inside the screen's reach and can get in from there)
    if ((there && u.y >= this.cy + this.halfL + reach) || (off < reach - 300 && this.acrossTrack(b).reach)) { this.setDive(b, 'periscope', 'attack'); return [gx, gy, B.dived]; }
    return this.lead(u, gx, gy, up ? (away > 2500 ? B.surfaced : B.cruise) : B.dived);
  }

  /**
   * A captain going in on the surface looks, every PICK seconds while he is still far off, at which side of the convoy
   * and how far along it to go in: where the escorts the pack has in sight leave most room, and not so far round that
   * the run costs more than the room is worth.
   */
  private pickSide(b: Boat): void {
    const now = this.sec;
    if (now < b.pickAt) return;
    b.pickAt = now + PICK;
    const seen: ConvoyUnit[] = [];
    for (const id of this.known.att) { const e = this.byId.get(id); if (e && e.kind === 'dd' && live(e)) seen.push(e); }
    if (!seen.length) return;
    const u = b.u, side0 = b.side, ahead0 = b.ahead;
    const [x0, y0] = this.station(b);
    if (dist(u.x, u.y, x0, y0) < 2500) return;
    let best = -Infinity, bs = side0, ba = ahead0;
    for (const side of [side0, -side0]) for (const ahead of [ahead0, -0.6, 0, 0.6]) {
      b.side = side; b.ahead = ahead;
      const [x, y] = this.station(b);
      let clear = 5000;
      for (const e of seen) { const d = dist(e.x, e.y, x, y); if (d < clear) clear = d; }
      const score = clear - dist(u.x, u.y, x, y) * 0.12 + (side === side0 && ahead === ahead0 ? 400 : 0);
      if (score > best + 1e-6) { best = score; bs = side; ba = ahead; }
    }
    b.side = bs; b.ahead = ba;
  }

  /** The most escorts her side's plan lets away from the screen at once. */
  private mostAway(): number { return Math.ceil(AWAY[this.plans.screen] * this.guard()); }

  /** How long a hunt runs before she gives it up for the screen: the close escort's or the trained group's, and on a smart night her side's plan's for a hunt of her own. */
  private huntCapOf(e: Escort): number {
    const cap = e.kit.groups ? E.groupFor : E.huntFor;
    if (!this.wit.def || e.order !== null) return cap;
    return this.plans.screen === 'close' ? Math.min(cap, CLOSE_FOR) : this.plans.screen === 'hard' && !e.kit.groups ? cap * 2 : cap;
  }

  /**
   * Whether an escort on the screen that holds a boat leaves it to hunt her, by her side's plan (the staff's escorts
   * and the player's own alike): not while she keeps a station she was ordered back to; a screen kept close only for a
   * boat near its ring. A boat within NEAR of the convoy's edge, or ahead of it in the path of its columns, will have
   * her shot unless she is put down, and the escort that holds her goes for her whoever else is away, up to AWAY_NEAR
   * of the screen. Farther out, one escort hunts a boat (two where the
   * group is trained for it or the screen hunts to the kill), while fewer are away than the plan lets go. So too for a
   * boat she does not hold, whose periscope she has seen (scopeSeen).
   */
  private wantsHunt(e: Escort, b: Boat | undefined = this.boatOf.get(e.holds)): boolean {
    if (!b || this.sec < e.stay) return false;
    const plan = this.plans.screen, away = this.awayCount();
    const off = this.offBox(b.u.x, b.u.y);
    // (unless her screen hunts to the kill: not a boat under and left ASTERN of the convoy. Dived she cannot catch it
    // up, and on the surface she would be seen coming: the convoy's safe passage is the job)
    if (plan !== 'hard' && !e.kit.groups && b.dive !== 'surfaced' && b.u.y < this.cy - this.halfL - ASTERN) return false;
    // (so does one that holds a boat ahead of the convoy, in the path of its columns: left alone she will have her shot)
    const front = this.cy + this.halfL;
    const inPath = b.u.y > front && b.u.y - front < PATH && Math.abs(b.u.x - this.cx) < this.halfW + B.fireAt;
    if (off <= NEAR || inPath) return e.u.extra.ships > 1 || away < Math.max(this.mostAway(), Math.ceil(AWAY_NEAR * this.guard()));
    if (plan === 'close' && off > E.station + CLOSE_OUT) return false;
    let on = 0;
    for (const o of this.escorts) if (o !== e && o.doing !== 'lost' && HUNTING.has(o.doing) && (o.prey === b.u.id || o.chase === b.u.id)) on++;
    if (on >= (plan === 'hard' || e.kit.groups ? 2 : 1)) return false;
    return e.u.extra.ships > 1 || away < this.mostAway();
  }

  /** The boats in the order an escort looks for them: on a hunt, the boat it is after first. */
  private quarryFirst(e: Escort): Boat[] {
    const id = HUNTING.has(e.doing) ? (e.prey >= 0 ? e.prey : e.chase) : -1;
    const q = id >= 0 ? this.boatOf.get(id) : undefined;
    return q ? [q, ...this.boats.filter((b) => b !== q)] : this.boats;
  }

  /**
   * Once every THINK seconds: each staff looks at its side's plan (the computer's side always; the player's until he
   * gives a plan of his own), the gathered pack is sent in when it is time, the screen's stations are shared out again
   * among the escorts on it, and a hunt gone cold is called back where more are away than the plan lets go.
   */
  private think(): void {
    const now = this.sec;
    for (const side of ['att', 'def'] as const) if (this.wit[side] && (this.ai[side] || this.planBy[side] === 'staff')) this.staffPlans(side);
    if (this.wit.att && this.plans.pack === 'together') {
      const there = this.boats.filter((b) => b.wait && b.doing === 'close' && b.order === null && !b.sent);
      if (there.length) {
        // (enough boats in place to split the screen, or the first has waited long enough, or the night is running out)
        const need = Math.min(this.packFit(), GATHER_MOST, Math.max(2, Math.ceil(this.guard() / 2) + 1));
        if (there.length >= need || (this.waitFrom >= 0 && now - this.waitFrom >= GATHER_FOR) || this.limit - now < 2 * GATHER_FOR) this.strike(there);
      } else this.waitFrom = -1;
    }
    if (!this.wit.def) return;
    this.respace();
    const over = this.awayCount() - this.mostAway();
    if (over > 0) {
      const cold = this.escorts.filter((e) => e.order === null && HUNTING.has(e.doing) && e.holds < 0 && now - e.seenAt > 300).sort((a, c) => a.seenAt - c.seenAt || a.u.id - c.u.id);
      for (let k = 0; k < cold.length && k < over; k++) this.goBack(cold[k], true);
    }
  }

  /**
   * A staff's plan for its side, by what it meets. The pack gathers and goes in together where the screen can stop
   * boats that come one at a time: once it has learnt of the escorts' radar, or where the escorts are as many as the
   * boats; else each boat goes in as she is ready. Its captains pick their own depth. The screen hunts to the kill
   * where its ships are trained in groups and there are enough of them to keep a ring; a small one stays close; else
   * it is balanced.
   */
  private staffPlans(side: Side): void {
    if (side === 'att') {
      const want = this.packFit() >= 2 && (this.radarKnown || this.guard() >= this.packFit()) ? 'together' : 'will';
      this.plans.depth = 'captain';
      this.setPack(want, false);
      return;
    }
    const guard = this.guard();
    this.plans.screen = guard <= 3 ? 'close' : guard >= 6 && this.escorts.some((e) => e.doing !== 'lost' && e.kit.groups) ? 'hard' : 'balanced';
  }

  /** The pack's way in changes: under a plan that gathers, boats already inside the screen's reach go on in (all of them hold off where 'all'), the rest make for their waiting places. */
  private setPack(want: ConvoyPlan['pack'], all: boolean): void {
    if (want === this.plans.pack) return;
    this.plans.pack = want;
    if (want === 'will') return;
    const reach = this.screenReach();
    for (const b of this.boats) b.sent = !all && b.doing === 'close' && this.offBox(b.u.x, b.u.y) < reach;
  }

  /** The gathered boats are sent in together, and their side told. */
  private strike(there: Boat[]): void {
    for (const b of there) { b.sent = true; b.wait = false; }
    this.strikeAt = this.sec;
    this.waitFrom = -1;
    const names = namesOf(there.map((b) => b.u.name));
    this.events.push({ t: this.sec, what: 'sea:plan', unit: there[0].u.id, side: 'att', text: there.length === 1 ? `${names} goes in alone: no other boat has come up in time.` : `${names} go in together.`, extra: { strike: there.map((b) => b.u.id) } });
  }

  /**
   * The screen's stations shared out again among the escorts on it (or on their way back to it) whenever one leaves or
   * returns, or its lean changes: evenly round the ring, turned so that its ships move least, so that no gap stays open
   * where a hunter left. Where most boats have lately come from ahead of the convoy (submerged, to let the columns come
   * down on them) and four escorts or more are on the screen, it leans forward: nearly half of them in a line across
   * the convoy's front, close enough for their sonars to overlap, the rest round its sides and stern.
   */
  private respace(): void {
    this.metAhead *= FADE; this.metElse *= FADE;
    const here = this.escorts.filter((e) => e.doing === 'screen' || e.doing === 'back');
    const m = here.length;
    const lean = m >= 4 && this.metAhead >= 1.5 && this.metAhead > this.metElse;
    const key = `${lean ? 'f' : 'r'}${here.map((e) => e.u.id).join(',')}`;
    if (key === this.screenKey) return;
    this.screenKey = key;
    if (!m) return;
    const rx = this.halfW + E.station, ry = this.halfL + E.station;
    if (lean) {
      const front = Math.max(2, Math.min(m - 2, Math.round(m * 0.45)));
      // (the ships nearest the bow take the line, west to east; the rest keep their order round the stern)
      const byBow = here.slice().sort((a, c) => Math.abs(turn(0, a.th)) - Math.abs(turn(0, c.th)) || a.u.id - c.u.id);
      const line = byBow.slice(0, front).sort((a, c) => Math.sin(a.th) - Math.sin(c.th) || a.u.id - c.u.id);
      const rest = byBow.slice(front).sort((a, c) => ((a.th % TAU) + TAU) % TAU - ((c.th % TAU) + TAU) % TAU || a.u.id - c.u.id);
      line.forEach((e, i) => { e.sx = this.halfW * ((2 * i + 1) / front - 1); e.sy = ry; });
      rest.forEach((e, j) => { const th = (80 + (200 * (j + 0.5)) / rest.length) * (Math.PI / 180); e.sx = Math.sin(th) * rx; e.sy = Math.cos(th) * ry; });
      return;
    }
    here.sort((a, c) => a.th - c.th || a.u.id - c.u.id);
    let best = Infinity, phi = 0;
    for (let j = 0; j < m; j++) {
      const f = here[j].th - (TAU * j) / m;
      let cost = 0;
      for (let i = 0; i < m; i++) cost += Math.abs(turn(here[i].th, f + (TAU * i) / m));
      if (cost < best - 1e-9) { best = cost; phi = f; }
    }
    here.forEach((e, i) => { const th = phi + (TAU * i) / m; e.sx = Math.sin(th) * rx; e.sy = Math.cos(th) * ry; });
  }

  /** A side's plan as its own picture shows it. */
  private planView(as: Side): ConvoyPlanView {
    const by = this.ai[as] ? 'staff' : this.planBy[as];
    if (as === 'att') {
      let waiting = 0, coming = 0;
      for (const b of this.boats) { if (b.wait && b.doing === 'close') waiting++; if (b.doing === 'out' && b.arrive !== Infinity) coming++; }
      return { pack: this.plans.pack, depth: this.plans.depth, by, waiting, coming, radar: this.radarKnown, ...(this.strikeAt >= 0 ? { strike: this.strikeAt } : {}) };
    }
    return { screen: this.plans.screen, by, away: this.awayCount(), most: this.mostAway() };
  }

  /**
   * The player's standing plan for his whole side (a smart night): the pack's way in and its captains' depth, or the
   * screen's leash; 'go' sends in every boat that is waiting, now; 'staff' hands the plan back to his staff. Answered
   * on his page in plain words. It stands until he changes it; an order to one piece still overrides it for her.
   */
  private orderPlan(c: Extract<ConvoyCommand, { do: 'convoy:plan' }>, by: Side): boolean {
    const tell = (ok: boolean, text: string): boolean => { this.events.push({ t: this.sec, what: 'sea:order', side: by, text, extra: { ok, do: 'convoy:plan', ...(ok ? { plan: this.planView(by) } : {}) } }); return ok; };
    if (!this.wit[by]) return tell(false, 'Standing plans are not in use tonight: order each ship herself.');
    const said: string[] = [];
    if (c.staff) {
      this.planBy[by] = 'staff';
      this.staffPlans(by);
      return tell(true, by === 'att' ? 'The pack\'s plan is your staff\'s again: it changes as the night does.' : 'The screen\'s plan is your staff\'s again: it changes as the night does.');
    }
    if (by === 'att') {
      if (c.pack === 'will' || c.pack === 'together' || c.pack === 'hold') { this.setPack(c.pack, c.pack === 'hold'); if (c.pack === 'hold') for (const b of this.boats) b.sent = false; said.push(PACK_WORDS[c.pack]); }
      if (c.depth === 'captain' || c.depth === 'surface' || c.depth === 'under') { this.plans.depth = c.depth; said.push(DEPTH_WORDS[c.depth]); }
      if (c.go) {
        const there = this.boats.filter((b) => b.doing === 'close' && b.order === null && !b.sent && this.plans.pack !== 'will');
        if (there.length) { this.planBy.att = 'player'; this.strike(there); if (!said.length) return true; }
        else if (!said.length) return tell(false, this.plans.pack === 'will' ? 'No boat is being held back: the pack attacks at will.' : 'No boat is waiting to go in.');
      }
    } else if (c.screen === 'close' || c.screen === 'balanced' || c.screen === 'hard') { this.plans.screen = c.screen; said.push(SCREEN_WORDS[c.screen]); }
    if (!said.length) return tell(false, 'That plan is not your side\'s to give.');
    this.planBy[by] = 'player';
    return tell(true, said.join(' '));
  }

  // ---- Contacts -----------------------------------------------------------------------------------------------------

  /** The first escort that holds a boat now, or -1. */
  private firstHeard(b: Boat): number { for (const e of this.escorts) if (e.holds === b.u.id && e.doing !== 'lost') return e.u.id; return -1; }

  /** Who hears a boat now: the escorts that hold her. */
  private heardBy(b: Boat): number[] { return this.escorts.filter((e) => e.holds === b.u.id && e.doing !== 'lost').map((e) => e.u.id); }

  // ---- A raised periscope (a smart night; Brian's ask of 26 December 2026: "should the sub have a periscope that can be seen?") ----

  /**
   * Why her periscope is up this second, or null where it is down (a smart night; convoy.json scope). Only with her
   * keel at periscope depth, her crew aboard, and not while she keeps it down because it was seen: 'round', her look
   * round on coming there (C1's, her lookouts' time); 'aim', while a ship lies within her reach and she has a torpedo
   * in a tube; 'look', one look of P.look seconds in every P.every, each boat on her own beat.
   */
  private scopeUp(b: Boat): 'round' | 'aim' | 'look' | null {
    if (b.dive !== 'periscope' || !this.atScope(b) || b.abandoned || this.sec < b.scopeDown) return null;
    if (!this.looked(b)) return 'round';
    if (b.doing === 'close' && b.tubes > 0 && this.offBox(b.u.x, b.u.y) <= B.fireAt * 1.15) return 'aim';
    return (this.sec + b.u.id * 7) % P.every < P.look ? 'look' : null;
  }

  /** The night's weather as a share of its best (how far the eye sees tonight against a clear night under the same moon): sea-search radar finds a periscope less far in a rough sea. */
  private calm(): number {
    const L = this.ticket.place.light, clear = CONVOY.light.dark + CONVOY.light.moonlit * L.moon.lit * (L.moon.up > 0 ? 1 : 0);
    return clamp(L.vis / Math.max(1, clear) / CONVOY.light.weather[1], 0.3, 1);
  }

  /**
   * A smart night: the escorts' eyes and radar on a raised periscope. Her feather is seen within a share of how far
   * lookouts see a surfaced boat tonight (P.sight; twice as far under star shell), the more of it the faster she goes;
   * radar finds it within P.radar in the night's best weather. Within reach it is seen in P.mean seconds of showing on
   * average (radar P.radarMean), sooner the nearer: half that alongside.
   */
  private scopes(dt: number): void {
    const vis = this.ticket.place.light.vis;
    for (const b of this.boats) {
      if (b.doing === 'out' || b.doing === 'left' || b.doing === 'lost' || this.scopeUp(b) === null) continue;
      const feather = 0.6 + 0.8 * clamp(b.u.speed / B.dived, 0, 1);
      const lit = this.zones.some((z) => z.kind === 'starshell' && dist(z.x, z.y, b.u.x, b.u.y) <= z.r);
      const eye = vis * P.sight * feather * (lit ? 2 : 1), set = P.radar * this.calm() * feather;
      for (const e of this.escorts) {
        if (e.doing === 'lost' || e.holds === b.u.id) continue;
        const d = dist(e.u.x, e.u.y, b.u.x, b.u.y);
        const by = d <= eye ? 'sight' : e.kit.radar && d <= set ? 'radar' : null;
        if (!by) continue;
        const reach = by === 'sight' ? eye : set;
        if (!this.rng.chance(chanceIn((by === 'sight' ? P.mean : P.radarMean) * (0.5 + 0.5 * d / reach), dt))) continue;
        this.scopeSeen(e, b, d, by);
        break;
      }
    }
  }

  /**
   * An escort has seen a boat's periscope (the scene's 'sea:scopeSeen', said from the escort with the boat as 'on').
   * It is a spot, not a contact she holds: the side has where the periscope stood (a last-seen mark of kind 'scope'),
   * every escort already after that boat makes for it, and the escort that saw it leaves the screen for it by her
   * side's plan, to search there with her sonar (the staff's and, where its side fights to a plan, the player's own;
   * else his own reports it and waits for his order). One on a hunt of her own that holds nothing turns for it instead. The boat's captain, who sees the escort turn for him, takes the
   * periscope down for P.down seconds and fires nothing dived meanwhile; left to his own call on a smart night, he
   * goes deep. Told to the pack's side ('sea:found', by 'scope') where it is news and no escort hunts her already.
   */
  private scopeSeen(e: Escort, b: Boat, d: number, by: 'sight' | 'radar'): void {
    const now = this.sec, id = b.u.id, x = Math.round(b.u.x), y = Math.round(b.u.y);
    const br = Math.round((((bearing(e.u.x, e.u.y, b.u.x, b.u.y) % TAU) + TAU) % TAU) * 1000) / 1000;
    const last = this.heldAt.get(id);
    const news = now - (last ?? -Infinity) >= this.newsFor;
    const ago = last === undefined ? { first: true } : { first: false, since: now - last };
    const hunted = this.escorts.some((o) => o.prey === id && HUNTING.has(o.doing));
    this.heldAt.set(id, now);
    this.spots.def.set(id, { id, name: b.u.name, cls: 'ss', x, y, t: now, dive: 'periscope', kind: 'scope' });
    this.noteContact('escort');
    this.say('sea:scopeSeen', e.u, news ? (by === 'radar' ? `${e.u.name} has a periscope on radar.` : `${e.u.name} sights a periscope.`) : '', { on: id, by, range: Math.round(d), bearing: br, x, y, news }, undefined, 'def', x, y);
    for (const o of this.escorts) if (o.doing !== 'lost' && o.holds < 0 && HUNTING.has(o.doing) && (o.prey === id || o.chase === id)) { o.dx = b.u.x; o.dy = b.u.y; o.seenAt = now; }
    const own = this.wit.def && !this.staffRuns(e.u);
    if (e.holds < 0 && e.order === null && HUNTING.has(e.doing) && e.prey !== id && e.chase !== id) {
      // (on a hunt of her own with nothing held: the periscope she has just seen is the better spot, and her hunt goes on there)
      e.prey = id; e.chase = id; e.dx = b.u.x; e.dy = b.u.y; e.seenAt = now;
      e.doing = d >= 600 ? 'run' : 'search';
      if (own) this.say('sea:order', e.u, `${e.u.name} turns for the periscope it sighted.`, { ok: true, do: 'hunt', own: true, units: [e.u.id], target: id }, undefined, 'def');
    } else if (e.holds < 0 && (e.doing === 'screen' || e.doing === 'back') && (this.wit.def ? this.wantsHunt(e, b) : this.staffRuns(e.u) && (this.awayCount() < Math.ceil(E.keepAway * this.escorts.length) || e.u.extra.ships > 1))) {
      e.prey = id; e.chase = id; e.dx = b.u.x; e.dy = b.u.y;
      e.doing = d >= 600 ? 'run' : 'search';
      e.huntFrom = now; e.seenAt = now; e.attacks = 0; e.order = null;
      this.tally.hunts++;
      if (own) this.say('sea:order', e.u, `${e.u.name} leaves the screen for the periscope it sighted.`, { ok: true, do: 'hunt', own: true, units: [e.u.id], target: id }, undefined, 'def');
    }
    b.scopeDown = now + P.down;
    this.sceneTo.att = Math.max(this.sceneTo.att, now + (SCENE_FOR['sea:scopeSeen'] ?? 0));
    const deep = this.wit.att && b.order === null && (b.doing === 'close' || b.doing === 'away' || b.doing === 'evade');
    if (news && !hunted) this.say('sea:found', b.u, deep ? '' : `An escort has seen ${b.u.name}'s periscope.`, { by: 'scope', from: e.u.id, ...ago }, undefined, 'att');
    if (deep) this.goDeep(b, 'her periscope has been seen');
  }

  /** The escorts' search: radar and lookouts on a surfaced boat, sonar on a dived one (convoy.json detect, kit by navy). */
  private seek(): void {
    const C = CONVOY.check, vis = this.ticket.place.light.vis;
    for (const e of this.escorts) {
      if (e.doing === 'lost') continue;
      const u = e.u;
      // A held contact: kept while she stays within the sense that holds her, slipping at 'slip' a check.
      if (e.holds >= 0) {
        const b = this.boatOf.get(e.holds)!;
        const d = dist(u.x, u.y, b.u.x, b.u.y);
        const kind = this.senses(e, b, d, vis);
        if (!kind) { this.drop(e, !this.atSurface(b) && e.echo?.kind !== 'asdic' ? 'deep' : 'faded'); continue; }
        if (this.rng.chance(D.slip * (b.dive === 'deep' ? 1.5 : 1))) { this.drop(e, 'faded'); continue; }
        this.hold(e, b, kind, d, false);
        continue;
      }
      // (a smart night: a hunter looks first for the boat her hunt is after, so that it is not another's by the list's order)
      for (const b of this.wit.def ? this.quarryFirst(e) : this.boats) {
        if (b.doing === 'out' || b.doing === 'left' || b.doing === 'lost') continue;
        const d = dist(u.x, u.y, b.u.x, b.u.y);
        if (d > Math.max(E.radar, vis * 2, E.asdic)) continue;
        const kind = this.senses(e, b, d, vis);
        if (!kind) continue;
        const mean = kind === 'radar' ? D.radar : kind === 'sight' ? D.sight : D.asdic;
        const p = chanceIn(mean, C) * (kind === 'asdic' && b.dive === 'deep' ? D.deep : 1);
        if (!this.rng.chance(p)) continue;
        this.hold(e, b, kind, d, true);
        // The player's own escorts on the screen report it and wait for his order; the staff's go after her.
        break;
      }
    }
  }

  /**
   * The sense an escort could hold this boat by, now: radar or lookouts while she is on the surface, keel and all; sonar
   * once she is under, from the moment she dives (the rules owner, round 3, (i)): a contact by radar or lookouts passes
   * to sonar only where the sonar itself can hold her, and ends where it cannot.
   */
  private senses(e: Escort, b: Boat, d: number, vis: number): Echo['kind'] | null {
    if (this.atSurface(b)) {
      if (e.kit.radar && d <= E.radar) return 'radar';
      const lit = this.zones.some((z) => z.kind === 'starshell' && dist(z.x, z.y, b.u.x, b.u.y) <= z.r);
      if (d <= vis * (lit ? 2 : 1)) return 'sight';
      return null;
    }
    if (!e.kit.asdic || d > E.asdic || e.u.speed > E.deaf) return null;
    if (Math.abs(turn(e.u.face, bearing(e.u.x, e.u.y, b.u.x, b.u.y))) > E.arc && d > E.blind) return null;
    return 'asdic';
  }

  /**
   * An escort holds a boat, by a sense, now. A contact gained is the same contact where the same escort lost the same
   * boat less than AGAIN ago ('fresh' false); it is news to the side ('news') where no escort held the boat for AGAIN,
   * with whether any escort ever held her before ('first') and how long since ('since'). Only news is reported in words:
   * a boat the side held a moment ago, picked up again by another escort or found again as she comes up from a duck, is
   * the same fight (on a radar night she may duck every minute or two). The boat's own side learns of it ('sea:found')
   * where it is news and no escort is hunting her already: a boat found again in the middle of a hunt is no news to her
   * pack. It is said in words unless she says it herself as she dives.
   */
  private hold(e: Escort, b: Boat, kind: Echo['kind'], d: number, gained: boolean): void {
    const now = this.sec;
    // (clockwise from north, 0 to under a full turn, as the scene reads a contact's bearing)
    const br = Math.round((((bearing(e.u.x, e.u.y, b.u.x, b.u.y) % TAU) + TAU) % TAU) * 1000) / 1000;
    const err = Math.round((mix(now * 131 + e.u.id * 7 + b.u.id) - 0.5) * (kind === 'asdic' ? 0.1 : 0.04) * 1000) / 1000;
    const was = e.echo?.kind;
    const fresh = gained && !(now - (e.lostAt.get(b.u.id) ?? -Infinity) < AGAIN);
    const last = this.heldAt.get(b.u.id);
    const news = gained && now - (last ?? -Infinity) >= this.newsFor;
    const ago = last === undefined ? { first: true } : { first: false, since: now - last };
    const hunted = this.escorts.some((o) => o.prey === b.u.id && HUNTING.has(o.doing));
    // (news in the second her loss is to be told: the loss first, then the contact)
    if (news) { this.losing.get(b.u.id)?.(); this.reported.add(b.u.id); }
    // (a smart night: where the screen first meets each boat, ahead of the convoy's front or elsewhere, respace)
    // (only a boat going in counts: one found ahead of the convoy, dived or inside the ring, or one found on the surface
    // inside the ring elsewhere; a boat on the surface far out, or dived abeam or astern where she cannot get in, tells
    // nothing of where the pack attacks from)
    if (this.wit.def && news) {
      const inside = this.offBox(b.u.x, b.u.y) <= E.station + 600;
      if (b.u.y > this.cy + this.halfL + 300 && Math.abs(b.u.x - this.cx) < this.halfW + E.station) { if (kind === 'asdic' || inside) this.metAhead++; }
      else if (kind !== 'asdic' && inside) this.metElse++;
    }
    if (HUNTING.has(e.doing)) e.prey = b.u.id;
    e.holds = b.u.id;
    e.echo = { on: b.u.id, kind, range: Math.round(d), bearing: br, err };
    e.seenAt = now;
    e.dx = b.u.x; e.dy = b.u.y;
    if (e.chase === b.u.id) e.chase = -1;
    // (a smart night: a boat found on the surface from beyond any lookout's sight tells the pack the escorts have radar)
    if (this.wit.att && gained && kind === 'radar' && !this.radarKnown && d > this.ticket.place.light.vis) {
      this.radarKnown = true;
      this.events.push({ t: now, what: 'sea:plan', unit: b.u.id, side: 'att', text: `${b.u.name} is found on the surface from beyond any lookout's sight: the escorts have radar.${this.plans.depth === 'captain' ? ' From now on each captain left to his own call attacks submerged.' : ''}`, extra: { radar: true } });
    }
    this.known.def.add(b.u.id);
    this.heldAt.set(b.u.id, now);
    this.spots.def.set(b.u.id, { id: b.u.id, name: b.u.name, cls: 'ss', x: Math.round(b.u.x), y: Math.round(b.u.y), t: now, dive: b.dive, kind });
    if (gained || was !== kind) {
      this.noteContact('escort');
      const words = kind === 'asdic' ? `${e.u.name} has ${b.u.name} on sonar.` : kind === 'radar' ? `${e.u.name} has ${b.u.name} on radar.` : `${e.u.name} sights ${b.u.name}.`;
      this.say('sea:sonar', e.u, news ? words : '', { on: b.u.id, kind, range: Math.round(d), bearing: br, err, ...(gained ? { fresh, news, ...(news ? ago : {}) } : {}) }, undefined, 'def');
      // (a boat on the surface that will dive for it says so herself, 'dives: an escort has found her': no second line)
      const says = b.dive === 'surfaced' && (b.doing === 'close' || b.doing === 'away') && b.order !== 'attack' && b.order !== 'gun' && b.order !== 'surface' && now - b.duckUp >= AGAIN;
      if (news && !hunted) this.say('sea:found', b.u, says ? '' : `An escort has found ${b.u.name}.`, { by: kind, ...ago }, undefined, 'att');
      // Star shell over a boat seen by eye where the night is dark: a look, and it lights her for the other lookouts.
      if (kind === 'sight' && this.ticket.place.light.moon.lit < 0.6 && now >= e.nextShell) {
        e.nextShell = now + 180;
        const x = Math.round(b.u.x), y = Math.round(b.u.y);
        this.say('sea:starshell', e.u, `${e.u.name} fires star shell.`, { by: e.u.id, x, y }, 'starshell', 'def', x, y);
        this.zones.push({ id: ++this.zoneId, kind: 'starshell', x, y, r: 800, until: now + 60, side: 'def', unit: e.u.id });
      }
    }
  }

  /**
   * An escort's contact ends (the scene's 'sea:sonar' with 'lost', at once; 'gone': no escort of the side holds her now,
   * and her last known spot stays a while, LAST_SEEN). Lost ('close', 'deep', 'wake', 'faded') by the last escort that
   * held her, the loss of a contact the side was told of is told once it is sure: if no escort has found her again within
   * QUIET ('sea:lost'). Found again sooner, by her or another, it was the same fight all along, and nothing is said either
   * way. Let go ('left', for an order or the screen) or ended with the boat's night ('ended', sunk or gone home), it
   * says nothing.
   */
  private drop(e: Escort, why: 'close' | 'deep' | 'wake' | 'faded' | 'left' | 'ended'): void {
    if (e.holds < 0) return;
    const on = e.holds, b = this.boatOf.get(on), at = this.sec;
    e.holds = -1;
    const kind = e.echo?.kind ?? 'asdic';
    e.echo = null;
    const real = why !== 'left' && why !== 'ended';
    const gone = !this.escorts.some((o) => o.holds === on);
    this.say('sea:sonar', e.u, '', { on, kind, lost: why, gone, ...(b ? { x: Math.round(b.u.x), y: Math.round(b.u.y) } : {}) }, undefined, 'def');
    // (the side had her until now: a contact on her is news only newsFor from here, when her loss is told)
    if (real) { e.lostAt.set(on, at); this.heldAt.set(on, at); }
    if (gone && b) {
      this.goneAt.set(on, at);
      if (!real) { this.reported.delete(on); this.losing.delete(on); }
      else if (this.reported.has(on)) {
        const tell = (): void => {
          // (found again since, and held still or lost again later: the fight went on, and its own end is told)
          if (this.losing.get(on) !== tell || this.goneAt.get(on) !== at || this.escorts.some((o) => o.holds === on)) return;
          this.losing.delete(on);
          this.reported.delete(on);
          if (e.doing === 'lost' || b.doing === 'lost' || b.doing === 'left') return;
          // (told two minutes on, once sure: said with the hour she was lost, which is when the map's mark of her began)
          this.say('sea:lost', e.u, `${e.u.name} lost ${b.u.name}${why === 'deep' ? ' when she dived,' : ''} at ${clockOf(at)}, and no escort has found her again.`, { on, why, at }, undefined, 'def');
        };
        this.losing.set(on, tell);
        this.later.push({ words: true, at: at + this.newsFor, run: tell });
      }
    }
    if (gone) this.known.def.delete(on);
    // (a smart night: a run on a boat still far off stays a run, at full speed to where she was last held, and the search begins there)
    if (this.wit.def && e.doing === 'run' && real && dist(e.u.x, e.u.y, e.dx, e.dy) > 600) return;
    if (e.doing === 'attack' || e.doing === 'open' || e.doing === 'run') e.doing = 'search';
  }

  /** A boat sunk or gone from the night: every contact on her ends with nothing said, and a sunk boat leaves no last known spot. */
  private dropContacts(id: number): void {
    for (const e of this.escorts) if (e.holds === id) this.drop(e, 'ended');
    this.known.def.delete(id);
    if (this.boatOf.get(id)?.doing === 'lost') this.spots.def.delete(id);
  }

  /** The boats' lookouts: escorts within their reach are picked up in 'boat' seconds on average; lost once out of it. */
  private look(): void {
    const reach = this.ticket.place.light.vis * B.lookout;
    const p = chanceIn(D.boat, CONVOY.check);
    for (const b of this.boats) {
      if (b.doing === 'out' || b.doing === 'left' || b.doing === 'lost') continue;
      // (her lookouts, or her periscope, only with her keel in periscope depth's band or above: never on her way up from
      // deep, the design director's D (a), 26 Nov 03:39Z)
      const up = b.keel <= B.scope + 0.5;
      for (const e of this.escorts) {
        if (e.doing === 'lost') { b.sees.delete(e.u.id); continue; }
        const d = dist(b.u.x, b.u.y, e.u.x, e.u.y);
        if (!up || d > reach * 1.2) { b.sees.delete(e.u.id); continue; }
        if (b.sees.has(e.u.id) || d > reach) continue;
        if (this.rng.chance(p)) b.sees.add(e.u.id);
      }
    }
    this.known.att.clear();
    for (const b of this.boats) if (b.doing !== 'out' && b.doing !== 'left' && b.doing !== 'lost') for (const id of b.sees) this.known.att.add(id);
    for (const id of this.known.att) { const u = this.byId.get(id)!; this.spots.att.set(id, { id, name: u.name, cls: u.kind, x: Math.round(u.x), y: Math.round(u.y), t: this.sec }); }
  }

  // ---- Helpers --------------------------------------------------------------------------------------------------

  private nearestMerchant(x: number, y: number): Merchant | null {
    let best: Merchant | null = null, bd = Infinity;
    for (const m of this.merchants) { if (m.lost) continue; const d = dist(x, y, m.u.x, m.u.y); if (d < bd) { bd = d; best = m; } }
    return best;
  }

  private nearestEscort(x: number, y: number): Escort | null {
    let best: Escort | null = null, bd = Infinity;
    for (const e of this.escorts) { if (e.doing === 'lost') continue; const d = dist(x, y, e.u.x, e.u.y); if (d < bd) { bd = d; best = e; } }
    return best;
  }

  private steer(u: ConvoyUnit, x: number, y: number, speed: number, dt: number): void {
    const d = dist(u.x, u.y, x, y);
    if (d > 1) u.face = bearing(u.x, u.y, x, y);
    const step = Math.min(d, speed * dt);
    u.x += Math.sin(u.face) * step;
    u.y += Math.cos(u.face) * step;
    u.speed = Math.round((step / dt) * 100) / 100;
    u.act = u.speed > 0.2 ? 'march' : 'idle';
  }

  /**
   * The night's first contact between the two sides, by an escort's contact or a boat's first salvo: the screens run the
   * clock fast until it. It says nothing itself: the escort's report, or the convoy under attack at the first salvo
   * ('sea:attack', fire), says what it was.
   */
  private noteContact(by: 'escort' | 'torpedo'): void { if (this.contactAt === null) { this.contactAt = this.sec; this.events.push({ t: this.sec, what: 'contact', text: '', extra: { by } }); } }

  private say(what: FieldEvent['what'], u: ConvoyUnit, text: string, extra: Record<string, unknown>, cue?: string, side?: Side, x?: number, y?: number): void {
    const e: FieldEvent = { t: this.sec, what, unit: u.id, side: side ?? u.side, text, extra };
    if (cue) e.cue = cue;
    if (x !== undefined && y !== undefined) { e.x = x; e.y = y; }
    this.events.push(e);
    this.noteScene(e, u);
  }

  /** Marks a moment the 3D game's clock slows for, for each side that is told of it (tempo; the night never reads it). */
  private noteScene(e: FieldEvent, u: ConvoyUnit): void {
    let hold = SCENE_FOR[e.what] ?? (e.what === 'sea:dive' && (e.extra as { why?: string }).why === 'forced' ? SCENE_FORCED : 0);
    if (!hold) return;
    const on = e.what === 'sea:depthCharge' ? this.boatOf.get((e.extra as { on?: number }).on ?? -1) : undefined;
    // (a long hunt drops pattern after pattern: its first few are watched, the rest pass at the hunt's own pace)
    if (on && (this.escortOf.get(u.id)?.attacks ?? 0) >= SCENE_PATTERNS) return;
    const both = e.what === 'sea:torpedoHit' || e.what === 'sea:sunk';
    for (const s of ['att', 'def'] as const) if (both || e.side === s || u.side === s || on?.u.side === s) this.sceneTo[s] = Math.max(this.sceneTo[s], this.sec + hold);
  }

  /**
   * The night's pace for a side's player, as the 3D game's clock reads it (looks only; the night is the same at any
   * pace): 'scene' while something he would watch is happening (a salvo fired, a hit, a ship going down, a pattern
   * dropped, guns firing, a boat forced up), 'run' while torpedoes he knows of are running (his own, or those of a
   * boat his escorts hold), 'tense' while it is building (his escorts hunting or holding a contact, a boat he knows
   * of near the columns; his boats going in or held by an escort), 'quiet' otherwise: the hours of the night that
   * pass in seconds.
   */
  tempo(as: Side): ConvoyTempo {
    if (this.over || this.sec < this.sceneTo[as]) return 'scene';
    if (this.torps.some((t) => as === 'att' || this.known.def.has(t.by))) return 'run';
    const near = E.station + 1500;
    for (const b of this.boats) {
      if (b.doing === 'out' || b.doing === 'left' || b.doing === 'lost') continue;
      if (as === 'def' ? this.known.def.has(b.u.id) && this.offBox(b.u.x, b.u.y) < near : (!b.wait && this.offBox(b.u.x, b.u.y) < near) || this.firstHeard(b) >= 0) return 'tense';
    }
    if (as === 'def') for (const e of this.escorts) if (e.doing !== 'lost' && (HUNTING.has(e.doing) || e.holds >= 0)) return 'tense';
    return 'quiet';
  }

  /** The middle of the convoy's columns now, its course (north) and speed: for the 3D game's camera and sea to keep with it. */
  get centre(): { x: number; y: number; halfW: number; halfL: number; speed: number } { return { x: this.cx, y: this.cy, halfW: this.halfW, halfL: this.halfL, speed: CONVOY.convoy.speed }; }

  /**
   * What a side's order desk reads of its own pieces beyond the view (desk.ts): a boat's torpedoes below and the
   * seconds until her tubes are loaded again; the seconds until an escort can fire star shell again, and for how long
   * an escort ordered back keeps her station.
   */
  deskOf(as: Side): Record<number, { load?: number; reloadIn?: number; shellIn?: number; stayFor?: number }> {
    const out: Record<number, { load?: number; reloadIn?: number; shellIn?: number; stayFor?: number }> = {};
    if (as === 'att') for (const b of this.boats) out[b.u.id] = { load: b.load, ...(b.reloadAt !== Infinity ? { reloadIn: Math.max(0, Math.round(b.reloadAt - this.sec)) } : {}) };
    else for (const e of this.escorts) out[e.u.id] = { shellIn: Math.max(0, Math.round(e.nextShell - this.sec)), ...(e.stay > this.sec ? { stayFor: Math.round(e.stay - this.sec) } : {}) };
    return out;
  }

  /** What the scene reads off each piece each view (a boat's depth and hunters, an escort's echo and hunt), and what the page reads of what each is about. */
  private showLooks(): void {
    for (const b of this.boats) {
      const x = b.u.extra;
      x.dive = b.dive; x.keel = Math.round(b.keel * 10) / 10; x.scope = this.smart ? this.scopeUp(b) !== null : b.dive === 'periscope' && b.keel <= B.scope + 0.5; x.tubes = b.tubes;
      x.heard = this.heardBy(b);
      x.doing = b.doing; x.order = b.order ?? undefined; x.off = b.off || undefined;
      // (at periscope depth, or on her way to it, because a rise of hers to attack on the surface stopped there: why, while the order stands)
      x.stopped = b.dive === 'periscope' && b.stopped && b.order === 'attack' ? b.stopped : undefined;
      // (what keeps her at periscope depth now, for the page's present tense: an escort in her sight, a duck of her
      // captain's for an escort closing, and her look round, C1, where it is all that keeps her from going on up)
      x.sees = b.keel <= B.scope + 0.5 && this.seesEscort(b) ? true : undefined;
      x.duck = b.dive === 'periscope' && b.ducking ? true : undefined;
      x.look = b.dive === 'periscope' && b.looking ? true : undefined;
      // (her look round done at periscope depth, so that only an escort holding her or in her sight keeps her there now:
      // the UI director's round 6, 2, no 'takes one look round' once she has)
      x.looked = b.dive === 'periscope' && this.looked(b) ? true : undefined;
      // (a rise to the surface held at periscope depth until she has looked round, C1: a Surface order's among them)
      x.rise = b.dive === 'periscope' && b.rise ? true : undefined;
      // (the ship her order names, for the page to draw the order: an attack's or the deck gun's)
      x.aim = (b.order === 'attack' || b.order === 'under' || b.order === 'gun') && b.target >= 0 ? b.target : undefined;
      // (down of her captain's own accord: the second she comes back up if nothing hears her before it, boatHelm's quiet)
      x.upAt = (b.doing === 'evade' || b.doing === 'deep') && b.order !== 'dive' && b.order !== 'deep' && b.harm < 0.5 && b.tubes + b.load > 0 ? Math.max(b.lastHeard + E.lostFor, b.until)
        : b.order === 'dive' && b.dive === 'deep' ? Math.max(b.lastHeard + E.lostFor, b.until) : undefined;
      // (forced up too badly hurt to save: her crew will give her up, whatever they try first)
      x.doomed = (b.doing === 'up' || b.doing === 'gun') && b.doomed ? true : undefined;
      if (this.wit.att) {
        x.wait = b.wait && b.doing === 'close' ? true : undefined;
        // (on her way to where the pack gathers, held by its plan: not going in yet)
        x.join = !b.wait && !b.sent && b.doing === 'close' && b.order === null && this.plans.pack !== 'will' ? true : undefined;
      }
      if (b.doing === 'up' || b.doing === 'gun') b.u.act = 'idle';
    }
    for (const e of this.escorts) {
      const x = e.u.extra;
      x.echo = e.echo ?? undefined;
      x.huntPhase = e.doing === 'search' ? 'search' : e.doing === 'run' || e.doing === 'attack' ? (e.echo && e.echo.kind === 'asdic' && e.echo.range <= E.blind ? 'blind' : 'run') : e.doing === 'open' ? 'open' : undefined;
      x.huntUntil = x.huntPhase ? e.huntFrom + this.huntCapOf(e) : undefined;
      x.doing = e.doing; x.chase = e.chase >= 0 ? e.chase : undefined; x.prey = e.prey >= 0 ? e.prey : undefined; x.order = e.order ?? undefined;
      // (where she makes for and holds nothing to steer by: the spot given, the wreck, where her hunt last knew the boat)
      x.goal = e.doing === 'move' || e.doing === 'rescue' ? { x: Math.round(e.tx), y: Math.round(e.ty) }
        : e.holds < 0 && (e.doing === 'run' || e.doing === 'search') ? { x: Math.round(e.dx), y: Math.round(e.dy) } : undefined;
      // (the second she gives up and goes back to the screen, as escortHelm has it: her hunt's time, or a search's without contact)
      const cap = this.huntCapOf(e);
      x.giveUp = HUNTING.has(e.doing) ? e.huntFrom + cap : undefined;
      // (a search gives up after its quarter hour without contact only while she holds nothing: holding the boat, the clock is her hunt's own)
      if (e.doing === 'search' && e.holds < 0 && x.giveUp !== undefined) x.giveUp = Math.min(x.giveUp as number, e.seenAt + E.lostFor);
    }
  }

  // ---- Orders -------------------------------------------------------------------------------------------------------

  /**
   * One of the player's orders. Every piece of his it names answers, told to his side as 'sea:order' for the log: the
   * order taken (pieces that take it in the same words in one line, 'Escorts 2 and 5 hunt Boat 3.'), or refused and
   * why. An order whose own doing is told already (a dive, star shell, breaking off) is taken with no words of its own.
   */
  command(c: Command | ConvoyCommand, by: Side): boolean {
    if (this.over) return false;
    if (c.do === 'auto') { this.ai[c.side] = c.on; return true; }
    if (c.do === 'dice') { this.handToStaff(); return true; }
    if (c.do === 'convoy:plan') return this.orderPlan(c, by);
    const units = 'units' in c && Array.isArray(c.units) ? (c.units as number[]) : [];
    const replies: Reply[] = [];
    for (const id of units) {
      const u = this.byId.get(id);
      if (!u || u.side !== by || u.kind === 'mv' || (this.ticket.place.mine !== undefined && u.nat !== this.ticket.place.mine)) continue;
      const she = u.kind === 'ss' ? 'she' : 'it';
      if (!live(u)) {
        const why = u.state === 'gone' ? `${she} has been sunk` : this.boatOf.get(id)?.doing === 'out' ? 'she has not come up with the convoy yet' : 'she has left the night';
        replies.push({ ok: false, u, says: `${u.name} can't take orders: ${why}.` });
        continue;
      }
      replies.push(u.kind === 'dd' ? this.orderEscort(this.escortOf.get(id)!, c) : this.orderBoat(this.boatOf.get(id)!, c));
    }
    this.answer(by, c.do, replies);
    // (the last boat sent home: the night ends there and then, as it does when she goes home by herself)
    if (this.packGone()) this.finish('withdrew');
    return replies.some((r) => r.ok);
  }

  /** Tells the side what came of one order: the pieces that took it in the same words in one line, each refusal on its own. */
  private answer(by: Side, what: string, replies: Reply[]): void {
    const done = new Set<Reply>();
    for (const r of replies) {
      if (done.has(r)) continue;
      const group = r.ok && r.does ? replies.filter((o) => o.ok && o.does && o.does[0] === r.does![0]) : [r];
      for (const o of group) done.add(o);
      const text = r.does ? `${namesOf(group.map((o) => o.u.name))} ${group.length === 1 ? r.does[0] : r.does[1]}.` : r.says ?? '';
      if (!text && !r.ok) continue;
      this.say('sea:order', r.u, text, { ok: r.ok, do: what, units: group.map((o) => o.u.id) }, undefined, by);
    }
  }

  /** The boat an order makes her let go of, said first in her reply (m12): 'lets Boat 3 go and ', or nothing. */
  private letGo(e: Escort): string {
    const b = e.holds >= 0 ? this.boatOf.get(e.holds) : undefined;
    return b && b.doing !== 'lost' && b.doing !== 'left' ? `lets ${b.u.name} go and ` : '';
  }

  private orderEscort(e: Escort, c: Command | ConvoyCommand): Reply {
    const u = e.u, no = (why: string): Reply => ({ ok: false, u, says: `${u.name} can't ${why}.` });
    if (e.doing === 'lost') return no('take orders: it has been sunk');
    switch (c.do) {
      case 'convoy:hunt': case 'attack': {
        // A boat the side holds now, or one it lost touch with lately: the hunt goes to her last known spot.
        const b = this.boatOf.get(c.target);
        if (!b) return no('hunt that: it is not a boat');
        if (b.doing === 'lost') return no(`hunt ${b.u.name}: she has been sunk`);
        const held = this.known.def.has(b.u.id), spot = this.spots.def.get(b.u.id);
        if (!held && (!spot || this.sec - spot.t > LAST_SEEN)) return no(`hunt ${b.u.name}: no escort holds her, and she was last seen more than three minutes ago`);
        // (already hunting her: the running hunt goes on, never started again, m6: no second pattern at once, no second hunt)
        if ((e.prey === b.u.id || e.chase === b.u.id) && (e.doing === 'run' || e.doing === 'search' || e.doing === 'attack' || e.doing === 'open')) {
          e.order = 'hunt';
          return { ok: true, u, does: [`is already hunting ${b.u.name}`, `are already hunting ${b.u.name}`] };
        }
        e.order = 'hunt';
        if (e.holds === b.u.id) { this.beginHunt(e, 'order'); return { ok: true, u, does: [`hunts ${b.u.name}`, `hunt ${b.u.name}`] }; }
        e.prey = b.u.id;
        const was = e.holds >= 0 ? this.boatOf.get(e.holds)!.u.name : '';
        if (e.holds >= 0) this.drop(e, 'left');
        e.chase = b.u.id;
        e.dx = held ? b.u.x : spot!.x; e.dy = held ? b.u.y : spot!.y;
        e.doing = 'run'; e.huntFrom = this.sec; e.seenAt = this.sec; e.attacks = 0;
        this.tally.hunts++;
        const where = held ? '' : ' where she was last seen';
        return { ok: true, u, does: was ? [`lets ${was} go and hunts ${b.u.name}${where}`, `let ${was} go and hunt ${b.u.name}${where}`] : [`hunts ${b.u.name}${where}`, `hunt ${b.u.name}${where}`] };
      }
      case 'convoy:screen': case 'hold': {
        const was = this.letGo(e);
        this.goBack(e);
        // (a smart night: ordered back, she keeps her station a quarter of an hour before she hunts by her side's plan again)
        if (this.wit.def) { e.stay = this.sec + STAY; return { ok: true, u, does: [`${was}goes back to its station round the convoy, and keeps it for a quarter of an hour`, `${was}go back to their stations round the convoy, and keep them for a quarter of an hour`] }; }
        return { ok: true, u, does: [`${was}goes back to its station round the convoy`, `${was}go back to their stations round the convoy`] };
      }
      case 'convoy:rescue': {
        const t = this.byId.get(c.target);
        if (!t || t.state !== 'gone') return no(`pick up survivors there: ${t ? `${t.name} is still afloat` : 'there is no wreck there'}`);
        const was = this.letGo(e);
        this.goBack(e); e.doing = 'rescue'; e.order = 'rescue'; e.tx = t.x; e.ty = t.y; e.until = this.sec + 600 + Math.round(dist(e.u.x, e.u.y, t.x, t.y) / E.top);
        this.later.push({ words: true, at: e.until - 300, run: () => { if (e.doing === 'rescue') this.say('sea:rescue', e.u, `${e.u.name} picks up survivors.`, { on: t.id, by: e.u.id, wreck: { unit: t.id, ship: 1 } }, undefined, 'def', Math.round(e.u.x), Math.round(e.u.y)); } });
        return { ok: true, u, does: [`${was}goes to pick up survivors from ${t.name}`, `${was}go to pick up survivors from ${t.name}`] };
      }
      case 'convoy:starshell': {
        if (this.sec < e.nextShell) { const m = Math.ceil((e.nextShell - this.sec) / 60); return no(`fire star shell yet: the next is ready in ${m === 1 ? 'a minute' : `${countWords(m)} minutes`}`); }
        e.nextShell = this.sec + 180;
        this.say('sea:starshell', e.u, `${e.u.name} fires star shell.`, { by: e.u.id, x: Math.round(c.x), y: Math.round(c.y) }, 'starshell', 'def', Math.round(c.x), Math.round(c.y));
        this.zones.push({ id: ++this.zoneId, kind: 'starshell', x: c.x, y: c.y, r: 800, until: this.sec + 60, side: 'def', unit: e.u.id });
        return { ok: true, u };
      }
      case 'move': {
        const was = this.letGo(e);
        if (e.holds >= 0) this.drop(e, 'left');
        e.doing = 'move'; e.order = 'move'; e.tx = c.x; e.ty = c.y; e.chase = -1; e.prey = -1;
        return { ok: true, u, does: [`${was}steams to the spot to search there`, `${was}steam to the spot to search there`] };
      }
      case 'convoy:free': {
        // Handed back to the screen's plan (a smart night): a hunt he ordered goes on as the plan's own, with its
        // leash; from anything else she goes back to her station, and hunts by the plan from there at once.
        if (!this.wit.def) return no('follow a standing plan: none is in use tonight');
        const stood = e.stay > this.sec;
        e.stay = 0;
        if (e.order === null) return { ok: true, u, says: stood ? `${u.name} is free to hunt by the screen's plan again.` : `${u.name} follows the screen's plan already.` };
        if (e.order === 'hunt' && HUNTING.has(e.doing)) { e.order = null; return { ok: true, u, does: ['hunts on by the screen\'s plan', 'hunt on by the screen\'s plan'] }; }
        const was = this.letGo(e);
        this.goBack(e);
        return { ok: true, u, does: [`${was}goes back to its station, and follows the screen's plan`, `${was}go back to their stations, and follow the screen's plan`] };
      }
      default: return { ok: false, u };
    }
  }

  private orderBoat(b: Boat, c: Command | ConvoyCommand): Reply {
    const u = b.u, no = (why: string): Reply => ({ ok: false, u, says: `${u.name} can't ${why}.` });
    // (forced up: too badly damaged to dive only when she is doomed; else she may dive again once repaired, and says so)
    const up = b.doing === 'up' || b.doing === 'gun';
    // (an order to a boat on a duck left unsaid has her dive said first: her depth from then, and the order's own change
    // of depth, are said)
    this.sayDuck(b);
    const hurt = (what: string): Reply => no(b.doomed ? `${what}: she was forced to the surface and is too badly damaged to dive` : `${what} while she is being repaired`);
    switch (c.do) {
      case 'convoy:attack': case 'attack': {
        const target = 'target' in c && c.target !== undefined ? this.byId.get(c.target) : undefined;
        if (target && target.side !== 'def') return no(`attack ${target.name}: she is one of the pack`);
        if (target && !live(target)) return no(`attack ${target.name}: she has already gone down`);
        if (up) return hurt('attack');
        if (b.tubes === 0 && b.load === 0) return no('attack: she has no torpedoes left');
        // The depth: as ordered; else the one her commander chose last; else the one she is at.
        const asked = 'under' in c && typeof c.under === 'boolean' ? c.under : undefined;
        const under = asked ?? (b.depth !== null ? b.depth === 'under' : b.dive !== 'surfaced');
        b.depth = under ? 'under' : 'surface';
        b.order = under ? 'under' : 'attack'; b.target = target?.id ?? -1;
        b.rise = null;
        // (on the surface from below periscope depth: only to periscope depth while an escort holds her or is in her
        // sight, and on up once none is, after her look round there, boatHelm)
        const held = this.firstHeard(b) >= 0;
        // (submerged from deep, or from a rise to the surface not yet there, her own after her look round included: to
        // periscope depth, and up from there only by the order's own rule and with its reason, boatHelm; round 5's
        // leftover, n1s11 Boat 1, surfaced with no reason said)
        if (under) { if (b.dive === 'deep' || (b.dive === 'surfaced' && b.keel > 0)) this.setDive(b, 'periscope', 'attack'); this.unlook(b); }
        else if (b.keel > B.scope + 0.5 && (held || this.seesEscort(b))) this.setDive(b, 'periscope', 'attack', held ? 'an escort holds her' : 'an escort is in her sight');
        else this.setDive(b, 'surfaced', 'attack');
        // (held at periscope depth for her look round, C1: once it is done the order goes on as the same order given then
        // would, up at once, the design director's C (a), 26 Nov 03:39Z: one order, one rule)
        const rose = b.rise as Boat['rise'];
        if (rose) rose.held = true;
        b.doing = 'close';
        const at = `${target ? ` ${target.name}` : ''}${under ? ' submerged' : ' on the surface'}`;
        return { ok: true, u, does: b.tubes > 0 ? [`attacks${at}`, `attack${at}`] : [`closes to attack${at} once her tubes are reloaded`, `close to attack${at} once their tubes are reloaded`] };
      }
      case 'convoy:dive': {
        if (up) return hurt('dive');
        b.order = c.deep ? 'deep' : 'dive'; b.depth = 'under'; b.rise = null;
        const moved = this.setDive(b, c.deep ? 'deep' : 'periscope', 'ordered');
        this.unlook(b);
        b.doing = c.deep ? 'deep' : 'evade'; b.until = this.sec + 300;
        // (on her way up to periscope depth from below it, a look round's rise among them: said so, never 'already at';
        // started up from deep, said at once, not only once she is there, m11; on her way down, said so, 6a's review)
        // (each reply says what the order does to her attack: she takes no part in it until his next order, the design
        // director's R6 (a); the dive's own line says it where the order sends her down, sayDive)
        if (moved) return b.keelTo < b.keel - 0.5 ? { ok: true, u, says: `${u.name} starts up to periscope depth, ${OUT}.` } : { ok: true, u };
        const there = c.deep ? B.deep : B.scope;
        return { ok: true, u, says: `${b.keel > there + 0.5 ? `${u.name} is coming up to periscope depth already` : b.keel < there - 0.5 ? `${u.name} is going ${c.deep ? 'deep' : 'down to periscope depth'} already` : `${u.name} is already ${c.deep ? 'deep' : 'at periscope depth'}`}, and ${OUT}.` };
      }
      case 'convoy:surface': {
        if (up) return { ok: false, u, says: this.atSurface(b) ? `${u.name} is on the surface already: she was forced up.` : `${u.name} is coming up to the surface already: she was forced up.` };
        b.order = 'surface'; b.depth = 'surface'; b.rise = null;
        const moved = this.setDive(b, 'surfaced', 'ordered');
        b.doing = b.tubes > 0 ? 'close' : 'away';
        // (at periscope depth, she looks round there first, C1 (a): the order is held for it, and said so; from below, her
        // rise to periscope depth says it as she gets there)
        // (from below it, she starts up at once, and says so then, m11; at it, or on her way to it from above, the look round
        // is said; with her look had, a rise from below the surface is said as it starts)
        if (b.rise) return { ok: true, u, says: b.keel > B.scope + 0.5 ? `${u.name} starts up, to take one look round at periscope depth before she surfaces.` : `${u.name} takes one look round at periscope depth before she surfaces.` };
        if (moved) return b.keel > 1 ? { ok: true, u, says: `${u.name} starts up to the surface.` } : { ok: true, u };
        return { ok: true, u, says: `${u.name} stays on the surface.` };
      }
      case 'convoy:evade': {
        if (up) return hurt('evade');
        b.order = 'evade'; b.rise = null;
        if (b.dive === 'surfaced') this.setDive(b, 'periscope', 'ordered');
        this.unlook(b);
        b.doing = 'evade'; b.until = this.sec + 600;
        return { ok: true, u, does: ['turns away to evade', 'turn away to evade'] };
      }
      case 'convoy:gun': {
        const t = this.byId.get(c.target);
        if (!t || t.side !== 'def') return no('fire her deck gun at that');
        if (!live(t)) return no(`fire her deck gun at ${t.name}: she has already gone down`);
        if (b.abandoned) return no('fire her deck gun: her crew have left her');
        if (b.dive !== 'surfaced') return no('fire her deck gun while she is dived: surface her first');
        const d = dist(u.x, u.y, t.x, t.y);
        if (d > S.gunAt) return no(`fire her deck gun at ${t.name}: the ship is ${metres(Math.round(d / 50) * 50)} away, and the gun reaches ${metres(S.gunAt)}`);
        b.order = 'gun'; b.target = t.id;
        // (her crew already fighting their gun: it turns on the ship ordered, m21)
        if (b.doing === 'gun') b.gunOn = t.id;
        return { ok: true, u, does: [`turns her deck gun on ${t.name}`, `turn their deck guns on ${t.name}`] };
      }
      case 'convoy:leave': case 'withdraw': {
        if (up) return hurt('leave the night');
        this.leave(b, 'ordered');
        return { ok: true, u };
      }
      case 'convoy:free': {
        // Handed back to her captain: he fights her from where she is, by the pack's plan on a smart night (waiting
        // for the pack again where it gathers). Down on an order, she stays down as on a dive of his own, and comes
        // up when nothing hears her.
        if (b.order === null) return { ok: true, u, says: `${u.name} is her captain's to fight already.` };
        const down = b.order === 'dive' || b.order === 'deep' || b.order === 'evade';
        b.order = null; b.target = -1; b.rise = null; b.sent = false; b.wait = false;
        if (!up && !down) b.doing = b.tubes > 0 ? 'close' : 'away';
        return { ok: true, u, does: ['is her captain\'s to fight again', 'are their captains\' to fight again'] };
      }
      default: return { ok: false, u };
    }
  }

  /**
   * Hand it to the staff (ruling 217(4), b348): the rest of the night is settled at once, as the computer's own nights
   * for the card settle their rest from this hour on (calibrate.ts), rolled on the battle's stream. The night's measures
   * take the staff's share too, so the after card's lines count the same night as its counts.
   */
  private handToStaff(): void {
    this.handed = true;
    this.handedAt = this.sec;
    const rest = this.rest?.(this.sec);
    if (rest) {
      const got: ConvoyCounts = { ss: {}, dd: {}, mv: 0 };
      for (const [k, v] of Object.entries(rest.ss)) { const n = this.rng.roll(v); if (n) { this.counts.ss[+k] = (this.counts.ss[+k] ?? 0) + n; got.ss[+k] = n; } }
      for (const [k, v] of Object.entries(rest.dd)) { const n = this.rng.roll(v); if (n) { this.counts.dd[+k] = (this.counts.dd[+k] ?? 0) + n; got.dd[+k] = n; } }
      got.mv = this.rng.roll(rest.mv);
      this.counts.mv += got.mv;
      this.staffPart = { counts: got, tally: this.splitRest(got, rest.tally ?? {}) };
    }
    this.finish('withdrew');
  }

  /**
   * The staff's dice for the rest of the night split into the measures the after card reads, so that they add up with
   * its counts: each boat lost given a way she went at the staff's own nights' shares for the rest of the night, each
   * ship sunk a torpedo that hit, and salvoes, hunts and attacks at their own means, never fewer than those losses need;
   * the boats forced up are those the dice gave a fate (lost after it, or dived again and got away), so that one forced
   * up with no fate is one up when the staff took over (C5 (a)). Rolled on the battle's stream after the counts, so it
   * moves nothing booked.
   */
  private splitRest(got: ConvoyCounts, mean: Partial<ConvoyTally>): ConvoyTally {
    const add: ConvoyTally = { attacks: 0, hunts: 0, salvoes: 0, hits: 0, forcedUp: 0, kept: 0, keptLost: 0, escaped: 0, scuttled: 0, rammed: 0, shelled: 0, crushed: 0, captured: 0 };
    const ways = ['crushed', 'scuttled', 'rammed', 'shelled', 'captured'] as const;
    const weight = ways.map((k) => Math.max(0, mean[k] ?? 0)), all = weight.reduce((s, w) => s + w, 0);
    const boats = Object.values(got.ss).reduce((s, n) => s + n, 0), escorts = Object.values(got.dd).reduce((s, n) => s + n, 0);
    for (let i = 0; i < boats; i++) {
      let k = 0;
      if (all > 0) { let r = this.rng.next() * all; while (k < ways.length - 1 && r >= weight[k]) { r -= weight[k]; k++; } }
      add[ways[k]]++;
    }
    add.hits = got.mv + escorts;
    add.salvoes = Math.max(this.rng.roll(mean.salvoes ?? 0), Math.ceil(add.hits / B.salvo));
    add.escaped = this.rng.roll(mean.escaped ?? 0);
    // (the boats the dice force up are those they give a fate: a boat forced up whose fate they did not decide is one up
    // when the staff took over, C5 (a))
    add.forcedUp = add.scuttled + add.rammed + add.shelled + add.captured + add.escaped;
    add.attacks = Math.max(this.rng.roll(mean.attacks ?? 0), add.crushed + add.scuttled + add.captured);
    add.hunts = Math.max(this.rng.roll(mean.hunts ?? 0), add.attacks > 0 ? 1 : 0);
    for (const k of Object.keys(add) as (keyof ConvoyTally)[]) this.tally[k] += add[k];
    return add;
  }

  /**
   * Dawn, or no boat left in it: the night ends. A hunt still alive at dawn ends in one last attack's roll; a boat it
   * sinks is told on the after card, since the night's screen gives way to it at that second.
   */
  private finish(how: 'time' | 'withdrew'): void {
    if (this.over) return;
    const dawn: string[] = [];
    if (how === 'time' && !this.handed) {
      for (const b of this.boats) {
        if (b.doing === 'lost' || b.doing === 'left' || b.doing === 'out' || b.doing === 'up' || b.doing === 'gun') continue;
        const hunters = this.huntersOf(b).filter((e) => e.echo?.kind === 'asdic');
        if (!hunters.length) continue;
        const e = hunters[0];
        if (this.rng.chance(attackKills({ ...e.kit, hedgehog: false }, hunters.length >= 2 || e.u.extra.ships > 1))) {
          this.boatLost(b, 'crushed', e.u.id);
          dawn.push(`At dawn ${e.u.name}'s last attack destroyed ${b.u.name}.`);
        }
      }
    }
    const lostB = Object.values(this.counts.ss).reduce((s, n) => s + n, 0), lostE = Object.values(this.counts.dd).reduce((s, n) => s + n, 0);
    // A plain verdict for the screens, the level's own (levelOfNight); what the campaign books is the night's rank (calibrate.ts).
    const level = levelOfNight(this.counts.mv, this.merchants.length, lostB, this.boats.length, lostE);
    const winner: Side = /victory/.test(level) ? 'att' : 'def';
    const extra: ConvoyOverExtra = { counts: this.counts, tally: this.tally, handed: this.handed, steered: { ...this.steered }, ...(this.handed ? { handedAt: this.handedAt, staff: this.staffPart } : {}), ...(how === 'withdrew' && this.lastOut ? { ended: this.lastOut } : {}) };
    this.over = {
      // (a night handed over runs to dawn: the staff fought the rest of it)
      winner, how, seconds: this.handed ? Math.max(this.sec, this.limit) : this.sec, R: winner === 'att' ? 1.2 : 0.9, // (words only: the night books by its ranks, calibrate.ts)
      lost: { att: lostB / Math.max(1, this.boats.length), def: (this.counts.mv + lostE) / Math.max(1, this.merchants.length + this.escorts.length) },
      men: { att: lostB * CONVOY.crew.ss, def: this.counts.mv * CONVOY.crew.mv },
      level,
      lines: this.closing(lostB, lostE, dawn),
      forces: this.ticket.place.fleets.map((f) => ({ corps: f.id, side: f.side, lost: f.side === 'att' ? this.counts.ss[f.id] ?? 0 : this.counts.dd[f.id] ?? 0 })),
      extra: extra as unknown as Record<string, unknown>,
    };
    this.events.push({ t: this.sec, what: 'end', text: how === 'time' ? 'Dawn. The pack draws off.' : 'The night is over.' });
  }

  /** The after card's words: what the night cost each side, and how the boats lost went (words only). */
  private closing(lostB: number, lostE: number, dawn: string[] = []): string[] {
    const sunk = this.counts.mv, ships = this.merchants.length;
    const lines = [sunk === 0 ? 'The convoy comes through the night without loss.' : `${capital(countWords(sunk))} ${sunk === 1 ? 'merchant' : 'merchants'} of ${countWords(ships)} sunk.`];
    // (handed over: a boat up when the staff took over, whose fate its dice did not decide, is told so, C5 (a))
    lines.push(...fateWords(this.tally, lostB, this.boats.length, this.handed), ...dawn);
    if (lostE) lines.push(`${capital(countWords(lostE))} ${lostE === 1 ? 'escort' : 'escorts'} lost.`);
    if (this.handed) lines.push(`The staff fought the night from ${afterDusk(this.handedAt)} to dawn; these lines count the whole night.`);
    return lines;
  }

  // ---- The picture --------------------------------------------------------------------------------------------------

  /** Every boat the night's card brings, those still to come and those gone included. */
  get packSize(): number { return this.boats.length; }

  /**
   * The picture as one side sees it (or all of it): its own pieces, the convoy, the pieces of the other side it knows
   * of now, and those it lost touch with in the last LAST_SEEN at their last known spots. A side hears what its own
   * pieces did and what was done to them: the pack hears the depth charges on its own boats, told from the boat. The
   * page's own notes (orders answered, a boat found, the first salvo) go only to a side's picture: the scene reads none.
   */
  view(as?: Side): ConvoyView {
    this.showLooks();
    const events = this.events;
    this.events = [];
    const seen = (u: ConvoyUnit): boolean => {
      if (as === undefined || u.side === as) return true;
      if (u.kind === 'mv') return true; // the convoy is found: it is what the night is about
      return this.known[as].has(u.id) || u.state === 'gone';
    };
    const units = this.units.filter((u) => u.state !== 'withdrawn' || u.kind !== 'ss' || this.boatOf.get(u.id)!.doing === 'left').filter(seen).map((u) => ({ ...u, extra: { ...u.extra } }));
    // (the names of the escorts that hold a boat of the side's own, seen by her side or not, on its view only: the page
    // says who holds her, the UI director's round 7 W1, night2-10)
    if (as !== undefined) for (const u of units) if (u.kind === 'ss' && u.side === as && u.extra.heard?.length) u.extra.heardNames = u.extra.heard.map((id) => this.byId.get(id)?.name ?? '');
    const afloat = this.merchants.filter((m) => !m.lost).length / Math.max(1, this.merchants.length);
    let told: FieldEvent[];
    if (as === undefined) told = events.filter((e) => !PAGE_ONLY.has(e.what));
    else {
      told = [];
      for (const e of events) {
        const on = e.what === 'sea:depthCharge' ? this.boatOf.get((e.extra as { on?: number } | undefined)?.on ?? -1) : undefined;
        if (on && on.u.side === as && e.side !== as) {
          told.push({ ...e, unit: on.u.id, side: as, text: (e.extra as { kind?: string }).kind === 'ahead' ? `${on.u.name} is attacked with ahead-throwers.` : `${on.u.name} is depth-charged.` });
          continue;
        }
        if (e.side === as || e.what === 'contact' || e.what === 'end' || e.what === 'sea:attack' || e.what === 'sea:torpedoHit' || e.what === 'sea:sunk' || (e.unit !== undefined && this.byId.get(e.unit)?.side === as)) told.push(e);
      }
    }
    const lastSeen = as === undefined ? [] : [...this.spots[as].values()].filter((p) => !this.known[as].has(p.id) && this.sec - p.t <= LAST_SEEN && this.byId.get(p.id)!.state !== 'gone').map((p) => ({ ...p }));
    return {
      t: this.t, limit: this.limit, units, balance: { att: 1 - afloat, def: afloat },
      events: told,
      zones: as === undefined ? this.zones.slice() : this.zones.filter((z) => z.side === as || z.kind === 'oil' || z.kind === 'starshell'),
      ai: { ...this.ai }, over: this.over, contact: this.contactAt, lastSeen, pack: this.boats.length,
      ...(as !== undefined && this.wit[as] ? { standing: this.planView(as) } : {}),
    };
  }
}
