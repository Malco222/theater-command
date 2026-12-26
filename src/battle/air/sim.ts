// The air battle: air groups as blocks on a 100 km board round the target, wearing each other down while in contact.
//
// Counted, not flown (book.ts). Each tick: the computer gives its orders; groups climb or dive between the three
// heights and move toward what their job asks; fighters burn fuel; groups that touch are in contact and lose
// aircraft at the rates the campaign's own numbers give; the guns round the target wear down whatever flies through
// them; bombers that hold their run over the target drop; morale breaks groups that bleed too much. When a group's
// count drops by one, an 'air:lost' event says how the 3D side shows that aircraft going down.

import { hashString, Rng } from '../../core/rng';
import { dist, bearing } from '../core/geometry';
import { fieldRatio } from '../core/result';
import type { BattleSim, BattleView, Command, FieldEvent, FieldResult, FieldTicket, Side, UnitState, Zone } from '../core/types';
import { DT } from '../core/types';
import { SKY, type Band } from './book';
import { aCraftOf, adjFor, oneOf, subjectOf, told, twoOf, upFirst } from './names';
import { theGroupName } from '../../campaign/groupname';
import { enginesOf, escortRoles, fighterWay, passesOn, pickPass, type Pass, type Role, type When } from './doctrine';
import { collideWords, drawFall, fallWords } from './falls';
import { ShipBook, splitWings } from './ships';
import { TroopBook, TROOPS, type MarkNews, type MarkWhat } from './troops';
import { coolOf, crewOf, fateOf, fighterEngines, freshMemory, hitOf, kindOf, ramShare, seaAt, type FateMemory, type Scene } from './fates';
import { bomberGuns, fighterGuns, type GunKind } from './guns';
import { airDrawn } from './drawn';
import { airRules, type AirRule } from './rules';
import { crashThrough, type CrashBox } from './crash';
import { groupOf, partsOf, splitUnits, squadOf } from './squadrons';
import { ACES, aceFellWords, aceLeft, aceLines, aceScoredWords, vetFellWords, vetScoredWords, type AceBack, type AirAce } from './aces';
import { tourOf } from '../../campaign/bombers';
import { cloudDay, controlWords, dayLines, DAY, drawRows, leadWords, meetWords, placedAndLed, cloudWords, type DayCloud, type DayDraw } from './day';
import { metres, flareWord, NIGHT, NightBook, nightLines, type DarkGroup, type FlareColour, type NightView } from './night';
import type { AirAim, AirHitWho, AirShown, AirJob, AirOutcome, AirPlace, AirUnit, BomberTold, Fall, FallHow, Straggler } from './types';
import type { BomberSeat } from '../../campaign/types';
import { afterWords, airfieldsOf, bombWorth, railChanceOf, ruinChanceOf, staffHow, sweptSky, troopCutOf } from '../../campaign/airfought';
import { placeName } from '../../campaign/game';
import { fleetName } from '../../campaign/navy';
import type { VictoryLevel } from '../../core/ticket';
export { peopleOf } from '../../campaign/airfought';

const C = SKY.cues;
/** How far on a level box's bombs fly from where the battle has it let them go, metres, as the 3D game draws them. */
const THROW = 2_150;

/** One of a tick's losses, before how it goes is drawn (AirSim.fated). */
interface Loss {
  u: AirUnit; fall: Fall; by: number | 'flak' | null | undefined; s: Straggler | null; alt: number; fid: number;
  /** (Switch 'aces') The ace of the group it fell to who got it, and the ace of its own group it was, if either. */
  ace?: { won?: AceLive; fell?: AceLive };
  /** The models this loss brings down in the picture (AR1: a model falls only for its share of the losses): 0, 1, or the rest at the last. */
  models: number;
  /** A bomber known by name: its seat in its group's list (-1: none). A fighter that fell to a named box's gunners: that box and the seat of the bomber that got it. */
  seat: number;
  gun: [box: number, seat: number] | null;
  /** (Switch 'crash', crash.ts) What ran into it, where it was struck by another going down: a loss of its own. */
  struck?: Struck;
}

/** (Switch 'crash', crash.ts) A bomber of the box about to be struck by another going down: when, by which loss, and who brought that one down. */
interface Struck { at: number; box: number; fid: number; wreck: boolean; foe: boolean; by: number | 'flak' | null | undefined }

/** A box whose bombers are known by name (AirPlace.bombers): the seats in formation, those that limped home, those that fell, and each one's gunners' kills by nation. */
interface Seated { all: BomberSeat[]; told: number; flown: string; form: number[]; away: number[]; spare: number; fell: number[]; shot: Map<number, Record<string, number>> }

/** (Switch 'aces', aces.ts) An ace in the battle: as the ticket brought him, what he has scored here and against whom, and whether he has fallen. */
interface AceLive extends AirAce { scored: number; by: Record<string, number>; fell: boolean; back: boolean }

/** A named bomber as an event carries it. */
const toldOf = (B: Seated, seat: number): BomberTold => {
  const b = B.all[seat];
  return { seat, name: b.name, mark: b.mark, art: b.art, missions: b.missions, kills: b.kills };
};

const clamp01 = (v: number): number => (v < 0 ? 0 : v > 1 ? 1 : v);
const off = (u: AirUnit): boolean => u.state === 'gone' || u.state === 'withdrawn';
const flying = (u: AirUnit): boolean => !off(u) && u.job.do !== 'wait';
/** A group that has broken off or turned for home: it runs, and does not fight back. */
const away = (u: AirUnit): boolean => u.job.do === 'home' || u.state === 'routing';
/** An escort's role: close, top cover or the sweep (a loose escort). */
const roleOf = (j: { close: boolean; top?: boolean }): Role => (j.close ? 'close' : j.top ? 'top' : 'sweep');
/**
 * The share of a raider fighter that counts on target, as the campaign counts it: the staff's raid weighs each fighter
 * by how far into its range the target lies (assessAir's esc, which the ticket gave the group as its fuel).
 */
const reachOf = (u: AirUnit): number => Math.min(1, u.fuel0 / SKY.fuel.full);

/**
 * A fighter group's passes on the troops (a raid on troops, release 2): the passes it has completed, whether it is on
 * one now and how far down the lane, the lane it is flying, and the bomber box it was escorting when it went down (it
 * still counts over that box: tied).
 */
// (k: the fight the group carried as the pass under way began (carries, read afresh at every go-down and every pass),
// its weight on the troops and its share of the ground fire on that pass; 1 without the strafers' rule.)
interface Strafing { done: number; run: boolean; p: number; from: [number, number]; to: [number, number]; box: number | null; over: boolean; k: number }

// The names in a dispatch (names.ts), as the tests and the battle's pages have them from here.
export { oneOf, subjectOf, told };

export class AirSim implements BattleSim<AirUnit> {
  readonly domain = 'air' as const;
  readonly ticket: FieldTicket<AirPlace>;
  readonly place: AirPlace;
  t = 0;
  units: AirUnit[] = [];
  over: FieldResult | null = null;
  ai: Record<Side, boolean>;
  private rng: Rng;
  private fallRng: Rng;
  /** Whether a share of an aircraft owed this tick falls (fall). */
  private lossRng: Rng;
  private events: FieldEvent[] = [];
  private log: FieldEvent[] = [];
  private zones: Zone[];
  private thinkAt = 0;
  private quietFor = 0;
  private scrambled = false;
  private gaveUp: Side | null = null;
  /**
   * Groups that have met an enemy, and groups sent home by an order before they ever met one (bombers that had not yet
   * bombed). A side whose every group went home unmet gave the battle up, as BREAK OFF ALL does (the playtester's
   * break-off test, 23 Nov: breaking off before contact must not win). Sets only: no draw is moved.
   */
  private met = new Set<number>();
  private quitUnmet = new Set<number>();
  private toStaff = false;
  /** Each side's losses when the player handed the rest to the staff, for the after card. */
  private before: { att: { ftr: number; bmr: number }; def: { ftr: number; bmr: number } } | null = null;
  /** The staff's reckoning of what the raid would cost each pool, at the start (see expect), and what is handed back at the press. */
  private start = { foe: 0, ftr: 0, bmr: 0 };
  private staff: AirOutcome['staff'];
  /** Each group's morale at the start, for how near its side is to breaking off; the sides already warned of it. */
  private mor0 = new Map<number, number>();
  private warned = new Set<Side>();
  /** Whether any group has met an enemy yet (the first contact). */
  fired = false;
  /** The bombers the staff's reckoning expected through at the start (see throughNow). */
  private through0 = 0;
  /**
   * The field's throws for the railway and for a factory, drawn when the battle starts (b397): the line is cut, or a
   * factory wrecked, as soon as its chance from the bombers that have dropped comes above its throw. fly() takes the
   * same throws, so the campaign books what the field showed.
   */
  private rolls: { rail: number; ruin: number };
  /** Whether the bombs have cut the railway, and wrecked a factory outright. */
  railCut = false;
  ruined = false;
  private flakT: number;
  private flakIn: number;
  /**
   * The campaign's bomber-loss law as the raid card weighed it: the defenders' weight, the escort's weight per bomber,
   * how many times over the escort counts, the bombers' own guns, and the defenders' share of the fighting weight.
   */
  private law = { D: 0, B: 0, ePer: 0, escort: 1, guns: 0, met: 0 };
  /**
   * What the 3D game acts out beyond the counts (the design's section 1; ruling 237): who shot whom, the pass each
   * fighter flies at a bomber group, the stragglers, ammunition, the formation's state, an escort breaking off and
   * rejoining. None of it moves a count, the bombs or the verdict: its throws come from streams of their own (a fork
   * never moves its parent), and the tests run every battle with it on and off and find the same result.
   */
  readonly show: boolean;
  private when: When;
  private stragRng: Rng;
  private passRng: Rng;
  /**
   * The battle's own stream for how each loss goes down (fates.ts), drawn whether or not the battle is shown, for the
   * dispatches tell it. It never touches a count.
   */
  private lookRng: Rng;
  /** The same for a straggler's fire and its regaining the box, and for hits that do not bring an aircraft down (shown battles only). */
  private stragLook: Rng;
  private hitRng: Rng;
  /** The aircraft one model stands for, the same for every group in this battle (SKY.look.all). */
  private per = 1;
  /** The models the battle may show at the start: the 3D game's (airDrawn), or the browser page's own (its option). */
  private look: number;
  /** A box's stragglers that are shown as a model falling out (AR1): the box's next loss is its straggler's, so one is shown only when that loss brings a model down. */
  private stragShown = new Set<number>();
  private fid = 1;
  private fates: FateMemory = freshMemory();
  /** The bombers lost out of a box's formation in the last moments, that may strike another of it (fates.ts near). */
  private recent: { box: number; fid: number; how: FallHow; t: number; used: boolean; foe?: boolean }[] = [];
  /** Battle seconds each group last showed a hit it survived; the heaviest gun each fighter group carries. */
  private hitAt = new Map<number, number>();
  private gunOf = new Map<number, GunKind | null>();
  /** The one gun's name each group carries, where all its guns are of one name (the hits' 'gun'); null where they are not. */
  private oneGunOf = new Map<number, string | null>();
  /** The pass each fighter group is flying at each bomber group it is on ('fighter:bomber'). */
  private passes = new Map<string, Pass>();
  /**
   * R1 (the design director, 25 November 2026): the bomber box each fighter group was given as its quarry, whose pass
   * was drawn then, not at contact; and how many passes have been drawn for each fighter and box, the label of the
   * pass's own stream (drawPass).
   */
  private aimed = new Map<number, number>();
  private passDraws = new Map<string, number>();
  /** This tick, what each group was owed and by whom ('flak' for the guns): who shot down whom. */
  private owedBy = new Map<number, Map<number | 'flak', number>>();
  /**
   * R5 (the design director, 25 November 2026: "no argmax, and no new draw on the rules' stream"): each group's ledger
   * of credit, by creditor ('flak' for the guns). Each loss that falls on it credits every group that owed on it that
   * tick its share of that loss, a fraction; the loss is booked to the one with the largest balance, which gives one
   * back (creditor). Never a count.
   */
  private ledger = new Map<number, Map<number | 'flak', number>>();
  /** Each bomber group's gunners' kills: the enemy fighters whose loss was booked to it (ruling 227), for the campaign's record. */
  private gunKills = new Map<number, number>();
  private stragId = 1;
  /**
   * Bombers by name (AirPlace.bombers): each such box's seats, and the seat each straggler holds. Which bomber a loss
   * is (or falls out of formation) is drawn from a stream of its own, and which of a box's bombers got a fighter booked
   * to the box from another (gunRng), in shown and unshown battles alike; neither is ever a count: the same aircraft
   * fall at the same moments with the names or without them.
   */
  private seatRng: Rng;
  /**
   * Which bomber's gunners are credited with a fighter booked to their box (gunnerOf): a stream of its own (fork 73), so
   * that who is credited never re-throws which named bomber falls next on seatRng, and a change in how losses are
   * booked leaves the same named crews falling (the design director, 25 November 2026 16:54Z; names carry tours).
   */
  private gunRng: Rng;
  private seated = new Map<number, Seated>();
  private stragSeat = new Map<number, number>();
  /** The escort groups that have broken away from their bombers at least once (told once each). */
  private broke = new Set<number>();
  /**
   * The beat of the passes on each box the defence's fighters are firing on (SKY.flak.pass): going in or standing off,
   * the air seconds of it left, and the group pressing the box hardest. Kept in shown and unshown battles alike, from a
   * stream of its own, and never a count.
   */
  private beatRng: Rng;
  private beats = new Map<number, { go: boolean; left: number; by: number }>();
  /** The boxes the target's guns are holding their fire on, and the fighter group each is held for (SKY.flak.hold). */
  private held = new Map<number, number>();
  /** The boxes whose first holding of fire, and first opening up again, have been told: each is told once a box. */
  private heldTold = new Set<number>();
  private openTold = new Set<number>();
  /** The enemy group each close escort has broken off to engage, if any. */
  private chasing = new Map<number, number | null>();
  /** The fighter groups the player sent at an enemy, each with what it did before, to go back to (the switch 'rejoin'). */
  private sent = new Map<number, AirJob>();
  /** The watch over the target such a group was left on for want of a raider in sight: not an order of the player's. */
  private idle = new Map<number, AirJob>();
  /** A strike on ships (ships.ts, ruling 238): the ships under attack, and what the guns' toll is scaled by once carrier groups fly at their own heights. */
  private sea: ShipBook | null = null;
  private flakNorm = 1;
  /**
   * A raid on troops (release 2; the design director, 24 November 2026 22:28Z): the troops under the raid and what the
   * campaign's own law has earned on them so far (troops.ts). The bombers count as they drop; the raid's fighters count
   * as they complete their passes on the troops, and pay the ground fire the raid card expects of them as they fly
   * those passes. Null for any other raid, and then nothing below is ever read or written.
   */
  private troops: TroopBook | null = null;
  /** Each fighter group's passes on the troops; the fighters that have strafed so far, as the campaign counts them. */
  private strafing = new Map<number, Strafing>();
  private strafed = 0;
  /**
   * With the strafers' rule on: each of the raid's fighter groups, and the defending fighter groups it has been in contact
   * with so far (carries). Read by nothing else, and never kept: no view, outcome or save has it. Named metBy apart from
   * 1.5.2's `met` (the break-off test's set of groups that have met an enemy) when release 2 joined the two.
   */
  private metBy = new Map<number, Set<number>>();
  /**
   * With the strafers' rule on: the raid's fighter groups that read no fight carried at their go-down (or between their
   * passes) and turned for home, gone for the raid (the design director, 25 November 2026 19:09Z, item 2: "a group that
   * reads 0 there turns for home and is gone for the raid, and no later share brings it back"). Made only with the rule
   * on, at the first such group; read by nothing else, and never kept: no view, outcome, digest or save has it.
   */
  private gone: Set<number> | null = null;
  /**
   * With the strafers' rule on: by campaign group id, the fighters each group's completed passes counted on the troops
   * (the report's words, the UI director 19:10Z A5). It goes out only in the outcome of a raid on troops with the rule on.
   */
  private booked = new Map<number, number>();
  /**
   * With the strafers' rule on: by campaign group id, what ended a group's strafing short, as the battle knows it, for
   * the report's words (the UI director, 25 November 2026 21:22Z, j and k, and 21:28Z): 'short', a group with the reach
   * that bingo turned for home before its go-down; 'fuel', one that bingo turned for home after its go-down, before its
   * passes were over; 'caught', one a defending fighter group caught on its passes (or on its way down to them) whose
   * passes the catch ended (cleared again when it makes a pass after it). Read by nothing in the battle; out only in the
   * outcome of a raid on troops with the rule on, and only when not empty.
   */
  private ended = new Map<number, 'short' | 'fuel' | 'caught'>();
  /** The raid's fighter groups ordered to stay with the bombers (or given any other order): they never go down on their own. */
  private keepUp = new Set<number>();
  /** The bomber box each of the raid's fighter groups was last escorting (it goes down once that box has bombed). */
  private escorted = new Map<number, number>();
  /** The ground fire each strafing group is owed this tick, from the passes it flew (paid in wear, as the guns' toll is). */
  private fireDue = new Map<number, number>();
  /** The ground fire owed for each fighter that flies a whole pass's share: the card's 'fire' over the fighters it weighed. */
  private fireEach = 0;
  /** With the strafers' rule on: the campaign groups charged the ground fire, and what it charged them. */
  private firedOn = new Set<number>();
  private fireOwed = 0;
  /** The lane the passes run down: through the middle of the troops, along their road where they march. */
  private lane = { x: 0, y: 0, dx: 0, dy: 1 };
  /** Battle seconds of the first contact, null before it (the view's contact, as land's). */
  private metAt: number | null = null;
  /** The defending groups whose staff has weighed its climb (once each: a group that has dived is never sent back up). */
  private risen = new Set<number>();
  /** A split defence's pool (arm): each group's weight, by which it shares what the defence still in the fight has left. */
  private pool: Map<number, number> | null = null;
  /** In a fight for the sky, the losses each side can deal over the battle (arm), by which the defence keeps up (drawIn). */
  private sky: { att: number; def: number } | null = null;
  /** The part of a defending fighter's fight that is for bombers (arm). */
  private onBoxes = 0;
  /** The escorts that have fought the defence, each with the box it was escorting: one fought out still counts over it (tied). */
  private foughtFor = new Map<number, number>();
  /**
   * For the pilots the 3D game flies (Brian, 20 November 2026: "lets work on the ai for the fighter pilots. they were
   * kinda just flying around doing nothing"; "super realistic and meaningful and everyone has high AI iq"). Shown, never
   * counted: the enemy group each fighter group is making for this tick (aim), so its flights can take up their
   * places for the attack before the groups meet; and how good its pilots are, 0 to 1, from its readiness and its
   * leader, which the scene reads for how close they press, how quickly they see a fighter behind them and how well a
   * wingman holds on to his leader.
   */
  private after = new Map<number, number>();
  private skill = new Map<number, number>();
  /**
   * The air battle's own rule switches as the battle began (rules.ts; the rules helper's items 19, 21 and 22 of Brian's
   * list of 11 December 2026): read once, so a battle is fought to its end by the rules it opened with. All off, the
   * battle is the one it always was.
   */
  readonly rules: Record<AirRule, boolean>;
  /** The groups that are not their side's lead nation's, by campaign id: their own country's word (ForceTicket.adj). */
  private readonly allies = new Map<number, string>();
  /**
   * (Switch 'day', day.ts) The day the battle drew, null off: the cloud as counted, each defending group's controller
   * and each escort's rendezvous (by group id), and the groups told as well led or ragged at their first fight.
   */
  private day: { cloud: DayCloud | null; raid: boolean; control: Map<number, DayDraw>; meet: Map<number, DayDraw>; well: number[]; ragged: number[]; met: Set<number>; from: Map<number, Band> } | null = null;
  /** (Switch 'day') Groups held back: by group id, how long (battle seconds), until when (null: from when it is scrambled), and whether it waits on the ground. */
  private holds = new Map<number, { kind: 'control' | 'meet'; how: string; delay: number; at: number | null; ground: boolean }>();
  /**
   * (Release 2, a night raid flown by the player: night.ts) The night's flares, searchlights and corkscrews; null for any
   * other battle, and then nothing below that asks for it does anything. 'nightKit': what the whole defence had for the
   * bombers as it was armed, of which the night fighters the flares draw in are given a share.
   */
  private night: NightBook | null = null;
  private nightKit = 0;
  private litTold = new Set<number>();
  /** (Switch 'day') Escorts going after their bombers after a late rendezvous, until they reach their box. */
  private catching = new Set<number>();
  /**
   * (Switch 'aces', aces.ts) The aces in the air by battle group, each group's share of its side's fight as its aces
   * made it, the veteran crews' share of each box and how much less it is hit for them, and the veteran lines told.
   * The aces' own throws (who scored, who fell) come from a stream of their own (fork 97). All empty off.
   */
  private aces = new Map<number, AceLive[]>();
  private aceM = new Map<number, number>();
  private aceRng: Rng | null = null;
  /**
   * (Switch 'crash', crash.ts) The bombers about to be struck by one going down, until each is; the ways down through
   * the box are flown from a stream of their own (fork 101). Null off.
   */
  private crashRng: Rng | null = null;
  private strikes: Struck[] = [];
  private vets = new Map<number, number>();
  private vetHold = new Map<number, number>();
  private vetTold = new Set<string>();
  /**
   * Shown only (types.ts AirShown, built by shownMore): what the view's 'fight', 'rise' and 'bounce' need from the tick
   * before. 'at': each group's point and height as the last tick ended; 'waited': the groups still on the ground then;
   * 'rise': the view second each group was scrambled, while it climbs; 'dive': each group's dive from above, while its
   * edge lasts. Written and read by shownMore alone: no rule reads it, and a battle not shown never fills it.
   */
  private shownKept = {
    at: new Map<number, { x: number; y: number; alt: number }>(),
    waited: new Set<number>(),
    rise: new Map<number, number>(),
    dive: new Map<number, { at: number; from: number; to: number; edge: number }>(),
  };

  constructor(ticket: FieldTicket<AirPlace>, opts: { show?: boolean; look?: number } = {}) {
    this.ticket = ticket;
    this.place = ticket.place;
    this.show = opts.show ?? true;
    this.look = Math.max(1, opts.look ?? airDrawn());
    this.when = ticket.place.when ?? { year: 1939, month: 8 };
    this.rules = airRules();
    this.rng = new Rng(ticket.seed);
    this.fallRng = this.rng.fork(7);
    this.lossRng = this.rng.fork(11);
    this.rolls = { rail: this.rng.fork(13).next(), ruin: this.rng.fork(17).next() };
    this.stragRng = this.rng.fork(19);
    this.passRng = this.rng.fork(23);
    // 29 and 31 are the ship strikes' (the Pearl Harbor and Midway rules, ships.ts): the looks keep clear of them.
    this.lookRng = this.rng.fork(41);
    this.stragLook = this.rng.fork(43);
    this.hitRng = this.rng.fork(47);
    // 53 is the crews' (fates.ts: the men past the fifth). 59: which bomber by name a loss is, or falls out.
    this.seatRng = this.rng.fork(59);
    this.beatRng = this.rng.fork(61);
    // 67 is the troops' layout (troops.ts) and 71 their looks. 73: which bomber's gunners a fighter booked to a box is.
    this.gunRng = this.rng.fork(73);
    this.ai = { att: !ticket.att.human, def: !ticket.def.human };
    const T = SKY.target;
    this.zones = [
      { id: 1, kind: 'air:target', x: T.x, y: T.y, r: T.r, until: Infinity },
      { id: 2, kind: 'air:flak', x: T.x, y: T.y, r: SKY.flakR, until: Infinity, side: 'def' },
    ];
    // The time a box spends in the flak ring on the staff's run, in to where it drops (it holds the run from the edge
    // of the target ring). The guns' share of the bombers is spread over it: the raid card counts every bomber the
    // guns bring down as one that never bombed, so they fire at the boxes on the run in. Escorts are under the guns
    // in and out.
    this.flakIn = (SKY.flakR - SKY.target.r) / SKY.speed.bmr + SKY.run;
    this.flakT = (2 * (SKY.flakR - SKY.target.r)) / SKY.speed.bmr + 2 * SKY.run;
    // One scale for the whole battle (Brian, 21 November 2026: the numbers "proportionate and realistic"): every model
    // stands for the same number of aircraft, whichever group it flies in, so the picture shows the true odds.
    let all = 0;
    for (const side of ['att', 'def'] as Side[]) for (const f of ticket[side].forces) if (this.place.starts[f.corps]) all += Math.max(0, f.men);
    // How many that is depends only on who draws it (the 3D game's budget or the browser page's): drawing never moves a count.
    this.per = Math.max(1, Math.ceil(all / this.look));
    let id = 1;
    for (const side of ['att', 'def'] as Side[]) {
      for (const f of ticket[side].forces) {
        if (f.adj) this.allies.set(f.corps, f.adj);
        const s = this.place.starts[f.corps];
        if (!s) continue;
        const kind = f.kind === 'bmr' ? 'bmr' : 'ftr';
        const mor = clamp01(SKY.morale.base + SKY.morale.ready * f.org);
        const model = this.place.models?.[f.nat]?.[kind] ?? (kind === 'bmr' ? `Bomber:${f.nat}` : `Fighter:${f.nat}`);
        const way = kind === 'ftr' ? fighterWay(f.nat, this.when) : { form: 'box' as const, style: null };
        const u: AirUnit = {
          id: id++, side, corps: f.corps, nat: f.nat, kind, name: f.name,
          x: s.x + (kind === 'bmr' ? 0 : 1_500 * (side === 'att' ? 1 : 0)), y: s.y,
          // Defenders face the target they rise to cover; a fleet's own cover, already out over it, faces the strike (S1).
          face: side === 'att' ? 0 : s.over ? bearing(T.x, T.y, s.x, s.y) : bearing(s.x, s.y, T.x, T.y),
          str: 1, mor, state: 'steady', men0: f.men, ...this.drawn(kind, f.men), act: s.wait ? 'idle' : 'march', speed: 0,
          air: kind, n: f.men, n0: f.men, band: s.band, to: s.band, alt: s.wait ? 0 : SKY.bands.alt[s.band], climbT: 0,
          fuel: kind === 'ftr' ? s.fuel : SKY.fuel.home, fuel0: kind === 'ftr' ? s.fuel : SKY.fuel.home,
          job: s.wait ? { do: 'wait' } : side === 'att' && kind === 'bmr' ? { do: 'route' } : { do: 'patrol', x: s.x, y: s.y },
          q: kind === 'bmr' ? 1 : this.place.worth[side], bounce: 0, run: 0, dropped: 0, jettisoned: false, shot: 0, owed: 0, back: 0,
          contacts: [], vig: 1, kit: { ftr: 0, bmr: 0 }, kit0: 0, luck: 1, lane: 0, homeX: s.x, homeY: side === 'att' ? -5_000 : s.y,
          model, form: way.form, style: way.style, fire: [], strag: [], away: 0,
        };
        this.units.push(u);
        if (kind === 'ftr') this.skill.set(u.id, Math.round(clamp01(SKY.pilots.base + SKY.pilots.leader * f.xp + SKY.pilots.ready * f.org) * 100) / 100);
      }
    }
    // (Switch 'units', squadrons.ts; Brian, 11 December 2026: "the fighter wings are too big with 100 fighters") A
    // campaign fighter group bigger than one and a half of its air force's tactical groups comes up as its Gruppen,
    // wings or groups, each its own air group of the battle; the count is the campaign's.
    if (this.rules.units) this.spreadParts(splitUnits(this.units, (n) => this.drawn('ftr', n), () => id++));
    // A strike on ships: each carrier group's bombers split by kind, and the ships under attack with the battle's throws.
    if (this.place.ships) {
      const sp = splitWings(this.units, this.place.ships, (n) => this.drawn('bmr', n), () => id++);
      this.units = sp.units;
      this.flakNorm = sp.flakNorm;
      const boxes = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
      this.sea = new ShipBook(this.place.ships, this.rng.fork(29), this.rng.fork(31), boxes.reduce((t, u) => t + u.n, 0), this.ticket.def.human ? this.ticket.def.nat : null);
    }
    // A raid on troops: the army under it, its looks on a stream of their own that no count reads (fork 71; 67 is the
    // ticket's, which laid the pieces), and the lane the fighters' passes run down.
    if (this.place.marks) {
      this.troops = new TroopBook(this.place.marks, this.rng.fork(71));
      this.lane = laneOf(this.place.marks.pieces, this.place.marks.road);
    }
    for (const u of this.units) {
      const B = u.air === 'bmr' ? this.place.bombers?.[u.corps] : undefined;
      // A carrier group's bombers split by kind fly as several boxes of one group: those are not known one by one.
      if (!B || !B.seats.length || this.units.some((x) => x !== u && x.air === 'bmr' && x.corps === u.corps)) continue;
      const k = Math.min(u.n0, B.seats.length);
      this.seated.set(u.id, { all: B.seats, told: B.told, flown: B.flown, form: Array.from({ length: k }, (_, i) => i), away: [], spare: u.n0 - k, fell: [], shot: new Map() });
    }
    // The raid comes on as one stream: its bomber boxes side by side on one line to the target, the escorts with them.
    const raid = this.units.filter((u) => u.side === 'att');
    if (raid.length) {
      const entry = raid.reduce((s, u) => s + u.x, 0) / raid.length;
      const boxes = raid.filter((u) => u.air === 'bmr');
      boxes.forEach((u, k) => { u.lane = (k - (boxes.length - 1) / 2) * SKY.stream; u.x = entry + u.lane; u.homeX = u.x; });
      raid.filter((u) => u.air === 'ftr').forEach((u, k) => { u.x = entry + (k % 2 ? 1 : -1) * (SKY.escort.close + Math.floor(k / 2) * 600); u.homeX = u.x; });
      // Each wing's quarry, carriers first (the tactics panel's S2): where the 3D bends its run, and where its hits land.
      this.sea?.aim(boxes);
    }
    this.deal();
    this.arm();
    // (A night raid: its own stream, fork 101, taken only here, so no other battle's throws move.)
    if (this.place.dark) {
      // (With the campaign's weather on, cloud over the target hides the raid from the lights altogether, as the raid
      // card says: 'The searchlights cannot see the bombers through it.')
      const c = this.place.cloud, hidden = !!c?.weather && c.weather !== 'clear';
      this.night = new NightBook(this.place.dark, hidden ? 1 : c?.cover ?? 0, this.rng.fork(101));
      this.nightKit = this.units.reduce((t, u) => t + (u.side === 'def' ? u.kit.bmr : 0), 0);
    }
    // (Switch 'aces', aces.ts; Brian, 11 December 2026: aces and veteran crews "perform better ... distinct difference")
    if (this.rules.aces) this.layAces();
    // (Switch 'crash', crash.ts; Brian, 25 December 2026) One going down out of control may run into another.
    if (this.rules.crash) this.crashRng = new Rng(ticket.seed).fork(101);
    // The ground fire on the strafing fighters: the card's share of the raid's fighter losses ('fire', forecastAir: the
    // ground fire's share of every fighter it weighed), owed by each fighter for each pass it flies, so a raid whose
    // fighters all fly all their passes pays on average what the card said, and one whose fighters never go down none.
    if (this.troops) {
      const E = this.units.reduce((t, u) => t + (u.side === 'att' && u.air === 'ftr' ? u.n0 * reachOf(u) : 0), 0);
      this.fireEach = E > 0 ? (this.place.forecast.fire ?? 0) / E : 0;
      // (The strafers' rule, campaign/strafers.ts: each fighter that goes down pays the campaign's own share, as the card
      // charged each one it expected to go down; those without the reach never go down.)
      if (this.place.marks?.law.reach) this.fireEach = this.place.marks.law.fire;
    }
    // Both sides start on the staff's plan; the player changes what he likes before or after he starts the clock.
    this.think('att', true);
    this.think('def', true);
    // Each escort starts at the station its role gives it: top cover a band above its box and behind it, the sweep
    // ahead of it (the close escort is already beside it). The staff's reckoning at the start sees them there.
    for (const u of raid) {
      if (u.job.do !== 'escort' || u.job.close) continue;
      const b = this.unit(u.job.on)!, hd = bearing(b.x, b.y, SKY.target.x, SKY.target.y);
      const d = u.job.top ? -SKY.escort.behind : SKY.escort.ahead;
      u.x = b.x + Math.sin(hd) * d; u.y = Math.max(0, b.y + Math.cos(hd) * d); u.homeX = u.x;
      if (u.job.top) { u.band = u.to; u.alt = SKY.bands.alt[u.band]; }
    }
    // (Switch 'day', day.ts; Brian, 11 December 2026: "I don't want every outcome of every air battle to be exactly the
    // same") The day's cloud, controllers and rendezvous, from a stream of their own (fork 89): each group's fight as the
    // day lets it be, and those held back held. The bombs fall as the cloud lets them, here as in the campaign (FoughtAir.day).
    if (this.rules.day) {
      this.day = this.layDay();
      const aim = this.day.cloud?.aim ?? 1;
      if (this.place.bombs && aim !== 1) this.place = { ...this.place, bombs: { ...this.place.bombs, hit: this.place.bombs.hit * aim } };
      this.sea?.sky(aim);
    }
    this.start = this.expect();
    for (const u of this.units) this.mor0.set(u.id, u.mor);
    this.through0 = this.throughNow(this.place.forecast.bmr);
    // The opening view carries what the 3D game reads as the first tick gives it (the aircraft, tactics, a box's
    // strike): the scene builds every group from that view. Nothing has moved yet and no box has a straggler, so with
    // no time passed this sets only each group's 'extra', which the battle never reads, and draws no throw.
    if (this.show) for (const u of this.units) this.shown(u, 0);
    if (this.show) this.shownMore();
  }

  /**
   * How a group of n aircraft is drawn: how many models, one for every 'per' aircraft, in a box of w by d metres.
   * 'per' is the battle's own (the constructor: all the aircraft sent up over the battle's budget), the same for every
   * group, so a group of 160 shows about seven times the models of a group of 24. No group is cut down or made up to a
   * size. The box is one box's worth at most (SKY.look.box, AR2): more models fly as more boxes in trail ('boxes' in
   * the view's extra), never as one ever wider line abreast.
   */
  private drawn(kind: 'ftr' | 'bmr', n: number): { figures0: number; figures: number; per: number; w: number; d: number } {
    const L = SKY.look, per = this.per, figures = Math.max(1, Math.ceil(n / per));
    const box = Math.min(figures, L.box[kind]);
    const rows = Math.min(L.rows[kind], box), cols = Math.ceil(box / rows);
    return { figures0: figures, figures, per, w: cols * L.gap[kind], d: rows * L.gap[kind] };
  }

  /**
   * (Switch 'units', squadrons.ts) A campaign fighter group come up as its tactical groups: each has its group's pilots
   * (skill), and a defender's each its own airfield, along the ring its group's stands on round the target, a fifth of a
   * radian apart, nearer and farther by turns, as a Geschwader's Gruppen flew from fields of their own (I./JG 1 at one,
   * II./JG 1 at the next) and so came up to the raid one after another. A fleet's own cover over its ships stands abreast
   * there. The raid's own parts are laid in the stream with its other escorts (below). No throw is drawn.
   */
  private spreadParts(sp: { units: AirUnit[]; parts: Map<number, AirUnit[]> }): void {
    this.units = sp.units;
    const T = SKY.target, P = SKY.parts;
    for (const group of sp.parts.values()) {
      const K = group.length, u0 = group[0];
      const x0 = u0.x, y0 = u0.y, r0 = dist(x0, y0, T.x, T.y), a0 = Math.atan2(y0 - T.y, x0 - T.x);
      const sk = this.skill.get(u0.id);
      group.forEach((v, j) => {
        if (sk !== undefined) this.skill.set(v.id, sk);
        if (v.side !== 'def') return;
        const off = j - (K - 1) / 2;
        let x: number, y: number;
        if (this.place.starts[v.corps]?.over || r0 < 1) {
          // (abreast of its fellows, across the line from the target to where it stands)
          const across = a0 + Math.PI / 2;
          x = x0 + Math.cos(across) * off * P.abreast; y = y0 + Math.sin(across) * off * P.abreast;
        } else {
          const a = a0 + off * P.arc, r = Math.max(SKY.contact.day * 2, r0 + (j % 2 ? P.step : -P.step) * (K > 1 ? 1 : 0));
          x = T.x + Math.cos(a) * r; y = T.y + Math.sin(a) * r;
        }
        v.x = Math.max(P.edge, Math.min(SKY.w - P.edge, x)); v.y = Math.max(P.edge, Math.min(SKY.h - P.edge, y));
        v.homeX = v.x; v.homeY = v.y;
        if (v.job.do === 'patrol') v.job = { do: 'patrol', x: v.x, y: v.y };
        v.face = this.place.starts[v.corps]?.over ? v.face : bearing(v.x, v.y, T.x, T.y);
      });
    }
  }

  /**
   * (Switch 'day', day.ts) The battle's day, drawn once as it opens from a stream of its own (fork 89 of its seed; no
   * other throw moves): the cloud over the target as it counts (every group's fight x find: the fewer the defence finds,
   * the less either side does), each defending fighter group's controller and each escort's rendezvous (its fight x
   * its row's share, and those held back held for a share of the bombers' time to the target). Told as it stands:
   * the cloud and any group already in the air held back now, those on the ground as they are scrambled.
   */
  private layDay(): NonNullable<AirSim['day']> {
    const P = this.place, T = SKY.target, rng = new Rng(this.ticket.seed).fork(89);
    const raid = this.units.some((u) => u.side === 'att' && u.air === 'bmr');
    const cloud = P.cloud ? cloudDay(P.cloud) : null;
    const find = cloud?.find ?? 1;
    // The bombers' time to the target (battle seconds), or with no bombers the raid's fighters'.
    const lead = this.units.filter((u) => u.side === 'att' && (raid ? u.air === 'bmr' : true));
    const toT = lead.length ? Math.max(...lead.map((u) => dist(u.x, u.y, T.x, T.y) / ((u.air === 'bmr' ? SKY.speed.bmr : SKY.speed.ftr) * SKY.scale))) : 0;
    const control = new Map<number, DayDraw>(), meet = new Map<number, DayDraw>();
    for (const u of this.units) {
      if (u.air !== 'ftr') continue;
      const table = u.side === 'def' ? DAY.control : u.job.do === 'escort' ? DAY.meet : null;
      if (!table) continue;
      // (One draw for each tactical group it is: a Geschwader's Gruppen each had their own controller.)
      const d = drawRows(table, Array.from({ length: partsOf(u.n0, u.nat) }, () => [rng.next(), rng.next()] as [number, number]));
      (u.side === 'def' ? control : meet).set(u.id, d);
      if (d.hold > 0 && toT > 0) {
        const ground = u.job.do === 'wait';
        // (An escort late at the rendezvous: its hold is how long its bombers fly without it. Held h, it then closes on
        // them at the fighters' speed less the bombers', so it is away h x ftr / (ftr - bmr) in all: it is held that
        // share of the time, not the whole, or a 'late' escort found its bombers only past the target.)
        const away = u.side === 'def' ? 1 : (SKY.speed.ftr - SKY.speed.bmr) / SKY.speed.ftr;
        const delay = Math.round(d.hold * toT * away * 10) / 10;
        this.holds.set(u.id, { kind: u.side === 'def' ? 'control' : 'meet', how: d.how, delay, at: ground ? null : delay, ground });
      }
    }
    for (const u of this.units) {
      const m = find * (control.get(u.id)?.kit ?? 1) * (meet.get(u.id)?.kit ?? 1);
      if (m === 1) continue;
      u.kit = { ftr: u.kit.ftr * m, bmr: u.kit.bmr * m };
      u.kit0 = u.kit.ftr + u.kit.bmr;
    }
    if (cloud) this.say('air:day', null, cloudWords(placeName(P.name), this.when.month, cloud, raid), { x: T.x, y: T.y, day: 'cloud', cover: cloud.cover, find: cloud.find, aim: cloud.aim });
    for (const [id, h] of this.holds) {
      if (h.ground) continue;
      const u = this.unit(id)!;
      const box = u.job.do === 'escort' && u.job.on !== undefined ? this.unit(u.job.on) : undefined;
      const words = h.kind === 'meet' ? meetWords(h.how, 'held', box ? subjectOf(this.called(box)).whom : 'the bombers') : controlWords(h.how, false, 'held');
      if (this.knows(u)) this.say('air:day', u, told(this.called(u), words), { day: h.kind, how: h.how, hold: h.delay });
    }
    return { cloud, raid, control, meet, well: [], ragged: [], met: new Set(), from: new Map() };
  }

  /** (Switch 'day') Whether a group is held back now: on the ground (it waits there) or orbiting where it is. */
  private heldNow(u: AirUnit): boolean {
    if (!this.holds.size) return false;
    const h = this.holds.get(u.id);
    return !!h && h.at !== null && this.t < h.at;
  }

  /** (Switch 'day') Lets go each group whose hold is over, and tells an escort that has caught up with its bombers. */
  private dayHolds(): void {
    let up = false;
    for (const [id, h] of [...this.holds]) {
      if (h.at === null || this.t < h.at) continue;
      this.holds.delete(id);
      const u = this.unit(id);
      if (!u || off(u)) continue;
      if (h.ground) {
        u.job = { do: 'patrol', x: SKY.target.x, y: SKY.target.y };
        u.band = 0; u.to = 1; u.alt = SKY.bands.alt[0];
        up = true;
      }
      const words = h.kind === 'meet' ? meetWords(h.how, 'go', '') : controlWords(h.how, h.ground, 'go');
      if (this.knows(u)) this.say('air:day', u, told(this.called(u), words), { day: h.kind, how: h.how }, h.ground ? C.scramble : undefined);
      if (h.kind === 'meet') this.catching.add(id);
    }
    if (up) this.think('def');
    for (const id of [...this.catching]) {
      const u = this.unit(id), box = u && u.job.do === 'escort' && u.job.on !== undefined ? this.unit(u.job.on) : undefined;
      if (!u || off(u) || !box || off(box) || u.job.do !== 'escort') { this.catching.delete(id); continue; }
      if (dist(u.x, u.y, box.x, box.y) > SKY.escort.near) continue;
      this.catching.delete(id);
      if (this.knows(u)) this.say('air:day', u, told(this.called(u), meetWords('late', 'met', subjectOf(this.called(box)).whom)), { day: 'meet', with: box.id });
    }
  }

  /** (Switch 'day') A group's first fight: its leaders that day (its luck, told when well off even) and a defender its controller brought in well. Once each. */
  private dayMet(x: AirUnit): void {
    const D = this.day!;
    if (D.met.has(x.id)) return;
    D.met.add(x.id);
    const lead = leadWords(x.air === 'bmr', x.luck);
    const c = D.control.get(x.id);
    const well = c ? controlWords(c.how, false, 'met') : '';
    if (lead) {
      (x.luck > 1 ? D.well : D.ragged).push(x.id);
      this.say('air:day', x, told(this.called(x), well ? placedAndLed(x.luck) : lead), { day: 'lead', luck: Math.round(x.luck * 100) / 100, ...(well ? { how: c!.how } : {}) });
    } else if (well) this.say('air:day', x, told(this.called(x), well), { day: 'control', how: c!.how });
  }

  /** (Switch 'day') What the day did, for the after card (day.ts dayLines). */
  private dayTold(): string[] {
    const D = this.day!;
    const name = (id: number): string => { const u = this.unit(id); return u ? subjectOf(u.name).whom : ''; };
    const rows = (m: Map<number, DayDraw>): [string, string][] => [...m].map(([id, d]) => [name(id), d.how] as [string, string]);
    return dayLines({
      place: placeName(this.place.name), month: this.when.month, cloud: D.cloud, raid: D.raid,
      control: rows(D.control), meet: rows(D.meet), well: D.well.map(name), ragged: D.ragged.map(name), adj: this.ticket.def.adj, night: !!this.night,
      bombed: this.units.filter((u) => u.dropped > 0 && D.from.has(u.id)).map((u) => ({ n: u.dropped, from: D.from.get(u.id)! })),
    });
  }

  /**
   * (Switch 'aces', aces.ts) The aces the ticket brought (place.aces), each campaign group's shared over its tactical
   * groups in turn, and the veteran crews of each box. An ace-led group's share of its side's fight is its pilots'
   * rates over a common pilot's ((n - aces + their rates) / n), the side's whole kept at the card's; a box's gunners
   * hit harder and the box is hit less for its veteran crews, the raid's whole kept. No throw is drawn here.
   */
  private layAces(): void {
    const P = this.place;
    this.aceRng = new Rng(this.ticket.seed).fork(97);
    if (P.aces) for (const [corps, list] of Object.entries(P.aces)) {
      const parts = this.units.filter((u) => u.corps === Number(corps) && u.air === 'ftr');
      list.forEach((a, k) => {
        const u = parts[k % Math.max(1, parts.length)];
        if (!u) return;
        this.aces.set(u.id, [...(this.aces.get(u.id) ?? []), { ...a, scored: 0, by: {}, fell: false, back: false }]);
      });
    }
    for (const side of ['att', 'def'] as Side[]) {
      const F = this.units.filter((u) => u.side === side && u.air === 'ftr');
      const W = F.reduce((t, u) => t + this.weight(u, u.n0), 0);
      if (W <= 0 || !F.some((u) => this.aces.has(u.id))) continue;
      const M = F.reduce((t, u) => t + this.weight(u, u.n0) * this.aceMul(u), 0) / W;
      for (const u of F) {
        const m = this.aceMul(u), k = m / M;
        u.kit = { ftr: u.kit.ftr * k, bmr: u.kit.bmr * k };
        u.kit0 = u.kit.ftr + u.kit.bmr;
        if (this.pool?.has(u.id)) this.pool.set(u.id, this.pool.get(u.id)! * m);
        this.aceM.set(u.id, m);
      }
    }
    // The veteran crews: those of each box's bombers by name who have flown the share of their tour (ACES.vet.from).
    const V = ACES.vet, boxes = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
    for (const b of boxes) {
      const B = this.seated.get(b.id);
      if (!B) continue;
      const n = B.form.filter((k) => B.all[k].crew >= V.from * tourOf(b.nat)).length;
      if (n > 0) this.vets.set(b.id, n);
      // Within the box, a veteran crew is the less likely to be the one lost (names only: the box's count is the box's).
      if (n > 0) B.all = B.all.map((x) => (x.crew >= V.from * tourOf(b.nat) ? { ...x, risk: x.risk * V.risk } : x));
    }
    if (!this.vets.size) return;
    const share = (b: AirUnit): number => (this.vets.get(b.id) ?? 0) / Math.max(1, b.n0);
    const N = boxes.reduce((t, b) => t + b.n0, 0);
    const gMean = boxes.reduce((t, b) => t + b.n0 * (1 + V.guns * share(b)), 0) / N;
    const hMean = boxes.reduce((t, b) => t + b.n0 * (1 - V.hold * share(b)), 0) / N;
    for (const b of boxes) {
      b.kit = { ftr: b.kit.ftr * (1 + V.guns * share(b)) / gMean, bmr: b.kit.bmr };
      b.kit0 = b.kit.ftr + b.kit.bmr;
      this.vetHold.set(b.id, (1 - V.hold * share(b)) / hMean);
    }
  }

  /** (Switch 'aces') A group's pilots' rate over as many common pilots: its living aces' rates in place of theirs. */
  private aceMul(u: AirUnit): number {
    const up = (this.aces.get(u.id) ?? []).filter((a) => !a.fell);
    if (!up.length || u.n0 <= 0) return 1;
    return Math.max(1, u.n0 - up.length + up.reduce((t, a) => t + a.r, 0)) / u.n0;
  }

  /**
   * (Switch 'aces') A loss's aces: the ace of the group it fell to who got it (each of its living aces by the rate he has
   * left against its common pilots'), and whether it was one of its own group's aces (each at ACES.fell beside a common
   * pilot). An ace lost takes his rate out of his group's fight from now on.
   */
  private aceLoss(u: AirUnit, by: number | 'flak' | null | undefined, back: boolean): { won?: AceLive; fell?: AceLive } | undefined {
    const R = this.aceRng!;
    let won: AceLive | undefined, fell: AceLive | undefined;
    const v = typeof by === 'number' ? this.unit(by) : undefined;
    const theirs = v && v.air === 'ftr' ? (this.aces.get(v.id) ?? []).filter((a) => !a.fell) : [];
    if (v && theirs.length) {
      const all = Math.max(0, v.n - theirs.length) + theirs.reduce((t, a) => t + aceLeft(a), 0);
      let x = R.next() * all;
      for (const a of theirs) { x -= aceLeft(a); if (x < 0) { won = a; break; } }
      if (won) { won.scored++; won.by[u.nat] = (won.by[u.nat] ?? 0) + 1; }
    }
    const mine = u.air === 'ftr' ? (this.aces.get(u.id) ?? []).filter((a) => !a.fell) : [];
    if (mine.length) {
      // (u.n is already the aircraft left: the one lost was among u.n + 1.)
      const all = Math.max(0, u.n + 1 - mine.length) + mine.length * ACES.fell;
      let x = R.next() * all;
      for (const a of mine) { x -= ACES.fell; if (x < 0) { fell = a; break; } }
      if (fell) {
        const m0 = this.aceM.get(u.id) ?? 1;
        fell.fell = true; fell.back = back;
        const m1 = this.aceMul(u), k = m1 / m0;
        u.kit = { ftr: u.kit.ftr * k, bmr: u.kit.bmr * k };
        if (this.pool?.has(u.id)) this.pool.set(u.id, this.pool.get(u.id)! * k);
        this.aceM.set(u.id, m1);
      }
    }
    return won || fell ? { ...(won ? { won } : {}), ...(fell ? { fell } : {}) } : undefined;
  }

  /** (Switch 'aces') The lines a loss gives: an ace who scored, an ace who fell, a veteran crew's gunners who scored, a veteran crew lost. */
  private aceSay(L: Loss): void {
    const { u } = L;
    const victim = u.air === 'bmr' ? this.aBomberOf(u, false) : aCraftOf(u.name, 'fighter', this.adjOf(u));
    const v = typeof L.by === 'number' ? this.unit(L.by) : undefined;
    if (L.ace?.won && v) this.say('air:ace', v, aceScoredWords(L.ace.won.name, subjectOf(v.name).whom, victim, L.ace.won.kills + L.ace.won.scored), { ace: { name: L.ace.won.name, kills: L.ace.won.kills + L.ace.won.scored, scored: true } });
    if (L.ace?.fell) this.say('air:ace', u, aceFellWords(L.ace.fell.name, subjectOf(u.name).whom, L.ace.fell.kills + L.ace.fell.scored, L.ace.fell.back), { ace: { name: L.ace.fell.name, kills: L.ace.fell.kills + L.ace.fell.scored, fell: true, back: L.ace.fell.back } });
    if (this.vetTold.size >= ACES.vet.lines) return;
    const V = ACES.vet;
    if (L.gun) {
      const B = this.seated.get(L.gun[0]), b = B?.all[L.gun[1]], box = this.unit(L.gun[0]);
      const key = `g${L.gun[0]}:${L.gun[1]}`;
      if (B && b && box && b.name && b.crew >= V.from * tourOf(box.nat) && !this.vetTold.has(key)) {
        this.vetTold.add(key);
        this.say('air:vet', box, vetScoredWords(b.name, b.crew, B.flown, victim), { bomber: toldOf(B, L.gun[1]), crew: b.crew });
      }
    }
    if (u.air === 'bmr' && L.seat >= 0) {
      const B = this.seated.get(u.id), b = B?.all[L.seat];
      // (one the battle already names as it goes, 'That was ...', is not named twice)
      const named = !!B && L.seat < SKY.named.lines && !!b?.name && b.missions >= B.told;
      if (B && b && b.name && !named && b.crew >= V.from * tourOf(u.nat)) {
        this.vetTold.add(`f${u.id}:${L.seat}`);
        this.say('air:vet', u, vetFellWords(b.name, b.crew, B.flown), { bomber: toldOf(B, L.seat), crew: b.crew });
      }
    }
  }

  /**
   * (Switch 'aces') A group's ace on its lead aircraft: its best living one by his record before the battle (so the one
   * painted stays the one painted while he lives, AirShow PickToFall), his victories now, and whose (those before this
   * battle counted as the enemy's of today's).
   */
  private aceView(u: AirUnit): { ace?: { name: string; kills: number; by: Record<string, number> } } {
    const a = (this.aces.get(u.id) ?? []).filter((x) => !x.fell).sort((x, y) => y.kills - x.kills)[0];
    if (!a) return {};
    const foe = this.ticket[u.side === 'att' ? 'def' : 'att'].nat;
    const by: Record<string, number> = { ...a.by };
    by[foe] = (by[foe] ?? 0) + a.kills;
    return { ace: { name: a.name, kills: a.kills + a.scored, by } };
  }

  /** (Switch 'aces') A box's veteran crews still in its formation. */
  private vetsFlying(b: AirUnit): number {
    const B = this.seated.get(b.id);
    if (!B) return 0;
    const tour = ACES.vet.from * tourOf(b.nat);
    return B.form.filter((k) => B.all[k].crew >= tour).length;
  }

  /** (Switch 'aces') What the battle hands back of its aces and veteran crews, and the after card's lines on them. */
  private acesBack(): { seen: AceBack[]; told: string[] } {
    const seen: (AceBack & { group: string; kills: number })[] = [];
    for (const [id, list] of this.aces) {
      const u = this.unit(id)!;
      for (const a of list) seen.push({ corps: a.corps, slot: a.slot, name: a.name, scored: a.scored, fell: a.fell, back: a.back, group: groupOf(subjectOf(u.name).whom), kills: a.kills + a.scored });
    }
    let flew = 0, shot = 0;
    const fell: { crew: number; told: string }[] = [];
    for (const [id, n] of this.vets) {
      flew += n;
      const u = this.unit(id)!, B = this.seated.get(id);
      if (!B) continue;
      const tour = ACES.vet.from * tourOf(u.nat);
      for (const k of B.fell) { const b = B.all[k]; if (b.crew >= tour) fell.push({ crew: b.crew, told: b.name ? `${b.name} (${b.crew} ${B.flown}s)` : `a crew of ${b.crew} ${B.flown}s` }); }
      // (what the veteran crews' own gunners brought down: gunnerOf's credit, seat by seat)
      for (const [k, by] of B.shot) if (B.all[k].crew >= tour) shot += Object.values(by).reduce((t, x) => t + x, 0);
    }
    return { seen: seen.map(({ corps, slot, name, scored, fell, back }) => ({ corps, slot, name, scored, fell, back })), told: aceLines({ aces: seen, vets: { flew, lost: fell.sort((x, y) => y.crew - x.crew).map((x) => x.told), shot } }) };
  }

  /** The boxes (a fighter group's squadrons) its models fly in now (AR2). */
  private boxesOf(u: AirUnit): number {
    return Math.max(u.figures > 0 ? 1 : 0, Math.ceil(u.figures / SKY.look.box[u.air]));
  }

  /**
   * The models a group shows after it loses one more aircraft (AR1, falls at the model's scale): its losses so far stand
   * for round(lost / per) models, so falls x per = losses over the battle. A straggler that was shown falling out is the
   * model that falls; one that was not shown brings none down. It keeps one model while it has an aircraft left, and
   * none once it has none: the last loss brings down whatever is left. At one model an aircraft it is the aircraft left.
   */
  private modelsAfter(u: AirUnit, s: Straggler | null, ahead = 0): number {
    if (u.n <= 0) return 0;
    const fell = u.figures0 - u.figures, owed = Math.floor((u.n0 - u.n) / u.per + 0.5);
    // (Switch 'aces': the loss that is the group's ace takes the model due next now, so that his painted aircraft can be
    // seen to go down; the next loss that would have taken it takes none, so the models stay the losses' share. Switch
    // 'crash': so do the two of a collision, which may take one more of them ahead.)
    const down = s ? (this.stragShown.delete(s.id) ? 1 : 0) : owed + ahead > fell ? 1 : 0;
    return Math.max(1, u.figures - down);
  }

  /**
   * A group's name in a dispatch: his own bare, as the tray has them; the enemy's with its country word first, as every
   * enemy named on the field (the UI director's ruling 226(7), carried to the air: "French Groupe de Chasse 3 is in a
   * fight."). With nobody's hand on either side, both bare; and never the nation word twice ("Polish Navy strike wing").
   */
  called(u: AirUnit): string {
    const adj = adjFor(u.name, this.adjOf(u));
    return adj ? `${adj} ${u.name}` : u.name;
  }

  /**
   * A group of the raid on troops in the strafers' lines (the UI director, 25 November 2026 21:22Z, g): its name by
   * theGroupName, the enemy's nation word after its "the" as called() places it ('the American 2nd Fighter Group',
   * 'French Groupement de Chasse 3'). Not capitalised: the line does that at the head of a sentence.
   */
  private groupName(u: AirUnit): string {
    const adj = adjFor(u.name, this.adjOf(u)), name = theGroupName(u.name);
    return !adj ? name : name.startsWith('the ') ? `the ${adj} ${u.name}` : `${adj} ${u.name}`;
  }

  /**
   * The enemy's nation word ('' for his own, and with nobody's hand on either side). Each line drops it where the name
   * already says it (names.ts adjFor), but it still marks the group as the enemy's ('a carrier fighter of the Brazilian Fleet').
   */
  private adjOf(u: AirUnit): string {
    const t = this.ticket;
    return t[u.side].human || !(t.att.human || t.def.human) ? '' : this.allies.get(u.corps) ?? t[u.side].adj;
  }

  /**
   * (Switch 'day'; the air battle tester, 26 December 2026: a raider was told at second 0 which enemy squadrons orbited
   * their beacon and which chased a feint.) Whether a side is told how a group's own control or rendezvous goes: its own
   * side only; with nobody's hand on either side, everybody.
   */
  private knows(u: AirUnit): boolean {
    const t = this.ticket;
    return t[u.side].human || !(t.att.human || t.def.human);
  }

  private say(what: FieldEvent['what'], u: AirUnit | null, text: string, extra?: Record<string, unknown>, cue?: string): void {
    const at = extra && typeof extra.x === 'number' ? { x: extra.x as number, y: extra.y as number } : u ? { x: u.x, y: u.y } : {};
    const e: FieldEvent = { t: this.t, what, text, ...(u ? { unit: u.id, side: u.side } : {}), ...at, ...(cue ? { cue } : {}), ...(extra ? { extra } : {}) };
    this.events.push(e);
    this.log.push(e);
  }

  unit(id: number): AirUnit | undefined { return this.units.find((u) => u.id === id); }

  // ---------------------------------------------------------------------------------------------------------------
  // The computer's orders. It plans for its own side every few seconds; for the player's side only once, at the start.

  private nearest(u: AirUnit, pred: (v: AirUnit) => boolean): AirUnit | null {
    let best: AirUnit | null = null, bd = Infinity;
    for (const v of this.units) {
      if (v.side === u.side || off(v) || !flying(v) || !pred(v) || !this.sees(u.side, v)) continue;
      const d = dist(u.x, u.y, v.x, v.y);
      if (d < bd) { bd = d; best = v; }
    }
    return best;
  }

  /**
   * The role a raid's k-th escort group flies (its fighter groups in order), by its nation's doctrine that month. Top
   * cover only from the third group (SKY.escort.topFrom): dealt to the second, its bounce moved the two-group raid's
   * fighter losses past a tenth of the card (the design director's fallback, ruling 237.2), and the record had it in
   * the large raids. The first two take the doctrine's other roles in its order.
   */
  private role(u: AirUnit): Role {
    // At stops 4 and 5 a computer raid orders its roles by its weight against the defence (the ticket's roles, styles.ts).
    const roles = this.place.roles?.[u.nat] ?? escortRoles(u.nat, this.when), from = SKY.escort.topFrom;
    const k = Math.max(0, this.units.filter((f) => f.side === 'att' && f.air === 'ftr').indexOf(u));
    const rest = roles.filter((r) => r !== 'top');
    if (k < from) return rest[k % rest.length];
    const top = roles.indexOf('top');
    return roles[(k - from + Math.max(0, top)) % roles.length];
  }

  private valid(u: AirUnit, job: AirJob): boolean {
    if (job.do === 'escort') { const b = this.unit(job.on); return !!b && !off(b) && b.side === u.side; }
    if (job.do === 'intercept') { const e = this.unit(job.on); return !!e && flying(e) && e.side !== u.side; }
    return true;
  }

  private think(side: Side, first = false, only?: Set<number>): void {
    for (const u of this.units) {
      if (only && !only.has(u.id)) continue;
      if (u.side !== side || off(u) || u.job.do === 'home' || u.job.do === 'wait' || u.state === 'routing') continue;
      if (u.air === 'bmr') { if (u.job.do !== 'route') u.job = { do: 'route' }; continue; }
      if (side === 'att') {
        // (A group on its passes on the troops keeps at them: the staff sent it down.)
        if (u.job.do === 'strafe') continue;
        if (!first && this.valid(u, u.job) && u.job.do !== 'patrol') continue;
        if (this.place.mission === 'superiority') { u.job = { do: 'hunt' }; continue; }
        // The escort, shared out over the bomber groups by their size, each group in the role its nation's doctrine gave
        // it that month: the raid's first escort group the first role, the second the next (ruling 237.2). A group whose
        // box is gone keeps its role with the next box.
        const boxes = this.units.filter((b) => b.side === 'att' && b.air === 'bmr' && !off(b));
        // With no bombers to see through, a raid on troops sends its fighters down on the troops (once each), each with
        // the fight it still carries; one with none goes home (goDown). (With the strafers' rule, only once it is free of
        // the air fight, the design director 16:04Z: "no enemy fighter is engaging that group". One still engaged keeps
        // its job and fights on; strafeDue, or this at a later think, sends it down, or home with none, once it is free.)
        // One without the reach to strafe, in a raid that never had a bomber, fights for the sky over the troops as in any
        // fight for the sky, which is what the staff's own raid books for it (sweepers; until 26 December 2026 it turned
        // for home as the battle opened, and a raid its card gave 99 in 100 was over in 4 seconds, lost).
        if (!boxes.length) {
          if (this.mayStrafe(u)) { if (this.troops!.law.reach && u.contacts.length) continue; this.goDown(u, null); }
          else if (this.sweepers() && !this.strafing.has(u.id) && !this.gone?.has(u.id)) u.job = { do: 'hunt' };
          else u.job = { do: 'home' };
          continue;
        }
        const load = (b: AirUnit): number => this.units.filter((f) => f.job.do === 'escort' && f.job.on === b.id).reduce((s, f) => s + f.n, 0) / b.n;
        const b = [...boxes].sort((x, y) => load(x) - load(y) || x.id - y.id)[0];
        const role = u.job.do === 'escort' ? roleOf(u.job) : this.role(u);
        u.job = { do: 'escort', on: b.id, close: role === 'close', ...(role === 'top' ? { top: true } : {}) };
        u.to = role === 'top' ? Math.min(2, b.band + 1) as Band : b.band;
      } else {
        // The defenders go for the bombers that have yet to drop; failing those, any raider still coming on. A group
        // its staff sent at the escort (deal) goes for the raid's nearest fighters still coming on while it has fight
        // left for fighters, and then as the rest do.
        const loaded = (v: AirUnit): boolean => !away(v) && v.air === 'bmr' && !v.dropped && !v.jettisoned;
        const escort = (v: AirUnit): boolean => !away(v) && v.air === 'ftr';
        const atEscort = u.def === 'escort' && u.kit.ftr > 0;
        const cur = u.job.do === 'intercept' ? this.unit(u.job.on) : undefined;
        // On its staff's climb, a group keeps no more than a band above its quarry, or it could never reach it: a box
        // that goes down a band takes the climbers down with it. Once it is back at the height every staff flies at
        // (band 1), it is no longer above the raid on its staff's climb, and is priced as any other group from there
        // (here if it is there already, otherwise in fly() when it gets there): a dive on the way down is still the
        // climb's own.
        const keep = (q: AirUnit | null | undefined): void => {
          if (!u.rise || !q || u.to <= q.band + 1) return;
          u.to = (q.band + 1) as Band;
          if (u.to <= 1 && u.band <= 1) u.rise = false;
        };
        if (!first && cur && this.valid(u, u.job) && (atEscort ? escort(cur) : loaded(cur))) { keep(cur); continue; }
        const want = u.kit.bmr > 0 || u.kit0 <= 0;
        const e = (atEscort ? this.nearest(u, escort) : null) ?? (want ? this.nearest(u, loaded) : null) ?? (cur && this.valid(u, u.job) && !away(cur) ? cur : null)
          ?? this.nearest(u, (v) => !away(v) && (v.air === 'ftr' ? u.kit.ftr > 0 || u.kit0 <= 0 : want));
        if (e) u.job = { do: 'intercept', on: e.id };
        else u.job = { do: 'patrol', x: SKY.target.x, y: SKY.target.y };
        // The staff meets the raid at its own height, or, warned in time, climbs above it first (climb). Height is
        // otherwise the player's to play: a group sent above the enemy dives on it (book.ts edge.bounce); the raid
        // card's odds already weigh radar and a late scramble.
        if (first) {
          const up = this.climb(u);
          if (up !== null) {
            u.to = up; u.rise = true;
            this.say('air:climb', u, told(this.called(u), this.place.starts[u.corps]?.over ? 'Warned by the lookouts, {n} [climbs|climb] to get above the strike.' : 'Warned by radar, {n} [climbs|climb] to get above the raid.'), { to: up });
          } else u.to = Math.max(u.to, 1) as Band;
        }
        keep(e);
      }
    }
    this.aimAll();
  }

  /**
   * The switch 'rejoin' (rules.ts), a side in the player's hand: a fighter group whose task is over takes up the next by
   * itself. Without it one whose quarry is beaten follows it home or circles where it was, and an escort whose bombers
   * are gone circles too, until the player sees it. A raid's group goes back to what it did before he sent it (its
   * bombers, or its hunt), a defender goes for the next raider still coming on, as its staff would send it (think). An
   * order that stands is never touched: a quarry still in the fight, a place to hold, a height, a hunt. Told only of a
   * group he sent.
   */
  private takeUp(side: Side): void {
    const free = new Set<number>();
    for (const u of this.units) {
      if (u.side !== side || u.air !== 'ftr' || off(u) || u.state === 'routing') continue;
      const j = u.job;
      if (j.do === 'escort' ? this.valid(u, j) : j.do !== 'intercept' && this.idle.get(u.id) !== j) continue;
      const e = j.do === 'intercept' ? this.unit(j.on) : undefined;
      if (e && flying(e) && !away(e)) continue;
      if (j.do !== 'intercept') this.sent.delete(u.id);
      free.add(u.id);
      if (side === 'def') continue;
      const was = this.sent.get(u.id), box = was?.do === 'escort' ? this.unit(was.on) : undefined;
      if (was?.do === 'hunt') u.job = { do: 'hunt' };
      else if (was?.do === 'escort' && box && this.valid(u, was)) {
        u.job = { ...was };
        u.to = (was.top ? Math.min(2, box.band + 1) : box.band) as Band;
      } else u.job = { do: 'patrol', x: u.x, y: u.y }; // (think deals it to a box, as at the start)
    }
    if (!free.size) return;
    this.think(side, false, free);
    for (const id of free) {
      const u = this.unit(id)!;
      if (u.job.do === 'patrol') this.idle.set(id, u.job);
      if (!this.sent.delete(id)) continue;
      if (u.job.do === 'escort') this.say('air:back', u, told(this.called(u), '{N} [goes|go] back to the bombers.'));
      else if (u.job.do === 'intercept') this.say('air:next', u, told(this.called(u), '{N} [turns|turn] on the next of the raiders.'));
    }
  }

  /**
   * The bomber box a fighter group has been given as its quarry (its job, by the computer or by the player's order):
   * one it is sent to intercept, while it is fighting. Null for any other job, and for a group gone, broken or homeward.
   */
  private quarryBox(u: AirUnit): AirUnit | null {
    if (u.air !== 'ftr' || off(u) || away(u) || u.job.do !== 'intercept') return null;
    const b = this.unit(u.job.on);
    return b && b.air === 'bmr' && b.side !== u.side && flying(b) ? b : null;
  }

  /**
   * R1: each fighter group given a bomber box as its quarry has the pass it will fly on it drawn then, once; again only
   * when its quarry changes. Called wherever a job is given (think, the player's attack) and before contact.
   */
  private aimAll(): void {
    for (const u of this.units) {
      if (u.air !== 'ftr') continue;
      const b = this.quarryBox(u);
      if ((b?.id ?? null) === (this.aimed.get(u.id) ?? null)) continue;
      if (!b) { this.aimed.delete(u.id); continue; }
      this.aimed.set(u.id, b.id);
      this.drawPass(u, b);
    }
  }

  /**
   * The pass a fighter group flies at a bomber box, by its doctrine against that bomber (doctrine.ts), from a stream of
   * its own for that fighter, that box and that draw: a fork of the battle's pass stream, which is never drawn on
   * itself, so when and in what order the passes are drawn moves no other throw. Never a count: it sets the beat of the
   * passes (beat), what the dispatches tell of a ram, and between flak and the fighters who a box's loss is booked to.
   */
  private drawPass(d: AirUnit, b: AirUnit): void {
    const key = `${d.id}:${b.id}`, n = this.passDraws.get(key) ?? 0;
    this.passDraws.set(key, n + 1);
    this.passes.set(key, pickPass(this.passRng.fork(hashString(`${key}:${n}`)), passesOn(d.nat, this.when, b.model, b.nat)));
  }

  /**
   * The staff's climb (the tactics panel's 5d): warned by radar of a day raid (or, over its own fleet, by the fleet's
   * lookouts: the tactics panel's S1), a computer defence's group climbs its
   * style's bands above the raid's highest box (its highest group, in a fight for the sky) before it meets it, if the
   * raid is far enough off for the climb to be done first; if not, it meets the raid at its height, as every staff did
   * before. Weighed once for each group, so a group that has dived is never sent back up. The climb is drawn, never
   * priced (b418): the card already counts every warned fighter up in time, so place_ takes its height as level and its
   * dive knocks no nerve. Null: no climb.
   */
  private climb(u: AirUnit): Band | null {
    const D = this.place.defence;
    // Warned: by radar, or, over its own fleet, by the fleet's lookouts (the tactics panel's S1); by day only.
    if (!D || D.climb <= 0 || this.place.night || !(this.place.radar || this.place.starts[u.corps]?.over) || this.risen.has(u.id)) return null;
    this.risen.add(u.id);
    const raid = this.units.filter((v) => v.side === 'att' && flying(v));
    const boxes = raid.filter((v) => v.air === 'bmr');
    if (!raid.length) return null;
    const to = Math.min(2, Math.max(...(boxes.length ? boxes : raid).map((v) => v.band)) + D.climb) as Band;
    if (to <= Math.max(1, u.band)) return null;
    // In time: closing at the raid's speed and its own climbing speed, the raid is still further off than the climb takes.
    const need = (to - u.band) * SKY.bands.climb - u.climbT;
    const near = Math.min(...raid.map((v) => dist(u.x, u.y, v.x, v.y))) - SKY.contact.day;
    const close = (boxes.length ? SKY.speed.bmr : SKY.speed.ftr) + SKY.speed.ftr * SKY.speed.climbing;
    return near / close >= need ? to : null;
  }

  /**
   * A computer defence's roles (the tactics panel's 5c): against an escorted raid, with two groups or more and a style
   * that sends some at the escort, whole groups whose weight comes nearest the style's share go for the escort, the
   * rest for the bombers, each role with one group at least; on a tie the earlier groups in the ticket's order take
   * the escort. Otherwise no group has a role and every one goes for the bombers, as every staff did before (mass, a
   * single group, an unescorted raid). A human defender has no roles.
   */
  private deal(): void {
    const D = this.place.defence;
    if (!D) return;
    const def = this.units.filter((u) => u.side === 'def' && u.air === 'ftr');
    const raid = this.units.filter((u) => u.side === 'att');
    const escorted = raid.some((u) => u.air === 'ftr') && raid.some((u) => u.air === 'bmr');
    const n = def.length, w = def.map((u) => this.weight(u, u.n0)), all = w.reduce((t, x) => t + x, 0);
    if (D.escort <= 0 || n < 2 || !escorted || all <= 0) return;
    const take = def.map(() => false);
    if (n <= 16) {
      // Every split with a group in each role. Bit k is the ticket's k-th group; on a tie, the split whose earliest
      // differing group goes for the escort.
      let best = 0, gap = Infinity;
      for (let m = 1; m < (1 << n) - 1; m++) {
        let sh = 0;
        for (let k = 0; k < n; k++) if (m & (1 << k)) sh += w[k];
        const d = Math.abs(sh / all - D.escort), x = m ^ best;
        if (d < gap - 1e-12 || (d < gap + 1e-12 && (m & x & -x) !== 0)) { gap = d; best = m; }
      }
      for (let k = 0; k < n; k++) take[k] = (best & (1 << k)) !== 0;
    } else {
      // A great many groups: in the ticket's order, the first goes for the escort, and each after it while that brings
      // the share nearer; the last always goes for the bombers.
      let sh = 0;
      for (let k = 0; k < n - 1; k++) if (k === 0 || Math.abs((sh + w[k]) / all - D.escort) < Math.abs(sh / all - D.escort)) { sh += w[k]; take[k] = true; }
    }
    def.forEach((u, k) => { u.def = take[k] ? 'escort' : 'bombers'; });
    for (const u of def) if (u.def === 'escort') this.say('air:split', u, told(this.called(u), '{N} [is|are] sent against the escort.'), { def: 'escort' });
  }

  /** Whether a side can see that group: radar shows the raid to the defender; otherwise only what is within sight. */
  sees(side: Side, v: AirUnit): boolean {
    if (v.side === side) return true;
    if (side === 'def' && this.place.radar && !this.place.night) return true;
    const r = this.place.night ? SKY.sight.night : SKY.sight.day;
    if (side === 'def' && dist(v.x, v.y, SKY.target.x, SKY.target.y) <= r) return true;
    return this.units.some((u) => u.side === side && flying(u) && dist(u.x, u.y, v.x, v.y) <= r);
  }

  // ---------------------------------------------------------------------------------------------------------------

  step(): void {
    if (this.over) return;
    const dt = DT * SKY.scale;
    this.t = Math.round((this.t + DT) * 1000) / 1000;
    for (const side of ['att', 'def'] as Side[]) if (this.ai[side] && this.t >= this.thinkAt) this.think(side);
    if (this.rules.rejoin && this.t >= this.thinkAt) for (const side of ['att', 'def'] as Side[]) if (!this.ai[side]) this.takeUp(side);
    if (this.t >= this.thinkAt) this.thinkAt = this.t + SKY.think;
    this.scramble();
    if (this.holds.size || this.catching.size) this.dayHolds();
    if (this.troops) this.strafeDue();
    if (this.night) this.darken(dt);
    for (const u of this.units) if (!off(u) && !this.heldNow(u)) this.fly(u, dt);
    this.touch();
    this.wear(dt);
    for (const u of this.units) if (!off(u)) this.settle(u, dt);
    // Shown only: the fight, the climb from the ground, the patrol's point and the dive (types.ts AirShown).
    if (this.show) this.shownMore();
    this.warn();
    this.end(dt);
  }

  /**
   * How near a side is to breaking off, from 0 (all fresh) to 1 (broken off), and why (ruling 226, mark 3: no hidden
   * thresholds). A group is as near as the further of two marks: its morale on the way from where it started down to
   * routing ('nerve'), and, for a fighter group, its fight spent on the way down to the share at which it breaks off
   * for home ('ammo'). A group lost, routing, turned back with its bombs or fought out has broken off. Each kind is
   * weighted by the aircraft it sent up. A raid counts what turns a raid back, its losses and its escort's state
   * (the design director, b397): the further of its escort's mark and its bombers', so fresh bombers do not hold it
   * down, and either side can fill first. 'of' says which of the two it is, none where a side flies one kind;
   * 'home' once every bomber has bombed or turned back, when there is nothing left to break off.
   */
  nearWhy(side: Side): { at: number; why: 'ammo' | 'nerve'; of?: 'escort' | 'bombers' | 'home' } {
    const sum = (us: AirUnit[]): { at: number; ammo: number; nerve: number } => {
      let all = 0, ammo = 0, nerve = 0;
      for (const u of us) {
        all += u.n0;
        if (u.state === 'gone' || u.state === 'routing' || u.jettisoned) { nerve += u.n0; continue; }
        if (u.air === 'ftr' && u.kit0 > 0 && u.vig < SKY.spent) { ammo += u.n0; continue; }
        const m0 = this.mor0.get(u.id) ?? u.mor;
        const byMor = m0 > SKY.morale.routing ? clamp01((m0 - u.mor) / (m0 - SKY.morale.routing)) : 0;
        const byFight = u.air === 'ftr' && u.kit0 > 0 ? clamp01((1 - u.vig) / (1 - SKY.spent)) : 0;
        if (byFight > byMor) ammo += u.n0 * byFight; else nerve += u.n0 * byMor;
      }
      return all > 0 ? { at: (ammo + nerve) / all, ammo, nerve } : { at: 0, ammo: 0, nerve: 0 };
    };
    const mine = this.units.filter((u) => u.side === side);
    const bmr = mine.filter((u) => u.air === 'bmr'), ftr = mine.filter((u) => u.air === 'ftr');
    const parts = bmr.length && ftr.length ? [sum(ftr), sum(bmr)] : [sum(mine)];
    const top = parts.reduce((a, b) => (b.at > a.at ? b : a));
    return { at: top.at, why: top.ammo > top.nerve ? 'ammo' : 'nerve', ...(bmr.length && this.allHomeward() ? { of: 'home' as const } : parts.length > 1 ? { of: top === parts[0] ? 'escort' as const : 'bombers' as const } : {}) };
  }

  nearBreak(side: Side): number {
    return this.nearWhy(side).at;
  }

  /**
   * A side three quarters of the way to breaking off: one line, once (ruling 226, mark 3, in the UI director's words).
   * The player's own reads "Your raid is near breaking off"; the enemy's "The French fighters are near breaking off".
   */
  private warn(): void {
    for (const side of ['att', 'def'] as Side[]) {
      if (this.warned.has(side) || this.nearBreak(side) < SKY.warn) continue;
      this.warned.add(side);
      const raid = side === 'att' && this.units.some((u) => u.side === 'att' && u.air === 'bmr');
      const mine = this.ticket[side].human;
      const { why: cause, of } = this.nearWhy(side);
      // An enemy raid's escort, or its bombers, by name: with the escort's guns empty its bombers fly on without it, which
      // is the defender's chance ("The German raid is near breaking off" was said of a raid that then bombed the town).
      if (!mine && raid && (of === 'escort' || of === 'bombers')) {
        const whose = `The ${this.ticket[side].adj} ${of === 'escort' ? 'escort is' : 'bombers are'}`;
        this.say('air:near', null, of === 'escort' && cause === 'ammo' ? `${whose} short of ammunition.` : `${whose} near ${of === 'escort' ? 'breaking off' : 'turning back'}${cause === 'ammo' ? '' : ': shaken'}.`, { side });
        continue;
      }
      const who = mine ? `Your ${raid ? 'raid is' : 'fighters are'}` : `The ${this.ticket[side].adj} ${raid ? 'raid is' : 'fighters are'}`;
      // The enemy's line names the cause (the UI director, 20:53Z): short of ammunition, or shaken.
      const why = mine ? '' : cause === 'ammo' ? ': short of ammunition' : ': shaken';
      this.say('air:near', null, `${who} near breaking off${why}.`, { side });
    }
  }

  /** Defenders with no radar warning wait on the ground until the raid comes near, then climb to meet it. */
  private scramble(): void {
    if (this.scrambled) return;
    const near = this.units.some((u) => u.side === 'att' && flying(u) && dist(u.x, u.y, SKY.target.x, SKY.target.y) <= SKY.scramble);
    if (!near) return;
    this.scrambled = true;
    for (const u of this.units) {
      if (u.job.do !== 'wait') continue;
      // (Switch 'day') A group its controller holds back stays on the ground for its hold (dayHolds lets it go).
      const h = this.holds.get(u.id);
      if (h && h.at === null) {
        h.at = this.t + h.delay;
        if (this.knows(u)) this.say('air:day', u, told(this.called(u), controlWords(h.how, true, 'held')), { day: 'control', how: h.how });
        continue;
      }
      u.job = { do: 'patrol', x: SKY.target.x, y: SKY.target.y };
      u.band = 0; u.to = 1; u.alt = SKY.bands.alt[0];
      this.say('air:scramble', u, told(this.called(u), '{N} [is|are] scrambled late and [climbs|climb] to meet the raid.'), undefined, C.scramble);
    }
    this.think('def', true);
  }

  /** Where the job sends a group this tick; 'after' keeps the enemy group it is making for, if any (shown only). */
  private aim(u: AirUnit): [number, number] {
    const [x, y, e] = this.aimAt(u);
    if (e) this.after.set(u.id, e.id); else this.after.delete(u.id);
    return [x, y];
  }

  private aimAt(u: AirUnit): [number, number, (AirUnit | null)?] {
    const T = SKY.target;
    const j = u.job;
    // In a fight, a group free to pick its enemy turns on the one it is fighting; an interceptor keeps after its quarry
    // and a close escort keeps its place by its bombers, fighting whatever comes at them.
    // (A group strafing the troops that is jumped breaks off its pass and turns on its attackers.)
    const free = j.do === 'hunt' || j.do === 'patrol' || j.do === 'strafe' || (j.do === 'escort' && !j.close);
    if (u.air === 'ftr' && u.contacts.length && free) { const e = this.unit(u.contacts[0])!; return [e.x, e.y, e]; }
    switch (j.do) {
      case 'strafe': {
        const s = this.strafing.get(u.id);
        return s ? (s.run ? s.to : s.from) : [u.x, u.y];
      }
      // (A night raid's group makes for the flares it is to bomb on, and on over them to the far side of the ring: one that
      // corkscrews there flies on, never stands over the target.)
      case 'route': {
        if (u.dropped || u.jettisoned) return [u.x, -5_000];
        if (!this.night) return [T.x + u.lane, T.y];
        const M = this.nightMark(u);
        return [M.x + u.lane, Math.min(T.y + T.r, Math.max(M.y, u.y + 1_000))];
      }
      case 'home': return [u.homeX, u.homeY];
      case 'wait': return [u.x, u.y];
      case 'patrol': {
        // (By night the defenders wait over the flares, where the bombers will come: the light shows them the way too.)
        const at = this.night && u.side === 'def' && j.x === T.x && j.y === T.y ? this.lastFlares() : j;
        const e = this.nearest(u, (v) => dist(v.x, v.y, at.x, at.y) <= SKY.escort.reach);
        return e ? [e.x, e.y, e] : [at.x, at.y];
      }
      case 'intercept': { const e = this.unit(j.on); return e && this.valid(u, j) ? [e.x, e.y, e] : [u.x, u.y]; }
      case 'hunt': {
        // (the switch 'rejoin', in the player's hand: the enemy's fighters still in the fight before those that run)
        const e = (this.rules.rejoin && !this.ai[u.side] ? this.nearest(u, (v) => v.air === 'ftr' && !away(v)) : null) ?? this.nearest(u, (v) => v.air === 'ftr') ?? this.nearest(u, () => true);
        return e ? [e.x, e.y, e] : [T.x, T.y];
      }
      case 'escort': {
        const b = this.unit(j.on);
        if (!b || off(b)) return [u.x, u.y];
        if (j.close) {
          // A close escort turns on any enemy fighter that comes at its bombers, and otherwise keeps its place by them.
          const e = this.nearest(u, (v) => v.air === 'ftr' && v.job.do !== 'home' && v.state !== 'routing' && dist(v.x, v.y, b.x, b.y) <= SKY.escort.near);
          this.chasing.set(u.id, e ? e.id : null);
          if (e) return [e.x, e.y, e];
          const k = this.units.filter((f) => f.job.do === 'escort' && f.job.on === b.id).indexOf(u);
          const side = k % 2 ? 1 : -1, row = Math.floor(k / 2);
          return [b.x + side * SKY.escort.close * (1 + row * 0.5), b.y - row * 600];
        }
        if (j.top) {
          // Top cover dives on any enemy fighter that comes at its bombers (a band above, it bounces them), then climbs
          // back to its station above and behind them.
          const e = this.nearest(u, (v) => v.air === 'ftr' && v.job.do !== 'home' && v.state !== 'routing' && dist(v.x, v.y, b.x, b.y) <= SKY.escort.near);
          this.chasing.set(u.id, e ? e.id : null);
          if (e) return [e.x, e.y, e];
          if (!u.contacts.length) u.to = Math.min(2, b.band + 1) as Band;
          return [b.x - Math.sin(b.face) * SKY.escort.behind, b.y - Math.cos(b.face) * SKY.escort.behind];
        }
        // A loose escort sweeps ahead of its bombers and goes for enemy fighters that come near them.
        const e = this.nearest(u, (v) => v.air === 'ftr' && dist(v.x, v.y, b.x, b.y) <= SKY.escort.reach);
        if (e) return [e.x, e.y, e];
        const hd = bearing(b.x, b.y, T.x, T.y);
        return [b.x + Math.sin(hd) * SKY.escort.ahead, b.y + Math.cos(hd) * SKY.escort.ahead];
      }
    }
  }

  /** A close escort or top cover breaking off from its bombers to engage attackers, and coming back to them (shown, the design's 1.8). */
  private engaging(u: AirUnit, was: number | null): void {
    const j = u.job;
    if (j.do !== 'escort' || (!j.close && !j.top)) { this.chasing.delete(u.id); return; }
    const now = this.chasing.get(u.id) ?? null;
    // Told the first time each escort group breaks away in a battle; the scene shows the rest, and its return (the UI
    // director, 21:19Z).
    if (now !== null && was === null) {
      const box = this.unit(j.on)!, first = !this.broke.has(u.id);
      this.broke.add(u.id);
      this.say('air:engage', u, first ? `${told(this.called(u), '{N} [has|have] broken away from')} ${subjectOf(box.name).whom} to take on the attackers.` : '', { on: now, box: j.on });
    } else if (now === null && was !== null) this.say('air:rejoin', u, '', { box: j.on });
  }

  private fly(u: AirUnit, dt: number): void {
    if (u.job.do === 'wait') return;
    // Height: climbing takes time, diving little.
    if (u.band !== u.to) {
      u.climbT += dt;
      const up = u.to > u.band, need = up ? SKY.bands.climb : SKY.bands.dive;
      const a0 = SKY.bands.alt[u.band], a1 = SKY.bands.alt[(u.band + (up ? 1 : -1)) as Band];
      u.alt = a0 + (a1 - a0) * Math.min(1, u.climbT / need);
      if (u.climbT >= need) {
        u.band = (u.band + (up ? 1 : -1)) as Band; u.climbT = 0; u.alt = SKY.bands.alt[u.band];
        // Brought back down to every staff's height without diving (keep): its staff's climb is over.
        if (u.rise && u.band <= 1 && u.band === u.to && u.bounce <= 0) u.rise = false;
      }
    } else u.alt = SKY.bands.alt[u.band];
    const was = this.chasing.get(u.id) ?? null;
    const [tx, ty] = this.aim(u);
    if (this.show) this.engaging(u, was);
    const d = dist(u.x, u.y, tx, ty);
    const climbing = u.to > u.band;
    const G = this.night && u.air === 'bmr' ? this.night.of(u.id) : null;
    const v = (u.air === 'bmr' ? SKY.speed.bmr : SKY.speed.ftr) * (climbing ? SKY.speed.climbing : 1) * (G && G.screw > 0 ? NIGHT.corkscrew.speed : 1) * dt;
    u.speed = 0;
    if (G?.round) this.roundOnce(u, G, v);
    else if (d > 1) {
      u.face = bearing(u.x, u.y, tx, ty);
      const k = Math.min(1, v / d);
      u.x += (tx - u.x) * k; u.y += (ty - u.y) * k;
      u.speed = (d * k) / DT;
    }
    // Fuel: only the raid's fighters are far from home.
    if (u.air === 'ftr' && u.fuel0 < SKY.fuel.home) {
      const burn = dt * (u.contacts.length ? SKY.fuel.fight : 1);
      // (The strafers' rule, for the report's words only: a group with the reach that would still go down, whose fuel
      // runs out before its go-down, was too short of fuel to go down, 21:22Z k.)
      if (this.troops?.law.reach && u.fuel > 0 && u.fuel - burn <= 0 && !this.strafing.has(u.id) && this.willStrafe(u)) this.ended.set(u.corps, 'short');
      u.fuel -= burn;
      if (u.fuel <= 0 && u.job.do !== 'home') {
        // (... and one turned for home by bingo after its go-down, on its passes or on its way to them: 21:28Z.)
        if (this.troops?.law.reach && u.job.do === 'strafe' && this.strafing.has(u.id) && !this.strafing.get(u.id)!.over) this.ended.set(u.corps, 'fuel');
        u.fuel = 0; u.job = { do: 'home' };
        this.say('air:bingo', u, told(this.called(u), '{N} [is|are] short of fuel and [turns|turn] for home.'), undefined, C.bingo);
      }
    }
    // The bombing run. A box whose lane lies outside the target ring (a stream of ten boxes or more) holds its run
    // where its lane ends, beside the ring, as the stream's edge box does at the ring's rim; its bombs count as any
    // box's (the tactics panel's air brief, item 7; the design director, 20 November 03:19Z).
    if (u.air === 'bmr' && u.side === 'att' && u.job.do === 'route' && !u.dropped && !u.jettisoned) {
      const T = SKY.target;
      const M = G ? this.nightMark(u) : null;
      if (M ? M.y - u.y <= T.r : dist(u.x, u.y, T.x, T.y) <= T.r || (Math.abs(u.lane) > T.r && dist(u.x, u.y, T.x + u.lane, T.y) < 1)) {
        // (By night: a group told to wait for the green goes round once, and one that corkscrews has to fly level again first.)
        if (G && G.wait && !G.been && !G.round) this.goRound(u, G);
        if (!G || (!G.round && G.screw <= 0)) u.run += dt;
        // (By night the bombs go where the target's would, that far short of the flares: a group that comes off its circle
        // close under them has a shorter run, never less than a quarter.)
        if (u.run >= SKY.run || (M && u.run >= SKY.run / 4 && M.y - u.y <= T.r - SKY.run * SKY.speed.bmr)) {
          if (G) { G.on = this.night!.best(G)?.colour ?? null; G.aim = this.night!.aimNow(G, u.band); G.from = u.band; }
          else if (this.day && this.place.bombs) this.day.from.set(u.id, u.band);
          u.dropped = u.n;
          // Torpedo bombers attack; dive and level bombers bomb (the UI director, 19 November 14:26Z, ruling 6).
          this.say('air:bombs', u, `${told(this.called(u), u.strike === 'torpedo' ? '{N} [attacks|attack]' : '{N} [bombs|bomb]')} ${this.quarry() ?? placeName(this.place.name)}: ${u.n} bombers over the target${G?.on ? `, on the ${G.on} flares` : ''}.`, { n: u.n, ...(G?.on ? { flares: G.on, aim: Math.round(G.aim * 1000) / 1000 } : {}) }, C.bombs);
          this.bombsFall();
          if (this.sea) for (const x of this.sea.drop(this.droppedNow(), u.strike ?? 'bomb', this.t, u.corps, this.fallsAt(u))) this.say(x.what, u, x.text, x.extra);
          // A raid on troops: what the bombs are seen to hit, as far as the men the law now books lost allow.
          if (this.troops) this.marksHit(u, this.troops.land(this.droppedNow(), this.strafed, 'bomb', u.x, u.y));
        }
      }
    }
    if (u.job.do === 'strafe') this.pass(u);
  }

  /** Where the bombs a level box lets go now come down, as the 3D game flies them: THROW further along its way in. */
  private fallsAt(u: AirUnit): { x: number; y: number } {
    return { x: u.x + THROW * Math.sin(u.face), y: u.y + THROW * Math.cos(u.face) };
  }

  // ---------------------------------------------------------------------------------------------------------------
  // A night raid (release 2, night.ts): the flares, the circle, the searchlights and the corkscrew.

  /** The night's tick, before anyone moves: the flares as they fall, then each bomber group's lights and corkscrew. */
  private darken(dt: number): void {
    const N = this.night!, T = SKY.target;
    const boxes = this.units.filter((u) => u.side === 'att' && u.air === 'bmr' && flying(u));
    const coming = boxes.filter((u) => !away(u) && !u.dropped && !u.jettisoned);
    const mine = this.ticket.att.human;
    if (coming.length) {
      const f = N.drop(Math.min(...coming.map((u) => dist(u.x, u.y, T.x, T.y))), dt, this.t);
      if (f) {
        const word = flareWord(f.off);
        this.say('air:flares', null, mine
          ? `The ${f.colour} flares are down, ${metres(f.off)} from the aiming point: ${word === 'good' ? 'well placed' : word === 'poor' ? 'badly placed' : 'a little wide'}.`
          : `${f.colour === 'red' ? 'Red' : 'Green'} flares are falling over ${placeName(this.place.name)}.`,
        { colour: f.colour, off: Math.round(f.off), aim: Math.round(f.aim * 1000) / 1000, how: word, x: f.x, y: f.y });
      }
    }
    for (const u of boxes) {
      const g = N.of(u.id), lit = g.lit?.id;
      const under = !u.dropped && !u.jettisoned && !away(u) && dist(u.x, u.y, T.x, T.y) <= SKY.flakR;
      const now = N.tick(g, u.band, under, dt);
      if (now === 'lit') {
        // Told the first time a light finds each group; the scene shows the rest.
        const first = mine && !this.litTold.has(u.id);
        this.litTold.add(u.id);
        this.say('air:lit', u, first ? told(this.called(u), 'Searchlights have caught {n}: every gun turns on [it|them].') : '', { id: g.lit!.id, left: g.lit!.left });
      } else if (now === 'dark') this.say('air:unlit', u, '', { id: lit });
    }
  }

  /**
   * A group starts its circle at the edge of the target ring, and the flares draw the night fighters in: those still
   * fighting get their second wind (air-night.json round.fighters), shared by their weight and the group's size.
   */
  private goRound(u: AirUnit, g: DarkGroup): void {
    const R = NIGHT.round;
    g.round = { p: 0, x: u.x + R.r * Math.cos(u.face), y: u.y - R.r * Math.sin(u.face), from: u.face };
    u.run = 0;
    const B = this.units.reduce((t, b) => t + (b.side === 'att' && b.air === 'bmr' ? b.n0 : 0), 0);
    const up = this.units.filter((f) => f.side === 'def' && f.air === 'ftr' && flying(f) && !away(f) && f.kit0 > 0);
    const W = up.reduce((t, f) => t + this.weight(f), 0);
    if (W > 0) for (const f of up) f.kit.bmr += (R.fighters * this.nightKit * (u.n0 / Math.max(1, B)) * this.weight(f)) / W;
  }

  /** A group on its circle: `v` metres further round it, clockwise; all the way round, it goes in. */
  private roundOnce(u: AirUnit, g: DarkGroup, v: number): void {
    const R = NIGHT.round.r, c = g.round!, x0 = u.x, y0 = u.y;
    c.p = Math.min(1, c.p + v / (2 * Math.PI * R));
    const a = c.from + 2 * Math.PI * c.p;
    u.x = c.x - R * Math.cos(a); u.y = c.y + R * Math.sin(a);
    u.face = Math.atan2(Math.sin(a), Math.cos(a));
    u.speed = dist(x0, y0, u.x, u.y) / DT;
    if (c.p >= 1) { g.round = null; g.been = true; }
  }

  /** Where a bomber group makes for by night: the flares it is to bomb on, or the target while it has none (none have fallen, or it waits for the green). */
  private nightMark(u: AirUnit): { x: number; y: number } {
    const g = this.night!.of(u.id);
    return (g.wait && !g.been ? null : this.night!.best(g)) ?? SKY.target;
  }

  /** The flares a bomber group still coming is making for, else the last that fell; the target while none have. */
  private lastFlares(): { x: number; y: number } {
    const N = this.night!, next = this.units.find((u) => u.side === 'att' && u.air === 'bmr' && flying(u) && u.job.do === 'route' && !u.dropped && !u.jettisoned);
    if (next) return this.nightMark(next);
    const { red, green } = N.flares;
    return green.at !== null ? green : red.at !== null ? red : SKY.target;
  }

  /** What the 3D game draws and the order bar reads of a bomber group by night. */
  private darkShown(u: AirUnit): Record<string, unknown> {
    const g = this.night!.of(u.id), K = NIGHT.corkscrew, done = u.dropped > 0 || u.jettisoned || away(u);
    return {
      flares: g.wait || g.been ? 'green' : 'red', ...(g.been ? { been: true } : {}),
      ...(g.round ? { round: Math.round(g.round.p * 1000) / 1000 } : {}),
      ...(g.screw > 0 ? { screw: Math.round((g.screw / K.for) * 1000) / 1000 } : {}),
      ...(g.rest > 0 && !done ? { rest: Math.round((g.rest / K.rest) * 1000) / 1000 } : {}),
      ...(g.lit ? { lit: g.lit.id } : {}),
    };
  }

  /** The night over the target in each view: the flares that have fallen, and until the green the moment they are due. */
  private nightView(): NightView {
    const N = this.night!;
    return {
      lamps: N.beams ? N.place.lamps : 0, moon: N.place.moon,
      flares: (['red', 'green'] as FlareColour[]).map((c) => N.flares[c]).filter((f) => f.at !== null)
        .map((f) => ({ colour: f.colour, x: Math.round(f.x), y: Math.round(f.y), off: Math.round(f.off), how: flareWord(f.off), at: f.at! })),
    };
  }

  /** The after card's line on the flares the raid bombed on. */
  private nightTold(): string[] {
    const N = this.night!, bs = this.units.filter((u) => u.side === 'att' && u.air === 'bmr' && u.dropped > 0);
    const bombed = bs.map((u) => ({ on: N.of(u.id).on, n: u.dropped, from: N.of(u.id).from })).filter((b): b is { on: FlareColour; n: number; from: Band } => b.on !== null).map((b) => ({ ...b, off: N.flares[b.on].off }));
    return nightLines({ bombed, aim: this.bombsAim(), round: bs.some((u) => N.of(u.id).been) });
  }

  // ---------------------------------------------------------------------------------------------------------------
  // A raid on troops (release 2): the raid's fighters go down on the troops.

  /** Whether a group of the raid may go down on the troops: a fighter of a raid on troops that has not done so already, and was given no other order. */
  private mayStrafe(u: AirUnit): boolean {
    return !!this.troops && u.side === 'att' && u.air === 'ftr' && !this.keepUp.has(u.id) && !this.strafing.get(u.id)?.over
      // (The strafers' rule: only a group with the reach to strafe goes down on the troops, and never one gone for the raid.)
      && (!this.troops.law.reach || (this.troops.law.reach.includes(u.corps) && !this.gone?.has(u.id)));
  }

  /**
   * By default, as the staff's own raid counts every fighter that came through: each of the raid's fighter groups goes
   * down on the troops once the bombers it escorts have bombed, turned back or gone (at once in a raid with no bombers),
   * as soon as it is out of the fight. Without the strafers' rule an escort that has fought itself out against the
   * fighters still goes down (its fight with the defence is over, not its guns). With it (the design director, 17:10Z,
   * 17:23Z and 18:14Z), a group goes down with the fight it still carries after its air fight (carries), whether or not
   * its kill ledger is spent, and one that carries none goes home. One short of fuel, broken, or given another order does
   * not, and so counts for less: a choice the campaign books.
   */
  private strafeDue(): void {
    for (const u of this.units) {
      if (!this.mayStrafe(u) || off(u)) continue;
      if (u.job.do === 'escort') this.escorted.set(u.id, u.job.on);
      if (!this.willStrafe(u) || u.job.do === 'strafe' || u.contacts.length) continue;
      const box = this.escorted.get(u.id), b = box === undefined ? undefined : this.unit(box);
      if (b && !off(b) && !away(b) && !b.dropped && !b.jettisoned) continue;
      if (!this.fuelFor(u)) continue;
      this.goDown(u, box ?? null);
    }
  }

  /**
   * Whether a group has the fuel left over the board to reach the troops and fly its passes: one that has not is short
   * of fuel, and goes home as it is. (The board's fuel is time over it, as for every group: at none a group turns for
   * home, bingo, and the way home is the campaign's reach, already weighed.) With the strafers' rule a group within the
   * rule's reach is not asked for fuel at its go-down (the design director, 25 November 2026 20:55Z, C1: "Bingo is where
   * the settled raid prices the fight's fuel: a group turns for home with what it takes to get there. So a group within
   * the rule's reach that turned at bingo is not asked for fuel again at its go-down; asking twice counts the fight
   * twice."); bingo is as it is. Beyond the reach, or without the rule, fuel is asked as before.
   */
  private fuelFor(u: AirUnit): boolean {
    if (u.fuel0 >= SKY.fuel.home) return true;
    if (this.troops?.law.reach?.includes(u.corps)) return true;
    const L = this.lane, S = TROOPS.strafe;
    const there = dist(u.x, u.y, L.x, L.y), passes = (S.passes - (this.strafing.get(u.id)?.done ?? 0)) * 2 * S.half;
    return u.fuel >= (there + passes) / SKY.speed.ftr;
  }

  /**
   * Whether a group of the raid is still to go down on the troops, or is on its passes: an escort, or one fought out
   * and on its way home with fuel left (strafeDue); never one broken, out of fuel, on the ground, or held up. With the
   * strafers' rule (17:10Z, ruling 4: "A group that has fought itself out goes home"; 18:14Z and 18:19Z: "None goes
   * home" means carried = 0), never one gone for the raid (mayStrafe). What it carries is judged at its go-down and not
   * before (goDown; the design director, 19:09Z, item 2: "'A group with none goes home' is decided at the go-down"). One
   * whose kill ledger is spent (tire) has finished its air fight, not its fight on the troops: with fight carried it
   * still goes down.
   */
  private willStrafe(u: AirUnit): boolean {
    if (!this.mayStrafe(u) || off(u) || u.state === 'routing' || u.job.do === 'wait') return false;
    if (u.job.do === 'strafe' || u.job.do === 'escort') return true;
    return u.job.do === 'home' && u.vig < SKY.spent && u.fuel > 0;
  }

  /**
   * A raid on troops with the strafers' rule on: the fight a group of the raid still carries after its air fight, its
   * weight on the troops and its share of the ground fire (the design director, 17:23Z: "A half-spent group strafes with
   * the fight it still carries: its weight is in proportion to that fight, with no threshold and no new figure. A group
   * with none goes home."; 18:14Z: "carried = 1 - (the defenders' weight it met / its own fighters' weight), floor 0";
   * 18:19Z: "The defenders' weight met is each defending group in contact, at its starting weight, shared by weight among
   * the raid's groups that met it"). So 1 - the sum, over every defending fighter group it has met so far, of that
   * group's starting weight over the starting weight of all the raid's fighter groups that have met it; at least 0. The
   * weights are the field's own (weight, at n0: what the fight itself costs either side is already in the kit). A group
   * that has met nobody carries all of it. Read afresh each time it is asked: at every go-down and every pass. The kill
   * ledger (vig) governs the air fight only and weighs strafing nowhere. Without the rule, 1: every group goes down whole.
   */
  private carries(u: AirUnit): number {
    if (!this.troops?.law.reach) return 1;
    const met = this.metBy.get(u.id);
    if (!met) return 1;
    let took = 0;
    for (const d of met) {
      const v = this.unit(d);
      if (!v) continue;
      let by = 0;
      for (const f of this.units) if (f.side === 'att' && f.air === 'ftr' && this.metBy.get(f.id)?.has(d)) by += this.weight(f, f.n0);
      if (by > 0) took += this.weight(v, v.n0) / by;
    }
    return Math.max(0, 1 - took);
  }

  /**
   * The fight a group should still carry on the passes it has yet to begin, for the chance the screen gives: what it
   * carries now, less the defenders still to meet it, each shared by weight among the raid's fighters still in the
   * fight. Before anybody has met it is the raid card's own share, 1 - D / E (strafeCarry, campaign/air.ts). (It read
   * what the group carries now, and before the first contact that is all of it: 50 fighters sent alone against troops
   * under 1,500 opened at "almost certain" where the raid card says 1 in 100, and fell to nothing as they met. 23 of
   * 1,234 raids of the air battle tester by 30 points and more, 26 December 2026; the card was right, 6 of them won.)
   */
  private carriesThen(u: AirUnit): number {
    const met = this.metBy.get(u.id), mine = this.units.filter((f) => f.side === 'att' && f.air === 'ftr' && (f === u || (!off(f) && !away(f))));
    let took = 1 - this.carries(u);
    for (const d of this.units) {
      if (d.side !== 'def' || d.air !== 'ftr' || off(d) || away(d) || met?.has(d.id)) continue;
      const by = mine.reduce((t, f) => t + this.weight(f, f.n0), 0);
      if (by > 0) took += this.weight(d, d.n0) / by;
    }
    return Math.max(0, 1 - took);
  }

  /** A raid on troops with the strafers' rule on: one of the raid's fighter groups in contact with a defending fighter group. */
  private meet(a: AirUnit, d: AirUnit): void {
    const m = this.metBy.get(a.id);
    if (m) m.add(d.id); else this.metBy.set(a.id, new Set([d.id]));
  }

  /**
   * Down on the troops: the passes start from the end of the lane nearer the group; each group rakes a strip of its own.
   * With the strafers' rule a group that carries none of its fight goes home (carries, read afresh each time it is sent
   * down, by the staff or by the player, whether or not it has been down before), and is gone for the raid: it never
   * goes down again, whatever it carries later and whoever sends it (the design director, 19:09Z, item 2). False then.
   */
  private goDown(u: AirUnit, box: number | null): boolean {
    const S = TROOPS.strafe, L = this.lane;
    const was = this.strafing.get(u.id);
    if (this.gone?.has(u.id) || !(this.carries(u) > 0)) { this.sendHome(u); return false; }
    u.job = { do: 'strafe' };
    if (was) return true;
    const raid = this.units.filter((f) => f.side === 'att' && f.air === 'ftr');
    const side = (raid.indexOf(u) - (raid.length - 1) / 2) * S.width * 3;
    const a: [number, number] = [L.x - L.dx * S.half + L.dy * side, L.y - L.dy * S.half - L.dx * side];
    const b: [number, number] = [L.x + L.dx * S.half + L.dy * side, L.y + L.dy * S.half - L.dx * side];
    const near = dist(u.x, u.y, a[0], a[1]) <= dist(u.x, u.y, b[0], b[1]);
    this.strafing.set(u.id, { done: 0, run: false, p: 0, from: near ? a : b, to: near ? b : a, box, over: false, k: this.carries(u) });
    return true;
  }

  /** The strafers' rule: a group of the raid that reads no fight carried as it goes down, or between its passes, turns for home, gone for the raid. */
  private sendHome(u: AirUnit): void {
    u.job = { do: 'home' };
    (this.gone ??= new Set()).add(u.id);
  }

  /**
   * A strafing group's tick, after it has moved: down to the low band as it nears the troops; on the lane's start, its
   * pass begins ('air:strafe'); down the lane it owes the ground fire its share of the pass it has flown; at the lane's
   * end the pass counts its part of the group as strafed and its hits follow ('air:mark-hit'). Jumped, it breaks off:
   * the pass is lost, and what the guns cost it stands.
   */
  private pass(u: AirUnit): void {
    const s = this.strafing.get(u.id)!, S = TROOPS.strafe;
    // Jumped: the pass is broken off. A group with fight left turns on its attackers (aimAt); one fought out runs for home.
    if (u.contacts.length) {
      s.run = false; s.p = 0; if (u.vig < SKY.spent) u.job = { do: 'home' };
      // (The strafers' rule, for the report's words only: caught by enemy fighters, 21:22Z j.)
      if (this.troops!.law.reach) this.ended.set(u.corps, 'caught');
      return;
    }
    // (The strafers' rule, 18:14Z: between passes the fight it carries is read afresh; jumped by a defender it had not met,
    // it carries less on the passes still to fly, and with none it goes home, gone for the raid: 19:09Z, item 2.)
    if (!s.run && !(this.carries(u) > 0)) { this.sendHome(u); return; }
    if (!s.run) {
      if (dist(u.x, u.y, s.from[0], s.from[1]) <= SKY.flakR) u.to = 0;
      if (u.band !== 0 || u.to !== 0 || dist(u.x, u.y, s.from[0], s.from[1]) > 1) return;
      s.run = true; s.p = 0; s.k = this.carries(u);
      const len = dist(s.from[0], s.from[1], s.to[0], s.to[1]);
      const words = s.done === 0 ? told(this.called(u), `{N} [goes|go] down to strafe the troops at ${placeName(this.place.name)}.`) : '';
      this.say('air:strafe', u, words, { from: [Math.round(s.from[0]), Math.round(s.from[1])], to: [Math.round(s.to[0]), Math.round(s.to[1])], width: S.width, dur: Math.round((len / SKY.speed.ftr / SKY.scale) * 10) / 10 });
      return;
    }
    const len = Math.max(1, dist(s.from[0], s.from[1], s.to[0], s.to[1]));
    const left = dist(u.x, u.y, s.to[0], s.to[1]), p = clamp01(1 - left / len);
    const part = (u.n * reachOf(u) * s.k) / S.passes;
    if (p > s.p) {
      const owe = this.fireEach * part * (p - s.p);
      this.fireDue.set(u.id, (this.fireDue.get(u.id) ?? 0) + owe); s.p = p;
      if (this.troops!.law.reach) { this.firedOn.add(u.corps); this.fireOwed += owe; }
    }
    if (left > 1) return;
    // The pass made: its part of the group counts on the troops, by the campaign's own law, and its hits follow.
    s.done++; s.run = false; s.p = 0;
    this.strafed += part;
    if (this.troops!.law.reach) {
      this.booked.set(u.corps, (this.booked.get(u.corps) ?? 0) + part);
      // (A pass made after a catch: the catch did not end its passes.)
      if (this.ended.get(u.corps) === 'caught') this.ended.delete(u.corps);
    }
    const mid = [(s.from[0] + s.to[0]) / 2, (s.from[1] + s.to[1]) / 2];
    this.marksHit(u, this.troops!.land(this.droppedNow(), this.strafed, 'strafe', mid[0], mid[1]));
    if (s.done >= S.passes) {
      s.over = true;
      u.job = { do: 'home' };
      this.say('air:strafed', u, told(this.called(u), '{N} [has|have] made [its|their] passes and [turns|turn] for home.'), { passes: s.done });
      return;
    }
    // The next pass back up the lane, a strip over.
    const ox = this.lane.dy * S.width, oy = -this.lane.dx * S.width;
    const k = s.done % 2 ? 1 : -1;
    [s.from, s.to] = [[s.to[0] + ox * k, s.to[1] + oy * k], [s.from[0] + ox * k, s.from[1] + oy * k]];
  }

  /**
   * What a bomb pattern or a strafing pass is seen to hit (troops.ts land): one 'air:mark-hit' each, at the piece. The
   * biggest hit of the release is told in a line; the rest the scene shows. Shown, never counted.
   */
  private marksHit(u: AirUnit, news: MarkNews[]): void {
    const own = this.ticket.def.human;
    const top = news.reduce<MarkNews | null>((m, x) => (x.big && x.men > 0 && (!m || x.men > m.men) ? x : m), null);
    for (const x of news) {
      const what = this.place.marks!.pieces.find((p) => p.id === x.piece)?.what ?? 'men';
      this.say('air:mark-hit', u, x === top ? markWords(x, what, own) : '', { piece: x.piece, strike: x.strike, how: x.how, men: x.men, big: x.big, x: x.x, y: x.y });
    }
  }

  /** Who is in contact with whom: hostile groups close together and no more than one height apart. A dive from above is a bounce. */
  private touch(): void {
    const r = this.place.night ? SKY.contact.night : SKY.contact.day;
    const live = this.units.filter(flying);
    this.aimAll();
    const before = new Map(live.map((u) => [u.id, new Set(u.contacts)]));
    for (const u of live) u.contacts = [];
    for (const a of live) {
      if (a.side !== 'att') continue;
      for (const d of live) {
        if (d.side !== 'def' || d.air !== 'ftr') continue;
        // A group that has broken off or turned for home runs and does not fight back; no new fight starts with it,
        // but an enemy already on it can stay on it as it goes.
        const aw = away(a), dw = away(d);
        if (aw && dw) continue;
        if (aw || dw) {
          const [run, chase] = aw ? [a, d] : [d, a];
          // (Bombers do not give chase: their gunners fire only on what comes at them.)
          if (!before.get(a.id)?.has(d.id) || chase.air === 'bmr' || chase.kit[run.air] <= SKY.spent * chase.kit0 * 0.25) continue;
        }
        if (Math.abs(a.band - d.band) > 1 || dist(a.x, a.y, d.x, d.y) > r) continue;
        a.contacts.push(d.id); d.contacts.push(a.id);
        this.met.add(a.id); this.met.add(d.id);
        this.fired = true;
        if (a.air === 'ftr' && this.troops?.law.reach) this.meet(a, d);
        if (before.get(a.id)?.has(d.id)) continue;
        // A new run at a bomber group: the fighters fly the pass their doctrine gives against that bomber (doctrine.ts).
        // At their quarry, the pass drawn when they were given it (R1); at any other box, one drawn now.
        if (a.air === 'bmr' && !(this.aimed.get(d.id) === a.id && this.passes.has(`${d.id}:${a.id}`))) this.drawPass(d, a);
        // A new contact: the higher fighter group dives on the lower one and strikes first. A bomber box above a fighter
        // is simply in contact: bombers do not dive on fighters (the tactics panel's S0).
        const hi = a.band > d.band && a.air === 'ftr' ? a : d.band > a.band ? d : null;
        if (hi) {
          const lo = hi === a ? d : a;
          // The dive that ends a staff's climb is drawn, never priced (b418): it knocks no nerve. Only that one dive, from
          // the height the climb gave (band 2). A dive from the height every staff flies at (band 1: after the climb's
          // dive, or caught short of the climb) is the group's own, priced as any other group's.
          if (hi.rise && hi.band <= 1) hi.rise = false;
          // A dive on fighters down on their passes on the troops is drawn, never priced (as b418's climb): the staff's
          // raid sends them down, and the card prices their passes in the ground fire alone.
          const low = lo.job.do === 'strafe';
          if (!low) hi.bounce = SKY.edge.bounceFor;
          hi.band = lo.band; hi.to = lo.band; hi.alt = SKY.bands.alt[lo.band];
          if (!hi.rise && !low) lo.mor = clamp01(lo.mor - SKY.morale.bounced);
          this.say('air:bounce', hi, `${told(this.called(hi), '{N} [dives|dive] on')} ${subjectOf(this.called(lo)).whom} from above.`, { on: lo.id });
        }
        for (const x of [a, d]) if (!(before.get(x.id)?.size)) {
          x.luck = this.rng.range(1 - SKY.wear.luck, 1 + SKY.wear.luck);
          // A bomber group's contact names the fighters on it, so the 3D game can play their model's own pass (SKY.cues.pass).
          const other = x === a ? d : a;
          const pass = this.show ? this.passes.get(x.air === 'bmr' ? `${other.id}:${x.id}` : `${x.id}:${other.id}`) : undefined;
          const how = this.show ? { form: x.form, style: x.style, ...(pass ? { pass } : {}) } : {};
          const extra = x.air === 'bmr' ? { with: other.id, ...how } : this.show ? { with: other.id, ...how } : undefined;
          this.say('contact', x, told(this.called(x), this.night && x.air === 'bmr' ? 'Night fighters are on {n}.' : '{N} [is|are] in a fight.'), extra, x.air === 'bmr' ? C.onBombers : C.dogfight);
          if (this.metAt === null) this.metAt = this.t;
          if (this.day) this.dayMet(x);
        }
      }
    }
  }

  /**
   * Where a group stands in the fight: diving from above, or caught climbing. Counts for its blows and against the
   * enemy's. A group on its staff's climb stands level both ways (climb: drawn, never priced).
   */
  private place_(u: AirUnit): number {
    if (u.rise) return 1;
    return (u.bounce > 0 ? SKY.edge.bounce : 1) * (u.to > u.band ? SKY.edge.climbing : 1);
  }

  /** How hard a group hits: where it stands, its nerve, and its luck. */
  private edge(u: AirUnit): number {
    return this.place_(u) * (u.state === 'wavering' ? SKY.edge.wavering : 1) * u.luck;
  }

  /**
   * What each group can do to the enemy over the whole battle, from the raid card's own forecast: the defending
   * fighters share out the escort and bomber losses the card expects, the escorts the defending fighters it expects
   * to fall to them, each by its weight in the fight (aircraft x worth; an escort by how long its fuel lets it stay),
   * and the bombers' gunners the defending fighters the card expects them to bring down (ruling 227's foeGuns), each
   * box by its size, as the card spreads the bombers' losses. A group spends this while in contact and the enemies it
   * touches pay it, so the battle's sums are the card's. A fighter group breaks off once all but SKY.spent of it is
   * gone, so it carries that much more than its share; a box's gunners fire for as long as its attackers stay, and
   * they stay until they are spent, so the gunners carry the same.
   */
  private arm(): void {
    const P = this.place, F = P.forecast;
    const att = this.units.filter((u) => u.side === 'att' && u.air === 'ftr'), def = this.units.filter((u) => u.side === 'def' && u.air === 'ftr');
    const boxes = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
    const A = att.reduce((s, u) => s + this.weight(u, u.n0), 0), D = def.reduce((s, u) => s + this.weight(u, u.n0), 0);
    const B = boxes.reduce((s, u) => s + u.n0, 0);
    const full = 1 / (1 - SKY.spent);
    // The guns take their own share of the bombers; the fighters the rest.
    const onBombers = Math.max(0, F.bmr - B * P.gunLoss);
    // The defenders' losses: the bombers' gunners' part, and the escort's the rest (ruling 227).
    const guns = B > 0 ? Math.min(F.foe, F.foeGuns ?? 0) : 0, toEscort = F.foe - guns;
    for (const u of att) { const k = A > 0 ? this.weight(u, u.n0) / A : 0; u.kit = { ftr: toEscort * k * full, bmr: 0 }; }
    for (const u of boxes) u.kit = { ftr: guns * (u.n0 / B) * full, bmr: 0 };
    // (A raid on troops: of the raid's fighters lost, the card's 'fire' falls to the ground fire on their passes, dealt as
    // they fly them (wear); the defending fighters carry the rest.)
    const onFighters = Math.max(0, F.ftr - (F.fire ?? 0));
    for (const u of def) { const k = D > 0 ? this.weight(u, u.n0) / D : 0; u.kit = { ftr: onFighters * k * full, bmr: onBombers * k * full }; }
    // A split defence (deal) fights from one pool: each group holds its weight's share of what the defence has left.
    this.pool = def.some((u) => u.def === 'escort') && D > 0 ? new Map(def.map((u) => [u.id, this.weight(u, u.n0)])) : null;
    // A sky a sweep has come to win: what each side has to give, by which the defence keeps up with the raiders (drawIn).
    this.sky = !boxes.length && A > 0 && D > 0 ? { att: toEscort * full, def: onFighters * full } : null;
    this.onBoxes = onBombers + onFighters > 0 ? onBombers / (onBombers + onFighters) : 0;
    for (const u of this.units) u.kit0 = u.kit.ftr + u.kit.bmr;
    // The card's weights (assessAir): the escort counted L.escort times over, the bombers' own defence of the month.
    const escort = P.law.escort ?? 1, own = P.law.guns ?? P.bomberDefence;
    const met = D / Math.max(1e-9, D + A * escort + B * own);
    this.law = { D, B, ePer: B > 0 ? A / B : 0, escort, guns: own, met };
  }

  /** A fighter group's weight in the fight: aircraft x worth, and for the raid's escorts, how long its fuel lets it stay. */
  private weight(u: AirUnit, n = u.n): number {
    return n * u.q * (u.side === 'att' ? Math.min(1, u.fuel0 / SKY.fuel.full) : 1);
  }

  /**
   * How much harder than the raid card expects a bomber box is hit, for the escort it has with it now: the campaign's
   * own law (bombers lost go as the defenders' share of the fighting weight, to the power L.power, the escort counted
   * L.escort times over), with this box's escort per bomber in place of the raid's. A box with its fair share of the
   * escort is hit as the card says; one left alone, harder; one with more, less. The groups by it are weighed at the
   * strength they started with, as the card weighs them: what the fight itself costs either side is already in the
   * kit, so a box that has lost bombers is not counted better escorted for it (ruling 227 parity, 22 Nov).
   */
  private cover(b: AirUnit, live: AirUnit[]): number {
    if (this.law.met <= 0) return 1;
    const by = (f: AirUnit): boolean => f.side === 'att' && ((f.job.do !== 'home' && Math.abs(f.band - b.band) <= 1 && dist(f.x, f.y, b.x, b.y) <= SKY.escort.near) || this.tied(f, b));
    // The escort per bomber round this box: the fighters near it over the bombers near it (boxes in a stream share theirs),
    // each at its starting strength.
    const E = live.filter((f) => f.air === 'ftr' && by(f)).reduce((s, f) => s + this.weight(f, f.n0), 0);
    return this.coverOf(E / Math.max(1, live.filter((f) => f.air === 'bmr' && by(f)).reduce((s, f) => s + f.n0, 0)));
  }

  /** The law's cover for so much escort per bomber: 1 at the raid's own share. */
  private coverOf(per: number): number {
    const L = this.law;
    if (L.met <= 0) return 1;
    const met = L.D / Math.max(1e-9, L.D + L.B * (per * L.escort + L.guns));
    return Math.max(SKY.escort.cover[0], Math.min(SKY.escort.cover[1], Math.pow(met / L.met, this.place.law.power)));
  }

  /**
   * The cover a box is to be reckoned with for what is still to come: the one it has now while fighters are at it, and
   * else the whole raid's, its escorts still in the fight over its bombers. An escort a few kilometers out of its station
   * for a minute is no word on the rest of the battle: "Your chance now" took it for one, so over Rouen the defender read
   * 55%, 13% and 55% again before a shot was fired, and 5% as the escort turned on the first fighters (the air battle
   * tester, 26 December 2026: in 156 of 240 great raids it leapt so before the fight; in the fight it promised the raider
   * 146 of the 115 he won).
   */
  private coverDue(b: AirUnit, live: AirUnit[]): number {
    if (b.contacts.some((i) => this.unit(i)?.air === 'ftr')) return this.cover(b, live);
    const E = live.filter((f) => f.air === 'ftr' && f.side === 'att' && (f.job.do !== 'home' || this.tied(f, b))).reduce((s, f) => s + this.weight(f, f.n0), 0);
    return this.coverOf(E / Math.max(1, live.filter((f) => f.air === 'bmr' && f.side === 'att' && f.job.do !== 'home').reduce((s, f) => s + f.n0, 0)));
  }

  /**
   * An escort held off by the defenders its staff sent against it (deal) still counts over its own box: the split is
   * the staff's choice of where its weight falls, and the card has priced the escort's protection (217, b418). So does
   * an escort the defence has fought out, while it flies home, whatever the defence: its weight was spent on the
   * defenders, and the card counts the escort over its bombers for the whole raid (L.escort, 227), so the box it leaves
   * is not priced as one never escorted.
   *
   * M1 (the design director, 25 November 2026 16:24Z: "a held-off escort counts over every box within
   * SKY.escort.near"): an escort HELD OFF counts not only over its own box but over every bomber box of its side
   * flying with that box (flies): within SKY.escort.near of it on the map and within one height band of it, as cover()
   * already lets the boxes of a stream share the escort near them. One escort group sent with two boxes no longer
   * leaves the second priced as never escorted (the 2.5 times cap) once the hunters drag it away (the Hampshire trace,
   * 25 November 2026: 64.2 bombers a raid against a card of 54.9). It moves only that shape: an escort fought out and
   * flying home counts over its own box alone, as before the ruling. REUSED G: SKY.escort.near (4 km) and the one band
   * are cover()'s own reach, made for another purpose (the escort near a box) and reused here for "flying with"; they
   * were not measured for this.
   */
  private tied(f: AirUnit, b: AirUnit): boolean {
    if (f.air !== 'ftr' || f.side !== 'att') return false;
    // An escort gone down on the troops (a raid on troops), on its passes or home from them, counts over the box it was
    // escorting: the staff's raid counts every fighter both over its bombers and on the troops, so the field does not
    // price the passes a second time in bombers.
    const s = this.strafing.get(f.id);
    if (s && s.box === b.id && (f.job.do === 'strafe' || (s.over && f.job.do === 'home'))) return true;
    if (f.job.do === 'escort') return this.flies(f.job.on, b) && f.contacts.some((i) => this.unit(i)?.def === 'escort');
    return f.job.do === 'home' && f.vig < SKY.spent && this.foughtFor.get(f.id) === b.id;
  }

  /**
   * Whether box b is the escort's own box (id 'own'), or a box of its side flying with it: the own box still flying,
   * within SKY.escort.near (a REUSED G, see tied) of b on the map and within one height band of it (M1).
   */
  private flies(own: number | undefined, b: AirUnit): boolean {
    if (own === undefined) return false;
    if (own === b.id) return true;
    const o = this.unit(own);
    return !!o && o.air === 'bmr' && o.side === b.side && flying(o) && Math.abs(o.band - b.band) <= 1 && dist(o.x, o.y, b.x, b.y) <= SKY.escort.near;
  }

  /**
   * A fighter group's fight left, and home once all but SKY.spent of it is gone. Also once it only follows bombers on their
   * way home and can bring no more of them down (follows): until 26 December 2026 such a group sat on the box to the edge
   * of the map, shooting nobody down, and held the battle open for as long, up to a quarter of an hour of the player's
   * time (the air battle tester).
   */
  private tire(u: AirUnit): void {
    u.vig = u.kit0 > 0 ? (u.kit.ftr + u.kit.bmr) / u.kit0 : 1;
    if (u.job.do === 'home') return;
    // (The air battle tester, 26 December 2026: a squadron that came up fresh to bombers it could hurt no more was told
    // off as "out of ammunition", its guns full. That one says why it goes.)
    if (u.vig < SKY.spent) this.spent(u, '{N} [has|have] fought [itself|themselves] out and [breaks|break] off for home.');
    else if (this.follows(u)) this.spent(u, '{N} can do no more against the bombers and [heads|head] for home.');
  }

  /** Its fight is over: a group turns for home, and says why. */
  private spent(u: AirUnit, why: string): void {
    u.job = { do: 'home' };
    this.say('air:spent', u, told(this.called(u), why));
  }

  /**
   * Once the last bombers have bombed or turned back: a defender in contact with nobody but them, which can bring no more
   * of them down. Its share for bombers is fought out, or each of those boxes has lost the most the card lets a box lose
   * (law.most). While any bomber is still on its way in, a defender keeps what it has for that one.
   */
  private follows(u: AirUnit): boolean {
    if (u.side !== 'def' || !this.onBoxes || !u.contacts.length || !this.allHomeward()) return false;
    const out = u.kit.bmr <= SKY.spent * u.kit0 * this.onBoxes, most = this.place.law.most;
    return u.contacts.every((id) => {
      const b = this.unit(id);
      return !b || (b.air === 'bmr' && (out || most * b.n0 <= b.n0 - b.n));
    });
  }

  /** Every bomber still up has bombed or turned back. */
  private allHomeward(): boolean {
    return this.units.every((b) => b.side !== 'att' || b.air !== 'bmr' || off(b) || b.dropped > 0 || !!b.jettisoned || b.job.do === 'home' || b.state === 'routing');
  }

  /**
   * The last pass. With the last bombers on their way home, all the defence in the air has left for them may not be half an
   * aircraft: a lone night fighter behind 900 bombers held a raid open for two minutes on the rules' clock, over eight of
   * the player's, with nothing falling (the air battle tester, 26 December 2026). Then what it would still have dealt is
   * dealt in one pass (SKY.last of it), and it breaks off by follows: the bill stays the same on the whole.
   */
  private lastPass(): boolean {
    if (!this.onBoxes || !this.allHomeward()) return false;
    return this.units.reduce((t, f) => t + (f.side === 'def' && f.air === 'ftr' && !off(f) && !away(f) ? f.kit.bmr : 0), 0) < 0.5;
  }

  /**
   * In a fight for the sky the raid card weighs every defender in reach, but a sweep meets the first groups up, spends its
   * fight on them and goes home before the rest arrive, whose shares of the card's losses were never dealt: over 138
   * sweeps from saved wars the raiders lost three quarters of what the card said, and 266 Germans won over 822 defenders
   * of London each time (the air battle tester, 26 December 2026). So the defence keeps up with the raiders: where it has
   * dealt less of its fight than they of theirs, the groups in contact deal the difference out of the shares of those not
   * in it yet. The groups on their way have their time first: early on the defence may lag by SKY.lag, and by nothing once
   * the raiders are fought out. Where every defender meets them, nothing changes. Gives what each group in contact deals
   * more this tick.
   */
  private drawIn(live: AirUnit[], meets: (u: AirUnit) => boolean): Map<number, number> {
    const more = new Map<number, number>(), sky = this.sky;
    if (!sky) return more;
    const F = this.units.filter((u) => u.air === 'ftr');
    const spent = (side: Side): number => 1 - F.reduce((s, u) => s + (u.side === side ? u.kit.ftr : 0), 0) / Math.max(1e-9, sky[side]);
    const raid = spent('att'), wait = SKY.lag * Math.max(0, 1 - raid / (1 - SKY.spent));
    const behind = (raid - spent('def') - wait) * sky.def;
    if (behind <= 0) return more;
    const busy = live.filter((u) => u.side === 'def' && u.air === 'ftr' && !away(u) && meets(u));
    const idle = F.filter((u) => u.side === 'def' && !off(u) && !away(u) && !u.contacts.length && u.kit.ftr > 0);
    const W = busy.reduce((s, u) => s + this.weight(u), 0), have = idle.reduce((s, u) => s + u.kit.ftr, 0);
    if (W <= 0 || have <= 0) return more;
    const deal = Math.min(behind, have), kept = 1 - deal / have;
    // (A group that lent has less to deal when it comes, and is no more tired for it: tire reads what is left of kit0.)
    for (const u of idle) { u.kit.ftr *= kept; u.kit0 *= kept; }
    for (const u of busy) more.set(u.id, (deal * this.weight(u)) / W);
    return more;
  }

  /** The wear: what contact and the guns cost each group this tick, owed until a whole aircraft is lost. */
  private wear(dt: number): void {
    const P = this.place;
    const live = this.units.filter(flying);
    const byId = new Map(live.map((u) => [u.id, u]));
    const foes = (u: AirUnit, k: 'ftr' | 'bmr'): AirUnit[] => u.contacts.map((i) => byId.get(i)!).filter((v) => v && v.air === k);
    const sum = (xs: AirUnit[]): number => xs.reduce((s, v) => s + v.n, 0);
    const burn = 1 - Math.exp(-dt / SKY.tire);
    // A split defence's pool (arm): what its groups still in the fight have left, drawn at their whole rate and shared by
    // weight among those in contact. A group that is gone, has broken off or routs takes its own share with it, as any
    // group's fight goes with it; one on the ground still counts, since it would come up.
    const pool = this.pool, kept = pool ? this.units.filter((u) => pool.has(u.id) && !off(u) && !away(u)) : [];
    const W = kept.reduce((s, u) => s + pool!.get(u.id)!, 0);
    const on = { ftr: 0, bmr: 0 };
    if (pool && W > 0) for (const u of live) {
      if (!pool.has(u.id) || !u.contacts.length || away(u)) continue;
      const k = pool.get(u.id)! / W;
      if (foes(u, 'ftr').length) on.ftr += k;
      if (foes(u, 'bmr').length) on.bmr += k;
    }
    const pace = (u: AirUnit, k: 'ftr' | 'bmr'): number => (on[k] > 0 && pool?.has(u.id) ? 1 / on[k] : 1);
    // The escorts in a fight with the defence now, each with its box (tied): one fought out still counts over it.
    for (const f of live) if (f.side === 'att' && f.air === 'ftr' && f.job.do === 'escort' && f.contacts.some((i) => byId.get(i)?.side === 'def')) this.foughtFor.set(f.id, f.job.on);
    const covers = new Map<number, number>();
    // Who owed what this tick: each group's debts by creditor, and each fighter's fire. Kept whether or not the battle
    // is shown, for the way each loss goes (fates.ts) is told in the dispatches either way; none of it moves a count.
    this.owedBy.clear(); for (const u of live) u.fire = [];
    const owe = (v: AirUnit, by: number | 'flak', k: number): void => {
      v.owed += k;
      if (k <= 0) return;
      const m = this.owedBy.get(v.id) ?? new Map<number | 'flak', number>();
      m.set(by, (m.get(by) ?? 0) + k);
      this.owedBy.set(v.id, m);
    };
    const more = this.drawIn(live, (u) => foes(u, 'ftr').length > 0);
    const last = this.lastPass();
    for (const u of live) {
      // (A raid on troops: a group fought out against the fighters that has gone down on the troops has no fight left to give.)
      if (u.air !== 'ftr' || !u.contacts.length || u.kit0 <= 0 || away(u) || (u.job.do === 'strafe' && u.vig < SKY.spent)) continue;
      const F = foes(u, 'ftr'), Bs = foes(u, 'bmr');
      // On fighters: the more for coming down from above, the less for climbing or wavering.
      if (F.length && u.kit.ftr > 0) {
        const spend = u.kit.ftr * burn * pace(u, 'ftr');
        u.kit.ftr -= spend;
        const nF = sum(F);
        for (const v of F) {
          const k = (spend * Math.min(2, this.edge(u) / this.place_(v)) + (more.get(u.id) ?? 0)) * (v.n / Math.max(1, nF));
          owe(v, u.id, k);
          u.fire.push({ on: v.id, rate: k / dt });
        }
      }
      // On bombers: the same, and harder on a box with less than its share of the escort by it.
      if (Bs.length && u.kit.bmr > 0) {
        const slow = u.kit.bmr * burn * pace(u, 'bmr'), quick = last && u.side === 'def' && !F.length;
        const spend = quick ? u.kit.bmr * SKY.last : slow;
        u.kit.bmr -= quick ? u.kit.bmr * (1 - SKY.spent) : slow;
        const nB = sum(Bs);
        for (const b of Bs) {
          const most = P.law.most * b.n0 - (b.n0 - b.n) - b.owed;
          if (most <= 0) continue;
          const cover = covers.get(b.id) ?? this.cover(b, live);
          covers.set(b.id, cover);
          const k = Math.min(most, spend * (b.n / Math.max(1, nB)) * cover * Math.min(2, this.edge(u)) * (this.vetHold.get(b.id) ?? 1) * (this.night ? this.night.fighters(this.night.of(b.id)) : 1));
          owe(b, u.id, k);
          u.fire.push({ on: b.id, rate: (quick ? (k * slow) / spend : k) / dt, ...(this.passes.has(`${u.id}:${b.id}`) ? { pass: this.passes.get(`${u.id}:${b.id}`) } : {}) });
          if (cover > 1.2) b.mor = clamp01(b.mor - SKY.morale.alone * dt);
        }
      }
      if (!pool?.has(u.id)) this.tire(u);
    }
    // A split defence's pool: what its groups spent this tick comes off what those still in the fight hold together,
    // each keeping its weight's share.
    if (pool && W > 0) {
      const left = { ftr: kept.reduce((s, u) => s + u.kit.ftr, 0), bmr: kept.reduce((s, u) => s + u.kit.bmr, 0) };
      for (const u of kept) {
        const k = pool.get(u.id)! / W;
        u.kit = { ftr: left.ftr * k, bmr: left.bmr * k };
        if (flying(u)) this.tire(u);
      }
    }
    // The bombers' gunners (ruling 227): a box spends its share on the enemy fighters in contact with it, as a fighter
    // group spends its own, for as long as they stay on it; homeward or breaking, it still fires on what comes at it.
    for (const u of live) {
      if (u.air !== 'bmr' || !u.contacts.length || u.kit.ftr <= 0) continue;
      const F = foes(u, 'ftr');
      if (!F.length) continue;
      const spend = u.kit.ftr * burn;
      u.kit.ftr -= spend;
      const nF = sum(F);
      for (const v of F) {
        const k = spend * (v.n / Math.max(1, nF)) * Math.min(2, this.edge(u) / this.place_(v));
        owe(v, u.id, k);
        u.fire.push({ on: v.id, rate: k / dt });
      }
    }
    // The passes on each box: the fighters on it go in, stand off to form up again, and go in again.
    this.beat(live, dt);
    // The guns round the target. They do not fire on a box while their own fighters are going in on it (SKY.flak.hold):
    // what they would have brought down in that time is the fighters' instead, so the box is owed the same either way.
    // Between the passes, and once the fighters have gone, they fire.
    const holding = new Map<number, number>();
    if (P.gunLoss > 0) for (const u of live) {
      if (u.side !== 'att' || dist(u.x, u.y, SKY.target.x, SKY.target.y) > SKY.flakR) continue;
      if (u.air === 'bmr') {
        if (u.dropped || u.jettisoned) continue;
        const pass = SKY.flak.hold ? this.beats.get(u.id) : undefined;
        const own = pass?.go ? pass.by : null;
        owe(u, own ?? 'flak', (u.n * P.gunLoss * SKY.flak.band[u.band] * this.flakNorm * dt * (this.night ? this.night.guns(this.night.of(u.id), u.band) : 1)) / this.flakIn);
        u.shot = Math.min(1, u.shot + dt / this.flakIn);
        if (own !== null) holding.set(u.id, own);
      } else if (SKY.flak.fighters > 0) owe(u, 'flak', (u.n * P.gunLoss * SKY.flak.fighters * SKY.flak.band[u.band] * dt) / this.flakT);
    }
    // A raid on troops: the ground fire on the fighters strafing them, for the share of their passes flown this tick.
    if (this.fireDue.size) {
      for (const u of live) { const k = this.fireDue.get(u.id); if (k) owe(u, 'flak', k); }
      this.fireDue.clear();
    }
    this.holdFire(holding, live);
    for (const b of live) if (b.air === 'bmr' && b.owed > 0) this.straggle(b);
    // Whole aircraft fall.
    this.fall(live);
  }

  /**
   * Whole aircraft fall from what each group was owed this tick, each with how it goes down. A share of an aircraft
   * falls by chance, so a fight's losses scatter round what it owed as a run of raids scatters (ruling 226, mark 4:
   * the obvious order wins about as often as the raid card says, not every time the expected count tips its way).
   */
  private fall(live: AirUnit[]): void {
    const P = this.place;
    const lost: Loss[] = [];
    const hit: [AirUnit, number, Map<number | 'flak', number> | undefined][] = [];
    for (const u of live) {
      let k = u.owed;
      const owed = k;
      u.owed = 0;
      // Who owed on it this tick, as it stood before any loss was booked: the shown hit's 'by' (R2).
      const due = this.show && owed > 0 ? new Map(this.owedBy.get(u.id) ?? []) : undefined;
      for (; k > 0 && u.n > 0; k -= 1) {
        if (k < 1 && this.lossRng.next() >= k) break;
        // Which group brought it down, and whether it was a straggler (the box's next loss is its straggler's): never a count.
        const by = this.creditor(u);
        const s = u.air === 'bmr' ? this.nextDown(u) : null;
        // Which bomber by name it is, or which bomber's gunners got this fighter: never a count either.
        const seat = u.air === 'bmr' ? this.seatDown(u, s) : -1;
        const gun = u.air === 'ftr' ? this.gunnerOf(u, by) : null;
        // A fighter booked to a box is its gunners' kill (ruling 227): kept for the campaign's record, named or not.
        if (u.air === 'ftr' && typeof by === 'number' && this.unit(by)?.air === 'bmr') this.gunKills.set(by, (this.gunKills.get(by) ?? 0) + 1);
        u.n--;
        u.mor = clamp01(u.mor - SKY.morale.perLoss / u.n0);
        const over = u.side === 'att' ? 'enemy' : 'own';
        const fall = drawFall(this.fallRng, u.air, over, P.saved[u.side]);
        if (fall.back) u.back++;
        // (Switch 'aces') Which ace got it, and whether it was an ace: from the aces' own stream, never a count.
        const ace = this.aceRng ? this.aceLoss(u, by, fall.back) : undefined;
        const alt = s ? Math.max(0, this.shownAlt(u) - s.down) : this.shownAlt(u);
        const before = u.figures;
        u.figures = this.modelsAfter(u, s, ace?.fell ? 1 : 0);
        lost.push({ u, fall, by, s, alt, fid: this.fid++, seat, gun, models: before - u.figures, ...(ace ? { ace } : {}) });
      }
      if (this.show && owed > 0 && u.n > 0) hit.push([u, owed, due]);
    }
    if (this.strikes.length) this.strikesDue(lost);
    if (lost.length) this.fated(lost);
    for (const [u, owed, due] of hit) this.hitShown(u, owed, due);
  }

  /**
   * How each of this tick's losses goes (fates.ts), from its situation; then each is told. A fighter lost in the same
   * moment as the bomber box it was firing on may have collided with one of its bombers (head-on most of all), or rammed
   * it on purpose where and when pilots did (its pilot may get out and fly again), and two fighters locked in a fight
   * may have collided, as may two of one group lost in the same moment (two bombers of a tight box by day, two fighters
   * pressing one attack); a bomber of a tight box by day lost moments after another of the same box, close by, may be
   * struck by it or by its wreckage, or by a fighter shot down while it attacked the box. Never a count: the losses, the
   * pilots back and their order are what the rules drew (tests/battle-air-fates.test.ts).
   */
  private fated(lost: Loss[]): void {
    const F = SKY.fate;
    const pair = new Map<Loss, Loss>(), meant = new Set<Loss>();
    for (const a of lost) {
      if (pair.has(a) || a.u.air !== 'ftr') continue;
      for (const b of lost) {
        if (b === a || pair.has(b) || b.u.side === a.u.side || b.fall.back) continue;
        const fire = a.u.fire.find((f) => f.on === b.u.id);
        // On purpose: the bomber it was firing on, by its nation and the month.
        const m = b.u.air === 'bmr' && fire ? this.ramMeant(a.u, b.u, fire.pass) : 0;
        // By accident: never one whose pilot the rules bring back.
        const p = a.fall.back ? 0 : b.u.air === 'bmr' ? (fire ? (fire.pass === 'headon' ? F.ram.headon : F.ram.other) : 0) : a.u.contacts.includes(b.u.id) ? F.ram.tangle : 0;
        if (m + p <= 0) continue;
        const x = this.lookRng.next();
        if (x < m + p) { pair.set(a, b); pair.set(b, a); if (x < m) { meant.add(a); meant.add(b); } break; }
      }
    }
    // Two of one group lost in the same moment: bombers of a tight box by day, one swerving from its hit into the next,
    // or two fighters pressing the same attack (the UI director, 15:38Z). A draw only when there are two.
    lost.forEach((a, i) => {
      if (pair.has(a) || a.s || a.fall.back) return;
      const p = a.u.air === 'bmr' ? (a.u.state === 'steady' && !this.place.night ? F.ram.same.bmr : 0) : a.u.fire.length || a.u.contacts.length ? F.ram.same.ftr : 0;
      if (p <= 0) return;
      const b = lost.find((x, j) => j > i && x.u === a.u && !pair.has(x) && !x.s && !x.fall.back);
      if (b && this.lookRng.next() < p) { pair.set(a, b); pair.set(b, a); }
    });
    this.recent = this.recent.filter((r) => this.t - r.t <= F.near.t);
    const falls = new Map<Loss, Fall>();
    for (const L of lost) {
      const { u, s } = L;
      const other = pair.get(L);
      // A loss of its own tight box moments before, close by, that has not yet struck another, or a fighter that was
      // attacking the box falling through it; never a straggler, which is clear of the box, and never in the night
      // stream (the historian). Seen falling a moment first, so the eye can follow it down onto this one (the art director).
      // (Switch 'crash': only what the falling one is flown into is struck, and that is a loss of its own.)
      const near = !this.crashRng && u.air === 'bmr' && !s && u.state === 'steady' && !this.place.night
        ? this.recent.find((r) => r.box === u.id && !r.used && this.t - r.t >= F.near.min) : undefined;
      const fate = fateOf(this.lookRng, this.sceneOf(L, near), this.fates, other ? { fid: other.fid, cause: 'ram' } : L.struck ? { fid: L.struck.fid, cause: L.struck.wreck ? 'debris' : 'falling' } : undefined);
      // A loss strikes at most one other (a fighter falling through a box it fired on is listed once for each box).
      if (fate.how === 'struck' && near) for (const r of this.recent) if (r.fid === near.fid) r.used = true;
      if (u.air === 'bmr' && !s) this.recent.push({ box: u.id, fid: L.fid, how: fate.how, t: this.t, used: false });
      // A fighter going down while it attacks a box may fall through it (never one that collided: it is already locked to its bomber).
      if (u.air === 'ftr' && fate.how !== 'collide') for (const f of u.fire) this.recent.push({ box: f.on, fid: L.fid, how: fate.how, t: this.t, used: false, foe: true });
      falls.set(L, {
        ...L.fall, ...fate, kind: kindOf(fate.how), fid: L.fid, ...(meant.has(L) ? { meant: true as const } : {}), ...(L.struck?.foe ? { foe: true as const } : {}),
        captured: L.fall.back || L.fall.over !== 'enemy' ? 0 : fate.chutes + (fate.out ?? 0),
      });
    }
    if (this.crashRng) for (const L of lost) if (!pair.has(L) && !L.struck && !L.s) this.crash(L, falls.get(L)!);
    // A collision is told once, by the first of the two to be told, in one line for both (the UI director, 15:02Z): the
    // one who rams first; otherwise the bomber first, as the ruled line has it.
    const told = new Set<Loss>();
    for (const L of lost) {
      const { u, s } = L;
      const fall = falls.get(L)!, other = pair.get(L);
      let text = '';
      if (!other) text = fallWords(u.name, this.adjOf(u), fall);
      else if (!told.has(other)) {
        const o = falls.get(other)!;
        const [x, y] = meant.has(L) ? (u.air === 'ftr' ? [L, other] : [other, L]) : u.air === 'bmr' || other.u.air !== 'bmr' ? [L, other] : [other, L];
        // Two of the same group are named once ('Two bombers of the 8th Bomb Group collide ...'; the UI director, 15:38Z).
        const same = x.u === y.u;
        const a = same ? twoOf(x.u.name, x.u.air === 'bmr' ? 'bomber' : 'fighter', this.adjOf(x.u)) : this.nameOf(x.u);
        text = collideWords(a, same ? '' : this.nameOf(y.u), fall.chutes + o.chutes, (fall.out ?? 0) + (o.out ?? 0), meant.has(L));
      }
      told.add(L);
      const who = L.by !== undefined ? { by: L.by, ...(s ? { strag: s.id, eng: s.eng, ...this.stragAt(u, s) } : {}) } : {};
      const loud = fall.how === 'explode' || fall.how === 'breakup' || fall.how === 'collide';
      // By name: the bomber this is ('bomber'), or the bomber whose gunners brought this fighter down ('gunner').
      const B = L.seat >= 0 ? this.seated.get(u.id) : undefined;
      const named = { ...(B ? { bomber: toldOf(B, L.seat) } : {}), ...(L.gun ? { gunner: { box: L.gun[0], ...toldOf(this.seated.get(L.gun[0])!, L.gun[1]) } } : {}) };
      // 'models': how many models fall in the picture for it (AR1). Every aircraft lost is still told.
      // (Switch 'aces': 'aceDown', the loss is that ace of its group, by name, for the 3D game to bring down his painted aircraft.)
      this.say('air:lost', u, text, { ...fall, air: u.air, alt: L.alt, models: L.models, ...(fall.chutes ? { chuteCue: C.chutes } : {}), ...who, ...named, ...(L.ace?.fell ? { aceDown: L.ace.fell.name } : {}) }, loud ? C.explode : C.down);
      if (this.aceRng) this.aceSay(L);
      // One of the group's longest-serving bombers is named as it goes (its seats come old hands first; the campaign's
      // news names the oldest again after the raid, stories.ts bombersFlew). Shown only; the words are the UI director's to rule.
      if (B && L.seat < SKY.named.lines && B.all[L.seat].name && B.all[L.seat].missions >= B.told) {
        const b = B.all[L.seat];
        this.shownSay('air:named', u, `That was ${b.name}, with ${b.missions} ${B.flown}s flown.`, { bomber: toldOf(B, L.seat), fid: L.fid });
      }
    }
  }

  /**
   * (Switch 'crash', crash.ts) One of this tick's losses flown down through the box it was in, or, a fighter, the box it
   * was firing on. A bomber it runs into is lost too, when it comes to her (strikesDue); those who pushed clear in time
   * are told to the scene, which shows it. Only through a level box by day, where the bombers fly close together: a
   * carrier's strike groups go to their own attacks apart, and a straggler is clear of the rest already.
   */
  private crash(L: Loss, fall: Fall): void {
    const { u } = L, ftr = u.air === 'ftr';
    if (this.place.night) return;
    const at = ftr ? [...u.fire].sort((a, b) => b.rate - a.rate).map((f) => this.unit(f.on)).find((v) => v?.air === 'bmr') : u;
    if (!at || at.n < 1 || at.strike === 'dive' || at.strike === 'torpedo' || (!ftr && off(at))) return;
    const engines = enginesOf(at.model);
    if (engines < 2) return;
    const box: CrashBox = {
      n: at.n, engines, speed: SKY.speed.bmr, open: at.state === 'steady' ? 'tight' : at.state === 'wavering' ? 'loose' : 'broken', skill: this.handsOf(at),
    };
    const met = crashThrough(this.crashRng!, {
      how: fall.how!, roll: fall.roll ?? 1, ftr, engines: ftr ? fighterEngines(u.model) : engines, ...(ftr ? { pass: u.fire.find((f) => f.on === at.id)?.pass } : {}),
    }, box);
    if (!met) return;
    const tenth = (t: number): number => Math.round(t * 10) / 10;
    if (met.clear.length) fall.clear = { box: at.id, at: met.clear.map((m) => tenth(m.at)) };
    if (!met.struck) return;
    // (never two of them for one bomber left)
    if (this.strikes.filter((x) => x.box === at.id).length >= at.n) return;
    fall.strikes = { box: at.id, at: tenth(met.struck.at) };
    this.strikes.push({
      at: this.t + met.struck.at / SKY.scale, box: at.id, fid: L.fid, wreck: fall.how === 'explode' || fall.how === 'breakup', foe: ftr,
      by: ftr ? u.id : L.by,
    });
    // It is seen: the model due next in its group falls for it now (as an ace's does), so that something is there to run into her.
    if (!L.models && u.n > 0) {
      const before = u.figures;
      u.figures = this.modelsAfter(u, null, 2);
      L.models = before - u.figures;
    }
  }

  /** (Switch 'crash') How good a box's pilots are, 0 to 1: how far through their tours its crews are where they are known, else a middling one. */
  private handsOf(b: AirUnit): number {
    const B = this.seated.get(b.id);
    if (!B?.form.length) return 0.5;
    return clamp01(B.form.reduce((t, k) => t + Math.min(1, B.all[k].missions / SKY.crash.tour), 0) / B.form.length);
  }

  /**
   * (Switch 'crash') The bombers struck now, each a whole aircraft more than its box was owed: the count, the nerve it
   * costs the rest and the model that falls are any loss's. Its box gone meanwhile, nothing is there to strike.
   */
  private strikesDue(lost: Loss[]): void {
    const due = this.strikes.filter((x) => x.at <= this.t + 1e-9);
    if (!due.length) return;
    this.strikes = this.strikes.filter((x) => x.at > this.t + 1e-9);
    for (const x of due) {
      const u = this.unit(x.box);
      if (!u || off(u) || u.n < 1) continue;
      const seat = this.seatDown(u, null);
      u.n--;
      u.mor = clamp01(u.mor - SKY.morale.perLoss / u.n0);
      const fall = drawFall(this.crashRng!, u.air, u.side === 'att' ? 'enemy' : 'own', this.place.saved[u.side]);
      const before = u.figures;
      u.figures = this.modelsAfter(u, null, 2);
      lost.push({ u, fall, by: x.by, s: null, alt: this.shownAlt(u), fid: this.fid++, seat, gun: null, models: before - u.figures, struck: x });
    }
  }

  /** The chance a fighter lost in the same moment as the bomber it was firing on rammed it on purpose (fates.ts ramShare). */
  private ramMeant(a: AirUnit, b: AirUnit, pass?: Pass): number {
    return ramShare(a.nat, this.when, enginesOf(b.model), pass);
  }

  /** One loss's situation (fates.ts Scene). */
  private sceneOf(L: Loss, near: { fid: number; how: FallHow; foe?: boolean } | undefined): Scene {
    const { u, s, by } = L;
    const engines = u.air === 'bmr' ? enginesOf(u.model) : fighterEngines(u.model);
    const at = s ? this.stragAt(u, s) : { x: u.x, y: u.y };
    const v = typeof by === 'number' ? this.unit(by) : undefined;
    const band = this.shownBand(u), kinds = SKY.flak.kinds[band];
    return {
      air: u.air, engines, nat: u.nat, model: u.model, when: this.when,
      gun: v && v.air === 'ftr' ? this.heaviest(v) : null,
      flak: by === 'flak' ? (kinds[kinds.length - 1] as Scene['flak']) : null,
      // (Ground fire on a fighter strafing the troops is the column's own light guns and small arms.)
      ...(by === 'flak' && u.job.do === 'strafe' ? { flak: 'light' as const } : {}),
      pass: u.air === 'bmr' && typeof by === 'number' ? this.passes.get(`${by}:${u.id}`) ?? null : null,
      band, alt: L.alt,
      loaded: u.air === 'bmr' && u.dropped <= 0 && !u.jettisoned,
      strag: s ? s.eng : null,
      // A strike on a fleet is fought over open sea; a harbour over its stage's own ground.
      sea: this.place.ships && !this.place.ships.law.harbour ? true : seaAt(this.place.ground, at.x, at.y),
      night: !!this.place.night,
      back: L.fall.back, over: L.fall.over,
      crew: u.air === 'bmr' ? crewOf(u.model, this.when) : 1,
      near: near ? { fid: near.fid, how: near.how, ...(near.foe ? { foe: true } : {}) } : null,
    };
  }

  /** The heaviest gun a fighter group carries that month (guns.ts), for the way what it shoots down goes. */
  private heaviest(v: AirUnit): GunKind | null {
    if (!this.gunOf.has(v.id)) {
      const L = this.place.guns?.[v.nat]?.ftr ?? fighterGuns(v.model, v.nat, this.when);
      const order: GunKind[] = ['rifle', 'hmg', 'cannon20'];
      const top = L.guns.reduce<GunKind | null>((m, g) => (m === null || order.indexOf(g.kind) > order.indexOf(m) ? g.kind : m), null);
      this.gunOf.set(v.id, top);
    }
    return this.gunOf.get(v.id) ?? null;
  }

  /** A group as another's dispatch names it: 'a bomber of the 8th Bomb Group', 'a German fighter of JG 26'. */
  private nameOf(v: AirUnit): string {
    return v.air === 'bmr' ? this.aBomberOf(v, false) : aCraftOf(v.name, 'fighter', this.adjOf(v));
  }

  /**
   * A hit one of its aircraft survives (Brian, 20 November: "not all planes that get hit go down"; fates.ts hitOf):
   * while a group is being hit, a chance of SKY.hit.k times what it was owed this tick, at most once each SKY.hit.gap
   * battle seconds. Shown only, and never told: holes, smoke, pieces torn off, or a bomber's engine fire put out.
   * Whose hit it was ('by', and 'gun' where one gun's name covers all that group carries: AirHitWho) comes from what
   * each enemy group owed on it this tick ('due'), by the same draw that decided the hit: no draw is added anywhere.
   */
  private hitShown(u: AirUnit, owed: number, due?: Map<number | 'flak', number>): void {
    const H = SKY.hit;
    if (this.t - (this.hitAt.get(u.id) ?? -Infinity) < H.gap) return;
    // (The draw chance() makes: kept as a number, for under p it is spread evenly over the shares of who owed.)
    const p = Math.min(0.5, owed * H.k), x = this.hitRng.next();
    if (!(x < p)) return;
    this.hitAt.set(u.id, this.t);
    const h = hitOf(this.hitRng, u.air);
    const by = due ? this.hitBy(due, x / p) : null;
    const gun = typeof by === 'number' ? this.oneGun(by) : null;
    const who: AirHitWho | null = by === null ? null : { by, ...(gun ? { gun } : {}) };
    // A fire put out leaves its propeller feathered on a bomber with more than one engine (the art director).
    this.say('air:hit', u, '', { ...h, air: u.air, ...(h.mark === 'fireout' && enginesOf(u.model) > 1 ? { prop: 'feather' } : {}), slot: this.hitRng.int(Math.max(1, u.figures)), alt: u.alt, ...(who ?? {}) });
  }

  /**
   * The group whose fire a shown hit was (R2): of those that owed on the group this tick, the one in whose share of it
   * 'f' (0 to 1) falls, the groups in the order of their ids and the guns last. Null when nobody owed (never, for a hit).
   */
  private hitBy(due: Map<number | 'flak', number>, f: number): number | 'flak' | null {
    const all = [...due].filter(([, k]) => k > 0).sort(([a], [b]) => (a === 'flak' ? 1 : b === 'flak' ? -1 : a - b));
    const sum = all.reduce((t, [, k]) => t + k, 0);
    if (!all.length || sum <= 0) return null;
    let x = f * sum;
    for (const [by, k] of all) { x -= k; if (x < 0) return by; }
    return all[all.length - 1][0];
  }

  /** The gun's name (guns.ts) where every gun a group carries that month has the one name; null where they differ. */
  private oneGun(id: number): string | null {
    if (!this.oneGunOf.has(id)) {
      const v = this.unit(id);
      const L = !v ? null : this.place.guns?.[v.nat]?.[v.air] ?? (v.air === 'ftr' ? fighterGuns(v.model, v.nat, this.when) : bomberGuns(v.model, v.nat, this.when));
      const names = new Set((L?.guns ?? []).map((g) => g.gun));
      this.oneGunOf.set(id, names.size === 1 ? [...names][0] : null);
    }
    return this.oneGunOf.get(id) ?? null;
  }

  /**
   * The defending fighter group attacking a box: one in contact with it, still fighting and firing on it this tick,
   * the one pressing it hardest first. Null when no fighter of the defence is firing on the box.
   */
  private onBox(b: AirUnit): AirUnit | null {
    const m = this.owedBy.get(b.id);
    let best: AirUnit | null = null, most = -Infinity;
    for (const id of b.contacts) {
      const d = this.unit(id);
      if (!d || d.side !== 'def' || d.air !== 'ftr' || !flying(d) || away(d) || !d.fire.some((f) => f.on === b.id)) continue;
      const k = m?.get(d.id) ?? 0;
      if (k > most) { most = k; best = d; }
    }
    return best;
  }

  /**
   * The beat of the passes (SKY.flak.pass). The fighters firing on a box go in on it together, break away to form up
   * again, and go in again: a new attack opens with a pass, and each pass and each gap lasts as the pass the group
   * pressing hardest is flying has it. When the last of them stops firing on the box the beat ends. Each fighter's
   * fire on the box says where it is in the beat ('go' or 'wait', the air seconds left), for the scene to fly the
   * pass by. Nothing here is counted: the fire each side takes is the same every tick, going in or standing off.
   */
  private beat(live: AirUnit[], dt: number): void {
    const B = SKY.flak.pass;
    const length = (go: boolean, d: AirUnit, b: AirUnit): number => {
      const pass = this.passes.get(`${d.id}:${b.id}`) ?? 'quarter';
      return ((go ? B.go : B.off)[pass] ?? (go ? B.go : B.off).quarter) * this.beatRng.range(1 - B.vary, 1 + B.vary);
    };
    const on = new Set<number>();
    for (const b of live) {
      if (b.side !== 'att' || b.air !== 'bmr') continue;
      const d = this.onBox(b);
      if (!d) continue;
      on.add(b.id);
      let c = this.beats.get(b.id);
      if (!c) this.beats.set(b.id, (c = { go: true, left: length(true, d, b), by: d.id }));
      else {
        c.by = d.id;
        c.left -= dt;
        while (c.left <= 0) {
          // A gap of no length is no gap: the next pass follows straight on the last.
          const gap = c.go ? length(false, d, b) : 0;
          if (c.go && gap > 0) { c.go = false; c.left += gap; } else { c.go = true; c.left += length(true, d, b); }
        }
      }
      const left = Math.ceil(c.left * 10) / 10;
      for (const id of b.contacts) {
        const f = this.unit(id)?.fire.find((x) => x.on === b.id);
        if (f && this.unit(id)!.side === 'def') Object.assign(f, c.go ? { go: left } : { wait: left });
      }
    }
    for (const id of [...this.beats.keys()]) if (!on.has(id)) this.beats.delete(id);
  }

  /**
   * Which boxes the guns are holding their fire on this tick. The first time the guns fall silent for a box, and the
   * first time they open up on it again, is told when the battle is shown; after that the scene shows it (each
   * group's 'flak' and 'hold', every tick). They open up again between two passes, as the fighters pull away to form
   * up, or when the fighters break off for good.
   */
  private holdFire(now: Map<number, number>, live: AirUnit[]): void {
    for (const [box, by] of now) {
      if (this.held.has(box) || this.heldTold.has(box)) continue;
      this.heldTold.add(box);
      const b = this.unit(box)!, d = this.unit(by)!;
      this.shownSay('air:hold', b, `The guns of ${this.quarry() ?? placeName(this.place.name)} hold their fire as ${told(this.called(d), '{n} [goes|go] in on')} ${subjectOf(this.called(b)).whom}.`, { box, by, hold: true });
    }
    for (const [box, by] of this.held) {
      if (now.has(box) || this.openTold.has(box)) continue;
      const b = live.find((u) => u.id === box);
      // Only where the guns do open up again: the box still on its way in, inside the ring.
      if (!b || b.dropped || b.jettisoned || away(b) || dist(b.x, b.y, SKY.target.x, SKY.target.y) > SKY.flakR) continue;
      this.openTold.add(box);
      const d = this.unit(by);
      const how = this.beats.has(box) ? '{N} [pulls|pull] away, and the' : '{N} [breaks|break] off, and the';
      this.shownSay('air:hold', b, `${d ? told(this.called(d), how) : 'The'} guns of ${this.quarry() ?? placeName(this.place.name)} open up again on ${subjectOf(this.called(b)).whom}.`, { box, by, hold: false, ...(this.beats.has(box) ? { between: true } : {}) });
    }
    this.held = now;
  }

  /** What the scene reads of the guns' hold on a box: the group they are silent for and how long, or how soon the next pass is. */
  private heldLook(u: AirUnit, done: boolean): { hold?: number; holdLeft?: number; holdIn?: number } {
    const c = this.beats.get(u.id);
    const left = c ? Math.ceil(c.left * 10) / 10 : 0;
    if (this.held.has(u.id)) return { hold: this.held.get(u.id), holdLeft: left };
    const firing = SKY.flak.hold && c && !c.go && u.side === 'att' && this.place.gunLoss > 0 && !done && !away(u) && dist(u.x, u.y, SKY.target.x, SKY.target.y) <= SKY.flakR;
    return firing ? { holdIn: left } : {};
  }

  /**
   * Who a group's next loss is booked to ('flak' for the guns): the fractional ledger (R5), never an argmax and never a
   * draw. The loss credits each group that owed on it this tick its share of what was owed (a fraction, the shares
   * summing to one); it is booked to the one of those with the largest balance (on a tie the lower id, the guns last),
   * which gives one back. So over a battle each creditor's booked losses keep within about one of its share of them, and
   * two equal groups on one box share its losses, where the largest debt alone gave one of them all.
   */
  private creditor(u: AirUnit): number | 'flak' | null {
    const m = this.owedBy.get(u.id);
    if (!m || !m.size) return null;
    const due = [...m].filter(([, k]) => k > 0).sort(([a], [b]) => (a === 'flak' ? 1 : b === 'flak' ? -1 : a - b));
    const all = due.reduce((t, [, k]) => t + k, 0);
    if (!due.length || all <= 0) return null;
    const L = this.ledger.get(u.id) ?? new Map<number | 'flak', number>();
    this.ledger.set(u.id, L);
    let best: number | 'flak' = due[0][0], most = -Infinity;
    for (const [by, k] of due) {
      const v = (L.get(by) ?? 0) + k / all;
      L.set(by, v);
      // (A share's rounding is no lead: within a millionth it is a tie.)
      if (v > most + 1e-9) { most = v; best = by; }
    }
    L.set(best, L.get(best)! - 1);
    return best;
  }

  /**
   * A box hit this tick may have one of its bombers lose an engine and fall out of formation (the design's 1.6, ruling
   * 237.1): a chance of strag.k times what the box was owed, never more than strag.most at a time, never its last
   * aircraft in formation. The engine, and whether its airscrew is feathered or windmills, by the battle's own stream
   * for stragglers. A single-engined bomber (a carrier or dive bomber) cannot lose its one engine and stay up: its
   * engine is hit and runs rough, its airscrew still turning ('windmill', engine 1), and it falls back as a twin does.
   */
  private straggle(b: AirUnit): void {
    const G = SKY.strag;
    if (b.n <= 0 || b.strag.length >= G.most || b.n - b.strag.length <= 1) return;
    if (this.stragRng.next() >= G.k * b.owed) return;
    const m = this.owedBy.get(b.id);
    let by: number | 'flak' = 'flak', most = -Infinity;
    if (m) for (const [k, v] of m) if (v > most) { most = v; by = k; }
    const engines = enginesOf(b.model), four = engines === 4, single = engines === 1;
    // The same draws whatever the engines, so a box's stragglers fall out at the same moments whatever it flies.
    const one = 1 + this.stragRng.int(four ? 4 : single ? 1 : 2);
    // One engine: hit, still turning. Two engines: one out, feathered. Four: one dead and windmilling, or two out and
    // feathered (B38, B39); and before its bombs have gone, one cleanly feathered too, for a loaded heavy on three
    // engines seldom held the box at height (the historian's review, question 6: after the drop most could keep up, so
    // it does not fall out for that).
    const loaded = b.dropped <= 0 && !b.jettisoned;
    const x = four ? this.stragRng.next() * (loaded ? 3 : 2) : 0;
    const two = four && x >= 1 && x < 2, wind = four && x < 1;
    const eng = two ? [one, one % 4 + 1].sort((p, q) => p - q) : [one];
    const s: Straggler = {
      id: this.stragId++, eng, prop: wind || single ? 'windmill' : 'feather', why: by === 'flak' ? 'flak' : 'ftr', by, age: 0, back: 0, down: 0,
      rate: four ? this.stragRng.range(G.four.back[0], G.four.back[1]) : G.twin.back * SKY.speed.bmr, sink: four ? G.four.sink : G.twin.sink, cover: null,
    };
    // From its own stream, never a count: its dead engine may be burning as it falls out, and the crew may put it out.
    if (this.stragLook.chance(G.fire.k)) s.fire = this.stragLook.chance(G.fire.stays) ? Infinity : G.fire.out[0] + this.stragLook.next() * (G.fire.out[1] - G.fire.out[0]);
    // Shown as a model falling out of the box only when the loss it stands for brings a model down (AR1): the box's
    // losses so far, the stragglers ahead of it and itself, at the model's scale. Never the box's last model.
    const ahead = b.strag.filter((x) => this.stragShown.has(x.id)).length;
    const owed = Math.floor((b.n0 - b.n + b.strag.length + 1) / b.per + 0.5);
    if (b.per <= 1 || (owed > b.figures0 - b.figures + ahead && b.figures - ahead > 1)) this.stragShown.add(s.id);
    b.strag.push(s);
    // By name: the bomber that falls out keeps its seat, and the box's next loss, the straggler's, is that bomber.
    const B = this.seated.get(b.id);
    const seat = B && B.form.length ? this.seatFrom(B, B.form) : -1;
    if (seat >= 0) this.stragSeat.set(s.id, seat);
    // The UI director's words (ui-director/words-air-battle-dispatches.md, 21:19Z): both forms end alike. A
    // single-engined bomber has no engine to lose and fly on: its one engine is hit (the Mac's first Pearl Harbor run).
    const text = single
      ? s.why === 'flak' ? `Flak has hit the engine of ${this.aBomberOf(b, false)}, and it is falling out of formation.` : `${this.aBomberOf(b, true)} has taken a hit in the engine and is falling out of formation.`
      : s.why === 'flak' ? `Flak has knocked out an engine on ${this.aBomberOf(b, false)}, and it is falling out of formation.` : `${this.aBomberOf(b, true)} has lost an engine and is falling out of formation.`;
    this.shownSay('air:straggle', b, text, { id: s.id, box: b.id, model: this.stragShown.has(s.id) ? 1 : 0, eng: s.eng, prop: s.prop, why: s.why, by: s.by, ...(s.fire ? { fire: true } : {}), ...(B && seat >= 0 ? { bomber: toldOf(B, seat) } : {}) });
  }

  /** The aircraft a box loses next: its oldest straggler that has been seen to leave and has no escort over it; failing that, one in formation; failing that, any straggler. */
  private nextDown(b: AirUnit): Straggler | null {
    const G = SKY.strag;
    const k = b.strag.findIndex((s) => s.age >= G.seen && s.cover === null);
    const at = k >= 0 ? k : b.n > b.strag.length ? -1 : 0;
    return at >= 0 ? b.strag.splice(at, 1)[0] : null;
  }

  /**
   * One of a list of a box's seats, the likelier the greater its risk (a green crew's, as the campaign's own draw has
   * it: bombers.ts unlucky), taken out of the list; with 'spare' aircraft the box has beyond its seats, maybe one of
   * those (-1).
   */
  private seatFrom(B: Seated, pool: number[], spare = 0): number {
    let all = spare;
    for (const k of pool) all += B.all[k].risk;
    if (all <= 0) return -1;
    let x = this.seatRng.next() * all;
    for (let i = 0; i < pool.length; i++) { x -= B.all[pool[i]].risk; if (x < 0) return pool.splice(i, 1)[0]; }
    return spare > 0 || !pool.length ? -1 : pool.pop()!;
  }

  /**
   * Which bomber by name a box's loss is: its straggler's seat when the loss is a straggler's; otherwise one in
   * formation; failing that, one that had limped clear. -1 for a box not known by name.
   */
  private seatDown(u: AirUnit, s: Straggler | null): number {
    const B = this.seated.get(u.id);
    if (!B) return -1;
    let k = -1;
    if (s && this.stragSeat.has(s.id)) { k = this.stragSeat.get(s.id)!; this.stragSeat.delete(s.id); }
    else if (B.form.length || B.spare > 0) { k = this.seatFrom(B, B.form, B.spare); if (k < 0) B.spare--; }
    else if (B.away.length) k = this.seatFrom(B, B.away);
    if (k >= 0) B.fell.push(k);
    return k;
  }

  /** A straggler's seat goes back to its box's formation (it caught up), or among those that limped clear. */
  private seatBack(b: AirUnit, s: Straggler, to: 'form' | 'away'): void {
    const B = this.seated.get(b.id), k = this.stragSeat.get(s.id);
    if (!B || k === undefined) return;
    this.stragSeat.delete(s.id);
    B[to].push(k);
  }

  /**
   * Which bomber's gunners brought down a fighter whose loss is booked to a box known by name. The gunners' kills are
   * the box's that owed them (ruling 227): the loss's creditor ('by', booked by the ledger: creditor) is the box, and
   * the box is credited, one of its bombers by a stream of its own (gunRng, never seatRng: who is credited must not
   * move which named bomber falls). A loss booked to an escort or to the guns is
   * theirs, and no lot moves it. Returns the box and the seat, or null.
   */
  private gunnerOf(u: AirUnit, by: number | 'flak' | null | undefined): [number, number] | null {
    if (typeof by !== 'number' || !this.seated.has(by)) return null;
    const box = this.unit(by)!, B = this.seated.get(by)!;
    // Any bomber still in formation; failing that, one of the box's stragglers.
    const pool = B.form.length ? B.form : box.strag.map((s) => this.stragSeat.get(s.id)).filter((k): k is number => k !== undefined);
    if (!pool.length) return null;
    const k = this.vets.has(box.id) ? this.vetGunner(B, box, pool) : pool[this.gunRng.int(pool.length)];
    const got = B.shot.get(k) ?? {};
    got[u.nat] = (got[u.nat] ?? 0) + 1;
    B.shot.set(k, got);
    return [box.id, k];
  }

  /**
   * (Switch 'aces') Which bomber's gunners got a fighter in a box with veteran crews: a veteran crew's gunners at
   * 1 + ACES.vet.guns times a green crew's, the very share by which they make the box shoot harder (layAces), so the
   * box's kills are its crews' as they shot. From the gunners' own stream; with the switch off it is never called.
   */
  private vetGunner(B: Seated, box: AirUnit, pool: number[]): number {
    const V = ACES.vet, tour = V.from * tourOf(box.nat);
    const w = (k: number): number => (B.all[k].crew >= tour ? 1 + V.guns : 1);
    let x = this.gunRng.next() * pool.reduce((t, k) => t + w(k), 0);
    for (const k of pool) { x -= w(k); if (x < 0) return k; }
    return pool[pool.length - 1];
  }

  /** Where a straggler is: behind its box along its heading, and below it. */
  private stragAt(b: AirUnit, s: Straggler): { x: number; y: number } {
    return { x: b.x - Math.sin(b.face) * s.back, y: b.y - Math.cos(b.face) * s.back };
  }

  /**
   * 'A bomber of KG 2' for his own box, 'a German bomber of KG 2' for the enemy's (the UI director, 21:19Z), 'a bomber
   * of the 8th Bomb Group'; a box named for its aircraft 'one of the Shokaku and Zuikaku dive bombers', the enemy's 'one
   * of the Japanese ...', and 'how' after the name ('one of the ..., damaged,') (names.ts aCraftOf).
   */
  private aBomberOf(b: AirUnit, first: boolean, how = ''): string {
    const said = aCraftOf(b.name, 'bomber', this.adjOf(b), how);
    return first ? upFirst(said) : said;
  }

  /** A straggler that got clear of the fight and is on its way home. */
  private limped(b: AirUnit, s: Straggler, seen = false): void {
    b.away++;
    this.stragShown.delete(s.id);
    this.seatBack(b, s, 'away');
    // Told only when one is seen to get clear in the fight; those that go home with their box, or at the end, are not.
    this.shownSay('air:limped', b, seen ? `${this.aBomberOf(b, true, 'damaged')} has turned for home on its own.` : '', { id: s.id, box: b.id, ...this.stragAt(b, s) });
  }

  /**
   * Each tick, what the 3D game reads beyond the counts (the design's 1.5 to 1.8; the bridge passes 'extra' on): the
   * aircraft and tactics, a fighter's ammunition (1 full, 0 spent: its fight left above the share at which it breaks
   * off), fuel for the raid's fighters and its fire; a box's state (tight while steady, loose while wavering, broken
   * while routing) and its stragglers, each drifting back and down, one covered by a pair of its close escort.
   */
  private shown(u: AirUnit, dt: number): void {
    if (u.air === 'ftr') {
      const ammo = u.kit0 > 0 ? clamp01((u.vig - SKY.spent) / (1 - SKY.spent)) : 1;
      // 'cool': how its engines are cooled, for the shade of what a hit one trails (the art director; fates.ts coolOf).
      // For the pilots (shown only): the bombers an escort guards ('with'), the enemy group it is making for this tick
      // ('quarry': an interceptor's from before the groups meet, an escort's only while it has turned on an attacker),
      // and how good its pilots are ('skill').
      const q = flying(u) && !away(u) ? this.after.get(u.id) : undefined;
      // R1: the pass it will fly at the bomber box it has been given as its quarry, from then until it has another or none.
      const box = this.quarryBox(u);
      const pass = box && this.aimed.get(u.id) === box.id ? this.passes.get(`${u.id}:${box.id}`) : undefined;
      u.extra = {
        model: u.model, cool: coolOf(u.model), form: u.form, style: u.style, boxes: this.boxesOf(u), ammo: Math.round(ammo * 1000) / 1000,
        ...(u.job.do === 'escort' ? { role: roleOf(u.job), with: u.job.on } : {}),
        // A raid on troops: a group on its passes flies them low ('strafe'), and 'run' is how far down this pass it is.
        ...(u.job.do === 'strafe' ? { strike: 'strafe', run: Math.round((this.strafing.get(u.id)?.p ?? 0) * 1000) / 1000, passes: this.strafing.get(u.id)?.done ?? 0 } : {}),
        ...(q !== undefined ? { quarry: q } : {}),
        ...(pass ? { pass } : {}),
        skill: this.skill.get(u.id) ?? SKY.pilots.base,
        ...(u.def ? { def: u.def } : {}),
        ...(u.side === 'att' && u.fuel0 < SKY.fuel.home ? { fuel: Math.round(clamp01(u.fuel / Math.max(1, u.fuel0)) * 1000) / 1000 } : {}),
        // R3: the leader's choice ('aim', 'threat', and an escort's 'answer'; types.ts AirAim), read off what the rules hold.
        ...this.choiceOf(u),
        fire: u.fire.map((f) => ({ ...f, rate: Math.round(f.rate * 10_000) / 10_000 })),
        // (Switch 'units', squadrons.ts) Its squadrons as the 3D game lays them: models a squadron, and their names.
        ...(this.rules.units ? { squad: squadOf(u.name, u.nat, u.n0, u.figures0) } : {}),
        // (Switch 'aces') Its ace, painted on its lead aircraft by the 3D game (AirFeed.cpp reads extra.ace): his name, his victories, and whose.
        ...(this.aces.has(u.id) ? this.aceView(u) : {}),
      };
      return;
    }
    const done = u.dropped > 0 || u.jettisoned;
    u.extra = {
      model: u.model, cool: coolOf(u.model), form: u.form, ...(u.strike ? { strike: u.strike, run: Math.round(Math.min(1, u.run / SKY.run) * 1000) / 1000, drawAlt: Math.round(this.shownAlt(u)) } : {}),
      // The ship its wing goes for (S2): the 3D bends the last of its run onto it. Absent with none afloat to go for.
      ...(this.sea && u.side === 'att' && this.sea.quarryOf(u.corps) != null ? { quarry: this.sea.quarryOf(u.corps) } : {}), box: u.state === 'routing' ? 'broken' : u.state === 'wavering' ? 'loose' : 'tight', boxes: this.boxesOf(u), away: u.away,
      strag: u.strag.map((s) => ({ id: s.id, model: this.stragShown.has(s.id) ? 1 : 0, eng: s.eng, prop: s.prop, why: s.why, cover: s.cover ?? -1, back: Math.round(s.back), down: Math.round(s.down), ...(s.fire ? { fire: true } : {}), ...(s.join ? { join: true } : {}) })),
      // The guns firing at it: only over a defended target, on its way in, never once it turns for home (the brief),
      // and never while their own fighters are going in on it ('hold': the guns are silent for that pass, with the air
      // seconds of it left in 'holdLeft'; between passes 'holdIn' is the air seconds until the next, SKY.flak.hold).
      flak: u.side === 'att' && this.place.gunLoss > 0 && !done && !away(u) && !this.held.has(u.id) && dist(u.x, u.y, SKY.target.x, SKY.target.y) <= SKY.flakR ? SKY.flak.kinds[this.shownBand(u)] : [],
      ...this.heldLook(u, done),
      // (Switch 'aces') The veteran crews flying in it now, for its tag: 0 once the last of them is down or out of it.
      ...(this.vets.has(u.id) ? { vets: this.vetsFlying(u) } : {}),
      ...(this.night && u.side === 'att' ? this.darkShown(u) : {}),
    };
  }

  /**
   * R3 (the design director, pilot-ai 25 November 2026: the leader's choice in the view, shown only): a fighter group's
   * 'aim', 'threat' and, for an escort, 'answer' (types.ts AirAim). Read only: its job and quarry, the enemy each group
   * is making for this tick ('after', set as each group moved), contacts and heights. It decides nothing, draws no throw
   * and keeps nothing; the battle never reads it.
   */
  private choiceOf(u: AirUnit): AirAim {
    const out: AirAim = {};
    if (!flying(u)) return out;
    const j = u.job;
    if (!away(u)) {
      // An interceptor's quarry; a hunter's or a patrol's, while it is making for one.
      const q = j.do === 'intercept' ? (this.valid(u, j) ? this.unit(j.on) : undefined) : j.do === 'hunt' || j.do === 'patrol' ? this.unitAfter(u) : undefined;
      if (q && q.side !== u.side) out.aim = q.air === 'bmr' ? 'bombers' : 'escort';
      if (j.do === 'escort') {
        const e = this.unitAfter(u);
        if (e && e.side !== u.side && e.air === 'ftr') out.answer = { box: this.boxOn(e, u.side)?.id ?? j.on, on: e.id };
      }
    }
    // The enemy fighter group coming down on it: the nearest of those making for it this tick.
    let by: AirUnit | null = null, bd = Infinity;
    for (const v of this.units) {
      if (v.side === u.side || v.air !== 'ftr' || !flying(v) || away(v) || this.after.get(v.id) !== u.id) continue;
      const d = dist(u.x, u.y, v.x, v.y);
      if (d < bd) { bd = d; by = v; }
    }
    if (by) out.threat = { by: by.id, bounce: by.band > u.band || (by.bounce > 0 && u.contacts.includes(by.id)) };
    return out;
  }

  /**
   * The 3D air thread's shown-only asks (26 November 2026; types.ts AirShown): each group's 'fight', 'rise', 'hold' and
   * 'bounce', added to the extra shown() built this tick, once every group has moved and settled, so every group of a
   * fight sees the same fight. Read only: the groups' points, heights, jobs, contacts and edges, the enemy each makes
   * for this tick ('after'), this tick's dives in the log, and the ticket's fields; what it needs from the tick before
   * it keeps in shownKept, which nothing else reads. It decides nothing and draws no throw; the battle never reads it.
   */
  private shownMore(): void {
    const K = this.shownKept;
    const r1 = (v: number): number => Math.round(v * 10) / 10;
    // This tick's dives from above: the 'air:bounce' events at the end of the log, back to the first of an earlier tick.
    const dove = new Set<number>();
    for (let i = this.log.length - 1; i >= 0 && this.log[i].t === this.t; i--) {
      const e = this.log[i];
      if (e.what === 'air:bounce' && e.unit !== undefined) dove.add(e.unit);
    }
    // The fights, knot-sized: the fighter groups joined by fighter-to-fighter contacts both hold (a group gone or
    // withdrawn this tick holds none), found from the lowest id up. A bomber box is never walked through, so it links
    // no two knots, and it carries no fight; each knot names the boxes it is in contact with (a contact both hold). A
    // fighter group whose only contacts are boxes is a knot of one; one with no contact both hold is in no fight.
    const fights = new Map<number, NonNullable<AirShown['fight']>>();
    const done = new Set<number>();
    const joined = (a: AirUnit, id: number): AirUnit | null => {
      const b = this.unit(id);
      return b && !off(b) && b.contacts.includes(a.id) ? b : null;
    };
    for (const u of [...this.units].sort((a, b) => a.id - b.id)) {
      if (u.air !== 'ftr' || off(u) || !u.contacts.length || done.has(u.id)) continue;
      const all: AirUnit[] = [], todo = [u], boxes = new Set<number>();
      let held = false;
      done.add(u.id);
      while (todo.length) {
        const a = todo.pop()!;
        all.push(a);
        for (const id of a.contacts) {
          const b = joined(a, id);
          if (!b) continue;
          held = true;
          if (b.air !== 'ftr') boxes.add(b.id);
          else if (!done.has(b.id)) { done.add(b.id); todo.push(b); }
        }
      }
      if (!held) continue;
      all.sort((a, b) => a.id - b.id);
      let x = 0, y = 0, x0 = 0, y0 = 0;
      for (const a of all) {
        const was = K.at.get(a.id) ?? a;
        x += a.x; y += a.y; x0 += was.x; y0 += was.y;
      }
      const n = all.length, f: NonNullable<AirShown['fight']> = {
        id: all[0].id, x: r1(x / n), y: r1(y / n),
        vx: Math.round(((x - x0) / n / DT) * 100) / 100, vy: Math.round(((y - y0) / n / DT) * 100) / 100,
        groups: all.map((a) => a.id),
      };
      if (boxes.size) { const bs = [...boxes].sort((a, b) => a - b); f.box = bs[0]; f.boxes = bs; }
      for (const a of all) fights.set(a.id, f);
    }
    const dt = DT * SKY.scale;
    for (const u of this.units) {
      const add: AirShown = {};
      const f = fights.get(u.id);
      if (f) add.fight = { ...f, groups: [...f.groups], ...(f.boxes ? { boxes: [...f.boxes] } : {}) };
      // Off the ground: the tick a group that was waiting on its field is given a job, it is scrambled.
      if (K.waited.has(u.id) && u.job.do !== 'wait') K.rise.set(u.id, this.t);
      const at = K.rise.get(u.id);
      if (at !== undefined) {
        if (!off(u) && u.to > u.band) {
          // The ticks left of its climb, as fly() counts them: climbT grows by dt a tick, a band at SKY.bands.climb.
          let c = u.climbT, k = 0;
          for (let b = u.band; b < u.to; b++, c = 0) while (c < SKY.bands.climb) { c += dt; k++; }
          const s = this.place.starts[u.corps];
          add.rise = { x: r1(s?.x ?? u.homeX), y: r1(s?.y ?? u.homeY), at, from: 0, to: SKY.bands.alt[u.to], over: r1(this.t + k * DT - at) };
        } else K.rise.delete(u.id);
      }
      if (u.air === 'ftr' && flying(u) && !away(u) && u.job.do === 'patrol' && !this.after.has(u.id)) add.hold = { x: r1(u.job.x), y: r1(u.job.y) };
      // The dive from above: touch() puts the group on its enemy's band at once, so the drop itself takes no time by
      // rule ('over' 0). What the rules do count is the dive's edge (u.bounce, SKY.edge.bounceFor air seconds).
      if (dove.has(u.id)) {
        K.dive.set(u.id, { at: this.t, from: Math.round(K.at.get(u.id)?.alt ?? u.alt), to: Math.round(u.alt), edge: u.bounce > 0 ? r1(SKY.edge.bounceFor / SKY.scale) : 0 });
      }
      const dv = K.dive.get(u.id);
      if (dv) {
        if (!off(u) && (u.bounce > 0 || dv.at === this.t)) add.bounce = { from: dv.from, to: dv.to, at: dv.at, over: 0, edge: dv.edge, left: dv.edge > 0 ? r1(u.bounce / SKY.scale) : 0 };
        else K.dive.delete(u.id);
      }
      // A group not rebuilt this tick (gone or withdrawn) drops the keys it carried; the rest take what is true now. (A
      // bomber box's own 'hold', the fighter group its guns hold their fire for, is shown()'s, and stays as it is.)
      const ex = u.extra ?? {};
      const mine = (k: string): boolean => (k === 'fight' || k === 'rise' || k === 'bounce' || (k === 'hold' && u.air === 'ftr')) && k in ex;
      if (Object.keys(add).length || Object.keys(ex).some(mine)) {
        const rest: Record<string, unknown> = {};
        for (const k of Object.keys(ex)) if (!mine(k)) rest[k] = ex[k];
        u.extra = { ...rest, ...add };
      }
    }
    K.waited = new Set(this.units.filter((u) => u.job.do === 'wait').map((u) => u.id));
    for (const u of this.units) if (!off(u)) K.at.set(u.id, { x: u.x, y: u.y, alt: u.alt });
  }

  /** The group a group is making for this tick (aim), if any. */
  private unitAfter(u: AirUnit): AirUnit | undefined {
    const id = this.after.get(u.id);
    return id === undefined ? undefined : this.unit(id);
  }

  /**
   * The bomber box of side 'side' an enemy fighter group is making for (its quarry), or failing that one it is in
   * contact with; null for neither.
   */
  private boxOn(v: AirUnit, side: Side): AirUnit | null {
    const isBox = (b: AirUnit | undefined): b is AirUnit => !!b && b.air === 'bmr' && b.side === side && flying(b);
    const q = v.job.do === 'intercept' ? this.unit(v.job.on) : undefined;
    if (isBox(q)) return q;
    for (const i of v.contacts) { const b = this.unit(i); if (isBox(b)) return b; }
    return null;
  }

  /** A strike on a fleet at sea: the bombs fall on the fleet, as the ticket's title names it ("the Mobile Force"), not
   * on the place; undefined for any other raid, a harbour's included. */
  private quarry(): string | undefined {
    const name = this.place.ships && !this.place.ships.law.harbour ? this.place.ships.law.fleets[0]?.name : undefined;
    // (And the bombers of a fight for the sky go for the airfields: AirPlace.fields.)
    return name ? fleetName({ name }) : this.place.fields ? airfieldsOf(this.place.name) : undefined;
  }

  /** The band a box is drawn at: a torpedo box flies its run in low, though it is counted in the middle (ships.ts BAND). */
  private shownBand(u: AirUnit): Band { return u.strike === 'torpedo' && !u.dropped && dist(u.x, u.y, SKY.target.x, SKY.target.y) <= SKY.flakR ? 0 : u.band; }
  private shownAlt(u: AirUnit): number { return this.shownBand(u) === u.band ? u.alt : SKY.bands.alt[this.shownBand(u)]; }

  /**
   * A box's stragglers each tick, shown or not (the box's next loss is its straggler's, so the way each loss goes, which
   * the dispatches tell, follows them): each drifts back and down, its fire may go out, it may catch its box up after
   * the drop, or get clear and limp home; one is covered by a pair of its close escort. Told only when shown.
   */
  private drift(u: AirUnit, dt: number): void {
    const G = SKY.strag, done = u.dropped > 0 || u.jettisoned;
    for (const s of [...u.strag]) {
      s.age += dt;
      // The crew put the fire out (Brian: "after they put out the fire"), feathering the dead engine's propeller as they
      // fired its bottle (the historian; the art director: it stops feathered, and keeps a soot streak); a carrier or
      // dive bomber's one engine runs on, rough. One that never goes out burns on.
      if (s.fire !== undefined && s.fire > 0 && s.fire !== Infinity && (s.fire -= dt) <= 0) {
        s.fire = 0;
        if (enginesOf(u.model) > 1) s.prop = 'feather';
        this.shownSay('air:fireout', u, `On ${this.aBomberOf(u, false)}, the crew put out the engine fire.`, { id: s.id, box: u.id, prop: s.prop, ...this.stragAt(u, s) });
      }
      // Once its box has dropped and its fire is out, a heavy on three engines may catch the box up: most with the dead
      // engine feathered, few with it windmilling (the historian). A twin on one engine, or a carrier or dive bomber with
      // its one engine hit, never does.
      if (done && s.join === undefined && !(s.fire !== undefined && s.fire > 0)) {
        const p = enginesOf(u.model) === 4 && s.eng.length === 1 ? (s.prop === 'feather' ? G.join.feather : G.join.windmill) : 0;
        s.join = p > 0 && this.stragLook.chance(p);
        if (s.join) { s.rate = -G.join.close; s.sink = -G.join.climb; }
      }
      s.back += s.rate * dt;
      s.down += s.sink * dt;
      if (!done) s.back = Math.min(s.back, G.held);
      else if (s.join && s.back <= 0) {
        u.strag.splice(u.strag.indexOf(s), 1);
        this.stragShown.delete(s.id);
        this.seatBack(u, s, 'form');
        this.shownSay('air:regain', u, this.regainWords(u, s), { id: s.id, box: u.id, prop: s.prop });
        continue;
      } else if (s.back > G.clear) { u.strag.splice(u.strag.indexOf(s), 1); this.limped(u, s, true); }
      if (s.join) s.down = Math.max(0, s.down);
    }
    const guard = this.units.find((f) => f.job.do === 'escort' && f.job.on === u.id && f.job.close && flying(f) && !away(f) && !f.contacts.length);
    u.strag.forEach((s, k) => { s.cover = k === 0 && guard ? guard.id : null; });
  }

  /**
   * A straggler back with its box, naming the engines it still has from its type, in words, as an idiom (the UI
   * director, 20 November 15:02Z): 'on three engines' for a four-engined bomber, 'on one engine' for a twin, nothing
   * for a single-engined one. At night there is no formation: it stays with the stream (the historian; the words a
   * placeholder for the UI director).
   */
  private regainWords(u: AirUnit, s: Straggler): string {
    const left = enginesOf(u.model) - s.eng.length;
    const on = enginesOf(u.model) <= 1 || left < 1 ? '' : `, on ${['', 'one', 'two', 'three'][left] ?? String(left)} engine${left === 1 ? '' : 's'},`;
    return this.place.night
      ? `${this.aBomberOf(u, true)}${on} stays with the stream.`
      : `${this.aBomberOf(u, true)}${on} has caught up and is back in formation.`;
  }

  /** An event only a shown battle tells: the straggler's, a hit it survives (tests/battle-air-realism.test.ts). */
  private shownSay(what: FieldEvent['what'], u: AirUnit | null, text: string, extra?: Record<string, unknown>, cue?: string): void {
    if (this.show) this.say(what, u, text, extra, cue);
  }

  /** Morale, leaving the board, and the end of a group. */
  private settle(u: AirUnit, dt: number): void {
    if (u.bounce > 0) {
      u.bounce = Math.max(0, u.bounce - dt);
      // The dive that ended its staff's climb has run its course: from here the group is priced as any other.
      if (u.bounce <= 0 && u.rise) u.rise = false;
    }
    if (u.n <= 0) { this.state(u, 'gone', told(this.called(u), '{N} [is|are] wiped out.')); return; }
    u.str = u.n / u.n0;
    if (!u.contacts.length) u.mor = Math.min(SKY.morale.base + SKY.morale.ready, u.mor + SKY.morale.mend * dt);
    const was = u.state;
    if (u.mor < SKY.morale.routing && was !== 'routing') {
      // One notice for one event (the UI director, 18:28Z): the break says the bombs went too.
      const dump = u.air === 'bmr' && !u.dropped && !u.jettisoned;
      if (dump) u.jettisoned = true;
      this.state(u, 'routing', dump ? told(this.called(u), '{N} [breaks|break]: [it jettisons its|they jettison their] bombs and [turns|turn] for home.') : told(this.called(u), '{N} [breaks|break] off and [heads|head] for home.'));
      u.job = { do: 'home' };
    } else if (was !== 'routing' && u.mor < SKY.morale.wavering && was !== 'wavering') this.state(u, 'wavering', told(this.called(u), '{N} [is|are] wavering.'));
    else if (was === 'wavering' && u.mor >= SKY.morale.wavering + 0.05) this.state(u, 'steady', told(this.called(u), '{N} [steadies|steady].'), 'rallied');
    // For the models: what it is doing, and whom it is fighting.
    u.engaged = u.contacts[0];
    u.act = u.job.do === 'wait' ? 'idle' : u.state === 'routing' ? 'rout' : u.contacts.length ? 'fight' : 'march';
    if (u.air === 'bmr') this.drift(u, dt);
    if (this.show) this.shown(u, dt);
    // Off the board: a raider past its own edge, a defender down at its airfield.
    if (u.job.do === 'home' || (u.job.do === 'route' && (u.dropped || u.jettisoned))) {
      const gone = u.side === 'att' ? u.y <= 0 : dist(u.x, u.y, u.homeX, u.homeY) <= 1_500;
      if (gone) this.state(u, 'withdrawn', u.side === 'att' ? told(this.called(u), '{N} [is|are] clear of the fight and [heads|head] for home.') : told(this.called(u), '{N} [lands|land].'));
    }
  }

  private state(u: AirUnit, s: UnitState, text: string, what?: FieldEvent['what']): void {
    if (u.state === s) return;
    u.state = s;
    if (s === 'gone' || s === 'withdrawn') { u.act = 'down'; u.speed = 0; u.engaged = undefined; u.contacts = []; if (s === 'gone') u.figures = 0; }
    if (s === 'withdrawn') for (const st of u.strag.splice(0)) this.limped(u, st);
    this.say(what ?? (s === 'steady' ? 'rallied' : s), u, text);
  }

  /** Every bomber has bombed or turned back (with no bombers, every raider is on its way home), and nobody is in a fight. */
  winding(): boolean {
    const att = this.units.filter((u) => u.side === 'att');
    const fighting = this.units.some((u) => flying(u) && u.contacts.length > 0);
    const done = (u: AirUnit): boolean => off(u) || u.job.do === 'home' || u.state === 'routing' || (u.air === 'bmr' && (u.dropped > 0 || u.jettisoned));
    const bombers = att.filter((u) => u.air === 'bmr');
    // (A raid on troops is not over while its fighters are still going down on them.)
    if (this.troops && att.some((u) => !off(u) && u.job.do === 'strafe')) return false;
    // A fight for the sky is over once nobody is left to fight for it: every defender down, gone or on its way home, none
    // still to take off. Until 26 December 2026 the sweep then circled an empty sky until its fuel ran out, up to 25
    // minutes of the player's time (the air battle tester); the verdict goes by the losses, so it is the same.
    const swept = this.sweepers() && this.units.every((u) => u.side !== 'def' || done(u));
    return !fighting && (bombers.length ? bombers.every(done) : swept || att.every(done));
  }

  /** The raid's fighters fight for the sky themselves: a fight for the sky, or a raid on troops, flown without bombers. */
  private sweepers(): boolean {
    return (this.place.mission === 'superiority' || !!this.troops) && !this.units.some((u) => u.side === 'att' && u.air === 'bmr');
  }

  /**
   * The sweep that has cleared the sky (winding) turns for home where everybody can see it, and says so: it circled on
   * among its own while the battle wound up. Nobody can meet anybody any more, so the result stays what it was.
   */
  private sweptHome(): void {
    if (!this.sweepers()) return;
    const us = this.units.filter((u) => u.side === 'att' && !off(u) && u.job.do !== 'home' && u.state !== 'routing');
    if (!us.length) return;
    for (const u of us) this.goHome(u);
    const { att, def } = this.ticket;
    this.say('air:swept', null, `${def.human ? 'None of your fighters' : `No ${att.human ? 'enemy' : def.adj} fighter`} is left to fight over ${placeName(this.place.name)}: ${att.human ? 'your' : `the ${att.adj}`} fighters turn for home.`, { side: 'att' });
  }

  /**
   * A raid that has bombed is ahead or behind as it stands, the chance says the other side will have it, and a defender
   * with fight left for bombers comes on behind it, near enough to have a box before that is SKY.catch short of the raid's
   * edge of the map: the battle waits for it. Until 26 December 2026 a minute on the rules' clock without contact ended
   * the battle with such a group a few kilometers behind the raid: 50 fighters over Zhitomir that had taken off as the
   * bombs fell never fired, and a raid at 1 in 20 was a decisive victory (the air battle tester; 6 of 2,300 raids). Where
   * they could change nothing, one raid in twenty, nobody waits minutes for them: the raid's losses are 1 in 100 lower.
   */
  private closing(): boolean {
    const boxes = this.units.filter((b) => b.side === 'att' && b.air === 'bmr' && flying(b) && b.y > SKY.catch && this.place.law.most * b.n0 > b.n0 - b.n);
    if (!boxes.length || !this.onBoxes) return false;
    return this.units.some((u) => u.side === 'def' && u.air === 'ftr' && flying(u) && !away(u) && u.job.do === 'intercept' && u.kit.bmr > SKY.spent * u.kit0 * this.onBoxes
      && boxes.some((b) => dist(u.x, u.y, b.x, SKY.catch) / SKY.speed.ftr <= (b.y - SKY.catch) / SKY.speed.bmr))
      && (this.score().ratio >= 1) !== (this.staffChance() >= 0.5);
  }

  private end(dt: number): void {
    const att = this.units.filter((u) => u.side === 'att');
    if (att.every(off)) return this.finish('rout');
    if (this.gaveUp || this.quitter() === 'att') return this.finish('withdrew');
    if (this.t >= this.ticket.limit) return this.finish('time');
    const over = this.winding();
    if (over) this.sweptHome();
    this.quietFor = over && !this.closing() ? this.quietFor + dt : 0;
    if (this.quietFor >= SKY.quiet) this.finish('objective');
  }

  // ---------------------------------------------------------------------------------------------------------------

  command(c: Command, by: Side): boolean {
    if (this.over) return false;
    const mine = (ids?: number[]): AirUnit[] => (ids ?? []).map((i) => this.unit(i)!).filter((u) => u && u.side === by && !off(u) && u.state !== 'routing');
    const fighters = (ids?: number[]): AirUnit[] => mine(ids).filter((u) => u.air === 'ftr' && u.job.do !== 'wait');
    // One that has fought itself out is on its way home to rearm, and an order that sends it back is refused: it would only
    // fly into the fight with empty guns and turn for home again within the second (tire). Not in a raid on troops: its
    // raider's groups may still go down to strafe with what they carry after the fight (goDown), and take their orders.
    const armed = (us: AirUnit[]): AirUnit[] => (this.troops && by === 'att' ? us : us.filter((u) => u.job.do !== 'home' || u.air !== 'ftr' || u.vig >= SKY.spent));
    switch (c.do) {
      case 'auto': this.ai[c.side] = c.on; if (c.on) this.think(c.side, true); return true;
      // Hand it to the staff (ruling 217(4), the design director 18:27Z): the rest is settled at once from where each
      // side stands, and what has been fought stays fought. The rules then hold it inside the dice's run as always.
      case 'dice': this.settleNow(); return true;
      case 'withdrawAll': {
        if (c.side !== by) return false;
        this.gaveUp = by;
        for (const u of this.units) if (u.side === by && !off(u)) { this.markQuit(u); this.goHome(u); }
        this.keptUp(this.units.filter((u) => u.side === by));
        this.end(0);
        return true;
      }
      case 'withdraw': { const us = mine(c.units); us.forEach((u) => { this.markQuit(u); this.goHome(u); }); this.keptUp(us); if (this.quitter() === 'att') this.end(0); return us.length > 0; }
      case 'move': case 'hold': {
        const us = armed(fighters(c.units));
        for (const u of us) u.job = c.do === 'move' ? { do: 'patrol', x: c.x, y: c.y } : { do: 'patrol', x: u.x, y: u.y };
        this.keptUp(us);
        return us.length > 0;
      }
      case 'attack': {
        const e = this.unit(c.target);
        if (!e || e.side === by || !flying(e)) return false;
        const us = armed(fighters(c.units));
        // (what it leaves for this, to go back to; one sent on from quarry to quarry goes back to what it did at first)
        if (this.rules.rejoin) for (const u of us) if (u.job.do !== 'intercept' || !this.sent.has(u.id)) this.sent.set(u.id, { ...u.job });
        for (const u of us) u.job = { do: 'intercept', on: e.id };
        this.keptUp(us);
        this.aimAll();
        return us.length > 0;
      }
      case 'air:escort': {
        const b = this.unit(Number(c.target));
        if (!b || b.side !== by || b.air !== 'bmr' || off(b)) return false;
        const us = armed(fighters(c.units));
        for (const u of us) { u.job = { do: 'escort', on: b.id, close: c.close !== false }; u.to = c.close !== false ? b.band : u.to; }
        this.keptUp(us);
        return us.length > 0;
      }
      case 'air:hunt': { const us = armed(fighters(c.units)); us.forEach((u) => { u.job = { do: 'hunt' }; }); this.keptUp(us); return us.length > 0; }
      // A raid on troops (release 2): send fighters down on the troops now, or ({ hold: true }) keep them up with the
      // bombers, so that they never go down on their own. Nothing else is offered: the campaign books the troops by
      // the bombers that drop and the fighters that strafe, not by which part of the column is hit.
      case 'air:strafe': {
        if (!this.troops) return false;
        // (With the strafers' rule a group gone for the raid, the design director 19:09Z item 2, is on its way home, and an
        // order to send it down is still answered, below.)
        const us = fighters(c.units).filter((u) => u.side === 'att' && (u.job.do !== 'home' || (c.hold !== true && !!this.gone?.has(u.id))) && !this.strafing.get(u.id)?.over);
        if (c.hold === true) {
          for (const u of us) {
            this.keepUp.add(u.id);
            if (u.job.do !== 'strafe') continue;
            const box = this.units.filter((b) => b.side === 'att' && b.air === 'bmr' && !off(b) && !away(b)).sort((a, b) => dist(u.x, u.y, a.x, a.y) - dist(u.x, u.y, b.x, b.y) || a.id - b.id)[0];
            u.job = box ? { do: 'escort', on: box.id, close: true } : { do: 'patrol', x: SKY.target.x, y: SKY.target.y };
            u.to = box ? box.band : 1;
          }
          return us.length > 0;
        }
        for (const u of us) {
          this.keepUp.delete(u.id);
          // (The strafers' rule: a group that carries nothing as it is sent down, or is gone for the raid, turns for home,
          // and the order is answered in place of a silent yes: the UI director, 19:10Z A6; the group named by her one
          // rule for this lane, 21:22Z g, theGroupName: "Groupement de Chasse 3 has ...", "The 2nd Fighter Group has ...".)
          if (!this.goDown(u, u.job.do === 'escort' ? u.job.on : this.strafing.get(u.id)?.box ?? null)) {
            const many = subjectOf(this.called(u)).many;
            this.say('air:no-strafe', u, `${upFirst(this.groupName(u))} ${many ? 'have' : 'has'} no fight left to strafe with and ${many ? 'turn' : 'turns'} for home.`);
          }
        }
        return us.length > 0;
      }
      case 'air:band': {
        const b = Number(c.band);
        if (b !== 0 && b !== 1 && b !== 2) return false;
        const us = armed(mine(c.units).filter((u) => u.job.do !== 'wait'));
        // The player's own height order is priced as always, so it ends a staff's climb. Above the low band it takes a
        // group off its passes on the troops.
        us.forEach((u) => {
          if (u.job.do === 'strafe' && b > 0) { u.job = { do: 'patrol', x: u.x, y: u.y }; this.keptUp([u]); }
          u.to = b as Band; u.climbT = 0; u.rise = false;
        });
        return us.length > 0;
      }
      // A night raid (release 2, night.ts). Which flares to bomb on: go round once more for the green, or bomb as they lie.
      case 'air:flares': {
        if (!this.night) return false;
        const us = mine(c.units).filter((u) => u.air === 'bmr' && u.job.do === 'route' && !u.dropped && !u.jettisoned && !this.night!.of(u.id).been);
        for (const u of us) {
          const g = this.night.of(u.id);
          if (g.wait === (c.wait === true)) continue;
          g.wait = c.wait === true;
          // Called back in off its circle: it turns in from where it is, and has seen the green if they are down.
          if (!g.wait && g.round) { g.been = this.night.flares.green.at !== null; g.round = null; }
          this.say('air:round', u, g.wait ? told(this.called(u), '{N} will go round again and wait for the green flares.') : told(this.called(u), '{N} [goes|go] straight in.'), { wait: g.wait });
        }
        return us.length > 0;
      }
      // The corkscrew: shakes off a night fighter or a searchlight, and nobody can bomb while it lasts.
      case 'air:corkscrew': {
        if (!this.night) return false;
        const us = mine(c.units).filter((u) => u.air === 'bmr' && this.night!.screw(this.night!.of(u.id)));
        for (const u of us) this.say('air:corkscrew', u, told(this.called(u), '{N} [corkscrews|corkscrew].'), { for: NIGHT.corkscrew.for });
        return us.length > 0;
      }
      case 'air:jettison': {
        const us = mine(c.units).filter((u) => u.air === 'bmr' && !u.dropped && !u.jettisoned);
        for (const u of us) { u.jettisoned = true; u.job = { do: 'home' }; this.say('air:jettison', u, told(this.called(u), '{N} [jettisons its|jettison their] bombs and [turns|turn] for home.'), { n: u.n }); }
        return us.length > 0;
      }
      default: return false;
    }
  }

  /**
   * A group sent home by an order before it ever met an enemy (a bomber group before it bombed; a raid's fighter group
   * before its first strafing pass on the troops: release 2, the design director, 26 November 2026 02:20Z, "it
   * delivered its blow and then went home, so it did not break off"; only a raid on troops ever has a pass).
   */
  private markQuit(u: AirUnit): void {
    if (!this.met.has(u.id) && !(u.air === 'bmr' && u.dropped > 0) && !((this.strafing.get(u.id)?.done ?? 0) > 0)) this.quitUnmet.add(u.id);
  }

  /**
   * The side that gave the battle up: BREAK OFF ALL, or every one of its groups sent home before it met an enemy, one
   * at a time or together. Its verdict goes against it, and it wins no sky (air.ts fly). It needs an enemy to give up to
   * (the design director, 16:37Z): only where the other side has a group on the field that could have met it, up or
   * waiting to scramble (the defence rises on the warning, so a raid turned back in its first second still had one).
   * Going home over an empty sky gives nothing away: a sweep that finds no enemy holds the sky unopposed.
   */
  private quitter(): Side | null {
    const foeOn = (side: Side): boolean => this.units.some((u) => u.side !== side && (side === 'def' || u.air === 'ftr'));
    if (this.gaveUp) return foeOn(this.gaveUp) ? this.gaveUp : null;
    for (const side of ['att', 'def'] as Side[]) {
      const us = this.units.filter((u) => u.side === side);
      if (us.length && foeOn(side) && us.every((u) => this.quitUnmet.has(u.id))) return side;
    }
    return null;
  }

  /** A raid on troops: the raid's fighters given another order no longer go down on their own. */
  private keptUp(us: AirUnit[]): void {
    if (this.troops) for (const u of us) if (u.side === 'att') this.keepUp.add(u.id);
  }

  private goHome(u: AirUnit): void {
    if (u.air === 'bmr' && !u.dropped && !u.jettisoned && u.side === 'att') { u.jettisoned = true; this.say('air:jettison', u, told(this.called(u), '{N} [jettisons its|jettison their] bombs and [turns|turn] for home.'), { n: u.n }); }
    u.job = { do: 'home' };
  }

  /** Each side's fighting strength still in the air, as a share of what both sent up (the view's balance). */
  balance(): Record<Side, number> {
    const power = (s: Side): number => this.units.filter((u) => u.side === s).reduce((t, u) => t + u.n * u.q, 0);
    const p0 = (s: Side): number => this.units.filter((u) => u.side === s).reduce((t, u) => t + u.n0 * u.q, 0);
    const all = p0('att') + p0('def') || 1;
    return { att: power('att') / all, def: power('def') / all };
  }

  /**
   * The view, with land's two army bars in land's shape: breaking (how near each side is to breaking off, 0 to 1; it
   * breaks at 1) and contact (battle seconds of the first contact, null before it), so the 3D top bar reads both alike.
   */
  view(as?: Side): BattleView<AirUnit> & { breaking: Record<Side, number>; contact: number | null; ships?: ReturnType<ShipBook['view']>; marks?: ReturnType<TroopBook['view']>; night?: NightView } {
    const units = this.units.map((u) => ({ ...u, spotted: { att: this.sees('att', u), def: this.sees('def', u) } }))
      .filter((u) => !as || u.side === as || u.spotted[as]);
    const events = this.events;
    this.events = [];
    return { t: this.t, limit: this.ticket.limit, units, balance: this.balance(), events, zones: this.zones, ai: { ...this.ai }, over: this.over, breaking: { att: this.nearBreak('att'), def: this.nearBreak('def') }, contact: this.metAt, ...(this.sea ? { ships: this.sea.view() } : {}), ...(this.troops ? { marks: this.troops.view() } : {}), ...(this.night ? { night: this.nightView() } : {}) };
  }

  /** Every event so far, for the after-action card and replays. */
  history(): FieldEvent[] { return [...this.log]; }

  // ---------------------------------------------------------------------------------------------------------------

  /**
   * The rest of the raid, settled at once from where each side stands (ruling 217(4)). Each fighter group still in the
   * fight deals what it has left before it would break off, at the strength it has now, to the enemies still in play:
   * a group the player drove off deals nothing more, a battered one less, and a box left without its escort pays for
   * it, as the board would have made it pay. Bombers still coming on get through; those that turned back stay turned.
   */
  /**
   * What the rest of the raid would still cost each pool from where each side stands, at even luck: the defending
   * fighters ('foe'), the raid's fighters ('ftr') and its bombers ('bmr'). Each fighter group's fight left, at its
   * strength now, against the enemy still in play, and the guns' run each box has still to fly. Groups on the ground
   * count: they would come up.
   */
  private expect(): { foe: number; ftr: number; bmr: number } {
    const live = this.units.filter((u) => !off(u));
    const inPlay = (v: AirUnit): boolean => !away(v);
    const out = { foe: 0, ftr: 0, bmr: 0 };
    const took = new Map<number, number>();
    // (A box's gunners count as a fighter group's fight does: against the enemy fighters still in play.)
    for (const u of live) {
      if (away(u) || u.kit0 <= 0) continue;
      const vig = (u.kit.ftr + u.kit.bmr) / u.kit0;
      if (vig <= SKY.spent) continue;
      const k = ((vig - SKY.spent) / vig) * (u.n / u.n0) * (u.state === 'wavering' ? SKY.edge.wavering : 1);
      const F = live.filter((v) => v.side !== u.side && v.air === 'ftr' && inPlay(v)), Bs = live.filter((v) => v.side !== u.side && v.air === 'bmr' && inPlay(v));
      if (F.length) out[u.side === 'att' ? 'foe' : 'ftr'] += u.kit.ftr * k;
      const nB = Bs.reduce((s, v) => s + v.n, 0);
      for (const b of Bs) {
        const most = this.place.law.most * b.n0 - (b.n0 - b.n) - (took.get(b.id) ?? 0);
        const hit = most > 0 ? Math.min(most, u.kit.bmr * k * (b.n / Math.max(1, nB)) * this.coverDue(b, live)) : 0;
        took.set(b.id, (took.get(b.id) ?? 0) + hit);
        out.bmr += hit;
      }
    }
    for (const b of live) if (b.air === 'bmr' && b.side === 'att' && inPlay(b)) out.bmr += b.n * this.place.gunLoss * SKY.flak.band[b.band] * this.flakNorm * (1 - b.shot);
    // A raid on troops: the ground fire still to come on the passes the raid's fighters have yet to fly.
    if (this.troops) for (const u of live) out.ftr += this.fireEach * this.passesAhead(u);
    return out;
  }

  /**
   * A raid on troops: the fighters a group is still expected to put on the troops, as passes' shares of it (its
   * fighters now, as the campaign weighs them, times the passes left over the passes a group flies): those of a group on
   * its passes, or of an escort that will go down once its bombers have bombed; none for one held up, gone home or done.
   * With the strafers' rule, each in proportion to the fight it carries (carries): the pass under way at the share it
   * began with, the passes not yet begun at what it should carry by then (carriesThen).
   */
  private passesAhead(u: AirUnit): number {
    if (!this.willStrafe(u)) return 0;
    const s = this.strafing.get(u.id), S = TROOPS.strafe;
    // (One that carries none now is owed nothing ahead, as round six had it: at its go-down, or between its passes, it
    // turns for home. willStrafe no longer reads the share: it is judged at the go-down, 19:09Z item 2.)
    if (this.troops!.law.reach && !(this.carries(u) > 0)) return 0;
    if (this.troops!.law.reach) return (u.n * reachOf(u) * (this.carriesThen(u) * (S.passes - (s?.done ?? 0) - (s?.run ? 1 : 0)) + (s?.run ? s.k * (1 - s.p) : 0))) / S.passes;
    return (u.n * reachOf(u) * (S.passes - (s?.done ?? 0) - (s?.run ? s.p : 0))) / S.passes;
  }

  /**
   * HAND IT TO THE STAFF: what was fought stays fought, and the rest goes to the rules' own dice (the design director,
   * log b368). The battle ends here and hands back what each group had lost, with each pool's share of the raid's cost
   * still to come from where each side stands (the staff's reckoning now against the same reckoning at the start).
   * The campaign rolls the raid exactly as it does for any raid and books that share of its roll on top. Pressed at
   * once, the share is 1 and nothing is lost yet: it books exactly what the campaign would have rolled.
   */
  private settleNow(): void {
    if (this.over) return;
    const lost = (s: Side, k: 'ftr' | 'bmr'): number => this.units.filter((u) => u.side === s && u.air === k).reduce((t, u) => t + u.n0 - u.n, 0);
    this.before = { att: { ftr: lost('att', 'ftr'), bmr: lost('att', 'bmr') }, def: { ftr: lost('def', 'ftr'), bmr: 0 } };
    this.staff = { ...this.restNow(), chance: this.staffChance(), fired: this.fired };
    this.toStaff = true;
    this.finish('objective');
  }

  /**
   * What the staff would settle from where the battle stands: each pool's share of the raid's cost still to come (the
   * staff's reckoning now against the same reckoning at the start), and the bombers in the air that had turned back
   * without bombing, which do not bomb when the staff settle it.
   */
  restNow(): NonNullable<AirOutcome['staff']> {
    const now = this.expect(), S = this.start;
    // A pool the reckoning never weighed (no escort, no bombers) is left to the dice whole: they give it what they give it.
    const share = (k: 'foe' | 'ftr' | 'bmr'): number => (S[k] > 0 ? Math.min(2, now[k] / S[k]) : 1);
    const turned = this.units.filter((b) => b.air === 'bmr' && b.side === 'att' && b.n > 0 && !b.dropped && (b.jettisoned || away(b)));
    return { rest: { foe: share('foe'), ftr: share('ftr'), bmr: share('bmr') }, away: turned.reduce((t, b) => t + b.n, 0) };
  }

  /** The bombers the staff would expect over the target from here: those that have bombed, and those still on their way less the bombers still to fall. */
  private throughNow(bmrToCome: number): number {
    const bs = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
    const done = bs.reduce((t, b) => t + b.dropped, 0);
    const coming = bs.filter((b) => !off(b) && !b.dropped && !b.jettisoned && !away(b)).reduce((t, b) => t + b.n, 0);
    return done + Math.max(0, coming - bmrToCome);
  }

  /** A raid on troops: the fighters that have strafed, and those still expected to on the passes not yet completed. */
  private strafedExpected(): number {
    let n = this.strafed;
    for (const u of this.units) {
      const ahead = this.passesAhead(u), s = this.strafing.get(u.id);
      n += ahead + (s?.run ? (u.n * reachOf(u) * s.k * s.p) / TROOPS.strafe.passes : 0) * (ahead > 0 ? 1 : 0);
    }
    return n;
  }

  /** The bombers that have dropped on the target so far. */
  droppedNow(): number {
    return this.units.filter((u) => u.side === 'att' && u.air === 'bmr').reduce((t, u) => t + u.dropped, 0);
  }

  /**
   * The bombers that have dropped as their bombs count: by night each group's by the flares it bombed on and how
   * scattered a corkscrew left it (night.ts); by day by the height it bombed from (day.ts; the day's cloud is in the law).
   */
  private hitsNow(): number {
    const from = this.day?.from;
    if (!this.night && !from?.size) return this.droppedNow();
    const aim = (id: number): number => (this.night ? this.night.of(id).aim : DAY.height.aim[from!.get(id) ?? 1]);
    return this.units.filter((u) => u.side === 'att' && u.air === 'bmr').reduce((t, u) => t + u.dropped * (u.dropped > 0 ? aim(u.id) : 1), 0);
  }

  /**
   * How a raid's bombs counted beside the bombers that dropped them (1 the average night, or the usual height by day).
   * Handed to the staff partway, those still on their way count as the staff's own would.
   */
  private bombsAim(): number {
    const bs = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
    const coming = this.staff ? bs.filter((b) => !off(b) && !b.dropped && !b.jettisoned && !away(b)).reduce((t, b) => t + b.n, 0) : 0;
    const n = this.droppedNow() + coming;
    return n > 0 ? (this.hitsNow() + coming) / n : 1;
  }

  /**
   * As each box bombs: whether the bombs dropped so far have cut the railway, or wrecked a factory outright, by the
   * campaign's own law against the field's throws (b397). Told once each, as it happens.
   */
  private bombsFall(): void {
    const L = this.place.bombs;
    if (!L) return;
    const n = this.hitsNow();
    if (!this.railCut && railChanceOf(L, n) > this.rolls.rail) {
      this.railCut = true;
      this.say('air:rail', null, `The railway through ${placeName(this.place.name)} is cut.`, { x: SKY.target.x, y: SKY.target.y });
    }
    if (!this.ruined && ruinChanceOf(L, n) > this.rolls.ruin) {
      this.ruined = true;
      this.say('air:ruin', null, `A factory at ${placeName(this.place.name)} is wrecked outright.`, { x: SKY.target.x, y: SKY.target.y });
    }
  }

  /**
   * The score the stamp will judge, as it stands (the design director, b397; the UI director's aim slip, 20:53Z): the
   * aircraft each side has lost, what the bombs have done on the campaign's scale, the railway and the factory, and
   * the fighters each side still has in the air. 'ratio' is fly()'s own measure on these counts; 1 or more is a win.
   */
  score(): { lost: Record<Side, number>; worth: number; cut: boolean; ruined: boolean; ratio: number; up: Record<Side, number> } {
    const R = this.place.reckon, L = this.place.bombs;
    const lost = (s: Side): number => this.units.filter((u) => u.side === s).reduce((t, u) => t + u.n0 - u.n, 0);
    const dropped = this.droppedNow();
    // (A fight for the sky counts its bombs on the airfields too, as the campaign books them (fly) and as the raid card
    // and staffChance weigh them. It counted nothing, so where bombers flew alone, six such fights in ten, the screen
    // said BEHIND SO FAR to the last second and YOU LOST, and the card then a decisive victory: 92 of 371 raids of the
    // air battle tester, 26 December 2026.)
    const worth = this.sea ? this.sea.value()
      : this.troops ? this.troops.value(dropped, this.strafed)
      : L ? bombWorth(L, this.hitsNow()) + 300 * ((this.railCut ? 1 : 0) + (this.ruined ? 1 : 0))
      : this.through0 > 0 ? R.value * Math.min(1.5, dropped / this.through0) : 0;
    const up = (s: Side): number => this.units.filter((u) => u.side === s && u.air === 'ftr' && flying(u)).reduce((t, u) => t + u.n, 0);
    const l = { att: lost('att'), def: lost('def') };
    return { lost: l, worth, cut: this.railCut, ruined: this.ruined, ratio: (l.def + worth + 10) / (l.att + 10), up: { att: up('att'), def: up('def') } };
  }

  /**
   * The raider's chance of success if the staff settled the rest now (ruling 226, mark 5: HAND IT TO THE STAFF says
   * the staff's chance now), weighed as forecastAir weighs the raid card's: the aircraft each side has lost and is
   * still expected to lose, and what the bombers still getting through should achieve. Before anything has happened
   * it is the raid card's own chance.
   */
  staffChance(): number {
    const P = this.place, R = P.reckon, F = P.forecast, { rest } = this.restNow();
    const lost = (s: Side, k: 'ftr' | 'bmr'): number => this.units.filter((u) => u.side === s && u.air === k).reduce((t, u) => t + u.n0 - u.n, 0);
    const foe = lost('def', 'ftr') + rest.foe * F.foe, ftr = lost('att', 'ftr') + rest.ftr * F.ftr, bmrToCome = rest.bmr * F.bmr;
    const bmr = lost('att', 'bmr') + bmrToCome;
    const L = this.place.bombs;
    let pr: number, pf: number, value: number;
    if (L) {
      // By the campaign's own law (b397): what the bombers still getting through should do, and, for the railway and a
      // factory, what has happened already, or the chance the staff's own throw gives it from all the bombs.
      const t = this.hitsNow(), T = Math.max(t, this.throughNow(bmrToCome) + t - this.droppedNow());
      // A railway already cut stays cut. One that the bombs so far have not cut can only be cut by those still to fall:
      // the throw is the battle's own, handed to the staff or not. (It gave the staff a fresh throw for all the bombs, so
      // over a line that had just been missed for good the screen still promised even chances.)
      const rest = (done: boolean, p: (n: number) => number): number => { const was = p(t); return done ? 1 : was < 1 ? Math.max(0, p(T) - was) / (1 - was) : 0; };
      pr = rest(this.railCut, (n) => railChanceOf(L, n));
      pf = rest(this.ruined, (n) => ruinChanceOf(L, n));
      value = bombWorth(L, T);
    } else {
      const share = this.through0 > 0 ? Math.min(1.5, this.throughNow(bmrToCome) / this.through0) : 1;
      pr = Math.min(1, R.rail * share); pf = Math.min(1, R.ruin * share); value = R.value * share;
      // A raid on troops, by the campaign's own law: the bombers that have dropped and are still expected to, and the
      // fighters that have strafed and are still expected to.
      if (this.troops) value = this.troops.value(Math.max(this.droppedNow(), this.throughNow(bmrToCome)), this.strafedExpected());
    }
    const beats = (worth: number): number => { const x = Math.pow((foe + worth + 10) / (ftr + bmr + 10), R.k); return x / (1 + x); };
    // A strike on ships is weighed over every way the throws can still fall, ship by ship, as the raid card weighs it. (It
    // took what the bombs sink on average for certain: the raid card said 35%, and the battle "almost certain" until the
    // last bomb had missed. 23 of 66 strikes of the air battle tester, 26 December 2026, by more than 10 points.)
    if (this.sea) return this.sea.prospects(this.throughNow(bmrToCome)).reduce((t, [worth, p]) => t + p * beats(worth), 0);
    const all = (1 - pr) * (1 - pf) * beats(value) + pr * (1 - pf) * beats(value + 300) + (1 - pr) * pf * beats(value + 300) + pr * pf * beats(value + 600);
    // (Over a place with nothing but a railway to win, the raid card's own word, campaign/airwar.ts shownChance: no more
    // than the chance that the line is cut or an enemy aircraft shot down. It said 6% and the battle opened at 37%.)
    return L && pf === 0 && R.value <= 1e-9 ? Math.max(0, Math.min(all, pr + (1 - pr) * Math.min(1, foe))) : all;
  }

  outcome(): AirOutcome {
    const groups = new Map<number, AirOutcome['groups'][number]>();
    for (const u of this.units) {
      const row = groups.get(u.corps) ?? { id: u.corps, side: u.side, lostFtr: 0, lostBmr: 0, back: 0, flewFtr: 0, flewBmr: 0 };
      if (u.air === 'ftr') { row.lostFtr += u.n0 - u.n; row.flewFtr += u.n0; } else { row.lostBmr += u.n0 - u.n; row.flewBmr += u.n0; }
      row.back += u.back;
      // The bombers known by name: the rows of those that fell, and what each one's gunners shot down.
      // A bomber group's gunners' kills: every fighter whose loss was booked to it (ruling 227), named or not.
      if (this.gunKills.get(u.id)) row.guns = (row.guns ?? 0) + this.gunKills.get(u.id)!;
      const B = this.seated.get(u.id);
      if (B) {
        row.fell = [...(row.fell ?? []), ...B.fell.map((k) => B.all[k].row)];
        row.shot = [...(row.shot ?? []), ...[...B.shot].map(([k, by]) => ({ row: B.all[k].row, by: { ...by } }))];
      }
      groups.set(u.corps, row);
    }
    const att = this.units.filter((u) => u.side === 'att' && u.air === 'bmr');
    // A box that bombed lost u.n0 - u.dropped on the way in and u.dropped - u.n after; one that never bombed lost all its losses on the way.
    const after = att.reduce((s, u) => s + (u.dropped ? u.dropped - u.n : 0), 0);
    return {
      groups: [...groups.values()], chance: this.place.chance, ...(this.place.told !== undefined ? { told: this.place.told } : {}),
      dropped: att.reduce((s, u) => s + u.dropped, 0), jettisoned: att.reduce((s, u) => s + (u.jettisoned ? u.n : 0), 0),
      lostBefore: att.reduce((s, u) => s + u.n0 - u.n, 0) - after, lostAfter: after,
      ...(this.quitter() ? { gaveUp: this.quitter()! } : {}),
      ...(this.staff ? { staff: this.staff } : {}),
      // Fought to the end, the field's throws decide the railway and the factory in the campaign too. Handed to the staff,
      // what the bombs had done stands (a throw of 0 cuts it) and the staff's own dice decide the rest (b368).
      // Fought to the end, the ships the field sank are the ones the campaign books; handed over, they stay sunk (ships.ts).
      ...(this.sea ? { sunk: this.sea.sunk() } : {}),
      // (The battleships and carriers he knew by name: the campaign's card marks the ones he saw go down.)
      ...(this.sea?.hulls() ? { hulls: this.sea.hulls()! } : {}),
      ...(this.sea ? { struck: this.sea.struck() } : {}),
      // Ruling 240: with damage control in play, the ships it kept afloat on the same throws (ships.ts kept()).
      ...(this.sea && this.staff && this.droppedNow() > 0 ? { throws: this.sea.thrown() } : {}),
      ...(this.sea?.kept() ? { kept: this.sea.kept()! } : {}),
      // A raid on troops: the fighters that strafed, and the organisation cut the field earned by the campaign's own law
      // from them and the bombers that dropped. Fought to the end, the campaign books the cut from these same counts.
      ...(this.troops ? { strafed: this.strafed, troops: { cut: troopCutOf(this.troops.law, att.reduce((s, u) => s + u.dropped, 0), this.strafed) } } : {}),
      ...(this.troops?.law.reach ? { strafers: [...this.firedOn].sort((x, y) => x - y), strafeFire: this.fireOwed, strafedBy: Object.fromEntries([...this.booked].sort((x, y) => x[0] - y[0])), ...(this.ended.size ? { strafeEnd: Object.fromEntries([...this.ended].sort((x, y) => x[0] - y[0])) } : {}) } : {}),
      ...(this.place.bombs ? { rolls: !this.staff ? { ...this.rolls } : this.hitsNow() > 0 ? { rail: this.railCut ? 0 : this.rolls.rail, ruin: this.ruined ? 0 : this.rolls.ruin } : {}, railCut: this.railCut, ruined: this.ruined } : {}),
      // (Switch 'day') The day's aim for the campaign's bombs (a raid on a province), and its account for the after card.
      ...(this.day ? { day: { aim: this.place.bombs ? (this.day.cloud?.aim ?? 1) * (this.night ? 1 : this.bombsAim()) : this.sea ? this.day.cloud?.aim ?? 1 : 1, told: this.dayTold() } } : {}),
      // (A night raid) How its bombs counted, and the after card's line on the flares they fell on.
      ...(this.night ? { night: { aim: this.bombsAim(), told: this.nightTold() } } : {}),
      ...(this.aceRng && (this.aces.size || this.vets.size) ? { aces: this.acesBack() } : {}),
    };
  }

  /**
   * The field's verdict by the campaign's own measure (fly(): the aircraft the defender lost, and what the bombs were
   * worth, against the aircraft the raider lost, each with 10 added), on the score the field shows (score()): the
   * bombs weighed by the campaign's law, the railway and the factory as the field's throws decided them (b397). fly()
   * judges it again on the same counts, and the after card says that (b384(a); ruling 226 mark 6). A side that broke
   * off everything lost; where its losses say otherwise, it is a close defeat. As the raider reads it.
   */
  private judge(): { won: boolean; level: VictoryLevel; ratio: number } {
    const { ratio, lost, worth } = this.score();
    // A side that gave up lost. A tie with nothing lost on either side and nothing hit is not a win (the break-off test),
    // but for a sky the raider's fighters have swept (sweptSky).
    const quit = this.quitter(), sent = (s: Side): number => this.units.filter((u) => u.side === s && u.air === 'ftr').reduce((t, u) => t + u.n, 0);
    const won = quit ? quit === 'def' : ratio >= 1 && (lost.att + lost.def + worth > 0 || (this.place.mission === 'superiority' && sweptSky(sent('att'), sent('def'))));
    const level: VictoryLevel = won ? (ratio >= 2 ? 'Decisive victory' : 'Close victory') : ratio < 0.5 ? 'Decisive defeat' : 'Close defeat';
    return { won, level, ratio };
  }

  private finish(how: FieldResult['how']): void {
    if (this.over) return;
    const out = this.outcome();
    const p0 = (s: Side): number => this.units.filter((u) => u.side === s).reduce((t, u) => t + u.n0 * u.q, 0) || 1;
    const pl = (s: Side): number => this.units.filter((u) => u.side === s).reduce((t, u) => t + (u.n0 - u.n) * u.q, 0);
    const lost = { att: pl('att') / p0('att'), def: pl('def') / p0('def') };
    const bombers0 = this.units.filter((u) => u.side === 'att' && u.air === 'bmr').reduce((s, u) => s + u.n0, 0);
    // The verdict by the campaign's own measure. Handed to the staff, the field has none of its own: the staff's dice
    // settle it, and the after card says what they made of it.
    const v = this.judge();
    const winner: Side = v.won ? 'att' : 'def';
    const R = fieldRatio(winner, lost);
    const count = (s: Side, k: 'ftr' | 'bmr'): number => this.units.filter((u) => u.side === s && u.air === k).reduce((t, u) => t + u.n0 - u.n, 0);
    // The after card in the UI director's words (airfought.ts afterWords). Handed to the staff, the battle does not
    // know the bill (the campaign's dice settle the rest), so its own card leaves the bill and the bombers line out;
    // the campaign's raid order writes the whole card from what it books (airpages.ts airAct).
    const me: Side = this.ticket.def.human && !this.ticket.att.human ? 'def' : 'att';
    const bill = (s: Side) => ({ ftr: count(s, 'ftr'), bmr: count(s, 'bmr') });
    const quarry = this.quarry();
    const lines = afterWords({
      place: this.place.name, ...(quarry ? { target: quarry } : {}), sky: this.place.mission === 'superiority' && this.place.fields !== 'alone', me, adj: { att: this.ticket.att.adj, def: this.ticket.def.adj },
      bombers: this.toStaff ? 0 : bombers0, dropped: out.dropped, jettisoned: Math.max(0, bombers0 - out.dropped - out.lostBefore), lostBefore: out.lostBefore, staff: this.toStaff,
      bill: this.toStaff ? null : { att: bill('att'), def: bill('def') }, before: this.before,
      ...(this.staff ? { how: staffHow(me, this.staff, this.place.chance) } : {}),
    });
    this.over = {
      winner, how, seconds: this.t, lost,
      men: { att: count('att', 'ftr') + count('att', 'bmr'), def: count('def', 'ftr') },
      R, level: v.level, lines,
      forces: out.groups.map((gr) => {
        const us = this.units.filter((u) => u.corps === gr.id);
        const n0 = us.reduce((s, u) => s + u.n0, 0) || 1;
        return { corps: gr.id, side: gr.side, lost: us.reduce((s, u) => s + u.n0 - u.n, 0) / n0 };
      }),
      extra: { air: out },
    };
    // Stragglers still out when it ends are on their way home.
    for (const u of this.units) for (const st of u.strag.splice(0)) this.limped(u, st);
    // The end is told without the bill: the campaign books it (the after card, airfought.ts), and a dispatch with the
    // battle's own count beside the card's would read as a second bill (the design director, 18:39Z).
    this.say('end', null, `${this.ticket.title} is over.`);
  }
}

/** A battle from a ticket. */
export const airBattle = (t: FieldTicket<AirPlace>, opts?: { show?: boolean; look?: number }): AirSim => new AirSim(t, opts);

/**
 * The lane a raid's fighters strafe down (a raid on troops): through the middle of the pieces on the ground, along the
 * column's road where it marches, otherwise along the way the pieces lie longest (a camp's spread, a line of works).
 * Laid from the pieces alone: no throw.
 */
function laneOf(pieces: { x: number; y: number }[], road: [number, number][] | null): { x: number; y: number; dx: number; dy: number } {
  const T = SKY.target;
  const n = pieces.length;
  const x = n ? pieces.reduce((s, p) => s + p.x, 0) / n : T.x, y = n ? pieces.reduce((s, p) => s + p.y, 0) / n : T.y;
  let dx = 0, dy = 1;
  if (road && road.length > 1) { dx = road[road.length - 1][0] - road[0][0]; dy = road[road.length - 1][1] - road[0][1]; }
  else if (n > 1) {
    // The long axis of the pieces' spread.
    let sxx = 0, syy = 0, sxy = 0;
    for (const p of pieces) { sxx += (p.x - x) ** 2; syy += (p.y - y) ** 2; sxy += (p.x - x) * (p.y - y); }
    const th = 0.5 * Math.atan2(2 * sxy, sxx - syy);
    if (sxx + syy > 0) { dx = Math.cos(th); dy = Math.sin(th); }
  }
  const d = Math.hypot(dx, dy) || 1;
  return { x, y, dx: dx / d, dy: dy / d };
}

/** What each kind of piece is called in a dispatch. */
const MARK_WORDS: Record<string, string> = {
  men: 'infantry', wagon: 'horse-drawn wagons', lorry: 'trucks', halftrack: 'half-tracks', car: 'staff cars', gun: 'field guns', aa: 'anti-aircraft guns', tank: 'tanks',
};

/**
 * The line for the biggest hit of a bomb pattern or a strafing pass, in plain words ("Bombs burst among the trucks:
 * several are burning."); 'your' where the troops are the player's own.
 */
function markWords(x: MarkNews, what: MarkWhat, own: boolean): string {
  const them = `${own ? 'your' : 'the'} ${MARK_WORDS[what] ?? 'troops'}`;
  const first = x.strike === 'strafe' ? `Fighters rake ${them} with gunfire` : `Bombs burst among ${them}`;
  const how = what === 'men'
    ? (x.how === 'blast' ? 'many are hit' : 'the men scatter for cover')
    : `${Math.round(x.men / (TROOPS.worth[what] ?? 1)) <= 1 ? 'one is' : 'several are'} ${x.how === 'burn' ? 'burning' : x.how === 'blast' ? 'thrown over' : 'knocked out'}`;
  return `${first}: ${how}.`;
}
