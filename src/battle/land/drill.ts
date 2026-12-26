// The men inside each block: the squad brain (Brian, 20 November 2026, 20:43Z: "lets make this super realistic and
// meaningful and everyone has high AI iq"). A block is a division or a regiment, and the rules fight it as one; this
// file says what each of its men, tanks and guns is doing, second by second, so the 3D game can draw soldiers who
// fight as soldiers (the art director, 17 November 17:56Z: "no tray ... the men move, kneel and take cover as men").
//
// Looks only (ruling 217: the card decides, the field acts it out). Nothing in the fight reads anything here, and it
// draws nothing from the battle's own dice: every choice is a hash of the battle's seed, the block, the man and the
// moment, so a battle replays man for man, and a battle fought with the drill on ends exactly as one with it off
// (tests/battle-land-drill.test.ts). It is made only when something asks for it (LandBattle.drillOn: the 3D bridge,
// the browser page); the fits and the campaign's own runs never pay for it.
//
// Every pose is a true tell of the numbers: men go to ground when their block is losing men fast or is shelled, they
// work forward onto a block whose nerve is going, they run when it routs. What the player sees is what the rules hold.
//
// The principles (the same for every army; a style and experience only change the numbers, data/battle/drill.json):
// - Fire and movement: one team keeps the enemy's head down while the other rushes from cover to cover; the machine
//   guns are the base of fire and never rush with the assault.
// - Cover: every man looks round his place in the line for the best shelter within reach of it: fieldworks and
//   bunkers, the edge of a wood or of the houses facing the enemy, a fold of ground, a burnt-out tank, a shell hole.
// - Suppression: a block under heavy fire goes to ground; men caught in the open crawl to cover.
// - The assault: riflemen work forward onto the nearer flank of the block they are fighting and throw grenades from
//   close range; when it wavers they close on it.
// - Tanks: pairs leapfrog, one halting to cover the other; they fight from hull-down behind a crest where the ground
//   has one, back off to cover after firing from the open, and in woods and streets stay behind their infantry.
// - Anti-tank ambush: a holding block's anti-tank team waits hidden on the flank the enemy tanks come at, and fires
//   only when they are close.
// - Guns: a battery stands behind a crest or a wood's edge, fires by its style, and sends a spotter forward to the
//   friendly foot nearest its target, on the highest ground or the tallest house there.
// - Breaking: routing men run for their own edge; men falling back in order go by bounds, a rearguard covering them.
// - Lorries and horses: lorried foot ride in their lorries until their block slows near the enemy, then jump down;
//   cavalry ride up and get off to fight, a man in four leading the horses back. When their block goes on faster
//   than men on foot can follow, they mount again: the lorries drive up for them, the holders bring the horses.
// And they move as bodies do (the 3D pre-check, 20 November 22:35Z): no man is thrown, no one turns about in a tick, a
// tank pivots before she drives and backs into a place behind her, and a man left outside his block when it turns runs
// back to it on his own feet.

import data from '../../../data/battle/drill.json';
import { DT as TICK, type Side, type Zone } from '../core/types';
import { GROUNDS, type Ground, type LandField } from './field';
import { Digs, type Digger } from './digs';
import { Trunks, type Going } from './trunks';
import { LAND, MOTION, bearerShare, killedShare, type Kind, type Team } from './rules';
import type { LandBattle, Screen } from './sim';
import type { LandUnit } from './units';
import { fateOf } from './armour';
import { BOOK, Suppression, boundOf, missionStep, schoolNums, turnOf, turns, type Bound, type Mission } from './tactics';
import { REACH } from './shells';
import { Ford, type Deck, type FordNums, type Leg } from './ford';
import { BridgeLine, type Block, type Waiting } from './line';
import { BOX_CELL, Houses, boxKey, type Box, type Girth, type Turn } from './round';
import { farther, nearer } from './nearer';
import { turnToDate } from '../../core/ticket';
import type { Calibre } from '../core/types';

/**
 * The battle seconds the drill's step now running covers, and how many of the rules' steps that is: one, a tenth of a
 * second, unless it runs at a wide stride (Drill.wide). Set as a step begins and put back as it ends (Drill.step), so what
 * the rules ask between two steps, and any other battle's drill, always find the plain step here.
 */
let STEPS = 1, DT = TICK;

/**
 * What a man, tank, gun or lorry is in his block. 'hmg' and 'mortar' (release 2: a support team's, Drill.teams) are a
 * crew-served weapon each, drawn as the weapon with its crew of three: a machine gun on its tripod, a mortar's tube on
 * its baseplate. Struck, they are men (a round at one lands near; only the rules take one).
 *
 * With the men drawn as sections (release 2, Drill sections; the 3D ground battle scene for Brian, 21 November 18:29Z:
 * "the ground battle needs a lot more soldiers in it"), each model is the key man of a section, the rest of it standing
 * round him: 'leader' a rifle section's leader (its key man; his weapon the 3D game's by nation), 'loader' an automatic
 * weapon's number two or an ammunition bearer (an anti-tank launcher's, a support team's), 'crew' a field gun's crew.
 */
export type Role = 'officer' | 'rifle' | 'mg' | 'at' | 'sapper' | 'holder' | 'tank' | 'gun' | 'lorry' | 'fo' | 'hmg' | 'mortar' | 'leader' | 'loader' | 'crew' | 'sniper' | 'spotter';
/**
 * What he is doing, as the 3D game plays it. The men's are the soldier's own clips (battle-models/land/soldier/README.md)
 * and four held poses: 'wait' (kneeling, rifle up, watching: fire_kneel's aim held without a shot), 'hide' (lying
 * still in cover: fire_prone's aim held, no shot), 'observe' (a spotter lying with his glasses on the target),
 * 'mounted' and 'ride' (in a lorry, on a horse), 'horses' (a horse holder), and 'down' (fallen). The vehicles' and
 * guns': 'drive', 'halt', 'fire', 'reverse', 'towed', 'deployed', 'parked'. A support team's weapon and crew: 'walk',
 * 'run' or 'flee' carried by hand, 'wait' set down on the march, 'deployed' set up, 'fire' firing, 'down' (fallen).
 */
export type Pose =
  | 'idle' | 'walk' | 'run' | 'advance' | 'creep' | 'crawl' | 'flee' | 'fire_stand' | 'fire_kneel' | 'fire_prone' | 'lmg_burst'
  | 'throw_grenade' | 'cower' | 'wait' | 'hide' | 'observe' | 'mounted' | 'ride' | 'horses' | 'down'
  | 'drive' | 'halt' | 'fire' | 'reverse' | 'towed' | 'deployed' | 'parked'
  // Field telephone lines (release 2): a lineman walking his wire out with the cable reel, and kneeling at the cut, splicing.
  | 'reel' | 'splice'
  // Stretcher bearers (release 2; LandBattle.bearers): a wounded man lying for the bearers (or for his dressing), the man
  // on the stretcher (head first, his head toward the front bearer), and the stretcher's front and rear bearers.
  | 'wounded' | 'carried' | 'stretcher_front' | 'stretcher_rear';
/** What the block as a whole is doing, as its men see it. */
export type Phase = 'column' | 'deploy' | 'bound' | 'startline' | 'fight' | 'hold' | 'rest' | 'pinned' | 'fallback' | 'flee' | 'rally' | 'gone' | 'battery' | 'limbered';
/** What shelters a man where he stands. */
export type CoverKind = 'none' | 'works' | 'building' | 'woods' | 'rock' | 'rough' | 'field' | 'wreck' | 'crater' | 'crest';
/** As the 3D game is sent it: a man at his place in a trench of the 3D field's (Drill.trenchesOn) stands in 'trench'. */
export type SeenCover = CoverKind | 'trench';

/** One man, tank, gun or lorry. */
export interface Man {
  /** Tanks with minds of their own (Drill.tankmind): her own mind, and the way she points her hull while she stands. */
  tm?: TankMind;
  hull?: number;
  /** His place on his block's tray (model k; the rules lift model k off when the block falls to k models). Lorries 100+. */
  k: number;
  /**
   * In a section (Drill sections), his place in model k's section from 1; the key man (the model the rules lift) has
   * none. The 3D game tells a man by k and j together.
   */
  j?: number;
  /** His own number, for the drill's dice: k for a key man, a lorry, a spotter; above 1000 for the rest of a section. */
  n: number;
  /** The section he is with now (its key man's k): his own, till its key man falls and he joins another. */
  sec?: number;
  /** He keeps by his section's weapon or officer (a loader, a gun's crew, the officer's runners): Drill.pairs places him. */
  pr?: true;
  /** One of a section's scouts, out ahead of it on the move. */
  scout?: true;
  /**
   * Drawn as platoons (Drill platoons): which of the platoon's groups he is in. None (0) for the key man's own squad;
   * then its other squads from 1, and last its headquarters.
   */
  sub?: number;
  /** A squad's leader or the platoon's (drawn as a leader): his group forms on him. */
  lead?: true;
  /**
   * A key man drawn with men of his section (hasSec: he shows as its leader where he is a rifleman) and of his platoon
   * (plat: its squads take their turns by squad). Under the battle's scale (GR3) a block's keys may differ.
   */
  hasSec?: true;
  plat?: true;
  /** Lorried foot drawn as platoons: his lorry (one to each squad and to the headquarters) and his place on its benches. */
  lor?: number;
  seat?: number;
  /**
   * The model the 3D game draws her with where it is not her block's (release 2, looks only): a carrier of armoured
   * infantry (LandBattle.mech; absent: the lorry), a battery's self-propelled gun (LandBattle.spg: no crew, no tractor),
   * an armoured block's tank destroyer (LandBattle.td), a block's armoured car, AA vehicle, jeep or motorcycle.
   */
  ml?: string;
  /** Her model's swaps as the drill picks them, where not the model's own choice (a motorcycle's sidecar, a staff jeep's gun). */
  sw?: Record<string, string>;
  /** A jeep's or motorcycle's work (LandBattle.light): riding out ahead with the screen, parked behind, or despatch. */
  duty?: 'ahead' | 'behind' | 'despatch';
  /** A tank's firing post (0 her own place, then one side and the other), the shots she has fired from it, and where she is
   * in her move to the next: backing out of sight, crossing behind the line, coming up to it. */
  post?: number;
  shots?: number;
  cyc?: 'back' | 'over' | 'up';
  role: Role;
  /** 0 the block's headquarters, 1 and 2 its two teams. */
  team: 0 | 1 | 2;
  x: number;
  y: number;
  /** Radians, 0 north, clockwise (as a block's face). */
  face: number;
  pose: Pose;
  /** Metres a battle second he is moving now. */
  v: number;
  /** Where he is going, or the place he holds. */
  spot: [number, number];
  /**
   * On a field with hedges (the Normandy bocage), his way through the first gate on his way to his spot: a stride short
   * of the gap and a stride through it, then on (Drill.via); the spot and the place he stood when it was found. None
   * where his way meets no hedge, or no gate serves it.
   */
  via?: [number, number][];
  viaFor?: [number, number];
  viaAt?: [number, number];
  /** A vehicle's way round the river by the rules' cells (Drill.dryWay): her place's cell, hers when found, the cells. */
  wayDry?: { g: number; s: number; cells: number[] | undefined };
  /** The way round the 3D field's houses he has taken (Houses.next). */
  turn?: Turn;
  /** A vehicle's way round the big trees (Drill.wind): its next points, the place it was found for, and the trunks there is no way round. */
  wind?: { pts: [number, number][]; to: [number, number]; thru: ReadonlySet<number> };
  /** Seconds she has driven at a big tree and got nowhere (Drill.offTrunks): after DR.trunks.jam she goes through it. */
  jam?: number;
  /** Where the 3D game's bridges are known (Drill.decksOn): the deck a vehicle is going over, which way and in which lane; and the next
   * points of her way round the river (Ford.way), and her place and where she stood when a gap in a hedge was found. */
  deck?: [number, 1 | -1, number];
  legs?: Leg[];
  /** She stands in line for a deck, or drives to her place in it (she backs into no place there). */
  lined?: boolean;
  /** The way the road runs where she stands in line for a bridge (inLine): her hull keeps to it. */
  road1?: number;
  /** Her block went on over the river while she waited: she drives after it at her best pace till she is with it again,
   * and is never put by it (ring). */
  late?: boolean;
  /** Left behind by his block, well outside the ring round it (walk): he comes after it whatever way round there is. */
  astray?: boolean;
  /** Where she stands for a place of hers that lies in the river or on a bridge (offFord). */
  shore?: [number, number];
  gapFor?: [number, number];
  gapAt?: [number, number];
  /** The last point of her way she came by (via, gapVia): one who has been at a gap's mouth goes on through it (gateFor). */
  mouth?: [number, number];
  /** Leaving the field: the place on its edge she makes for, where the river lies on her way. */
  lvTo?: [number, number];
  /** What shelters him at his spot. */
  cover: CoverKind;
  /** His place in the 3D field's trenches (Drill.digIn; which of Digs.slots), while his block holds its line there. */
  dig?: number;
  /** Where he fires, while he fires. */
  aim?: [number, number];
  /** Battle time his last shot (a tank's or a gun's round, a grenade, an anti-tank round): the 3D plays one per stamp. */
  shot?: number;
  /** Battle time he fell, and how. */
  fell?: number;
  /** An anti-tank team lying hidden, a tank closed up (fighting alone among enemy foot). */
  hidden?: boolean;
  buttoned?: boolean;
  /** Battle time his current bit (a rush, a halt, a burst) ends. */
  until: number;
  /** Where his slot in the line was when he chose his spot: he keeps the spot until his slot moves away from it. */
  slotAt: [number, number];
  /** His own fixed lean in the line, metres across and along, so no two blocks stand alike. */
  jx: number;
  jy: number;
  /** A tank's way on (m a battle second): what she went, falling off at TANK_SHED when she checks. */
  way?: number;
  /** Who he is helping (a fallen comrade's k), while he is. */
  aid?: number;
  /** The fire-and-movement cycle of his last rush: one rush a cycle, however early he gets there. */
  rushed?: number;
  /** Metres a battle second he went over the ground in the last step (what the 3D game is sent as his speed). */
  went?: number;
  /** A trooper's horse holder (the holder's k), while he mounts again (Drill.board). */
  bus?: number;
  /** Men in lorries (hopOut): the battle time his turn comes to get down over his lorry's tailboard, and whether he is. */
  out?: number;
  off?: true;
  /**
   * Men who leave the field (Drill.exits): the battle time he began to leave with his block (lv); the time he gets up and
   * goes, his own moment (lvGo); his own pace (lvV), his way (lvDir: +1 for the field's far edge, past its h, -1 for its
   * near one, below 0), his own drift off it (lvA, radians) and the gait he goes in (lvP); and whether he is out of the
   * list, past his edge or at the cap (lvOut). A towed gun: hitched to her tractor (lvHk), once it has come for her.
   */
  lv?: number;
  lvGo?: number;
  lvV?: number;
  lvDir?: 1 | -1;
  lvA?: number;
  lvP?: Pose;
  lvOut?: true;
  lvHk?: true;
  /** Men in lorries: a lorry's way over her last metre of road (roadF), from where it was last taken (road). */
  road?: [number, number];
  roadF?: number;
  /** The shot stamp a round was last made for (Drill.fire), and when a rifleman's next shot (a machine gun's burst) goes. */
  fired?: number;
  burst?: number;
  /** When a gun's crew last pushed her clear of a house in her line of fire (Drill.openLane). */
  shoved?: number;
  /** Since when he has held his fire for a friend, or a house, in his line (barred). */
  bar?: number;
  /** A vehicle's scars, from the rounds that struck it (they stay to the end of the battle). */
  marks?: Mark[];
  /**
   * The drill book (tactics.ts): his element in fire and movement while his block bounds or fights, 1 the base of fire
   * (down and firing, covering) and 2 the men moving (rushing, the assault); none otherwise. Firing rapidly to cover his
   * mates until this battle time. A spotter's signaller: the battle time he last began a call on his handset.
   */
  el?: 1 | 2;
  rapid?: number;
  call?: number;
  /** Support teams at work: a team's machine gun short of ammunition (DR.teamwork.supply.low), its sparse bursts, until this battle time. */
  short?: number;
  /** A spotter's signaller: where his last call brought the fire, the middle of the block it was called on as he began it. */
  callAt?: [number, number];
  /** A gun's or a mortar's round of the salvo called: the battle time it fires (every gun within a second or two). */
  due?: number;
  /** A tank's machine guns on the enemy's foot (the drill book: against infantry mostly machine guns). */
  coax?: true;
  /** A tank's commander struck up in his hatch (BOOK.tankMg): the battle time; she fights buttoned up from then. */
  cmdDown?: number;
  /** Hatches (Drill.hatches): the battle time her commander drops inside (his own moment after what alarmed him), and the time he comes up again if nothing more does. */
  shutAt?: number;
  shutTo?: number;
  /**
   * Stretcher bearers (release 2; LandBattle.bearers): the battle time he fell wounded, not killed (wd), lying for the
   * bearers or, a light case (light), for his dressing; the time a light case is back in the line (back); the carry that
   * took him to his block's aid post (cy: [from, to, by1, by2], by1 the front bearer, each bearer as k x 1000 + j) and
   * the time he reached it (gone). A bearer (br), and the carry he is on now (job): off his block's drill while on it. Up
   * again with his block gone on (behind): he runs back to it, the ring round it not taking him till he is inside (ring).
   */
  wd?: number;
  light?: true;
  back?: number;
  cy?: [number, number, number, number][];
  gone?: number;
  br?: true;
  job?: Carry;
  behind?: true;
  /**
   * Infantry with tanks (release 2, LandBattle.escort): the friendly tank he advances behind (her block's id x 1000 + her
   * k), and the battle time he last stepped out of a vehicle's way (Drill.clearOfVehicles).
   */
  esc?: number;
  /** The battle time since when a man of her own side on foot stands in her way (Drill.steer), and the last he did. */
  manned?: number;
  mannedTo?: number;
  /** Out of a vehicle's way he stopped (Drill.clearOfVehicles): where he goes, and the battle time he keeps there to. */
  aside?: [number, number, number];
  dodged?: number;
  /**
   * Squad life (release 2, Drill.life): the battle time he takes up his block's new phase (till then he goes on with what
   * he was at: no squad changes what it does in one moment).
   */
  lagTo?: number;
  /** Each man his own pace (Drill.ownpace): he has let himself fall back his own few metres and is making them up. */
  closing?: boolean;
  /** Squad life: battle time at which a man lying or kneeling who must get up and go gets up, his own moment (Drill.rises). */
  riseAt?: number;
  /** Squad life: one of his squad's sentries now (he kneels watching, and looks the widest way about him). */
  sentry?: true;
  /**
   * Support teams at work (release 2, Drill.teamwork): the facing he keeps while still (a team's gunner, his gun set up:
   * the middle of his share of the target, the tripod planted while the gun's fire sweeps it; a bearer on the watch, his
   * flank), else none; his job in his weapon's crew ('two' its number two, 'nco' the man with the glasses, 'ammo' a
   * bearer); the battle times he is down from and till under a burst near his team, and the burst he went down for.
   * A number two still at his gun: his place by it in the frame of the gun's mount (across, along), which he keeps as
   * the gun traverses (walk). A bearer handing ammunition up at the gun (he may kneel close by its crew: clear).
   */
  lay?: number;
  cj?: 'two' | 'nco' | 'ammo';
  feed?: [number, number];
  hand?: true;
  dn?: [number, number];
  dk?: number;
  /**
   * The battle time the round that killed him lands (HITS-5): the rules took his model when it was fired, and he stays
   * on his feet, doing as he was, till it reaches him (a mortar bomb's or a far gun's flight); then he falls. Never a
   * vehicle's (her wreck is the rules'). Nothing else is fired at him, nor does he fire a killing round, meanwhile.
   */
  doom?: number;
  /** Where that round lands (HITS-5): he is there as it reaches him (doomTo, dooms). */
  doomAt?: [number, number];
  /**
   * Veterans hear it coming (Drill.shellwise): the battle times a far gun's shell has hold of him from, sends him down
   * at, and lets him up again at; and what his body does under it now, his place in the drill kept for him: rooted where
   * he stands, or flat on the ground.
   */
  hug?: [number, number, number];
  hp?: 'rooted' | 'flat';
  /** On foot: the point he goes for on his way round (a gate, a house's corner), while his spot lies beyond it. */
  bend?: [number, number];
  /** Whether he goes along beside a hedge (byHedge). */
  beside?: boolean;
  /** Mounting again: at his lorry's tail or in her, on his way in (toTail). */
  climbs?: boolean;
  /** One others keep by (pairs, keptBy): the way they stand by him, which side of him their places lie, and his own facing at their last look. */
  kept?: [number, 1 | -1, number];
  /** One of a fight's base of fire: how far from his place in the line he went to ground (metres east and north; stayOf). */
  stay?: [number, number];
  /** An anti-tank man out on his ambush: till when it has him (his line gives him no place then), and which end of the line he works at. */
  hunt?: [number, number];
  /** Squad life: bent low under the enemy's rifles in the open (AI-15, Drill.lowNow), and since when it has wanted to change. */
  low?: boolean;
  lowAt?: number;
  /** How high he is drawn (TALL), since when, and whether he went down or got up to it (Drill.keepsTo). */
  tall?: number;
  tallAt?: number;
  sank?: boolean;
  rose?: boolean;
}

/** Every field of T that may be left out, there and undefined. A field missing from such a list doesn't compile. */
type Blank<T> = Record<{ [K in keyof T]-?: object extends Pick<T, K> ? K : never }[keyof T], undefined>;
/**
 * What a man has none of as he is made. Every man is made with all his fields, in one order: the script engine then
 * keeps one layout for them all, where men given their fields one by one as things befall them each end up with a layout
 * of their own, and every look at a man (thousands a step) has to find its way about him. A quarter of the drill's time.
 */
const NO_MAN_YET: Blank<Man> = {
  dig: undefined, tm: undefined, hull: undefined, j: undefined, sec: undefined, pr: undefined, scout: undefined, sub: undefined, lead: undefined, hasSec: undefined,
  plat: undefined, lor: undefined, seat: undefined, ml: undefined, sw: undefined, duty: undefined, post: undefined, shots: undefined, cyc: undefined,
  via: undefined, turn: undefined, wind: undefined, jam: undefined, viaFor: undefined, viaAt: undefined, wayDry: undefined, deck: undefined, legs: undefined, lined: undefined, road1: undefined, late: undefined, shore: undefined, gapFor: undefined, gapAt: undefined, mouth: undefined, lvTo: undefined, aim: undefined, shot: undefined, fell: undefined, hidden: undefined,
  buttoned: undefined, way: undefined, aid: undefined, rushed: undefined, went: undefined, bus: undefined, out: undefined, off: undefined,
  lv: undefined, lvGo: undefined, lvV: undefined, lvDir: undefined, lvA: undefined, lvP: undefined, lvOut: undefined, lvHk: undefined,
  road: undefined, roadF: undefined, fired: undefined, burst: undefined, bar: undefined, shoved: undefined, marks: undefined, el: undefined, rapid: undefined, call: undefined,
  short: undefined, callAt: undefined, due: undefined, coax: undefined, cmdDown: undefined, shutAt: undefined, shutTo: undefined, wd: undefined,
  light: undefined, back: undefined, cy: undefined, gone: undefined, br: undefined, job: undefined, behind: undefined, esc: undefined, dodged: undefined, manned: undefined, mannedTo: undefined, aside: undefined,
  lagTo: undefined, riseAt: undefined, sentry: undefined, lay: undefined, cj: undefined, feed: undefined, hand: undefined, dn: undefined,
  dk: undefined, doom: undefined, doomAt: undefined, hug: undefined, hp: undefined, kept: undefined, stay: undefined, hunt: undefined, low: undefined, lowAt: undefined, tall: undefined, tallAt: undefined, sank: undefined, rose: undefined, closing: undefined,
  astray: undefined, bend: undefined, beside: undefined, climbs: undefined,
};

/**
 * A stretcher's carry (stretcher bearers, release 2): the man carried, his front and rear bearers; fetching him (the
 * bearers walking to him), lifting (at his side, turning to the way), carrying him to the aid post, or walking home; where
 * he was lifted, the aid post and the way between; the battle times the carry began and reaches the aid post.
 */
interface Carry {
  man: Man; front: Man; rear: Man; stage: 'fetch' | 'lift' | 'carry' | 'home'; from: [number, number]; to: [number, number]; way: number; t0: number; t1: number;
  /** The corners on the way (round the 3D field's houses, over a river by a deck), each passed in turn, the aid post last (litterWay). */
  by: [number, number][];
  /** The same for its front and its rear bearer on their way to him and home, where a river or a house lies on it. */
  on: [[number, number][], [number, number][]];
}

/**
 * What fired a round: a tank's gun, an anti-tank launcher or rifle, a field gun, a machine gun (a rifle section's or a
 * support team's on its tripod), a rifle, a grenade, a support team's mortar (release 2).
 */
/** What fired a round. 'smoke' (the drill book, while book.smoke.on): a smoke round, no harm, landing as a mortar's. */
export type Weapon = 'tank' | 'gun' | 'at' | 'mg' | 'rifle' | 'grenade' | 'mortar' | 'smoke' | 'track';
/**
 * What a round did: missed (landed near what it was fired at), glanced (struck armour or a gun's shield and bounced),
 * wore (went in and did harm short of a kill: a tank's armour holed, a lorry shot through) or killed (the rules took
 * that model: a man falls, a tank is knocked out).
 */
export type Struck = 'miss' | 'glance' | 'worn' | 'kill';
/** The face of a vehicle a round struck, as its crew would say it: its front, its left or right side, its rear, its top. */
export type Face = 'front' | 'left' | 'right' | 'rear' | 'top';
/**
 * A scar a round left on a vehicle: [face, across (-1 its left edge of that face to 1 its right), height (0 the ground
 * to 1 the top; over 0.65 the turret on a tank), kind (gouge: a bounce's bright scrape; hole: a round that went in;
 * scorch: a shell's blast on armour; pocks: bullet holes), the battle time it shows].
 */
export type Mark = [Face, number, number, 'gouge' | 'hole' | 'scorch' | 'pocks', number];
/**
 * One round (Drill.rounds): fired at battle time t by model k of block by, a weapon w, at block on (model ok where it
 * struck one), landing at x, y at battle time l; r what it did; on a vehicle, the face fc it struck and where on it
 * (u across, h height, as a Mark). A miss lands near what it was fired at.
 */
export interface Round {
  t: number; l: number; by?: number; k?: number; j?: number; w: Weapon; on: number; ok?: number; oj?: number; x: number; y: number; r: Struck;
  fc?: Face; u?: number; h?: number;
  /** A tank's machine-gun round: which gun fired it, the coaxial beside the main gun, the hull gunner's, or the commander's on the roof (BOOK.tankMg). */
  g?: 'coax' | 'hull' | 'roof';
  /** A sniper's aimed round (sniper teams, release 2): one sharp crack, a small flash from his cover. */
  sn?: 1;
  /**
   * Its shooter's team hidden from the other side as it fired (a sniper team not yet found, release 2): the crack only,
   * no flash and no tracer where he lies; nothing places him (the design director's sniper ruling Q7, guard 3; b464(2)).
   */
  hd?: 1;
  /** It struck the tank's commander, up in his hatch: he drops inside, and she fights buttoned up from then. */
  cm?: 1;
  /**
   * Shell blasts (release 2, LandBattle.blast): a man struck by the burst of the round before it (the same t, x and y),
   * or of the 'shell' event that burst there. No shot and no burst of its own: the 3D game draws the one burst once.
   */
  m?: 1;
  /** A tank knocked out ('kill'): how she ends, out of the fight, burning, or blown up (armour.ts fateOf: by her model and the face struck). */
  fate?: 'out' | 'burn' | 'blow';
  /**
   * Smoke on call (release 2, ruling 242 S6): a round of a screen the rules laid (LandBattle.screens), battle seconds its
   * smoke hangs once it lands (the screen's until less l); such a round is fired at no block (on -1). Absent on every
   * other round, the drill book's own smoke among them.
   */
  hang?: number;
  /**
   * Fired by nobody seen (no k), at a vehicle, out of a house: where from, metres, and how high over its ground (clearline,
   * Drill.lair). The 3D game draws the launcher's flash and its shot from there, and hears it there.
   */
  hid?: [number, number, number];
}

/**
 * A house's or a stone wall's box as the 3D field laid it (LiveBattle.solids; land fix 15 Dec, GROUND-5 and GROUND-13):
 * its middle, its turn (radians from east), its length along that and its depth across it, metres from the field's
 * south-west corner; wall: one run of a stone wall's line. For the drawn men only: they stand and walk clear of them
 * (Drill.clearOf). The fight never reads them.
 */
export interface Solid { x: number; y: number; yaw: number; long: number; deep: number; wall?: boolean }

/** A block's men as the 3D game reads them (LandBattle.menView). Numbers rounded; absent fields are off. */
export interface MenBlock {
  id: number;
  ph: Phase;
  men: MenOut[];
  /** The battery's spotter and his signaller, out from the first time its guns fire far to the end (an 'art' block only: a battery or a mortar team). */
  fo?: MenOut[];
  /** The foot block the spotter is with, and the block his guns fire on (absent while they are quiet). */
  foWith?: number;
  foOn?: number;
  /**
   * Field telephone lines (release 2; LandBattle.phones): the linemen out on this block's wire, each with ln: 1 (absent
   * where none is out, and while the switch is off).
   */
  ln?: MenOut[];
}
export interface MenOut {
  k: number; j?: number; r: Role; x: number; y: number; f: number; p: Pose; v: number; c: SeenCover;
  a?: [number, number]; s?: number; d?: number; h?: 1; b?: 1; mk?: Mark[];
  /** The drill book (tactics.ts): his element (1 the base of fire, 2 moving), and a signaller's call stamp (the radio
   * man's call_support clip plays once from it), with cs the spot that call brings the fire on (the middle of the block
   * called on as he began it: the ranging rounds fall about half its depth beyond, then short, then the salvos on it). */
  e?: 1 | 2; cl?: number; cs?: [number, number];
  /**
   * Sniper teams (release 2): 1 a sniper (his scoped rifle; his single rounds are Round.sn), 2 his spotter with his
   * glasses. Both read 'rifle' in r, so a 3D game that has no sniper yet draws a rifleman.
   */
  sn?: 1 | 2;
  /** Platoon cam (release 2): one of the squad leading his side's assault (Drill.leads). The camera's button drops onto these men. */
  ld?: 1;
  /** Field telephone lines (release 2): a lineman, outside the block's squads (MenBlock.ln). */
  ln?: 1;
  /**
   * Stretcher bearers (release 2; LandBattle.bearers): wd, the battle time he fell wounded (p wounded while he lies); cy,
   * the carry that took him to the aid post, [from, to, by1, by2] (p carried from 'from', his bearers by1 at the front and
   * by2 at the rear, each named as k x 1000 + j); gone, the time he reached the aid post; back, the time a light case got
   * up again; br, one of the block's stretcher bearers.
   */
  wd?: number; cy?: [number, number, number, number][]; gone?: number; back?: number; br?: 1;
  /**
   * The model the 3D game draws her with where it is not her block's (Man.ml): a carrier's (absent: the lorry), a
   * self-propelled gun's (drawn as a tank: r 'tank', her poses a tank's), a tank destroyer's, an escort's.
   */
  ml?: string;
  /** Her model's swaps the drill picks (Man.sw): {swap: choice}. */
  sw?: Record<string, string>;
  /**
   * Men in lorries (release 1.5, LandBattle.trucks): aboard (p 'mounted'), his lorry's or carrier's number in the block
   * (her k) and his seat in her bed (seatNo: two abreast, the odd ones on her right, front to back), and once the block is
   * told to get down a third, the battle time his own turn comes (alight: hopOut has him on the ground behind her
   * HOP.takes after it; the 3D game plays him up off his bench, along her floor and down off the back meanwhile, timed
   * from it, as the drill's think comes only every half second; his next change sets him on the ground behind her).
   */
  sv?: number[];
  /**
   * Men who leave the field (release 2, Drill.exits): a man of a block that has left the fight (fled off the field, or
   * withdrawn at its out line), still drawn as he runs, rides or drives for his own edge, and taken off the list once he
   * is past it (or DR.exits.cap battle seconds after his block left). He fires at nothing, nothing is fired at him, and
   * he is no longer one of his block's men: anything that counts a block's men from this list leaves him out. Absent
   * while the switch is off.
   */
  lv?: 1;
}

interface Nums { rush: number; halt: number; wave: boolean; assault: number; spacing: number; tankRush: number; tankHalt: number; scoot: number; salvo: 'battery' | 'rapid' | 'ripple'; gunEvery: number }
const DR = data as unknown as {
  ownpace: {
    gap: [number, number]; back: number; file: [number, number]; key: [number, number];
    pace: [number, number]; spell: [number, number]; every: [number, number]; lag: [number, number]; close: [number, number]; ahead: [number, number];
  };
  exits: { past: number; cap: number; rise: number; pace: [number, number]; down: [number, number]; lag: number; carry: [number, number] };
  style: Record<'plain' | 'bold' | 'methodical' | 'mass', Nums>;
  xp: { raw: number; veteran: number; bunch: number; spread: number; seek: [number, number, number]; pinned: [number, number, number] };
  cover: { ground: Record<Ground, number>; edge: number; crest: number; wreck: number; crater: number };
  ranges: { column: number; bound: number; debus: number; fo: number; ambush: number; grenade: number; hullDown: [number, number] };
  pin: { harm: number; shelled: number };
  rounds: {
    odds: Record<Weapon, [number, number]>; shooterMoving: number; targetMoving: number; cover: Record<CoverKind, number>;
    xp: [number, number]; glance: Record<Face, number>; turret: number; spread: Record<Weapon, [number, number, number, number]>;
    indirect: { sigma: [number, number]; mortar: [number, number]; onVehicle: number }; speed: Record<Weapon, number>;
    smallArms: { rifle: [number, number]; mg: [number, number] }; keep: number; marks: number; through: number; wornLive: number; grenadeKill: number; lateHits: number;
  };
  teams: { hmg: { burst: [number, number] }; mortar: { every: number }; atg: { every: number; back: number; wreck: number }; file: number; pace: number; sep: number };
  teamwork: {
    seat: { mg: [number, number]; mortar: [number, number]; right: string[]; near: number; slide: number };
    nco: { mg: [number, number]; mortar: [number, number] }; ammo: { mg: [number, number, number]; mortar: [number, number, number] };
    setup: { mg: [number, number]; mortar: [number, number] }; open: [number, number]; pack: [number, number]; cover: [number, number];
    lag: number; pick: [number, number]; flee: number; resite: number;
    spell: { on: [number, number]; off: [number, number]; rapidOn: [number, number]; rapidOff: [number, number]; lowOn: [number, number]; lowOff: [number, number]; finalOn: [number, number]; finalOff: [number, number] };
    burst: { slow: [number, number]; rapid: [number, number]; low: [number, number] }; switch: [number, number];
    barrel: { quick: string[]; water: string[]; change: [number, number, number, number]; cool: [number, number, number, number] };
    sweep: { share: number; over: number; every: [number, number]; arc: number; laid: number; turn: number };
    lift: { rapid: number; shift: number; lift: number; beyond: number; mortar: number; deep: number };
    drop: number; duck: { lag: number; for: [number, number]; raw: number; vet: number; gunner: [number, number, number] };
    move: { after: [number, number]; most: [number, number]; shelled: number; far: [number, number]; setup: number };
    site: { reach: number; apart: number; shift: number; hop: number; height: number; blind: number; crest: number; open: number; trees: number; near: number };
    run: { at: [number, number] };
    watch: { keep: [number, number]; arc: [number, number] }; glasses: { every: [number, number]; for: [number, number] };
    posts: { every: [number, number]; for: [number, number] };
    supply: { mg: { start: [number, number]; call: number; low: number; bring: [number, number]; rapid: number }; mortar: { start: [number, number]; call: number; low: number; bring: [number, number] }; dump: [number, number]; lane: number; load: [number, number] };
    jam: { every: [number, number]; for: [number, number] }; misfire: { p: number; wait: [number, number]; clear: [number, number] };
    fpl: { within: number; closing: number; every: number; hold: number; short: number; fpf: [number, number]; bombs: [number, number]; reach: number; clear: number };
  };
  sections: {
    rifle: Record<string, { men: number; loaders: number; scouts: number }>;
    officer: number; mg: number; at: number; sapper: number; holder: number; gun: number; hmg: number; mortar: number;
    space: number; rows: number; files: number; ahead: number;
    platoon: Record<string, { squads: number; hq: number }> & { step: number; rows: number };
  };
  tanks: { post: number; back: number; shots: [number, number]; apart: number };
  tankmind: {
    think: [number, number]; take: [[number, number], [number, number]]; gap: [number, number]; jit: number; settle: [number, number];
    every: [number, number]; onMove: number; hull: number; fast: { cycle: [number, number]; halt: [number, number] };
    bound: { rush: [number, number]; rest: [number, number]; cover: [number, number] };
    duel: { first: number; after: number; range: [number, number][] };
  };
  ways: { ringRiver: number; deck: FordNums; lead: number; reach: [number, number]; leash: number };
  hulls: { pad: number; look: number; clear: number; leaves: number; steer: number; most: number; men: { ahead: number; half: number; short: number; wait: number; round: number[]; patience: number; aside: number }; tank: [number, number]; lorry: [number, number]; gun: [number, number]; models: Record<string, [number, number]> };
  trunks: { tracks: number; size: number; least: number; most: number; wheels: number; soft: string[]; look: number; side: number; slow: number; again: number; off: number; stand: number; jam: number; ease: number; nose: number; going: Going & { lane: number } };
  life: {
    rush: { spread: number; wave: number; len: [number, number]; roll: number; knee: number; sprint: number; upright: number };
    drift: { across: number; along: number; every: [number, number] };
    rout: [number, number];
    react: { rise: number; leash: number; calm: number; ground: [number, number]; raw: number; up: [number, number]; settle: [number, number]; back: [number, number]; break: [number, number]; rally: [number, number] };
    watch: { open: number; cover: number; works: number; keep: [number, number]; sentries: number; turn: [number, number]; far: number; easy: number; glasses: number };
    /** Of the men on field works with no trench before them, the share who shoot from the knee; the rest lie down to it. */
    bare: number;
    scan: { own: number; every: [number, number]; arc: number; rest: number; lying: number; rate: number; back: number };
    pause: { every: [number, number]; for: [number, number]; gun: [number, number]; gunFor: [number, number] };
    ready: [number, number];
    crouch: { range: number; lag: number; pace: number; upright: number };
  };
  hatch: { near: [number, number, number]; own: [number, number]; drop: [number, number]; quick: [number, number, number]; quiet: [number, number, number]; burst: number; mates: [number, number, number] };
  shellwise: { near: number; full: number; moment: [number, number]; own: number; warn: number; for: [number, number]; raw: number; vet: number; most: number; again: number };
  blast: { hold: number; anchor: number; most: Record<Calibre, number>; lying: number; kneeling: number };
  escort: {
    near: number; men: number; reach: number; gap: number; file: number; side: number; moving: number; pace: [number, number];
    clear: { ahead: number; behind: number; half: number; out: number; enemyAhead: number; crush: number; crushHalf: number; dodge: number; deck: number; within: number };
  };
  mech: {
    rows: Record<string, [number, number, string[]][]>; commonwealth: string[]; armoured: string[]; share: number; back: number; base: number;
    kit: { per: number; models: Record<string, string>; axis: string[]; axisStand: string; stand: string };
  };
  spg: { rows: Record<string, [number, number, string[], number, Kind[]][]>; kit: { models: Record<string, string>; axisStand: string; stand: string } };
  td: { rows: Record<string, [number, number, string[], number][]>; kit: { models: Record<string, string>; axisStand: string; stand: string } };
  cars: { rows: Record<string, [number, number, string, Record<string, number>][]>; kit: { models: Record<string, string>; axisStand: string; stand: string }; ahead: number; side: number; back: number; contact: number };
  aa: { rows: Record<string, [number, number, string, Record<string, number>][]>; kit: { models: Record<string, string>; axisStand: string; stand: string }; back: number; battery: number };
  light: {
    cars: Record<string, [number, number, string[], Record<string, number>, Record<string, 'ahead'>][]>;
    bikes: Record<string, [number, number, string[], Record<string, number>, Record<string, 'ahead'>][]>;
    kit: Record<'cars' | 'bikes', { models: Record<string, string>; axisStand: string; stand: string }>;
    sw: Record<string, Record<string, Record<string, string>>>;
    most: number; ahead: number; side: number; back: number; run: number; every: number;
  };
};
export const DRILL = DR;

/** A fixed hash to [0, 1): the drill's own dice, never the battle's. */
const mix = (n: number): number => { let h = n >>> 0; h ^= h >>> 16; h = Math.imul(h, 0x85ebca6b); h ^= h >>> 13; h = Math.imul(h, 0xc2b2ae35); h ^= h >>> 16; return (h >>> 0) / 4294967296; };
const roll = (...ns: number[]): number => { let h = 0x9e3779b9; for (let i = 0; i < ns.length; i++) h = Math.imul(h ^ (Math.floor(ns[i]) >>> 0), 0x01000193) + 0x7f4a7c15; return mix(h); };
const clamp = (v: number, a: number, b: number): number => (v < a ? a : v > b ? b : v);
/** A share r (0 to 1) of the way from lo to hi. */
const lerpIn = ([lo, hi]: readonly [number, number], r: number): number => lo + (hi - lo) * r;
const live = (u: LandUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn';
const fighting = (u: LandUnit): boolean => live(u) && u.state !== 'routing';
const FOOT_KINDS: Kind[] = ['inf', 'mtn', 'eng', 'fort', 'cav'];
/** A vehicle's look as the header names it for the 3D game to read ahead (Drill.modelsFor): her model, and the swaps the rules pick for her ("Jeep|mg=off"). */
export const lookOf = (ml: string, sw?: Record<string, string>): string => ml + Object.keys(sw ?? {}).sort().map((k) => `|${k}=${sw![k]}`).join('');
const isFoot = (u: LandUnit): boolean => MOTION[u.kind] === 'foot' || u.kind === 'mot';
const CLOSE: Ground[] = ['woods', 'buildings', 'industry', 'suburb'];
const BUILT: Ground[] = ['buildings', 'industry', 'suburb'];
/** Poses that carry a man over the ground: the 3D plays them only while he moves (walk: one he reaches his place in ends). */
const MOVING: ReadonlySet<Pose> = new Set<Pose>(['walk', 'run', 'advance', 'creep', 'crawl', 'flee', 'drive', 'reverse', 'towed', 'stretcher_front', 'stretcher_rear']);
/**
 * Within a metre of his place in a fight, on his feet and still on his way: he goes that metre too, and halts as he gets
 * there (arrive). Told to stand there and then, he went on in the pose of his walk, on one spot, till his time was up.
 */
const lastStep = (m: Man, t: number): boolean => m.v > 0 && t < m.until && MOVING.has(m.pose) && m.pose !== 'creep' && m.pose !== 'crawl';
/** Poses that go with whatever carries him (a horse, a lorry, the horses he leads): they move at any speed. */
const CARRIED: ReadonlySet<Pose> = new Set<Pose>(['ride', 'mounted', 'horses']);
/** A man lying down (shell blasts find less of him; an enemy tank's crew may not see him in her path). */
const LYING: ReadonlySet<Pose> = new Set<Pose>(['fire_prone', 'hide', 'crawl', 'observe', 'cower', 'lmg_burst']);
/** Squad life: the poses a man watches in (he looks round his own arc: Drill.scan). */
const WATCHING: ReadonlySet<Pose> = new Set<Pose>(['wait', 'hide', 'idle', 'observe']);
/** Poses a rifleman or a machine gun fires from (each shot a round: Drill.fire). */
const SMALL_ARMS: ReadonlySet<Pose> = new Set<Pose>(['fire_stand', 'fire_kneel', 'fire_prone', 'lmg_burst']);
/** What a round can strike and scar (a man struck is a man the rules take). */
const VEHICLE: ReadonlySet<Role> = new Set<Role>(['tank', 'gun', 'lorry']);
/** The blocks whose men go on foot (a lorried one's once they are down from their lorries): Drill.shellwise. */
const AFOOT: ReadonlySet<Kind> = new Set<Kind>(['inf', 'mtn', 'eng', 'cav', 'mot']);
/** A support team's weapons, each with its crew (release 2): carried by hand, set up in a line, fired from the rear. */
const CREWED: ReadonlySet<Role> = new Set<Role>(['hmg', 'mortar']);
/**
 * A sniper's drill (sniper teams, release 2; Drill.snipers): seconds to his first round (up to 'first', his own), between
 * his rounds [least, most] (each his own), on his sights after a round ('hold'), and metres he picks a man within ('range').
 */
const SNIPER_DRILL = { first: 15, every: [20, 45] as [number, number], hold: 1.5, range: 800 };
/** A normal draw from two of the drill's dice (Box and Muller). */
const gauss = (a: number, b: number): number => Math.sqrt(-2 * Math.log(Math.max(1e-9, a))) * Math.cos(2 * Math.PI * b);
/**
 * The fastest a man goes on foot, closing up on his block: a hard run. The blocks themselves march at up to 6 m a battle
 * second (the battle runs faster than life), so a man must outpace that to catch up; the 3D game caps its run clip's rate.
 */
const CATCH_UP = 7.5;
/** The phases of a block on the move (phaseOf). */
const ON_THE_MOVE = new Set<Phase | undefined>(['column', 'deploy', 'bound', 'limbered']);
/** One who keeps by another on the move (pairs, escort): seconds on his place lies ahead of the other, the least share of his pace he falls back at, and seconds more his spot runs on. */
const STEP = { ahead: 0.75, least: 0.7, on: 0.6 };
/**
 * Men throw themselves down as a round bursts near them (Drill.flinch; battle seconds, one of them two of life). reach:
 * how far off, metres, by what burst; far: the share that goes down at the reach's edge (everyone within half of it);
 * moment: how long after the burst a man goes down; stay: how long he lies there, the longest close by; raw, vet: times
 * that for green men and veterans; most: the longest under burst after burst; again: how long after getting up nothing
 * sends him down. trench: for one in a trench, times moment and stay, and his own 'again'.
 */
const FLINCH: { reach: Partial<Record<Round['w'], number>>; far: number; moment: [number, number]; stay: [number, number]; raw: number; vet: number; most: number; again: number; trench: [number, number, number] } = {
  reach: { grenade: 9, mortar: 22, tank: 16, at: 10, gun: 30 }, far: 0.35, moment: [0.12, 0.6], stay: [1.2, 3.2], raw: 1.3, vet: 0.75, most: 7, again: 4, trench: [0.6, 0.45, 1.5],
};

/** How high a man holds himself in a pose: 0 lying, 1 on a knee or bent low, 2 (any other) on his feet. */
const TALL: ReadonlyMap<Pose, number> = new Map<Pose, number>([['crawl', 0], ['hide', 0], ['fire_prone', 0], ['lmg_burst', 0], ['observe', 0], ['creep', 1], ['wait', 1], ['fire_kneel', 1], ['cower', 1]]);
const tallOf = (p: Pose): number => TALL.get(p) ?? 2;
/** What a man is at, to put him back to (Drill.lags, Drill.keepsTo). */
const whatHeIsAt = (m: Man): Partial<Man> => ({ pose: m.pose, v: m.v, spot: m.spot, cover: m.cover, aim: m.aim, until: m.until, slotAt: m.slotAt, el: m.el, rapid: m.rapid, hidden: m.hidden, rushed: m.rushed, shot: m.shot, sentry: m.sentry });
/**
 * A man's body takes its time (Drill.keepsTo, go): who has gone to ground is not told to get up again within 'down'
 * seconds of it, nor one just up to go down within 'up', unless his block comes under fire; who is lying goes up to
 * 'crawl' metres on his belly, at 'pace' (not up, a stride and down again); and a rush, however short, takes 'rush' seconds.
 */
const BODY = { down: 1.2, up: 0.9, crawl: 3.5, pace: 1.4, rush: 1.2 };
/**
 * No man fires a rifle or a machine gun into the back of a friend, a tank or lorry of his own, or a house (Drill.barred): he
 * looks 'long' metres along his line, and holds his burst while one as tall as he, or taller, is within 'man' metres of
 * it, or while he is turned more than 'off' radians from it; he looks again after 'again' seconds. One held up for 'wait'
 * seconds by somebody who keeps still steps across to the nearest clear line, one of 'by' metres to his left or right.
 */
const LANE = { long: 15, man: 0.35, off: 0.7, again: 0.3, wait: 1.2, by: [0.9, 1.4, 2, 2.8] };
/** Who fires for a block that does not see whom it strikes (Drill.standIn), metres: a gun's reach, a launcher's, and a rifleman's with one; how many are looked along; battle seconds he stays on his knee. Where there is nobody: the houses a man hidden in one could strike her from (Drill.lair), metres from her at least and at most and best, how far off the way to the block that struck her (radians), the enemy kept clear of, how many are looked from, and the window's height, on the ground floor and upstairs. */
const STAND_IN = { gun: 1500, tube: 250, man: 130, tries: 60, kneel: 1.5, lair: { near: 8, far: 160, best: 40, off: 2.6, clear: 6, tries: 60, up: [1.4, 4.2] as [number, number] }, hands: new Set<Role>(['rifle', 'leader', 'sapper']) };

/**
 * A man's, a tank's or a gun's own line (Drill.clearline): whether the ground, a house or a closed hedge stands between him and
 * what he fires at. A house within 'own' metres of either end is his own, or his enemy's, and no matter; a line 'roof'
 * metres over the ground by a house goes over it. An answer is kept till either end has moved 'keep' metres. Who cannot
 * see his man looks for another: his section's last find first, then the enemy's nearest key men and 'mates' of their
 * sections, then 'others' more blocks; the section looks afresh every 'again' seconds. With nobody to see, 'blind' of
 * them keep up fire at what hides the enemy, where that is 'far' metres off at least, for 'spell' seconds each, and the
 * rest hold theirs. A tank with nobody to see for 'shift' seconds moves to a place with an open line, 'aside' metres to
 * either hand and 'on' metres nearer the enemy.
 */
const OWN_LINE = { own: 1.5, roof: 5, keep: 2.5, foot: 1.5, tank: 2.2, gun: 1.2, mates: 3, others: 2, again: 1.5, blind: 0.5, far: 25, spell: 8, shift: 4, aside: [8, 16, 26, 36], on: [0, 12, 24], apart: 14, reload: 5, hide: { back: [10, 18, 28], round: [0, 0.5, -0.5, 1, -1], wait: [2, 6] as [number, number] }, next: { aside: [18, 28, 40], on: [4, -6, 12] }, used: 13, open: { more: 3, stir: 0.45, by: [7, 13] as [number, number] } };
/**
 * The infantry's own mortars (Drill.ownmortars): the share of the throws, one for each man or handful a block loses to
 * another's foot, that go to a salvo and not to bullets (those struck too near for mortars keep to bullets, so 28 to 43 of
 * 100 men fall to it in battles of foot); how near its own block they are not fired (metres, front to front); how long its men are gathered (seconds); how
 * many men the dice look at for the place, and how far from the man it falls (metres, least and most); the misses of the
 * salvo (least, most), how far from the first bomb (metres) and how long before or after it (seconds).
 */
const OWN_MORTARS = { share: 0.55, near: 40, hold: 12, look: 8, off: [1.2, 3.2], strays: [1, 2], round: [13, 34], apart: [-1.2, 2.4] } as const;
/** How far outside his block's box a man may be (Drill.leash), metres; one in flight, further. */
const RING = 45;
/**
 * The front of a line on foot (Drill.fronts): metres a second its outer men have in hand to swing it, on the move and
 * halted, and how far off the enemy's way (radians) it may face with him in sight.
 */
const LINE_FRONT = { pace: 2.5, halted: 8, side: 0.5 };
/**
 * Battle seconds a light case up again is passed over for the next to fall while another man can be (thinBy): he gets up
 * where the last round found him, the man nearest the enemy, and would be shot down again as he rose, every time.
 */
const UP_AGAIN = 20;
/** The rules' killed share of the fallen (LAND.bearers.killed) at its mean over the table: one rate for every army (Drill.fallen). */
const KILLED_MEAN = ((): number => { const v = Object.values(LAND.bearers.killed); return v.reduce((a, x) => a + x, 0) / Math.max(1, v.length); })();
/** The planes' key among a block's strikers this step (Drill.hitNow): no block on the field. */
const AIR = -1;
/**
 * The fastest a tank goes, closing up on her block (m a battle second): the rules' armour goes at 10 across open ground
 * (LAND.speed, the battle faster than life, as the men's 6), and a tank catches up no faster than a fifth more. A
 * Sherman's top speed on a road was about 11 m a second (the 3D ground battle scene, 21 November 20:35Z). Where the
 * rules drive her block faster (13 on a road), she keeps its pace, no more. Lorries and towed guns keep 16.
 */
const TANK_TOP = 12;
/** The furthest anyone is drawn to go in a second, by any cause (walk): a vehicle, a rider, a man on foot running his hardest. */
const TOP = { wheels: 16.9, ride: 15, foot: 9 };
const topOf = (m: Man): number => (m.role === 'tank' || m.role === 'lorry' || m.role === 'gun' ? Math.max(TOP.wheels, m.v) : m.pose === 'ride' || m.pose === 'horses' || m.pose === 'mounted' ? TOP.ride : TOP.foot);
/**
 * How fast a tank gathers way (m a battle second, each battle second): from a halt to her block's 10 in about 3 s. The
 * battle runs about twice as fast as life (the men's 6 and the tanks' 10 m a second are a run and a road's top speed), so
 * played at half the battle's clock she goes 5 m a second across a field, backs at 2 and gathers 0.75 m a second each
 * second (the 3D ground battle scene, 21 November 23:58Z, from the summer of 1944).
 */
const TANK_GAIN = 3;
/** How fast a tank's way falls off when she checks (m a battle second, each battle second): a step's pause loses little. */
const TANK_SHED = 6;
/** A tank's top speed now: TANK_TOP, or her block's pace where the rules drive it faster (as they drive it, not as it is jostled). */
const tankTop = (sq: { speed: number; u: LandUnit }): number => Math.max(TANK_TOP, Math.min(sq.speed, sq.u.speed ?? 0));
/**
 * Lorried foot and cavalry get down once their block has gone slower than 4.5 m a battle second for a second (near the
 * enemy). Once down, a short dash of their block's (most last under six seconds) they follow on foot, running hard; but
 * when it goes on faster than 5.5 for six seconds, a move no man on foot can keep up with (the rules drive it at lorry
 * or horse pace), they mount again; and if it slows below 4.5 for three seconds while they mount, they get down where
 * they are. They run to their seat in their lorry (up once there: no leap aboard), or to their horse beside its holder
 * (up within a stride of it), the lorry halted (the horse held still) and their block still going. Fast and slow are the ground the block makes over
 * the last `span` seconds (a block the rules jostle back and forth in a fight makes none, however far its box moves);
 * slow is also a block standing. Lorried men under way take longer to be sure ('held' seconds): a jam on the road is over
 * sooner than they are down over the tailboards. Down, and their block 'gone' metres past them, they mount again after
 * 'goneAfter' seconds. While a lorry with men aboard is more than 'off' metres behind the block's ring they ride up to it
 * first (slowed), 'await' seconds at most.
 */
const MOUNT = { off: 40, await: 30, held: 4, gone: 60, goneAfter: 2, down: 4.5, downAfter: 1, up: 5.5, upAfter: 6, stayAfter: 3, climb: 0.05, saddle: 1, span: 3 };
/**
 * How freely a block gets on (Drill.gait), by the share of the ground it treads that it makes: 0.85 of it and more on a
 * clear march ('clear'), less where the blocks about it jostle it. It is held up where it treads at least 'pace' (m/s) and
 * makes less than 'on' of it for 'after' seconds (one that turns about makes none for a second and a half), and off again
 * at 'off'. One that goes one way for all of 'sure' seconds is on a clear march again (Drill.setOff).
 */
const JAM = { pace: 0.4, on: 0.5, off: 0.75, after: 1.7, clear: 0.85, sure: 0.5 };
/**
 * Men in lorries (LandBattle.trucks; hopOut): a man's turn to get down comes every `hop` battle seconds in each lorry, the
 * back of her bed first (`same` after one from his own bench); he takes `takes` getting up, along her floor and down off the back (the 3D game's bench_rise,
 * a walk and out_tail, some 5.6 s of life at the battle's usual two times life); `most` seconds after the block began,
 * all left aboard get down at once. He lands `tail` behind her middle, `abreast` to his own bench's side of it (the two
 * benches take turns, so two men coming down one after the other are never on one spot), and runs clear of her; she
 * stands `clear` seconds more after the last, and on till none of her block's men is on foot within `room` metres of her,
 * `wait` seconds at most. A lorried man's ring (ring) is `ring` wider, as his lorry stands meanwhile.
 */
const HOP = { hop: 0.65, same: 1.05, takes: 2.8, most: 15, tail: 4.1, abreast: 0.35, clear: 2.5, ring: 100, room: 7, wait: 12 };
/** Round his lorry to her tail (Drill.toTail): within 'by' metres of her he goes 'out' metres off her side, to 'past' metres behind her. */
const TAIL_WAY = { by: 0.9, out: 0.6, past: 0.6 };
/**
 * A gun stands where her shells clear the houses in front of her (Drill.openLane): she looks 'long' metres out toward the
 * enemy and 'fan' radians to either side of that, at the places near her own up to 'by' metres to her left and right and
 * 'on' metres on or back, and keeps 'apart' metres from the next gun. With a house in front of her as her target changes,
 * her crew push her to such a place, no oftener than every 'again' seconds. A battery that wheels to a new target swings
 * its trails round and keeps its places till it is turned 'wheel' radians from the front it was set up to, or stands
 * 'moved' metres off.
 */
const GUN_LANE = { long: 90, fan: 0.14, by: 24, on: [0, 8, -8, 16], step: 4, apart: 12, again: 30, wheel: 1.05, moved: 12 };
/**
 * What goes with a block (its armoured infantry, its cars and its AA) trails it as a cart trails a horse, and does not
 * swing about it like a broom each time the rules wheel it to its march in a second or two (Drill.trail). Where the block
 * stands turned more than 'off' radians from them for 'wait' seconds they go round behind it, at 'pace' metres a second.
 */
const TRAIL = { off: 0.3, wait: 3, pace: 6, near: 0.03 };
/** How many metres behind her block's line a lorry parks at least, this side of a hedge with no gate for her (thisSide). */
const PARK = 40;
/**
 * A man on foot who goes along a hedge keeps 'off' metres out from its middle (its bank slows him within
 * LAND.crossing.climb.reach), coming out to there by at most 'most' of his pace. One whose way cuts it more squarely than
 * 'across' (the sine of the angle; the second for one already along it) climbs over it; his 'last' metres he goes straight,
 * and so he does where two hedges meet at more of a corner than 'bend' (its cosine).
 */
const HEDGE_WALK = { off: 2.2, most: 0.7, across: [0.4, 0.65], last: 3, bend: 0.85 };
/** Men of a block with lorries or horses may be this much further out than foot before the ring carries them (ring). */
const RIDERS_RING = 120;
const COVER_OF: Partial<Record<Ground, CoverKind>> = { works: 'works', bunker: 'works', buildings: 'building', industry: 'building', suburb: 'building', woods: 'woods', rock: 'rock', rough: 'rough', field: 'field' };

/** The block's own frame: forward along its face, across to its right. */
const fwd = (f: number): [number, number] => [Math.sin(f), Math.cos(f)];
const right = (f: number): [number, number] => [Math.cos(f), -Math.sin(f)];
const toWorld = (u: { x: number; y: number }, f: number, a: number, l: number): [number, number] => {
  const [fx, fy] = fwd(f), [rx, ry] = right(f);
  return [u.x + a * rx + l * fx, u.y + a * ry + l * fy];
};
const bearing = (x0: number, y0: number, x1: number, y1: number): number => Math.atan2(x1 - x0, y1 - y0);
/** How far a block's box reaches from its middle along the unit direction (ux, uy) (where a ray that way leaves it). */
const reachOf = (u: { face: number; w: number; d: number }, ux: number, uy: number): number => {
  const [fx, fy] = fwd(u.face), [rx, ry] = right(u.face), c = Math.abs(ux * fx + uy * fy), s = Math.abs(ux * rx + uy * ry);
  return Math.min(c > 1e-6 ? u.d / 2 / c : Infinity, s > 1e-6 ? u.w / 2 / s : Infinity);
};
/** How far a block's box spreads from its middle across the unit direction (px, py) (its half-width seen that way). */
const spanOf = (u: { face: number; w: number; d: number }, px: number, py: number): number => {
  const [fx, fy] = fwd(u.face), [rx, ry] = right(u.face);
  return Math.abs(px * fx + py * fy) * u.d / 2 + Math.abs(px * rx + py * ry) * u.w / 2;
};
/** Whether (x, y) lies within a block's box, or within m metres of it. */
/** The point of a block's box nearest (x, y) (itself where it lies within). */
const nearIn = (u: { x: number; y: number; face: number; w: number; d: number }, x: number, y: number): [number, number] => {
  const dx = x - u.x, dy = y - u.y, [fx, fy] = fwd(u.face), [rx, ry] = right(u.face);
  const a = clamp(dx * rx + dy * ry, -u.w / 2, u.w / 2), l = clamp(dx * fx + dy * fy, -u.d / 2, u.d / 2);
  return [u.x + rx * a + fx * l, u.y + ry * a + fy * l];
};
const inBox = (u: { x: number; y: number; face: number; w: number; d: number }, x: number, y: number, m: number): boolean => {
  const dx = x - u.x, dy = y - u.y, [fx, fy] = fwd(u.face), [rx, ry] = right(u.face);
  return Math.abs(dx * rx + dy * ry) <= u.w / 2 + m && Math.abs(dx * fx + dy * fy) <= u.d / 2 + m;
};
/** An angle brought into (-pi, pi]. */
const wrap = (a: number): number => { const r = (a + Math.PI) % (2 * Math.PI); return (r <= 0 ? r + 2 * Math.PI : r) - Math.PI; };
/** A facing turned toward the one wanted by at most 'max' radians, the short way round. */
const turnTo = (f: number, want: number, max: number): number => { const d = wrap(want - f); return wrap(Math.abs(d) <= max ? want : f + Math.sign(d) * max); };
/**
 * How fast each turns about, radians a battle second: a man on his feet (half a second for an about-turn), a horse, a
 * tank on her tracks (four seconds), a lorry or a gun on its wheels. No one turns about in a tick.
 */
const TURN = { foot: 8, ride: 4, tank: 0.8, wheels: 1.5 };

/** Ground with nothing on it to hide a man on the move (Drill.lowNow). */
const OPEN_GROUND: ReadonlySet<Ground> = new Set<Ground>(['open', 'field', 'road', 'park', 'blown']);
/** A man whose killing round lands is put on its landing point if his block's drill took him no further off it (metres, HITS-5). */
const DOOM_SNAP = 3;
/** How far a man, a lorry, a gun, a tank keeps off a house's or a wall's face (about half his breadth: Drill.clearOf), and how he goes round it (Houses.next). */
const CLEAR: Record<'man' | 'lorry' | 'gun' | 'tank' | 'gone' | 'by' | 'goneBy', Girth> = {
  man: { r: 0.45, gap: 0.25, look: 6, reach: 0.5, far: 40 },
  lorry: { r: 1.6, gap: 0.8, look: 16, reach: 2.5, far: Infinity, hulks: true },
  gun: { r: 1.3, gap: 0.8, look: 12, reach: 2.5, far: Infinity, hulks: true },
  tank: { r: 1.9, gap: 0.8, look: 16, reach: 2.5, far: Infinity, hulks: true },
  // (one who runs for his life, leaves the field or comes after his block: whatever the way round)
  gone: { r: 0.45, gap: 0.25, look: 6, reach: 0.5, far: Infinity },
  // (and both round the vehicles that stand and the wrecks: they ran through a parked lorry from tail to bonnet)
  by: { r: 0.45, gap: 0.25, look: 6, reach: 0.5, far: 40, hulks: true, open: true },
  goneBy: { r: 0.45, gap: 0.25, look: 6, reach: 0.5, far: Infinity, hulks: true, open: true },
};
/** How fast a stretcher swings round to its next corner, radians a second. */
const SWING = 1.5;
/** How far in from a deck's edge a stretcher keeps, metres. */
const DECK_EDGE = 0.6;
/** A stretcher and its two bearers, who go round every house whatever the way: 2.5 m from end to end, so they keep well out at a corner. */
const LITTER: Girth = { r: 0.8, gap: 0.8, look: 8, reach: 0.5, far: Infinity };
const girthOf = (m: Man): Girth => (m.role === 'lorry' || m.role === 'gun' || m.role === 'tank' ? CLEAR[m.role] : CLEAR.man);
/** One who finds himself in a house or a wall comes out of it at this pace at least, metres a second. */
const COME_OUT = 2.5;
/** The ground under a point. */
const groundOf = (f: LandField, x: number, y: number): Ground => {
  const c = clamp(Math.floor(x / f.cell), 0, f.cols - 1), r = clamp(Math.floor(y / f.cell), 0, f.rows - 1);
  return GROUNDS[f.ground[r * f.cols + c]];
};
/** The river's ground, as the rules keep a vehicle off it: the water, and a blown bridge's span (GROUND-6). */
const riverAt = (g: Ground): boolean => g === 'water' || g === 'blown';
/** The height at a point, smoothed between the cells' centres (the cells are 25 m: a crest needs finer). */
const heightOf = (f: LandField, x: number, y: number): number => {
  const fx = clamp(x / f.cell - 0.5, 0, f.cols - 1), fy = clamp(y / f.cell - 0.5, 0, f.rows - 1);
  const c0 = Math.floor(fx), r0 = Math.floor(fy), c1 = Math.min(f.cols - 1, c0 + 1), r1 = Math.min(f.rows - 1, r0 + 1), ax = fx - c0, ay = fy - r0;
  const H = f.height, C = f.cols;
  return (H[r0 * C + c0] * (1 - ax) + H[r0 * C + c1] * ax) * (1 - ay) + (H[r1 * C + c0] * (1 - ax) + H[r1 * C + c1] * ax) * ay;
};
/** Storeys of the house at a point (its upper floors give a spotter his view; about 3 m each). */
const storeysOf = (f: LandField, x: number, y: number): number => {
  if (!f.storeys) return 0;
  const c = clamp(Math.floor(x / f.cell), 0, f.cols - 1), r = clamp(Math.floor(y / f.cell), 0, f.rows - 1);
  return f.storeys[r * f.cols + c] ?? 0;
};

/**
 * A tank's own mind (Drill.tankmind): her next think; the phase she acts on and when she takes up the block's new one;
 * her part in her pair's bound (going, or covering from a halt) and the time her halt lasts to; since when she has stood
 * still, and how long she stands before her first round; when her next round is due; her fast-advance halts' count and
 * clock; her own target (a tank of the block she fights).
 */
interface TankMind {
  next: number; ph: Phase; takeAt?: number; bnd: 'go' | 'cover'; halt: number; still?: number; settle: number; nx: number;
  nCyc: number; cycAt?: number; haltAt?: number; tv?: Man; tvOn?: number;
  /** Her block's pace as she knows it (taken at her thinks; its going on or halting, from her own moment) and when she takes it up. */
  vs: number; vsAt?: number;
  /** Whether she goes at her block's fast pace (a fast advance: her own halts), as she knows it, and when she takes up a change. */
  fa?: boolean; faAt?: number;
}

/** Hulls apart (AI-2): a vehicle drawn this step, her squad, her half length and half width (with the pad), and whether she is a wreck. */
interface Hull { m: Man; sq: Squad; l: number; w: number; fixed: boolean; i: number }

/**
 * How far two boxes overlap (centre, facing, half length, half width), and the way to push the second off the first (a
 * unit vector, from a to b), by the separating axes; null where they are clear.
 */
function boxOverlap(ax: number, ay: number, af: number, al: number, aw: number, bx: number, by: number, bf: number, bl: number, bw: number): [number, number, number] | null {
  const sa = Math.sin(af), ca = Math.cos(af), sb = Math.sin(bf), cb = Math.cos(bf), dx = bx - ax, dy = by - ay;
  const ext = (s: number, c: number, l: number, w: number, x: number, y: number): number => Math.abs(s * x + c * y) * l + Math.abs(c * x - s * y) * w;
  let least = Infinity, nx = 0, ny = 0;
  for (const [x, y] of [[sa, ca], [ca, -sa], [sb, cb], [cb, -sb]] as const) {
    const along = dx * x + dy * y, o = ext(sa, ca, al, aw, x, y) + ext(sb, cb, bl, bw, x, y) - Math.abs(along);
    if (o <= 0) return null;
    if (o < least) { least = o; const g = along < 0 ? -1 : 1; nx = x * g; ny = y * g; }
  }
  return [least, nx, ny];
}

/** What a block carries over as its men are drawn up afresh on its way (Drill.back): how it goes, and since when. */
const WAY = ['vx', 'vy', 'heading', 'speed', 'pushed', 'front', 'track', 'wx', 'wy', 'net', 'trod', 'jam', 'stuck', 'fast', 'slow', 'lastX', 'lastY', 'harm', 'phase', 'since'] as const;
/** A block that has gone no further than this in the time nobody watched (metres), nor turned further (radians), keeps its men where they are (Drill.back). */
const BACK = { stood: 3, turned: 0.15 };

interface Squad {
  u: LandUnit;
  /**
   * How its men are drawn (GR3, the true-scale plan): 2 as platoons, 1 as sections, 0 its key men only. The battle's own
   * setting (Drill.sections, Drill.platoons), or less where a scale is set and the block's men at that scale are fewer
   * than the setting would draw (Drill.tierFor).
   */
  tier: 0 | 1 | 2;
  men: Man[];
  /** Lorries (lorried infantry, a battery's tractor; armoured infantry's carriers). */
  veh: Man[];
  /** Armoured infantry (release 2, LandBattle.mech): the armoured block whose riflemen these are (Drill.mechOf); a block's armoured cars' or AA vehicles' (esc). */
  of?: number;
  /** A block's armoured cars, its AA vehicles or its jeeps and motorcycles (release 2, LandBattle.cars, aa, light; Drill.addEscorts): vehicles only, drawn with it. */
  esc?: 'cars' | 'aa' | 'light';
  fo: Man[] | null;
  foWith?: number;
  foOn?: number;
  /** Where the spotter's host block stood when he chose his place: he moves up when it has gone on 60 m. */
  foAt?: [number, number];
  phase: Phase;
  since: number;
  /** Squad life: how long the phase before this one lasted (a block whose phase flickers is not given fresh lags, Drill.lags). */
  lastFor?: number;
  nextThink: number;
  /** Strength last step, and the share of strength it is losing a second (smoothed). */
  lastStr: number;
  harm: number;
  shelledAt: number;
  /**
   * Shell blasts (release 2, LandBattle.blast): the battle time its first loss to a shell became due while held for the
   * next burst (thin), and where and when the last 'shell' event that took one of its key men burst (Drill.shelled).
   */
  held?: number;
  /**
   * The infantry's own mortars (Drill.ownmortars): a salvo on its way to this block, the block whose tubes fire it and since
   * when the men it will take have been owed.
   */
  salvo?: { by: number; t: number };
  anchor?: { x: number; y: number; t: number; l?: number };
  /** Where the block stood last step; the ground it makes over about half a second (a m/s vector), its heading and pace by that. */
  lastX: number;
  lastY: number;
  vx: number;
  vy: number;
  heading: number;
  speed: number;
  /** Jostled back, against the way it faces, by the blocks beside it (advance). */
  pushed: boolean;
  /** The way its men's line faces as it comes on (Drill.fronts); none yet, the way the block does. */
  front?: number;
  /** Where it stood each step of the last MOUNT.span seconds (x, y pairs, oldest first), and the ground it made over
   * them: its way (wx, wy, a m/s vector) and pace (net). */
  track: number[];
  wx: number;
  wy: number;
  net: number;
  /** The ground it trod in those seconds (m, every shove counted), seconds it has gone to and fro on the spot, and
   * whether it is held up by the blocks about it (jammed). */
  trod: number;
  jam: number;
  stuck?: boolean;
  /** Lorried infantry got down; cavalry got off their horses. */
  down: boolean;
  /** Dug in, in the 3D field's trenches (Drill.digIn): where the block stood as its men were given their places, and
   * whether the fire is on it or it is firing (hot: a man who is not at his rifle ducks). */
  dig?: { x: number; y: number; face: number; n: number; hot: boolean };
  /** Seconds on end the block has gone faster than men on foot can follow (MOUNT.up), and slower than MOUNT.down. */
  fast: number;
  slow: number;
  /** Battle time the block, down, began to mount again (its lorries coming up for the men, the holders with the horses). */
  boarding?: number;
  /** Men in lorries (LandBattle.trucks): each lorried man's seat in his lorry's bed, numbered once a lorry (seatNo). */
  seats?: Map<Man, number>;
  /**
   * Men in lorries: battle time the block began to get down from its lorries, a man at a time over each tailboard
   * (hopOut), and when its last man was down (its lorries stand a moment more while the men clear their tails).
   */
  hop?: number;
  left?: number;
  /**
   * Down and on the move: its lorries (its horse holders) keep close behind it, ready to take the men up again, from its
   * first second at a pace faster than men on foot keep until it has stood three seconds; else they wait back in cover.
   */
  close: boolean;
  /** It was running last think (a rally follows). */
  ran: boolean;
  /** Battle time the battery's next salvo, and the gun that fires next in a ripple. */
  /** Where the block stood, and the front it had, as its guns were last set up: the line they keep (GUN_LANE). */
  gunsAt?: { x: number; y: number; face: number };
  salvoAt: number;
  ripple: number;
  /** Who the block's assault is working onto, and from which flank (+1 its right, -1 its left). */
  flankOf?: number;
  flank: number;
  /** Battle time its officer next moves along the line. */
  officerAt: number;
  /** Advancing by leapfrog (slow going) rather than rolling (fast): switched with a margin, so it does not flicker. */
  leap: boolean;
  /** Its men on their feet this step, worked out once (Drill.memo). */
  memo?: Memo;
  /** Its men when it was drawn up (key men and the rest of their sections): the whole its strength is a share of. */
  m0: number;
  /** Men of its sections fallen so far (the drill's dice for who goes next). */
  lost: number;
  /** Its box's axes for the face it had when they were worked out: [face, right x, y, forward x, y] (leash). */
  ax?: [number, number, number, number, number];
  /** The drill book: its groups' middles at the last think (suppression), and when the enemy first came within its
   * line's counter-attack reach (a defence). */
  mids?: Map<number, [number, number]>;
  closeAt?: number;
  /** A battery's or a mortar team's shoot at its target, its spotter calling it (tactics.ts Mission). */
  ms?: Mission;
  /** The drill book's smoke: when its platoons last laid smoke on the enemy's flank, and the rounds still to come. */
  smokeAt?: number;
  smokeLeft?: number;
  /** Smoke on call (release 2): the screen the rules laid for it, being drawn as rounds, the next i of n. */
  screenQ?: { s: Screen; i: number; n: number };
  /**
   * Stretcher bearers (release 2): its bearers, picked from its riflemen the first step the switch is on; its litter cases
   * lying for them, earliest first; its light cases lying at their dressing; and the carries under way.
   */
  brs?: Man[];
  lying?: Man[];
  dressing?: Man[];
  carries?: Carry[];
  /**
   * Support teams at work (release 2, Drill.teamwork): each weapon's work by its gunner, the battle time the team was
   * last ordered on (its weapons are picked up each in its own moment from it), and its bearers' runs so far.
   */
  tw?: TeamWork;
}

/**
 * A support team's weapon at work (release 2, Drill.teamwork; DR.teamwork): where it is set up and since when, how its
 * fire goes (a machine gun's spells, its sweep, its barrel; a mortar's bombs), when it moves, and its bearers' runs.
 */
interface Work {
  /** Its place (set up there, or its crew on the way to it); its place in the team's line when that was chosen; set up
   * from this battle time (Infinity while it is carried or its crew is on the way); a new place to go to at resite. */
  at?: [number, number];
  slot?: [number, number];
  set: number;
  resite?: number;
  /** Its own sweep across its share of the target: seconds across and back, and its own phase in it. */
  per: number;
  ph: number;
  /** A machine gun: firing in this spell or pausing, and when the spell ends; the target it was last laid on. */
  on: boolean;
  spell: number;
  tgt?: number;
  /** A machine gun: seconds fired since its barrel was last changed (or it last cooled), the seconds it may go, and
   * the battle time a barrel change (a pause to cool) ends. */
  hot: number;
  limit: number;
  cool?: number;
  /** Since when it has fired from this place, how long it stays under fire and in any case; moving to a new one. */
  from: number;
  stay: number;
  most: number;
  shift?: boolean;
  moves: number;
  /** A mortar: the window of its gunner's last spell up checking his aiming posts (atWork), held its own length. */
  posts?: number;
  /** Ordered on: the battle time its crew picks it up, and when they have it up. */
  pack?: number;
  pick?: number;
  /** Its ammunition (DR.teamwork.supply): seconds of fire left (a machine gun) or bombs (a mortar); the bearer bringing more
   * now, and where he is in his run. */
  ammo: number;
  run?: { m: Man; stage: 'fetch' | 'load' | 'up' | 'at' | 'back'; t1: number; dump?: [number, number] };
  /** Seconds it has fired (a machine gun) or bombs it has fired (a mortar) all told; a machine gun's next stoppage at so
   * many seconds of fire, and the battle time the one it has now is cleared (DR.teamwork.jam); a mortar's misfire, the
   * battle times its crew lie by it till and have it cleared by (DR.teamwork.misfire). */
  burnt: number;
  jamAt: number;
  jam?: number;
  mis?: [number, number];
}

/** A support team's work (Drill.teamwork): its weapons'; when it was ordered on; its bearers' runs so far; the enemy block
 * it watches coming on at its own line (where it was 'every' seconds ago) and its final protective fire while it lasts. */
interface TeamWork {
  guns: Map<Man, Work>;
  go?: number;
  runs: number;
  ep?: { id: number; x: number; y: number; t: number };
  fpl?: { until: number; on: number; own: number };
  /** Ordered on: the machine gun firing on to cover the rest while they pack up (carry). */
  cover?: Man;
  /** Whether that pack-up was ordered in a rout (carry: a rout breaking out mid pack-up orders it afresh). */
  fled?: boolean;
}

/** A block's men on their feet this step (Drill.memo). */
interface Memo {
  /** What it was worked out for: the block's models and whether it is on the field (a man falling clears it). */
  fig: number;
  on: boolean;
  /** All its men on their feet, and those with its lorries (while it is on the field): what a round can strike. */
  stand: Man[];
  struck: Man[];
  /** Those the block's drill moves (not those who keep by a weapon or an officer: Drill.pairs), in the block's order. */
  up: Man[];
  /** Its key men, and each by his model. */
  keys: Man[];
  keyOf: Map<number, Man>;
  /** 'up' section by section, key man first (the march's files). */
  all: Man[];
  /** The rest of each section, by its key man's k (in their order). */
  bySec: Map<number, Man[]>;
  /** Squad life (Drill.teamOf): each man's buddy team in his group, [its number, the group's teams, his place among the group's men]. */
  teams?: Map<Man, [number, number, number]>;
  /** Squad life (Drill.sentryList): each group's men who can stand sentry, in their order. */
  sentries?: Map<number, Man[]>;
}

/** Whom each kind of man who keeps by another keeps by (Drill.leadOf). */
const LEADS: Partial<Record<Role, Role[]>> = { loader: ['mg', 'at', 'hmg', 'mortar'], crew: ['gun'], rifle: ['officer'], holder: ['holder'], spotter: ['sniper'] };
/** A field gun's crew at their places round it, metres across and along from the gun, facing as it faces (Drill.pairs). */
/**
 * Room between men (drawn as sections): no man's place within SPACE.men metres of a mate's, a gun's crew SPACE.crew of
 * each other at their gun (the 3D ground battle scene, 21 November 21:17Z: two riflemen drawn one inside the other).
 * pass: one who goes at less than this share of a man's own pace is stepped past, not waited for (walk).
 */
const SPACE = { men: 1.6, crew: 1.1, cell: 2, pass: 0.6 };
/** No one in that cell (crowd, room): nothing made for an empty one. */
const NOBODY: never[] = [];
/** The places booked so far, by 2 m cell: each man where he is going, or where he is if still. */
type Room = Map<number, { m: Man; x: number; y: number }[]>;
const GUN_CREW: [number, number][] = [[-1.4, -1.6], [1.4, -1.9], [-0.9, -3.4], [1.0, -3.8], [-2.4, -4.6], [2.2, -5.3], [0, -7.5], [-3, -8]];

export class Drill {
  private readonly b: LandBattle;
  private readonly squads = new Map<number, Squad>();
  /** The rounds of the last few seconds (DR.rounds.keep), oldest first, each numbered (n) in the order fired. */
  private readonly shots: (Round & { n: number })[] = [];
  private fired = 0;
  /**
   * Models the rules took this step ('block:model') whose round is already made: a shell's (Drill.shelled), or none of
   * the field's (the air's: Drill.fromAir). And the block whose small arms took each other one (Drill.struckBy).
   */
  private readonly shellKills = new Set<string>();
  /** Infantry with tanks (release 2): each tank's followers (her block's id x 1000 + her k), and where each tank is. */
  private readonly escorts = new Map<number, Man[]>();
  private readonly byOf = new Map<string, number>();
  /**
   * Who struck each block this step (sim.ts suffer: blows), what each did, and the planes' share (airStruck, under AIR):
   * the men a block loses fall to the fire striking it now (HITS-4, HITS-7). Kept a few seconds as well (hitLate), for
   * losses a burst holds back (shell blasts). Looks only.
   */
  private readonly hitNow = new Map<number, Map<number, number>>();
  /**
   * What each striker has done to a block since the last of its men was drawn to that striker (blows, airStruck), less
   * a man's worth (its power0 over its drawn men) for each man drawn to it (strikersFor). So a small hand striking with
   * bigger ones, a sniper team beside a company's rifles, gets the men its own fire earned in time, not never.
   */
  private readonly owing = new Map<number, Map<number, number>>();
  /** Where the drawn vehicles went over a bank (tread). Empty while the switch is off. */
  private readonly trodden: { x: number; y: number; width: number }[] = [];
  private readonly hitLate = new Map<number, { t: number; by: Map<number, number> }>();
  /** Model kills whose round is already booked this step (a shell's, Drill.shelled): when it lands, by 'block:model'. */
  private readonly landAt = new Map<string, number>();
  /** The 3D field's houses and stone walls (solidsOn), filed by BOX_CELL square: the drawn men keep clear of them. */
  private boxes: Box[] = [];
  private houses: Houses | null = null;
  private readonly boxAt = new Map<number, number[]>();
  /** The 3D field's tree trunks (trunksOn; none: the vehicles drive as they always did). */
  private trunks: Trunks | null = null;
  /** The 3D field's trenches' places (trenchesOn; none: men dug in lie and kneel about on their works, as they always did). */
  private digs: Digs<Man> | null = null;
  /** The thickest trunk each vehicle pushes over (its radius): pushes. */
  private readonly pushOf = new Map<Man, number>();
  /** Shells in flight (HITS-5): [x, y, when it lands]; men near it duck as it bursts. */
  private readonly bursts: [number, number, number][] = [];
  /** Where each wreck lies as drawn (the rules' wreck id to where her tank fell): she burns where she stood. */
  private readonly wreckAt = new Map<number, [number, number]>();
  /** Hulls apart (AI-2): each vehicle's box (length, width), each block's tanks' own places, and this step's hulls by cell. */
  private readonly hullSize = new WeakMap<Man, [number, number]>();
  private readonly places = new Map<number, { w: number; d: number; at: [number, number][] }>();
  private hullGrid: Map<number, Hull[]> | null = null;
  /** Infantry with tanks (escort): the men on their feet by 10 m cell, each with his side, so a vehicle never drives onto her own (steer). */
  private footGrid: Map<number, [Man, Side][]> | null = null;
  /** Tanks with minds of their own (AI-10): each tank's last target (block x 1000 + k) and her rounds at it (duelOdds). */
  private readonly duels = new WeakMap<Man, { key: number; n: number }>();
  /** Each shooter's own line (clearline): the last one looked along, and how far it gets; what each section found to fire at; and since when a tank sees nobody. */
  private readonly lined = new WeakMap<Man, { x: number; y: number; tx: number; ty: number; far: number }>();
  private readonly found = new Map<number, { t: number; on: Man | null }>();
  private readonly blindAt = new WeakMap<Man, number>();
  /** (clearline) A tank's next post while she is out of sight on her way to it, and from when she goes; and the posts she has fired from. */
  private readonly nextPost = new WeakMap<Man, { up: [number, number]; from?: number }>();
  private readonly postsUsed = new WeakMap<Man, [number, number][]>();
  /** When each gun, tank and launcher last took a model (clearline): she is loading for a while after (OWN_LINE.reload). */
  private readonly took = new WeakMap<Man, number>();
  private readonly blockOf = new WeakMap<Man, Squad>();
  /** Vehicles' ways (GROUND-4, GROUND-6): the hedge lines by cell, and whether the field has a river. */
  private banks: { n: number; g: Map<number, number[][]> } | null = null;
  private wetField?: boolean;
  /** The river and its bridges' decks as the 3D game drew them (decksOn); undefined: the rules' squares, as before. */
  private ford?: Ford;
  /** Those in line for each deck (deck k from its first end 2k, from its other 2k + 1); its lanes, one along the middle
   * or two side by side: how far right of the middle (going from the first end), and either way how many are in it and
   * how far along the last of them is; and which way a deck of one lane was last given to, and since when. */
  private crossings: BridgeLine<Man>[] = [];
  private lanes: { off: number; on: [number, number]; last: [number, number] }[][] = [];
  private turnsAt: ([1 | -1, number] | undefined)[] = [];
  /** The wrecks on each deck's run and beside the way onto it, and whether one on the deck leaves room for one lane only. */
  private blocks: Block[][] = [];
  private narrow: boolean[] = [];
  private get wet(): boolean { return (this.wetField ??= this.b.field.ground.some((g) => riverAt(GROUNDS[g]))); }
  private readonly seed: number;
  private settled = false;
  /** Where each block stood as the steps nobody watches began (unseen); null while the men are watched. */
  private left: Map<number, { x: number; y: number; face: number }> | null = null;
  /**
   * Platoon cam (release 2; Brian, 22 November: "Do 2 and 3"): the squad leading each side's assault, as [block, group
   * (grp)], chosen every half second (Drill.pickLeads), and the battle time the next choice is made.
   */
  private readonly leads = new Map<Side, [number, number]>();
  private leadAt = 0;
  /** The battle time each squad ('block:group') was last seen on the move, for the platoon cam. */
  private readonly rushed = new Map<string, number>();
  /**
   * Each model drawn as its section (release 2; the 3D ground battle scene for Brian, 21 November 2026, 18:29Z: "the
   * ground battle needs a lot more soldiers in it"): the model's man is its key man, and the rest of his section stand
   * round him (DR.sections). Off, a model is one man, as before.
   */
  readonly sections: boolean;
  /** Drawn as platoons (release 2; Brian, 22 November: "I want a lot of troops in the ground battles"): each rifle model is
   * its platoon, its key man's squad leading, the platoon's other squads and its headquarters behind (sections too). */
  readonly platoons: boolean;
  /**
   * The drill book (tactics.ts; Brian, 22 November 00:23Z: "move like a platoon with covering fire and historical
   * tactics"): each army's platoons fight by their school, under suppression, with lift and shift and tanks and infantry
   * together. On with platoons unless asked off.
   */
  readonly byBook: boolean;
  /**
   * The battle's scale (the true-scale plan, GR1 and GR3; Brian's standing rule of 22 November 04:14Z: the numbers on
   * screen reflect the units each side brings): one drawn man stands for this many. No block draws more men than its
   * men0 over it: drawn as platoons where they fit, else as sections, else its key men only. Null: the battle's setting
   * for every block, as before.
   */
  readonly scale: number | null;
  /**
   * Squad life (release 2; Brian, 25 November 2026, 13:40Z: "i dont want all the soldiers of a squad doing the exact same
   * thing at the same time. I want them to work together and look real as individuals apart of a squad"): a squad's men
   * pair off into buddy teams that rush one after another, take up a new order each in his own time, hold in different
   * stances, each watching his own arc, and break off firing for a fresh clip. Looks only; the drill book is on with it.
   * Off unless asked (DR.life).
   */
  readonly life: boolean;
  /**
   * Heads up, hatches down (release 2; Brian, 25 November 2026, 15:11Z: "do those 3 ideas"): each tank's commander rides
   * with his head out until something sends him down (a round at his own tank, a shell bursting by her, the enemy's foot
   * within his own nerve of it), drops inside at his own moment and comes up again in his own time once it is quiet: a
   * green crew early and for long, a veteran late and briefly. Looks only (the drill's own dice; what a closed-up tank
   * sees is the rules' business and is not touched here). Off unless asked (DR.hatch); off, a block's tanks close up as
   * one with the enemy inside 120 m, as before.
   */
  readonly hatches: boolean;
  /**
   * Experience you can see (release 2; Brian, 25 November 2026, 15:11Z: "do those 3 ideas"): a squad's training shows
   * in how it moves: green squads bunch up and freeze for a moment under first fire, veterans keep wider gaps and get
   * down fast. By the block's training alone (u.xp, grade()), never its nation or the date. Looks only (the drill's
   * own dice), and only with squad life on. Off unless asked (DR.seasoned).
   */
  readonly seasoned: boolean;
  /**
   * Veterans hear it coming (release 2; Brian, 28 November 2026: "approve all of these"; the design director's ruling
   * DD-0236 form 3): a far gun's shell is heard as it comes down, and men on foot near where it lands go flat, trained
   * men before it bursts, new men a beat too late (hears, heeds). Looks only: the men lost are the rules', who already
   * read experience, and lying flat here earns nobody cover. The drill's own dice (salts 511 to 513). Off unless asked
   * (DR.shellwise).
   */
  readonly shellwise: boolean;
  /**
   * When the leader falls (release 2; Brian, 25 November 2026, 15:11Z: "do those 3 ideas"): a squad whose leader is
   * hit goes to ground and hesitates a few seconds, then the next man takes charge. He is marked as acting leader in
   * the drill only: the man the 3D game draws is never swapped. Looks only (the drill's own dice), and only with squad
   * life on. Off unless asked (DR.leaders).
   */
  readonly leaders: boolean;
  /**
   * Tanks with minds of their own (release 2; Brian, 25 November 2026, 15:57Z: "i dont want the tanks and vehicles
   * doing the exact same thing as each other. i want everything to see like it has its own mind"; 15:56Z: "should the
   * tanks be moving or was that the real tactic?"): each tank takes up an order at her own moment, halts briefly at
   * her own place to fire and moves on while her partner covers, lays her hull to the threat and her turret to her
   * own arc; the other vehicles and the guns likewise. Looks only (the drill's own dice; the block's place and pace
   * stay the rules'). It needs neither squad life nor the drill book. Off unless asked (DR.tankmind).
   */
  readonly tankmind: boolean;
  /**
   * Men and tanks fire at what they see (release 2; the land testers' FILMS2-1 and RECHECK2-2, 26 December 2026: "tanks and
   * riflemen shoot through hills and whole rows of houses, and kill"; Brian, the same night: "make it more realistic").
   * The rules say which blocks see each other; which man of the one fires at which man of the other is the drill's, and
   * it never looked at what stood between the two. With it on, whoever fires picks someone his own line is open to; one
   * who sees nobody holds his fire, or keeps up fire at the wall, the bank or the crest that hides the enemy, and that is
   * where his round strikes; a tank shifts to where she sees; and the round that costs a man his life comes from someone
   * who saw him. Looks only: who is hit, and when, is the rules'. Off unless asked (OWN_LINE).
   */
  readonly clearline: boolean;
  /**
   * The infantry's own mortars (release 2, looks only; the land testers' REALISM2-1, 26 December 2026: nine of ten men fell to
   * bullets, where the US Army's count of real wounds has 58 of 100 from shells and bombs and 20 from bullets). Every army's
   * infantry carried 81 and 82 mm mortars in its battalions (shells.ts MORTARS), and the rules count them in the division's
   * power, never by themselves; so a share of the men a block of foot takes from another at more than arm's length go to
   * their bombs: two or three together where they stand close, with a miss or two of the same salvo about them. The tubes
   * stand out of sight behind the block, so nobody on the field is seen to fire them. Who is lost, and when, is the rules'
   * (a salvo waits a few seconds for its men, as a gun's shell does: DR.blast). Off unless asked (OWN_MORTARS).
   */
  readonly ownmortars: boolean;
  /**
   * A tank's machine guns, seen firing (release 2; Brian, 25 November 2026, 15:55Z: "i never see the machine guns on
   * the tanks firing"; 15:56Z: "i dont want it to be all the time as thats unrealistic with ammo"): each tank her own
   * machine-gun mind: short bursts at targets worth the rounds, spells and pauses at her own pace and moment, the guns
   * her model carries, and a stock of rounds that each burst draws down, so she eases off as it runs low. Looks only
   * (the drill's own dice). It needs neither squad life nor the drill book; where the book is on as well, this takes
   * the place of the book's tank bursts. Off unless asked (DR.tankmg).
   */
  readonly tankmg: boolean;
  /**
   * Men who leave the field are seen leaving (release 2; Brian, 25 November 2026, 17:11Z: "some soldiers freeze and
   * then disapear"): the men of a routing block run on past the field's edge and do not halt and cower on it, and
   * the men, vehicles and observers of a block that has left the fight (gone off the edge, or withdrawn at its out
   * line) stay in view(), each marked `lv`, running or driving to their own edge, and are dropped one by one once
   * past it. Looks only: the rules never read it, and a battle ends the same with it on or off. Off unless asked
   * (DR.exits).
   */
  readonly exits: boolean;
  /**
   * Support teams at work (release 2; Brian, 25 November 2026, 14:15Z: "There should be a machine gun teens that lay down
   * suppressing fire, such as the German MG 42 and the US machine gun"; 15:36Z "yes to all"): each machine gun and mortar
   * of a support team works as a crew, its gunner, number two, glasses and bearers each at his own part, and the team's
   * weapons each in their own time: set up one by one where they see (or, mortars, where they are hidden), each machine
   * gun sweeping its own share of the target in spells, faster as its own foot go in, shifting and lifting as they close;
   * picked up in turn with the last covering, and moved one at a time when shelled. Looks only (DR.teamwork). Off unless asked.
   */
  readonly teamwork: boolean;
  /**
   * Wounded you can see (ODDS-11's drawn half; Brian's rule 1, "every hit shows on what it struck"): with the stretcher
   * bearers off, of the men on foot who fall, the share the rules' own table has wounded (1 less LAND.bearers.killed,
   * at its mean: one rate for every army) lie wounded where they fell, alive, moving and calling (pose 'wounded', wd),
   * the rest dead. Never carried (no bearers), never up again. Looks only. Off unless asked: every man falls dead.
   */
  readonly fallen: boolean;
  /**
   * Each man his own spacing and pace (release 2; Brian, 22 December 2026: "i want each person to feel like their own
   * person and not unified group running with the same look and feel"): the gaps along a squad's line are uneven, each
   * man stands his own bit ahead of or behind it, no file on the march is ruled straight, and on the move each goes at a
   * pace of his own, slackening and picking up, falls back his own few metres before he makes them up, and makes them up
   * his own way. Looks only (DR.ownpace): the rules never read it, and a battle ends the same with it on or off. Off
   * unless asked.
   */
  readonly ownpace: boolean;
  /** Squad life: the men taking up their block's phase this think (their lag just over), as on a fresh phase. */
  private readonly freshNow = new Set<Man>();
  private readonly sup = new Suppression();
  /** Each side's tanks standing this step, and each block's most dangerous men (its guns), worked out once a step. */
  private tankMemo: { t: number; at: Partial<Record<Side, [number, number][]>> } = { t: -1, at: {} };
  private readonly priMemo = new Map<number, { t: number; men: Man[] }>();

  constructor(b: LandBattle, opts: { sections?: boolean; platoons?: boolean; book?: boolean; life?: boolean; hatches?: boolean; seasoned?: boolean; shellwise?: boolean; leaders?: boolean; tankmind?: boolean; tankmg?: boolean; exits?: boolean; teamwork?: boolean; fallen?: boolean; ownpace?: boolean; clearline?: boolean; ownmortars?: boolean; scale?: number } = {}) {
    this.b = b;
    this.movedAt = Math.round(b.t / TICK);
    this.seed = b.ticket.seed;
    this.sections = !!opts.sections || !!opts.platoons;
    this.platoons = !!opts.platoons;
    this.life = !!opts.life;
    this.hatches = !!opts.hatches;
    this.seasoned = this.life && !!opts.seasoned;
    this.shellwise = !!opts.shellwise;
    this.leaders = this.life && !!opts.leaders;
    this.tankmind = !!opts.tankmind;
    this.tankmg = !!opts.tankmg;
    this.clearline = !!opts.clearline;
    this.ownmortars = !!opts.ownmortars;
    this.exits = !!opts.exits;
    this.teamwork = !!opts.teamwork;
    this.fallen = !!opts.fallen;
    this.ownpace = !!opts.ownpace;
    this.byBook = opts.book ?? (this.platoons || this.life);
    this.scale = opts.scale !== undefined && Number.isFinite(opts.scale) && opts.scale > 0 ? opts.scale : null;
    for (const u of b.units) { this.squads.set(u.id, this.make(u)); this.addMech(u); this.addEscorts(u); }
    this.layApart();
  }

  /**
   * As the field is laid (and a block laid afresh in the setup step), its vehicles stand apart from the first frame
   * (TESTS-1: two blocks' lorries laid on one spot sat in one another the first half second): the hulls pass, with no
   * cap a step, till none touch.
   */
  private layApart(): void {
    for (let i = 0; i < 8; i++) this.hullsApart(Infinity);
    this.hullGrid = null;
  }

  /** A block placed in the setup step (release 2) before the clock starts: its men drawn up afresh where it now stands. */
  relay(u: LandUnit): void {
    if (this.b.t > 0 || !this.squads.has(u.id)) return;
    this.squads.set(u.id, this.make(u));
    this.addMech(u);
    this.addEscorts(u);
    this.layApart();
  }

  /** A block come onto the field after the drill was made (a corps from next door, release 2): its men drawn where it walks on. */
  join(u: LandUnit): void {
    if (!this.squads.has(u.id)) { this.squads.set(u.id, this.make(u)); this.addMech(u); this.addEscorts(u); }
  }

  /**
   * Armoured infantry (release 2; Brian, 23 November 07:01Z, yes to "half-tracks carrying armoured infantry"; the
   * historian's rows and the design director's rulings, 07:05Z and 07:06Z; LandBattle.mech, off unless turned on; looks
   * only). An armoured block's riflemen, drawn as lorried foot of their own: a section to each carrier of its army's row
   * (mechOf), riding DR.mech.back metres behind its tray and getting down near the enemy as lorried foot do. They are a
   * view of the block (kind 'mot'): its place (behind its tray, on its facing), its order, state, strength and harm are
   * the block's, read live, so the rules' counts and places are untouched. Their key men are numbered k from DR.mech.base
   * and fall in step with its tanks (its figures over its figures0); the rest of their sections fall as its strength goes
   * (thin). They are kept under the block's id less one, negative, so no lookup by a block's id finds them, and the 3D
   * game draws them with the block's own men (view).
   */
  private addMech(u: LandUnit, was?: Squad): void {
    const key = -(u.id + 1);
    this.squads.delete(key);
    if (!this.b.mech || u.kind !== 'arm') return;
    const carriers = this.mechOf(u);
    if (!carriers.length) return;
    this.trails.set(u.id, { u, h: u.face, x: u.x, y: u.y, off: 0 });
    const M = DR.mech, c = carriers.length, base = M.base, back = (): number => u.d / 2 + M.back;
    const v = Object.create(u) as LandUnit;
    Object.defineProperties(v, {
      kind: { value: 'mot', enumerable: true },
      x: { get: () => u.x - Math.sin(this.trail(u)) * back(), enumerable: true },
      y: { get: () => u.y - Math.cos(this.trail(u)) * back(), enumerable: true },
      figures0: { value: base + c, enumerable: true },
      figures: { get: () => (u.figures <= 0 ? 0 : base + Math.min(c, Math.ceil((c * u.figures) / Math.max(1, u.figures0)))), enumerable: true },
      tray: { value: c, enumerable: true },
      men0: { value: Math.round(u.men0 * M.share), enumerable: true },
    });
    this.squads.set(key, this.make(v, { base, n: c, carriers, of: u.id }, was));
  }

  /**
   * An armoured block's carriers, its tray over four of them (one at least). What its corps carries where the campaign
   * says ("Units decide", ForceKit.halftracks; the design director, 23 November 07:19Z): DR.mech.kit.per to four tanks,
   * its share of them half-tracks (first), each its army's own model or the stand-in in its coat, the rest lorries. Else
   * the history start's mix: its army's row in the battle's month (DR.mech.rows).
   */
  private mechOf(u: LandUnit): string[] {
    const M = DR.mech, nat = M.commonwealth.includes(u.nat) ? 'UK' : u.nat;
    const share = u.kit?.halftracks;
    if (share !== undefined) {
      const n = Math.max(1, Math.round((M.kit.per * u.tray) / 4)), h = Math.round(n * clamp(share, 0, 1));
      const own = M.kit.models[nat] ?? (M.kit.axis.includes(nat) ? M.kit.axisStand : M.kit.stand);
      return Array.from({ length: n }, (_, i) => (i < h ? own : 'Truck'));
    }
    const d = turnToDate(this.b.ticket.turn), when = d.year + d.month / 12;
    const row = (M.rows[nat] ?? []).find(([from, to]) => when >= from && when < to);
    if (!row) return [];
    const list = row[2], n = Math.max(1, Math.round((list.length * u.tray) / 4));
    return Array.from({ length: n }, (_, i) => list[i % list.length]);
  }

  /**
   * The models a block's vehicles are drawn with besides its own (release 2, looks only): its armoured infantry's
   * carriers, its self-propelled guns, its tank destroyers, its armoured cars, AA vehicles, jeeps and motorcycles (with
   * the swaps the rules pick for them: lookOf), as the switches stand. For the 3D game to read them before the
   * battle opens (the header's "mls"); worked out from the block alone, so a block still coming up from next door has its
   * own too.
   */
  modelsFor(u: LandUnit): string[] {
    const n = Math.max(0, u.figures0), out = new Set<string>();
    if (this.b.mech && u.kind === 'arm') for (const m of this.mechOf(u)) out.add(m);
    for (const m of this.spgOf(u, n)) if (m) out.add(m);
    for (const m of this.tdOf(u, n)) if (m) out.add(m);
    for (const m of [...this.escortOf(u, 'cars'), ...this.escortOf(u, 'aa'), ...this.lightOf(u).map((x) => lookOf(x.ml, x.sw))]) out.add(m);
    return [...out];
  }

  /** The army whose rows a block's nation reads (the Commonwealth's as Britain's), and the battle's year with its month. */
  private armyOf(nat: string): string { return DR.mech.commonwealth.includes(nat) ? 'UK' : nat; }
  private when(): number { const d = turnToDate(this.b.ticket.turn); return d.year + d.month / 12; }
  /** A kit's own model for an army, or the stand-in in its coat (the Axis' or the rest's). */
  private kitModel(K: { models: Record<string, string>; axisStand: string; stand: string }, army: string): string {
    return K.models[army] ?? (DR.mech.kit.axis.includes(army) ? K.axisStand : K.stand);
  }

  /**
   * Self-propelled guns (release 2, LandBattle.spg; looks only): each of a battery's n guns, its model drawn
   * self-propelled or '' towed. Where the campaign says what the corps has (ForceKit.spg, "Units decide"), that share
   * of its guns, its army's own model; else the history start's (DR.spg.rows): its side's blocks of that army of the
   * row's kinds bring 'per' each, taken from that army's batteries in the order of their blocks. A battery's first guns
   * first (the rules lift the last first, so they stand longest).
   */
  private spgOf(u: LandUnit, n: number): string[] {
    const none = Array.from({ length: n }, () => '');
    if (!this.b.spg || u.kind !== 'art' || u.team || n <= 0) return none;
    const army = this.armyOf(u.nat), share = u.kit?.spg;
    if (share !== undefined) {
      const s = Math.round(n * clamp(share, 0, 1)), own = this.kitModel(DR.spg.kit, army);
      return none.map((_, k) => (k < s ? own : ''));
    }
    const when = this.when();
    const row = (DR.spg.rows[army] ?? []).find(([from, to]) => when >= from && when < to);
    if (!row) return none;
    const [, , list, per, kinds] = row;
    const mine = this.b.allBlocks().filter((x) => x.side === u.side && this.armyOf(x.nat) === army);
    let left = Math.round(mine.filter((x) => kinds.includes(x.kind)).length * per);
    // (the guns before this battery's, among its army's batteries on its side, in the order of their blocks)
    let before = 0;
    for (const x of mine) {
      if (x.id === u.id) break;
      if (x.kind === 'art' && !x.team && x.kit?.spg === undefined) before += Math.max(0, x.figures0);
    }
    left = Math.max(0, left - before);
    const s = Math.min(n, left);
    return none.map((_, k) => (k < s ? list[(before + k) % list.length] : ''));
  }

  /**
   * Tank destroyers (release 2, LandBattle.td; looks only; the design director, 23 November 07:28Z, (a)): each of an
   * armoured block's n tanks, its model drawn as a tank destroyer or '' its block's own. The corps' share where the
   * campaign says it (ForceKit.td), its army's own model; else its army's row in the battle's month (DR.td.rows). Spread
   * through the block: the k-th is one where the share's count steps up (a quarter: the fourth of each four).
   */
  private tdOf(u: LandUnit, n: number): string[] {
    const none = Array.from({ length: n }, () => '');
    if (!this.b.td || u.kind !== 'arm' || n <= 0) return none;
    const army = this.armyOf(u.nat), kit = u.kit?.td;
    let share: number, list: string[];
    if (kit !== undefined) { share = clamp(kit, 0, 1); list = [this.kitModel(DR.td.kit, army)]; }
    else {
      const when = this.when();
      const row = (DR.td.rows[army] ?? []).find(([from, to]) => when >= from && when < to);
      if (!row) return none;
      share = row[3]; list = row[2];
    }
    let c = 0;
    return none.map((_, k) => (Math.floor((k + 1) * share + 1e-9) > Math.floor(k * share + 1e-9) ? list[c++ % list.length] : ''));
  }

  /**
   * Armoured cars and AA vehicles (release 2, LandBattle.cars and aa; looks only; the historian's rows, 23 November
   * 07:47Z; the design director, 07:47Z): the models of a block's cars or AA vehicles, none where it brings none. Where
   * the campaign says what the corps has (ForceKit.cars, ForceKit.aa: so many to each of its blocks, 1 in so many below
   * one), that many, its army's own model or the stand-in in its coat; else every row of its army in the battle's month
   * that names its kind (a battery is 'art'; a support team none). Below one a block, 1 in so many in the order of the
   * blocks of its kind (its corps' by the kit, its army's on its side by the rows): every other one at a half.
   */
  private escortOf(u: LandUnit, what: 'cars' | 'aa'): string[] {
    if (!(what === 'cars' ? this.b.cars : this.b.aa) || u.team || u.kind === 'fort') return [];
    const E = DR[what], army = this.armyOf(u.nat);
    const many = (per: number, i: number): number => Math.max(0, Math.floor((i + 1) * per + 1e-9) - Math.floor(i * per + 1e-9));
    const before = (same: (x: LandUnit) => boolean): number => this.b.allBlocks().filter((x) => x.side === u.side && x.kind === u.kind && !x.team && x.id < u.id && same(x)).length;
    const kit = u.kit?.[what];
    if (kit !== undefined) return Array.from({ length: many(kit, before((x) => x.corps === u.corps)) }, () => this.kitModel(E.kit, army));
    const when = this.when(), i = before((x) => this.armyOf(x.nat) === army), out: string[] = [];
    for (const [from, to, model, per] of E.rows[army] ?? []) {
      if (when < from || when >= to || per[u.kind] === undefined) continue;
      for (let c = many(per[u.kind], i); c > 0; c--) out.push(model);
    }
    return out;
  }

  /**
   * Jeeps, field cars and motorcycles (release 2, LandBattle.light; looks only; the historian's rows, 23 November
   * 08:18Z, historian/light-cars-motorcycles-1123.md): a block's light vehicles, cars first, never more than
   * DR.light.most. Where the campaign says what the corps has (ForceKit.jeeps, ForceKit.bikes: so many to each of its
   * blocks, 1 in so many below one), its army's own models; else its army's rows in the battle's month (every other
   * army's, '_', where its army has none) that name its kind, 1 in so many as the armoured cars, a row's models taken in
   * turn. Each with her work: out ahead where the month's rows say so for the block's kind, else parked behind it (a
   * motorcycle there riding despatch); and her swaps: a car behind is a staff car without her gun, a motorcycle's
   * sidecar by nation (DR.light.sw).
   */
  lightOf(u: LandUnit): { ml: string; duty: 'ahead' | 'behind' | 'despatch'; sw?: Record<string, string> }[] {
    if (!this.b.light || u.team || u.kind === 'fort') return [];
    const L = DR.light, army = this.armyOf(u.nat), when = this.when();
    const many = (per: number, i: number): number => Math.max(0, Math.floor((i + 1) * per + 1e-9) - Math.floor(i * per + 1e-9));
    const before = (same: (x: LandUnit) => boolean): number => this.b.allBlocks().filter((x) => x.side === u.side && x.kind === u.kind && !x.team && x.id < u.id && same(x)).length;
    const out: { ml: string; duty: 'ahead' | 'behind' | 'despatch'; sw?: Record<string, string> }[] = [];
    for (const what of ['cars', 'bikes'] as const) {
      const rows = (L[what][army] ?? L[what]._ ?? []).filter(([from, to]) => when >= from && when < to);
      const ahead = rows.some((r) => r[4][u.kind] === 'ahead');
      const add = (ml: string): void => {
        const sw: Record<string, string> = {};
        for (const [swap, by] of Object.entries(L.sw[ml] ?? {})) { const c = by[u.nat] ?? by._; if (c) sw[swap] = c; }
        if (what === 'cars' && !ahead) sw.mg = 'off';
        out.push({ ml, duty: ahead ? 'ahead' : what === 'bikes' ? 'despatch' : 'behind', ...(Object.keys(sw).length ? { sw } : {}) });
      };
      const kit = u.kit?.[what === 'cars' ? 'jeeps' : 'bikes'];
      if (kit !== undefined) {
        for (let c = many(kit, before((x) => x.corps === u.corps)); c > 0; c--) add(this.kitModel(L.kit[what], army));
        continue;
      }
      const i = before((x) => this.armyOf(x.nat) === army);
      for (const [, , models, per] of rows) {
        if (per[u.kind] === undefined) continue;
        // (a row's models in turn through its army's vehicles of it, block by block of every kind: the SOV's GAZ-67s and
        // lend-lease jeeps, half and half)
        const n0 = Object.entries(per).reduce((n, [K, p]) => n + Math.floor(this.b.allBlocks().filter((x) => x.side === u.side && x.kind === K && !x.team && x.id < u.id && this.armyOf(x.nat) === army).length * p + 1e-9), 0);
        for (let c = many(per[u.kind], i), j = 0; j < c; j++) add(models[(n0 + j) % models.length]);
      }
    }
    return out.slice(0, L.most);
  }

  /**
   * A block's armoured cars, its AA vehicles and its jeeps and motorcycles (escortOf, lightOf), each a squad of vehicles only, drawn as tanks of their own
   * models (ml) with the block's men (view). Like armoured infantry they are a view of the block: its place, facing,
   * order, state and strength are its own, read live, and its box is grown to hold where they keep (outriders), so the
   * rules' counts and places are untouched. Kept under the block's id less one, less a million for the cars, two for
   * the AA and three for the light vehicles, numbered k from DR.mech.base and 100, 200 or 300 on; they fall as the block's figures go, in that share (the last
   * at half its figures), each to a round from the enemy owed most for its harm.
   */
  private addEscorts(u: LandUnit): void {
    const C = this.clearline ? { u, first: [] as number[], left: Infinity, next: 0, figs: u.figures } : undefined;
    this.companies.delete(u.id);
    for (const what of ['cars', 'aa', 'light'] as const) {
      const key = -(u.id + 1) - (what === 'cars' ? 1e6 : what === 'aa' ? 2e6 : 3e6);
      this.squads.delete(key);
      const light = what === 'light' ? this.lightOf(u) : [];
      const models = what === 'light' ? light.map((x) => x.ml) : this.escortOf(u, what);
      if (!models.length) continue;
      this.trails.set(u.id, { u, h: u.face, x: u.x, y: u.y, off: 0 });
      const c = models.length, base = DR.mech.base + (what === 'cars' ? 100 : what === 'aa' ? 200 : 300), L = DR.light;
      const reach = what === 'cars' ? DR.cars.ahead + DR.cars.side + 40 : what === 'aa' ? DR.aa.back + DR.aa.battery + 40 : Math.max(L.ahead + L.side, L.back + L.run) + 40;
      const v = Object.create(u) as LandUnit, from = C?.first.length ?? 0;
      for (let i = 0; C && i < c; i++) C.first.push(roll(this.seed, u.id, base + i, 240));
      Object.defineProperties(v, {
        // (no foot's drill nor a tank block's reads them: a battery's kind, with no guns)
        kind: { value: 'art', enumerable: true },
        team: { value: undefined, enumerable: true },
        figures0: { value: base + c, enumerable: true },
        // (one after another, whichever squad they are of: company)
        figures: { get: () => (C ? base + this.upOf(C, from, c) : u.figures <= 0 ? 0 : base + Math.min(c, Math.round((c * u.figures) / Math.max(1, u.figures0)))), enumerable: true },
        tray: { value: c, enumerable: true },
        w: { get: () => u.w + 2 * reach, enumerable: true },
        d: { get: () => u.d + 2 * reach, enumerable: true },
      });
      const men: Man[] = models.map((ml, i) => ({
        k: base + i, n: (base + i) * 100, role: 'tank', team: 0, x: u.x, y: u.y, face: u.face, pose: 'halt', v: 0, spot: [u.x, u.y], cover: 'none', until: 0, slotAt: [u.x, u.y], jx: 0, jy: 0, ml,
        ...(light[i] ? { duty: light[i].duty, ...(light[i].sw ? { sw: light[i].sw } : {}) } : {}),
      }));
      const sq: Squad = {
        u: v, tier: 0, men, veh: [], fo: null, phase: 'rest', since: 0, nextThink: roll(this.seed, u.id, 5, base) * 0.5, lastStr: u.str, harm: 0, shelledAt: -99,
        lastX: u.x, lastY: u.y, heading: u.face, speed: 0, vx: 0, vy: 0, pushed: false, track: [], wx: 0, wy: 0, net: 0, trod: 0, jam: 0, down: true, fast: 0, slow: 0, close: false, ran: false, salvoAt: 0, ripple: 0, flank: 0, officerAt: 0, leap: true,
        m0: c, lost: 0, of: u.id, esc: what,
      };
      // Drawn up where the battle opens: in their places already.
      const ahead = what !== 'aa' && this.screening(sq, u);
      men.forEach((m, i) => { const s = this.escortSpot(sq, i, u, ahead); m.x = s[0]; m.y = s[1]; m.spot = s; m.slotAt = s; });
      this.squads.set(key, sq);
    }
    // (each vehicle's turn, drawn by lot: who of them stands longest)
    if (!C?.first.length) return;
    const lots = [...C.first].sort((p, q) => p - q);
    C.first = C.first.map((q) => lots.indexOf(q));
    C.left = C.first.length;
    this.companies.set(u.id, C);
  }

  /**
   * The vehicles that go with a block (its cars, its AA and its light ones together), when each shot is one gun's
   * (clearline): how many there are, how many still stand, and from when the next may fall. They fall in the block's
   * share as before, but one at a time and no quicker than a gun loads: three squads of one each all came to their half
   * in the same tick, and three vehicles 85 m apart blew up at once (the land testers' FILMS2-5, 26 December 2026). Nor
   * in the tick in which one of the block's own tanks blows up, the loss that made them owe one: two kills at once,
   * 150 m apart, by one gun with one round each (ODD6-1, the same day).
   */
  private readonly companies = new Map<number, { u: LandUnit; first: number[]; left: number; next: number; figs: number }>();

  /** How many of the c vehicles from the one on still stand. */
  private upOf(C: { first: readonly number[]; left: number }, from: number, c: number): number {
    let up = 0;
    for (let i = from; i < from + c; i++) if (C.first[i] < C.left) up++;
    return up;
  }

  /** Each step, before the blocks' drill: the next of a block's vehicles owed to its losses may fall. */
  private company(): void {
    const t = this.b.t;
    for (const C of this.companies.values()) {
      const u = C.u, n = C.first.length, stand = u.figures <= 0 ? 0 : Math.min(n, Math.round((n * u.figures) / Math.max(1, u.figures0)));
      if (u.kind === 'arm' && u.figures < C.figs) C.next = Math.max(C.next, t + OWN_LINE.reload * (1 + roll(this.seed, u.id, u.figures, 242)));
      C.figs = u.figures;
      if (C.left <= stand || t < C.next) continue;
      C.left--;
      C.next = t + OWN_LINE.reload * (1 + roll(this.seed, u.id, C.left, 241));
    }
  }

  /** The way what goes with a block trails it (TRAIL), by the block's id. */
  private trails = new Map<number, { u: LandUnit; h: number; x: number; y: number; off: number }>();
  private trail(u: LandUnit): number { return this.trails.get(u.id)?.h ?? u.face; }

  /** Those trailing drawn on a step: after the block over the ground it made, then round behind it where it stands turned from them. */
  private drawOn(): void {
    for (const T of this.trails.values()) {
      const u = T.u, R = u.d / 2 + DR.mech.back, dx = u.x - T.x + Math.sin(T.h) * R, dy = u.y - T.y + Math.cos(T.h) * R;
      if (Math.hypot(dx, dy) > 1) T.h = Math.atan2(dx, dy);
      T.x = u.x; T.y = u.y;
      const off = wrap(u.face - T.h);
      if (Math.abs(off) < TRAIL.near) T.off = 0;
      else if (T.off > 0 || Math.abs(off) > TRAIL.off) T.off += DT;
      if (T.off > TRAIL.wait) T.h = wrap(T.h + clamp(off, (-TRAIL.pace / R) * DT, (TRAIL.pace / R) * DT));
    }
  }

  /** Whether a block's armoured cars are out ahead as its screen: it has not met the enemy (DR.cars.contact), nor fights, holds or goes back. */
  private screening(sq: Squad, own: LandUnit): boolean {
    const ph = this.squads.get(own.id)?.phase ?? 'rest', e = this.threat(own);
    return own.engaged === undefined && fighting(own) && (!e || this.b.gap(own, e) > DR.cars.contact) && !['fight', 'pinned', 'hold', 'fallback', 'flee', 'battery', 'gone'].includes(ph) && sq.harm <= 0;
  }

  /** Where a block's i-th car or AA vehicle keeps: cars on its flanks, out ahead or back behind; AA in a row behind it (a battery's behind its tractors). */
  private escortSpot(sq: Squad, i: number, own: LandUnit, ahead: boolean): [number, number] {
    const h = this.trail(own);
    if (sq.esc === 'light') {
      // Jeeps and motorcycles: out on the flanks ahead with the screen; else at its rear corners, a despatch rider riding
      // back DR.light.run metres and up again each DR.light.every seconds (her own time in it).
      const L = DR.light, m = sq.men[i], s = i % 2 ? 1 : -1;
      if (m.duty === 'ahead' && ahead) return toWorld(own, h, s * (own.w / 2 + L.side), own.d / 2 + L.ahead);
      const p = m.duty === 'despatch' ? ((this.b.t + roll(this.seed, own.id, m.k, 7) * L.every) % L.every) / L.every : 0;
      return toWorld(own, h, s * (own.w / 2 + 8), -own.d / 2 - L.back - (p >= 0.35 && p < 0.7 ? L.run : 0));
    }
    if (sq.esc === 'cars') {
      const C = DR.cars, s = i % 2 ? 1 : -1, row = Math.floor(i / 2);
      return toWorld(own, h, s * (own.w / 2 + C.side + row * 20), ahead ? own.d / 2 + C.ahead + row * 25 : -own.d / 2 - C.back - row * 20);
    }
    const A = DR.aa, n = sq.men.length;
    return toWorld(own, h, (i - (n - 1) / 2) * 22, -own.d / 2 - A.back - (own.kind === 'art' ? A.battery : 0));
  }

  /**
   * A block's armoured cars or AA vehicles, each half second: each drives to her place (escortSpot) at the block's pace
   * and a little more, and halts there. A car's turret is on the enemy once he is within sight of the block; buttoned
   * up close to him. None fires (looks only: the design director, 23 November 07:47Z).
   */
  private outriders(sq: Squad): void {
    const own = Object.getPrototypeOf(sq.u) as LandUnit, t = this.b.t;
    sq.phase = this.squads.get(own.id)?.phase ?? 'rest';
    if (sq.phase === 'gone') return;
    const e = this.threat(own), near = e ? this.b.gap(own, e) : Infinity;
    const ahead = sq.esc !== 'aa' && this.screening(sq, own);
    sq.men.forEach((m, i) => {
      if (!this.stands(sq, m)) return;
      const s = this.escortSpot(sq, i, own, ahead), d = Math.hypot(s[0] - m.x, s[1] - m.y);
      m.aim = sq.esc === 'cars' && e && near < 1200 ? [e.x, e.y] : undefined;
      m.buttoned = (sq.esc === 'cars' && near < 400) || undefined;
      if (d > 5) { m.spot = s; m.slotAt = s; m.pose = 'drive'; m.v = clamp(sq.speed * 1.2 + d * 0.25, 3, 12); m.until = t + 1; }
      else if (m.pose === 'drive' || m.pose === 'reverse') { m.spot = [m.x, m.y]; m.slotAt = s; m.v = 0; m.pose = 'halt'; }
    });
  }

  // ---- Who is in a block ------------------------------------------------------------------------------------------

  private make(u: LandUnit, mech?: { base: number; n: number; carriers: string[]; of: number }, was?: Squad): Squad {
    const men: Man[] = [], veh: Man[] = [];
    const n = mech ? mech.n : Math.max(0, u.figures0);
    const roles = rolesFor(u.kind, u.tray, n, u.team);
    // (armoured infantry: as sections at most, a section to a carrier; their k and their dice from DR.mech.base up)
    const fill = this.fillFor(u, roles.slice(0, n).map((r) => r[0])), tier = mech ? (Math.min(1, fill.tier) as 0 | 1) : fill.tier;
    const B = mech?.base ?? 0;
    const man = (k: number, nn: number, role: Role, team: 0 | 1 | 2): Man => {
      nn += B * 100;
      const jx = (roll(this.seed, u.id, nn, 1) - 0.5) * 6, jy = (roll(this.seed, u.id, nn, 2) - 0.5) * 5;
      return { k: k + B, n: nn, role, team, x: u.x, y: u.y, face: u.face, pose: 'idle', v: 0, spot: [u.x, u.y], cover: 'none', until: 0, slotAt: [u.x, u.y], jx, jy, ...NO_MAN_YET };
    };
    for (let k = 0; k < n; k++) men.push(man(k, k, roles[k][0], roles[k][1]));
    // (self-propelled guns and tank destroyers, looks only: a gun or tank drawn as another model, ml; a self-propelled
    // gun has no crew on foot and no tractor)
    const sp = mech ? [] : this.spgOf(u, n), td = mech ? [] : this.tdOf(u, n);
    let selfPropelled = 0;
    for (let k = 0; k < n; k++) {
      const ml = sp[k] || td[k];
      if (!ml) continue;
      men[k].ml = ml;
      if (sp[k]) { fill.sec[k] = 0; fill.plat[k] = 0; selfPropelled++; }
    }
    // The rest of each model's section, after the key men (so a key man is always first of his k); drawn as platoons, a
    // rifle model's other squads (each on its own leader) and its headquarters after it. Lorried, each group has a lorry.
    // Under the battle's scale (GR3) a key man's section and platoon may be drawn short (fill): their first men only.
    let lor = 0;
    if (tier >= 1) for (let k = 0; k < n; k++) {
      const key = men[k], mot = u.kind === 'mot' && tier === 2;
      if (mot) { key.lor = lor; key.seat = 0; }
      const sec = sectionOf(u.nat, key.role);
      sec.slice(0, fill.sec[k]).forEach(([role, pr, scout], i) => {
        const m = man(k, 1000 + k * 32 + i + 1, role, key.team);
        m.j = i + 1; m.sec = k + B;
        if (pr) m.pr = true;
        if (scout) m.scout = true;
        if (mot) { m.lor = lor; m.seat = i + 1; }
        men.push(m);
      });
      if (fill.sec[k] > 0) key.hasSec = true;
      lor++;
      if (tier < 2 || key.role !== 'rifle' || fill.plat[k] <= 0) continue;
      key.plat = true;
      const P = platoonOf(u.nat), most = fill.plat[k];
      let j = sec.length, x = 0;
      const add = (sub: number, role: Role, seat: number, opts: { pr?: boolean; lead?: boolean } = {}): boolean => {
        if (x >= most) return false;
        const m = man(k, 20000 + k * 128 + x++, role, key.team);
        m.j = ++j; m.sec = k + B; m.sub = sub;
        if (opts.pr) m.pr = true;
        if (opts.lead) m.lead = true;
        if (mot) { m.lor = lor; m.seat = seat; }
        men.push(m);
        return true;
      };
      // The platoon's other squads, each its leader and the same section as the key man's (its scouts in the squad).
      for (let s = 1; s < P.squads && x < most; s++, lor++) {
        add(s, 'rifle', 0, { lead: true });
        sec.forEach(([role, pr], i) => add(s, role, i + 1, { pr }));
      }
      // Its headquarters: its leader and the men with him (a sergeant, the runners).
      if (x < most) {
        add(P.squads, 'rifle', 0, { lead: true });
        for (let i = 1; i < P.hq; i++) add(P.squads, 'rifle', i);
        lor++;
      }
    }
    // Lorried foot's lorries (drawn as sections, one to each section; as platoons, one to each group) and a battery's
    // tractor (one to each gun).
    // (armoured infantry: each section its carrier, of its army's row)
    const towed = n - selfPropelled;
    const lorries = mech ? n : u.kind === 'mot' ? (tier >= 1 ? lor : n >= 4 ? 2 : 1) : u.kind === 'art' && !u.team ? (tier >= 1 ? towed : towed > 0 ? 1 : 0) : 0; // a team's crews carry their weapons
    for (let i = 0; i < lorries; i++) veh.push({ k: 100 + i, n: 100 + i + B * 100, role: 'lorry', team: 0, x: u.x, y: u.y, face: u.face, pose: 'parked', v: 0, spot: [u.x, u.y], cover: 'none', until: 0, slotAt: [u.x, u.y], jx: 0, jy: 0, ...(mech ? { ml: mech.carriers[i % mech.carriers.length] } : {}) });
    const sq: Squad = {
      u, tier, men, veh, fo: null, phase: 'rest', since: 0, nextThink: roll(this.seed, u.id, 3) * 0.5, lastStr: u.str, harm: 0, shelledAt: -99,
      lastX: u.x, lastY: u.y, heading: u.face, speed: 0, vx: 0, vy: 0, pushed: false, track: [], wx: 0, wy: 0, net: 0, trod: 0, jam: 0, down: u.kind !== 'mot' && u.kind !== 'cav', fast: 0, slow: 0, close: false, ran: false, salvoAt: 0, ripple: 0, flank: 0, officerAt: 0, leap: true,
      m0: men.length, lost: 0, ...(mech ? { of: mech.of } : {}),
    };
    // (drawn up again on its way, back(): it goes as it went)
    if (was) for (const k of WAY) (sq as unknown as Record<string, unknown>)[k] = was[k];
    // Drawn up where the battle opens: each man at his place in the line, in the best cover near it.
    this.layStart(sq);
    return sq;
  }

  /**
   * How many of each key man's section (sec) and platoon (plat: its other squads and headquarters, in order) a block
   * draws (GR3; the production lead, 22 November 07:23Z). Unscaled, all the battle's setting draws. Under the scale its
   * key men always (the rules' models), then their sections in squad order, then the rifle models' platoons squad by
   * squad, as many men as fit its men0 over N, counted as the 3D game shows them (menOnScreen): the last group drawn
   * short, so every block draws within a man of its cap where its whole draw would be more. tier: the most any key draws.
   */
  private fillFor(u: LandUnit, keys: Role[]): { tier: 0 | 1 | 2; sec: number[]; plat: number[] } {
    const top: 0 | 1 | 2 = this.platoons ? 2 : this.sections ? 1 : 0;
    const secs = keys.map((r) => (top >= 1 ? sectionOf(u.nat, r).length : 0));
    const P = platoonOf(u.nat);
    const plats = keys.map((r, i) => (top === 2 && r === 'rifle' ? (P.squads - 1) * (1 + secs[i]) + P.hq : 0));
    if (this.scale === null || top === 0) return { tier: top, sec: secs, plat: plats };
    let room = Math.floor(u.men0 / this.scale) - keys.reduce((c, r) => c + menOnScreen(r), 0);
    const take = (most: number): number => { const n = Math.max(0, Math.min(room, most)); room -= n; return n; };
    const sec = secs.map(take), plat = plats.map(take);
    return { tier: plat.some((x) => x > 0) ? 2 : sec.some((x) => x > 0) ? 1 : 0, sec, plat };
  }

  private layStart(sq: Squad): void {
    const u = sq.u;
    sq.phase = this.phaseOf(sq);
    // (never a march column as a battle opens: nothing has moved yet; one drawn up again on its way may be in one, back)
    const files = sq.phase === 'column' && u.kind !== 'arm' && u.kind !== 'art';
    const tpl = files ? 'column' : u.kind === 'arm' || u.kind === 'art' ? 'line' : sq.phase === 'rest' ? 'rest' : 'line';
    for (const m of sq.men) {
      const [a, l] = this.slot(sq, m, tpl);
      const s = toWorld(u, files ? sq.heading : u.face, a, l);
      const best = this.seek(sq, m, s, this.threatDir(sq), sq.men);
      m.x = best.x; m.y = best.y; m.spot = [best.x, best.y]; m.cover = best.kind; m.slotAt = s;
      m.pose = u.kind === 'arm' ? 'halt' : u.kind === 'art' ? 'deployed' : u.kind === 'mot' || u.kind === 'cav' ? (u.kind === 'mot' ? 'mounted' : 'ride') : 'wait';
    }
    sq.veh.forEach((v, i) => {
      const s = toWorld(u, u.face, (i - (sq.veh.length - 1) / 2) * 14, -u.d / 2 - 30);
      v.x = s[0]; v.y = s[1]; v.spot = s; v.slotAt = s; v.pose = 'parked';
    });
    if (this.trunks) this.clearTrunks(sq);
    // Lorried infantry start aboard their lorries, unless their block opens holding its ground: then they are down
    // and in their places already, the lorries parked behind.
    if (u.kind === 'mot') {
      if (sq.phase === 'hold' || sq.phase === 'startline' || sq.phase === 'fight' || sq.phase === 'pinned' || !sq.veh.length) {
        sq.down = true;
        for (const m of sq.men) m.pose = 'wait';
      } else for (const m of sq.men) { const p = this.seat(sq, m); m.x = p[0]; m.y = p[1]; m.spot = p; m.cover = 'none'; }
    }
    // Drawn as sections, no two men on one spot from the first (space): each stands clear of those placed before him.
    if (sq.tier >= 1) {
      const room: Room = new Map(), order = [...sq.men].sort((a, c) => (a.j === undefined ? 0 : 1) - (c.j === undefined ? 0 : 1) || (a.sec ?? a.k) - (c.sec ?? c.k) || (a.j ?? 0) - (c.j ?? 0));
      for (const m of order) {
        if (VEHICLE.has(m.role) || CARRIED.has(m.pose)) continue;
        const p = this.leash(sq, this.clear(room, sq, m, [m.x, m.y]), -4);
        m.x = p[0]; m.y = p[1]; m.spot = p;
        this.bookRoom(room, m, p);
      }
    }
    this.clearAll(sq);
    this.dryAll(sq);
    if (this.digs) this.digStart(sq);
  }

  // ---- Each step ----------------------------------------------------------------------------------------------------

  /** How many of the rules' steps the men are moved on at once (wide), and the step they were last moved at, counted from the battle's start. */
  private stride = 1;
  private movedAt: number;

  /**
   * How far the men are moved on at a time: 1, every step of the rules (a tenth of a battle second, as ever), or 2, every
   * other one, by twice as much. For a big battle watched at a fast speed on a machine whose rules could not keep up with
   * the picture (Battle/LandLivePace.h): the drill and the look at every man are four fifths of the rules' work there.
   * At four times the speed he still sees each man at twice as many places a real second as at normal speed. Looks only:
   * the fight reads nothing of the drill, so who wins, and when, stays the same (Tools/land_live/wide-check.ts).
   */
  wide(stride: number): void {
    const n = stride >= 2 ? 2 : 1;
    if (n === this.stride) return;
    this.stride = n;
    // (each block's track of where it stood is spaced by the step, so it is laid out anew: every other place of it, the
    // newest kept, or one more halfway between each two)
    for (const sq of this.squads.values()) {
      const g = sq.track, to: number[] = [];
      if (n === 2) for (let i = (g.length / 2 - 1) % 2; i < g.length / 2; i += 2) to.push(g[2 * i], g[2 * i + 1]);
      else for (let i = 0; i < g.length; i += 2) {
        if (i) to.push((g[i - 2] + g[i]) / 2, (g[i - 1] + g[i + 1]) / 2);
        to.push(g[i], g[i + 1]);
      }
      sq.track = to;
      sq.trod = 0;
      for (let i = 2; i < to.length; i += 2) sq.trod += Math.hypot(to[i] - to[i - 2], to[i + 1] - to[i - 1]);
    }
  }

  /** Whether the men have been moved on to where the battle now is: not after a step a wide stride leaves out. */
  get upToDate(): boolean { return this.movedAt === Math.round(this.b.t / TICK); }

  step(): void {
    const b = this.b, at = Math.round(b.t / TICK);
    // (at a wide stride only the even steps move the men, and the battle's last and the one it stops at to ask him: what
    // the rules took in between waits in the block's books, as it does within a step)
    if (this.stride > 1 && at % this.stride && !b.over && b.aftermath?.phase !== 'ask') return;
    STEPS = Math.min(this.stride, Math.max(1, at - this.movedAt));
    DT = TICK * STEPS;
    this.movedAt = at;
    try { this.moveOn(); } finally { STEPS = 1; DT = TICK; }
  }

  private moveOn(): void {
    const b = this.b, t = b.t;
    // The battle's last step: the models the rules took in it fall (with their rounds) before every man stands easy.
    // (a man whose killing round is still in flight as the battle ends falls with the rest: dooms, at the last)
    if (b.over) { if (!this.settled) { for (const sq of this.squads.values()) if (!(this.exits && this.leftAtEnd(sq))) this.falls(sq); for (const sq of this.squads.values()) this.dooms(sq, true); this.settle(); } return; }
    let old = 0;
    while (old < this.shots.length && this.shots[old].t < t - DR.rounds.keep) old++;
    if (old) this.shots.splice(0, old);
    if (this.companies.size) this.company();
    this.hullGrid = this.hullsNow();
    if (this.houses && this.hullGrid) this.houses.hulks(this.hulksNow(this.hullGrid));
    if (this.ford) this.deckBook();
    this.footGrid = b.escort && this.hullGrid ? this.footNow() : null;
    this.drawOn();
    // (shells in flight: the men near one duck as it bursts, not as it is fired; HITS-5)
    for (let i = this.bursts.length - 1; i >= 0; i--) if (this.bursts[i][2] <= t + 1e-6) { const [x, y] = this.bursts[i]; this.bursts.splice(i, 1); this.duck(x, y); }
    for (const sq of this.squads.values()) {
      const u = sq.u;
      this.goes(sq);
      // (men whose killing round has reached them fall now, whatever their block is doing: HITS-5)
      this.dooms(sq);
      // (men who leave the field: a block out of the fight takes no more part in the drill; its men leave on their own)
      if (this.exits && this.leaves(sq)) continue;
      this.falls(sq);
      // Stretcher bearers (release 2): the bearers fetch, carry and come home (off the block's drill while they do).
      if (b.bearers && !sq.esc) this.litters(sq);
      // (a block's armoured cars and AA vehicles: their own drive, outriders)
      if (t >= sq.nextThink && sq.esc) { sq.nextThink = t + 0.5; this.outriders(sq); }
      else if (t >= sq.nextThink) {
        sq.nextThink = t + 0.5;
        const lately = this.lately(sq);
        if (this.byBook) this.feel(sq);
        this.think(sq); this.pairs(sq, this.space(sq));
        if (this.digs) this.digIn(sq);
        if (b.escort) this.escort(sq);
        if (sq.screenQ) this.screenRound(sq);
        if (lately) this.keepsTo(sq, lately);
      }
      if (this.tankmind && u.kind === 'arm' && !sq.esc && sq.phase !== 'gone') this.minds(sq);
      if (this.hatches && u.kind === 'arm' && !sq.esc) this.hatchNow(sq);
      if (this.shellwise) this.heeds(sq);
      if (isFoot(u)) this.fronts(sq);
      this.walk(sq);
      if (this.life) this.lowNow(sq);
      this.heights(sq);
      this.fire(sq);
    }
    this.shellKills.clear(); this.byOf.clear(); this.landAt.clear();
    for (const [id, by] of this.hitNow) this.hitLate.set(id, { t, by });
    this.hitNow.clear();
    this.hullsApart(DR.hulls.most * STEPS);
    if (b.escort) this.clearOfVehicles();
    if (t >= this.leadAt) { this.leadAt = t + 0.5; this.pickLeads(); }
  }

  /** What a block has lost and the ground it has made, a step on: what its men go by (its harm, its way, its pace). */
  private goes(sq: Squad): void {
    const u = sq.u;
    // (what is smoothed step by step keeps its time: two steps' share at a wide stride)
    const [calm, felt, held, now] = STEPS === 1 ? [0.95, 0.05, 0.8, 0.2] : [0.9025, 0.0975, 0.64, 0.36];
    // The share of its strength it lost this step, smoothed over about two seconds.
    const lost = Math.max(0, sq.lastStr - u.str) / Math.max(1e-6, u.str0);
    sq.harm = sq.harm * calm + (lost / DT) * felt;
    sq.lastStr = u.str;
    const moved = Math.hypot(u.x - sq.lastX, u.y - sq.lastY);
    // The ground it makes, over about half a second (vx, vy) and over MOUNT.span (wx, wy): one jostled by the block beside
    // it steps on and is pushed back every tenth of a second, and its men ran for its rear, its flank and its front by turns.
    sq.vx = sq.vx * held + ((u.x - sq.lastX) / DT) * now; sq.vy = sq.vy * held + ((u.y - sq.lastY) / DT) * now;
    sq.lastX = u.x; sq.lastY = u.y;
    sq.track.push(u.x, u.y);
    if (sq.track.length > 2) sq.trod += moved;
    if (sq.track.length > 2 * (Math.round(MOUNT.span / DT) + 1)) {
      const [x0, y0, x1, y1] = sq.track; sq.trod = Math.max(0, sq.trod - Math.hypot(x1 - x0, y1 - y0)); sq.track.splice(0, 2);
    }
    const span = (sq.track.length / 2 - 1) * DT;
    sq.wx = span > 0 ? (u.x - sq.track[0]) / span : 0; sq.wy = span > 0 ? (u.y - sq.track[1]) / span : 0;
    sq.net = Math.hypot(sq.wx, sq.wy);
    this.gait(sq, span, moved);
    sq.slow = sq.speed < MOUNT.down || sq.net < MOUNT.down ? sq.slow + DT : 0;
    // Fast: making ground at a lorry's or a horse's pace, and going so now. A moment's check is not a halt: the count of
    // fast seconds wears off then, and is gone once it has stood a second.
    sq.fast = sq.net > MOUNT.up && sq.speed > MOUNT.up ? sq.fast + DT : sq.slow >= 1 ? 0 : Math.max(0, sq.fast - 2 * DT);
  }

  /**
   * A step of the fight that nobody watches (LiveBattle.pass, release 2, row `quickpass`; looks only, as all the drill):
   * the men stay where they are, and only what must not stand still goes on: their blocks' ways and paces, a killing
   * round in the air, a stretcher on its way, the men of a block that has left the fight. back() stands the rest again.
   */
  unseen(): void {
    if (this.b.over) return;
    // (every step of the rules is taken here, however far apart the men were moved on before: Drill.wide)
    this.wide(1);
    this.movedAt = Math.round(this.b.t / TICK);
    if (!this.left) {
      this.left = new Map();
      for (const [key, sq] of this.squads) this.left.set(key, { x: sq.u.x, y: sq.u.y, face: sq.u.face });
    }
    this.hullGrid = null; this.footGrid = null;
    this.drawOn();
    for (const sq of this.squads.values()) {
      this.goes(sq);
      this.dooms(sq);
      if (this.exits && this.leaves(sq)) continue;
      if (sq.carries?.length) {
        for (const c of sq.carries) this.carryStep(sq, c);
        sq.carries = sq.carries.filter((c) => c.front.job === c || c.rear.job === c);
      }
    }
    this.shellKills.clear(); this.byOf.clear(); this.landAt.clear(); this.hitNow.clear();
    this.bursts.length = 0;
  }

  /**
   * The men back after steps nobody watched (unseen): those of a block that has gone on are drawn up afresh where it is
   * now, as it goes now, by what draws them up when the battle opens (make); those of one that has stood stay as they
   * are. The fallen lie where they fell, and a stretcher and its bearers are where they have got to. Whom the block lost
   * meanwhile lies on the field at once, with no round for him now. The steps after this one settle the rest: the
   * picture comes back a few seconds on.
   */
  back(): void {
    const left = this.left, t = this.b.t;
    this.left = null;
    if (!left) return;
    // (a corps from next door that walked on meanwhile)
    for (const u of this.b.units) this.join(u);
    const gone = new Set<Man>();
    for (const [key, was] of left) {
      const sq = this.squads.get(key), u = sq?.u;
      if (!sq || !u) continue;
      sq.nextThink = t + roll(this.seed, u.id, key, 6) * 0.3;
      if (key !== u.id || !live(u) || (Math.hypot(u.x - was.x, u.y - was.y) < BACK.stood && Math.abs(wrap(u.face - was.face)) < BACK.turned)) continue;
      const its = [key, -(key + 1), -(key + 1) - 1e6, -(key + 1) - 2e6, -(key + 1) - 3e6];
      const old = its.map((k) => this.squads.get(k)), h = this.trails.get(key);
      this.digs?.leave(key);
      this.squads.set(key, this.make(u, undefined, sq));
      this.addMech(u, old[1]);
      this.addEscorts(u);
      if (h && this.trails.has(key)) this.trails.set(key, h);
      its.forEach((k, i) => { const now = this.squads.get(k); if (old[i] && now) this.takeUp(old[i], now, gone); if (now) this.rolls(now); });
      this.priMemo.delete(key);
    }
    for (const [k, list] of this.escorts) this.escorts.set(k, list.filter((m) => !gone.has(m)));
    this.tankMemo = { t: -1, at: {} };
    this.layApart();
    // (his round was fired and landed while nobody watched: only a vehicle's is kept, for the hole it left in her)
    const shot = this.shots.length;
    for (const sq of this.squads.values()) if (live(sq.u) || !this.exits) { this.falls(sq); this.dooms(sq, true); }
    this.shots.push(...this.shots.splice(shot).filter((r) => r.fc));
    this.bursts.length = 0;
  }

  /** A block's men drawn up afresh (back) take over from those before them: the fallen, the stretchers and whoever is leaving are as they were, the rest are new. */
  private takeUp(old: Squad, now: Squad, gone: Set<Man>): void {
    const keeps = (m: Man): boolean => m.fell !== undefined || !!m.job || m.lv !== undefined || !!m.light;
    for (const f of ['men', 'veh'] as const) for (let i = 0; i < now[f].length; i++) {
      const m = old[f][i];
      if (!m || m.n !== now[f][i].n) continue;
      if (keeps(m)) now[f][i] = m; else gone.add(m);
    }
    for (const m of old.fo ?? []) gone.add(m);
    now.lost = old.lost; now.lastStr = old.lastStr; now.shelledAt = old.shelledAt;
    now.lying = old.lying; now.dressing = old.dressing; now.carries = old.carries;
    now.brs = old.brs?.map((m) => (keeps(m) ? m : now.men.find((x) => x.n === m.n) ?? m));
    for (const m of now.brs ?? []) m.br = true;
    now.flank = old.flank; now.flankOf = old.flankOf; now.smokeAt = old.smokeAt; now.smokeLeft = old.smokeLeft; now.closeAt = old.closeAt;
    now.nextThink = this.b.t;
    now.memo = undefined;
    // (a section whose first man has fallen joins another, as it had)
    if (now.tier >= 1) for (const m of now.men) if (m.j === undefined && m.fell !== undefined) this.regroup(now, m);
  }

  /**
   * Vehicles drawn up afresh while their block is on its way (back) are on their way with it: its lorries in their file
   * with the men aboard, its tanks under way. Drawn up as a battle opens they stood behind it or at a halt, each took its
   * order in its own moment, and they closed up on the block for the next twenty seconds.
   */
  private rolls(sq: Squad): void {
    const v = sq.speed, u = sq.u;
    if (v <= 0.4 || sq.phase === 'hold' || sq.phase === 'startline') return;
    const way = this.bearing(sq), under = (m: Man): void => { m.pose = 'drive'; m.face = way; m.v = v; m.went = v; };
    if (u.kind === 'arm') {
      if (!this.tankmind) return;
      for (const m of sq.men) if (m.role === 'tank' && m.fell === undefined && !m.tm && this.stands(sq, m)) {
        under(m); m.way = v; m.tm = this.mindOf(sq, m, this.b.t);
        const s = this.tankPlace(sq, m);
        m.x = s[0]; m.y = s[1]; m.spot = s; m.slotAt = s; m.cover = 'none';
      }
      if (this.trunks) this.clearTrunks(sq);
      this.clearAll(sq);
      this.dryAll(sq);
      return;
    }
    if (u.kind !== 'mot' || sq.down || !sq.veh.length || sq.men.some((m) => m.fell === undefined && !m.job && m.pose !== 'mounted')) return;
    sq.veh.forEach((c, i) => {
      const s = toWorld(u, way, 0, u.d / 2 - 8 - i * 18);
      under(c); c.x = s[0]; c.y = s[1]; c.spot = s; c.slotAt = s; c.cover = 'none';
      if (this.b.trucks) c.roadF = way;
    });
    if (this.trunks) this.clearTrunks(sq);
    this.clearAll(sq);
    this.dryAll(sq);
    for (const m of sq.men) if (m.pose === 'mounted' && m.fell === undefined) { const p = this.seat(sq, m); m.x = p[0]; m.y = p[1]; m.spot = p; }
  }

  /**
   * The squad leading each side's assault, for the platoon cam (release 2): of the side's foot squads still standing,
   * those in the assault (on the move now, or within LEAD_RUSH seconds: a squad rushes, drops and fires, and rushes
   * again on its turn), the one nearest the enemy; where none is, the foot squad nearest the enemy. The camera is not
   * thrown from squad to squad: the one leading keeps the lead while it stands and is still in the assault (or none
   * is), unless another is LEAD_BY metres nearer the enemy. Looks only: nothing in the battle reads it.
   */
  private pickLeads(): void {
    const LEAD_BY = 25, LEAD_RUSH = 15, t = this.b.t;
    const live_ = [...this.squads.values()].filter((sq) => live(sq.u));
    for (const side of ['att', 'def'] as Side[]) {
      const foes = live_.filter((sq) => sq.u.side !== side && !sq.u.hid);
      const near = (x: number, y: number): number => foes.reduce((d, f) => Math.min(d, Math.hypot(f.u.x - x, f.u.y - y)), Infinity);
      type Cand = { id: number; g: number; d: number; on: boolean };
      const cands: Cand[] = [];
      for (const sq of live_) {
        if (sq.u.side !== side || sq.u.kind === 'arm' || sq.u.kind === 'art' || sq.u.kind === 'fort') continue;
        const groups = new Map<number, { x: number; y: number; n: number; moving: boolean }>();
        for (const m of sq.men) {
          if (!this.stands(sq, m) || m.role === 'holder') continue;
          const key = grp(m), e = groups.get(key) ?? { x: 0, y: 0, n: 0, moving: false };
          e.x += m.x; e.y += m.y; e.n++;
          if (this.byBook ? m.el === 2 : MOVING.has(m.pose)) e.moving = true;
          groups.set(key, e);
        }
        for (const [g, e] of groups) {
          const key = `${sq.u.id}:${g}`;
          if (e.moving) this.rushed.set(key, t);
          const at = this.rushed.get(key);
          cands.push({ id: sq.u.id, g, d: foes.length ? near(e.x / e.n, e.y / e.n) : 0, on: at !== undefined && t - at <= LEAD_RUSH });
        }
      }
      if (!cands.length) { this.leads.delete(side); continue; }
      const pool = cands.some((c) => c.on) ? cands.filter((c) => c.on) : cands;
      const best = pool.reduce((a, c) => (c.d < a.d ? c : a));
      const was = this.leads.get(side), cur = was && pool.find((c) => c.id === was[0] && c.g === was[1]);
      this.leads.set(side, cur && best.d > cur.d - LEAD_BY ? was! : [best.id, best.g]);
    }
  }

  // ---- Men who leave the field are seen leaving (Drill.exits) ----
  //
  // Brian, 25 November 2026, 17:11Z: "some soldiers freeze and then disapear". The rules take a block out of the fight
  // once it has fled off the field ('gone') or fallen back to its out line ('withdrawn'), often far inside the field.
  // With the switch on, its men no longer leave view() all in that step: each man who stood the step before leaves on
  // his own, getting up and turning in his own moment, going at his own pace with a drift of his own (Brian, 13:40Z: "i
  // dont want all the soldiers of a squad doing the exact same thing at the same time"), and each is taken off the list
  // once DR.exits.past metres beyond his own edge, or DR.exits.cap battle seconds after his block left. A leaving man
  // fires at nothing, nothing fires at him, and no other block's drill reads him. Looks only: the drill's own dice
  // (salts 421 to 439), and none of this runs while the switch is off.

  /** Each block's figures at the drill's last step while it fought, and the battle time each block left the fight. */
  private readonly leftFig = new Map<Squad, number>();
  private readonly leftAt = new Map<Squad, number>();

  /** A man leaving the field, still on the list. */
  private leavingNow(m: Man): boolean { return this.exits && m.lv !== undefined && !m.lvOut; }

  /** Whether any man of a block (its own, its armoured infantry's, its escorts') is leaving and still on the list. */
  private leavingIn(id: number): boolean {
    for (const sq of this.squads.values()) {
      if (sq.u.id !== id && sq.of !== id) continue;
      if ([...sq.men, ...sq.veh, ...(sq.fo ?? [])].some((m) => this.leavingNow(m))) return true;
    }
    return false;
  }

  /**
   * Each step, before a block's drill: false for a block still in the fight (its figures noted); for one that has left
   * it, its men are named leaving the step it leaves, they go on a step, and true (no more drill of its own: it neither
   * thinks, walks nor fires, and its men do not fall).
   */
  private leaves(sq: Squad): boolean {
    if (live(sq.u)) { this.leftFig.set(sq, sq.u.figures); return false; }
    if (!this.leftAt.has(sq)) this.leaveNow(sq);
    // (stretcher bearers: a carry under way goes on; a bearer home from it leaves after his block)
    if (this.b.bearers && !sq.esc) {
      this.litters(sq);
      if (this.leftFig.has(sq)) for (const m of sq.men) if (m.br && m.fell === undefined && !m.job && m.lv === undefined) this.leaveOne(sq, m);
    }
    // (vehicles first: the men aboard sit in them as they go)
    for (const m of [...sq.veh, ...sq.men, ...(sq.fo ?? [])]) if (m.lv !== undefined && !m.lvOut) this.leaveStep(sq, m);
    return true;
  }

  /** The battle's last step: a block that left the fight in it has its men named leaving too, and none of them falls. */
  private leftAtEnd(sq: Squad): boolean {
    if (live(sq.u)) return false;
    if (!this.leftAt.has(sq)) this.leaveNow(sq);
    return true;
  }

  /**
   * The step a block leaves the fight: every man who stood the step before (a key man while the rules kept his model,
   * the rest of a section not fallen), its vehicles and its spotters are named leaving. A bearer on a carry goes on
   * with it. A block the drill never saw fighting has nobody to name. A key man a shell took in this very step (the
   * rules struck his model before they took the block out of the fight) is not named: he falls where he stands, as the
   * round booked for him says, and never gets up and walks off. The men who keep by a weapon are named after the rest,
   * so each finds his weapon already on its way (leaveOne).
   */
  private leaveNow(sq: Squad): void {
    this.leftAt.set(sq, this.b.t);
    const was = this.leftFig.get(sq);
    if (was === undefined) return;
    for (const pr of [false, true]) for (const m of sq.men) {
      // (one whose killing round is in flight falls as it lands, not walks off: dooms)
      if (!!m.pr !== pr || m.fell !== undefined || m.job || m.doom !== undefined || !(m.j !== undefined || m.k < was)) continue;
      if (m.j === undefined && this.shellKills.has(sq.u.id + ':' + m.k)) this.leaveHit(sq, m);
      else this.leaveOne(sq, m);
    }
    for (const m of sq.veh) if (m.fell === undefined) this.leaveOne(sq, m);
    for (const m of sq.fo ?? []) this.leaveOne(sq, m);
  }

  /** A key man a shell took in the step his block left the fight: he falls where he stands (as falls() lays a man down). */
  private leaveHit(sq: Squad, m: Man): void {
    const u = sq.u;
    m.fell = this.b.t; m.v = 0; m.aim = undefined; m.hidden = undefined; m.pose = 'down'; m.spot = [m.x, m.y];
    sq.memo = undefined;
    if (m.role === 'tank' && !sq.esc) {
      const nth = sq.men.filter((x) => x.role === 'tank' && x.fell !== undefined && x !== m).length;
      const w = this.b.wrecks.filter((z) => z.unit === u.id)[nth];
      if (w) this.wreckAt.set(w.id, [m.x, m.y]);
    }
  }

  /**
   * One man named leaving: no aim, no cover, nobody's escort or helper, out of any firing pose; his way, his own drift,
   * his own moment to get up and go (a routing man, a vehicle or a rider already on the move goes on at once; a man on
   * foot already on the move keeps going as he was till his moment, and only then breaks into his own run: nobody is
   * stopped dead), his own pace and his gait. A man on foot runs (one routing keeps his gait, else flees); vehicles
   * drive, a towed gun behind her tractor, at their block's pace (3 m a battle second at least); riders ride.
   * A support team's weapon is carried off at a run (fleeing, in a rout) at its own pace (DR.exits.carry, spread over
   * its team's weapons: inTeam), never walked at a run's pace; one that stood set up is first taken down, kneeling at it, over its own
   * DR.exits.down (in a rout it is snatched up within DR.exits.rise). The men who serve one weapon (servesOf) go with it
   * as one crew: its drift, its pace and its gait, and its moment with a moment of his own behind it, each keeping the
   * place by it he had, so the weapon never ends up far ahead of its crew (the weapon man's own dice: a towed gun's,
   * which waits for her tractor, as a man on foot's). Different crews, and the riflemen round them, each go at their
   * own moment and pace (Brian, 13:40Z: "I want them to work together and look real as individuals apart of a squad").
   */
  private leaveOne(sq: Squad, m: Man): void {
    const u = sq.u, t = this.b.t, E = DR.exits, routed = u.state === 'gone', veh = VEHICLE.has(m.role), rides = CARRIED.has(m.pose);
    const moving = MOVING.has(m.pose) && m.v > 0, r = (salt: number): number => roll(this.seed, u.id, m.n, salt);
    m.lv = t; m.aim = undefined; m.hidden = undefined; m.cover = 'none'; m.esc = undefined; m.aid = undefined; m.rapid = undefined; m.burst = undefined; m.coax = undefined;
    // (his edge: his own side's, the way a routing block runs too)
    m.lvDir = u.side === 'att' ? -1 : 1;
    m.lvA = (r(424) - 0.5) * 0.5;
    m.lvGo = moving && (routed || veh || rides) ? t : t + E.rise * r(422);
    if (veh || rides) m.lvV = clamp(Math.max(3, sq.speed) * (0.9 + 0.2 * r(425)), 3, m.role === 'tank' ? tankTop(sq) : rides ? 14 : 16);
    else if (CREWED.has(m.role)) m.lvV = E.carry[0] + (E.carry[1] - E.carry[0]) * this.inTeam(sq, m, r(426));
    else m.lvV = E.pace[0] + (E.pace[1] - E.pace[0]) * r(423) + (routed ? 1 : 0);
    m.lvP = m.role === 'tank' || m.role === 'lorry' ? 'drive' : m.role === 'gun' ? 'towed' : rides ? m.pose
      : CREWED.has(m.role) ? (routed ? 'flee' : m.lvV > 2.5 ? 'run' : 'walk') : routed ? (moving && (m.pose === 'flee' || m.pose === 'run' || m.pose === 'advance') ? m.pose : 'flee') : 'run';
    // (a support team's weapon set up: taken down first, kneeling at it; in a rout, snatched up)
    const down = CREWED.has(m.role) && !moving && !rides;
    if (down && !routed) m.lvGo = t + E.down[0] + (E.down[1] - E.down[0]) * r(427);
    // (one who serves a weapon: with it, as one crew)
    const w = veh || rides ? undefined : this.servesOf(sq, m);
    if (w) {
      const g = w.role === 'gun', rw = (salt: number): number => roll(this.seed, u.id, w.n, salt);
      const wMoving = MOVING.has(w.pose) && w.v > 0;
      m.lvA = g ? (rw(424) - 0.5) * 0.5 : w.lvA!;
      m.lvGo = (g ? (wMoving && routed ? t : t + E.rise * rw(422)) : w.lvGo!) + E.lag * r(422);
      if (g) m.lvV = E.pace[0] + (E.pace[1] - E.pace[0]) * this.inTeam(sq, w, rw(423)) + (routed ? 1 : 0);
      else { m.lvV = w.lvV!; m.lvP = w.lvP!; }
    }
    // (one whose weapon stands till its moment, being taken down or about to be snatched up, stops at his place by it and
    // kneels there till he goes with it, even if he was on the move: he never walks on alone while it is taken down)
    const kneel = !!w && w.role !== 'gun' && w.v === 0 && w.lvGo! > t;
    // Till he goes: out of any firing pose, standing (a support team's weapon set down) where he was not on the move, as he
    // was otherwise (on the move, he goes on as he was).
    const still: Partial<Record<Pose, Pose>> = { fire_stand: 'idle', fire_kneel: 'wait', fire_prone: 'hide', lmg_burst: 'hide', throw_grenade: 'idle', fire: m.role === 'tank' ? 'halt' : m.role === 'gun' ? 'deployed' : 'wait' };
    if (m.lvGo > t && (!moving || kneel)) { m.v = 0; m.pose = down || (kneel && moving) ? 'wait' : still[m.pose] ?? (MOVING.has(m.pose) ? (veh ? (m.role === 'lorry' ? 'parked' : 'halt') : CREWED.has(m.role) ? 'wait' : 'idle') : m.pose); }
    else m.pose = still[m.pose] ?? m.pose;
  }

  /**
   * A weapon's own roll x (0 to 1) spread over its block's weapons of its kind that stood the step before (by their
   * place, k): the first in the lower share of the span, the last in the upper, so no two crews of one team or battery
   * leave at one pace, and each still its own within its share.
   */
  private inTeam(sq: Squad, w: Man, x: number): number {
    const was = this.leftFig.get(sq) ?? Infinity;
    const ws = sq.men.filter((y) => y.j === undefined && y.role === w.role && !y.ml && y.k < was && (y.fell === undefined || y === w));
    const i = ws.indexOf(w);
    return i < 0 ? x : (i + x) / ws.length;
  }

  /**
   * The weapon a man who keeps by one serves (a loader his machine gun, launcher or tube; a gun's crew their gun), where
   * it was named leaving in this same step and goes on foot or on its own wheels (not aboard); else none. An officer's
   * runners and a holder's two are no weapon's crew.
   */
  private servesOf(sq: Squad, m: Man): Man | undefined {
    const want = m.pr && (m.role === 'loader' || m.role === 'crew') ? LEADS[m.role] : undefined;
    if (!want) return undefined;
    const s = m.sec ?? m.k;
    const w = sq.men.find((x) => x !== m && x.j === undefined && x.k === s && !m.sub && want.includes(x.role))
      ?? sq.men.find((x) => x !== m && !x.pr && grp(x) === grp(m) && want.includes(x.role));
    return w && w.lv === this.b.t && w.fell === undefined && !(w.role === 'gun' && w.ml) && !CARRIED.has(w.pose) ? w : undefined;
  }

  /**
   * A leaving man's step: aboard, in his seat in his lorry wherever she goes (off the list with her); a towed gun stands
   * till her tractor has come for her, then follows on her hitch (off the list with it); else he turns toward his way
   * as fast as he can turn and, once his moment has come (or while he is still on the move as he was), goes on along it
   * at his pace, keeping a little way on while he turns (no one goes backward, crabs or turns on the spot; his x kept on
   * the field, his y not). A tractor with a gun to fetch heads for her first. Off the list once past his edge, or at the
   * cap.
   */
  private leaveStep(sq: Squad, m: Man): void {
    const f = this.b.field, t = this.b.t, x0 = m.x, y0 = m.y, veh = VEHICLE.has(m.role);
    // Off the list once he was past his edge at his last step (so every man is seen leaving at least once), or at the cap.
    if (m.lv! < t && ((m.lvDir! > 0 ? y0 - f.h : -y0) >= DR.exits.past || t - (this.leftAt.get(sq) ?? t) >= DR.exits.cap)) m.lvOut = true;
    const tow = m.role === 'gun' && !m.ml ? this.tractorOf(sq, m) : undefined;
    if (m.pose === 'mounted' && (sq.u.kind === 'mot' || m.role === 'crew') && sq.veh.length && !m.off) {
      const lorry = this.lorryOf(sq, m), p = this.seat(sq, m);
      if (lorry.lvOut) m.lvOut = true;
      m.x = p[0]; m.y = p[1]; m.face = lorry.face; m.v = lorry.v;
    } else if (tow) {
      // (one already on the move closes on her hitch behind her tractor, as the drill draws a battery on the move; one
      // standing waits for her tractor to come for her; on the hitch she is drawn on a 6 m bar behind it, never jumping)
      const [fx, fy] = fwd(tow.face), hx = tow.x - fx * 6, hy = tow.y - fy * 6, d = Math.hypot(tow.x - m.x, tow.y - m.y);
      if (!m.lvHk && m.pose === 'towed' && tow.lv !== undefined) {
        const e = Math.hypot(hx - m.x, hy - m.y), s = (Math.max(m.v, m.lvV!) + 1.5) * DT;
        if (e <= s) { m.x = hx; m.y = hy; m.lvHk = true; } else { m.face = bearing(m.x, m.y, hx, hy); m.x += ((hx - m.x) / e) * s; m.y += ((hy - m.y) / e) * s; }
      } else if (!m.lvHk && d <= 8 && tow.lv !== undefined) m.lvHk = true;
      if (m.lvHk) {
        if (tow.lvOut) m.lvOut = true;
        const e = Math.hypot(tow.x - m.x, tow.y - m.y);
        if (e > 0.5) { m.x = tow.x - ((tow.x - m.x) / e) * 6; m.y = tow.y - ((tow.y - m.y) / e) * 6; m.face = bearing(m.x, m.y, tow.x, tow.y); }
        m.v = tow.v; m.pose = 'towed';
      } else if (m.pose !== 'towed' || tow.lv === undefined) { m.v = 0; m.pose = 'deployed'; }
    } else {
      const gun = veh && m.role === 'lorry' ? this.toFetch(sq, m) : undefined;
      const river = veh && this.ford ? this.leaveVia(sq, m, gun) : null;
      // (in line for a bridge and up to her place, or by a river no bridge leads over: she stands, and faces as she did)
      const halt = river !== null && Math.hypot(river[0] - m.x, river[1] - m.y) < 0.05;
      let want = halt ? m.face : river ? bearing(m.x, m.y, river[0], river[1]) : gun ? bearing(m.x, m.y, gun.x, gun.y) : (m.lvDir! > 0 ? 0 : Math.PI) + m.lvA!;
      // (and round the houses on the way there, and round the big trees to the next of their corners; on a bridge she goes
      // straight on, and up to her place in line for one she stands: roundTo, wind)
      if (!m.deck && !halt && (this.houses || (veh && this.trunks))) {
        const on = (d: number): [number, number] => [m.x + Math.sin(want) * d, m.y + Math.cos(want) * d];
        let to: [number, number] | undefined = river ?? (gun ? [gun.x, gun.y] : undefined);
        if (this.houses) { const [hx, hy] = to ?? on(60), h = this.roundTo(m, hx, hy, true); if (h) { to = h; want = bearing(m.x, m.y, h[0], h[1]); } }
        const p = veh && this.trunks ? this.wind(sq, m, to ?? on(DR.trunks.look)) : null;
        if (p) want = bearing(m.x, m.y, p[0], p[1]);
      }
      const rate = (m.role === 'tank' ? TURN.tank : veh ? TURN.wheels : m.pose === 'ride' ? TURN.ride : TURN.foot) * DT;
      m.face = turnTo(m.face, want, rate);
      const go = t >= m.lvGo!;
      if (go) { m.pose = m.lvP!; m.v = m.lvV!; }
      if (go || (MOVING.has(m.pose) && m.v > 0)) {
        if (m.deck) m.v = Math.max(m.v, DR.ways.deck.pace);
        const c = Math.cos(wrap(want - m.face)), s = halt ? 0 : m.v * DT * Math.max(c, 0.15);
        m.x = clamp(m.x + Math.sin(m.face) * s, 1, f.w - 1); m.y += Math.cos(m.face) * s;
      } else m.v = 0;
    }
    if (veh && this.trunks) this.offTrunks(sq, m, x0, y0);
    m.spot = [m.x, m.y]; m.slotAt = [m.x, m.y];
    m.went = Math.hypot(m.x - x0, m.y - y0) / DT;
  }

  /** A leaving vehicle's next point where the river lies between her and her edge (or the gun she goes to fetch): fordVia. */
  private leaveVia(sq: Squad, m: Man, gun: Man | undefined): [number, number] | null {
    const f = this.b.field;
    if (!m.lvTo) { const y = m.lvDir! > 0 ? f.h - 2 : 2; m.lvTo = [clamp(m.x + Math.abs(y - m.y) * Math.tan(m.lvA!) * m.lvDir!, 2, f.w - 2), y]; }
    return this.fordVia(sq, m, gun ? [gun.x, gun.y] : m.lvTo, () => null);
  }

  /**
   * Where a man of a block in the fight may step (walk): on the field, 1 m short of its edges; a man still beyond an
   * edge (a rout carried him past it, then his block rallied) no further out than he is, so he walks back onto it.
   */
  private leftEdge(m: Man): [number, number] {
    const h = this.b.field.h;
    return [Math.min(1, m.y), Math.max(h - 1, m.y)];
  }

  /**
   * The block a battery or a support team takes to fire at (guns, teams: the player's aim, else what it fights): never
   * one that has left the fight, for its men are drawn leaving and nothing fires at a leaving man. A player's fire order
   * on a block outlives that block's going, and the rules then strike what the block fights (targetOf, engaged): so it
   * takes that, where it is still in the fight, else none.
   */
  private stillIn(e: LandUnit | null, u: LandUnit): LandUnit | null {
    if (!this.exits || !e || live(e)) return e;
    const f = u.engaged !== undefined ? this.b.unit(u.engaged) : undefined;
    return f && f !== e && live(f) ? f : null;
  }

  /** A field gun's tractor, where every towed gun of the battery has her own (one gun to each); else none, and she drives herself. */
  private tractorOf(sq: Squad, g: Man): Man | undefined {
    const towed = sq.men.filter((x) => x.role === 'gun' && !x.ml && x.j === undefined);
    return sq.veh.length >= towed.length ? sq.veh[this.lorryIx(sq, g)] : undefined;
  }

  /** The leaving gun a battery's tractor has still to fetch (not yet hitched), if any. */
  private toFetch(sq: Squad, v: Man): Man | undefined {
    return sq.men.find((g) => g.role === 'gun' && !g.ml && g.lv !== undefined && !g.lvHk && !g.lvOut && g.pose === 'deployed' && this.tractorOf(sq, g) === v);
  }

  /** At the battle's end, a man still leaving stops in a still pose: kneeling, or crouched if his block fled; tanks (and a self-propelled gun) halt, guns stand, lorries park; riders and men aboard as they are. */
  private leftRest(sq: Squad, m: Man): Pose {
    if (m.role === 'tank' || (m.role === 'gun' && m.ml)) return 'halt';
    if (m.role === 'gun') return 'deployed';
    if (m.role === 'lorry') return 'parked';
    if (CARRIED.has(m.pose)) return m.pose;
    return sq.u.state === 'gone' ? 'cower' : 'wait';
  }

  /**
   * The battle is over: every man stops where he is. The winners stand easy, the beaten keep their heads down, and those
   * who ran crouch where they got to; tanks halt, guns stand, lorries park.
   */
  private settle(): void {
    this.settled = true;
    const won = this.b.over?.winner;
    for (const sq of this.squads.values()) {
      const u = sq.u;
      // Stretcher bearers (release 2): a stretcher on the way is set down where it is.
      for (const c of sq.carries ?? []) if (c.stage === 'carry') c.man.pose = 'wounded';
      for (const m of [...sq.men, ...sq.veh, ...(sq.fo ?? [])]) {
        if (m.fell !== undefined) continue;
        m.v = 0; m.went = 0; m.spot = [m.x, m.y]; m.aim = undefined; m.hidden = undefined;
        m.pose = m.role === 'tank' ? 'halt' : m.role === 'gun' || CREWED.has(m.role) ? 'deployed' : m.role === 'lorry' ? 'parked' : m.role === 'holder' ? (m.pose === 'ride' ? 'ride' : 'horses')
          : m.pose === 'mounted' || m.pose === 'ride' ? m.pose : sq.phase === 'flee' ? 'cower' : u.side === won ? (m.k % 3 ? 'idle' : 'wait') : 'wait';
        if (this.exits && m.lv !== undefined) m.pose = this.leftRest(sq, m);
      }
    }
  }

  /**
   * A shell burst at a point (sim.ts shell): men of every block near it duck. Where it cost a model, its round is fired
   * now and the burst is when it lands (HITS-5): returned, for the shell's own time (sim.ts shell); the men duck then.
   */
  shelled(x: number, y: number, by?: number, on?: number, k?: number): number | undefined {
    // The round that cost that model: fired by the striker's gun or tank nearest him (fire no other round for it).
    if (on === undefined || k === undefined) { this.duck(x, y); return undefined; }
    this.shellKills.add(on + ':' + k);
    const vq = this.squads.get(on), v = vq?.men.find((x) => x.k === k);
    let lands: number | undefined;
    if (vq && v && !(this.exits && v.lv !== undefined)) lands = this.killRound(by !== undefined ? this.b.unit(by) : undefined, vq, v, [x, y]);
    if (lands !== undefined) this.landAt.set(on + ':' + k, lands);
    if (lands !== undefined && lands > this.b.t + 1e-6) { this.bursts.push([x, y, lands]); if (this.shellwise && by !== undefined) this.hears(this.b.unit(by), x, y, lands); }
    else this.duck(x, y);
    // (shell blasts: the men of his block the rules take next fall to this burst too, if they stand near it; thin)
    if (vq && this.b.blast) vq.anchor = { x, y, t: this.b.t, l: lands };
    return lands;
  }

  /**
   * A model the rules took with no striker on the field (the air's bombs and guns): no round of the field's for him,
   * but the strafing run's (HITS-7): a round of the planes' guns, from no man on the field, striking him where he is.
   */
  fromAir(on: number, k: number): void {
    this.shellKills.add(on + ':' + k);
    const vq = this.squads.get(on), v = vq?.men.find((x) => x.k === k);
    if (vq && v && v.fell === undefined && !(this.exits && v.lv !== undefined)) this.airRound(vq, v);
  }
  /** A model the rules took to a block's small arms (no shell): his round comes from that block (falls). */
  struckBy(by: number, on: number, k: number): void { this.byOf.set(on + ':' + k, by); }
  /** The rules struck block `on` this step (sim.ts suffer), each striker what it did: its men fall to that fire (thin). */
  blows(on: number, from: [LandUnit, number][]): void {
    let m = this.hitNow.get(on);
    if (!m) this.hitNow.set(on, (m = new Map()));
    let o = this.owing.get(on);
    if (!o) this.owing.set(on, (o = new Map()));
    for (const [u, d] of from) if (d > 0) { m.set(u.id, (m.get(u.id) ?? 0) + d); o.set(u.id, (o.get(u.id) ?? 0) + d); }
  }
  /** The planes struck block `on` this step (sim.ts airHarm): its men fall to the strafing run (thin, HITS-7). */
  airStruck(on: number, d: number): void {
    let m = this.hitNow.get(on);
    if (!m) this.hitNow.set(on, (m = new Map()));
    m.set(AIR, (m.get(AIR) ?? 0) + d);
    let o = this.owing.get(on);
    if (!o) this.owing.set(on, (o = new Map()));
    if (d > 0) o.set(AIR, (o.get(AIR) ?? 0) + d);
  }

  /** A round of the planes' guns that took a man (HITS-7): no shooter on the field, striking him where he stands, now. */
  private airRound(vq: Squad, v: Man): void {
    const t = Math.round(this.b.t * 10) / 10;
    const r: Round = { t, l: t, w: 'mg', on: vq.u.id, ok: v.k, x: Math.round(v.x * 10) / 10, y: Math.round(v.y * 10) / 10, r: 'kill' };
    if (v.j !== undefined) r.oj = v.j;
    if (VEHICLE.has(v.role)) {
      const [a, h] = this.spotOn(v, vq.u.id, v.n, Math.round(this.b.t * 10), 9);
      if (v.role === 'tank') r.fate = fateOf(vq.esc ? null : this.b.vehicle(vq.u), 'side', roll(this.seed, vq.u.id, v.n, 96), roll(this.seed, vq.u.id, v.n, 95));
      this.book({ ...r, fc: 'top', u: a, h }, v, 'hole');
    } else this.book(r);
  }

  /**
   * Men whose killing round has reached them fall (HITS-5): the rules took them when it was fired. At the battle's end
   * (all) every one still waiting for his falls as it ends.
   */
  private dooms(sq: Squad, all = false): void {
    const t = this.b.t;
    for (const m of sq.men) if (m.doom !== undefined && m.fell === undefined && (all || t >= m.doom - 1e-6)) {
      // (he falls where his round lands: led there through its flight, doomTo; put on it where his block's drill took him
      // a step or two off it meanwhile, never further)
      const at = m.doomAt;
      if (at && Math.hypot(at[0] - m.x, at[1] - m.y) <= DOOM_SNAP) { m.x = at[0]; m.y = at[1]; }
      m.doom = undefined; m.doomAt = undefined;
      this.fallNow(sq, m);
    }
  }

  /** A man falls where he stands, now (his round already booked): down, a comrade to him, his section regrouped where he led it. */
  private fallNow(sq: Squad, m: Man): void {
    m.fell = this.b.t; m.v = 0; m.aim = undefined; m.hidden = undefined; m.doom = undefined; m.doomAt = undefined;
    sq.memo = undefined;
    m.pose = 'down';
    m.spot = [m.x, m.y];
    if (this.b.bearers && !sq.esc) this.hurt(sq, m);
    else this.lies(sq, m);
    this.aid(sq, m);
    if (m.j === undefined && sq.tier >= 1) this.regroup(sq, m);
  }

  /** Men of every block near a burst duck. */
  private duck(x: number, y: number): void {
    for (const sq of this.squads.values()) if (Math.hypot(sq.u.x - x, sq.u.y - y) < Math.max(sq.u.w, sq.u.d) / 2 + 40) {
      sq.shelledAt = this.b.t;
      // (hatches: a burst by a tank sends her commander down)
      if (this.hatches && sq.u.kind === 'arm' && !sq.esc) for (const m of sq.men) if (m.role === 'tank' && m.fell === undefined && Math.hypot(m.x - x, m.y - y) < DR.hatch.burst) this.alarm(sq, m, this.b.t);
    }
  }

  // ---- Veterans hear it coming (Drill.shellwise) ----
  /**
   * A shell of block `by` on its way, to land at (x, y) at battle time l. False where nobody would hear it come: not a gun
   * block's, or one firing from close (DR.shellwise, as ruled). Else each man on foot near that place, up and in the
   * open, is given his own moment to go flat by his block's experience now (LandBattle.xpNow), before it lands or after.
   */
  private hears(by: LandUnit | undefined, x: number, y: number, l: number): boolean {
    const W = DR.shellwise, t = this.b.t;
    if (!by || by.kind !== 'art' || by.team || Math.hypot(by.x - x, by.y - y) <= LAND.guns.closeAt) return false;
    for (const sq of this.squads.values()) {
      const u = sq.u;
      if (!AFOOT.has(u.kind) || u.team || sq.esc || !live(u) || sq.phase === 'flee' || Math.hypot(u.x - x, u.y - y) >= Math.max(u.w, u.d) / 2 + W.near) continue;
      const g = clamp(this.b.xpNow(u) / W.full, 0, 1), z = Math.round(l * 10);
      for (const m of sq.men) {
        if (m.fell !== undefined || m.doom !== undefined || m.job || m.role === 'holder' || VEHICLE.has(m.role)) continue;
        const [mx, my] = this.ahead(m, l - t);
        if (Math.hypot(mx - x, my - y) > W.near) continue;
        const stay = (W.for[0] + (W.for[1] - W.for[0]) * roll(this.seed, u.id, m.n, z, 512)) * (W.raw + (W.vet - W.raw) * g), h = m.hug;
        // (down already as it comes: he stays down for it too, up to 'most' in all; just up again, he goes on)
        if (h && t < h[2]) { if (l > h[1]) h[2] = Math.max(h[2], Math.min(l + stay, h[1] + W.most)); continue; }
        if (h && t < h[2] + W.again) continue;
        const own = l + W.moment[0] + (W.moment[1] - W.moment[0]) * g + W.own * (2 * roll(this.seed, u.id, m.n, z, 511) - 1);
        const down = Math.max(own, l - W.warn, t);
        m.hug = [Math.min(down, l), down, Math.max(down, l) + stay];
      }
    }
    return true;
  }

  /**
   * A round bursts near men on foot, their own side's too: each throws himself down at his own moment just after it
   * (FLINCH), longer the nearer it was and the greener he is, then goes on. He runs on till then; one lying, in a
   * house, or whose block has gone on without him, does nothing (heeds), and one in a trench ducks below its edge. Looks only: the rules' losses are the rules' own.
   */
  private flinch(r: Round): void {
    const W = FLINCH, R = W.reach[r.w], t = this.b.t, l = r.l;
    if (!R) return;
    for (const sq of this.squads.values()) {
      const u = sq.u;
      if (!AFOOT.has(u.kind) || u.team || sq.esc || !live(u) || sq.phase === 'flee' || Math.hypot(u.x - r.x, u.y - r.y) >= Math.max(u.w, u.d) / 2 + 130) continue;
      const g = clamp(this.b.xpNow(u) / DR.shellwise.full, 0, 1), z = Math.round(l * 10);
      for (const m of sq.men) {
        if (m.fell !== undefined || m.doom !== undefined || m.job || m.role === 'holder' || VEHICLE.has(m.role)) continue;
        const [mx, my] = this.ahead(m, l - t), d = Math.hypot(mx - r.x, my - r.y);
        if (d > R || (d > R / 2 && roll(this.seed, u.id, m.n, z, 981) > 1 - (1 - W.far) * ((d / R) * 2 - 1))) continue;
        const near = clamp(1 - d / R + 0.5 * (roll(this.seed, u.id, m.n, z, 982) - 0.5), 0, 1);
        const stay = (W.stay[0] + (W.stay[1] - W.stay[0]) * near) * (W.raw + (W.vet - W.raw) * g);
        const wait = W.moment[0] + (W.moment[1] - W.moment[0]) * roll(this.seed, u.id, m.n, z, 983), down = l + wait, h = m.hug;
        if (m.dig !== undefined && m.cover === 'works') { // (in a trench he is below its edge sooner, and up again sooner)
          const d0 = l + W.trench[0] * wait;
          if (!h || t >= h[2] + W.trench[2]) m.hug = [d0, d0, d0 + W.trench[1] * stay];
          continue;
        }
        // (down already, or about to be: he stays down for this one as well, up to W.most)
        if (h && t < h[2]) { if (l > h[1]) h[2] = Math.max(h[2], Math.min(down + stay, h[1] + W.most)); continue; }
        if (h && t < h[2] + W.again) continue;
        m.hug = [down, down, down + stay];
      }
    }
  }

  /**
   * Each step, before a block's men walk: what each man given his moment does with his body now (Man.hp). One already
   * lying, seated or in fieldworks or a house as it takes hold of him, or whose block has gone on past him, stays as he is.
   */
  private heeds(sq: Squad): void {
    const t = this.b.t;
    for (const m of sq.men) {
      const h = m.hug;
      if (!h) continue;
      if (t >= h[2] || m.fell !== undefined || m.job || sq.phase === 'flee') { m.hp = undefined; continue; }
      if (t < h[0]) continue;
      if (!m.hp && (LYING.has(m.pose) || CARRIED.has(m.pose) || (m.cover === 'works' && !(m.dig !== undefined && h[0] === h[1])) || m.cover === 'building' || this.behind(sq, m))) { h[2] = t; continue; } // (one in a trench ducks below its edge for a burst close by, flinch)
      m.hp = t < h[1] ? 'rooted' : 'flat';
    }
  }

  /** Whether his block has gone on without him (outside the ring round it: leash). */
  private behind(sq: Squad, m: Man): boolean { const p: [number, number] = [m.x, m.y]; return this.leash(sq, p, 0) !== p; }

  /**
   * Hatches: something sends this tank's commander down at battle time `at` (a round at her landing then, a burst by
   * her, the enemy's foot too near). The first of a spell, he drops inside his own moment after it ('drop', a veteran
   * quicker by 'quick'); every one keeps him down his own quiet time longer ('quiet': a green commander long, a veteran
   * briefly). With `mate`, it was at another tank of his block: he closes up for it only a share 'mates' of the time, by
   * his crew's experience (green crews when any of them is fired on, veterans at their own rounds).
   */
  private alarm(sq: Squad, m: Man, at: number, mate = false): void {
    const u = sq.u, H = DR.hatch, x = this.band(u);
    if (mate && roll(this.seed, u.id, m.n, Math.floor(at / 4), 174) >= H.mates[x]) return;
    const gone = m.shutTo === undefined || at > m.shutTo;
    if (gone) m.shutAt = at + (H.drop[0] + (H.drop[1] - H.drop[0]) * roll(this.seed, u.id, m.n, Math.floor(at), 171)) * H.quick[x];
    m.shutTo = Math.max(gone ? 0 : m.shutTo!, at + H.quiet[x] * (H.own[0] + (H.own[1] - H.own[0]) * roll(this.seed, u.id, m.n, 172)));
  }

  /** Hatches: each tank closed up or not this step, by her own commander's times (alarm); one struck in his hatch stays down. */
  private hatchNow(sq: Squad): void {
    const t = this.b.t;
    // (closed up by the rules, LAND.closed: a sniper team firing on her)
    const shut = this.b.closed(sq.u);
    for (const m of sq.men) if (m.role === 'tank' && m.fell === undefined) m.buttoned = m.cmdDown !== undefined || shut || (m.shutAt !== undefined && t >= m.shutAt && t < m.shutTo!) || undefined;
  }

  /** Where a wreck lies as drawn: where her tank fell, or the rules' own place for one that fell before the men were drawn. */
  wreckSpot(z: Zone): [number, number] {
    return this.wreckAt.get(z.id) ?? [z.x, z.y];
  }

  /**
   * Men the rules have lifted off the tray fall where they stand, a tank too: she burns where she stood (at one of her
   * posts, up to about 20 m from the place the rules lay her wreck, their own mark for its shelter; wreckSpot).
   */
  // ---- When the leader falls (Drill.leaders): its helpers stand just above falls(), below this line ----
  private falls(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    // (armoured infantry and a block's cars: a view of their block, which stands behind or round it; HITS-3)
    const own = sq.of !== undefined ? (Object.getPrototypeOf(u) as LandUnit) : u;
    for (const m of sq.men) {
      if (m.j !== undefined || m.fell !== undefined || m.doom !== undefined || m.k < u.figures) continue; // (the rest of a section: thin)
      if (u.state === 'withdrawn' || (u.state === 'gone' && (sq.esc ? own : u).figures > 0)) continue;
      // Men of a block that ran off the field did not fall: they went with it (no round, no body). Armoured infantry
      // riding behind their tanks are still inside the edge as their block passes it: they went with it too (HITS-3).
      if (u.state === 'gone' && (own.y < 0 || own.y > this.b.field.h)) continue;
      const key = u.id + ':' + m.k, by = this.byOf.get(key), shell = this.shellKills.delete(key);
      this.byOf.delete(key);
      // An anti-tank gun with nobody left to serve it: out of action. It stands where it stood, silent; a tank's or a gun's
      // shell wrecks it as well, now and then (DR.teams.atg.wreck).
      if (u.team === 'atg' && m.role === 'gun' && !this.manned(sq, m)) {
        const st = by !== undefined ? this.b.unit(by) : this.strikerOf(u), big = !!st && (st.kind === 'arm' || (st.kind === 'art' && !st.team));
        if (!big || roll(this.seed, u.id, m.n, 84) >= DR.teams.atg.wreck) {
          m.fell = t; m.v = 0; m.aim = undefined; m.hidden = undefined; m.buttoned = undefined; m.pose = 'deployed'; m.spot = [m.x, m.y];
          sq.memo = undefined;
          continue;
        }
      }
      // The round that took him (where he stood): a shell's came with it (Drill.shelled); else small arms (or
      // a launcher, or a grenade, on a tank) from the enemy block the rules say struck him (Drill.struckBy). A model the
      // rules took before the drill was turned on falls with no round.
      let lands = shell ? this.landAt.get(key) : undefined;
      if (!shell && by !== undefined) lands = this.killRound(this.b.unit(by), sq, m);
      // (a block's armoured car or AA vehicle: to the enemy owed most for its harm, a shell from tanks or guns)
      else if (!shell && sq.esc) { const st = this.strikerOf(u); if (st) lands = this.killRound(st, sq, m, st.kind === 'arm' || (st.kind === 'art' && st.team !== 'mg' && st.team !== 'snp') ? [m.x, m.y] : undefined); }
      // (armoured infantry's key men, HITS-2: the rules book what struck their block under its tanks' numbers, never these
      // men's, so his round comes from the enemy owed most for its harm: a gun's shell, an enemy tank's shell at a man on
      // his feet and her machine guns at one riding in his carrier, else small arms)
      else if (!shell && sq.of !== undefined) {
        const st = this.recentStriker(u), guns = !!st && st.kind === 'art' && st.team !== 'mg' && st.team !== 'snp';
        if (st) lands = this.killRound(st, sq, m, guns || (st.kind === 'arm' && !CARRIED.has(m.pose)) ? [m.x, m.y] : undefined);
      }
      // (a man on foot stays on his feet till his round reaches him, and falls then: dooms; HITS-5)
      if (lands !== undefined && lands > t + 1e-6 && !VEHICLE.has(m.role) && m.doom !== undefined) continue;
      if (m.role === 'tank' && !sq.esc) {
        // The rules lay a block's wrecks in the order its tanks fall (the lower place first within a tick), as here.
        const nth = sq.men.filter((x) => x.role === 'tank' && x.fell !== undefined && x !== m).length;
        const w = this.b.wrecks.filter((z) => z.unit === u.id)[nth];
        if (w) this.wreckAt.set(w.id, [m.x, m.y]);
      }
      this.fallNow(sq, m);
    }
    if (sq.tier >= 1) this.thin(sq);
  }

  /**
   * Who of an anti-tank battery falls next (release 2, LAND.atguns): gun by gun, the crew of the gun the rules lift next
   * before any other's, so a gun is out of action as its last man falls and the others fire on. Any other block: all of them.
   */
  private crewFirst(sq: Squad, n: number, cand: Man[]): Man[] {
    if (sq.u.team !== 'atg') return cand;
    const out: Man[] = [];
    for (const k of [...new Set(cand.map((m) => m.sec ?? m.k))].sort((a, b) => b - a)) {
      if (out.length >= n) break;
      out.push(...cand.filter((m) => (m.sec ?? m.k) === k));
    }
    return out;
  }

  /** A comrade goes to a man who fell, where one is near and the block is not running (nor riding, nor mounting again). */
  private aid(sq: Squad, m: Man): void {
    const u = sq.u, t = this.b.t;
    if (!fighting(u) || m.role === 'tank' || m.role === 'gun' || !sq.down || sq.boarding !== undefined) return;
    const helper = sq.men.filter((h) => this.stands(sq, h) && h.role === 'rifle' && !h.pr && h.aid === undefined && Math.hypot(h.x - m.x, h.y - m.y) < 30)
      .sort((a, c) => Math.hypot(a.x - m.x, a.y - m.y) - Math.hypot(c.x - m.x, c.y - m.y))[0];
    if (helper && roll(this.seed, u.id, m.n, t * 10) < 0.6) {
      helper.aid = m.k; helper.spot = [m.x + 1.2, m.y - 0.8]; helper.until = t + 6; helper.aim = undefined;
      helper.pose = sq.harm > DR.pin.harm ? 'crawl' : 'creep'; helper.v = helper.pose === 'crawl' ? 1.2 : 2.5;
    }
  }

  /**
   * A key man fell (his model lifted): the rest of his section still on their feet join the nearest section left, as the
   * remnant of a shattered section does: a gun's crew another gun, a support team's bearers another weapon of its kind,
   * the rest the nearest section on foot. With none to join, a loader takes up a rifle and fights as one.
   */
  private regroup(sq: Squad, key: Man): void {
    const left = sq.men.filter((m) => m.j !== undefined && m.fell === undefined && (m.sec ?? m.k) === key.k);
    if (!left.length) return;
    const heavy = key.role === 'gun' || CREWED.has(key.role);
    const keys = sq.men.filter((x) => x.j === undefined && x !== key && this.stands(sq, x) && (heavy ? x.role === key.role : !VEHICLE.has(x.role) && !CREWED.has(x.role)));
    const to = this.nearest(keys, key)?.[0];
    for (const m of left) {
      if (to) { m.sec = to.k; continue; }
      if (m.pr && m.role !== 'crew') { m.pr = undefined; if (m.role === 'loader') m.role = 'rifle'; }
    }
    sq.memo = undefined;
  }

  /**
   * The rest of the sections fall one by one as the block loses strength: its men on their feet are kept to its men in
   * all times the share of its strength left, so a block at half strength shows half its men (the key men fall only
   * with their models). Each goes to the enemy block owed most for the harm (the one the rules give the next model to,
   * sim.ts suffer), the man nearest it first (a man in good cover less often), with the round that took him: a shell's
   * takes the men round its burst together, one round each at the one burst (the same t, x and y); small arms one by one.
   * A block that ran off the field, or left it in order, takes its men with it.
   */
  // ---- Infantry with tanks (release 2) -----------------------------------------------------------------------------
  //
  // Brian, 23 November 05:05Z: "if the troops are with tanks, have them advance behind the tank using it as cover like
  // they would in real life for the units near the tank and make sure their players cant be run over by their own
  // vechiles and they get out of the way. vechiles can run over enemy soldiers though which would kill them".
  // LandBattle.escort, looks only (the drill's, DRILL.escort): the rules' counts and places are untouched.

  /** A tank's key (her block's id x 1000 + her k), and the tanks of a side standing, each with her key. */
  private tanksStanding(side: Side, x: number, y: number, within: number): [Man, number][] {
    const out: [Man, number][] = [];
    for (const tq of this.squads.values()) {
      if (tq.u.side !== side || tq.u.kind !== 'arm' || !live(tq.u)) continue;
      if (Math.hypot(tq.u.x - x, tq.u.y - y) > within + Math.max(tq.u.w, tq.u.d) / 2) continue;
      for (const v of tq.men) if (v.role === 'tank' && this.stands(tq, v)) out.push([v, tq.u.id * 1000 + v.k]);
    }
    return out;
  }

  /**
   * A foot block on the advance with friendly tanks near: up to DRILL.escort.men of its riflemen nearest each tank file
   * in behind her, a few metres back and a stride to either side of her tracks, at her pace (she is their cover); when
   * she halts, they kneel behind her. Not while riding, mounting or carrying; the rest of the block keeps its drill.
   */
  private escort(sq: Squad): void {
    const u = sq.u, E = DR.escort, t = this.b.t;
    const on = isFoot(u) && sq.tier >= 1 && (sq.phase === 'deploy' || sq.phase === 'bound') && sq.boarding === undefined && (u.kind !== 'mot' || !!sq.down) && fighting(u);
    const tanks = on ? this.tanksStanding(u.side, u.x, u.y, E.near + Math.max(u.w, u.d) / 2) : [];
    const keys = new Set(tanks.map(([, k]) => k));
    for (const m of sq.men) if (m.esc !== undefined && (!keys.has(m.esc) || !this.stands(sq, m))) m.esc = undefined;
    for (const [k, list] of this.escorts) this.escorts.set(k, list.filter((m) => m.esc === k && m.fell === undefined));
    if (!tanks.length) return;
    // (nor with one who has gone further off than his block lets him: sent after her and called back by turns, he turned
    // about at every step)
    const within = (x: number, y: number, more: number): boolean => { const q: [number, number] = [x, y]; return this.leash(sq, q, more) === q; };
    const free = (m: Man): boolean => this.stands(sq, m) && m.esc === undefined && !m.astray && !m.pr && !m.aid && !m.scout && m.role === 'rifle' && !CARRIED.has(m.pose);
    for (const [v, k] of tanks) {
      const list = this.escorts.get(k) ?? [];
      if (list.length < E.men) {
        const [bx, by] = fwd(v.face), back: [number, number] = [v.x - bx * E.gap, v.y - by * E.gap];
        // (nobody turns back for her: one further on than she is, the way his block faces or the way it goes, goes on with it)
        const ways = sq.speed > E.moving ? [fwd(u.face), fwd(sq.heading)] : [fwd(u.face)], near = within(back[0], back[1], -4);
        const cand = sq.men.filter((m) => near && free(m) && Math.hypot(m.x - back[0], m.y - back[1]) < E.reach && ways.every(([x, y]) => (back[0] - m.x) * x + (back[1] - m.y) * y > -E.gap))
          .sort((a, c) => Math.hypot(a.x - back[0], a.y - back[1]) - Math.hypot(c.x - back[0], c.y - back[1]) || a.n - c.n);
        for (const m of cand.slice(0, E.men - list.length)) { m.esc = k; list.push(m); }
        this.escorts.set(k, list);
      }
      const [fx, fy] = fwd(v.face), [rx, ry] = right(v.face), moving = (v.went ?? 0) > E.moving;
      list.forEach((m, i) => {
        if (m.esc !== k || !sq.men.includes(m)) return;
        // (one just out of a vehicle's way stays out of it a moment, on the side he is; and where she backs, they go with
        // her at her side, not in behind her under her tracks and out again at every step)
        const rev = v.pose === 'reverse' && moving, dodge = m.dodged !== undefined && t - m.dodged < E.clear.dodge;
        const hand = dodge ? Math.sign((m.x - v.x) * rx + (m.y - v.y) * ry) || 1 : i % 2 ? 1 : -1;
        const back = (rev ? 0 : E.gap) + E.file * Math.floor(i / 2), side = hand * (rev || dodge ? E.clear.out : E.side);
        // (while she drives, in step with her: where his place will be by his next look, and his spot run on past it, or he
        // is there before the look is over and stops, twice a second)
        const on = moving ? (v.went ?? 0) * (rev ? -1 : 1) : 0;
        const p: [number, number] = [v.x + fx * (on * STEP.ahead - back) + rx * side, v.y + fy * (on * STEP.ahead - back) + ry * side], d = Math.hypot(p[0] - m.x, p[1] - m.y);
        if (m.astray || !within(p[0], p[1], 0)) { m.esc = undefined; return; }
        m.spot = [p[0] + fx * on * STEP.on, p[1] + fy * on * STEP.on]; m.slotAt = p; m.cover = 'wreck'; m.aim = undefined;
        if (moving || d > 1.5) { m.pose = 'advance'; m.v = clamp(moving ? d / STEP.ahead : E.pace[1], Math.max(E.pace[0], Math.abs(on) * STEP.least), CATCH_UP); m.until = t + 1; }
      });
    }
  }

  /**
   * Every man on his feet gets out of a vehicle's way: a man of her own side in front of a tank or a lorry on the move
   * (within DRILL.escort.clear.ahead of her nose and a little to either side of her tracks) steps out to the side he is
   * nearer, at a run, and his place is moved off her way; an enemy only once she is almost on him (clear.enemyAhead), so
   * she can catch one the rules take then (Drill.thin: a tank crushes him). Fallen and wounded men are not moved.
   */
  private clearOfVehicles(): void {
    const C = DR.escort.clear, t = this.b.t;
    const movers: { v: Man; half: number; side: Side; fx: number; fy: number; rx: number; ry: number }[] = [];
    for (const vq of this.squads.values()) {
      if (!live(vq.u)) continue;
      // (one too who would drive on and has halted short of him: nobody else would tell him, and she stood there as long
      // as he did, on a bridge with all the others behind her)
      for (const list of [vq.men, vq.veh]) for (const v of list) {
        if ((v.role !== 'tank' && v.role !== 'lorry') || v.fell !== undefined) continue;
        const held = v.v > 0 && MOVING.has(v.pose) && v.road1 === undefined;
        if (!held && (list === vq.veh || (v.went ?? 0) <= DR.escort.moving)) continue;
        const f = v.pose === 'reverse' ? v.face + Math.PI : v.face;
        const [fx, fy] = fwd(f), [rx, ry] = right(f);
        // (as wide as she waits for him: steer)
        movers.push({ v, half: this.hullOf(vq, v)[1] / 2 + DR.hulls.pad + (v.deck ? C.deck : DR.hulls.men.half) + 0.05, side: vq.u.side, fx, fy, rx, ry });
      }
    }
    if (!movers.length) return;
    for (const sq of this.squads.values()) {
      const u = sq.u;
      if (!live(u) || u.kind === 'arm' || u.kind === 'art') continue;
      const near = movers.filter((o) => Math.hypot(o.v.x - u.x, o.v.y - u.y) < C.within + Math.max(u.w, u.d) / 2);
      if (!near.length) continue;
      const outs: [number, number][] = [];
      for (const m of sq.men) if (m.dodged !== undefined && t - m.dodged < 2 * C.dodge && m.fell === undefined) outs.push(m.spot);
      for (const m of sq.men) {
        if (!this.stands(sq, m) || VEHICLE.has(m.role) || CARRIED.has(m.pose) || m.pose === 'wounded') continue;
        if (m.dodged !== undefined && t - m.dodged < C.dodge) continue;
        for (const o of near) {
          const dx = m.x - o.v.x, dy = m.y - o.v.y;
          const a = dx * o.fx + dy * o.fy, l = dx * o.rx + dy * o.ry;
          // (an enemy only when she is almost on him, and not while he lies pinned: her crew may not see him in time)
          if (o.side !== u.side && LYING.has(m.pose)) continue;
          const ahead = o.side === u.side ? C.ahead : C.enemyAhead;
          if (a < -C.behind || a > ahead || Math.abs(l) >= (o.v.deck || o.side !== u.side ? Math.min(C.half, o.half) : Math.max(C.half, o.half))) continue;
          const s = l >= 0 ? 1 : -1, wide = o.v.deck ? o.half + 0.1 : C.out, go = wide - Math.abs(l);
          const out: [number, number] = [m.x + o.rx * s * go, m.y + o.ry * s * go];
          // (his place off her way too, where it lies in it: on the side he steps to)
          const sa = (m.spot[0] - o.v.x) * o.fx + (m.spot[1] - o.v.y) * o.fy, sl = (m.spot[0] - o.v.x) * o.rx + (m.spot[1] - o.v.y) * o.ry;
          m.spot = sa > -C.behind && sa < 30 && Math.abs(sl) < wide ? [m.spot[0] + o.rx * (s * wide - sl), m.spot[1] + o.ry * (s * wide - sl)] : m.spot;
          m.slotAt = m.spot;
          m.pose = 'run'; m.v = Math.max(m.v, 4.5); m.until = t + C.dodge; m.aim = undefined; m.dodged = t;
          m.spot = Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y) < 0.5 ? out : m.spot;
          if (m.esc === undefined) m.spot = out;
          // (not into a mate who stepped out just now: back along her side of him)
          for (let i = 0; i < 3 && outs.some((q) => nearer(q[0] - m.spot[0], q[1] - m.spot[1], SPACE.crew)); i++) m.spot = [m.spot[0] - o.fx * SPACE.crew, m.spot[1] - o.fy * SPACE.crew];
          outs.push(m.spot);
          // (one who has stopped her a while keeps out of her way till she is by, whatever his section is at; and he moves
          // on from there when she swings to where he stands, or both waited, he for her and she for him)
          if (m.aside || (o.v.mannedTo !== undefined && t - o.v.mannedTo < 0.5 && t - o.v.manned! > DR.hulls.men.patience)) m.aside = [out[0], out[1], t + DR.hulls.men.aside];
          break;
        }
      }
    }
  }

  // ---- Hulls apart (AI-2): no tank, half-track, lorry, car or gun drawn inside another ------------------------------

  /** Her box, metres long and wide: her model's (DR.hulls.models), else her kind's. */
  private hullOf(sq: Squad, m: Man): [number, number] {
    let h = this.hullSize.get(m);
    if (!h) {
      const H = DR.hulls, ml = m.ml?.split('|')[0], v = m.role === 'tank' && !sq.esc && sq.of === undefined ? this.b.vehicle(sq.u) : null;
      h = (ml && H.models[ml]) || (m.role === 'lorry' ? H.lorry : m.role === 'gun' ? H.gun : (v && H.models[v]) || H.tank);
      this.hullSize.set(m, h);
    }
    return h;
  }

  /** The vehicles drawn now (as view draws them: on the field, a wreck where she fell), by 10 m cell. */
  private hullsNow(): Map<number, Hull[]> | null {
    const g = new Map<number, Hull[]>(), pad = DR.hulls.pad;
    let i = 0;
    const add = (sq: Squad, m: Man, fixed: boolean): void => {
      const [L, W] = this.hullOf(sq, m), key = Math.floor(m.x / 10) * 65536 + Math.floor(m.y / 10);
      let l = g.get(key);
      if (!l) g.set(key, (l = []));
      l.push({ m, sq, l: L / 2 + pad, w: W / 2 + pad, fixed, i: i++ });
    };
    for (const sq of this.squads.values()) {
      const up = live(sq.u);
      for (const m of sq.men) {
        if (!VEHICLE.has(m.role)) continue;
        if (m.fell !== undefined) add(sq, m, true);
        else if ((up && this.stands(sq, m)) || this.leavingNow(m)) add(sq, m, false);
      }
      for (const v of sq.veh) if (up || this.leavingNow(v)) add(sq, v, false);
    }
    return i > 1 ? g : null;
  }

  /** A wreck, or a vehicle that has halted for good or ill: not one on the move, nor one in the line before a bridge. */
  private static rests(h: Hull): boolean { return h.fixed || (h.m.v === 0 && !h.m.lined && !h.m.deck && !MOVING.has(h.m.pose)); }

  /** The wrecks and the vehicles at a halt as boxes, for the way round a house (Houses.hulks). */
  private hulksNow(g: Map<number, Hull[]>): Box[] {
    const out: Box[] = [];
    for (const l of g.values()) for (const h of l) if (Drill.rests(h)) { const f = this.hullFace(h.m); out.push({ x: h.m.x, y: h.m.y, c: Math.sin(f), s: Math.cos(f), hl: h.l, hd: h.w, wall: false }); }
    return out;
  }

  /** The men on their feet (footGrid), as clearOfVehicles moves them out of a vehicle's way. */
  private footNow(): Map<number, [Man, Side][]> {
    const g = new Map<number, [Man, Side][]>();
    // Only the men about a vehicle: she looks at the cells next to hers (steer), and is never a whole cell on in a step.
    const about = new Set<number>();
    const by = (v: Man): void => {
      if (v.fell !== undefined || !VEHICLE.has(v.role)) return;
      const cx = Math.floor(v.x / 10), cy = Math.floor(v.y / 10);
      for (let i = -2; i <= 2; i++) for (let j = -2; j <= 2; j++) about.add((cx + i) * 65536 + cy + j);
    };
    for (const sq of this.squads.values()) { for (const v of sq.men) by(v); for (const v of sq.veh) by(v); }
    for (const sq of this.squads.values()) {
      if (!live(sq.u) || sq.u.kind === 'arm' || sq.u.kind === 'art') continue;
      for (const m of sq.men) {
        const key = Math.floor(m.x / 10) * 65536 + Math.floor(m.y / 10);
        if (!about.has(key) || !this.stands(sq, m) || VEHICLE.has(m.role) || CARRIED.has(m.pose) || m.pose === 'wounded') continue;
        const l = g.get(key);
        if (l) l.push([m, sq.u.side]); else g.set(key, [[m, sq.u.side]]);
      }
    }
    return g;
  }

  /** The way her hull points as drawn (a lorry: the way she drove her last metre, as the 3D game faces her). */
  private hullFace(m: Man): number { return this.b.trucks && m.role === 'lorry' ? m.roadF ?? m.face : m.face; }

  /** A gun and a lorry of one block: her tractor, hooked on (never pushed apart). */
  private static hitched(a: Hull, b: Hull): boolean { return a.sq === b.sq && (a.m.role === 'gun') !== (b.m.role === 'gun') && (a.m.role === 'lorry' || b.m.role === 'lorry'); }

  /**
   * A vehicle on the move, her way round the others (walk): she steers off one standing (or crossing) in her way, by at
   * most DR.hulls.steer, to the side it is not on; keeps behind one going her way ahead of her (cap: her step no longer
   * than the room); and halts short of one standing on her place (stop).
   */
  private steer(sq: Squad, m: Man, way: number, d: number, last = true): { way: number; cap: number; stop: boolean } {
    const H = DR.hulls, g = this.hullGrid, out = { way, cap: Infinity, stop: false };
    if (!g) return out;
    const [L, W] = this.hullOf(sq, m), hl = L / 2 + H.pad, hw = W / 2 + H.pad;
    const [ux, uy] = fwd(way), [px, py] = right(way), look = Math.min(d + hl, hl + H.look + 2 * Math.max(m.went ?? 0, Math.min(m.v, 8)));
    const cx = Math.floor(m.x / 10), cy = Math.floor(m.y / 10), r = Math.ceil((look + 8) / 10);
    let near = Infinity, turn = 0, wide = 0, hulk = false;
    const D = this.ford ? m.deck : undefined, far = (q: Man): number => this.ford!.along(D![0], D![1], q.x, q.y)[0], at = D ? far(m) : 0;
    for (let i = -r; i <= r; i++) for (let j = -r; j <= r; j++) for (const o of g.get((cx + i) * 65536 + cy + j) ?? []) {
      const om = o.m;
      if (om === m || (o.sq === sq && (om.role === 'gun') !== (m.role === 'gun') && (om.role === 'lorry' || m.role === 'lorry'))) continue;
      // (on a bridge she keeps her distance from those further on over it in her lane, and shoves past whoever stands at its
      // end: there is no way round them, and those behind her would wait on the bridge. One behind her there never holds
      // her up, though she swings across his bows, or the two would wait for each other. Past a wreck there her lane bends,
      // keeps; one on the ground before it she goes round as ever)
      if (D && (o.fixed ? at >= 0 || this.ford!.onRun(om.x, om.y, 5) : !om.deck || (om.deck[2] !== D[2] && !(this.narrow[D[0]] && om.deck[1] === D[1])) || far(om) <= at)) continue;
      const ox = om.x - m.x, oy = om.y - m.y, along = ox * ux + oy * uy, across = ox * px + oy * py;
      if (along <= 0) continue;
      const f = this.hullFace(om), fs = Math.sin(f), fc = Math.cos(f);
      const ra = Math.abs(fs * ux + fc * uy) * o.l + Math.abs(fc * ux - fs * uy) * o.w, rc = Math.abs(fs * px + fc * py) * o.l + Math.abs(fc * px - fs * py) * o.w;
      if (along - ra > look) continue;
      // (on her way round a house, which knows the wrecks and those at a halt: past one as close as that way lies)
      const room = hw + rc + (m.turn?.pts.length && Drill.rests(o) ? -0.1 : H.clear);
      if (Math.abs(across) >= room) continue;
      // (going her way ahead of her, near as fast as she would: she keeps behind; a slower one she goes round)
      const goes = !o.fixed && (om.went ?? 0) > Math.max(0.5, 0.8 * m.v) && Math.cos(wrap((om.pose === 'reverse' ? om.face + Math.PI : om.face) - way)) > 0.7;
      // (standing on her place, or going her way: she keeps short of it. One on her own way elsewhere is off it soon: two whose
      // places lay behind each other would each wait for the other. Not in the line before a bridge, which has its order)
      const leaves = !o.fixed && !m.lined && !om.lined && !D && !om.deck && om.v > 0 && MOVING.has(om.pose) && Math.hypot(om.spot[0] - om.x, om.spot[1] - om.y) > H.leaves;
      if (goes || (last && !leaves && !(D && o.fixed) && Math.abs(d - along) < ra + hl && Math.abs(across) < rc + hw)) {
        const gap = along - ra - hl - (goes ? 1.5 : 0.5);
        out.cap = Math.min(out.cap, Math.max(0, gap));
        if (!goes && gap < 0.05) out.stop = true;
        continue;
      }
      if (along - ra < near) {
        near = along - ra; hulk = o.fixed;
        const side = across > 0.3 ? -1 : across < -0.3 ? 1 : roll(this.seed, sq.u.id, m.n, 61) < 0.5 ? 1 : -1;
        turn = side * Math.min(H.steer, Math.atan2(room - Math.abs(across), Math.max(1, along - ra)));
        wide = -side * Math.min(H.steer, Math.atan2(room + Math.abs(across), Math.max(1, along - ra)));
      }
    }
    // (round it only where that keeps her out of the river, GROUND-6: by its other side where that is dry, else, on a
    // bridge or beside the water, she waits behind it)
    const dry = (a: number): boolean => this.ford ? (!D || hulk) && this.ford.clear(m.x, m.y, m.x + Math.sin(way + a) * (near + hl + 2), m.y + Math.cos(way + a) * (near + hl + 2)) : this.clearLeg(m.x, m.y, m.x + Math.sin(way + a) * (near + hl + 2), m.y + Math.cos(way + a) * (near + hl + 2), hw);
    if (turn && this.wet && !dry(turn)) {
      if (dry(wide)) turn = wide;
      else if (D && hulk) turn = 0;
      else {
        const gap = near - hl - 0.5;
        out.cap = Math.min(out.cap, Math.max(0, gap));
        if (gap < 0.05) out.stop = true;
        turn = 0;
      }
    }
    // (nor into a big tree, where its other side is clear of them)
    const T = this.trunks;
    if (turn && T) {
      const lim = this.pushes(sq, m), on = near + hl + 2, open = (a: number): boolean => T.leg(m.x, m.y, m.x + Math.sin(way + a) * on, m.y + Math.cos(way + a) * on, W / 2, lim, m.wind?.thru);
      if (!open(turn) && open(wide) && (!this.wet || dry(wide))) turn = wide;
    }
    // (infantry with tanks: a man of her own side on his feet just ahead of her on her way, the way she now steers or
    // backs, she waits for: he gets out of it, clearOfVehicles. One at work there, a gunner behind his gun, goes back to
    // his place each time: after DR.hulls.men.wait seconds of him she drives round him, or, where he lies on her own
    // place, halts short of it)
    const fg = this.footGrid;
    if (fg) {
      const reach = hl + H.men.ahead, half = hw + (D ? DR.escort.clear.deck : H.men.half);
      let who: Man | undefined;
      const room = (a: number): number => {
        const [vx, vy] = fwd(a), [qx, qy] = right(a);
        let cap = Infinity;
        for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const [om, side] of fg.get((cx + i) * 65536 + cy + j) ?? []) {
          if (side !== sq.u.side) continue;
          const ox = om.x - m.x, oy = om.y - m.y, along = ox * vx + oy * vy;
          if (along <= 0 || along > reach || Math.abs(ox * qx + oy * qy) >= half) continue;
          const c = Math.max(0, along - hl - H.men.short);
          if (c < cap) { cap = c; who = om; }
        }
        return cap;
      };
      let cap = room(way + turn);
      if (cap <= 0.05 && !D && m.lined === undefined) {
        // (one wait, till she has been free of him a second: he creeps on beside her and she gains a hand's breadth, over
        // and over, and neither lost patience)
        const t = this.b.t;
        if (m.mannedTo === undefined || t - m.mannedTo > 1) m.manned = t;
        m.mannedTo = t;
        if (t - m.manned! > H.men.wait) {
          if (last && Math.hypot(who!.x - m.spot[0], who!.y - m.spot[1]) < half + 0.5) out.stop = true;
          else for (const a of H.men.round) {
            const on = hl + H.men.ahead;
            if (room(way + a) < Infinity || (this.wet && !(this.ford ? this.ford.clear(m.x, m.y, m.x + Math.sin(way + a) * on, m.y + Math.cos(way + a) * on) : this.clearLeg(m.x, m.y, m.x + Math.sin(way + a) * on, m.y + Math.cos(way + a) * on, hw))) || (T && !T.leg(m.x, m.y, m.x + Math.sin(way + a) * on, m.y + Math.cos(way + a) * on, W / 2, this.pushes(sq, m), m.wind?.thru))) continue;
            turn = a; cap = Infinity;
            break;
          }
        }
      }
      out.cap = Math.min(out.cap, cap);
    }
    out.way = way + turn;
    return out;
  }

  /**
   * After each step, any two vehicles still touching are pushed apart, by the least way (the one on the move the more, a
   * wreck never): a still one's place goes with her, and the men seated in a lorry with her.
   */
  private hullsApart(most = DR.hulls.most): void {
    const g = this.hullsNow(), f = this.b.field;
    this.hullGrid = null;
    if (!g) return;
    // (no vehicle is pushed further than DR.hulls.most a step: a deep overlap comes apart over a few steps, never at a jump)
    const weight = (h: Hull): number => (h.fixed ? 0 : (h.m.went ?? 0) > 0.3 ? 3 : 1), pushed = new Map<Man, number>();
    const move = (h: Hull, dx0: number, dy0: number): void => {
      const m = h.m, x0 = m.x, y0 = m.y, was = pushed.get(m) ?? 0, d0 = Math.hypot(dx0, dy0), k = d0 > 1e-9 ? Math.min(1, Math.max(0, most - was) / d0) : 0;
      if (k <= 0) return;
      let dx = dx0 * k, dy = dy0 * k;
      // (on a deck, back or on along it, never over its side)
      if (m.deck && this.ford) { const R = this.ford.runs[m.deck[0]], s = dx * R.ux + dy * R.uy; dx = R.ux * s; dy = R.uy * s; }
      // (nor, beside it, into the river)
      else if (this.ford && this.ford.wet(m.x + dx, m.y + dy)) {
        const out = this.ford.wet(m.x, m.y) ? this.ford.dry(m.x, m.y, false) : undefined;
        if (!out || (out[0] - m.x) * dx + (out[1] - m.y) * dy <= 0) return;
      }
      pushed.set(m, was + d0 * k);
      m.x = clamp(m.x + dx, 1, f.w - 1);
      // (one leaving the field goes on over its edge: put back on it, two touching there held each other till the cap)
      m.y = m.lv !== undefined || m.y < 0 || m.y > f.h ? m.y + dy : clamp(m.y + dy, 1, f.h - 1);
      const ddx = m.x - x0, ddy = m.y - y0;
      if (m.v === 0 || !MOVING.has(m.pose)) m.spot = [m.x, m.y];
      if (m.role === 'lorry' && h.sq.veh.includes(m)) for (const x of h.sq.men) if (x.pose === 'mounted' && x.fell === undefined && this.lorryOf(h.sq, x) === m) { x.x += ddx; x.y += ddy; x.spot = [x.x, x.y]; }
    };
    for (let pass = 0; pass < 3; pass++) {
      let any = false;
      for (const [key, cell] of g) {
        const cx = Math.floor(key / 65536), cy = key - cx * 65536;
        for (const a of cell) for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const b of g.get((cx + i) * 65536 + cy + j) ?? []) {
          if (b.i <= a.i || (a.fixed && b.fixed) || Drill.hitched(a, b) || (a.fixed && b.m.deck) || (b.fixed && a.m.deck)) continue;
          const o = boxOverlap(a.m.x, a.m.y, this.hullFace(a.m), a.l, a.w, b.m.x, b.m.y, this.hullFace(b.m), b.l, b.w);
          if (!o) continue;
          const wa = weight(a), wb = weight(b), sum = wa + wb, push = o[0] + 0.02;
          if (wa) move(a, (-o[1] * push * wa) / sum, (-o[2] * push * wa) / sum);
          if (wb) move(b, (o[1] * push * wb) / sum, (o[2] * push * wb) / sum);
          any = true;
        }
      }
      if (!any) break;
    }
  }

  /**
   * A tank's own place in her block (across, along; AI-2): the rules' wreck place for her (wreckOffset), moved apart where
   * two of her block's lie closer than DR.tanks.apart, within the box. Fixed by the block and its size, never the dice.
   */
  private placeOf(u: LandUnit, n: number): [number, number] {
    let p = this.places.get(u.id);
    if (!p || p.w !== u.w || p.d !== u.d || p.at.length <= n) {
      const N = Math.max(n + 1, u.figures0), A = DR.tanks.apart, X = u.w * 0.45, Y = u.d * 0.4, at: [number, number][] = [];
      for (let i = 0; i < N; i++) at.push(wreckOffset(u.id, i, u.w, u.d));
      for (let it = 0; it < 40; it++) {
        let moved = false;
        for (let i = 0; i < N; i++) for (let j = i + 1; j < N; j++) {
          const dx = at[j][0] - at[i][0], dy = at[j][1] - at[i][1], dd = Math.hypot(dx, dy);
          if (dd >= A) continue;
          const ux = dd > 1e-6 ? dx / dd : 1, uy = dd > 1e-6 ? dy / dd : 0, gap = (A - dd) / 2 + 0.01;
          at[i] = [clamp(at[i][0] - ux * gap, -X, X), clamp(at[i][1] - uy * gap, -Y, Y)];
          at[j] = [clamp(at[j][0] + ux * gap, -X, X), clamp(at[j][1] + uy * gap, -Y, Y)];
          moved = true;
        }
        if (!moved) break;
      }
      this.places.set(u.id, (p = { w: u.w, d: u.d, at }));
    }
    return p.at[n];
  }

  /**
   * A man the rules take from sq lying in the path of a tank on the move, close under her nose (Drill.thin): her, him
   * and her block. Only a tank of the block the rules booked the loss to (by, Drill.strikerOf) may crush him (the
   * design director, 27 November 2026, 05:03Z: "A crush is drawn only where the crushing block IS the booked striker.
   * Otherwise the loss is drawn the ordinary way, to the booked block"): the drawing names the block the battle's own
   * books name. Before this any enemy tank near would do, and the man was drawn under a block that had not struck his.
   */
  private crushOf(sq: Squad, cand: Man[], by: LandUnit | undefined): [Man, Man, LandUnit] | undefined {
    const C = DR.escort.clear, u = sq.u;
    if (!by) return undefined;
    for (const bq of this.squads.values()) {
      if (bq.u.id !== by.id || bq.u.side === u.side || bq.u.kind !== 'arm' || !live(bq.u)) continue;
      if (Math.hypot(bq.u.x - u.x, bq.u.y - u.y) > C.within + (Math.max(u.w, u.d) + Math.max(bq.u.w, bq.u.d)) / 2) continue;
      for (const v of bq.men) {
        if (v.role !== 'tank' || !this.stands(bq, v) || (v.went ?? 0) <= DR.escort.moving) continue;
        const f = v.pose === 'reverse' ? v.face + Math.PI : v.face;
        const [fx, fy] = fwd(f), [rx, ry] = right(f);
        for (const m of cand) {
          if (!this.stands(sq, m)) continue;
          const dx = m.x - v.x, dy = m.y - v.y, a = dx * fx + dy * fy, l = dx * rx + dy * ry;
          if (a > -1 && a < C.crush && Math.abs(l) < C.crushHalf) return [v, m, bq.u];
        }
      }
    }
    return undefined;
  }

  /** How much of him a burst finds (shell blasts): a man lying down DR.blast.lying, kneeling DR.blast.kneeling, else 1. */
  private exposed(m: Man): number {
    if (LYING.has(m.pose) || m.hp === 'flat') return DR.blast.lying;
    if (m.pose === 'fire_kneel' || m.pose === 'wait' || m.pose === 'creep') return DR.blast.kneeling;
    return 1;
  }

  /**
   * Who struck a block just now: of the enemy blocks striking it this step (or in the last DR.rounds.lateHits seconds,
   * for losses a burst held back) the one that did it most harm; else Drill.strikerOf. (Armoured infantry's key men,
   * HITS-2: so a man falls to a block that was firing at his block then, never to an old debt.)
   */
  private recentStriker(u: LandUnit): LandUnit | undefined {
    const b = this.b, late = this.hitLate.get(u.id);
    const src = this.hitNow.get(u.id) ?? (late && b.t - late.t <= DR.rounds.lateHits ? late.by : undefined);
    let by: LandUnit | undefined, most = 0;
    if (src) for (const [id, d] of src) {
      if (id === AIR || !(d > 0)) continue;
      const e = b.unit(id);
      if (e && e.side !== u.side && live(e) && (d > most || (d === most && by && e.id < by.id))) { by = e; most = d; }
    }
    return by ?? this.strikerOf(u);
  }

  /** Who struck a block: the enemy block owed most for its harm (sim.ts suffer), else the one it faces. */
  private strikerOf(u: LandUnit): LandUnit | undefined {
    const b = this.b, owed = u.owed ?? {};
    let by: LandUnit | undefined;
    for (const id of Object.keys(owed).map(Number)) { const e = b.unit(id); if (e && live(e) && e.side !== u.side && (!by || owed[id] > owed[by.id])) by = e; }
    return by ?? this.threat(u) ?? undefined;
  }

  private thin(sq: Squad): void {
    const u = sq.u, b = this.b, own = sq.of !== undefined ? (Object.getPrototypeOf(u) as LandUnit) : u; // (armoured infantry: their block's place, HITS-3)
    if (u.state === 'withdrawn' || (u.state === 'gone' && (u.figures > 0 || own.y < 0 || own.y > b.field.h))) return;
    const want = u.str <= 0 ? 0 : Math.ceil((sq.m0 * u.str) / Math.max(1e-9, u.str0) - 1e-9);
    let up = 0;
    // (a man whose killing round is in flight is already lost to the count: HITS-5)
    for (const m of sq.men) if (m.doom === undefined && (this.stands(sq, m) || (m.j !== undefined && m.fell === undefined))) up++;
    const n = up - want;
    // Stretcher bearers (release 2): its strength back above its men on their feet, its light cases dressed get up.
    if (n < 0 && this.b.bearers) { this.rise(sq, -n); return; }
    if (n <= 0) return;
    // (Bearers on a carry go on with it: never the next to fall.)
    const cand = this.crewFirst(sq, n, sq.men.filter((m) => m.j !== undefined && m.fell === undefined && !m.job && m.doom === undefined));
    if (!cand.length) return;
    // (the infantry's own mortars: these men wait for a salvo, or it took some of them)
    const left = this.ownmortars && b.blast ? this.bombed(sq, n, cand) : n;
    if (left <= 0 || !cand.length) { sq.memo = undefined; return; }
    // Who struck: each block striking it this step its share of the men, by what it did (HITS-4); the planes theirs, to
    // their strafing run (HITS-7); else the enemy block owed most for the harm, or the one it faces.
    for (const [by, k] of this.strikersFor(sq, left)) {
      if (!cand.length) break;
      if (by === AIR) this.airThin(sq, k, cand);
      else this.thinBy(sq, by, k, cand);
    }
    sq.memo = undefined;
  }

  /**
   * Who took the men a block loses now (thin), and how many each: the blocks striking it this step (sim.ts suffer, the
   * planes as AIR), each its share by what it did, the remainder by the drill's own dice weighed alike; where none struck
   * it this step (losses a burst held back), those of the last DR.rounds.lateHits seconds; else the enemy owed most.
   */
  private strikersFor(sq: Squad, n: number): [LandUnit | typeof AIR | undefined, number][] {
    const u = sq.u, b = this.b, t = b.t, late = this.hitLate.get(u.id);
    const src = this.hitNow.get(u.id) ?? (late && t - late.t <= DR.rounds.lateHits ? late.by : undefined);
    const w: [LandUnit | typeof AIR, number][] = [];
    if (src) for (const [id, d] of src) {
      if (!(d > 0)) continue;
      if (id === AIR) { w.push([AIR, d]); continue; }
      const e = b.unit(id);
      if (e && e.side !== u.side && live(e)) w.push([e, d]);
    }
    if (!w.length) return [[this.strikerOf(u), n]];
    const idOf = (x: LandUnit | typeof AIR): number => (x === AIR ? AIR : x.id);
    w.sort((a, c) => c[1] - a[1] || idOf(a[0]) - idOf(c[0]));
    const tot = w.reduce((a, x) => a + x[1], 0), got = w.map(([, d]) => Math.floor((n * d) / tot));
    let left = n - got.reduce((a, x) => a + x, 0);
    // (the rest, one at a time, each to the striker its fire has earned most since its last man (owing): the one striking
    // hardest now, where none is owed more; a small hand's men come in their time, HITS-4 with the sniper teams)
    const owe = this.owing.get(u.id), per = u.power0 / Math.max(1, sq.m0), owed = (j: number): number => owe?.get(idOf(w[j][0])) ?? 0;
    for (let i = 0; left > 0 && i < 64; i++, left--) {
      let j = 0;
      for (let q = 1; q < w.length; q++) if (owed(q) - per * got[q] > owed(j) - per * got[j] + 1e-12) j = q;
      got[j]++;
    }
    if (owe && per > 0) w.forEach(([e], j) => { if (got[j]) owe.set(idOf(e), owed(j) - per * got[j]); });
    return w.map(([e], j) => [e, got[j]] as [LandUnit | typeof AIR, number]).filter(([, k]) => k > 0);
  }

  /**
   * The men of a block the planes took (thin, HITS-7): those nearest where the strafing run's guns are now, inside its
   * strip where any of them is, each to a round of its guns (no shooter on the field), as the run passes him.
   */
  private airThin(sq: Squad, n: number, cand: Man[]): void {
    const u = sq.u, half = LAND.air.wide / 2;
    const runs = this.b.flightsNow().filter((f) => f.side !== u.side && f.phase === 'run');
    // (the strip's point nearest him, and how far he is from the flight's guns now)
    const score = (m: Man): number => {
      let best = Infinity;
      for (const f of runs) {
        const [x0, y0, x1, y1] = f.run, dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy;
        const k = L2 > 0 ? clamp(((m.x - x0) * dx + (m.y - y0) * dy) / L2, 0, 1) : 0, off = Math.hypot(m.x - (x0 + dx * k), m.y - (y0 + dy * k));
        best = Math.min(best, Math.max(0, off - half) * 4 + Math.hypot(m.x - f.x, m.y - f.y));
      }
      return best;
    };
    while (n-- > 0 && cand.length) {
      let bi = 0, bs = Infinity;
      cand.forEach((m, i) => { const sc = score(m) + 8 * roll(this.seed, u.id, m.n, sq.lost, 506); if (sc < bs) { bs = sc; bi = i; } });
      const m = cand.splice(bi, 1)[0];
      sq.lost++;
      this.airRound(sq, m);
      this.fallNow(sq, m);
    }
  }

  /**
   * The infantry's own mortars (ownmortars; OWN_MORTARS): of the `n` men a block has just lost, how many are left for the
   * bullets. The block that does it most harm now, where it is infantry with mortars of its own and farther off than they may
   * safely fire near their own men, takes a share of its men by salvoes: one salvo's men are gathered for a few seconds, as
   * a gun's are (DR.blast), then fall together to its bombs.
   */
  private bombed(sq: Squad, n: number, cand: Man[]): number {
    const u = sq.u, b = this.b, O = OWN_MORTARS, most = DR.blast.most.mortar;
    const tubes = (e: LandUnit | undefined): e is LandUnit => !!e && live(e) && !e.team && e.cal === 'mortar' && b.gap(e, u) >= O.near;
    let by = sq.salvo && b.unit(sq.salvo.by);
    if (!tubes(by)) {
      sq.salvo = undefined;
      by = this.recentStriker(u);
      // (one throw a man lost, the same for as long as none is)
      if (!tubes(by) || roll(this.seed, u.id, by.id, sq.lost, 611) >= O.share) return n;
      sq.salvo = { by: by.id, t: b.t };
    }
    if (n < most && fighting(u) && !b.over && b.t - (sq.salvo?.t ?? b.t) < O.hold) return 0;
    sq.salvo = undefined;
    const k = Math.min(n, most, cand.length);
    this.thinBy(sq, by, k, cand, true);
    const owe = this.owing.get(u.id), o = owe?.get(by.id);
    if (owe && o !== undefined) owe.set(by.id, o - (u.power0 / Math.max(1, sq.m0)) * k);
    return n - k;
  }

  /**
   * Where a salvo's first bomb falls: a pace or two from a man of the block, of a handful the dice name the one with most of
   * his mates about him (men bunch, and that is where a bomb takes more than one).
   */
  private bombSpot(sq: Squad, pool: readonly Man[]): [number, number] {
    const u = sq.u, reach = REACH.mortar;
    let best = pool[0], most = -1;
    for (let i = 0; i < Math.min(OWN_MORTARS.look, pool.length); i++) {
      const m = pool[Math.floor(roll(this.seed, u.id, sq.lost, i, 612) * pool.length) % pool.length];
      const near = pool.reduce((a, q) => a + (Math.hypot(q.x - m.x, q.y - m.y) <= reach ? this.exposed(q) : 0), 0);
      if (near > most) { most = near; best = m; }
    }
    const a = 2 * Math.PI * roll(this.seed, u.id, best.n, sq.lost, 613), d = OWN_MORTARS.off[0] + (OWN_MORTARS.off[1] - OWN_MORTARS.off[0]) * roll(this.seed, u.id, best.n, sq.lost, 614);
    return [clamp(best.x + d * Math.cos(a), 1, this.b.field.w - 1), clamp(best.y + d * Math.sin(a), 1, this.b.field.h - 1)];
  }

  /** The rest of a salvo (ownmortars): a miss or two round its first bomb, a moment before or after it, clear of men and vehicles. */
  private strays(sq: Squad, by: LandUnit, at: readonly [number, number], lands: number): void {
    const u = sq.u, t = this.b.t, O = OWN_MORTARS, all = this.standing(sq);
    const many = O.strays[0] + Math.floor(roll(this.seed, u.id, sq.lost, 615) * (O.strays[1] - O.strays[0] + 1));
    for (let i = 0; i < many; i++) {
      // (of three places the one farthest from any man of the block)
      let x = at[0], y = at[1], far = -1;
      for (let j = 0; j < 3; j++) {
        const a = 2 * Math.PI * roll(this.seed, u.id, sq.lost, 3 * i + j, 616), d = O.round[0] + (O.round[1] - O.round[0]) * roll(this.seed, u.id, sq.lost, 3 * i + j, 617);
        const px = clamp(at[0] + d * Math.cos(a), 1, this.b.field.w - 1), py = clamp(at[1] + d * Math.sin(a), 1, this.b.field.h - 1);
        let near = this.onVehicle(px, py, DR.rounds.indirect.onVehicle, lands - t) ? 0 : 60;
        for (const q of all) near = Math.min(near, Math.hypot(q.x - px, q.y - py));
        if (near > far) { far = near; x = px; y = py; }
      }
      const l = Math.max(t + 0.3, lands + O.apart[0] + (O.apart[1] - O.apart[0]) * roll(this.seed, u.id, sq.lost, i, 618));
      this.bursts.push([x, y, l]);
      this.book({ t: Math.round(t * 10) / 10, l: Math.round(l * 10) / 10, by: by.id, w: 'mortar', on: u.id, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10, r: 'miss' });
    }
  }

  /** The men one striker takes of a block now (thin): k of them, from cand, with their rounds; `bomb`: to its own mortars (bombed). */
  private thinBy(sq: Squad, by: LandUnit | undefined, k: number, cand: Man[], bomb = false): void {
    const u = sq.u, b = this.b;
    let n = k;
    const shell = bomb || !!by && ((by.kind === 'arm' && !this.mgKill(by, u, sq.lost)) || (by.kind === 'art' && by.team !== 'mg' && by.team !== 'snp'));
    // Armoured infantry aboard an armoured carrier (DR.mech.armoured; the design director, 23 November 07:06Z(2): struck
    // through her armour, which a bullet does not pierce): small arms take none of them. They fall to a shell, or once
    // they are down; till then the block's count of men waits for them (it is never changed).
    const pool = sq.of !== undefined && !shell ? cand.filter((m) => !(m.pose === 'mounted' && DR.mech.armoured.includes(this.lorryOf(sq, m).ml ?? ''))) : cand.slice();
    if (!pool.length) return;
    const take = (m: Man): void => { pool.splice(pool.indexOf(m), 1); const i = cand.indexOf(m); if (i >= 0) cand.splice(i, 1); };
    const from: [number, number] = by ? [by.x, by.y] : [u.x, u.y];
    let burst: [number, number] | undefined, burstL: number | undefined, astray = false;
    // Shell blasts (release 2; Brian, 23 November 05:04Z: "explosions on the ground should be able to take out multiple
    // people if they are close to it"; LandBattle.blast, off unless turned on): the men a block loses to shells are taken
    // together, as one burst takes them. Its losses to a gun or a tank's high explosive wait for a burst (DR.blast.hold
    // seconds at most, or until as many are due as one shell of its class takes), and a 'shell' event that took one of
    // its key men a moment ago is that burst (Drill.shelled). The men nearest the burst fall to it, within its reach
    // (shells.ts REACH, by the shell's class), a man lying down or in cover taken less often; beyond it, another shell.
    // The rules' count of the block's men is never changed: they fall up to DR.blast.hold seconds later, and together.
    // Infantry with tanks (release 2, LandBattle.escort): a man of the block in the path of a tank on the move of the
    // block that struck it (by), close under her nose, when the rules take one from it, is the one taken: by her tracks
    // (a 'track' round, no shot). A tank of any other block crushes nobody: the loss falls the ordinary way, to by.
    if (b.escort && !bomb) {
      const crushed = this.crushOf(sq, pool, by);
      if (crushed) {
        const [v, m, tu] = crushed;
        take(m);
        sq.lost++; n--;
        m.fell = b.t; m.v = 0; m.aim = undefined; m.hidden = undefined;
        this.killRound(tu, sq, m, undefined, false, v);
        m.pose = 'down'; m.spot = [m.x, m.y];
        this.aid(sq, m);
        if (n <= 0 || !pool.length) return;
      }
    }
    const blast = shell && b.blast && !!by;
    const cal: Calibre = by?.cal ?? 'field';
    if (bomb) burst = this.bombSpot(sq, pool);
    else if (blast) {
      const a = sq.anchor && b.t - sq.anchor.t <= DR.blast.anchor ? sq.anchor : undefined;
      if (a) { burst = [a.x, a.y]; burstL = a.l; }
      else if (fighting(u) && !b.over && n < DR.blast.most[cal] && b.t - (sq.held ??= b.t) < DR.blast.hold) return;
      sq.held = undefined;
    }
    const reach = blast ? REACH[cal] : 12;
    // (close in, foot against foot, the men nearest the enemy's own men fall first, not those nearest his block's
    // middle: in an assault they fall to the assaulters' rifles and grenades, ODDS-12)
    const tq = !shell && by && by.kind !== 'arm' && by.kind !== 'art' && b.gap(by, u) <= 2 * DR.ranges.grenade ? this.squads.get(by.id) : undefined;
    const foes = tq ? this.standing(tq).filter((x) => !VEHICLE.has(x.role) && !CARRIED.has(x.pose)) : [];
    const gapTo = (m: Man, p: [number, number]): number => {
      if (burst || !foes.length) return Math.hypot(m.x - p[0], m.y - p[1]);
      let dd = Infinity;
      for (const x of foes) dd = Math.min(dd, Math.hypot(m.x - x.x, m.y - x.y));
      return dd;
    };
    while (n-- > 0 && pool.length) {
      let best = 0, score = Infinity;
      pool.forEach((m, i) => {
        const p = burst ?? from;
        const sc = (gapTo(m, p) * (2 - (DR.rounds.cover[m.cover] ?? 1))) / (blast ? this.exposed(m) : 1) + (burst ? 6 : foes.length ? 15 : 40) * roll(this.seed, u.id, m.n, sq.lost, 81) + (m.back !== undefined && b.t - m.back < UP_AGAIN ? 1e6 : 0);
        if (sc < score) { score = sc; best = i; }
      });
      // (clearline: one the block that struck them is firing at, else the first of those next to fall whom one of it sees)
      if (this.clearline && by && !this.lobs(by, shell) && !burst) {
        const at = (q: Man): number => (gapTo(q, from) * (2 - (DR.rounds.cover[q.cover] ?? 1))) / (blast ? this.exposed(q) : 1) + (foes.length ? 15 : 40) * roll(this.seed, u.id, q.n, sq.lost, 81) + (q.back !== undefined && b.t - q.back < UP_AGAIN ? 1e6 : 0);
        const seen = this.firedAt(by, shell, pool).sort((p, q) => at(p) - at(q)).find((q) => !this.killer(by, q, [q.x, q.y], shell).blind)
          ?? pool.map((q) => ({ q, sc: at(q) })).sort((p, q) => p.sc - q.sc).slice(0, 8).find(({ q }) => !this.killer(by, q, [q.x, q.y], shell).blind)?.q;
        if (seen) best = pool.indexOf(seen);
      }
      const m = pool[best];
      take(m);
      sq.lost++;
      // A shell's burst: the first man's place, and the men near it after him (beyond 12 m of it, another shell; with
      // shell blasts on, beyond its class's reach). With them on, a man the burst before took too is its mate (m: 1).
      // (HITS-5: a burst lands when its round does; its mates fall with it)
      let mate = false, fresh = false;
      if (shell && by && (!burst || Math.hypot(m.x - burst[0], m.y - burst[1]) > reach)) { burst = this.shellSpot(by, m); burstL = undefined; fresh = true; }
      else if (bomb && burstL === undefined) fresh = true;
      else if (blast) mate = true;
      const lands = by ? this.killRound(by, sq, m, shell ? burst : undefined, mate, undefined, burstL) : undefined;
      if (fresh && burst) {
        burstL = lands;
        if (lands !== undefined && lands > b.t + 1e-6) { this.bursts.push([burst[0], burst[1], lands]); if (this.shellwise) this.hears(by, burst[0], burst[1], lands); } else this.duck(burst[0], burst[1]);
        if (bomb && by && !astray) { astray = true; this.strays(sq, by, burst, lands ?? b.t); }
      }
      if (m.doom !== undefined) continue;
      this.fallNow(sq, m);
    }
  }

  /** Where a shell from block `by` that takes man m bursts (thin): where he will be as it lands (HITS-5). */
  private shellSpot(by: LandUnit, m: Man): [number, number] {
    const { s, w } = this.killer(by, m, [m.x, m.y], true), sp = DR.rounds.speed[w as keyof typeof DR.rounds.speed];
    return s && sp ? this.ahead2(m, Math.hypot(s.x - m.x, s.y - m.y) / sp) : [m.x, m.y];
  }

  // ---- Stretcher bearers (release 2) ------------------------------------------------------------------------------
  //
  // Brian, 22 November 17:33Z; the design director's rulings Q4 and Q5 (18:36Z); LandBattle.bearers and LAND.bearers.
  // The rules count the bearers and the wounded (LandBattle.litter); the drill draws them, looks only. Of the men who
  // fall, the rules' share (1 - killed) lie wounded: a man of a section a light case at the rules' share, lying for his
  // dressing and up again once it is done and his block's strength has them back (thin, rise); the rest lie for the
  // bearers. The bearers are riflemen of the block (br), two to a stretcher, as many stretchers as the rules' bearers
  // carry cases at once (its army's share of its men over LAND.bearers.litter). A pair fetches the litter case fallen
  // earliest, lifts him and carries him head first to its aid post (LandBattle.aidOf) at LAND.bearers.pace, his place the
  // stretcher's middle, the front bearer 1.12 m ahead of him and the rear 1.35 m behind; he stays there (gone), and they
  // walk home. A block running, fled or gone sends no stretcher out; one on its way goes on. Every choice is the drill's
  // own dice: the men drawn and the fight are the same as without them.

  /** A man who falls, with the bearers on: wounded at the rules' share (else killed), a man of a section a light case at theirs. */
  private hurt(sq: Squad, m: Man): void {
    if (VEHICLE.has(m.role) || CREWED.has(m.role) || m.wd !== undefined) return;
    const B = LAND.bearers, u = sq.u;
    if (roll(this.seed, u.id, m.n, 71) >= 1 - killedShare(u.nat)) return;
    m.wd = this.b.t; m.pose = 'wounded';
    if (m.j !== undefined && roll(this.seed, u.id, m.n, 72) < B.light.share) { m.light = true; (sq.dressing ??= []).push(m); }
    else (sq.lying ??= []).push(m);
  }

  /** A man who falls, with the bearers off and Wounded you can see on (Drill.fallen): wounded at the one rate, else killed. */
  private lies(sq: Squad, m: Man): void {
    if (!this.fallen || sq.esc || VEHICLE.has(m.role) || CREWED.has(m.role) || m.wd !== undefined) return;
    if (roll(this.seed, sq.u.id, m.n, 507) >= 1 - KILLED_MEAN) return;
    m.wd = this.b.t; m.pose = 'wounded';
  }

  /** Its light cases whose dressing is done get up, up to n of them, the earliest hurt first, while its block fights. */
  private rise(sq: Squad, n: number): void {
    const u = sq.u, t = this.b.t, L = LAND.bearers.light, foot = LAND.speed.inf;
    if (!fighting(u) || !sq.dressing?.length) return;
    const walk = L.at > 0 ? L.at / (foot * L.out) + L.at / (foot * L.back) : 0;
    while (n > 0 && sq.dressing.length && sq.dressing[0].wd! + walk + L.dress <= t + 1e-9) {
      const m = sq.dressing.shift()!;
      m.light = undefined; m.fell = undefined; m.back = t; m.behind = true;
      m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; m.slotAt = [m.x, m.y]; m.until = t + 1;
      // His section's key man fallen meanwhile, he joins the nearest section still on its feet (as regroup).
      if (!this.memo(sq).keyOf.has(m.sec ?? m.k)) {
        const to = this.nearest(this.memo(sq).keys.filter((x) => !VEHICLE.has(x.role) && !CREWED.has(x.role)), m)?.[0];
        if (to) { m.sec = to.k; m.sub = undefined; m.lead = undefined; }
      }
      sq.memo = undefined;
      n--;
    }
  }

  /** A bearer named in a carry: his model and his place in it. */
  private byId(m: Man): number { return m.k * 1000 + (m.j ?? 0); }

  /**
   * Each step with the bearers on: its bearers picked (the first time), each pair free of a carry and on its feet sent
   * for the next litter case (its block fighting, its men down), and every carry moved on a step.
   */
  private litters(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, B = LAND.bearers, f = b.field;
    if (!sq.brs) {
      const cand = sq.men.filter((m) => m.j !== undefined && m.role === 'rifle' && !m.pr && !m.scout && !m.lead && m.fell === undefined)
        .sort((a, c) => roll(this.seed, u.id, a.n, 73) - roll(this.seed, u.id, c.n, 73) || a.n - c.n);
      const pairs = Math.min(Math.floor(cand.length / 2), Math.max(1, Math.round((bearerShare(u.nat) * sq.m0) / B.litter)));
      sq.brs = cand.slice(0, 2 * pairs);
      for (const m of sq.brs) m.br = true;
    }
    const carries = (sq.carries ??= []);
    // Free pairs out to the earliest fallen: by their places in the block's list, two by two.
    if (sq.lying?.length && fighting(u) && sq.down && sq.boarding === undefined) {
      const free = sq.brs.filter((m) => !m.job && this.stands(sq, m) && !CARRIED.has(m.pose));
      for (let i = 0; i + 1 < free.length && sq.lying.length; i += 2) {
        const man = sq.lying.shift()!, [ax, ay] = b.aidOf(u);
        const by = this.litterWay([man.x, man.y], [clamp(ax, 3, f.w - 3), clamp(ay, 3, f.h - 3)]), to = by[by.length - 1];
        const c: Carry = { man, front: free[i], rear: free[i + 1], stage: 'fetch', from: [man.x, man.y], to, way: bearing(man.x, man.y, by[0][0], by[0][1]), t0: t, t1: t, by, on: [[], []] };
        for (const m of [c.front, c.rear]) { m.job = c; m.aim = undefined; m.hidden = undefined; m.pose = 'walk'; m.v = B.pace; }
        carries.push(c);
        sq.memo = undefined;
      }
    }
    for (const c of carries) this.carryStep(sq, c);
    // A carry is done once both its bearers are home.
    if (carries.some((c) => c.front.job !== c && c.rear.job !== c)) sq.carries = carries.filter((c) => c.front.job === c || c.rear.job === c);
  }

  /**
   * A stretcher's way from where he lies to the aid post, or its bearers' to him or home: over a river by a deck that
   * stands (Ford.way), along the edge of it, and clear of the 3D field's houses; the corners it passes, the place it goes
   * to last (the aid post beside a house it would lie in). Walked through once as they set out, so the carry's length, and
   * so the time it gets there, is known when he is lifted, as the 3D game is told it. No river and no houses: straight.
   */
  private litterWay(from: [number, number], to: [number, number], G = LITTER): [number, number][] {
    const H = this.houses, F = this.ford, end = H?.out(to[0], to[1], G.r + G.gap, false) ?? to, legs: [number, number][] = [];
    if (F) {
      let [x, y] = from, kept: Parameters<Ford['way']>[4];
      for (let n = 0; n < 12; n++) {
        const w = F.way(x, y, end[0], end[1], kept);
        kept = w.kept;
        if (!w.legs) break;
        for (const l of w.legs) {
          if (l.k !== undefined && l.dir !== undefined && legs.length) {
            const R = F.runs[l.k], v = Math.max(0, R.half - DECK_EDGE);
            legs[legs.length - 1] = F.at(l.k, l.dir, 0, v); legs.push(F.at(l.k, l.dir, R.len, v));
          } else legs.push([l.x, l.y]);
        }
        const l = w.legs[w.legs.length - 1];
        if (Math.hypot(l.x - x, l.y - y) < 0.5) break;
        [x, y] = [l.x, l.y];
      }
    }
    legs.push([end[0], end[1]]);
    if (!H) return legs;
    const by: [number, number][] = [];
    let at = from;
    for (const l of legs) { by.push(...this.pastHouses(at, l, G)); at = by[by.length - 1]; }
    return by;
  }

  /** The corners of the 3D field's houses passed on foot from one place to another, that place last. Straight there where no way leads round. */
  private pastHouses(from: [number, number], to: [number, number], G: Girth): [number, number][] {
    const by: [number, number][] = [], who: { turn?: Turn } = {};
    let [x, y] = from, last: [number, number] | null = null;
    for (let n = Math.ceil(4 * Math.hypot(to[0] - x, to[1] - y)) + 200; ; n--) {
      const h = this.houses!.next(who, x, y, to[0], to[1], G), p = h ?? to, d = Math.hypot(p[0] - x, p[1] - y);
      if (n < 0 || (h && d < 1e-9)) return [to];
      // (where the way turns off for another corner, or for the place itself, is a corner of it)
      if (last && (last[0] !== p[0] || last[1] !== p[1])) by.push([x, y]);
      last = [p[0], p[1]];
      if (d > 0.5) { x += ((p[0] - x) / d) * 0.5; y += ((p[1] - y) / d) * 0.5; continue; }
      [x, y] = p;
      if (!h) break;
    }
    by.push(to);
    return by.filter((p, i) => i === by.length - 1 || Math.hypot(p[0] - (i ? by[i - 1][0] : from[0]), p[1] - (i ? by[i - 1][1] : from[1])) > 0.3);
  }

  /** A carry's step: the bearers walk to the man, lift him, carry him to the aid post and walk home. */
  private carryStep(sq: Squad, c: Carry): void {
    const u = sq.u, t = this.b.t, B = LAND.bearers, rate = TURN.foot * DT, [wx, wy] = fwd(c.way);
    const FRONT = 1.12, REAR = 1.35;
    // One step toward p at pace v, turning as he can (he turns before he goes), by the corners on his way: whether he is there.
    const stride = (m: Man, p: [number, number], v: number): boolean => {
      const on = c.on[m === c.front ? 0 : 1];
      if (!on.length && ((this.ford && !this.ford.clear(m.x, m.y, p[0], p[1])) || this.houses?.next({}, m.x, m.y, p[0], p[1], { ...CLEAR.gone, look: 2 * CLEAR.gone.look }))) on.push(...this.litterWay([m.x, m.y], p, CLEAR.gone));
      const q = on[0] ?? p, ddx = q[0] - m.x, ddy = q[1] - m.y, d = Math.hypot(ddx, ddy);
      if (d < 0.05) { m.went = 0; on.shift(); return !on.length && Math.hypot(p[0] - m.x, p[1] - m.y) < 0.05; }
      const want = Math.atan2(ddx, ddy);
      m.face = turnTo(m.face, want, rate);
      const s = Math.min(d, v * DT) * Math.max(0, Math.cos(wrap(want - m.face)));
      m.x += (ddx / d) * s; m.y += (ddy / d) * s; m.went = s / DT;
      if (s < d - 1e-9) return false;
      on.shift();
      return !on.length && Math.hypot(p[0] - m.x, p[1] - m.y) < 0.05;
    };
    const bearers = [c.front, c.rear];
    if (c.stage === 'fetch') {
      const at = (m: Man): [number, number] => (m === c.front ? [c.man.x + wx * FRONT, c.man.y + wy * FRONT] : [c.man.x - wx * REAR, c.man.y - wy * REAR]);
      let there = 0;
      // (the one there first kneels by him till the other comes: he trod the spot, walking)
      for (const m of bearers) { const by = stride(m, at(m), B.pace); if (by) there++; m.pose = by ? 'wait' : 'walk'; m.v = by ? 0 : B.pace; }
      if (there === 2) { c.stage = 'lift'; for (const m of bearers) { m.pose = 'wait'; m.v = 0; m.went = 0; } }
      return;
    }
    if (c.stage === 'lift') {
      // At his side, all three turned to the way (he is lifted head first, his head toward the front bearer).
      for (const m of [...bearers, c.man]) m.face = turnTo(m.face, c.way, rate);
      if (![...bearers, c.man].every((m) => Math.abs(wrap(m.face - c.way)) < 1e-6)) return;
      c.stage = 'carry'; c.t0 = t;
      let far = 0, px = c.man.x, py = c.man.y;
      for (const [x, y] of c.by) { far += Math.hypot(x - px, y - py); px = x; py = y; }
      c.t1 = Math.round((t + far / B.pace) * 1000) / 1000;
      c.from = [c.man.x, c.man.y];
      (c.man.cy ??= []).push([c.t0, c.t1, this.byId(c.front), this.byId(c.rear)]);
      c.man.pose = 'carried'; c.front.pose = 'stretcher_front'; c.rear.pose = 'stretcher_rear';
      for (const m of bearers) m.v = B.pace;
      return;
    }
    if (c.stage === 'carry') {
      // On to the next corner, and past it with what is left of the step; the stretcher swings round to it as it goes.
      let go = B.pace * DT;
      while (go > 1e-9 && c.by.length) {
        const [x, y] = c.by[0], left = Math.hypot(x - c.man.x, y - c.man.y), s = Math.min(left, go);
        if (left > 1e-9) { c.man.x += ((x - c.man.x) / left) * s; c.man.y += ((y - c.man.y) / left) * s; }
        go -= s;
        if (s < left - 1e-9) break;
        c.by.shift();
      }
      const next = c.by[0] ?? c.to;
      if (Math.hypot(next[0] - c.man.x, next[1] - c.man.y) > 0.1) c.way = turnTo(c.way, bearing(c.man.x, c.man.y, next[0], next[1]), SWING * DT);
      const [ax, ay] = fwd(c.way);
      c.man.spot = [c.man.x, c.man.y]; c.man.face = c.way;
      c.front.x = c.man.x + ax * FRONT; c.front.y = c.man.y + ay * FRONT;
      c.rear.x = c.man.x - ax * REAR; c.rear.y = c.man.y - ay * REAR;
      for (const m of bearers) { m.face = c.way; m.went = B.pace; }
      if (c.by.length) return;
      // At the aid post: he is set down there, and the bearers walk home.
      c.man.gone = t; c.man.pose = 'wounded';
      c.stage = 'home'; c.on = [[], []];
      for (const m of bearers) { m.pose = 'walk'; m.v = B.pace; }
      return;
    }
    // Home: back into the block's ground, where its drill takes them up again. A block gone off the field takes them with it.
    for (const m of bearers) {
      if (m.job !== c) continue;
      const p = this.leash(sq, [m.x, m.y], -4);
      if (!live(u) || stride(m, p, B.pace)) {
        m.job = undefined; m.pose = 'wait'; m.v = 0; m.went = 0; m.spot = [m.x, m.y]; m.slotAt = [m.x, m.y]; m.until = t + 1;
        sq.memo = undefined;
      }
    }
  }

  // ---- What the block is doing ------------------------------------------------------------------------------------

  /**
   * A block's way and pace as its men see them. On a clear march they are the ground of the last half second. A block
   * jostled by those about it makes its ground in shoves, to and fro: its way and pace are what it made over all of
   * MOUNT.span. One held up (ordered on, but the block in front stands or crosses its way, and the rules shove the two of
   * them about; JAM) makes next to none: its men halt till it gets on. (They took each shove for a march: every one of
   * them ran three steps to the rear, three to a flank and three on, for as long as the tanks before them stood.)
   */
  private gait(sq: Squad, span: number, moved: number): void {
    const pace = span > 0 ? sq.trod / span : 0, straight = pace >= JAM.pace && sq.phase !== 'flee' ? sq.net / pace : 1;
    if (straight > (sq.stuck ? JAM.off : JAM.on)) { sq.jam = Math.max(0, sq.jam - DT); sq.stuck = false; }
    else if ((sq.jam += DT) > JAM.after) { sq.stuck = true; sq.jam = JAM.after; }
    const [x, y] = straight < JAM.clear && !this.setOff(sq) ? [sq.wx, sq.wy] : [sq.vx, sq.vy], v = Math.hypot(x, y);
    sq.speed = sq.stuck ? 0 : v;
    if (moved > 0.05 && sq.speed > 0.1) sq.heading = Math.atan2(x, y);
  }

  /**
   * Whether a block has gone one way for JAM.sure seconds now: it has turned about, or is driven straight back, and its
   * men are to see that at once. Over all of MOUNT.span a single turn looks like shoves to and fro.
   */
  private setOff(sq: Squad): boolean {
    const g = sq.track, n = g.length, k = Math.max(0, n - 2 * (Math.round(JAM.sure / DT) + 1));
    let trod = 0;
    for (let i = k; i + 3 < n; i += 2) trod += Math.hypot(g[i + 2] - g[i], g[i + 3] - g[i + 1]);
    return trod >= JAM.pace * JAM.sure && Math.hypot(g[n - 2] - g[k], g[n - 1] - g[k + 1]) >= JAM.clear * trod;
  }

  private phaseOf(sq: Squad): Phase {
    const b = this.b, u = sq.u;
    if (!live(u)) return 'gone';
    if (u.state === 'routing') return 'flee';
    if (u.order?.kind === 'withdraw' || u.gives || u.fellBack) return 'fallback';
    if (sq.ran && u.state === 'wavering') return 'rally';
    // (on the move till it all but stands, and halted till it makes ground again: one edging along at the bound changed its
    // mind every second, its men up and down with it)
    const moving = !!u.order && sq.speed > (ON_THE_MOVE.has(sq.phase) ? 0.4 : 0.8);
    const near = this.nearestGap(u);
    if (u.kind === 'art') return moving || this.swept(sq) ? 'limbered' : 'battery';
    const hot = sq.harm > DR.pin.harm * this.pinScale(u) || b.t - sq.shelledAt < DR.pin.shelled;
    if (u.state === 'wavering' && (u.engaged !== undefined || hot)) return 'pinned';
    // The drill book: a steady block under fire fights on, each group's heads down by the fire landing near it.
    if (hot && !moving && u.kind !== 'arm') return this.byBook && u.engaged !== undefined && u.state === 'steady' ? 'fight' : 'pinned';
    if (u.engaged !== undefined) return moving ? 'bound' : 'fight';
    if (moving) {
      if (near < DR.ranges.bound || sq.harm > 0.0005) return 'bound';
      return near < DR.ranges.column ? 'deploy' : 'column';
    }
    // The main effort lying at its start line under its guns (ai.ts: the plan's 'guns' phase).
    const P = b.plan[u.side];
    if (P && P.phase === 'guns' && P.role[u.id] === 'main' && !u.taken && near < DR.ranges.column) return 'startline';
    if (u.reserve === 'held' && near > 250) return 'rest';
    return near < DR.ranges.column || u.side === 'def' ? 'hold' : 'rest';
  }

  /**
   * A support team at work whose block goes on with no order: friends coming through it push it along with them, up to a
   * hundred metres (sim.spread). Once its weapons stand well off their places in its line, its crews take them up and go
   * with it, and set them up where it comes to rest. (Left at work, each made for the place it had been set up at while
   * the block's ring drew it after the block, so its crew ran three steps and dropped on one knee twice a second.)
   */
  private swept(sq: Squad): boolean {
    const u = sq.u;
    if (!this.teamwork || (u.team !== 'mg' && u.team !== 'mor') || u.order || sq.speed <= (sq.phase === 'limbered' ? 0.4 : 0.8)) return false;
    if (sq.phase === 'limbered') return true;
    return this.up(sq).some((g) => {
      if (!CREWED.has(g.role)) return false;
      const [a, l] = this.slot(sq, g, 'line'), s = toWorld(u, u.face, a, l);
      return Math.hypot(s[0] - g.x, s[1] - g.y) > DR.teamwork.lag;
    });
  }

  /** How readily its men go to ground: raw troops sooner, veterans later. */
  private pinScale(u: LandUnit): number { return 1 / DR.xp.pinned[this.band(u)]; }
  private band(u: LandUnit): 0 | 1 | 2 { return u.xp < DR.xp.raw ? 0 : u.xp >= DR.xp.veteran ? 2 : 1; }
  // ---- Experience you can see (Drill.seasoned): its helpers follow this line ----
  private nums(u: LandUnit): Nums {
    const s = this.b.style[u.side];
    return DR.style[s && this.b.ai[u.side] ? s.id : 'plain'];
  }

  /** Metres from this block's edge to the nearest enemy that is still fighting. */
  private nearestGap(u: LandUnit): number {
    let g = Infinity;
    for (const e of this.b.units) if (e.side !== u.side && fighting(e) && !e.hid) g = Math.min(g, this.b.gap(u, e));
    return g;
  }

  /**
   * Squad life (AI-15; Brian's rule that men under the enemy's rifles do not stroll upright across open ground): which
   * of a block's men on foot are bent low now (Man.low). A man is, on open ground (OPEN_GROUND) within his own share of
   * DR.life.crouch.range of a fighting enemy block (0.85 to 1.15 of it, by his own dice), his own block not hidden, and
   * not in a rout; each takes it up, or stands up again, his own moment, 0 to DR.life.crouch.lag seconds after it holds
   * for him, never his squad all at once. Looks only: what he does is untouched, only the gait he is drawn in (view, Drill.bentLow).
   */
  private lowNow(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, C = DR.life.crouch;
    const near: LandUnit[] = [];
    if (!u.hid && sq.phase !== 'flee' && live(u))
      for (const e of b.units) if (e.side !== u.side && fighting(e) && b.gap(u, e) <= C.range * 1.15 + Math.max(u.w, u.d)) near.push(e);
    for (const m of sq.men) {
      if (m.fell !== undefined || VEHICLE.has(m.role) || CREWED.has(m.role) || m.job) { m.low = undefined; m.lowAt = undefined; continue; }
      let want = false;
      if (near.length && OPEN_GROUND.has(groundOf(b.field, m.x, m.y))) {
        const reach = C.range * (0.85 + 0.3 * roll(this.seed, u.id, m.n, 508));
        for (const e of near) if (Math.hypot(e.x - m.x, e.y - m.y) - Math.max(e.w, e.d) / 2 <= reach) { want = true; break; }
      }
      if (want === (m.low === true)) { m.lowAt = undefined; continue; }
      if (m.lowAt === undefined) m.lowAt = t;
      if (t - m.lowAt >= C.lag * roll(this.seed, u.id, m.n, 509)) { m.low = want ? true : undefined; m.lowAt = undefined; }
    }
  }

  /**
   * Squad life (AI-15): the gait a man bent low is drawn in: walking, at the creep (at a pace over DR.life.crouch.pace,
   * the advance's crouched run); running, the advance's crouched run, but for a man whose own rush goes head up (a share
   * DR.life.crouch.upright of them at any time, each for a spell of his own: Drill.upright's spells).
   */
  private bentLow(sq: Squad, m: Man): Pose {
    if (m.pose === 'walk') return (m.went ?? 0) > DR.life.crouch.pace ? 'advance' : 'creep';
    if (m.pose === 'run') return this.upright(sq, m, DR.life.crouch.upright) ? 'run' : 'advance';
    return m.pose;
  }

  /** What the block faces: who it fights, else its order's target, else the nearest enemy, else nothing. */
  private threat(u: LandUnit): LandUnit | null {
    const b = this.b;
    if (u.engaged !== undefined) { const e = b.unit(u.engaged); if (e && live(e)) return e; }
    if (u.order?.target !== undefined) { const e = b.unit(u.order.target); if (e && live(e)) return e; }
    let best: LandUnit | null = null, d = 1500;
    for (const e of b.units) if (e.side !== u.side && fighting(e) && !e.hid) { const g = b.gap(u, e); if (g < d) { d = g; best = e; } }
    return best;
  }
  private threatDir(sq: Squad): [number, number] {
    const u = sq.u, e = this.threat(u);
    if (!e) return fwd(u.face);
    const d = Math.hypot(e.x - u.x, e.y - u.y) || 1;
    return [(e.x - u.x) / d, (e.y - u.y) / d];
  }

  // ---- The drill book (tactics.ts) -----------------------------------------------------------------------------------

  /** Its groups' middles now; then the rounds fired at it since its last think are felt (suppression). */
  private feel(sq: Squad): void {
    const u = sq.u, mids = new Map<number, [number, number]>(), n = new Map<number, number>();
    if (live(u)) for (const m of this.memo(sq).stand) {
      if (VEHICLE.has(m.role)) continue;
      const g = grp(m), c = mids.get(g);
      if (c) { c[0] += m.x; c[1] += m.y; } else mids.set(g, [m.x, m.y]);
      n.set(g, (n.get(g) ?? 0) + 1);
    }
    for (const [g, c] of mids) { const k = n.get(g) ?? 1; c[0] /= k; c[1] /= k; }
    sq.mids = mids;
    this.sup.feel(u.id, this.b.t, this.band(u), this.shots, mids);
  }

  /** A man's group's suppression now (none with the book off). */
  private supOf(sq: Squad, m: Man): number { return this.byBook ? this.sup.level(sq.u.id, grp(m), this.b.t) : 0; }

  /** Whether his group's heads are down (its suppression over BOOK.suppress.down). */
  private downed(sq: Squad, m: Man): boolean { return this.byBook && this.supOf(sq, m) > BOOK.suppress.down; }

  /** How a block bounds: by its army's school at its experience, or all together where its general's style is a wave. */
  private boundFor(sq: Squad, N: Nums): Bound { return boundOf(sq.u.nat, this.band(sq.u), N.wave); }

  /**
   * A block's fire-and-movement cycle by its bound: how long a man is up in a rush, his turn's slot (his rush and the
   * pause before the next turn's), and the whole cycle (its turns). A wave keeps its style's rush and halt.
   */
  private cycle(sq: Squad, N: Nums, bound: Bound): { rush: number; slot: number; cyc: number } {
    if (bound === 'wave') { const cyc = N.rush + N.halt; return { rush: N.rush, slot: cyc, cyc }; }
    const rush = BOOK.rush[this.band(sq.u)], slot = rush + BOOK.gap;
    return { rush, slot, cyc: turns(bound) * slot };
  }

  /**
   * His turn in the cycle (tactics.ts turnOf): by his squad in his platoon (its headquarters with the leading squad), or
   * by his section where the men are drawn as sections.
   */
  private turnFor(sq: Squad, m: Man, bound: Bound): number {
    const key = this.memo(sq).keyOf.get(m.sec ?? m.k);
    const plat = key ? !!key.plat : sq.tier === 2 && m.role === 'rifle';
    const squads = plat ? platoonOf(sq.u.nat).squads : 0, s = plat ? m.sub ?? 0 : m.sec ?? m.k;
    return turnOf(bound, m.role === 'mg', s, plat && s >= squads);
  }

  /** A block's most dangerous men to foot coming at it, standing now: its machine guns, anti-tank teams, guns and mortars. */
  private priority(eq: Squad): Man[] {
    const t = this.b.t, c = this.priMemo.get(eq.u.id);
    if (c && c.t === t) return c.men;
    const men = live(eq.u) ? this.memo(eq).stand.filter((x) => x.role === 'mg' || x.role === 'hmg' || x.role === 'at' || x.role === 'gun' || x.role === 'mortar') : [];
    this.priMemo.set(eq.u.id, { t, men });
    return men;
  }

  /** Where a side's tanks stand this step. */
  private tanksOf(side: Side): [number, number][] {
    const t = this.b.t;
    if (this.tankMemo.t !== t) this.tankMemo = { t, at: {} };
    let at = this.tankMemo.at[side];
    if (!at) {
      at = [];
      for (const sq of this.squads.values()) if (sq.u.side === side && sq.u.kind === 'arm' && live(sq.u)) for (const m of this.memo(sq).stand) if (m.role === 'tank') at.push([m.x, m.y]);
      this.tankMemo.at[side] = at;
    }
    return at;
  }

  /** The place of the man of 'of' nearest p (within a reach). */
  private nearestOf(of: Man[], p: [number, number], within = Infinity): [number, number] | undefined {
    let best: Man | undefined, d = within;
    for (const o of of) { const dd = Math.hypot(o.x - p[0], o.y - p[1]); if (dd < d) { d = dd; best = o; } }
    return best ? [best.x, best.y] : undefined;
  }

  /**
   * Where a man covering his mates aims (the drill book): three times in five at the enemy's weapons that would cut them
   * down as they rush (its machine guns, anti-tank teams, guns), the nearest of them; near friendly tanks, at its tank
   * hunters first; else at the nearest man of the block he fights. 'away': his fire lifted off the enemy's near edge,
   * where his own assault is closing, onto the man nearest that point.
   */
  private aimFor(sq: Squad, m: Man, e: LandUnit | null, away?: [number, number]): [number, number] | undefined {
    if (!this.byBook || !e) return this.aimAt(m, e);
    const eq = this.squads.get(e.id), t = this.b.t;
    if (!eq) return this.aimAt(m, e);
    if (away) { const p = this.nearestOf(this.memo(eq).stand, away); return p && this.sees(m, p) ? p : this.aimAt(m, e); }
    const pri = this.priority(eq);
    if (pri.length && roll(this.seed, sq.u.id, m.n, Math.floor(t / 6), 91) < 0.6) {
      const near = this.tanksOf(sq.u.side).some(([x, y]) => Math.abs(x - m.x) < 120 && Math.abs(y - m.y) < 120);
      const at = near ? pri.filter((x) => x.role === 'at') : [];
      const p = this.nearestOf(at.length ? at : pri, [m.x, m.y], 700);
      if (p && this.sees(m, p)) return p;
    }
    return this.aimAt(m, e);
  }

  /**
   * Where a tank aims (the drill book): where her own foot is fighting the foot block she fires on, at what pins them (its
   * machine guns, anti-tank teams and guns: the targets the infantry point out to her); else the nearest of it.
   */
  private tankAim(sq: Squad, m: Man, e: LandUnit | null): [number, number] | undefined {
    if (!this.byBook || !e || e.kind === 'arm') return this.aimAt(m, e);
    const b = this.b, eq = this.squads.get(e.id);
    if (!eq || !b.units.some((f) => f.side === sq.u.side && fighting(f) && FOOT_KINDS.includes(f.kind) && b.gap(f, e) < 300)) return this.aimAt(m, e);
    const p = this.nearestOf(this.priority(eq), [m.x, m.y], 1000);
    return p && this.sees(m, p) ? p : this.aimAt(m, e);
  }

  /**
   * Where a gun, a mortar or a support team's machine gun aims at block e: anywhere in it, until friendly foot comes
   * within BOOK.lift of it (the drill book's lift and shift); then the guns and mortars lift into its depth, beyond its far
   * side, and the machine guns shift to its far half, clear of their own men.
   */
  private liftAim(sq: Squad, g: Man, e: LandUnit, kind: 'gun' | 'mortar' | 'mg'): [number, number] {
    const b = this.b, u = sq.u, t = b.t;
    const r1 = roll(this.seed, u.id, g.n, t), r2 = roll(this.seed, u.id, g.n, t, 1);
    const plain: [number, number] = [e.x + (r1 - 0.5) * e.w * 0.6, e.y + (r2 - 0.5) * e.d * 0.6];
    if (!this.byBook) return plain;
    let near: LandUnit | null = null, gap = BOOK.lift[kind];
    for (const f of b.units) if (f.side === u.side && fighting(f) && FOOT_KINDS.includes(f.kind)) { const d = b.gap(f, e); if (d < gap) { gap = d; near = f; } }
    if (!near) return plain;
    const dx = e.x - near.x, dy = e.y - near.y, dd = Math.hypot(dx, dy) || 1, ax = dx / dd, ay = dy / dd;
    const deep = kind === 'mg' ? e.d * 0.3 : Math.max(e.w, e.d) / 2 + BOOK.lift.deep, across = (r1 - 0.5) * e.w * 0.6;
    return [clamp(e.x + ax * deep - ay * across, 1, b.field.w - 1), clamp(e.y + ay * deep + ax * across, 1, b.field.h - 1)];
  }

  /**
   * The assault (the drill book): the whole squads of the platoons nearest the flank it works onto, their riflemen (and
   * their guns, where the school takes them in), up to nA men.
   */
  private flankPlatoons(sq: Squad, men: Man[], nA: number, gunStays: boolean): Set<Man> {
    const keys = this.memo(sq).keys.filter((k) => k.role === 'rifle'), across = new Map<number, number>();
    for (const k of keys) across.set(k.k, this.slot(sq, k, 'line')[0] * sq.flank);
    keys.sort((a, c) => (across.get(c.k) ?? 0) - (across.get(a.k) ?? 0) || a.k - c.k);
    const out = new Set<Man>();
    for (const k of keys) {
      if (out.size >= nA) break;
      for (const m of men) if ((m.sec ?? m.k) === k.k && (m.role === 'rifle' || m.role === 'sapper' || (!gunStays && m.role === 'mg'))) out.add(m);
    }
    return out;
  }

  /** A defence's counter-attack (the drill book): the riflemen of its platoons in the second row. */
  private rearPlatoons(sq: Squad, men: Man[]): Set<Man> {
    const keys = this.memo(sq).keys.filter((k) => k.role === 'rifle'), out = new Set<Man>();
    if (!keys.length) return out;
    const ls = keys.map((k) => this.slot(sq, k, 'line')[1]), top = Math.max(...ls);
    const rear = new Set(keys.filter((_, i) => ls[i] < top - 3).map((k) => k.k));
    for (const m of men) if (rear.has(m.sec ?? m.k) && (m.role === 'rifle' || m.role === 'sapper')) out.add(m);
    return out;
  }


  // ---- Squad life (DR.life) -------------------------------------------------------------------------------------------
  // Brian, 25 November 2026, 13:40Z: "i dont want all the soldiers of a squad doing the exact same thing at the same
  // time. I want them to work together and look real as individuals apart of a squad". A squad still does one thing
  // together; each man does his own part of it in his own time. All of it the drill's own dice (looks only).

  /**
   * His buddy team in his group (a section, or a platoon's squad): [its number, the group's teams, his place among the
   * group's men]. Its leader with the rifleman at his elbow; its machine gun (its number twos keep by it: pairs); the
   * rest two by two along each arm of the wedge, neighbours together, an odd man with the pair beside him. Worked out
   * with the block's men on their feet (memo), so a team that loses a man closes up with the next.
   */
  private teamOf(sq: Squad, m: Man): [number, number, number] {
    const M = this.memo(sq);
    if (!M.teams) {
      M.teams = new Map();
      const groups = new Map<number, Man[]>();
      for (const x of M.up) {
        if (VEHICLE.has(x.role) || CREWED.has(x.role) || x.role === 'officer' || x.role === 'holder') continue;
        const g = grp(x);
        let l = groups.get(g);
        if (!l) groups.set(g, (l = []));
        l.push(x);
      }
      for (const men of groups.values()) {
        // (its leader first: the key man of his own squad, a platoon squad's own leader; the rest in their order)
        const head = (x: Man): number => (x.j === undefined || x.lead ? 0 : 1);
        men.sort((a, c) => head(a) - head(c) || (a.j ?? 0) - (c.j ?? 0));
        const guns = men.filter((x) => x.role === 'mg'), rest = men.filter((x) => x.role !== 'mg');
        const teams: Man[][] = [];
        if (rest.length) teams.push(rest.slice(0, 2));
        // (inSection: after the leader the riflemen stand alternately on either arm, so every second man is a neighbour)
        const arms: [Man[], Man[]] = [[], []];
        rest.slice(2).forEach((x, i) => arms[i % 2].push(x));
        const pairs: [Man[][], Man[][]] = [[], []];
        arms.forEach((arm, a) => {
          for (let i = 0; i < arm.length; i += 2) pairs[a].push(arm.slice(i, i + 2));
          const last = pairs[a][pairs[a].length - 1];
          if (last && last.length === 1 && pairs[a].length > 1) { pairs[a].pop(); pairs[a][pairs[a].length - 1].push(last[0]); }
        });
        for (const g of guns) teams.push([g]);
        // (the arms' pairs turn about: one from the left, one from the right)
        for (let i = 0; i < Math.max(pairs[0].length, pairs[1].length); i++) for (const a of [0, 1]) if (pairs[a][i]) teams.push(pairs[a][i]);
        teams.forEach((team, ti) => { for (const x of team) M.teams!.set(x, [ti, teams.length, men.indexOf(x)]); });
      }
    }
    return M.teams.get(m) ?? [0, 1, 0];
  }

  /**
   * Squad life: when in his squad's turn of cycle n his own buddy team rises (seconds after the turn begins) and how
   * long his own rush lasts. The squad's teams go one after another over DR.life.rush.spread turns, each cycle in a
   * fresh order (where a squad moves as one body round its gun, the gun still goes first), so some of a squad are always
   * down firing while its others run. A wave's teams rise within a second or so: it is a wave.
   */
  private rushOf(sq: Squad, m: Man, n: number, bk: { rush: number; slot: number; cyc: number }, bound: Bound): [number, number] {
    const L = DR.life.rush, u = sq.u, [ti, nT] = this.teamOf(sq, m), wave = bound === 'wave';
    const lo = wave ? 0.7 : L.len[0], hi = wave ? 1 : L.len[1];
    const len = bk.rush * (lo + (hi - lo) * roll(this.seed, u.id, m.n, n, 103));
    const W = Math.max(0, Math.min(wave ? L.wave : L.spread * bk.slot, bk.cyc - bk.rush * hi - 0.35));
    const ord = nT <= 1 || (bound === 'body' && m.role === 'mg') ? 0 : (ti + Math.floor(roll(this.seed, u.id, grp(m), n, 101) * nT)) % nT;
    return [(ord / Math.max(1, nT)) * W + 0.3 * roll(this.seed, u.id, m.n, n, 102), len];
  }

  /** Squad life: his team's share of the way round his group's teams (0 to 1), and a little of his own. */
  private teamShare(sq: Squad, m: Man): number {
    const [ti, nT] = this.teamOf(sq, m);
    return (ti + 0.5 * roll(this.seed, sq.u.id, m.n, 104)) / Math.max(1, nT);
  }

  /**
   * Squad life: no squad takes up a new order in one moment. When its block's phase changes, each man is given his own
   * moment to take it up (DR.life.react): going to ground as fire comes, each as he sees it (raw men slower); getting up
   * to move, the leader's team first and the rest by teams; taking their firing places as it halts; falling back, the gun
   * team last; a rout, a few first and then the rest; gathering to rally. Leaders act at once. Till his moment a man goes
   * on with what he was at: returned, each such man and what he was at, to be put back once his block's drill has run
   * (think). A man whose moment has just come takes the phase up as on its first think (fresh).
   */
  private lags(sq: Squad, was: Phase): [Man, Partial<Man>][] | null {
    const t = this.b.t, u = sq.u, ph = sq.phase, R = DR.life.react, up = this.memo(sq).up;
    this.freshNow.clear();
    // A block whose phase flickers (creeping forward in a firefight it flips between fight and bound each half second) is
    // given no fresh lags: a change within 'calm' seconds of the last is taken up by all at once, as without squad life,
    // and the moments already set run out. Else every flip would set each man's moment back and hold him for as long
    // as the flicker lasts.
    if (sq.since === t && was !== ph && (sq.lastFor === undefined || sq.lastFor >= R.calm)) {
      const still = (p: Phase): boolean => p === 'hold' || p === 'rest' || p === 'startline' || p === 'fight' || p === 'pinned' || p === 'rally';
      const kind: 'ground' | 'up' | 'settle' | 'back' | 'break' | 'rally' | null = ph === 'flee' ? 'break' : ph === 'fallback' ? 'back' : ph === 'rally' ? 'rally' : ph === 'pinned' ? 'ground'
        : (ph === 'bound' || ph === 'fight') && (was === 'column' || was === 'deploy') ? 'ground'
        : (ph === 'column' || ph === 'deploy' || ph === 'bound') && still(was) ? 'up'
        : still(ph) ? 'settle' : null;
      for (const m of up) {
        m.lagTo = undefined;
        if (!kind || VEHICLE.has(m.role) || CREWED.has(m.role) || m.role === 'holder' || m.role === 'officer') continue;
        const [lo, hi] = R[kind], [ti, nT] = this.teamOf(sq, m), r = roll(this.seed, u.id, m.n, Math.round(t * 2), 105);
        let lag = lo + (hi - lo) * r * (kind === 'ground' && this.band(u) === 0 ? R.raw : 1);
        if (kind === 'up') lag = lo + (hi - lo) * ((ti + 0.6 * r) / Math.max(1, nT));
        else if (kind === 'back') lag = m.role === 'mg' ? hi : lo + (hi - lo) * 0.8 * r;
        // Leaders act at once (a rout has none).
        if (kind !== 'break' && (m.lead || (m.j === undefined && m.role !== 'mg'))) lag = Math.min(lag, 0.2);
        if (lag >= 0.25) m.lagTo = t + lag;
      }
    }
    let held: [Man, Partial<Man>][] | null = null;
    for (const m of up) {
      if (m.lagTo === undefined) continue;
      if (t >= m.lagTo - 1e-6) { m.lagTo = undefined; this.freshNow.add(m); continue; }
      (held ??= []).push([m, whatHeIsAt(m)]);
    }
    return held;
  }

  /**
   * The men of a block who went to ground or got up a moment ago (BODY), and what each is at: put back to it where this
   * look would have them up or down again at once (keepsTo). A block's looks come twice a second, and a man who dropped
   * at one and was called on at the next threw himself down and was on his feet again within half a second, thousands of
   * times a battle.
   */
  private lately(sq: Squad): [Man, Partial<Man>][] | null {
    if (!isFoot(sq.u) || sq.boarding !== undefined || sq.hop !== undefined || sq.phase === 'flee') return null;
    const t = this.b.t;
    let list: [Man, Partial<Man>][] | null = null;
    for (const m of sq.men) if (m.tallAt !== undefined && m.fell === undefined && !m.job && t - m.tallAt < (m.sank ? BODY.down : m.rose ? BODY.up : 0)) (list ??= []).push([m, whatHeIsAt(m)]);
    return list;
  }
  private keepsTo(sq: Squad, lately: [Man, Partial<Man>][]): void {
    if (sq.phase === 'flee' || sq.phase === 'gone' || sq.boarding !== undefined || sq.hop !== undefined) return;
    // (one just up goes down again at once only where the fire is on his block)
    const t = this.b.t, hit = sq.phase === 'pinned';
    for (const [m, was] of lately) {
      if (m.fell !== undefined || m.job || CARRIED.has(m.pose) || (m.sank ? tallOf(m.pose) <= m.tall! : hit || tallOf(m.pose) >= m.tall!)) continue;
      // (told to take his block's new phase up: he is told again at his next look, as if his moment for it came then)
      if (this.life && this.fresh(sq, m)) m.lagTo = t + 0.5;
      Object.assign(m, was);
    }
  }

  /** How high each man on foot is drawn now, since when, and whether he went down or got up to it (keepsTo). */
  private heights(sq: Squad): void {
    if (!isFoot(sq.u)) return;
    for (const m of sq.men) {
      const h = tallOf(m.pose);
      if (h === m.tall) continue;
      m.sank = m.tall !== undefined && h < m.tall && !CARRIED.has(m.pose);
      m.rose = m.tall !== undefined && h > m.tall && !CARRIED.has(m.pose);
      m.tall = h; m.tallAt = this.b.t;
    }
  }

  /** Whether a man takes his block's phase up this think: its first, or (squad life) his own moment for it just come. */
  private fresh(sq: Squad, m: Man): boolean { return sq.since === this.b.t || this.freshNow.has(m); }

  /**
   * Squad life: the stance a man holds or waits in (DR.life.watch), where the plain drill has a whole line kneeling
   * alike. A machine gun lies at its gun. A leader kneels, his glasses up a share of the time (lying to use them). Two
   * of each squad are its sentries, kneeling and watching, the duty passing on. The rest by what shelters each: most
   * lie in the open, more kneel behind a bank or in a wood, most stand to at a parapet or a window; far from the enemy
   * some stand easy. Each keeps his stance a spell of his own, so no two change together.
   */
  /** Squad life: the men of a group who can stand sentry (on foot, not its leader, not its gun), in their order. */
  private sentryList(sq: Squad, g: number): Man[] {
    const M = this.memo(sq);
    let l = (M.sentries ??= new Map<number, Man[]>()).get(g);
    if (!l) {
      l = M.up.filter((x) => grp(x) === g && !VEHICLE.has(x.role) && !CREWED.has(x.role) && x.role !== 'holder' && x.role !== 'officer' && x.role !== 'mg' && !(x.lead || (x.j === undefined && !!x.hasSec)));
      l.sort((a, c) => (a.j ?? 0) - (c.j ?? 0));
      M.sentries.set(g, l);
    }
    return l;
  }
  private watchPose(sq: Squad, m: Man, near: number, plain: Pose): Pose {
    if (!this.life || VEHICLE.has(m.role) || CREWED.has(m.role) || m.role === 'holder' || m.role === 'officer') return plain;
    m.sentry = undefined;
    if (m.role === 'mg') return 'hide';
    const W = DR.life.watch, u = sq.u, t = this.b.t, g = grp(m);
    if (m.lead || (m.j === undefined && !!m.hasSec)) {
      const win = Math.floor((t + 8 * roll(this.seed, u.id, m.n, 111)) / 8);
      return roll(this.seed, u.id, m.n, win, 112) < W.glasses ? 'observe' : 'wait';
    }
    // The duty passes round the men who can stand it (not the leader, nor the gun), one place on each turn, so every one
    // of them serves and no turn falls on a man who cannot.
    const can = this.sentryList(sq, g), n = can.length, at = can.indexOf(m);
    const turn = W.turn[0] + (W.turn[1] - W.turn[0]) * roll(this.seed, u.id, g, 113), rota = Math.floor((t + turn * roll(this.seed, u.id, g, 114)) / turn);
    for (let k = 0; k < W.sentries && n > W.sentries && at >= 0; k++) if ((rota + Math.floor((k * n) / W.sentries)) % n === at) { m.sentry = true; return 'wait'; }
    const keep = W.keep[0] + (W.keep[1] - W.keep[0]) * roll(this.seed, u.id, m.n, 115), win = Math.floor((t + keep * roll(this.seed, u.id, m.n, 116)) / keep);
    if (near >= W.far && roll(this.seed, u.id, m.n, win, 118) < W.easy) return 'idle';
    const lying = this.bare(m) ? W.open : m.cover === 'works' || m.cover === 'building' ? W.works : m.cover === 'woods' || m.cover === 'rock' || m.cover === 'wreck' || m.cover === 'rough' || m.cover === 'crest' ? W.cover : W.open;
    return roll(this.seed, u.id, m.n, win, 117) < lying ? 'hide' : 'wait';
  }

  /**
   * Squad life: how far off the way to the enemy a man watching looks now (radians, to his right; DR.life.scan): his own
   * lean, and a fresh look every few seconds of his own, a sentry sweeping the whole arc, the rest a part of it, a man
   * lying less; a leader looks round along his line to his men now and then.
   */
  private scan(sq: Squad, m: Man): number {
    const S = DR.life.scan, u = sq.u, t = this.b.t;
    const every = S.every[0] + (S.every[1] - S.every[0]) * roll(this.seed, u.id, m.n, 132), win = Math.floor((t + every * roll(this.seed, u.id, m.n, 133)) / every);
    const low = m.pose === 'hide' || m.pose === 'observe';
    if (!low && (m.lead || (m.j === undefined && !!m.hasSec)) && roll(this.seed, u.id, m.n, win, 134) < S.back) return (roll(this.seed, u.id, m.n, win, 135) < 0.5 ? -1 : 1) * (1.5 + 0.9 * roll(this.seed, u.id, m.n, win, 136));
    const share = low ? S.lying : m.sentry ? 1 : S.rest;
    return (roll(this.seed, u.id, m.n, 131) - 0.5) * 2 * S.own * (low ? 0.5 : 1) + (roll(this.seed, u.id, m.n, win, 137) - 0.5) * 2 * S.arc * share;
  }

  /**
   * Squad life: the battle time till which a man firing from the line has broken off (DR.life.pause: a fresh clip, a look
   * for his target; a machine gun's new belt or hot barrel), or none while he fires. Each man's spells are his own.
   */
  private pauseOf(sq: Squad, m: Man): number | undefined {
    if (!this.life) return undefined;
    const P = DR.life.pause, u = sq.u, t = this.b.t, gun = m.role === 'mg';
    const [e0, e1] = gun ? P.gun : P.every, [f0, f1] = gun ? P.gunFor : P.for;
    const every = e0 + (e1 - e0) * roll(this.seed, u.id, m.n, 141), at = t + every * roll(this.seed, u.id, m.n, 142), win = Math.floor(at / every);
    const len = f0 + (f1 - f0) * roll(this.seed, u.id, m.n, win, 143), ph = at - win * every;
    // (what is left of it when he comes to look is not worth coming off his sights for)
    return ph < len && len - ph > 0.8 ? t + (len - ph) : undefined;
  }

  /**
   * Squad life: no line on the move is dressed as on parade. Each man drifts a few paces ahead of and behind his place
   * and a little to either side of it, slowly, in his own time (DR.life.drift): [metres across, metres along] now.
   */
  private drift(sq: Squad, m: Man): [number, number] {
    const D = DR.life.drift, u = sq.u;
    const T = D.every[0] + (D.every[1] - D.every[0]) * roll(this.seed, u.id, m.n, 126), ph = (this.b.t / T + roll(this.seed, u.id, m.n, 127)) * Math.PI * 2;
    return [D.across * Math.sin(ph * 0.73 + 6.3 * roll(this.seed, u.id, m.n, 128)), D.along * Math.sin(ph)];
  }

  /**
   * Squad life: the gait of a man keeping up with his block under fire. Left further behind his place than his own
   * patience (some make it up at once, some not till they are well back) he sprints upright till he has made it up;
   * else he goes at the crouch.
   */
  private gaitOf(sq: Squad, m: Man, gain: number): Pose {
    const u = sq.u, t = this.b.t;
    // He changes his gait only at moments of his own (every second and a half to three): no squad changes step as one.
    if (m.pose === 'run' || m.pose === 'advance') {
      const T = 1.5 + 1.5 * roll(this.seed, u.id, m.n, 154), at = t + T * roll(this.seed, u.id, m.n, 155);
      if (Math.floor(at / T) === Math.floor((at - 0.5) / T)) return m.pose;
    }
    const up = this.upright(sq, m), far = DR.life.rush.sprint * (up ? 0.4 + 0.8 * roll(this.seed, u.id, m.n, 156) : 9 + 4 * roll(this.seed, u.id, m.n, 156));
    return (m.pose === 'run' ? gain > (up ? 1.5 : far * 0.5) : gain > far) ? 'run' : 'advance';
  }

  /**
   * Squad life: a man lying or kneeling who must now get up and go (left behind by his block, its line swung round, its
   * pace picked up) gets up at a moment of his own (up to DR.life.react.rise seconds after he must, his leader at once):
   * true once it has come. Never a section on its feet in one movement.
   */
  private rises(sq: Squad, m: Man): boolean {
    if (!this.life || MOVING.has(m.pose) || VEHICLE.has(m.role) || CREWED.has(m.role)) { m.riseAt = undefined; return true; }
    const t = this.b.t;
    if (m.riseAt === undefined || t > m.riseAt + 2) m.riseAt = t + (m.lead || (m.j === undefined && m.role !== 'mg') ? 0 : DR.life.react.rise * roll(this.seed, sq.u.id, m.n, Math.round(t * 2), 157));
    if (t < m.riseAt - 1e-6) return false;
    m.riseAt = undefined;
    return true;
  }

  /**
   * Squad life: how a man runs when he must cover ground, for a spell of his own: head up and sprinting (DR.life.rush.upright
   * of them at any time), or bent low at the crouch. No squad runs all one way.
   */
  private upright(sq: Squad, m: Man, share = DR.life.rush.upright): boolean {
    const u = sq.u, T = 6 + 8 * roll(this.seed, u.id, m.n, 125), win = Math.floor(this.b.t / T + roll(this.seed, u.id, m.n, 129));
    return roll(this.seed, u.id, m.n, win, 130) < share;
  }

  /** Squad life: whether a man on the approach has his rifle at the ready yet (DR.life.ready): its scouts always, the rest each from his own distance. */
  private readyNow(sq: Squad, m: Man, gap: number): boolean {
    const [lo, hi] = DR.life.ready;
    return !!m.scout || gap < DR.ranges.bound * (lo + (hi - lo) * roll(this.seed, sq.u.id, m.n, 151));
  }

  // ---- Thinking: each block twice a second --------------------------------------------------------------------------

  private think(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    const was = sq.phase;
    let ph = this.phaseOf(sq);
    // (two seconds at least of the one before the other: a block feeling its way on under fire)
    if (((ph === 'fight' && was === 'bound') || (ph === 'bound' && was === 'fight')) && t - sq.since < 2) ph = was;
    // Lorried infantry and cavalry get down once the enemy is near or they are hit, and their block has slowed to a pace
    // men on foot can keep (the lorries drive in close and the men jump down); they stay down while it keeps to a foot
    // pace, and mount again if it goes on faster (below).
    let got = false;
    // Armoured infantry all aboard half-tracks (sq.of, DR.mech.armoured; the design director, 23 November 07:06Z(2)): they
    // ride on, near the enemy or fighting, till an enemy weapon that can pierce a hull reaches them (the overrun's threat
    // test, sim.hullThreat; no distance of their own), and get down then once their carriers slow, as any do. With lorries
    // among their carriers they get down as lorried foot do.
    const hulls = sq.of !== undefined && sq.veh.length > 0 && sq.veh.every((v) => DR.mech.armoured.includes(v.ml ?? ''));
    const cue = hulls ? this.b.hullThreat(u) : ph === 'fight' || ph === 'pinned' || ph === 'hold' || ph === 'startline' || this.nearestGap(u) < DR.ranges.debus || sq.harm > 0;
    // (lorried men on their way, no fire on them yet: not for a moment's jam before them)
    const sure = u.kind === 'mot' && (ph === 'column' || ph === 'deploy') && sq.harm <= 0.0005 ? MOUNT.held : 0;
    if (!sq.down && this.slowed(sq) >= Math.max(MOUNT.downAfter, sure) && cue) {
      if (u.kind === 'mot' || (u.kind === 'cav' && this.nearestGap(u) < DR.ranges.debus * 0.85)) { got = sq.down = true; this.alight(sq); }
    }
    // Down, and the block goes on faster than they can follow on foot: up again (board). Slowed again while they mount:
    // down where they are.
    if (sq.down && ph !== 'gone' && (u.kind === 'cav' || (u.kind === 'mot' && sq.veh.length))) {
      sq.close = sq.fast >= 1 ? true : sq.slow >= 3 ? false : sq.close;
      // (Men in lorries: never up again while men are still getting down over the tailboards: hopOut sees them all down)
      if (sq.boarding === undefined && sq.hop === undefined && (sq.fast >= MOUNT.upAfter || (sq.fast >= MOUNT.goneAfter && this.outrun(sq)))) this.mountUp(sq);
      else if (sq.boarding !== undefined && this.slowed(sq) >= Math.max(MOUNT.stayAfter, sure)) { got = true; this.alight(sq); }
    }
    // Just down: each man goes from his lorry or his horse to his place, as on a fresh phase.
    if (ph !== was || got) { if (this.life) sq.lastFor = sq.since > 0 ? t - sq.since : Infinity; sq.phase = ph; sq.since = t; }
    ph = sq.phase;
    sq.ran = u.state === 'routing' || (sq.ran && u.state === 'wavering' && t - sq.since < 8);
    if (ph === 'gone') return;
    if (u.kind === 'arm') { if (!this.tankmind || sq.esc) this.tanks(sq); return; }
    if (u.kind === 'art') { if (u.team === 'snp') this.snipers(sq); else if (u.team && u.team !== 'atg') this.teams(sq); else this.guns(sq); return; }
    if (sq.boarding !== undefined) { this.board(sq); return; }
    // Men in lorries: getting down, a man at a time over each tailboard; the block's phase takes them once the last is
    // down, as on a fresh phase.
    if (sq.hop !== undefined) { if (!this.hopOut(sq)) return; sq.since = t; }
    this.lorries(sq);
    if ((u.kind === 'mot' || u.kind === 'cav') && !sq.down) { this.mounted(sq); return; }
    // Squad life: each man takes a fresh phase up in his own moment; till then he goes on with what he was at.
    const held = this.life ? this.lags(sq, was) : null;
    switch (ph) {
      case 'column': this.column(sq); break;
      case 'deploy': this.advance(sq, false); break;
      case 'bound': this.advance(sq, true); break;
      case 'startline': this.lie(sq, 'wait'); break;
      case 'fight': if (this.byBook) this.fightBook(sq); else this.fight(sq); break;
      case 'hold': this.hold(sq); break;
      case 'rest': this.rest(sq); break;
      case 'pinned': this.pinned(sq); break;
      case 'fallback': this.fallback(sq); break;
      case 'flee': this.flee(sq); break;
      case 'rally': this.rally(sq); break;
      default: break;
    }
    if (held) for (const [m, snap] of held) Object.assign(m, snap);
    this.ambush(sq);
    this.officer(sq);
    for (const m of sq.men) if (m.fell === undefined && !m.job && MOVING.has(m.pose) && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 0.3) this.arrive(sq, m);
  }

  /**
   * How long lorried infantry's block has gone slowly enough to get down (sq.slow), as its men see it: not at all while one
   * of its lorries with men aboard, or on its way to them, is still far behind it, held up at a bridge or among houses: they
   * ride up to it first. After MOUNT.await seconds they get down where they are.
   */
  private slowed(sq: Squad): number {
    if (sq.u.kind !== 'mot' || !sq.slow || sq.slow >= MOUNT.await) return sq.slow;
    return sq.veh.some((v) => { const [x, y] = this.leash(sq, [v.x, v.y], 0); return Math.hypot(v.x - x, v.y - y) > MOUNT.off && sq.men.some((m) => this.stands(sq, m) && this.lorryOf(sq, m) === v); }) ? 0 : sq.slow;
  }

  /** Whether a block has left its men on foot behind it: on the whole more than MOUNT.gone metres past its edge. */
  private outrun(sq: Squad): boolean {
    let n = 0, far = 0;
    for (const m of sq.men) if (this.stands(sq, m)) { n++; far += Math.hypot(m.x - sq.u.x, m.y - sq.u.y); }
    return n > 0 && far / n > Math.hypot(sq.u.w, sq.u.d) / 2 + MOUNT.gone;
  }

  /**
   * He has reached his place: off his feet into the pose for it (no man runs on the spot). A rifleman with a target
   * fires from it, without one he kneels watching; a routing man crouches where he got to; a tank halts, a gun towed
   * into the line unhooks, a lorry parks.
   */
  private arrive(sq: Squad, m: Man): void {
    // (men who leave the field: a routing man on foot never stops dead in mid-flight while his block still runs, a
    // weapon's number two by his gunner among them: come up to his place he runs on at a jog of his own, his block's
    // way, till his next look gives him a new one; AI-4, Brian 25 Nov "some soldiers freeze and then disapear")
    if (this.exits && sq.phase === 'flee' && sq.speed > 0.4 && m.fell === undefined && !VEHICLE.has(m.role) && !CARRIED.has(m.pose) && m.pose !== 'mounted' && m.pose !== 'ride') {
      const [hx, hy] = fwd(sq.heading);
      if (!MOVING.has(m.pose) || m.pose === 'crawl' || m.pose === 'creep') m.pose = 'flee';
      m.v = Math.max(1.5, sq.speed * (0.6 + 0.3 * roll(this.seed, sq.u.id, m.n, 502)));
      m.spot = [m.x + hx * (m.v * 1.5 + 3), m.y + hy * (m.v * 1.5 + 3)];
      return;
    }
    m.v = 0;
    // (squad life: a routing man may run upright or bent low; he is known by his block's rout as well as his pose)
    const routed = m.pose === 'flee' || (this.life && sq.phase === 'flee');
    // One who keeps by a weapon or an officer waits there for it (pairs gives him his pose).
    // (straight into the pose he will keep there, where his man is down already: not up on a knee first for a moment)
    if (m.pr) { const L = routed ? undefined : this.leadOf(sq, m); m.pose = routed ? 'cower' : L && !(L.v > 0 && MOVING.has(L.pose)) ? this.besides(sq.u, L, 1) : m.pose === 'crawl' ? 'hide' : 'wait'; return; }
    switch (m.role) {
      case 'tank': m.pose = 'halt'; return;
      case 'lorry': m.pose = 'parked'; return;
      case 'gun': if (m.pose === 'towed' && sq.phase === 'battery') m.pose = 'deployed'; return;
      // A support team's crew sets its weapon up in the line, or down a moment on the march; a routing one crouches.
      // (support teams at work: its gunner kneels by it while it is set up, then lies behind it: atWork)
      case 'hmg': case 'mortar': m.pose = routed ? 'cower' : sq.phase === 'battery' && !this.teamwork ? 'deployed' : 'wait'; return;
      default: {
        // (walking forward firing: at the end of his few steps he halts on his feet for his shot, never goes to ground)
        if (m.pose === 'walk' && sq.phase === 'fight' && m.role !== 'officer' && m.aid === undefined && !routed) {
          m.aim = this.aimAt(m, this.threat(sq.u));
          if (m.aim) { m.pose = 'fire_stand'; m.until = this.b.t + 0.6; return; }
        }
        // (one who has stepped out of a tank's way is on a knee there till his next look sends him on: he does not throw
        // himself down for her)
        if (!routed && m.dodged !== undefined && this.b.t - m.dodged < DR.escort.clear.dodge && sq.harm < DR.pin.harm * 0.5) { m.pose = 'wait'; m.aim = undefined; m.until = this.b.t + 0.5; return; }
        m.until = Math.max(m.until, this.b.t + 1.5);
        if (routed) { m.pose = 'cower'; return; }
        if (m.aid !== undefined) { m.pose = 'wait'; m.aim = undefined; return; } // kneeling over his fallen mate
        if (!m.aim && m.role !== 'officer' && (sq.phase === 'fight' || sq.phase === 'pinned')) m.aim = this.aimAt(m, this.threat(sq.u));
        if (m.aim && m.role !== 'officer') m.pose = this.firePose(m);
        else {
          // (one who came on his belly stays on it)
          m.pose = (m.role === 'mg' && sq.phase !== 'fight') || m.pose === 'crawl' ? 'hide' : 'wait';
          // (squad life: straight into his own stance for the watch, where his block holds or waits)
          if (this.life && (sq.phase === 'hold' || sq.phase === 'startline')) m.pose = this.watchPose(sq, m, this.nearestGap(sq.u), m.pose);
        }
      }
    }
  }

  /** The men still standing, not helping a fallen comrade. */
  private up(sq: Squad): Man[] { return this.memo(sq).up.filter((m) => !this.aiding(m) && !(m.role === 'holder' && sq.down)); }
  /**
   * Whether a man is on his feet: a key man while the rules keep his model; the rest of a section while their block is
   * on the field and he has not fallen (falls).
   */
  private stands(sq: Squad, m: Man): boolean { return m.fell === undefined && !m.job && (m.j === undefined ? m.k < sq.u.figures || m.doom !== undefined : live(sq.u)); }

  /**
   * The block's men on their feet, worked out again only when that changes: a man falls or joins another section (falls,
   * pairs: they clear it), or the rules lift a model or take the block off the field.
   */
  private memo(sq: Squad): Memo {
    const u = sq.u, on = live(u);
    if (sq.memo && sq.memo.fig === u.figures && sq.memo.on === on) return sq.memo;
    const up: Man[] = [], keys: Man[] = [], keyOf = new Map<number, Man>(), bySec = new Map<number, Man[]>(), stand: Man[] = [];
    for (const m of sq.men) {
      if (!this.stands(sq, m)) continue;
      stand.push(m);
      if (m.j === undefined) { keys.push(m); keyOf.set(m.k, m); }
      // (a man whose killing round is in flight goes on to where it meets him, under no new order: HITS-5)
      if (m.pr || m.doom !== undefined) continue;
      up.push(m);
      if (m.j !== undefined) { const s = grp(m); let l = bySec.get(s); if (!l) bySec.set(s, (l = [])); l.push(m); }
    }
    const all = sq.tier >= 1 ? [...up].sort((a, c) => (a.sec ?? a.k) - (c.sec ?? c.k) || (a.j ?? 0) - (c.j ?? 0)) : up;
    return (sq.memo = { fig: u.figures, on, stand, struck: on ? [...stand, ...sq.veh] : stand, up, keys, keyOf, all, bySec });
  }

  /** Whom a man who keeps by another keeps by in his section now: a loader his weapon, a gun's crew its gun, a runner his officer. */
  private leadOf(sq: Squad, m: Man): Man | undefined {
    const want = LEADS[m.role];
    if (!want) return undefined;
    const M = this.memo(sq), s = m.sec ?? m.k, key = M.keyOf.get(s);
    if (key && key !== m && !m.sub && want.includes(key.role)) return key;
    return M.bySec.get(grp(m))?.find((x) => x !== m && want.includes(x.role));
  }

  /**
   * Where a platoon's group forms, about its key man's place (across, along; outer: toward the block's flank): its other
   * squads one behind another, a little to either side, PLATOON.step metres apart; its headquarters inside the leading
   * squad's wedge, behind its point. At rest, their knots side by side.
   */
  private inPlatoon(sq: Squad, sub: number, outer: number, tpl: 'line' | 'rest'): [number, number] {
    const P = DR.sections.platoon, hq = sub >= platoonOf(sq.u.nat).squads;
    if (tpl === 'rest') return hq ? [0, -9] : [(sub % 2 ? outer : -outer) * 11 * Math.ceil(sub / 2), 0];
    return hq ? [0, -4] : [(sub % 2 ? -outer : outer) * 4, -P.step * sub];
  }

  /**
   * His place in his section, about his key man's place in the block (slot): in line, a shallow wedge with the key man
   * at its point, its automatic weapon at the outer end (toward the block's flank), the rest alternately either side of
   * him and a little back, a few metres apart; on the move its scouts out ahead; at rest, a knot round him.
   */
  private inSection(sq: Squad, m: Man, tpl: 'line' | 'rest'): [number, number] {
    const S = DR.sections, M = this.memo(sq), s = m.sec ?? m.k, key = M.keyOf.get(s);
    let [ka, kl] = key ? this.slot(sq, key, tpl) : [m.jx * 3, 0];
    // A platoon's other squads and its headquarters form about their own places behind the key man's squad, each on its
    // leader as a section on its key man.
    if (m.sub) { const [oa, ol] = this.inPlatoon(sq, m.sub, key?.team === 1 ? -1 : 1, tpl); ka += oa; kl += ol; }
    if (m.lead) return [ka + m.jx * 0.2, kl + m.jy * 0.2];
    const mates = (M.bySec.get(grp(m)) ?? [m]).filter((x) => !x.lead), i = Math.max(0, mates.indexOf(m));
    if (tpl === 'rest') {
      const n = Math.max(1, mates.length), ang = (i / n) * Math.PI * 2 + m.jx * 0.1, r = 3 + n * 0.25;
      return [ka + Math.cos(ang) * r, kl + Math.sin(ang) * r * 0.8];
    }
    const ph = sq.phase;
    if (m.scout && (ph === 'deploy' || ph === 'bound' || ph === 'column')) return [ka + (i % 2 ? 5 : -5) + m.jx * 0.3, kl + S.ahead + m.jy * 0.4];
    // Its automatic weapon at the end of the wedge's outer arm (toward the block's flank, a second gun inward); the rest
    // alternately either side of the key man, inner arm first.
    const outer = key?.team === 1 ? -1 : 1, rest = mates.filter((x) => x.role !== 'mg');
    let side: number, rank: number;
    if (m.role === 'mg') { const g = mates.filter((x) => x.role === 'mg').indexOf(m); side = g % 2 ? -outer : outer; rank = Math.ceil(rest.length / 2) + 1; }
    else { const r = Math.max(0, rest.indexOf(m)); side = r % 2 ? outer : -outer; rank = Math.floor(r / 2) + 1; }
    if (this.ownpace) return [ka + side * this.along(sq, m, side, rank) * S.space, kl - rank * S.space * 0.35 + this.offLine(sq, m, DR.ownpace.back)];
    return [ka + side * rank * S.space + m.jx * 0.25, kl - rank * S.space * 0.35 + m.jy * 0.3];
  }

  /**
   * Each man his own spacing: how far out along his squad's arm the man of this rank stands, in even places: the gaps
   * inside him added up, each its own (DR.ownpace.gap), the same for every man of the arm, so none changes places.
   */
  private along(sq: Squad, m: Man, side: number, rank: number): number {
    const [lo, hi] = DR.ownpace.gap;
    let out = 0;
    for (let r = 1; r <= rank; r++) out += lo + (hi - lo) * roll(this.seed, sq.u.id, grp(m), r * 2 + (side > 0 ? 1 : 0), 521);
    return out;
  }

  /** Each man his own spacing: his own bit ahead of the line (more than 0) or behind it, up to so many metres. */
  private offLine(sq: Squad, m: Man, most: number): number { return (roll(this.seed, sq.u.id, m.n, 522) * 2 - 1) * most; }

  /**
   * The men who keep by a weapon or an officer (Man.pr), each step: an automatic weapon's or a launcher's number two
   * beside it and its bearers a little behind, a gun's crew at their places round it, a support team's bearers behind
   * the weapon, the officer's runners at his elbow, a horse holder's two by him. Each goes where it goes, as it goes, and
   * takes the pose that goes with its: down beside the gun as it fires, kneeling by it set up, aboard as it rides. A
   * rifle section's gunner fallen, his number two takes the gun up; with none to keep by, he fights as a rifleman.
   */
  private pairs(sq: Squad, room?: Room): void {
    if (sq.tier < 1) return;
    const u = sq.u, t = this.b.t;
    const count = new Map<Man, number>(), booked = new Set<Man>();
    // (support teams at work: its fallen lie where they fell, and none kneels on them)
    if (room && this.teamwork && u.team) for (const m of sq.men) if (m.fell !== undefined) this.bookRoom(room, m, [m.x, m.y]);
    for (const m of sq.men) {
      if (!m.pr || !this.stands(sq, m)) continue;
      // Mounting again: each makes for his own lorry or horse (board), a holder's two excepted.
      if (sq.boarding !== undefined && m.role !== 'holder') continue;
      const L = this.leadOf(sq, m);
      if (!L) {
        const key = this.memo(sq).keyOf.get(m.sec ?? m.k);
        m.pr = undefined;
        if (m.role === 'loader' && key && key.role === 'rifle') m.role = 'mg'; // he takes up the gun
        else if (m.role === 'loader') m.role = 'rifle';
        sq.memo = undefined;
        continue;
      }
      const i = count.get(L) ?? 0;
      count.set(L, i + 1);
      // (support teams at work: at a weapon set up, each of its crew at his own part: crewMan)
      if (this.teamwork && CREWED.has(L.role) && this.crewMan(sq, m, L, i, room)) continue;
      if (m.cj !== undefined || m.lay !== undefined) { m.cj = undefined; m.lay = undefined; m.feed = undefined; m.hand = undefined; }
      const [oa, ol] = L.role === 'gun' ? GUN_CREW[i % GUN_CREW.length]
        : L.role === 'officer' ? ([[-2.5, -1.2], [2.2, -2.2], [0.6, -4]] as [number, number][])[i % 3]
        : L.role === 'holder' ? [i % 2 ? 3 : -3, -1]
        : CREWED.has(L.role) ? [i % 2 ? 2 : -2, -4 - 2.5 * Math.floor(i / 2)]
        : L.role === 'at' ? (i ? [-1.5, -3] : [1.3, -0.6])
        : ((o: [number, number]): [number, number] => [o[0], o[1] - 3 * Math.floor(i / 3)])(([[-1.6, -0.6], [1.5, -3.5], [-2, -5.5]] as [number, number][])[i % 3]);
      // (one gone flat under a shell is on his way nowhere, whatever his orders: heeds)
      const moving = MOVING.has(L.pose) && L.v > 0 && !L.hp;
      // On the move, about where he will be by the next look (not his spot, which runs ahead of him by more than his
      // follower's runs ahead of the follower: anchored there, a runner caught up into his officer).
      // (by the way he goes: round a house, or by a gate, his spot lies off to the side of it)
      const lw = Math.hypot(L.spot[0] - L.x, L.spot[1] - L.y), [lx, ly] = this.wayOf(L), la = moving ? Math.min(lw, L.v * STEP.ahead) : 0;
      // (support teams at work: a weapon carried to a new place in its team's line, its crew make for their places by it
      // there, to come in with it; none kneels by the way)
      const toSeat = moving && this.teamwork && CREWED.has(L.role) && sq.phase === 'battery';
      const anchor = toSeat ? { x: L.spot[0], y: L.spot[1] } : moving ? { x: L.x + lx * la, y: L.y + ly * la } : L;
      // (there, each to his own post by it, in the frame the gun will lie in: on the enemy it fights, else the threat)
      let lie = L.face;
      const [by, side] = this.keptBy(L, moving && lw > 2.5, i === 0);
      if (toSeat) { const te = this.aimOf(u); const dir = te ? null : this.threatDir(sq); lie = te ? bearing(anchor.x, anchor.y, te.x, te.y) : Math.atan2(dir![0], dir![1]); }
      const carried = L.pose === 'mounted' || L.pose === 'ride' || L.pose === 'horses';
      let p = this.leash(sq, toSeat ? toWorld(anchor, lie, ...this.post(sq, m, L, i)) : toWorld(anchor, by, oa * side, ol), -4);
      // Clear of his mates' places (space): beside his weapon, never in another man. A lead on the move is booked where he
      // is and where he will be by the next look (space booked only where he is going), so none is placed on him.
      if (room && !carried) {
        if (moving && !booked.has(L)) { booked.add(L); this.bookRoom(room, L, [L.x, L.y]); this.bookRoom(room, L, [anchor.x, anchor.y]); }
        p = this.leash(sq, this.clear(room, sq, m, p), -4); this.bookRoom(room, m, p);
      }
      const d = Math.hypot(p[0] - m.x, p[1] - m.y);
      m.aim = undefined; m.hidden = undefined; m.cover = L.cover; m.until = t + 0.5; m.spot = p;
      // Aboard with it: in his seat in his lorry or the gun's tractor (walk), on his horse.
      // (one who had not climbed in yet as the others were told to get down again waits for him where he is)
      if (carried && sq.hop !== undefined && !CARRIED.has(m.pose)) { m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; continue; }
      if (carried) { m.pose = L.pose; m.v = L.pose === 'mounted' ? 0 : Math.min(14, Math.max(L.v, d)); continue; }
      // A gun limbered up: its crew run to her tractor and climb aboard (then ride in it: walk).
      if (L.role === 'gun' && L.pose === 'towed' && (sq.phase === 'limbered' || sq.phase === 'flee' || sq.phase === 'fallback') && sq.veh.length) {
        const seat = this.seat(sq, m);
        if (m.pose === 'mounted' || Math.hypot(seat[0] - m.x, seat[1] - m.y) < 0.6) { m.pose = 'mounted'; m.v = 0; }
        else { m.spot = seat; m.pose = 'run'; m.v = CATCH_UP; }
        continue;
      }
      if (toSeat) {
        if (d <= 0.45) { m.pose = 'wait'; m.v = 0; continue; }
        m.v = Math.min(CATCH_UP, Math.max(1.4, d / Math.max(0.5, lw / Math.max(0.5, L.v)))); m.pose = m.v < 2.5 ? 'creep' : 'run';
        continue;
      }
      if (moving) {
        const had = m.pose;
        m.pose = L.pose === 'towed' ? 'walk' : L.pose;
        // In step with one who goes on past his next look, and his own spot run on ahead of his place as the other's
        // does (never slower than 'least' of his pace, to fall back beside him): bound for the place alone he was there
        // before the look was over, and dropped on one knee for a step twice a second as he ran.
        if (lw > L.v * STEP.ahead + 0.05) {
          m.v = clamp(d / STEP.ahead, L.v * STEP.least, CATCH_UP);
          m.spot = this.leash(sq, [p[0] + lx * L.v * STEP.on, p[1] + ly * L.v * STEP.on], -4);
        } else m.v = Math.min(CATCH_UP, Math.max(L.v, d / 1.2));
        // (left behind, he makes it up on his feet: nobody crawls at a run)
        // (and keeps the gait he is at till his pace is well past it, as in follow)
        if (m.pose === 'crawl' && m.v > (had === 'creep' ? 1.4 : 1.8)) m.pose = m.v > (had === 'advance' ? 2.2 : 2.8) ? 'advance' : 'creep';
        else if (m.pose === 'creep' && m.v > (had === 'advance' ? 2.2 : 3)) m.pose = 'advance';
        continue;
      }
      const still = this.besides(u, L, i);
      // Off his place by more than a shuffle (half a metre: further, he would stand in a mate placed beside it), he goes.
      if (d > 0.45) {
        const far = d > 8;
        m.pose = far ? 'run' : still === 'hide' || still === 'cower' ? 'crawl' : 'creep';
        m.v = far ? 4.5 : m.pose === 'crawl' ? 1.4 : 2.5;
      } else { m.pose = still; m.v = 0; }
    }
  }
  /** The pose of one who keeps by a man (the i-th of them) while that man stays where he is. */
  private besides(u: LandUnit, L: Man, i: number): Pose {
    if (L.hp) return 'hide';
    const gun = L.role === 'gun' || CREWED.has(L.role);
    if ((L.hidden && gun) || L.pose === 'cower') return 'cower';
    if (L.role === 'gun') return L.pose === 'fire' ? 'fire' : i === 0 && u.engaged === undefined ? 'idle' : 'wait';
    if (L.role === 'sniper') return 'observe';
    if (L.pose === 'lmg_burst' || L.pose === 'fire_prone' || L.pose === 'hide') return 'hide';
    return L.pose === 'idle' && L.role !== 'officer' ? 'idle' : 'wait';
  }

  /** The way one goes, a step of 1: to the next point of his way round (Man.bend) where he is on one, else straight to his spot. */
  private wayOf(m: Man): [number, number] {
    const near = !m.bend || !farther(m.bend[0] - m.x, m.bend[1] - m.y, 0.5), [tx, ty] = near ? m.spot : m.bend!;
    const dx = tx - m.x, dy = ty - m.y, d = Math.hypot(dx, dy);
    return d > 1e-6 ? [dx / d, dy / d] : [0, 0];
  }

  /**
   * How the men who keep by one stand by him (pairs): the way their places are laid out from, and which side of him they
   * lie. While he goes (more than a hop), his way; while he stays, the way he settled on, whatever way he looks round, till he has turned
   * well off it and stays so: laid out from his face at each look, his men went round him with it, a step every half
   * second. An officer who turns about keeps his runners on the side of the field they are on. At a gun, the way her
   * trails lie: laid afresh for each round, a few degrees over and back, she does not send her crew half a metre over
   * and back with her.
   */
  private keptBy(L: Man, going: boolean, look: boolean): [number, 1 | -1] {
    const K = L.kept ??= [L.face, 1, L.face];
    if (look) {
      const gun = L.role === 'gun' || CREWED.has(L.role);
      const way = going && !gun ? Math.atan2(...this.wayOf(L)) : L.face, off = Math.abs(wrap(way - K[0]));
      if (going || (off > (gun ? 0.2 : 0.7) && Math.abs(wrap(L.face - K[2])) < 0.1)) {
        if (L.role === 'officer' && off > Math.PI / 2) K[1] = K[1] === 1 ? -1 : 1;
        // (a gun swung from target to target and back draws them only so far as she is past that: they come to rest at
        // the middle of her swings)
        K[0] = gun && !going && off < 0.6 ? wrap(way - Math.sign(wrap(way - K[0])) * 0.2) : way;
      }
      K[2] = L.face;
    }
    return [K[0], K[1]];
  }

  /**
   * Room between the men of a section block (SPACE): the key men's and the rest's places (all but those who keep by a
   * weapon or an officer, whom pairs places after), each kept clear of the places of those before him (key men first,
   * then section by section). A man still is placed where he is; one on his way, where he is going. One whose place
   * moves while he is still gets up and steps across to it (creeping, or crawling from lying), and takes his pose again
   * there. Returns the places booked, for pairs.
   */
  private space(sq: Squad): Room | undefined {
    if (sq.tier < 1) return undefined;
    const M = this.memo(sq), t = this.b.t, ways: Room = new Map(), room = this.others(sq, ways);
    const order = [...M.up].sort((a, c) => (a.j === undefined ? 0 : 1) - (c.j === undefined ? 0 : 1) || (a.sec ?? a.k) - (c.sec ?? c.k) || (a.j ?? 0) - (c.j ?? 0));
    for (const m of order) {
      if (VEHICLE.has(m.role) || CARRIED.has(m.pose) || sq.boarding !== undefined) continue;
      const going = MOVING.has(m.pose) && m.v > 0, at: [number, number] = going ? m.spot : [m.x, m.y];
      // (support teams at work: a gunner by his gun set up stays by it; the rest keep clear of him)
      const tw = this.teamwork && !going && CREWED.has(m.role) ? sq.tw?.guns.get(m) : undefined, planted = (!!tw?.at && tw.set <= t) || m.dig !== undefined;
      const p = planted ? at : this.clear(room, sq, m, this.leash(sq, at, -4));
      if (Math.hypot(p[0] - at[0], p[1] - at[1]) > 0.05) {
        m.spot = p;
        if (!going) {
          const low = m.pose === 'fire_prone' || m.pose === 'hide' || m.pose === 'cower' || m.pose === 'lmg_burst' || m.pose === 'observe';
          // (on his feet he steps across on his feet)
          m.pose = low ? 'crawl' : tallOf(m.pose) === 2 ? 'walk' : 'creep'; m.v = low ? 1.2 : m.pose === 'walk' ? 1.4 : 2; m.until = t + 1; m.aim = undefined;
        }
      }
      this.bookRoom(room, m, p);
      // (two on their way at one pace, in each other: the one placed after drops back a step, or they ran so for minutes)
      if (going) {
        if (this.within(ways, m)) m.v *= 0.85;
        this.bookRoom(ways, m, [m.x, m.y]);
      }
    }
    return room;
  }

  /** Whether a man stands in one of those booked in a room. */
  private within(room: Room, m: Man): boolean {
    const cx = Math.floor(m.x / SPACE.cell), cy = Math.floor(m.y / SPACE.cell);
    for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const q of room.get((cx + i) * 65536 + cy + j) ?? NOBODY) if (q.m !== m && nearer(q.x - m.x, q.y - m.y, 0.65)) return true;
    return false;
  }

  /**
   * The room as it stands before a block's own men are placed: the men of the blocks of its side beside it or among it,
   * and their batteries' spotters, each where he is or is going. (Two blocks drawn up over each other had men lie in one
   * another for as long as both kept still, and their runners run in step inside each other.) In 'ways', where those on
   * their way are now, of the blocks before it in the list.
   */
  private others(sq: Squad, ways: Room): Room {
    const room: Room = new Map(), u = sq.u, r = Math.hypot(u.w, u.d) / 2 + 10;
    for (const o of this.squads.values()) {
      if (o === sq || o.u.side !== u.side || !live(o.u)) continue;
      if (o.fo) for (const m of o.fo) if (nearer(m.spot[0] - u.x, m.spot[1] - u.y, r)) this.bookRoom(room, m, m.spot);
      if (o.tier < 1 || o.boarding !== undefined || !nearer(o.u.x - u.x, o.u.y - u.y, r + Math.hypot(o.u.w, o.u.d) / 2)) continue;
      for (const m of this.memo(o).stand) {
        if (VEHICLE.has(m.role) || CARRIED.has(m.pose)) continue;
        const going = m.v > 0 && MOVING.has(m.pose), at: [number, number] = going ? m.spot : [m.x, m.y];
        if (nearer(at[0] - u.x, at[1] - u.y, r)) this.bookRoom(room, m, at);
        if (going && o.u.id < u.id && nearer(m.x - u.x, m.y - u.y, r)) this.bookRoom(ways, m, [m.x, m.y]);
      }
    }
    return room;
  }

  /**
   * The nearest place to p clear of every man booked in the room (SPACE), and of the vehicles that stand: p itself, or the first free of the points on
   * rings round it (0.8 to 4 m out, nearest first, from a turn of his own) within the block's ring; in a crowd beyond
   * that, p. (Brought back onto the ring after, men at its edge all came to lie on one line, in each other.)
   */
  private clear(room: Room, sq: Squad, m: Man, p: [number, number]): [number, number] {
    const hulls = !!this.houses && this.clearsHulls(sq, m);
    const free = (x: number, y: number): boolean => {
      if (hulls && this.inHull(x, y)) return false;
      const cx = Math.floor(x / SPACE.cell), cy = Math.floor(y / SPACE.cell);
      for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const q of room.get((cx + i) * 65536 + cy + j) ?? NOBODY) {
        const min = m.role === 'crew' && q.m.role === 'crew' && (m.sec ?? m.k) === (q.m.sec ?? q.m.k) ? SPACE.crew
          // (support teams at work: a number two at his own gun, at the belt or the tube)
          : m.cj === 'two' && CREWED.has(q.m.role) && (m.sec ?? m.k) === q.m.k ? DR.teamwork.seat.near
          // (a bearer handing ammunition up, by his own gun and its number two; a man kneeling beside a mate who fell)
          : m.hand && (m.sec ?? m.k) === (q.m.sec ?? q.m.k) && (q.m.cj === 'two' || CREWED.has(q.m.role)) ? DR.teamwork.seat.near
          : q.m.fell !== undefined ? DR.teamwork.seat.near : SPACE.men;
        if (nearer(q.x - x, q.y - y, min)) return false;
      }
      return true;
    };
    if (free(p[0], p[1])) return p;
    const a0 = roll(this.seed, sq.u.id, m.n, 53) * 2 * Math.PI;
    for (let r = 0.8; r <= 4.01; r += 0.8) {
      const n = Math.max(8, Math.round(r * 6));
      for (let i = 0; i < n; i++) {
        const a = a0 + (i * 2 * Math.PI) / n, x = p[0] + Math.sin(a) * r, y = p[1] + Math.cos(a) * r;
        if (free(x, y)) { const q: [number, number] = [x, y]; if (this.leash(sq, q, -4) === q) return q; }
      }
    }
    return p;
  }

  /** Books a man's place in the room. */
  private bookRoom(room: Room, m: Man, p: [number, number]): void {
    const key = Math.floor(p[0] / SPACE.cell) * 65536 + Math.floor(p[1] / SPACE.cell);
    let l = room.get(key);
    if (!l) room.set(key, (l = []));
    l.push({ m, x: p[0], y: p[1] });
  }

  private aiding(m: Man): boolean {
    if (m.aid === undefined) return false;
    if (this.b.t >= m.until) { m.aid = undefined; return false; }
    return true;
  }

  /**
   * His place in the block's line, metres across (right of the middle) and along (forward of the middle). 'line': the
   * two teams side by side across the front, each about its half's middle at the style's spacing, the machine gun at
   * its team's outer end, the officer behind the middle, the anti-tank team beside him. 'column': two files up the
   * middle of the block. 'rest': three knots, the teams and the headquarters.
   * Drawn as sections (Drill.sections), each key man has the place a model has, the sections spread wider and in two
   * rows so each has room for its men; the rest of a section stand round their key man (inSection); on the march the
   * whole block goes in files (as many as its men need), section after section.
   */
  private slot(sq: Squad, m: Man, tpl: 'line' | 'column' | 'rest'): [number, number] {
    const u = sq.u, N = this.nums(u), band = this.band(u), M = this.memo(sq), S = DR.sections, sec = sq.tier >= 1;
    // A loader, a gun's crew, a runner: his place is his weapon's (or his officer's); Drill.pairs puts him beside it.
    if (m.pr) { const L = this.leadOf(sq, m); if (L) return this.slot(sq, L, tpl); }
    if (sec && tpl === 'column' && u.kind !== 'arm' && u.kind !== 'art') {
      const i = Math.max(0, M.all.indexOf(m)), nf = Math.max(2, Math.ceil(M.all.length / S.files));
      // (files 10 m apart, a section behind a section in each, no two heads level: not one pack ten metres wide)
      const deep = Math.ceil(M.all.length / nf), f = Math.floor(i / deep);
      const at: [number, number] = [(f - (nf - 1) / 2) * 10, u.d / 2 - 4 - (i % deep) * 3.5 - 14 * roll(this.seed, u.id, f, 524)];
      // (each man his own spacing: no file ruled straight, no rank dressed)
      if (this.ownpace) { const [fa, fl] = DR.ownpace.file; return [at[0] + this.offLine(sq, m, fa), at[1] + (roll(this.seed, u.id, m.n, 523) * 2 - 1) * fl]; }
      return [at[0] + m.jx * 0.15, at[1]];
    }
    if (sec && m.j !== undefined) return this.inSection(sq, m, tpl === 'rest' ? 'rest' : 'line');
    const sp = N.spacing * (band === 0 ? DR.xp.bunch : band === 2 ? DR.xp.spread : 1) * (sec ? 2 : 1);
    const all = M.keys;
    if (tpl === 'column') {
      const i = all.indexOf(m);
      return [(i % 2 ? 1 : -1) * 2.5 + m.jx * 0.2, u.d / 2 - 4 - Math.floor(i / 2) * 5];
    }
    if (u.kind === 'arm' || u.kind === 'art') {
      const i = all.indexOf(m), n = Math.max(1, all.length), gap = Math.min(u.w / n, u.kind === 'art' ? 32 : 40);
      return [(i - (n - 1) / 2) * gap + m.jx, (u.kind === 'arm' ? (i % 2 ? -6 : 6) : 0) + m.jy];
    }
    if (tpl === 'rest') {
      const c: [number, number] = m.team === 0 ? [0, -u.d / 4] : [(m.team === 1 ? -1 : 1) * u.w / (sec ? 3 : 5), 0];
      const mates = all.filter((x) => x.team === m.team), i = mates.indexOf(m), ang = (i / Math.max(1, mates.length)) * Math.PI * 2 + m.jx;
      // Sections rest each in its own knot, round the team's middle.
      const r = sec ? 6 + 3 * mates.length : 4.5;
      return [c[0] + Math.cos(ang) * r, c[1] + Math.sin(ang) * (sec ? r * 0.8 : 3.5)];
    }
    if (m.team === 0) {
      if (m.role === 'officer') return [m.jx, -u.d / 2 + 6];
      return [u.w / 8 + m.jx, -u.d / 2 + 10];
    }
    const side = m.team === 1 ? -1 : 1;
    const mates = all.filter((x) => x.team === m.team).sort((a, c) => (a.role === 'mg' ? -1 : c.role === 'mg' ? 1 : a.k - c.k));
    const i = mates.indexOf(m), n = mates.length;
    const half = u.w / 2 - 6 + (sec ? 25 : 0), span = Math.min(half - 4, sp * Math.max(0, n - 1));
    // The machine gun at the outer end; the riflemen inward from it.
    const outer = side * Math.min(half, u.w / 4 + span / 2);
    const a = outer - side * (n > 1 ? (span * i) / (n - 1) : 0);
    const l = u.d / 2 - 4 + (i % 2 ? (sec ? -(sq.tier === 2 ? S.platoon.rows : S.rows) : -3) : 0) + m.jy * 0.5;
    // (each man his own spacing: nor do the squads stand at even places)
    if (this.ownpace && sec) { const [ga, gl] = DR.ownpace.key; return [a + this.offLine(sq, m, ga), l + (roll(this.seed, u.id, m.n, 523) * 2 - 1) * gl]; }
    return [a + m.jx * 0.4, l];
  }

  /**
   * The best place near p for a man to stand: the shelter of the ground and what lies on it, a little for being near his
   * place in the line, never on top of a mate. 'dir' points at the enemy. Within his experience's reach of p.
   */
  private seek(sq: Squad, m: Man, p: [number, number], dir: [number, number], mates: Man[], reach?: number): { x: number; y: number; kind: CoverKind; v: number } {
    const f = this.b.field, u = sq.u;
    const R = reach ?? DR.xp.seek[this.band(u)] * (u.kind === 'arm' || u.kind === 'art' ? 2 : 1);
    const going = m.role === 'tank' ? 'tracks' : m.role === 'gun' ? 'guns' : m.role === 'lorry' ? 'wheels' : 'foot';
    const pace = LAND.pace[going];
    const sep = m.role === 'tank' ? 16 : m.role === 'gun' ? 18 : m.role === 'lorry' ? 10 : CREWED.has(m.role) ? DR.teams.sep : 3.5;
    const cand: [number, number][] = [p];
    const a0 = roll(this.seed, u.id, m.n, 7) * Math.PI * 2;
    // Settling into a line (not a rush): he looks further, to the wood's edge or the houses behind the line or beside it,
    // as a section leader places his men in the best cover within shouting distance of their places.
    const settle = reach === undefined && going === 'foot' && (sq.phase === 'fight' || sq.phase === 'hold' || sq.phase === 'startline' || sq.phase === 'pinned' || sq.phase === 'rest');
    const rings = settle ? [R * 0.5, R, R * 2, R * 3] : [R * 0.5, R];
    rings.forEach((r, j) => { for (let i = 0; i < 8; i++) { const a = a0 + (i * Math.PI) / 4 + (j % 2 ? Math.PI / 8 : 0); cand.push([p[0] + Math.sin(a) * r, p[1] + Math.cos(a) * r]); } });
    // A burnt-out tank (sheltering behind it, from the enemy) and a shell hole near him.
    if (going === 'foot') {
      for (const z of this.b.wrecks) { const [zx, zy] = this.wreckSpot(z); if (Math.abs(zx - p[0]) < R + 8 && Math.abs(zy - p[1]) < R + 8) cand.push([zx - dir[0] * 4, zy - dir[1] * 4]); }
      for (const z of this.b.craters) if (Math.abs(z.x - p[0]) < R && Math.abs(z.y - p[1]) < R) cand.push([z.x, z.y]);
    }
    // Only mates who could stand within a stride of one of the places looked at count (most of a big block cannot); not
    // those who keep by a weapon or an officer, who go where it goes (counted, a gunner would flee his own loaders' places
    // and they would follow him: back and forth for minutes), and are kept clear of the rest by space.
    const span = rings[rings.length - 1] + sep + 1;
    const near = mates.filter((o) => o !== m && o.fell === undefined && !o.pr && Math.abs(o.spot[0] - p[0]) < span && Math.abs(o.spot[1] - p[1]) < span);
    // (nor on a wreck, for one on tracks or wheels: she backed and turned before it for as long as the fight went on)
    const hulks: Man[] = [], off = VEHICLE.has(m.role) ? this.hullOf(sq, m)[0] : 0;
    if (off) for (const q of this.squads.values()) for (const o of q.men) if (o.fell !== undefined && (o.role === 'tank' || o.role === 'lorry') && Math.abs(o.x - p[0]) < span && Math.abs(o.y - p[1]) < span) hulks.push(o);
    let best = { x: p[0], y: p[1], kind: 'none' as CoverKind, v: -Infinity };
    for (const [cx0, cy0] of cand) {
      const cx = clamp(cx0, 3, f.w - 3), cy = clamp(cy0, 3, f.h - 3);
      // Only within his block's box: a place beyond it he could not keep.
      const [qx, qy] = this.leash(sq, [cx, cy], m.role === 'lorry' ? 116 : -2);
      if (qx !== cx || qy !== cy) continue;
      const g = groundOf(f, cx, cy);
      if (pace[g] <= (going === 'foot' ? 0 : 0.12)) continue;
      const c = this.shelter(cx, cy, g, dir, going === 'foot', m.role === 'tank', m.role === 'gun' && u.team === 'atg');
      let s = c.v - (settle ? 0.008 : 0.015) * Math.hypot(cx - p[0], cy - p[1]);
      if (!(s > best.v)) continue; // a mate near it only makes it worse
      for (const o of near) if (nearer(o.spot[0] - cx, o.spot[1] - cy, sep)) s -= 0.3;
      if (hulks.some((o) => nearer(o.x - cx, o.y - cy, off))) s -= 2;
      if (s > best.v) best = { x: cx, y: cy, kind: c.kind, v: s };
    }
    if (best.v === -Infinity) best = { x: clamp(p[0], 3, f.w - 3), y: clamp(p[1], 3, f.h - 3), kind: 'none', v: 0 };
    if (this.trunks && VEHICLE.has(m.role)) { const at = this.stand(sq, m, [best.x, best.y]); best.x = at[0]; best.y = at[1]; }
    return best;
  }

  /** How much shelter a point gives a man (or a tank: a crest is her hull-down) facing 'dir'. sees: an anti-tank gun, which must see over what is before it, so no crest. */
  private shelter(x: number, y: number, g: Ground, dir: [number, number], foot: boolean, tank: boolean, sees = false): { v: number; kind: CoverKind } {
    const f = this.b.field, C = DR.cover;
    let v = tank ? (g === 'woods' || BUILT.includes(g) ? 0.4 : 0) : C.ground[g];
    let kind: CoverKind = COVER_OF[g] ?? 'none';
    if (v < -1) return { v, kind: 'none' };
    // The edge facing the enemy: a man lines the wood's or the houses' edge, where he can see and fire.
    if (v >= 0.3) { const ahead = groundOf(f, x + dir[0] * 15, y + dir[1] * 15); if (C.ground[ahead] < v - 0.2) v += C.edge; }
    // A fold of ground in front: hull-down for a tank, a bank to lie behind for a man.
    const rise = heightOf(f, x + dir[0] * 15, y + dir[1] * 15) - heightOf(f, x, y);
    const [lo, hi] = DR.ranges.hullDown;
    if (!sees && rise >= (tank ? lo : 0.8) && rise <= (tank ? hi : 4)) { const c = tank ? 0.8 : C.crest; if (c > v - 0.05) { v = Math.max(v, c) + 0.05; kind = 'crest'; } }
    if (foot) {
      for (const z of this.b.wrecks) {
        const [zx, zy] = this.wreckSpot(z), dx = zx - x, dy = zy - y;
        if (Math.abs(dx) > 9 || Math.abs(dy) > 9) continue;
        const d = Math.hypot(dx, dy);
        if (d > 2 && d < 8 && (dx * dir[0] + dy * dir[1]) / d > 0.5 && C.wreck > v) { v = C.wreck; kind = 'wreck'; }
      }
      if (v < C.crater) for (const z of this.b.craters) if (!farther(z.x - x, z.y - y, Math.max(1.5, z.r))) { v = C.crater; kind = 'crater'; break; }
    }
    return { v, kind };
  }

  /**
   * A point pulled inside the block's leash: its box, as the rules hold it, and a margin round it (more for men running).
   * The block is the truth: no man strays from it further than this.
   */
  /**
   * Where a man on foot makes for next, on a field with hedges: the gate on his way, found again when his spot has moved
   * more than 2 m (or he more than 5 m) since, and on through it and beyond. Only a gate inside his block's ring (he
   * never leaves his block for one). He goes through square, a stride either side of the gap, at his own place across it
   * by his number: a section goes through abreast and not in one file on one point.
   */
  // ---- Vehicles' ways (GROUND-4, GROUND-6): through the gaps in the hedges and over the bridges -----------------------

  /** The field's hedge lines by 25 m cell, laid once the hedges are known (they never move; a gap cut in one is a gate). */
  private bankSegs(): Map<number, number[][]> | null {
    const hs = this.b.hedges;
    if (!hs.length) return null;
    if (this.banks && this.banks.n === hs.length) return this.banks.g;
    const g = new Map<number, number[][]>();
    for (const h of hs) for (let i = 1; i < h.points.length; i++) {
      const [ax, ay] = h.points[i - 1], [bx, by] = h.points[i], s = [ax, ay, bx, by];
      for (let c = Math.floor(Math.min(ax, bx) / 25); c <= Math.floor(Math.max(ax, bx) / 25); c++)
        for (let r = Math.floor(Math.min(ay, by) / 25); r <= Math.floor(Math.max(ay, by) / 25); r++) { const k = c * 4096 + r, l = g.get(k); if (l) l.push(s); else g.set(k, [s]); }
    }
    this.banks = { n: hs.length, g };
    return g;
  }

  /**
   * A vehicle's place kept off a hedge bank (GROUND-4): a place within her half width of a hedge line (not in a gap)
   * goes out square from the bank to the side she is on, clear of it. One standing on a bank eases off it so (settle).
   */
  private offBank(sq: Squad, m: Man): void {
    const g = this.bankSegs();
    if (!g) return;
    const still = !MOVING.has(m.pose), [px, py] = still ? [m.x, m.y] : m.spot;
    const [, W] = this.hullOf(sq, m), r = W / 2 + 0.8, c0 = Math.floor(px / 25), r0 = Math.floor(py / 25);
    let best = r, bx = 0, by = 0;
    for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const s of g.get((c0 + i) * 4096 + r0 + j) ?? []) {
      const dx = s[2] - s[0], dy = s[3] - s[1], l2 = dx * dx + dy * dy, k = l2 > 0 ? clamp(((px - s[0]) * dx + (py - s[1]) * dy) / l2, 0, 1) : 0;
      const qx = s[0] + dx * k, qy = s[1] + dy * k, d = Math.hypot(px - qx, py - qy);
      if (d < best) { best = d; bx = qx; by = qy; }
    }
    if (best >= r) return;
    for (const gt of this.b.gates) if (Math.abs(gt.x - px) < 8 && Math.abs(gt.y - py) < 8 && Math.hypot(gt.x - px, gt.y - py) < (gt.width ?? 3) / 2 + 1) return;
    for (const gt of this.b.lanes) if (Math.abs(gt.x - px) < 8 && Math.abs(gt.y - py) < 8 && Math.hypot(gt.x - px, gt.y - py) < gt.width / 2 + 1) return;
    // (out to her own side of it: the side she stands on)
    let nx = px - bx, ny = py - by;
    const side = (m.x - bx) * nx + (m.y - by) * ny;
    if (Math.hypot(nx, ny) < 1e-6 || side < 0) { const h = this.b.hedgeDir(bx, by) ?? [1, 0]; nx = -h[1]; ny = h[0]; if ((m.x - bx) * nx + (m.y - by) * ny < 0) { nx = -nx; ny = -ny; } }
    const nl = Math.hypot(nx, ny) || 1, to: [number, number] = [clamp(bx + (nx / nl) * r, 1, this.b.field.w - 1), clamp(by + (ny / nl) * r, 1, this.b.field.h - 1)];
    if (still) this.settle1(m, to);
    else m.spot = to;
  }

  /**
   * On foot along a hedge: beside it, not down the middle of its bank, where he had to climb at every step (HEDGE_WALK).
   * His way there, as a heading; undefined where no hedge is by him, he is at a gate or a gap in it, he makes across it, or
   * his place is a few steps off.
   */
  private byHedge(m: Man, dx: number, dy: number, d: number): number | undefined {
    const H = HEDGE_WALK, was = m.beside;
    if (was) m.beside = undefined;
    if (d < H.last || !this.b.onHedge(m.x, m.y)) return undefined;
    const g = this.bankSegs();
    if (!g) return undefined;
    const c0 = Math.floor(m.x / 25), r0 = Math.floor(m.y / 25);
    let best = H.off, at: [number, number, number, number] | undefined, corner = false;
    for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const [ax, ay, bx, by] of g.get((c0 + i) * 4096 + r0 + j) ?? NOBODY) {
      const ex = bx - ax, ey = by - ay, l = Math.hypot(ex, ey), k = l > 0 ? clamp(((m.x - ax) * ex + (m.y - ay) * ey) / (l * l), 0, 1) : 0;
      const qx = ax + ex * k, qy = ay + ey * k, off = Math.hypot(m.x - qx, m.y - qy);
      if (off >= H.off || l < 0.1) continue;
      // (where two meet he climbs on straight: turned along one and then the other he went round and round in the corner)
      if (at && Math.abs((at[2] * ex + at[3] * ey) / l) < H.bend) corner = true;
      if (off < best) { best = off; at = [qx, qy, ex / l, ey / l]; }
    }
    if (!at || corner || this.b.climbAt(at[0], at[1], this.trodden) >= 1) return undefined;
    const [qx, qy, hx, hy] = at;
    // (nx, ny): square out from it, to the side he is on (on its very line, the side he is bound for)
    let side = (m.x - qx) * -hy + (m.y - qy) * hx;
    if (Math.abs(side) < 0.05) side = dx * -hy + dy * hx;
    const nx = side < 0 ? hy : -hy, ny = side < 0 ? -hx : hx, out = (dx * nx + dy * ny) / d, want = Math.min(H.most, H.off - best);
    // (once along it he keeps to it till his way cuts it a good deal more squarely, or he set out over it and back at every step)
    if (Math.abs(out) > (was ? H.across[1] : H.across[0])) return undefined;
    m.beside = true;
    if (out >= want) return undefined;
    const on = dx * hx + dy * hy < 0 ? -1 : 1, go = Math.sqrt(1 - want * want) * on, wx = hx * go + nx * want, wy = hy * go + ny * want;
    // (but never against a house or a parked lorry that stands by it: straight on)
    if (this.houses) {
      const x = m.x + wx, y = m.y + wy, clear = this.houses.out(x, y, girthOf(m).r, false);
      if (!clear || clear[0] !== x || clear[1] !== y || this.inHull(x, y)) return undefined;
    }
    return Math.atan2(wx, wy);
  }

  /** A vehicle standing where she cannot stand (a bank, the river) eases off it, a little each step, her place with her. */
  private settle1(m: Man, to: [number, number]): void {
    const dx = to[0] - m.x, dy = to[1] - m.y, d = Math.hypot(dx, dy), s = Math.min(d, 2.5 * DT);
    if (d > 1e-6) { m.x += (dx / d) * s; m.y += (dy / d) * s; }
    m.spot = [m.x, m.y];
  }

  /** Whether the straight way from (x0, y0) to (x1, y1) keeps out of the river by r either side (the rules' cells). */
  private clearLeg(x0: number, y0: number, x1: number, y1: number, r: number): boolean {
    const f = this.b.field, dx = x1 - x0, dy = y1 - y0, d = Math.hypot(dx, dy), n = Math.ceil(d / 6);
    if (d < 1e-6) return !riverAt(groundOf(f, x0, y0));
    const px = (-dy / d) * r, py = (dx / d) * r;
    for (let i = 1; i <= n; i++) {
      const x = x0 + (dx * i) / n, y = y0 + (dy * i) / n;
      if (riverAt(groundOf(f, x, y)) || riverAt(groundOf(f, x + px, y + py)) || riverAt(groundOf(f, x - px, y - py))) return false;
    }
    return true;
  }

  /**
   * The shortest way from cell s to cell g over the rules' cells that are not the river (GROUND-6): a cell to any of its
   * eight, corner-wise only where both cells beside the step are dry too, so a vehicle comes onto a bridge square and
   * runs along it (the field lays its slanting roads so over water). Undefined where none is.
   */
  private cellWay(s: number, g: number): number[] | undefined {
    const f = this.b.field, C = f.cols, R = f.rows, N = C * R;
    const dry = (i: number): boolean => !riverAt(GROUNDS[f.ground[i]]);
    const gs = new Float64Array(N).fill(Infinity), from = new Int32Array(N).fill(-1), shut = new Uint8Array(N);
    const gc = g % C, gr = (g - gc) / C;
    const h = (i: number): number => { const c = i % C, dx = Math.abs(c - gc), dy = Math.abs((i - c) / C - gr); return Math.max(dx, dy) + 0.4142 * Math.min(dx, dy); };
    // (a binary heap of cells by their way so far and the least still to go)
    const hi: number[] = [], hv: number[] = [];
    const push = (i: number, v: number): void => {
      let k = hi.length;
      hi.push(i); hv.push(v);
      while (k > 0) { const p = (k - 1) >> 1; if (hv[p] <= v) break; hi[k] = hi[p]; hv[k] = hv[p]; k = p; }
      hi[k] = i; hv[k] = v;
    };
    const pop = (): number => {
      const top = hi[0], li = hi.pop()!, lv = hv.pop()!;
      if (hi.length) {
        let k = 0;
        for (;;) { const a = 2 * k + 1, b = a + 1; let c = k, cv = lv; if (a < hi.length && hv[a] < cv) { c = a; cv = hv[a]; } if (b < hi.length && hv[b] < cv) c = b; if (c === k) break; hi[k] = hi[c]; hv[k] = hv[c]; k = c; }
        hi[k] = li; hv[k] = lv;
      }
      return top;
    };
    gs[s] = 0; push(s, h(s));
    while (hi.length) {
      const i = pop();
      if (shut[i]) continue;
      shut[i] = 1;
      if (i === g) break;
      const c = i % C, r = (i - c) / C;
      for (let a = -1; a <= 1; a++) for (let b = -1; b <= 1; b++) {
        const cc = c + a, rr = r + b;
        if ((!a && !b) || cc < 0 || rr < 0 || cc >= C || rr >= R) continue;
        const j = rr * C + cc;
        if (shut[j] || !dry(j) || (a && b && (!dry(r * C + cc) || !dry(rr * C + c)))) continue;
        const v = gs[i] + (a && b ? 1.4142 : 1);
        if (v < gs[j]) { gs[j] = v; from[j] = i; push(j, v + h(j)); }
      }
    }
    if (!shut[g]) return undefined;
    const out = [g];
    for (let i = g; i !== s; ) { i = from[i]; out.push(i); }
    return out.reverse();
  }

  /**
   * A vehicle's way round the river to her place where the straight way runs into it (GROUND-6): the cells' way
   * (cellWay, kept while her place stays in its cell and she on the way), cut short where a straight run keeps her half
   * width and more out of the river; a bridge's cells and the cell either end of it are always on it, so she comes onto
   * it lined up and runs over it along the road. The next few points of it (she finds the rest as she goes).
   */
  private dryWay(m: Man, sp: [number, number], r: number): [number, number][] | undefined {
    const f = this.b.field, C = f.cols, R = f.rows, cs = f.cell;
    const cellAt = (x: number, y: number): number => clamp(Math.floor(y / cs), 0, R - 1) * C + clamp(Math.floor(x / cs), 0, C - 1);
    const dry = (i: number): boolean => !riverAt(GROUNDS[f.ground[i]]);
    // (her cell and her place's, or the dry cell nearest each)
    const dryNear = (i: number, bank = false): number => {
      if (dry(i)) return i;
      const c0 = i % C, r0 = (i - c0) / C;
      for (let k = 1; k <= 3; k++) {
        let best = -1, bd = Infinity;
        for (let a = -k; a <= k; a++) for (let b = -k; b <= k; b++) {
          const c = c0 + a, rr = r0 + b;
          if (Math.max(Math.abs(a), Math.abs(b)) !== k || c < 0 || rr < 0 || c >= C || rr >= R || !dry(rr * C + c)) continue;
          // (one in the river herself makes for her bank, never straight onto a bridge from the water)
          const e = a * a + b * b + (bank && GROUNDS[f.ground[rr * C + c]] === 'bridge' ? 100 : 0);
          if (e < bd) { bd = e; best = rr * C + c; }
        }
        if (best >= 0) return best;
      }
      return -1;
    };
    const s = dryNear(cellAt(m.x, m.y), true), g = dryNear(cellAt(sp[0], sp[1]));
    if (s < 0 || g < 0 || s === g) return undefined;
    let cells: number[] | undefined;
    const was = m.wayDry;
    if (was && was.g === g) {
      if (!was.cells) { if (was.s === s) return undefined; }
      else { const k = was.cells.indexOf(s); if (k >= 0) cells = was.cells.slice(k); }
    }
    if (!cells) { cells = this.cellWay(s, g); m.wayDry = { g, s, cells }; }
    if (!cells) return undefined;
    const mid = (i: number): [number, number] => [((i % C) + 0.5) * cs, (Math.floor(i / C) + 0.5) * cs];
    const isBr = (k: number): boolean => k >= 0 && k < cells!.length && GROUNDS[f.ground[cells![k]]] === 'bridge';
    const kept = (k: number): boolean => isBr(k) || isBr(k - 1) || isBr(k + 1);
    const out: [number, number][] = [], last = cells.length - 1;
    let P: [number, number] = [m.x, m.y], k = 1;
    while (out.length < 4 && k <= last) {
      let lim = Math.min(last, k + 12), keep = false;
      for (let q = k; q <= lim; q++) if (kept(q)) { lim = q; keep = true; break; }
      // (her place in a clear run from here, and no bridge between: she goes straight there)
      if (!keep && lim === last && !cells.slice(k).some((_, q) => kept(k + q)) && this.clearLeg(P[0], P[1], sp[0], sp[1], r)) break;
      let j = k;
      for (let q = k + 1; q <= lim; q++) { const [x, y] = mid(cells[q]); if (this.clearLeg(P[0], P[1], x, y, r)) j = q; else break; }
      P = mid(cells[j]);
      out.push(P);
      k = j + 1;
    }
    return out.length ? out : undefined;
  }

  /**
   * A vehicle's place kept out of the river (GROUND-6): on water, it comes back toward her to the first dry ground. One
   * standing in the river eases out of it to the nearest dry ground (settle1).
   */
  private offWater(m: Man): void {
    const f = this.b.field;
    // (the nearest dry ground to a point, within 60 m: a bridge is dry)
    const dry = (px: number, py: number): [number, number] | undefined => {
      let best: [number, number] | undefined, bd = Infinity;
      for (let a = 0; a < 16; a++) for (let rr = 4; rr <= 60; rr += 4) {
        const x = px + Math.sin((a * Math.PI) / 8) * rr, y = py + Math.cos((a * Math.PI) / 8) * rr;
        if (!riverAt(groundOf(f, x, y))) { if (rr < bd) { bd = rr; best = [x, y]; } break; }
      }
      return best;
    };
    if (!MOVING.has(m.pose) || m.v === 0) {
      if (!riverAt(groundOf(f, m.x, m.y))) { if (riverAt(groundOf(f, m.spot[0], m.spot[1]))) m.spot = [m.x, m.y]; return; }
      const to = dry(m.x, m.y);
      if (to) this.settle1(m, to);
      return;
    }
    if (!riverAt(groundOf(f, m.spot[0], m.spot[1]))) return;
    const dx = m.x - m.spot[0], dy = m.y - m.spot[1], d = Math.hypot(dx, dy);
    for (let s = 5; s < d; s += 5) { const x = m.spot[0] + (dx / d) * s, y = m.spot[1] + (dy / d) * s; if (!riverAt(groundOf(f, x, y))) { m.spot = [x, y]; return; } }
    // (she is in the river herself: out to the dry ground nearest her)
    const to = dry(m.x, m.y);
    if (to) m.spot = to;
  }

  // ---- Over the river by the decks the 3D game drew, and nowhere else (Ford) ---------------------------------------

  /** Who is in each lane of each deck and how far the last of them has got, and who still waits for it (each step, before anyone moves). */
  private deckBook(): void {
    const F = this.ford!, t = this.b.t, N = DR.ways.deck;
    // (the wrecks; and for the lines whoever stands about there and waits for no bridge, as one whose block halts on this bank)
    const still: Hull[] = [];
    if (this.hullGrid) for (const cell of this.hullGrid.values()) for (const h of cell) if (h.fixed || (h.m.v === 0 && !MOVING.has(h.m.pose) && !h.m.lined && !h.m.deck)) still.push(h);
    F.runs.forEach((R, k) => {
      const w = R.half / 2, B: Block[] = (this.blocks[k] = []);
      const stand: Block[] = [];
      for (const h of still) {
        const [s, v] = F.along(k, 1, h.m.x, h.m.y);
        if (s < -100 || s > R.len + 100 || Math.abs(v) > 30) continue;
        const f = this.hullFace(h.m), c = Math.abs(Math.sin(f) * R.ux + Math.cos(f) * R.uy), q = Math.abs(Math.cos(f) * R.ux - Math.sin(f) * R.uy);
        stand.push({ s, v, rs: c * h.l + q * h.w, rv: q * h.l + c * h.w });
        if (h.fixed) B.push(stand[stand.length - 1]);
      }
      this.narrow[k] = B.some((b) => Math.abs(b.v) < R.half + b.rv && b.s > N.lead - b.rs && b.s < R.len - N.lead + b.rs);
      this.lanes[k] ??= (R.half >= DR.ways.deck.two ? [w, -w] : [0]).map((off) => ({ off, on: [0, 0], last: [Infinity, Infinity] }));
      for (const L of this.lanes[k]) { L.on = [0, 0]; L.last = [Infinity, Infinity]; }
      for (const dir of [1, -1] as const) this.lineUp(k, dir, stand);
    });
    for (const sq of this.squads.values()) for (const list of [sq.men, sq.veh]) for (const m of list) {
      if (!m.deck || m.fell !== undefined || !(live(sq.u) || this.leavingNow(m))) continue;
      const [k, dir, l] = m.deck, L = this.lanes[k][l], e = dir > 0 ? 0 : 1;
      L.on[e]++; L.last[e] = Math.min(L.last[e], F.along(k, dir, m.x, m.y)[0]);
      m.late = true;
    }
  }

  /** The line at one end of a deck (BridgeLine), each step: who is gone from it, where the rest are, and everyone's place. */
  private lineUp(k: number, dir: 1 | -1, stand: readonly Block[]): void {
    const F = this.ford!, t = this.b.t, N = DR.ways.deck, e = 2 * k + (dir > 0 ? 0 : 1), R = F.runs[k], f = this.b.field;
    const L = (this.crossings[e] ??= new BridgeLine<Man>(N.line, (s, v) => {
      const [x, y] = F.at(k, dir, s, v);
      if (x < 4 || y < 4 || x > f.w - 4 || y > f.h - 4 || F.wet(x, y)) return true;
      if (this.trunks?.off(x, y, Math.atan2(R.ux, R.uy), 0.5, 1.9, DR.trunks.tracks, 1)) return true;
      const o = this.houses?.out(x, y, 2, true);
      return !!this.houses && (!o || o[0] !== x || o[1] !== y);
    }));
    for (let i = L.all.length - 1; i >= 0; i--) {
      const q = L.all[i], m = q.m;
      if (m.fell === undefined && !m.deck && t - q.seen < 1) { [q.s, q.v] = F.along(k, dir, m.x, m.y); q.still = (m.went ?? 0) < 1 ? q.still ?? t : undefined; continue; }
      if (!m.deck) { m.lined = undefined; m.road1 = undefined; }
      L.all.splice(i, 1);
    }
    if (L.all.length) L.arrange(t, dir > 0 ? stand : stand.map((b) => ({ s: R.len - b.s, v: -b.v, rs: b.rs, rv: b.rv })));
  }

  /**
   * How far to the right of a deck's middle a vehicle on her way over it keeps, and how far along the run she has to be
   * there (Infinity: no matter where). Her lane's own line; or by a wreck in her way, the least way aside that takes her
   * past it: on the dry ground before and behind the river as wide as it needs, on the deck itself no further than its
   * side. Where a wreck leaves no such room she shoves by where it is in her way the least, for there is no other way
   * over, and those behind her would wait on the bridge.
   */
  private keeps(sq: Squad, m: Man): [number, number] {
    const [k, dir, l] = m.deck!, F = this.ford!, N = DR.ways.deck, R = F.runs[k], off = this.lanes[k][l].off * dir;
    if (!this.blocks[k].length) return [off, Infinity];
    const [L, W] = this.hullOf(sq, m), hl = L / 2, hw = W / 2, [s, v] = F.along(k, dir, m.x, m.y), by: [number, number, number][] = [];
    let most = R.half + N.round, by1 = Infinity;
    for (const b of this.blocks[k]) {
      const bs = dir > 0 ? b.s : R.len - b.s, r = b.rs + hl;
      if (Math.abs(b.v) > R.half + b.rv + hw || bs + r < s || bs - r > s + N.ahead) continue;
      by.push([bs, b.v * dir, b.rv + hw + N.past]);
      if (bs + r > N.lead && bs - r < R.len - N.lead) most = Math.max(0, R.half - hw);
      if (bs - r > s) by1 = Math.min(by1, bs - r);
    }
    if (!by.length) return [off, Infinity];
    let best = off, least = Infinity;
    const weigh = (c: number, at: number): void => {
      const a = clamp(c, -most, most), over = by.reduce((x, [, w, r]) => Math.max(x, r - Math.abs(a - w)), 0);
      if (Math.abs(a) > R.half && F.wet(...F.at(k, dir, at, a))) return;
      const cost = 10 * over + Math.abs(a - off) + 0.5 * Math.abs(a - v);
      if (cost < least - 1e-6) { least = cost; best = a; }
    };
    weigh(off, 0);
    for (const [bs, w, r] of by) { weigh(w + r, bs); weigh(w - r, bs); }
    return [best, by1];
  }

  /**
   * Whether a vehicle on her way over a deck (m.deck) has still to swing onto her lane from the line, the water ahead of
   * her: she goes slowly and makes for its near end till she is square to the bridge.
   */
  private swinging(sq: Squad, m: Man): boolean {
    const [k, dir] = m.deck!, [s, v] = this.ford!.along(k, dir, m.x, m.y);
    return s < DR.ways.deck.lead + DR.ways.deck.bank && Math.abs(v - this.keeps(sq, m)[0]) > 1;
  }

  /** The point she makes for on her way over a deck: a little ahead of her in her lane, and short of a wreck she has still to swing out round. */
  private inLane(sq: Squad, m: Man): [number, number] {
    const [k, dir] = m.deck!, F = this.ford!, N = DR.ways.deck, [s, v] = F.along(k, dir, m.x, m.y), [off, by] = this.keeps(sq, m);
    const to = this.swinging(sq, m) ? Math.min(s + N.look, Math.max(s, 0) + 2) : s + N.look;
    return F.at(k, dir, Math.abs(v - off) > 1 ? Math.min(to, by) : to, off);
  }

  /**
   * A vehicle come to deck k's near end takes her place in the line for it (BridgeLine): in a file along the road, into it
   * from behind. Undefined when it is her turn and she is on her way over it: she heads a file and is up to it, nobody who
   * heads another and would take the same lane has waited longer (a tank counts DR.ways.deck.tank seconds more), and there
   * is a lane for her with nobody coming the other way and the one before her well on. On a deck of two lanes those on
   * the right of the road take the right one, and the left too while nobody waits at the far end nor to the left of the
   * road; those on the left the left one, while nobody waits at the far end. One of a single lane goes by turns,
   * DR.ways.deck.turn seconds to each end while others wait at the other. Else the point she makes for, or where she stands.
   */
  private inLine(sq: Squad, m: Man, k: number, dir: 1 | -1): [number, number] | undefined {
    const F = this.ford!, N = DR.ways.deck, t = this.b.t, e = dir > 0 ? 0 : 1, line = this.crossings[2 * k + e], far = this.crossings[2 * k + 1 - e], lanes = this.lanes[k];
    const tank = m.role === 'tank', theirs = far.all.some((q) => far.ready(q, t));
    let me = line.all.find((q) => q.m === m);
    if (!me) {
      const [s, v] = F.along(k, dir, m.x, m.y), [L, W] = this.hullOf(sq, m), both = !far.all.length && lanes.every((q) => q.on[1 - e] === 0);
      const file = line.pick(tank, s, v, L / 2, W / 2, both);
      // (still well off the end of the line: she makes for its tail)
      if (Math.hypot(s, v) > 60 + 3.5 * line.all.length) return this.dryAt(k, dir, -N.up - 10 - 4 * line.all.length, N.line.files[file], m);
      const tows = m.role === 'lorry' && sq.men.some((g) => g.role === 'gun' && !g.ml && g.pose === 'towed' && g.fell === undefined && this.tractorOf(sq, g) === m);
      me = line.join(m, file, tank, t, L + N.line.gap + (tows ? 6 : 0), L / 2, W / 2, s, v);
    }
    me.seen = t; m.lined = m.late = true;
    if (line.ready(me, t)) {
      const ready = (q: Waiting<Man>): boolean => t - q.seen < 0.3 && line.ready(q, t), left = (q: Waiting<Man>): boolean => N.line.files[q.file] < 0;
      const due = (q: Waiting<Man>): number => q.since - (q.tank ? N.tank : 0), one = lanes.length < 2 || this.narrow[k], lefts = line.all.some((q) => left(q) && ready(q));
      // (the lanes she may take, the better first)
      const may = (q: Waiting<Man>): number[] => one ? [lanes.length > 1 ? e : 0] : left(q) ? (theirs ? [e] : [1 - e]) : theirs || lefts ? [e] : [e, 1 - e];
      // (the one before her in her lane well on, and the one in the other on her way, or the two swing onto the bridge through
      // each other)
      // (one who stands right before the bridge already goes ahead of those still on their way to it, who can't pass her)
      const by = me.s > -N.lead && Math.abs(me.v) < F.runs[k].half + 2;
      const room = (l: number): boolean => lanes[l].on[1 - e] === 0 && (by || lanes.every((q, i) => q.last[e] > (i === l ? Math.min(N.go, me!.s + 9) : N.abreast)));
      let l = may(me).find((q) => room(q)) ?? -1;
      if (l >= 0 && !by && line.all.some((q) => q !== me && q.file !== me!.file && may(q).includes(l) && ready(q) && due(q) < due(me!))) l = -1;
      if (l >= 0 && one) {
        const own = this.turnsAt[k] ?? (this.turnsAt[k] = [dir, t]), ours = own[0] === dir;
        if (!lanes.every((_, i) => room(i)) || (theirs && (t - own[1] > N.turn) === ours)) l = -1;
        else if (!ours) this.turnsAt[k] = [dir, t];
      }
      if (l >= 0) {
        line.all.splice(line.all.indexOf(me), 1);
        lanes[l].on[e]++; lanes[l].last[e] = F.along(k, dir, m.x, m.y)[0]; m.deck = [k, dir, l]; m.lined = undefined; m.road1 = undefined;
        return undefined;
      }
    }
    const to = line.next(me);
    if (to) { m.road1 = undefined; return this.dryAt(k, dir, to[0], to[1], m, -me.back, N.line.files[me.file]); }
    m.road1 = me.in ? Math.atan2(F.runs[k].ux * dir, F.runs[k].uy * dir) : undefined;
    return [m.x, m.y];
  }

  /** A point of the way into the line before deck k: itself, or where that is in the river her place, or else where she is. */
  private dryAt(k: number, dir: 1 | -1, s: number, v: number, m: Man, ps = s, pv = v): [number, number] {
    const F = this.ford!, f = this.b.field;
    for (const [a, b] of [[s, v], [ps, pv]]) { const p = F.at(k, dir, a, b); if (p[0] > 2 && p[1] > 2 && p[0] < f.w - 2 && p[1] < f.h - 2 && F.clear(m.x, m.y, p[0], p[1])) return p; }
    return [m.x, m.y];
  }

  /**
   * Where a vehicle makes for next where the river is on her way (Ford.way): round it to a deck's near end, there in line
   * till her turn comes (inLine), and along it to the far bank, whatever becomes of her place meanwhile. Null:
   * straight to her place, or by the gaps in the hedges (gaps).
   */
  private fordVia(sq: Squad, m: Man, sp: [number, number], gaps: () => [number, number] | null): [number, number] | null {
    const F = this.ford!;
    m.lined = undefined;
    if (m.deck) {
      const [k, dir] = m.deck;
      if (F.along(k, dir, m.x, m.y)[0] < F.runs[k].len - 1) return this.inLane(sq, m);
      m.deck = undefined; m.legs = undefined; m.viaFor = undefined;
    }
    // (in the river's margin and on no deck: out of it first)
    if (F.wet(m.x, m.y)) { const to = F.dry(m.x, m.y, false); if (to) return to; }
    if (!m.viaFor || farther(sp[0] - m.viaFor[0], sp[1] - m.viaFor[1], 2) || !m.viaAt || farther(m.x - m.viaAt[0], m.y - m.viaAt[1], 5)) {
      m.viaFor = [sp[0], sp[1]]; m.viaAt = [m.x, m.y];
      const w = F.way(m.x, m.y, sp[0], sp[1], m.wayDry);
      m.legs = w.legs; m.wayDry = w.kept; m.via = undefined;
    }
    while (m.legs?.length) {
      const L = m.legs[0], D = L.k !== undefined ? L : m.legs[1]?.k !== undefined ? m.legs[1] : undefined;
      if (D) return this.inLine(sq, m, D.k!, D.dir!) ?? this.inLane(sq, m);
      if (Math.hypot(L.x - m.x, L.y - m.y) >= DR.ways.reach[0]) return [L.x, L.y];
      m.legs.shift();
    }
    // (no bridge leads there, as where the only one is blown: she halts short of the river, for driven on into its margin
    // and turned back out of it at each step she shook to and fro on the bank)
    const gap = gaps();
    if (!m.wayDry || m.wayDry.cells) return gap;
    const to = gap ?? sp, dx = to[0] - m.x, dy = to[1] - m.y, d = Math.hypot(dx, dy), near = DR.ways.deck.look;
    return d <= near || F.clear(m.x, m.y, m.x + (dx / d) * near, m.y + (dy / d) * near) ? gap : [m.x, m.y];
  }

  /**
   * A towed gun goes over a bridge, and stands in line for it, on her tractor's hitch, 6 m behind her (as a leaving one does, leaveStep), and is off
   * the deck when she is past its run. False: no tractor of hers by her that does, and she goes as she did.
   */
  private onHitch(sq: Squad, m: Man): boolean {
    if (m.ml || m.pose !== 'towed') return false;
    const w = this.tractorOf(sq, m);
    if (!w || w.fell !== undefined || (!w.deck && !m.deck && !w.lined)) return false;
    const e = Math.hypot(w.x - m.x, w.y - m.y);
    if (e > 14 || e < 0.5) return false;
    m.late = true;
    if (w.deck) m.deck = [w.deck[0], w.deck[1], w.deck[2]];
    else if (m.deck && this.ford!.along(m.deck[0], m.deck[1], m.x, m.y)[0] > this.ford!.runs[m.deck[0]].len) m.deck = undefined;
    const k = 1 - 6 / e, dx = (w.x - m.x) * k, dy = (w.y - m.y) * k, d = Math.hypot(dx, dy), s = Math.min(1, (((w.went ?? 0) + 2) * DT) / Math.max(d, 1e-6));
    m.x += dx * s; m.y += dy * s;
    m.face = turnTo(m.face, bearing(m.x, m.y, w.x, w.y), TURN.wheels * DT);
    m.v = w.v; m.spot = [m.x, m.y];
    return true;
  }

  /** On a deck she keeps going, whatever her block does or she would fire at: nobody halts on a bridge. */
  private onward(sq: Squad, m: Man): void {
    if (m.role === 'lorry' && sq.hop !== undefined) return;
    if (!MOVING.has(m.pose) || m.pose === 'reverse') m.pose = m.role === 'gun' ? 'towed' : 'drive';
    m.v = Math.max(m.v, DR.ways.deck.pace);
    if (this.swinging(sq, m)) m.v = Math.min(m.v, DR.ways.deck.swing);
  }

  /** A vehicle's place kept where she may stand (Ford.bars): out of the river, and off the bridges and the ways onto them. */
  private offFord(m: Man): void {
    const F = this.ford!;
    if (m.deck) return;
    if (!MOVING.has(m.pose) || m.v === 0) {
      if (F.bars(m.x, m.y)) { const to = F.dry(m.x, m.y); if (to) this.settle1(m, to); return; }
      if (F.bars(m.spot[0], m.spot[1])) m.spot = [m.x, m.y];
      return;
    }
    if (!F.bars(m.spot[0], m.spot[1])) { m.shore = undefined; return; }
    // (her place in the river moves with her block: she keeps to the bank she was given while that is about as near, and
    // doesn't go from one side of a bridge to the other as the nearest one changes)
    const to = F.shore(m.spot[0], m.spot[1]), was = m.shore;
    if (!to) return;
    if (was && Math.hypot(was[0] - m.spot[0], was[1] - m.spot[1]) < Math.hypot(to[0] - m.spot[0], to[1] - m.spot[1]) + 15) m.spot = [was[0], was[1]];
    else { m.shore = to; m.spot = [to[0], to[1]]; }
  }

  /** Every vehicle standing where none may, put on the nearest ground where she may (as the men are laid, before the clock runs). */
  private dryAll(sq: Squad): void {
    const F = this.ford;
    if (!F) return;
    for (const list of [sq.men, sq.veh]) for (const m of list) {
      if (!VEHICLE.has(m.role) || m.fell !== undefined || !F.bars(m.x, m.y)) continue;
      const to = F.dry(m.x, m.y);
      if (to) { m.x = to[0]; m.y = to[1]; m.spot = to; }
    }
  }

  /**
   * The 3D field's bridges as it laid them (LiveBattle.decks; Brian, 23 December 2026: "the tanks are driving in the
   * water", "they should only go over bridges"): from now on every vehicle keeps off the water as it is drawn and crosses
   * it on their decks alone. None, or a field with no river: by the rules' squares, as before. Looks only: the fight never
   * reads them. How many decks can be crossed.
   */
  decksOn(list: readonly Deck[]): number {
    this.ford = Ford.of(this.b.field, list, DR.ways.deck); this.crossings = []; this.lanes = []; this.turnsAt = []; this.blocks = []; this.narrow = [];
    for (const sq of this.squads.values()) this.dryAll(sq);
    return this.ford?.runs.length ?? 0;
  }

  /**
   * A vehicle's way to her place (via): round the river and over a bridge where the straight way runs into it by her
   * half width and more (dryWay), else through the gap in the hedge where it meets one (gateFor, the gap's middle, from
   * far enough out to drive through it square).
   */
  private wayFor(sq: Squad, m: Man): [number, number][] | undefined {
    const sp = m.spot, r = this.hullOf(sq, m)[1] / 2 + 1.5;
    if (this.wet && !this.clearLeg(m.x, m.y, sp[0], sp[1], r)) { const w = this.dryWay(m, sp, r); if (w) return w; }
    return this.gateFor(sq, m, true);
  }

  private via(sq: Squad, m: Man): [number, number] | null {
    const sp = m.spot, veh = VEHICLE.has(m.role);
    if (veh && this.ford) return this.fordVia(sq, m, sp, () => this.gapVia(sq, m, sp));
    if (!m.viaFor || farther(sp[0] - m.viaFor[0], sp[1] - m.viaFor[1], 2) || (!m.via?.length && (!m.viaAt || farther(m.x - m.viaAt[0], m.y - m.viaAt[1], 5)))) {
      m.viaFor = [sp[0], sp[1]]; m.viaAt = [m.x, m.y]; m.via = veh ? this.wayFor(sq, m) : this.gateFor(sq, m);
    }
    // (a vehicle passes her way's points within a few metres: she cannot turn on the spot)
    while (m.via?.length && Math.hypot(m.via[0][0] - m.x, m.via[0][1] - m.y) < (veh ? (this.b.gates.length || this.b.lanes.length ? DR.ways.reach[0] : DR.ways.reach[1]) : 0.4)) {
      const by = m.via.shift(); if (veh) m.mouth = by;
      if (!m.via.length) { m.viaAt = [m.x, m.y]; m.via = veh ? this.wayFor(sq, m) : this.gateFor(sq, m); break; }
    }
    return m.via?.[0] ?? null;
  }

  /** The gap in the hedge a vehicle makes for next (gateFor), where the river is not on her way (fordVia). */
  private gapVia(sq: Squad, m: Man, sp: [number, number]): [number, number] | null {
    if (!this.b.gates.length && !this.b.lanes.length) return null;
    if (!m.gapFor || farther(sp[0] - m.gapFor[0], sp[1] - m.gapFor[1], 2) || (!m.via?.length && (!m.gapAt || farther(m.x - m.gapAt[0], m.y - m.gapAt[1], 5)))) {
      m.gapFor = [sp[0], sp[1]]; m.gapAt = [m.x, m.y]; m.via = this.gateFor(sq, m, true);
    }
    while (m.via?.length && Math.hypot(m.via[0][0] - m.x, m.via[0][1] - m.y) < DR.ways.reach[0]) {
      m.mouth = m.via.shift();
      if (!m.via.length) { m.gapAt = [m.x, m.y]; m.via = this.gateFor(sq, m, true); break; }
    }
    return m.via?.[0] ?? null;
  }

  /**
   * Through the hedges (LAND.crossing): where a drawn vehicle goes over a bank the 3D game flattens it, in one of the
   * rules' lanes or not (a towed gun, a jeep, a tank eased out of her way), so the drawn men run through there, and make
   * for the lanes one went through. Looks only: the fight never reads it.
   */
  private tread(x0: number, y0: number, x1: number, y1: number): void {
    const k = this.b.hedgeMeet(x0, y0, x1, y1);
    if (!k || k.kind === 'wall') return;
    for (const g of this.b.lanes) if (Math.abs(g.x - k.x) < 3 && Math.abs(g.y - k.y) < 3) g.flat = true;
    if (!this.trodden.some((g) => Math.abs(g.x - k.x) < 2 && Math.abs(g.y - k.y) < 2)) this.trodden.push({ x: k.x, y: k.y, width: LAND.crossing.width });
  }

  private gateFor(sq: Squad, m: Man, veh = false): [number, number][] | undefined {
    const long = veh ? this.hullOf(sq, m)[0] / 2 : 0, g = this.b.gateOn(m.x, m.y, m.spot[0], m.spot[1], 0, long);
    if (!g) return undefined;
    // (a vehicle may go as far out as the ring round her block for a gap: she never goes through a bank)
    const [lx, ly] = this.leash(sq, [g.x, g.y], veh ? DR.ways.leash : 0);
    if (Math.hypot(lx - g.x, ly - g.y) > 0.5) return undefined;
    // Along the hedge and square across it, the square pointing to his spot's side.
    let [hx, hy] = this.b.hedgeDir(g.x, g.y) ?? [0, 0];
    if (!hx && !hy) { const wx = g.x - m.x, wy = g.y - m.y, wl = Math.hypot(wx, wy) || 1; hx = -wy / wl; hy = wx / wl; }
    let nx = -hy, ny = hx;
    if ((m.spot[0] - g.x) * nx + (m.spot[1] - g.y) * ny < 0) { nx = -nx; ny = -ny; }
    // (a vehicle: through its middle, from her length and more out, so she goes through it square)
    const half = Math.max(0, (g.width ?? 3) / 2 - 0.5), o = veh ? 0 : (roll(this.seed, sq.u.id, m.n, 61) * 2 - 1) * half, S = veh ? long + 3 : 1.5;
    const cx = g.x + hx * o, cy = g.y + hy * o, at = (m.x - g.x) * nx + (m.y - g.y) * ny;
    // Already in the gap (in line with it and within a stride of it), he goes on through; anywhere else, to its mouth.
    const inGap = Math.abs((m.x - cx) * hx + (m.y - cy) * hy) <= half + 0.5;
    const way: [number, number][] = [];
    // (a vehicle short of the gap and out of line with it lines up on it first, her length further out: she cannot turn
    // in the gap)
    // (one who has been at its mouth goes on through, a little out of line or not: sent back to the mouth at every new
    // look, she swung about before the gap)
    const mouth: [number, number] = [cx - nx * S, cy - ny * S];
    if (veh && !inGap && m.mouth && !farther(m.mouth[0] - mouth[0], m.mouth[1] - mouth[1], 0.5) && at > -S - DR.ways.reach[1] && at < S - 0.3
      && Math.abs((m.x - cx) * hx + (m.y - cy) * hy) <= half + DR.ways.reach[1]) return [[cx + nx * S, cy + ny * S]];
    if (veh && !inGap && at < -S - DR.ways.lead + 1) way.push([cx - nx * (S + DR.ways.lead), cy - ny * (S + DR.ways.lead)]);
    if (!inGap || at < -S + 0.3) way.push(mouth);
    if (!inGap || at < S - 0.3) way.push([cx + nx * S, cy + ny * S]);
    return way.length ? way : undefined;
  }

  private leash(sq: Squad, p: [number, number], extra = 0): [number, number] {
    const u = sq.u, m = (sq.phase === 'flee' ? 70 : RING) + extra;
    if (!sq.ax || sq.ax[0] !== u.face) { const [rx0, ry0] = right(u.face), [fx0, fy0] = fwd(u.face); sq.ax = [u.face, rx0, ry0, fx0, fy0]; }
    const ax = sq.ax, rx = ax[1], ry = ax[2], fx = ax[3], fy = ax[4];
    const dx = p[0] - u.x, dy = p[1] - u.y, a0 = dx * rx + dy * ry, l0 = dx * fx + dy * fy;
    const a = clamp(a0, -u.w / 2 - m, u.w / 2 + m), l = clamp(l0, -u.d / 2 - m, u.d / 2 + m);
    return a === a0 && l === l0 ? p : [u.x + a * rx + l * fx, u.y + a * ry + l * fy];
  }

  /**
   * The way a block's vehicles go: the ground it made over the last few seconds (MOUNT.span). Its way of the moment
   * swings by ten degrees and back at every look as it wheels or is shoved, and a lorry that steers for a point a second
   * ahead along that wove from side to side down the road.
   */
  private bearing(sq: Squad): number {
    return sq.net > 0.5 ? Math.atan2(sq.wx, sq.wy) : sq.heading;
  }

  /**
   * Keeps a man (a tank, a lorry) at a place that moves with his block: he heads a little ahead of it, so he keeps its
   * pace and never stops short; one left behind closes up faster. When the block halts he reaches it and settles.
   */
  private follow(sq: Squad, m: Man, s: [number, number], pose: Pose, mul = 1, pace = sq.speed, slack = 0): void {
    const v = pace, on = v > 0.4, [hx, hy] = fwd(VEHICLE.has(m.role) ? this.bearing(sq) : sq.heading);
    if (!on && this.trunks && VEHICLE.has(m.role)) s = this.stand(sq, m, s);
    const off = Math.hypot(s[0] - m.x, s[1] - m.y), behind = (s[0] - m.x) * hx + (s[1] - m.y) * hy;
    // He heads for a point a second and a half ahead of his place (or of himself, where he is ahead of it), so he never
    // runs onto it while the block moves; behind his place he closes up, ahead of it he eases off, and well ahead of it
    // he waits for the line to come up to him (he never turns back to it).
    const lead = on ? v * 1.5 + clamp(-behind, 0, 10) : 0;
    m.spot = [s[0] + hx * lead, s[1] + hy * lead]; m.slotAt = s; m.cover = 'none';
    // (men who leave the field: a man of a routing block on foot never stops dead in mid-flight to wait for the rest:
    // well ahead of his place he only slackens to a jog of his own until they come up with him; AI-4, Brian 25 Nov
    // "some soldiers freeze and then disapear")
    const jog = this.exits && sq.phase === 'flee' && !VEHICLE.has(m.role) && !CARRIED.has(pose) ? v * (0.5 + 0.2 * roll(this.seed, sq.u.id, m.n, 501)) : 0;
    const ahead = on && behind < -8 - v * 1.5 - slack;
    // (he jogs on the block's way from where he is, never back to a place behind him)
    if (ahead && jog > 0) m.spot = [m.x + hx * (jog * 1.5 + 3), m.y + hy * (jog * 1.5 + 3)];
    const own = this.ownpace && on && !ahead && !VEHICLE.has(m.role) && !CREWED.has(m.role) && !CARRIED.has(pose) && !m.pr;
    m.v = own ? v * this.paceOf(sq, m, behind, mul)
      : on ? (ahead ? jog : v * (behind > 6 ? 1.4 * mul : behind > 2 ? 1.1 : behind < -2 ? 0.85 : 1)) : off > 1 ? 2.5 : 0;
    // The gait for the pace: no man creeps or strolls at a run.
    // (and he keeps the one he is at till his pace is well past it: at the edge of two he changed over at every look)
    const was = m.pose;
    m.pose = pose === 'walk' && m.v > (was === 'run' ? 2 : 2.8) ? 'run' : pose === 'creep' && m.v > (was === 'advance' ? 2.2 : 3) ? 'advance' : pose === 'crawl' && m.v > (was === 'creep' ? 1.4 : 1.8) ? 'creep' : pose;
    // A man runs no faster than a man can (a lorry or a tank as fast as hers): the block's box carries him beyond that.
    // (a lorry far behind a block that has halted does not amble up to it)
    if (!on && m.role === 'lorry') m.v = clamp(off / 6, m.v, 10);
    m.v = Math.min(m.v, m.role === 'tank' ? tankTop(sq) : m.role === 'lorry' || m.role === 'gun' ? 16 : pose === 'ride' ? 14 : CATCH_UP);
    if (m.v === 0) { m.spot = [m.x, m.y]; this.arrive(sq, m); }
  }

  /**
   * Each man his own pace (DR.ownpace): his pace on the move as a share of his block's, from how far behind his place he
   * is. In step with it he goes a little faster or slower than it, his own way for a spell of his own; he lets himself
   * fall back his own few metres (lag) before he closes up, at his own rate, till he is level; and he eases off once his
   * own few metres ahead. Far behind, he runs as any man does.
   */
  private paceOf(sq: Squad, m: Man, behind: number, mul: number): number {
    const O = DR.ownpace, id = sq.u.id, of = ([lo, hi]: [number, number], salt: number): number => lo + (hi - lo) * roll(this.seed, id, m.n, salt);
    const lag = of(O.lag, 524), ahead = of(O.ahead, 525);
    if (behind > lag + 4) { m.closing = true; return 1.4 * mul; }
    if (behind > lag) m.closing = true;
    else if (behind < 0.5) m.closing = false;
    if (m.closing) return of(O.close, 526);
    if (behind < -ahead) return 0.85;
    const every = of(O.every, 527), win = Math.floor(this.b.t / every + roll(this.seed, id, m.n, 528));
    return of(O.pace, 529) * (O.spell[0] + (O.spell[1] - O.spell[0]) * roll(this.seed, id, m.n, win, 530));
  }

  /** Sends a man to a place near p (the best shelter there unless 'open'), at a pace, in a pose. */
  private go(sq: Squad, m: Man, p: [number, number], pose: Pose, pace: number, until: number, dir?: [number, number], reach?: number): void {
    p = this.leash(sq, p, -4);
    const low = tallOf(m.pose) === 0, best = this.seek(sq, m, p, dir ?? this.threatDir(sq), sq.men, reach);
    m.spot = [best.x, best.y]; m.cover = best.kind; m.slotAt = p;
    m.pose = pose; m.v = pace; m.until = until;
    // (a short way: on his belly where he is lying, else at a pace that makes it more than a stride; BODY)
    if (VEHICLE.has(m.role) || pose === 'crawl') return;
    const d = Math.hypot(best.x - m.x, best.y - m.y);
    if (low && d < BODY.crawl) { m.pose = 'crawl'; m.v = BODY.pace; m.until = Math.max(until, this.b.t + d / BODY.pace + 0.5); }
    else m.v = Math.min(pace, Math.max(1.4, d / BODY.rush));
  }

  /**
   * Squad life: on ground the rules call field works, with nothing before him all the same. The 3D field digs trenches
   * there and gives most of the men a place at their wall (trenchesOn, digIn); where it has none (a man over their number,
   * one who took the works from their owners, a field drawn without them) a whole line stood upright in the open to shoot.
   * Such a man goes down as he would on any open ground.
   */
  private bare(m: Man): boolean { return this.life && m.cover === 'works' && m.dig === undefined; }

  /** Which of those shoot from the knee (DR.life.bare), each man always the same way. */
  private knees(m: Man): boolean { return roll(this.seed, m.n, 171) < DR.life.bare; }

  /** The firing pose for where he lies: standing in fieldworks or at a window, kneeling in woods or behind rocks or a crest, lying in the open. */
  private firePose(m: Man): Pose {
    if (m.role === 'mg') return 'lmg_burst';
    if (this.bare(m)) return this.knees(m) ? 'fire_kneel' : 'fire_prone';
    switch (m.cover) {
      case 'works': case 'building': return 'fire_stand';
      case 'woods': case 'rock': case 'wreck': case 'rough': return 'fire_kneel';
      default: return 'fire_prone';
    }
  }

  /**
   * Squad life: off his sights a moment where he lies (a fresh clip, a stoppage, a look for his target): ducked below the
   * parapet or the sill, head down behind his tree or his rock; in the open still at his rifle, not firing (a machine
   * gun silent on its bipod). The poses the 3D game already has: there is no reload clip yet (the soldier modeller's to
   * make; once there is one, this is where it goes).
   */
  private lowPose(m: Man): Pose {
    if (m.role === 'mg') return 'hide';
    if (this.bare(m)) return this.knees(m) ? 'cower' : 'hide';
    switch (m.cover) {
      case 'works': case 'building': return 'wait';
      case 'woods': case 'rock': case 'wreck': case 'rough': return 'cower';
      default: return 'hide';
    }
  }

  /** The nearest standing man of the block it fights, else a point in that block: where he fires. */
  private aimAt(m: Man, e: LandUnit | null): [number, number] | undefined {
    if (!e) return undefined;
    const sq = this.squads.get(e.id);
    if (!sq) return [e.x, e.y];
    // The nearest key man, and (drawn as sections) the nearest man of his section.
    const M = this.memo(sq);
    let best: Man | undefined, d = Infinity;
    for (const o of M.keys) { const dd = Math.hypot(o.x - m.x, o.y - m.y); if (dd < d) { d = dd; best = o; } }
    if (best && sq.tier >= 1) for (let g = 0; g < 8; g++) for (const o of M.bySec.get(best.k * 8 + g) ?? []) { const dd = Math.hypot(o.x - m.x, o.y - m.y); if (dd < d) { d = dd; best = o; } }
    const at: [number, number] = best ? [best.x, best.y] : [e.x, e.y];
    return this.clearline ? this.pick(m, e, at) : at;
  }

  // ---- A shooter's own line (Drill.clearline) ----

  /** How far a line from one point to another gets before the ground, a closed hedge, a wood or a house stands in it, metres; Infinity where it is open. 'any': whatever stands in it will do, not the first. */
  private far(ax: number, ay: number, za: number, bx: number, by: number, any = false, zb: number = OWN_LINE.foot): number {
    const S = this.b.lines(), L = Math.hypot(bx - ax, by - ay), O = OWN_LINE, at = S.stopped(ax, ay, za, bx, by, zb);
    if (!this.houses || L < 3 || (any && at < Infinity)) return at;
    const z0 = S.groundAt(ax, ay) + za, z1 = S.groundAt(bx, by) + zb;
    return Math.min(at, this.houses.between(ax, ay, bx, by, O.own, (x, y, s) => z0 + ((z1 - z0) * s) / L < S.groundAt(x, y) + O.roof));
  }

  /** A shooter's eye over his own ground, metres. */
  private eye(m: Man): number { return m.role === 'tank' ? OWN_LINE.tank : m.role === 'gun' ? OWN_LINE.gun : OWN_LINE.foot; }

  /** Whether a shooter's line from where he is now to a point is open. */
  private lineOpen(m: Man, x: number, y: number): boolean { return this.far(m.x, m.y, this.eye(m), x, y, true) === Infinity; }

  /** How far a shooter's own line to a point gets (far), from where he is now; the last answer kept while neither end has moved. */
  private lineTo(m: Man, x: number, y: number): number {
    const w = this.lined.get(m), k = OWN_LINE.keep;
    if (w && nearer(w.x - m.x, w.y - m.y, k) && nearer(w.tx - x, w.ty - y, k)) return w.far;
    const far = this.far(m.x, m.y, this.eye(m), x, y);
    this.lined.set(m, { x: m.x, y: m.y, tx: x, ty: y, far });
    return far;
  }

  /** Whether his own line to a point is open (always, with `clearline` off). */
  private sees(m: Man, p: readonly [number, number]): boolean { return !this.clearline || this.lineTo(m, p[0], p[1]) === Infinity; }

  /**
   * Whom he fires at, of block e or beyond: the man the drill gave him (at) where he sees him, else the one his section
   * found last, else the first they find now (OWN_LINE). Nobody: a tank or a gun keeps her barrel on where the enemy is; a
   * man keeps up fire at what hides them for a spell, or holds it (undefined).
   */
  private pick(m: Man, e: LandUnit, at: [number, number]): [number, number] | undefined {
    if (this.sees(m, at)) return at;
    const O = OWN_LINE, t = this.b.t, own = this.ownBlock(m), stop = this.lineTo(m, at[0], at[1]);
    if (own) {
      const key = own.u.id * 4096 + (m.sec ?? m.k) * 4 + (VEHICLE.has(m.role) ? 1 : 0), w = this.found.get(key);
      const up = (x: Man | null): x is Man => !!x && x.fell === undefined && x.lv === undefined && x.gone === undefined;
      if (w && t - w.t < O.again) { if (up(w.on) && this.sees(m, [w.on.x, w.on.y])) return [w.on.x, w.on.y]; }
      else {
        const on = this.look(own, m, e);
        this.found.set(key, { t: t + O.again * 0.4 * (roll(this.seed, own.u.id, m.n, Math.round(t * 10), 640) - 0.5), on });
        if (on) return [on.x, on.y];
      }
    }
    if (VEHICLE.has(m.role)) return at;
    return stop >= O.far && roll(this.seed, m.n, own?.u.id ?? 0, Math.floor(t / O.spell + roll(this.seed, m.n, 641)), 642) < O.blind ? at : undefined;
  }

  /** The block a model belongs to. */
  private ownBlock(m: Man): Squad | undefined {
    let sq = this.blockOf.get(m);
    if (!sq) for (const q of this.squads.values()) if (q.men.includes(m) || q.veh.includes(m)) { sq = q; this.blockOf.set(m, q); break; }
    return sq;
  }

  /** Someone a shooter sees of block e, or of the nearest other blocks his side knows: their key men, nearest first, and some of the nearest sections' men. */
  private look(sq: Squad, m: Man, e: LandUnit): Man | null {
    const O = OWN_LINE, b = this.b, reach = m.role === 'tank' || m.role === 'gun' ? 1500 : DR.ranges.bound * 1.5;
    const past = b.units.filter((x) => x !== e && x.side !== sq.u.side && fighting(x) && b.known(x)).map((x) => ({ x, d: Math.hypot(x.x - m.x, x.y - m.y) - Math.max(x.w, x.d) / 2 })).filter((q) => q.d < reach).sort((p, q) => p.d - q.d).slice(0, O.others);
    for (const u of [e, ...past.map((q) => q.x)]) {
      const q = this.squads.get(u.id);
      if (!q) continue;
      const M = this.memo(q), keys = M.keys.map((x) => ({ x, d: Math.hypot(x.x - m.x, x.y - m.y) })).sort((p, r) => p.d - r.d);
      for (const { x } of keys) if (this.lineOpen(m, x.x, x.y)) return x;
      let n = 0;
      if (q.tier >= 1) for (const { x } of keys.slice(0, 4)) {
        for (let g = 0; g < O.mates; g++) {
          const men = M.bySec.get(x.k * 8 + g);
          if (!men?.length) continue;
          const y = men[Math.floor(roll(this.seed, m.n, x.k, Math.round(b.t), n++, 643) * men.length) % men.length];
          if (this.lineOpen(m, y.x, y.y)) return y;
        }
      }
    }
    return null;
  }

  /** Whether a tank or a gun over open sights fires now: her own line is open, or she shells the wall or the bank that hides the enemy's foot. */
  private mayFire(sq: Squad, m: Man, e: LandUnit): boolean {
    if (!this.clearline || !m.aim) return true;
    const far = this.lineTo(m, m.aim[0], m.aim[1]), O = OWN_LINE;
    return far === Infinity || (e.kind !== 'arm' && far >= O.far * 1.5 && roll(this.seed, sq.u.id, m.n, Math.floor(this.b.t / O.spell), 644) < O.blind);
  }

  /** A place near her own where a tank that sees nobody would see one of block e (OWN_LINE): clear of the houses and of her mates. */
  private lookout(sq: Squad, m: Man, e: LandUnit, dir: [number, number]): [number, number] | undefined {
    const q = this.squads.get(e.id), O = OWN_LINE, side = roll(this.seed, sq.u.id, m.n, 645) < 0.5 ? 1 : -1;
    if (!q) return undefined;
    const keys = this.memo(q).keys.slice().sort((a, c) => Math.hypot(a.x - m.x, a.y - m.y) - Math.hypot(c.x - m.x, c.y - m.y)).slice(0, 3), G = girthOf(m);
    for (const by of O.aside) for (const a of [by * side, -by * side]) for (const on of O.on) {
      const p: [number, number] = [m.x + dir[1] * a + dir[0] * on, m.y - dir[0] * a + dir[1] * on], l = this.leash(sq, p, -4);
      if (l[0] !== p[0] || l[1] !== p[1] || LAND.pace.tracks[groundOf(this.b.field, p[0], p[1])] <= 0 || this.houses?.meets(m.x, m.y, p[0], p[1], G.r + G.gap)) continue;
      if (sq.men.some((x) => x !== m && x.role === 'tank' && x.fell === undefined && (nearer(x.x - p[0], x.y - p[1], O.apart) || nearer(x.spot[0] - p[0], x.spot[1] - p[1], O.apart)))) continue;
      if (keys.some((x) => this.far(p[0], p[1], O.tank, x.x, x.y, true) === Infinity)) return p;
    }
    return undefined;
  }

  /**
   * A tank that has fired her few rounds from one place shifts (clearline; the land testers' FILMS2-7, 26 December 2026:
   * 84 of 106 tanks drove the same small square over and over in open ground). Where something near hides her (a crest, a
   * house, a hedge bank) she backs behind it, waits a moment, and comes up at a place she has not used; in the open she
   * stays and fights, and now and then backs off or comes on a few metres. False where she stays.
   */
  private shift(sq: Squad, m: Man, e: LandUnit, dir: [number, number], need: number): boolean {
    const u = sq.u, t = this.b.t, O = OWN_LINE, q = this.squads.get(e.id), no = Math.round(t), die = (k: number): number => roll(this.seed, u.id, m.n, no, k);
    if (!q) return false;
    const keys = this.memo(q).keys.slice().sort((a, c) => Math.hypot(a.x - m.x, a.y - m.y) - Math.hypot(c.x - m.x, c.y - m.y)).slice(0, 3), G = girthOf(m);
    const used = this.postsUsed.get(m) ?? [];
    if (!used.some((p) => nearer(p[0] - m.x, p[1] - m.y, 4))) { used.push([m.x, m.y]); if (used.length > 5) used.shift(); this.postsUsed.set(m, used); }
    const open = (p: [number, number]): boolean => keys.some((x) => this.far(p[0], p[1], O.tank, x.x, x.y, true) === Infinity);
    // (ground she can stand on, near enough to her block, no house in her way there, clear of her mates)
    const good = (p: [number, number], from: readonly [number, number]): boolean => {
      const l = this.leash(sq, p, -4);
      return l[0] === p[0] && l[1] === p[1] && LAND.pace.tracks[groundOf(this.b.field, p[0], p[1])] > 0 && !this.houses?.meets(from[0], from[1], p[0], p[1], G.r + G.gap)
        && !sq.men.some((x) => x !== m && x.role === 'tank' && x.fell === undefined && (nearer(x.x - p[0], x.y - p[1], O.apart) || nearer(x.spot[0] - p[0], x.spot[1] - p[1], O.apart)));
    };
    const s = die(650) < 0.5 ? 1 : -1;
    for (const by of O.hide.back) for (const a of O.hide.round) {
      const c = -Math.cos(a), k = Math.sin(a) * s, h: [number, number] = [m.x + (dir[0] * c + dir[1] * k) * by, m.y + (dir[1] * c - dir[0] * k) * by];
      if (open(h) || !good(h, [m.x, m.y])) continue;
      for (const side of O.next.aside) for (const w of [s, -s]) for (const on of O.next.on) {
        const p: [number, number] = [m.x + dir[1] * side * w + dir[0] * on, m.y - dir[0] * side * w + dir[1] * on];
        if (used.some((z) => nearer(z[0] - p[0], z[1] - p[1], O.used)) || !good(p, h) || !open(p)) continue;
        this.nextPost.set(m, { up: p });
        m.cyc = 'back'; m.spot = h; m.pose = 'reverse'; m.v = 2.2 + die(651); m.until = t + 16;
        return true;
      }
    }
    if ((m.shots ?? 0) < need + O.open.more) return false;
    m.shots = 0;
    if (die(652) >= O.open.stir) return false;
    // (behind her place in the line she comes on, else she backs)
    const lag = (m.slotAt[0] - m.x) * dir[0] + (m.slotAt[1] - m.y) * dir[1], on = lag > 4 ? 1 : -1, a = (die(653) - 0.5) * 1.1, r = lerpIn(O.open.by, die(654)) * on;
    const p: [number, number] = [m.x + (dir[0] * Math.cos(a) + dir[1] * Math.sin(a)) * r, m.y + (dir[1] * Math.cos(a) - dir[0] * Math.sin(a)) * r];
    if (!good(p, [m.x, m.y]) || !open(p)) return false;
    m.cyc = 'up'; m.spot = p; m.pose = on > 0 ? 'drive' : 'reverse'; m.v = 1.8 + die(655); m.until = t + 12;
    return true;
  }

  // ---- Foot ---------------------------------------------------------------------------------------------------------

  private column(sq: Squad): void {
    const u = sq.u, t = this.b.t, h = sq.heading;
    for (const m of this.up(sq)) {
      const [a, l] = this.slot(sq, m, 'column');
      const s = toWorld(u, h, a, l);
      m.aim = undefined; m.hidden = undefined; m.until = t + 1;
      this.follow(sq, m, s, u.kind === 'cav' && !sq.down ? 'ride' : 'walk');
    }
  }

  /**
   * The way the men's line faces as it comes on (advance). The rules wheel a block toward wherever it marches, in a
   * second or two: where it went round a wood or along the front, every man's place swung round with it, both ends of a
   * line a hundred metres long cut across its middle, and it came on as a crowd with its back half to the enemy. The line
   * comes round no faster than the men at its ends can walk it (LINE_FRONT.pace), and in sight of an enemy it keeps its front
   * to within LINE_FRONT.side of him, whichever way it goes.
   */
  private fronts(sq: Squad): void {
    const u = sq.u, on = sq.phase === 'deploy' || sq.phase === 'bound';
    let to = u.face;
    if (on) {
      const e = this.threat(u);
      if (e && this.b.gap(u, e) < DR.ranges.column) { const at = Math.atan2(e.x - u.x, e.y - u.y); to = at + clamp(wrap(u.face - at), -LINE_FRONT.side, LINE_FRONT.side); }
    }
    const was = sq.front ?? u.face, step = ((on ? LINE_FRONT.pace : LINE_FRONT.halted) / Math.max(10, u.w / 2)) * DT;
    sq.front = wrap(was + clamp(wrap(to - was), -step, step));
  }

  /**
   * On the march toward the enemy, in open order across the block's front. Within striking range or under fire it goes
   * by fire and movement: where the block itself goes slowly, the two teams leapfrog, one rushing to the next cover while
   * the other lies firing; where it goes fast, all advance at the crouch and a rolling few drop to fire a moment, then
   * sprint to catch up. A mass goes in waves, both teams together.
   */
  private advance(sq: Squad, under: boolean): void {
    const u = sq.u, t = this.b.t, N = this.nums(u), h = sq.heading, v = Math.max(0.5, sq.speed);
    const e = this.threat(u), dir = this.threatDir(sq);
    const [hx, hy] = fwd(h);
    const gapE = e ? this.b.gap(u, e) : Infinity, close = gapE < DR.ranges.bound; // within rifle and machine-gun range
    // The drill book: who rushes with whom by the army's school, in turns (one fires, one moves, one follows).
    const book = this.byBook, bound = book ? this.boundFor(sq, N) : 'wave', S = schoolNums(u.nat), bk = this.cycle(sq, N, bound);
    const life = this.life && book;
    // Leapfrog only where a man can run the block's whole cycle of ground in his rush; faster, the rolling advance.
    const vLeap = book ? (CATCH_UP * 0.85 * bk.rush) / bk.cyc : 4.7 * N.rush / (N.rush + N.halt);
    sq.leap = sq.leap ? v < vLeap * 1.1 : v < vLeap * 0.9;
    // At the double (the player's run, release 2): every man up and running with the block, no fire and movement.
    const dbl = u.order?.kind === 'move' && !!u.order.run;
    // Jostled back by the blocks beside it, against the way it faces: its men stay where they lie, firing, till they are
    // a good way ahead of their places (they rose and went back a few metres, and on again as it was let go).
    const pushed = sq.pushed = under && !dbl && Math.cos(h - u.face) < (sq.pushed ? 0.2 : -0.2);
    for (const m of this.up(sq)) {
      let [a, l] = this.slot(sq, m, 'line');
      if (this.life && !VEHICLE.has(m.role) && !CREWED.has(m.role)) { const [da, dl] = this.drift(sq, m); a += da; l += dl; }
      const s = toWorld(u, sq.front ?? u.face, a, l);
      if (!under || dbl) {
        m.aim = undefined; m.until = t + 1; m.el = undefined;
        // Squad life: each man comes to the ready at his own distance from the enemy (its scouts first), not the line as one.
        const ready = this.life && e ? this.readyNow(sq, m, gapE) : close;
        this.follow(sq, m, s, dbl ? 'run' : ready ? 'advance' : 'walk');
        continue;
      }
      if (m.role === 'officer' && sq.leap) {
        // The officer goes with whichever team is moving, crouched, a few paces behind it.
        this.follow(sq, m, s, 'creep'); m.aim = undefined; m.el = undefined;
        continue;
      }
      if (sq.leap && !pushed) {
        // Leapfrog: team 1 and team 2 on alternate rushes (a mass: together). The drill book: in his turn by his army's
        // school, the leaders up first and the rest by pairs after them over a second or so.
        let cyc = N.rush + N.halt, off = N.wave ? 0 : m.team === 2 ? cyc / 2 : 0, rush = N.rush;
        if (book) {
          // Where the squad moves as one body round its gun, the gun goes first, at its head.
          const first = m.lead || (m.j === undefined && m.role === 'rifle') || (bound === 'body' && m.role === 'mg');
          rush = bk.rush; cyc = bk.cyc;
          off = -(this.turnFor(sq, m, bound) * bk.slot + (first ? 0 : 0.3 + (BOOK.stagger - 0.3) * roll(this.seed, u.id, grp(m), Math.floor((m.j ?? 0) / 2), 92)));
        } else off += m.jx * 0.08;
        let at = t + off + 100 * cyc, n = Math.floor(at / cyc);
        let rushing = at - n * cyc < rush;
        if (life) {
          // Squad life: in his squad's turn its buddy teams rise one after another, in a fresh order each cycle, each man
          // his own length of rush: some of a squad are always down firing while its others run (rushOf).
          at = t - this.turnFor(sq, m, bound) * bk.slot + 100 * cyc; n = Math.floor(at / cyc);
          const [d0, len] = this.rushOf(sq, m, n, bk, bound), p0 = at - n * cyc;
          rushing = p0 >= d0 && p0 < d0 + len; rush = len;
        }
        const gain = (s[0] - m.x) * hx + (s[1] - m.y) * hy, behind = gain > 30;
        // To where his place will be halfway through the halt that follows: on average he keeps his place.
        // (one pushed aside by the block beside it: they rush for the enemy, not off along the front as it is pushed)
        const lead = v * (rush + (cyc - rush) / 2) * clamp(1.5 * Math.cos(h - u.face), 0, 1);
        // Already there (he got ahead of his line): he lets this rush go by, firing (never a rush back to his place).
        if (rushing && m.rushed !== n && gain + lead < 3) m.rushed = n;
        // The drill book: his group's heads down under fire, he lets this rush go by where he lies (he catches up after);
        // the gunner and a few keep firing.
        if (book && rushing && m.rushed !== n && !behind && !MOVING.has(m.pose) && this.downed(sq, m)) {
          m.rushed = n; m.v = 0; m.el = 1; m.until = t + 1.5;
          const keep = m.role === 'mg' || roll(this.seed, u.id, m.n, n, 94) < BOOK.suppress.keep;
          m.aim = keep && close && m.role !== 'officer' ? this.aimFor(sq, m, e) : undefined;
          m.pose = m.aim ? this.firePose(m) : 'cower';
          continue;
        }
        const onRush = m.pose === 'advance' || (life && m.pose === 'run');
        if (rushing && m.rushed !== n && m.role !== 'officer' || behind && !onRush && (!life || this.rises(sq, m))) {
          // Up and forward to the next cover, once a cycle (and whenever he has fallen well behind his place).
          this.go(sq, m, [s[0] + hx * lead, s[1] + hy * lead], 'advance', 3, t + rush, dir, 6);
          // Fast enough to be down again before his rush is over: a crouched run, a sprint where he has far to go.
          m.v = clamp(Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y) / (rush * 0.85), 2, behind || book ? CATCH_UP : 5.5);
          // Infiltration (the drill book): where the pace allows, a share of the rushes go at a crouched creep.
          if (book && m.v <= 2.8 && !behind && roll(this.seed, u.id, m.n, n, 93) < S.crawl) m.pose = 'creep';
          // (squad life: one man sprints his rush head up, the next goes bent low: each his own way for a spell)
          else if (life && m.role !== 'officer' && this.upright(sq, m)) m.pose = 'run';
          m.rushed = n; m.aim = undefined; m.el = 2;
        } else if (onRush || m.pose === 'creep') {
          if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1.5 && t < m.until + 1) continue;
          // Down where he got to, firing if anything is in reach of his rifle (the officer watching, directing).
          m.v = 0; m.spot = [m.x, m.y]; m.cover = this.shelter(m.x, m.y, groundOf(this.b.field, m.x, m.y), dir, true, false).kind;
          // The drill book: a share crawl a metre or three aside first (the enemy is aiming where they dropped).
          const to = book && m.role !== 'officer' && roll(this.seed, u.id, m.n, n, 95) < BOOK.aside[0] ? this.aside(sq, m, n) : undefined;
          if (to) { m.spot = to; m.pose = 'crawl'; m.v = 1.2; m.until = t + 2.5; m.aim = undefined; m.el = 1; continue; }
          m.aim = close && m.role !== 'officer' ? this.aimFor(sq, m, e) : undefined;
          m.pose = m.aim ? this.firePose(m) : 'wait'; m.until = t + 1.5; m.el = m.role === 'officer' ? undefined : 1;
        } else if (book && m.pose === 'crawl' && t < m.until && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 0.3) continue;
        else if (t >= m.until && close && m.role !== 'officer') {
          // (squad life: a fresh clip, a look for his target: a moment off his sights, his own)
          const off = life ? this.pauseOf(sq, m) : undefined;
          if (off !== undefined) { m.aim = undefined; m.pose = this.lowPose(m); m.until = off; m.el = 1; }
          else { m.aim = this.aimFor(sq, m, e); m.pose = this.firePose(m); m.until = t + 1.5 + (life ? roll(this.seed, u.id, m.n, Math.round(t * 2), 106) : 0); m.el = 1; }
        }
        // Covering his mates' rushes (the drill book): rapid fire.
        if (book && m.aim && SMALL_ARMS.has(m.pose)) m.rapid = t + 1;
      } else {
        // Rolling: a few at a time drop to fire, then sprint on. The drill book: a turn at a time, so one squad (or the
        // guns) is always down firing while the rest go on at the crouched run.
        const share = 0.3, cyc = 6;
        let ph = book && bound !== 'wave' ? (t - this.turnFor(sq, m, bound) * 2 + 600) % 6 : (t + roll(this.seed, u.id, m.n, 11) * cyc) % cyc;
        let drop = book && bound !== 'wave' ? 2 : cyc * share;
        if (life && bound !== 'wave') {
          // Squad life: his squad's turn to drop comes team by team over DR.life.rush.roll seconds, each man down a spell
          // of his own: never a whole squad down and up as one.
          ph = (ph - this.teamShare(sq, m) * DR.life.rush.roll + 600) % 6;
          drop = 1.2 + roll(this.seed, u.id, m.n, Math.floor((t - this.turnFor(sq, m, bound) * 2 + 600) / 6), 107);
        }
        const gain = (s[0] - m.x) * hx + (s[1] - m.y) * hy, behind = gain > (pushed && MOVING.has(m.pose) ? 3 : 12);
        // (one on his feet drops only where he can lie a moment before the block has left him behind: with a block that
        // goes on as fast as he can run he would have to be up again at once)
        const worth = pushed || !MOVING.has(m.pose) || (drop - ph >= BODY.down * 0.75 && gain + v * BODY.down < 12);
        if ((pushed || ph < drop) && worth && m.role !== 'officer' && !behind) {
          if (m.pose !== 'fire_prone' && m.pose !== 'lmg_burst' && m.pose !== 'fire_kneel') { m.spot = [m.x, m.y]; m.cover = 'none'; }
          // (squad life: for so short a halt some only drop to a knee, fire and are up again)
          const knee = life && roll(this.seed, u.id, m.n, 110) < DR.life.rush.knee;
          m.v = 0; m.pose = close ? (m.role === 'mg' ? 'lmg_burst' : knee ? 'fire_kneel' : 'fire_prone') : knee ? 'wait' : life ? 'hide' : 'wait'; m.aim = close ? this.aimFor(sq, m, e) : undefined;
          m.el = 1;
          if (book && m.aim) m.rapid = t + 1;
        } else {
          // (squad life: down, he is up again at a moment of his own, not his section in one movement)
          if (life && !this.rises(sq, m)) { m.until = t + 0.5; continue; }
          m.aim = undefined; m.el = m.role === 'officer' ? undefined : 2;
          // (squad life: one left well behind his place sprints upright to make it up; the rest go on at the crouch)
          this.follow(sq, m, s, life && m.role !== 'officer' ? this.gaitOf(sq, m, gain) : 'advance', 1.1);
        }
        m.until = t + 0.5;
      }
    }
  }

  /** Lying where they are, in the best cover near their places, in one pose (the start line: waiting for the guns to lift). */
  private lie(sq: Squad, pose: Pose): void {
    const u = sq.u, t = this.b.t, dir = this.threatDir(sq), near = this.life ? this.nearestGap(u) : 0;
    for (const m of this.up(sq)) {
      if (m.role === 'officer') continue; // he walks his line (officer)
      const [a, l] = this.slot(sq, m, 'line');
      const s = toWorld(u, u.face, a, l);
      // (squad life: each looks for a better place in his own time, never the whole line at once)
      if (this.fresh(sq, m) || (Math.hypot(s[0] - m.slotAt[0], s[1] - m.slotAt[1]) > 5 + (this.life ? 5 * roll(this.seed, u.id, m.n, 158) : 0) && this.rises(sq, m)) || t >= m.until) this.go(sq, m, s, pose, 3, t + 30 + (this.life ? 25 * roll(this.seed, u.id, m.n, Math.round(t * 2), 108) : 0), dir);
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 1) { m.pose = this.watchPose(sq, m, near, m.role === 'mg' ? 'hide' : pose); m.v = 0; }
      // Not there yet: a run where it is far (off a lorry, a horse), a crawl for the last stretch; each at his own pace,
      // so men going the same way string out and never move as one.
      else { const far = Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 15, r = roll(this.seed, u.id, m.n, 41); m.pose = far ? (this.life && !this.upright(sq, m) ? 'advance' : 'run') : 'creep'; m.v = far ? 3.8 + 1.4 * r : 2.1 + 0.6 * r; }
    }
  }

  /**
   * In a fight. The base of fire (the machine guns and the riflemen not in the assault) lines the block's front in the
   * best cover there, firing, and shifts its place now and then; the assault works forward from cover to cover onto
   * the nearer flank of the block it fights, throws grenades from close range and closes on it as it wavers. A defence
   * on its own ground keeps everyone in the line and fires from its works.
   */
  private fight(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, N = this.nums(u), e = this.threat(u), dir = this.threatDir(sq);
    const home = u.side === 'def' && u.reserve !== 'sent' && Math.hypot(u.x - u.home[0], u.y - u.home[1]) < LAND.hold.within;
    const men = this.up(sq);
    const rifles = men.filter((m) => m.role === 'rifle' || m.role === 'sapper').sort((a, c) => (a.team === c.team ? a.k - c.k : c.team - a.team));
    const nA = home ? 0 : Math.round(rifles.length * N.assault * (e && e.state === 'wavering' ? 1.2 : 1));
    const assault = new Set(rifles.slice(0, Math.min(rifles.length, nA)));
    // The flank the assault works onto: the side of its target no friend of ours is already on.
    if (e && (sq.flankOf !== e.id || !sq.flank)) {
      sq.flankOf = e.id;
      const [rx, ry] = right(u.face);
      const friends = b.units.filter((f) => f.side === u.side && f !== u && fighting(f) && f.engaged === e.id);
      const lean = friends.reduce((s, f) => s + Math.sign((f.x - u.x) * rx + (f.y - u.y) * ry), 0);
      sq.flank = lean > 0 ? -1 : lean < 0 ? 1 : roll(this.seed, u.id, e.id) < 0.5 ? -1 : 1;
    }
    const gap = e ? b.gap(u, e) : 999, fresh = sq.since === t;
    for (const m of men) {
      if (m.role === 'officer') continue; // he walks his line (officer)
      const [a, l] = this.slot(sq, m, 'line');
      const s = toWorld(u, u.face, a, l);
      if (assault.has(m) && e) {
        // Rush, then fire, then rush again: each bound 6 to 14 m nearer, onto the flank, never closer than a grenade's throw.
        if (t >= m.until) {
          const rushNow = m.pose !== 'advance' && m.pose !== 'crawl' && m.pose !== 'creep';
          if (rushNow) {
            const [rx, ry] = right(u.face), [fx, fy] = fwd(u.face);
            const wavering = e.state !== 'steady';
            const toE = Math.max(0, gap - (wavering ? 5 : DR.ranges.grenade * 0.7));
            const reach = Math.min(u.d / 2 + Math.min(toE, 38), Math.max(0, (m.slotAt[0] - u.x) * fx + (m.slotAt[1] - u.y) * fy) + 6 + 8 * roll(this.seed, u.id, m.n, t));
            const across = clamp(a + sq.flank * (6 + 6 * roll(this.seed, u.id, m.n, t, 3)), -u.w / 2 - 20, u.w / 2 + 20);
            const p: [number, number] = [u.x + across * rx + reach * fx, u.y + across * ry + reach * fy];
            const pose: Pose = sq.harm > DR.pin.harm * 0.6 ? 'crawl' : wavering ? 'advance' : roll(this.seed, u.id, m.n, t, 5) < 0.3 ? 'creep' : 'advance';
            const pace = pose === 'crawl' ? 1.2 : pose === 'creep' ? 2.5 : 5;
            this.go(sq, m, p, pose, pace, t + N.rush + 1, dir, 8);
            m.aim = undefined;
          } else {
            // Down in cover: fire, or a grenade if their men are close.
            const aim = this.aimAt(m, e), near = aim ? Math.hypot(aim[0] - m.x, aim[1] - m.y) : 999;
            if (near < DR.ranges.grenade && roll(this.seed, u.id, m.n, t, 9) < 0.45) { m.pose = 'throw_grenade'; m.shot = t; m.aim = aim; m.until = t + 1.6; }
            else { m.pose = this.firePose(m); m.aim = aim; m.until = t + N.halt + 1.5 * roll(this.seed, u.id, m.n, t, 4); }
            m.v = 0; m.spot = [m.x, m.y];
          }
        } else if ((m.pose === 'advance' || m.pose === 'creep' || m.pose === 'crawl') && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 1) {
          m.pose = this.firePose(m); m.v = 0; m.aim = this.aimAt(m, e); m.until = Math.max(m.until, t + N.halt);
        }
        continue;
      }
      // The base of fire: its place at the front, in cover (sought afresh as the block halts to fight); a fresh place now and
      // then (a gun that has fired long moves).
      const moved = (this.life ? this.fresh(sq, m) : fresh) || Math.hypot(s[0] - m.slotAt[0], s[1] - m.slotAt[1]) > 6;
      if (moved || t >= m.until + (m.role === 'mg' ? 20 : 30) * (0.6 + 0.8 * roll(this.seed, u.id, m.n, Math.floor(t / 20)))) {
        this.go(sq, m, s, sq.harm > DR.pin.harm * 0.6 ? 'crawl' : 'creep', sq.harm > DR.pin.harm * 0.6 ? 1.2 : 2.5, t + 1, dir);
        m.aim = undefined;
        continue;
      }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1 || lastStep(m, t)) continue;
      m.v = 0;
      if (t < m.until && !MOVING.has(m.pose)) continue;
      const aim = this.aimAt(m, e), near = aim ? Math.hypot(aim[0] - m.x, aim[1] - m.y) : 999;
      // Heads down a moment when the fire on them is heavy; a grenade when theirs are close; else fire, in bursts.
      const r = roll(this.seed, u.id, m.n, t, 6);
      if (sq.harm > DR.pin.harm * 0.5 && m.role !== 'mg' && r < 0.25) { m.pose = 'cower'; m.aim = undefined; m.until = t + 1.5 + r * 4; }
      else if (near < DR.ranges.grenade && m.role === 'rifle' && r < 0.4) { m.pose = 'throw_grenade'; m.shot = t; m.aim = aim; m.until = t + 1.6; }
      else if (r > 0.88 && m.role !== 'mg') { m.pose = 'wait'; m.aim = undefined; m.until = t + 1.2; }
      else { m.pose = this.firePose(m); m.aim = aim; m.until = t + 3 + 3 * r; }
      // Home in its works it holds the line: never out of the works to chase.
      if (home && m.cover === 'none' && u.dug) m.until = Math.min(m.until, t + 1);
    }
  }

  /**
   * In a fight, by the drill book (tactics.ts). The attack: the base of fire (the platoons not in the assault, and the
   * squads' guns where its army leaves them) lies in the best cover along the block's front firing, rapid while the
   * assault is out, at the enemy's weapons first, and shifts to his far side once its assault is close; the assault
   * (whole squads of the platoons on the flank it works onto) goes forward by its turns, one squad down firing while
   * another rushes, swinging out onto the enemy's flank, grenades from cover once in throwing range, and goes in at the
   * last by its army's drill as he wavers: grenades and in, walking forward firing, or the rush with a shout. Each
   * group's heads go down under the fire landing near it, the gunner and a few firing on. The defence on its own
   * ground holds its fire till the enemy is in its weapons' reach, then all fire at once; with the enemy at its line,
   * its rear platoons counter-attack to their old line.
   */
  private fightBook(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, N = this.nums(u), e = this.threat(u), dir = this.threatDir(sq), band = this.band(u);
    const S = schoolNums(u.nat), bound = this.boundFor(sq, N), bk = this.cycle(sq, N, bound);
    const home = u.side === 'def' && u.reserve !== 'sent' && Math.hypot(u.x - u.home[0], u.y - u.home[1]) < LAND.hold.within;
    const men = this.up(sq), gap = e ? b.gap(u, e) : 999, fresh = sq.since === t, wavering = !!e && e.state !== 'steady';
    const [rx, ry] = right(u.face), [fx, fy] = fwd(u.face), G = DR.ranges.grenade;
    // The flank the assault works onto: the side of its target no friend of ours is already on.
    if (e && (sq.flankOf !== e.id || !sq.flank)) {
      sq.flankOf = e.id;
      const friends = b.units.filter((f) => f.side === u.side && f !== u && fighting(f) && f.engaged === e.id);
      const lean = friends.reduce((n, f) => n + Math.sign((f.x - u.x) * rx + (f.y - u.y) * ry), 0);
      sq.flank = lean > 0 ? -1 : lean < 0 ? 1 : roll(this.seed, u.id, e.id) < 0.5 ? -1 : 1;
    }
    // Who goes: the attack's assault; a defence's counter-attack (its rear platoons, once the enemy has been at its line
    // a while), only while it is steady.
    let assault = new Set<Man>();
    if (!home && e) {
      const rifles = men.filter((m) => m.role === 'rifle' || m.role === 'sapper').length;
      assault = this.flankPlatoons(sq, men, Math.round(rifles * N.assault * (wavering ? 1.2 : 1)), S.gunStays);
    } else if (home) {
      if (e && gap < BOOK.counter.at) sq.closeAt ??= t;
      else if (!e || gap > BOOK.counter.at * 2) sq.closeAt = undefined;
      if (S.counter >= 0 && sq.closeAt !== undefined && t - sq.closeAt >= S.counter * BOOK.counter.xp[band] && u.state === 'steady') assault = this.rearPlatoons(sq, men);
    }
    // The base shifts its fire to the enemy's far side once the assault is within reach of its own rounds.
    let near = Infinity;
    if (e && !home) for (const m of assault) near = Math.min(near, this.toBox(m, e));
    const away: [number, number] | undefined = e && near < BOOK.lift.mg + 15 ? [e.x + fx * e.d / 2, e.y + fy * e.d / 2] : undefined;
    const out = assault.size > 0;
    // Smoke on the enemy's flank as the assault goes out (its platoons' own light mortars), a round a think.
    // With smoke on call (release 2, ruling 242 S6) the screens are the rules' (screen): none of the book's own.
    if (BOOK.smoke.on && !b.smoke && !home && e && out && S.smoke > 0 && (sq.smokeAt === undefined || t - sq.smokeAt >= BOOK.smoke.every)) { sq.smokeAt = t; sq.smokeLeft = S.smoke; }
    if (sq.smokeLeft && e && !home && !b.smoke) { sq.smokeLeft--; this.smoke(sq, e, men.filter((m) => !assault.has(m)), S.smoke - sq.smokeLeft - 1, S.smoke); }
    for (const m of men) {
      if (m.role === 'officer') continue; // he walks his line (officer)
      if (m.hunt && m.hunt[0] >= t) continue; // he lies in wait for tanks (ambush)
      const [a, l] = this.slot(sq, m, 'line');
      const s = toWorld(u, u.face, a, l);
      const lv = this.supOf(sq, m), down = lv > BOOK.suppress.down;
      if (assault.has(m) && e && !home) { this.assaultMan(sq, m, e, bound, bk, S.final, S.crawl, lv, wavering, dir); continue; }
      if (assault.has(m) && home) {
        // The counter-attack: up and forward to their old line, firing from it.
        const p = toWorld(u, u.face, a, l + BOOK.counter.ahead);
        if (Math.hypot(p[0] - m.slotAt[0], p[1] - m.slotAt[1]) > 3) { this.go(sq, m, p, 'advance', 4.5, t + 3, dir); m.aim = undefined; m.el = 2; continue; }
        if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1 || lastStep(m, t)) continue;
        m.v = 0; m.el = 2;
        if (t >= m.until || MOVING.has(m.pose)) { m.aim = this.aimFor(sq, m, e); m.pose = m.aim ? this.firePose(m) : 'wait'; m.until = t + 2 + 2 * roll(this.seed, u.id, m.n, t, 6); }
        continue;
      }
      // The base of fire: its place at the front, in cover (sought afresh as the block halts to fight); a fresh place now
      // and then (a gun that has fired long moves); those caught in the open under heavy fire crawl for cover.
      const first = this.life ? this.fresh(sq, m) : fresh;
      if (first) m.stay = home || VEHICLE.has(m.role) || CREWED.has(m.role) ? undefined : this.stayOf(u, m, s);
      const [bx, by] = m.stay ? [s[0] + m.stay[0], s[1] + m.stay[1]] : s;
      // (squad life: as the block shifts, each man shifts once his own place has moved his own distance, at his own moment)
      const moved = first || (Math.hypot(bx - m.slotAt[0], by - m.slotAt[1]) > 6 + (this.life ? 6 * roll(this.seed, u.id, m.n, 158) : 0) && (first || this.rises(sq, m)));
      if (moved || t >= m.until + (m.role === 'mg' ? 20 : 30) * (0.6 + 0.8 * roll(this.seed, u.id, m.n, Math.floor(t / 20)))) {
        if (!moved && m.stay) m.stay = Math.hypot(m.stay[0], m.stay[1]) < 4 ? undefined : [m.stay[0] / 2, m.stay[1] / 2];
        this.go(sq, m, m.stay ? [s[0] + m.stay[0], s[1] + m.stay[1]] : s, down ? 'crawl' : 'creep', down ? 1.2 : 2.5, t + 1, dir, first && !home ? 10 : undefined);
        // (squad life: one with far to go doubles to it at the crouch, the rest creep in, each at his own pace)
        if (this.life && !down) { const far = Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y) > DR.life.rush.sprint * 2; m.pose = far ? (this.upright(sq, m) ? 'run' : 'advance') : 'creep'; m.v = (far ? 4 : 2.1) + 0.8 * roll(this.seed, u.id, m.n, 119); }
        m.aim = undefined; m.el = 1;
        continue;
      }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1 || lastStep(m, t)) continue;
      m.v = 0; m.el = home && !out ? undefined : 1;
      if (t < m.until && !MOVING.has(m.pose)) continue;
      const r = roll(this.seed, u.id, m.n, t, 6);
      // Home in its works: its fire held till the enemy is within its weapons' reach (then all at once).
      if (home && e && gap > (S.hold ?? (m.role === 'mg' ? BOOK.hold.mg : BOOK.hold.rifle[band]))) { m.pose = this.watchPose(sq, m, gap, m.role === 'mg' ? 'hide' : 'wait'); m.aim = undefined; m.until = t + 1; continue; }
      const aim = this.aimFor(sq, m, e, away), dn = aim ? Math.hypot(aim[0] - m.x, aim[1] - m.y) : 999;
      // Heads down while the fire on his group lasts, the gunner and a few firing on; a grenade when theirs are close;
      // else fire, rapid while his mates are out.
      if (down && m.role !== 'mg' && roll(this.seed, u.id, m.n, Math.floor(t / 2), 94) >= BOOK.suppress.keep) { m.pose = 'cower'; m.aim = undefined; m.until = t + 1 + r * 1.5; }
      else if (dn < G && m.role === 'rifle' && r < 0.4) { m.pose = 'throw_grenade'; m.shot = t; m.aim = aim; m.until = t + 1.6; }
      else if (r > 0.9 && m.role !== 'mg' && !out) { m.pose = 'wait'; m.aim = undefined; m.until = t + 1.2; }
      else {
        // (squad life: a fresh clip, a look for his target: a moment off his sights, his own)
        const off = aim ? this.pauseOf(sq, m) : undefined;
        if (off !== undefined) { m.pose = this.lowPose(m); m.aim = undefined; m.until = off; }
        else { m.pose = aim ? this.firePose(m) : 'wait'; m.aim = aim; m.until = t + 2 + 2.5 * r; if (out && aim) m.rapid = m.until; }
      }
      if (home && m.cover === 'none' && u.dug) m.until = Math.min(m.until, t + 1);
    }
  }

  /**
   * A block's advance halted by a fight: how far from his place in its line (s) a man of the base of fire goes to ground.
   * His last rush took him ahead of it or left him short: he fires from about where he is, and works his way into the line
   * as he shifts his place, where once every man ahead of it got up and ran back 20 m under the enemy's rifles.
   */
  private stayOf(u: LandUnit, m: Man, s: [number, number]): [number, number] | undefined {
    // (or from the cover he is all but at)
    const [hx, hy] = m.v > 0 && Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y) < 8 ? m.spot : [m.x, m.y];
    const [rx, ry] = right(u.face), [fx, fy] = fwd(u.face), dx = hx - s[0], dy = hy - s[1];
    const a = clamp(dx * rx + dy * ry, -12, 12), l = clamp(dx * fx + dy * fy, -8, 30);
    return Math.hypot(a, l) < 3 ? undefined : [rx * a + fx * l, ry * a + fy * l];
  }

  /**
   * Where a man just down crawls aside to (the drill book: the enemy is aiming where he dropped): a metre or three to
   * one side, the other where a mate lies there; none where both are taken.
   */
  private aside(sq: Squad, m: Man, n: number): [number, number] | undefined {
    const u = sq.u, [rx, ry] = right(u.face), A = BOOK.aside, stand = this.memo(sq).stand;
    const d = A[1] + (A[2] - A[1]) * roll(this.seed, u.id, m.n, n, 97), s0 = roll(this.seed, u.id, m.n, n, 96) < 0.5 ? -1 : 1;
    for (const sd of [s0, -s0]) {
      const p = this.leash(sq, [m.x + rx * d * sd, m.y + ry * d * sd], -4);
      if (!stand.some((o) => o !== m && Math.hypot(o.spot[0] - p[0], o.spot[1] - p[1]) < 1.6 && Math.hypot(o.x - p[0], o.y - p[1]) < 3)) return p;
    }
    return undefined;
  }

  /**
   * One smoke round (the drill book, while book.smoke.on) from a man of the base of fire (the platoon's headquarters
   * first: its light mortar) onto the enemy's front corner on the assault's flank, the screen's rounds side by side
   * along his front (i of n). No harm: it only lands (the 3D draws the screen, drifting with the battle's wind).
   */
  private smoke(sq: Squad, e: LandUnit, base: Man[], i: number, n: number): void {
    const u = sq.u, b = this.b, t = b.t, R = DR.rounds;
    const squads = platoonOf(u.nat).squads, by = base.find((m) => (m.sub ?? 0) >= squads && m.role === 'rifle') ?? base.find((m) => m.role === 'rifle');
    if (!by) return;
    // His front corner on our flank, along his own front (he may stand askew to us).
    const [rx, ry] = right(u.face), [ex, ey] = right(e.face), [gx, gy] = fwd(e.face), z = Math.round(t * 10);
    const side = (ex * rx + ey * ry >= 0 ? 1 : -1) * sq.flank, front = (gx * (u.x - e.x) + gy * (u.y - e.y) >= 0 ? 1 : -1) * e.d / 2;
    const along = side * e.w * 0.4 + (i - (n - 1) / 2) * BOOK.smoke.spread;
    const ax = e.x + ex * along + gx * front, ay = e.y + ey * along + gy * front;
    const range = Math.hypot(ax - by.x, ay - by.y), [i0, i1] = R.indirect.mortar, sg = i0 + i1 * range;
    const x = clamp(ax + gauss(roll(this.seed, u.id, by.n, z, 87), roll(this.seed, u.id, by.n, z, 88)) * sg * 0.35, 1, b.field.w - 1);
    const y = clamp(ay + gauss(roll(this.seed, u.id, by.n, z, 89), roll(this.seed, u.id, by.n, z, 90)) * sg * 0.35, 1, b.field.h - 1);
    const r: Round = { t: Math.round(t * 10) / 10, l: Math.round((t + range / R.speed.mortar) * 10) / 10, by: u.id, k: by.k, w: 'smoke', on: e.id, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10, r: 'miss' };
    if (by.j !== undefined) r.j = by.j;
    this.book(r);
    by.v = 0; by.spot = [by.x, by.y]; by.pose = 'wait'; by.aim = [ax, ay]; by.until = t + 1.5;
  }

  /**
   * Smoke on call (release 2, ruling 242 S6): a screen the rules just laid (LandBattle.lay), drawn as the rounds that lay
   * it, one round for each BOOK.smoke.per metres of its line (at most BOOK.smoke.most; looks only), one a think from the
   * block's base of fire, as the book's own smoke is fired (smoke). A screen laid while one is still being drawn takes its
   * place.
   */
  screen(s: Screen): void {
    const sq = this.squads.get(s.unit);
    if (!sq) return;
    const n = clamp(Math.ceil(Math.hypot(s.x1 - s.x0, s.y1 - s.y0) / BOOK.smoke.per), 1, BOOK.smoke.most);
    sq.screenQ = { s, i: 0, n };
  }

  /**
   * The next round of the screen being drawn: from the platoon's headquarters (its light mortar) or a rifleman standing,
   * else from the block's front, onto its place along the line ((i + 1/2) of n), scattered a little as a mortar's round;
   * it hangs from its landing to the screen's end (hang). No harm, at no block (on -1). The shooter's stamp is the round's
   * only change to his drill: he stands and fires it.
   */
  private screenRound(sq: Squad): void {
    const q = sq.screenQ!, u = sq.u, b = this.b, t = b.t, R = DR.rounds, s = q.s;
    if (q.i >= q.n || !live(u) || t >= s.until) { delete sq.screenQ; return; }
    const men = this.up(sq), squads = platoonOf(u.nat).squads;
    const by = men.find((m) => (m.sub ?? 0) >= squads && m.role === 'rifle') ?? men.find((m) => m.role === 'rifle');
    const k = (q.i + 0.5) / q.n, ax = s.x0 + (s.x1 - s.x0) * k, ay = s.y0 + (s.y1 - s.y0) * k, z = Math.round(t * 10);
    const [fx, fy] = fwd(u.face), ox = by ? by.x : u.x + (fx * u.d) / 2, oy = by ? by.y : u.y + (fy * u.d) / 2, n = by ? by.n : 0;
    const range = Math.hypot(ax - ox, ay - oy), [i0, i1] = R.indirect.mortar, sg = i0 + i1 * range;
    const x = clamp(ax + gauss(roll(this.seed, u.id, n, z, 81), roll(this.seed, u.id, n, z, 82)) * sg * 0.35, 1, b.field.w - 1);
    const y = clamp(ay + gauss(roll(this.seed, u.id, n, z, 83), roll(this.seed, u.id, n, z, 84)) * sg * 0.35, 1, b.field.h - 1);
    const l = Math.round((t + range / R.speed.mortar) * 10) / 10;
    const r: Round = { t: Math.round(t * 10) / 10, l, by: u.id, w: 'smoke', on: -1, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10, r: 'miss', hang: Math.max(0, Math.round((s.until - l) * 10) / 10) };
    if (by) { r.k = by.k; if (by.j !== undefined) r.j = by.j; }
    this.book(r);
    if (by) { by.v = 0; by.spot = [by.x, by.y]; by.pose = 'wait'; by.aim = [ax, ay]; by.until = t + 1.5; }
    if (++q.i >= q.n) delete sq.screenQ;
  }

  /** Whether a mate lies within arm's length of him, down. */
  private crowded(sq: Squad, m: Man): boolean {
    return this.memo(sq).stand.some((o) => o !== m && Math.abs(o.x - m.x) < 0.9 && Math.abs(o.y - m.y) < 0.9 && o.v === 0);
  }

  /** Metres from a man to a block's ground (0 inside it). */
  private toBox(m: Man, e: LandUnit): number {
    const [rx, ry] = right(e.face), [fx, fy] = fwd(e.face), dx = m.x - e.x, dy = m.y - e.y;
    return Math.hypot(Math.max(0, Math.abs(dx * rx + dy * ry) - e.w / 2), Math.max(0, Math.abs(dx * fx + dy * fy) - e.d / 2));
  }

  /**
   * One man of the assault (fightBook): in his turn he rushes, 10 to 20 m, swinging out onto the enemy's flank, and is
   * down again firing (a share crawling a metre or three aside first); in throwing range of a steady enemy he lies
   * throwing grenades and firing; once the enemy wavers he goes in by his army's drill. Under fire his group's heads go
   * down and its rushes wait.
   */
  private assaultMan(sq: Squad, m: Man, e: LandUnit, bound: Bound, bk: { rush: number; slot: number; cyc: number }, final: 'grenade' | 'marching' | 'charge', crawl: number, lv: number, wavering: boolean, dir: [number, number]): void {
    const u = sq.u, t = this.b.t, G = DR.ranges.grenade, [rx, ry] = right(u.face), [fx, fy] = fwd(u.face);
    m.el = 2;
    if (MOVING.has(m.pose) && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1 && t < m.until + 1) return;
    const dE = this.toBox(m, e), down = lv > BOOK.suppress.down;
    // Where he is going: his own place in the line swung out onto the flank (BOOK.flank.out), each man keeping his
    // room in it; forward to within a grenade's throw of the enemy's near edge, or as far as his block's ring lets him go
    // (room). The front rank goes furthest and the rest lie behind it, as deep as they are in the line: all bound for one
    // distance, they lay there on top of each other in one straight row.
    const [a, l] = this.slot(sq, m, 'line'), mx = m.x - u.x, my = m.y - u.y;
    const da = a + sq.flank * BOOK.flank.out - (mx * rx + my * ry), edge = (e.x - m.x) * fx + (e.y - m.y) * fy - e.d / 2;
    const back = Math.max(0, u.d / 2 - 4 - l), room = u.d / 2 + RING - 4 - back - (mx * fx + my * fy);
    if (wavering && !down && Math.min(edge + 4, room) > 2) {
      // In: the enemy wavers. Grenades first from cover, then the rush; walking forward firing; or the rush with a shout.
      const sa = clamp(da, -8, 8), sl = Math.min(edge + 4, room), p: [number, number] = [m.x + rx * sa + fx * sl, m.y + ry * sa + fy * sl];
      if (final === 'grenade' && dE < G && m.pose !== 'throw_grenade' && (m.shot === undefined || t - m.shot > 6) && roll(this.seed, u.id, m.n, Math.floor(t / 3), 98) < 0.5) {
        m.v = 0; m.spot = [m.x, m.y]; m.pose = 'throw_grenade'; m.shot = t; m.aim = this.aimFor(sq, m, e); m.until = t + 1.6;
        return;
      }
      if (t < m.until && m.pose === 'throw_grenade') return;
      if (final === 'marching') {
        // A shot every two or three paces, walking.
        if (m.pose === 'fire_stand' && t < m.until) return;
        if (m.pose !== 'walk' || t >= m.until) {
          if (m.pose === 'walk') { m.v = 0; m.spot = [m.x, m.y]; m.pose = 'fire_stand'; m.aim = this.aimFor(sq, m, e); m.until = t + 0.6; m.rapid = t + 1; return; }
          this.go(sq, m, p, 'walk', 1.6, t + 1.2 + 0.6 * roll(this.seed, u.id, m.n, t, 99), dir, 4); m.aim = undefined;
        }
        return;
      }
      this.go(sq, m, p, this.life && this.upright(sq, m) ? 'run' : 'advance', final === 'charge' ? CATCH_UP : 5.5, t + 4, dir, 4); m.aim = undefined;
      return;
    }
    // His turn in the cycle, the leaders first, the rest by pairs after them.
    const first = m.lead || (m.j === undefined && m.role === 'rifle') || (bound === 'body' && m.role === 'mg');
    const off = -(this.turnFor(sq, m, bound) * bk.slot + (first ? 0 : 0.3 + (BOOK.stagger - 0.3) * roll(this.seed, u.id, grp(m), Math.floor((m.j ?? 0) / 2), 92)));
    let at = t + off + 100 * bk.cyc, n = Math.floor(at / bk.cyc), rushing = at - n * bk.cyc < bk.rush, rush = bk.rush;
    if (this.life) {
      // Squad life: his squad's buddy teams rise one after another in its turn, each man his own length of rush (rushOf).
      at = t - this.turnFor(sq, m, bound) * bk.slot + 100 * bk.cyc; n = Math.floor(at / bk.cyc);
      const [d0, len] = this.rushOf(sq, m, n, bk, bound), p0 = at - n * bk.cyc;
      rushing = p0 >= d0 && p0 < d0 + len; rush = len;
    }
    const dl = Math.min(edge - G * 0.7 - Math.min(back, BOOK.flank.deep), room);
    if (rushing && m.rushed !== n && !down && dl > 2) {
      // Up and on: out to the flank where it is far, then in; a crouched creep where the army infiltrates, a crawl
      // under heavy fire.
      const F = BOOK.flank.rush, swing = F[0] + (F[1] - F[0]) * roll(this.seed, u.id, m.n, n, 3), step = 10 + 10 * roll(this.seed, u.id, m.n, n, 4);
      const sa = clamp(da, -swing, swing), sl = clamp(dl, 0, Math.max(3, step - Math.abs(sa) * 0.5));
      const heavy = lv > BOOK.suppress.heavy, slow = heavy || roll(this.seed, u.id, m.n, n, 93) < crawl;
      const d = Math.hypot(sa, sl), pace = heavy ? 1.2 : slow ? 2.6 : clamp(d / (rush * 0.85), 3.5, CATCH_UP);
      this.go(sq, m, [m.x + rx * sa + fx * sl, m.y + ry * sa + fy * sl], heavy ? 'crawl' : slow ? 'creep' : this.life && this.upright(sq, m) ? 'run' : 'advance', pace, t + (slow ? d / pace : rush), dir, 6);
      m.rushed = n; m.aim = undefined;
      return;
    }
    if (rushing && m.rushed !== n) m.rushed = n; // heads down (or there already): he lets this rush go by
    if (MOVING.has(m.pose)) {
      // Down where he got to; a share crawl a metre or three aside first (the enemy is aiming where they dropped).
      m.v = 0; m.spot = [m.x, m.y]; m.cover = this.shelter(m.x, m.y, groundOf(this.b.field, m.x, m.y), dir, true, false).kind;
      const to = m.pose !== 'crawl' && roll(this.seed, u.id, m.n, n, 95) < BOOK.aside[0] ? this.aside(sq, m, n) : undefined;
      if (to) { m.spot = to; m.pose = 'crawl'; m.v = 1.2; m.until = t + 2.5; m.aim = undefined; return; }
      m.until = t;
    }
    if (t < m.until) return;
    // Down on top of a mate (two men making for one fold of ground): he crawls aside.
    const to = this.crowded(sq, m) ? this.aside(sq, m, Math.round(t * 2)) : undefined;
    if (to) { m.spot = to; m.pose = 'crawl'; m.v = 1.2; m.until = t + 2; m.aim = undefined; return; }
    // Down: heads down under fire (the gunner and a few fire on); grenades in throwing range; else fire, rapid while
    // his mates rush.
    const aim = this.aimFor(sq, m, e), dn = aim ? Math.hypot(aim[0] - m.x, aim[1] - m.y) : 999, r = roll(this.seed, u.id, m.n, t, 9);
    m.v = 0; m.spot = [m.x, m.y];
    if (down && m.role !== 'mg' && roll(this.seed, u.id, m.n, Math.floor(t / 2), 94) >= BOOK.suppress.keep) { m.pose = 'cower'; m.aim = undefined; m.until = t + 1 + r * 1.5; }
    else if (dn < G && m.role !== 'mg' && r < (final === 'grenade' ? 0.45 : 0.3)) { m.pose = 'throw_grenade'; m.shot = t; m.aim = aim; m.until = t + 1.6; }
    else {
      // (squad life: a fresh clip, a look for his target: a moment off his sights, his own)
      const off2 = aim ? this.pauseOf(sq, m) : undefined;
      if (off2 !== undefined) { m.pose = this.lowPose(m); m.aim = undefined; m.until = off2; return; }
      m.pose = aim ? this.firePose(m) : 'wait'; m.aim = aim; m.until = t + 1 + 1.5 * r; if (aim) m.rapid = m.until;
    }
  }

  /** Holding its ground, watching: in the best cover along its front, a sentry up at each end, the rest ready. */
  private hold(sq: Squad): void {
    const u = sq.u, t = this.b.t, dir = this.threatDir(sq), near = this.nearestGap(u);
    for (const m of this.up(sq)) {
      if (m.role === 'officer') continue; // he walks his line (officer)
      const [a, l] = this.slot(sq, m, 'line');
      const s = toWorld(u, u.face, a, l);
      if (this.fresh(sq, m) || (Math.hypot(s[0] - m.slotAt[0], s[1] - m.slotAt[1]) > 5 + (this.life ? 5 * roll(this.seed, u.id, m.n, 158) : 0) && this.rises(sq, m)) || (m.v > 0 && t >= m.until)) { this.go(sq, m, s, 'creep', 2.5, t + 1, dir); m.aim = undefined; continue; }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1) continue;
      m.v = 0; m.aim = undefined;
      if (m.role === 'at' && (m.hidden || (m.hunt && m.hunt[0] >= t))) continue;
      m.pose = this.watchPose(sq, m, near, m.role === 'mg' ? 'hide' : near < 600 ? 'wait' : roll(this.seed, u.id, m.n, Math.floor(t / 8)) < 0.3 ? 'idle' : 'wait');
    }
  }

  /** A reserve resting out of the fight: in knots, in cover, ready; the headquarters at the middle. */
  private rest(sq: Squad): void {
    const u = sq.u, t = this.b.t, dir = this.threatDir(sq);
    for (const m of this.up(sq)) {
      const [a, l] = this.slot(sq, m, 'rest');
      const s = toWorld(u, u.face, a, l);
      if (this.fresh(sq, m) || (Math.hypot(s[0] - m.slotAt[0], s[1] - m.slotAt[1]) > 5 + (this.life ? 5 * roll(this.seed, u.id, m.n, 158) : 0) && this.rises(sq, m)) || (m.v > 0 && t >= m.until)) { this.go(sq, m, s, 'walk', 2, t + 1, dir); continue; }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1) continue;
      m.v = 0; m.aim = undefined;
      m.pose = (m.k % 5 === 1) ? 'wait' : roll(this.seed, u.id, m.n, Math.floor(t / 10)) < 0.5 ? 'idle' : 'wait';
      // (squad life: resting, each as he pleases: standing easy, on a knee, lying down, a sentry or two watching)
      if (this.life) m.pose = this.watchPose(sq, m, Infinity, m.pose);
    }
  }

  /**
   * Pinned: losing men fast, shelled, or wavering under fire. Down in cover; those caught in the open crawl to the nearest
   * shelter; about a third keep their heads down, the rest fire back, the machine guns hardest.
   */
  private pinned(sq: Squad): void {
    const u = sq.u, t = this.b.t, e = this.threat(u), dir = this.threatDir(sq);
    for (const m of this.up(sq)) {
      if (m.v > 0 && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1 && m.pose === 'crawl') continue;
      const here = this.shelter(m.x, m.y, groundOf(this.b.field, m.x, m.y), dir, true, false);
      // Caught in the open he looks for shelter once his moment's bit (a burst, a look round) is done.
      if (here.v < 0.2 && m.role !== 'officer' && (t >= m.until || m.pose === 'crawl')) {
        const best = this.seek(sq, m, [m.x, m.y], dir, sq.men, 14);
        if (best.v > here.v + 0.2) { m.spot = [best.x, best.y]; m.cover = best.kind; m.pose = 'crawl'; m.v = 1.2; m.until = t + 6; m.aim = undefined; continue; }
      }
      m.spot = [m.x, m.y]; m.cover = here.kind; m.v = 0;
      if (t < m.until && m.pose !== 'crawl') continue;
      const r = roll(this.seed, u.id, m.n, t, 8);
      if (m.role === 'mg') { m.pose = 'lmg_burst'; m.aim = this.aimAt(m, e); m.until = t + 2 + r * 2; }
      else if (m.role === 'officer') { m.pose = 'wait'; m.aim = undefined; m.until = t + 2; }
      else if (r < 0.35) { m.pose = this.bare(m) ? this.lowPose(m) : 'cower'; m.aim = undefined; m.until = t + 2 + r * 4; }
      else { m.pose = this.bare(m) ? this.firePose(m) : m.cover === 'works' || m.cover === 'building' ? 'fire_kneel' : 'fire_prone'; m.aim = this.aimAt(m, e); m.until = t + 2 + r * 3; }
    }
  }

  /**
   * Falling back in order (a withdrawal, a block worn out at the brink, an army carried off by its break): by bounds,
   * one team facing the enemy and firing while the other runs back past it; at the double, a rolling rearguard.
   */
  private fallback(sq: Squad): void {
    const u = sq.u, t = this.b.t, N = this.nums(u), e = this.threat(u), dir = this.threatDir(sq), v = Math.max(1, sq.speed), h = sq.heading;
    const vLeap = 4.7 * N.rush / (N.rush + N.halt);
    sq.leap = sq.leap ? v < vLeap * 1.1 : v < vLeap * 0.9;
    for (const m of this.up(sq)) {
      const [a, l] = this.slot(sq, m, 'line');
      const s = toWorld(u, u.face, a, l);
      const cyc = N.rush + N.halt;
      // Squad life: its buddy teams turn about (one team down and facing the enemy as the next runs back past it), each
      // man his own moment; else its two halves.
      const ph = (t + (this.life ? this.teamShare(sq, m) * cyc : (m.team === 2 ? cyc / 2 : 0) + m.jx * 0.08) + 100 * cyc) % cyc;
      const cover = sq.leap ? ph >= N.rush : roll(this.seed, u.id, m.n, Math.floor(t / 2)) < 0.2;
      if (cover && m.role !== 'officer' && e && this.b.gap(u, e) < 500) { m.v = 0; m.spot = [m.x, m.y]; m.pose = m.role === 'mg' ? 'lmg_burst' : this.life && roll(this.seed, u.id, m.n, 109) < 0.35 ? 'fire_prone' : 'fire_kneel'; m.aim = this.aimAt(m, e); }
      else { m.aim = undefined; this.follow(sq, m, s, 'run', 1.15); }
      m.until = t + 0.5;
      void dir;
    }
  }

  /** Routing: every man for himself, running for his own edge, spreading as he goes. */
  private flee(sq: Squad): void {
    const u = sq.u, t = this.b.t, back = u.side === 'att' ? Math.PI : 0, v = Math.max(2, sq.speed);
    for (const m of this.up(sq)) {
      const spread = Math.min(1, (t - sq.since) / 15);
      const a = back + (roll(this.seed, u.id, m.n, 13) - 0.5) * 0.9 * spread;
      const lag = (roll(this.seed, u.id, m.n, 14) - 0.5) * 30 * spread;
      const across = (m.jx * 2 + (roll(this.seed, u.id, m.n, 15) - 0.5) * u.w) * (0.5 + spread * 0.7);
      const [rx, ry] = right(u.face);
      const s: [number, number] = [u.x + across * rx + Math.sin(a) * (10 + lag), u.y + across * ry + Math.cos(a) * (10 + lag)];
      m.aim = undefined; m.hidden = undefined; m.until = t + 0.5;
      // Squad life: every man for himself, and each his own way of it: most in headlong flight, some running upright
      // with their rifles, some bent low, each for a spell of his own.
      let gait: Pose = 'flee';
      if (this.life && !VEHICLE.has(m.role) && !CREWED.has(m.role)) {
        const T = 8 + 8 * roll(this.seed, u.id, m.n, 161), r = roll(this.seed, u.id, m.n, Math.floor(t / T + roll(this.seed, u.id, m.n, 162)), 163), F = DR.life.rout;
        gait = r < F[0] ? 'flee' : r < F[0] + F[1] ? 'run' : 'advance';
      }
      this.follow(sq, m, s, gait, 1.1);
    }
  }

  /** Rallied: the men gather on their officer, facing the enemy again. */
  private rally(sq: Squad): void {
    const u = sq.u, t = this.b.t, dir = this.threatDir(sq);
    const men = this.up(sq), lead = men.find((m) => m.role === 'officer') ?? men[0];
    if (!lead) return;
    lead.v = 0; lead.spot = [lead.x, lead.y]; lead.pose = 'idle'; lead.aim = undefined;
    const back = Math.atan2(-dir[0], -dir[1]);
    men.forEach((m, i) => {
      if (m === lead) return;
      let ang = (i / men.length) * Math.PI * 2, r = sq.tier >= 1 ? 7 + 0.25 * men.length : 7, pace = 4;
      if (this.life) {
        // Squad life: no ring on parade. They gather in a loose crescent behind their officer, between him and their own
        // rear, each at his own distance and his own pace, kneeling or lying as he gets there, facing the enemy again.
        ang = back + ((i + roll(this.seed, u.id, m.n, 121)) / men.length - 0.5) * 3.6;
        r = 3 + (r + 3) * Math.sqrt(roll(this.seed, u.id, m.n, 122));
        pace = 3 + 2.2 * roll(this.seed, u.id, m.n, 123);
      }
      const p: [number, number] = [lead.x + Math.sin(ang) * r + dir[0] * 4, lead.y + Math.cos(ang) * r + dir[1] * 4];
      if (Math.hypot(m.spot[0] - p[0], m.spot[1] - p[1]) > 4) this.go(sq, m, p, 'run', pace, t + 2, dir, 4);
      else if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 1) { m.v = 0; m.pose = this.life && m.role !== 'mg' && roll(this.seed, u.id, m.n, 124) < 0.4 ? 'hide' : 'wait'; }
    });
  }

  /** Lorried infantry still aboard, cavalry still mounted: they ride where their block goes. */
  private mounted(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    if (u.kind === 'mot') {
      sq.veh.forEach((v, i) => {
        const s = toWorld(u, this.bearing(sq), 0, u.d / 2 - 8 - i * 18);
        this.follow(sq, v, s, 'drive'); v.until = t + 1;
      });
      for (const m of this.up(sq)) { m.pose = 'mounted'; m.aim = undefined; m.cover = 'none'; } // aboard: carried in his lorry (walk)
      return;
    }
    for (const m of this.up(sq)) {
      const [a, l] = this.slot(sq, m, sq.phase === 'column' ? 'column' : 'line');
      const s = toWorld(u, sq.phase === 'column' ? sq.heading : u.face, a, l);
      m.aim = undefined; m.until = t + 1;
      this.follow(sq, m, s, 'ride');
      if (m.v === 0) m.pose = 'ride'; // mounted, standing
    }
  }

  /**
   * Off the lorries and horses where they are, each on his feet: the block's phase then sends him to his place. With Men
   * in lorries on, lorried men get down over their lorry's tailboard one at a time instead, the back of her bed first and
   * the two benches turn about (hopOut), the lorries standing (Brian, 23 November 14:10Z: "soldiers in the back of a
   * truck and they then hop out and start engaging enemies").
   */
  private alight(sq: Squad): void {
    sq.boarding = undefined;
    const t = this.b.t, aboard: Man[] = [];
    for (const m of sq.men) {
      if (m.fell !== undefined || (m.pose !== 'mounted' && m.pose !== 'ride')) continue;
      if (this.b.trucks && m.pose === 'mounted' && sq.veh.length) { aboard.push(m); continue; }
      m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; m.aim = undefined; m.cover = 'none';
    }
    if (!aboard.length) return;
    const by = new Map<number, Man[]>();
    for (const m of aboard) { const i = this.lorryIx(sq, m), l = by.get(i); if (l) l.push(m); else by.set(i, [m]); }
    // (a man whose bench is the one the man before him came down from waits a little longer: HOP.same, so the two are
    // never on one spot behind her, the first still finding his feet; the benches take turns where both have men)
    for (const l of by.values()) {
      let at = t, was = -1;
      for (const m of l.sort((a, c) => this.seatNo(sq, c) - this.seatNo(sq, a))) {
        const j = this.seatNo(sq, m);
        if (was >= 0) at += was % 2 === j % 2 ? HOP.same : HOP.hop;
        m.out = at; m.off = undefined; was = j;
      }
    }
    sq.hop = t; sq.left = undefined;
    for (const v of sq.veh) { v.spot = [v.x, v.y]; v.slotAt = v.spot; v.pose = 'parked'; v.v = 0; }
  }

  /**
   * Men in lorries, getting down (alight): each man, his turn come, gets up and makes for the tailboard (off: the 3D game
   * plays it from here, his seat said with a 1, MenOut.sv), and HOP.takes later is on the ground behind his lorry, off at
   * a run to clear her tail (the left bench's men to her left, the right's to her right, the back benches' nearest), to
   * kneel there till the last of the block is down; the lorries stand meanwhile. True once every man is down.
   */
  private hopOut(sq: Squad): boolean {
    const t = this.b.t;
    let still = false;
    for (const v of sq.veh) { v.v = 0; v.pose = 'parked'; v.spot = [v.x, v.y]; }
    for (const m of sq.men) {
      if (m.out === undefined) continue;
      if (m.fell !== undefined || m.pose !== 'mounted' || !sq.veh.length) { m.out = undefined; m.off = undefined; continue; }
      const most = t - (sq.hop ?? t) >= HOP.most;
      if (t >= m.out && !m.off) m.off = true;
      if (t < m.out + HOP.takes && !most) { still = true; continue; }
      m.out = undefined; m.off = undefined;
      const v = this.lorryOf(sq, m), j = this.seatNo(sq, m), side = j % 2 ? 1 : -1, row = Math.floor(j / 2);
      const vf = v.roadF ?? v.face;
      [m.x, m.y] = this.landing(sq, m);
      m.face = wrap(vf + Math.PI); m.went = 0;
      m.spot = toWorld(v, vf, side * (1.6 + 0.5 * row), -HOP.tail - 1.5 - 0.4 * row); m.slotAt = m.spot;
      m.pose = 'run'; m.v = 3.5; m.aim = undefined; m.hidden = undefined; m.cover = 'none'; m.until = t + 1;
    }
    for (const m of sq.men) if (m.fell === undefined && m.out === undefined && !m.job && MOVING.has(m.pose) && Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 0.3) this.arrive(sq, m);
    if (still) return false;
    sq.hop = undefined; sq.left = t;
    return true;
  }

  /**
   * Down, and the block goes on faster than men on foot can follow: they mount again. Each lorried man makes for his own
   * lorry; each trooper for the horse his holder leads (his own four's holder, else the nearest one left; with none left
   * his horse is by him).
   */
  private mountUp(sq: Squad): void {
    const u = sq.u;
    sq.boarding = this.b.t;
    sq.hop = sq.left = undefined;
    for (const m of sq.men) { m.out = undefined; m.off = undefined; }
    // Every lorry on its way to its men (a lorry halted is one waiting for them to climb in: board).
    for (const v of sq.veh) if (v.pose === 'parked') v.pose = 'drive';
    const men = sq.men.filter((m) => this.stands(sq, m));
    for (const m of men) {
      m.aid = undefined; m.hidden = undefined; m.aim = undefined;
      if (u.kind !== 'mot' && m.role !== 'holder') m.bus = this.holderOf(sq, m)?.k;
    }
  }

  /** The nearest of some men (lorries, holders) to a man, and its place in the list. */
  private nearest(of: Man[], m: Man): [Man, number] | undefined {
    let best: [Man, number] | undefined, d = Infinity;
    of.forEach((o, i) => { const dd = Math.hypot(o.x - m.x, o.y - m.y); if (dd < d) { d = dd; best = [o, i]; } });
    return best;
  }

  /**
   * The holder leading a trooper's horse now (his bus, a holder's number): that number's own man where he still stands
   * and is no one's prisoner, else a holder of his section (drawn as sections) still standing with it, as the holders
   * themselves go to every man of their number (board). None: his bus is gone with all its holders.
   * (A section's key holder down while his section's holders stood left the trooper with no man to run to: the release 2
   * drill threw at Poznan in 1939, a Polish cavalry block remounting in its rout; the design director's find, 23 Nov.)
   */
  private busOf(sq: Squad, m: Man): Man | undefined {
    if (m.bus === undefined) return undefined;
    let other: Man | undefined;
    for (const h of sq.men) {
      if (h.k !== m.bus || h.role !== 'holder' || h.pr || !this.stands(sq, h)) continue;
      if (h.j === undefined) return h;
      other ??= h;
    }
    return other;
  }

  /** A trooper's horse holder: the one at the end of his four, else the nearest still standing. */
  private holderOf(sq: Squad, m: Man): Man | undefined {
    const held = sq.men.filter((h) => h.role === 'holder' && !h.pr && this.stands(sq, h));
    return held.find((h) => Math.floor(h.k / 4) === Math.floor(m.k / 4)) ?? this.nearest(held, m)?.[0];
  }

  /** The lorry a lorried man rides in: his own, by his place on the tray. */
  private lorryOf(sq: Squad, m: Man): Man { return sq.veh[this.lorryIx(sq, m)]; }
  /** Which of the block's lorries is his: by his place on the tray, or (drawn as sections) his section's own. */
  private lorryIx(sq: Squad, m: Man): number { return (m.lor ?? (sq.tier >= 1 ? m.sec ?? m.k : m.k)) % sq.veh.length; }
  /** His seat in his lorry's bed, two benches a stride apart, front to back (so men getting down are never one knot). */
  private seat(sq: Squad, m: Man): [number, number] {
    const v = this.lorryOf(sq, m), j = this.seatNo(sq, m);
    // Drawn as sections, a section to a lorry (a gun's crew to its tractor): its key man first, close benches.
    if (sq.tier >= 1) return toWorld(v, v.face, j % 2 ? 0.55 : -0.55, 1.4 - 0.6 * Math.floor(j / 2));
    return toWorld(v, v.face, j % 2 ? 0.55 : -0.55, 0.5 - 1.1 * Math.floor(j / 2));
  }

  /**
   * Men in lorries: where he stands, down off her tailboard (hopOut): HOP.tail behind her as the 3D game faces her (her
   * way over her last metre of road: roadF), to his own bench's side.
   */
  private landing(sq: Squad, m: Man): [number, number] {
    const v = this.lorryOf(sq, m);
    return toWorld(v, v.roadF ?? v.face, (this.seatNo(sq, m) % 2 ? 1 : -1) * HOP.abreast, -HOP.tail);
  }

  /**
   * His seat's number in his lorry's bed (seat): two abreast, the odd ones on her right, front to back. Each lorry's men
   * are numbered once, in their sections' own order (a section to a lorry keeps its seats: its key man first); where
   * sections share a lorry (more sections than lorries) they sit turn about, so no two men have one seat (they sat on
   * one another: the seats' cloud test, 23 November).
   */
  private seatNo(sq: Squad, m: Man): number {
    const own = (x: Man): number => (sq.tier >= 1 ? x.seat ?? x.j ?? 0 : Math.floor((x.k - (sq.of !== undefined ? DR.mech.base : 0)) / sq.veh.length));
    if (!sq.seats) {
      sq.seats = new Map();
      const by = new Map<number, Man[]>();
      for (const x of sq.men) {
        if (x.role === 'holder') continue;
        const i = this.lorryIx(sq, x), l = by.get(i);
        if (l) l.push(x); else by.set(i, [x]);
      }
      for (const l of by.values()) l.map((x, i) => ({ x, o: own(x), i })).sort((a, c) => a.o - c.o || a.i - c.i).forEach(({ x }, n) => sq.seats!.set(x, n));
    }
    return sq.seats.get(m) ?? own(m);
  }

  /**
   * Where a man mounting runs to: his lorry, or his horse at his holder's side (the holder's string of horses spread
   * across his right and left, one per man he leads, in their order); null where he has no horse led for him.
   */
  private mountAt(sq: Squad, m: Man): [number, number] | null {
    const u = sq.u;
    if (u.kind === 'mot') return this.seat(sq, m);
    const h = this.busOf(sq, m);
    if (!h) return null;
    const led = sq.men.filter((x) => x.bus === h.k && x.role !== 'holder' && this.stands(sq, x)).sort((a, c) => a.k - c.k || a.n - c.n);
    const j = Math.max(0, led.indexOf(m)), side = j % 2 ? 1 : -1, [rx, ry] = right(h.face);
    const off = side * (1.6 + 1.6 * Math.floor(j / 2));
    return [h.x + rx * off, h.y + ry * off];
  }

  /**
   * Mounting again (mountUp). Each lorry drives up to its men and halts while they climb aboard, then goes after the
   * block; each holder brings his horses up to the men he leads them for, who run to them and mount, he last, and each
   * rides on to his place as he is up. Once every man is up the block rides on (mounted).
   */
  private board(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    const men = sq.men.filter((m) => this.stands(sq, m));
    const run: Pose = sq.phase === 'flee' ? 'flee' : 'run';
    // To his lorry or his horse at a run where it is near, or has halted for him, or is well along the block's way (the
    // ground it is making, not its last step), or he is running already; else he waits for it, kneeling where he is (no
    // man runs back from the line to meet his lorry: it comes up to him). While the block itself has stopped, he waits
    // too: it may go on (he climbs in then) or stay (he gets down again); in a rout he runs on to it, and waits by it.
    const afoot = (m: Man, to: Man): void => {
      const dx = to.x - m.x, dy = to.y - m.y, at = this.mountAt(sq, m);
      m.aim = undefined; m.hidden = undefined; m.cover = 'none'; m.until = t + 1;
      const by = !!at && Math.hypot(at[0] - m.x, at[1] - m.y) < 2;
      const go = this.slowed(sq) < MOUNT.downAfter
        ? sq.phase === 'flee' || m.pose === run || Math.hypot(dx, dy) < 30 || to.v === 0 || (sq.net > 1 && (dx * sq.wx + dy * sq.wy) / sq.net > 5)
        : sq.phase === 'flee' && !by;
      if (go) { m.pose = run; m.v = 6; }
      else { m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; }
    };
    let all = true;
    if (u.kind === 'mot') {
      sq.veh.forEach((v, i) => {
        const off = men.filter((m) => m.pose !== 'mounted' && this.lorryIx(sq, m) === i);
        v.cover = 'none'; v.until = t + 1;
        if (!off.length) { this.follow(sq, v, toWorld(u, this.bearing(sq), 0, u.d / 2 - 8 - i * 18), 'drive'); return; }
        all = false;
        const cx = off.reduce((a, m) => a + m.x, 0) / off.length, cy = off.reduce((a, m) => a + m.y, 0) / off.length, d = Math.hypot(cx - v.x, cy - v.y);
        // Up to its men, and halted there (once halted for them, it waits till all are aboard; so too once the first of them
        // is up with it: it would have to drive over him to get nearer to the others).
        const up = off.some((m) => { const at = this.mountAt(sq, m); return !!at && Math.hypot(at[0] - m.x, at[1] - m.y) < 1; });
        if (d > 6 && v.pose !== 'parked' && !up) { v.spot = [cx, cy]; v.slotAt = v.spot; v.pose = 'drive'; v.v = clamp(d * 0.5, 3, 16); }
        else { v.spot = [v.x, v.y]; v.slotAt = v.spot; v.pose = 'parked'; v.v = 0; }
      });
      for (const m of men) if (m.pose !== 'mounted') afoot(m, this.lorryOf(sq, m));
    } else {
      const slotOf = (m: Man): [number, number] => {
        const [a, l] = this.slot(sq, m, sq.phase === 'column' ? 'column' : 'line');
        return toWorld(u, sq.phase === 'column' ? sq.heading : u.face, a, l);
      };
      for (const m of men) {
        if (m.role === 'holder') continue; // (a holder's two keep by him: pairs)
        if (m.pose === 'ride') { this.follow(sq, m, slotOf(m), 'ride'); if (m.v === 0) m.pose = 'ride'; m.until = t + 1; continue; }
        // His holder fell: the nearest one left takes his horse; with none, his horse is by him.
        if (!this.busOf(sq, m)) m.bus = this.holderOf(sq, m)?.k;
        const h = this.busOf(sq, m);
        if (!h) { m.pose = 'ride'; m.v = 0; m.spot = [m.x, m.y]; m.aim = undefined; m.cover = 'none'; continue; }
        all = false;
        afoot(m, h);
      }
      for (const h of men) {
        if (h.role !== 'holder' || h.pr) continue;
        const mine = men.filter((m) => m.bus === h.k && m.role !== 'holder' && m.pose !== 'ride');
        h.aim = undefined; h.cover = 'none'; h.until = t + 1;
        if (!mine.length) { if (h.pose !== 'ride') { h.pose = 'ride'; h.v = 0; h.spot = [h.x, h.y]; } this.follow(sq, h, slotOf(h), 'ride'); if (h.v === 0) h.pose = 'ride'; continue; }
        all = false;
        const cx = mine.reduce((a, m) => a + m.x, 0) / mine.length, cy = mine.reduce((a, m) => a + m.y, 0) / mine.length, d = Math.hypot(cx - h.x, cy - h.y);
        // Up to them with the horses, and halted there till all are up (before, he kept up with the block: never halted).
        const halted = h.pose === 'horses' && h.v === 0;
        h.pose = 'horses';
        if (d > 5 && !halted) { h.spot = [cx, cy]; h.v = clamp(d * 0.5, 3, 12); } else { h.spot = [h.x, h.y]; h.v = 0; }
      }
    }
    // All up, and their block going on: they ride on (slowing or stopped, they sit till it goes on, or get down: think).
    if (all && this.slowed(sq) === 0) { sq.down = false; sq.boarding = undefined; }
  }

  /** A man mounting may climb in or swing up now: his lorry halted (his horse held still) and his block still going. */
  private mayMount(sq: Squad, m: Man): boolean {
    if (this.slowed(sq) >= MOUNT.downAfter) return false;
    // (on a bridge she never parks, onward: her men get in as she stands there waiting for them to be out of her way)
    if (sq.u.kind === 'mot') { const v = this.lorryOf(sq, m); return v.pose === 'parked' || (v.deck !== undefined && (v.went ?? 0) < 0.5); }
    const h = this.busOf(sq, m);
    return !!h && h.v === 0;
  }

  /**
   * Lorries: aboard, they carry the block; once it is down they pull back behind it and park in what cover there is; a
   * battery's tractor waits behind its guns, and leads them when they move. A horse holder takes his mates' horses back.
   */
  private lorries(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    if (u.kind === 'cav' && sq.down) {
      // At the rear of the block's ground, leading the horses there and keeping up with it; close behind it on the move.
      for (const m of sq.men) if (m.role === 'holder' && !m.pr && this.stands(sq, m)) {
        const s = toWorld(u, u.face, m.jx * 4, -u.d / 2 - (sq.close ? 10 : 36));
        m.spot = s; m.slotAt = s; m.pose = 'horses'; m.v = Math.min(14, Math.max(3, sq.speed * 1.25)); m.aim = undefined; m.cover = 'none';
      }
    }
    if (u.kind !== 'mot' || !sq.down) return;
    // (Men in lorries: their men just down behind them, they stand a moment more while the men clear their tails)
    if (sq.left !== undefined && t < sq.left + HOP.clear && sq.phase !== 'flee') { for (const v of sq.veh) { v.v = 0; v.pose = 'parked'; v.spot = [v.x, v.y]; } return; }
    sq.veh.forEach((v, i) => {
      // (nor does her driver turn her about among the men who have just got down by her: he lets them get away first)
      if (sq.left !== undefined && t < sq.left + HOP.wait && sq.phase !== 'flee' && v.pose === 'parked' && sq.men.some((m) => this.stands(sq, m) && !CARRIED.has(m.pose) && nearer(m.x - v.x, m.y - v.y, HOP.room))) return;
      if (sq.phase === 'flee' || sq.phase === 'fallback' || sq.close) {
        const s = toWorld(u, u.face, (i - 0.5) * 20, -u.d / 2 - (sq.close ? 30 : 40));
        this.follow(sq, v, s, 'drive', 1.2); return;
      }
      const s = toWorld(u, u.face, (i - (sq.veh.length - 1) / 2) * 24, -u.d / 2 - 110);
      if (Math.hypot(s[0] - v.slotAt[0], s[1] - v.slotAt[1]) > 25 || t < 0.2) {
        const best = this.seek(sq, v, s, this.threatDir(sq), sq.veh, 30);
        v.spot = this.thisSide(sq, v, [best.x, best.y]); v.slotAt = s; v.cover = best.kind; v.pose = 'drive'; v.v = Math.min(16, Math.max(6, sq.speed * 1.3));
      } else if (Math.hypot(v.x - v.spot[0], v.y - v.spot[1]) < 1.5) { v.pose = 'parked'; v.v = 0; }
    });
  }

  /**
   * Where a lorry parks that is bound for p: there, or this side of the first hedge or wall on her way with no gate in it
   * for her (a lorry does not climb a bank), so long as that is PARK metres behind her block's line at least.
   */
  private thisSide(sq: Squad, v: Man, p: [number, number]): [number, number] {
    if (!this.b.hedges.length) return p;
    const u = sq.u, half = this.hullOf(sq, v)[0] / 2, [fx, fy] = fwd(u.face);
    let x = v.x, y = v.y;
    for (let i = 0; i < 4; i++) {
      const k = this.b.hedgeMeet(x, y, p[0], p[1]);
      if (!k) return p;
      // (nx, ny): square across it, to the side she is bound for
      const side = (p[0] - k.x) * -k.hy + (p[1] - k.y) * k.hx < 0 ? -1 : 1, nx = -k.hy * side, ny = k.hx * side, g = this.b.gateOn(x, y, p[0], p[1], 0, half);
      if (g) { x = g.x + nx * (half + 3); y = g.y + ny * (half + 3); continue; }
      const l = Math.hypot(k.x - x, k.y - y), ux = (k.x - x) / l, uy = (k.y - y) / l, to = l - (half + 2.5) / Math.max(0.25, ux * nx + uy * ny);
      const at: [number, number] = to > 0 ? [x + ux * to, y + uy * to] : [x, y];
      return (at[0] - u.x) * fx + (at[1] - u.y) * fy < -u.d / 2 - PARK ? at : p;
    }
    return p;
  }

  /**
   * The anti-tank team's ambush: once enemy tanks come within range of a block holding or fighting where it stands, its
   * anti-tank man goes to the end of its line nearer their flank, lies hidden in the best cover there, and fires only
   * when they are close or are fighting his block; after each shot he moves. Foot in contact with tanks fighting alone
   * (rules: item 7, aloneAt) close in on them with grenades: the close-assault teams.
   */
  private ambush(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t;
    if (!fighting(u) || sq.phase === 'fallback' || sq.phase === 'flee' || sq.phase === 'column') return;
    const at = this.up(sq).find((m) => m.role === 'at');
    const tanks = b.units.filter((e) => e.side !== u.side && e.kind === 'arm' && fighting(e) && !e.hid && b.gap(u, e) < DR.ranges.ambush);
    if (at) {
      if (!tanks.length || ON_THE_MOVE.has(sq.phase)) at.hidden = undefined;
      else {
        const tk = tanks.reduce((m, e) => (b.gap(u, e) < b.gap(u, m) ? e : m), tanks[0]);
        const [rx, ry] = right(u.face), off = (tk.x - u.x) * rx + (tk.y - u.y) * ry;
        // (the end he is at, while they come on much in front of the middle: he does not run from one to the other as they
        // swing a little; and the ambush has him from here on, not his place in the line)
        const side = at.hunt && Math.abs(off) < u.w / 4 ? at.hunt[1] : Math.sign(off) || 1;
        at.hunt = [t + 1, side];
        const end = toWorld(u, u.face, side * (u.w / 2 - 4), u.d / 2 - 6);
        const dir: [number, number] = [(tk.x - end[0]) / (Math.hypot(tk.x - end[0], tk.y - end[1]) || 1), (tk.y - end[1]) / (Math.hypot(tk.x - end[0], tk.y - end[1]) || 1)];
        const close = b.gap(u, tk) < 150 || tk.engaged === u.id;
        if (!at.hidden && !close) { this.go(sq, at, end, 'creep', 2.5, t + 3, dir, 14); at.hidden = true; at.aim = undefined; }
        else if (at.hidden && Math.hypot(at.x - at.spot[0], at.y - at.spot[1]) < 1 && !close) { at.pose = 'hide'; at.v = 0; }
        if (close && t >= at.until) {
          const ts = this.squads.get(tk.id), tank = ts?.men.filter((x) => x.role === 'tank' && this.stands(ts, x)).sort((p, q) => Math.hypot(p.x - at.x, p.y - at.y) - Math.hypot(q.x - at.x, q.y - at.y))[0];
          at.hidden = undefined; at.pose = 'fire_kneel'; at.v = 0; at.shot = t; at.aim = tank ? [tank.x, tank.y] : [tk.x, tk.y]; at.until = t + 6 + 3 * roll(this.seed, u.id, t);
          // Then off to a fresh place along the line.
          const next = toWorld(u, u.face, side * (u.w / 2 - 10 - 15 * roll(this.seed, u.id, t, 2)), u.d / 2 - 6);
          at.slotAt = next;
        } else if (!at.hidden && close && Math.hypot(at.x - at.slotAt[0], at.y - at.slotAt[1]) > 3 && t >= at.until - 3) this.go(sq, at, at.slotAt, 'creep', 2.5, t + 3, dir, 6);
      }
    }
    // Close assault on tanks fighting alone among our foot.
    const lone = tanks.find((e) => e.aloneAt !== undefined && t - e.aloneAt < 2 && (e.engaged === u.id || u.engaged === e.id));
    if (lone && isFoot(u)) {
      const ts = this.squads.get(lone.id);
      const tank = ts?.men.filter((x) => x.role === 'tank' && this.stands(ts, x))[0];
      if (tank) {
        const team = this.up(sq).filter((m) => m.role === 'rifle' || m.role === 'at').sort((p, q) => Math.hypot(p.x - tank.x, p.y - tank.y) - Math.hypot(q.x - tank.x, q.y - tank.y)).slice(0, 2);
        for (const m of team) {
          const d = Math.hypot(m.x - tank.x, m.y - tank.y);
          if (d > 14) { if (t >= m.until || m.pose !== 'crawl') { const side = m.k % 2 ? 1 : -1, [rx, ry] = right(tank.face); m.spot = [tank.x + rx * side * 9, tank.y + ry * side * 9]; m.pose = 'crawl'; m.v = 2; m.until = t + 8; m.hidden = undefined; } }
          else if (t >= m.until || m.pose === 'crawl') { m.pose = 'throw_grenade'; m.v = 0; m.shot = t; m.aim = [tank.x, tank.y]; m.until = t + 2.5; }
        }
      }
    }
  }

  /** The officer walks his line every so often, crouched, stopping by each team. */
  private officer(sq: Squad): void {
    const u = sq.u, t = this.b.t;
    if (sq.phase !== 'fight' && sq.phase !== 'hold' && sq.phase !== 'startline') return;
    const o = this.up(sq).find((m) => m.role === 'officer');
    if (!o || t < sq.officerAt) return;
    const team = (Math.floor(t / 8) % 3) as 0 | 1 | 2;
    const mates = this.up(sq).filter((m) => m.team === team && m !== o);
    const by = mates.length ? mates[Math.floor(roll(this.seed, u.id, t, 1) * mates.length)] : null;
    const p: [number, number] = by ? [by.spot[0] - Math.sin(u.face) * 4, by.spot[1] - Math.cos(u.face) * 4] : toWorld(u, u.face, 0, -u.d / 2 + 6);
    this.go(sq, o, p, 'creep', 2.5, t + 6, undefined, 5);
    // (his walk there, and a stop by them, before he is off to the next)
    sq.officerAt = t + Math.hypot(o.spot[0] - o.x, o.spot[1] - o.y) / 2.5 + 6 + 8 * roll(this.seed, u.id, t);
  }

  // ---- Tanks --------------------------------------------------------------------------------------------------------

  /**
   * Tanks. On the road, nose to tail. Coming on, in pairs: where the block goes slowly one pair halts to cover while the
   * other drives to its next firing place; fast, all drive and a tank halts to fire now and then. In a fight each takes
   * the best firing place near its own: hull-down behind a crest where there is one, else a wood's or a house's corner;
   * after firing from the open she backs off a few metres and comes up again (by style). In woods and streets with
   * their own foot near, they keep behind the foot's line. Alone among enemy foot they close up. Shaken, they back off to
   * cover; routing, they drive for their own edge. Each tank's place is where the rules would lay her wreck (sim.ts
   * wreckOffset), so she is never far from it; knocked out, she burns where she stood (falls, wreckSpot).
   */
  // ---- Tanks with minds of their own (Drill.tankmind): its helpers stand just above tanks(), below this line ----
  /**
   * Tanks with minds of their own (Drill.tankmind; AI-3, AI-9, AI-12, HITS-6): each tank of an armoured block thinks on
   * her own clock (DR.tankmind.think), not all of them on the block's half second; takes up a new order at her own
   * moment (take: the platoon leader first, the rest after her); keeps her own place, a line abreast at a halt and a
   * wedge on the move, gap metres from her mates and her own few metres off it (mindPlace); in a slow advance goes
   * forward while her partner (the pair k 0 and 1, 2 and 3) covers her from a halt, and halts to cover him in turn; in
   * a fast one halts at her own moments, one of a pair at a time; fires her main gun from the halt once she has settled,
   * and only rarely on the move; keeps her own target, her share of the enemy's line by where she stands in hers; and
   * lays her hull to the enemy her own way while her turret lays on her target. Looks only.
   */
  private minds(sq: Squad): void {
    const u = sq.u, t = this.b.t, T = DR.tankmind;
    const tanks = this.up(sq).filter((m) => m.role === 'tank');
    if (!tanks.length) return;
    let e: LandUnit | null | undefined, behind: number | undefined;
    for (const m of tanks) {
      // (her first order too from her own moment)
      const tm = (m.tm ??= this.mindOf(sq, m, t + lerpIn(T.take[m.k === 0 ? 0 : 1], roll(this.seed, u.id, m.n, 220))));
      if ((m.went ?? 0) < 0.3) tm.still ??= t;
      else tm.still = undefined;
      if (t < tm.next) continue;
      tm.next = t + lerpIn(T.think, roll(this.seed, u.id, m.n, Math.round(t * 10), 222));
      // (a new order: hers from her own moment)
      if (tm.ph !== sq.phase) {
        tm.takeAt ??= t + lerpIn(T.take[m.k === 0 ? 0 : 1], roll(this.seed, u.id, m.n, Math.round(t * 10), 223));
        if (t >= tm.takeAt) { tm.ph = sq.phase; tm.takeAt = undefined; tm.halt = 0; tm.haltAt = undefined; tm.bnd = m.k % 2 ? 'cover' : 'go'; m.cyc = undefined; }
      } else tm.takeAt = undefined;
      // (her block going on or halting: she takes it up from her own moment, as an order; its pace else as it is)
      if (sq.speed > 0.4 !== tm.vs > 0.4) {
        tm.vsAt ??= t + lerpIn(T.take[m.k === 0 ? 0 : 1], roll(this.seed, u.id, m.n, Math.round(t * 10), 219));
        if (t >= tm.vsAt) { tm.vs = sq.speed; tm.vsAt = undefined; }
      } else { tm.vs = sq.speed; tm.vsAt = undefined; }
      // (her block's going from a slow advance to a fast one, or back: likewise from her own moment)
      const fa = sq.speed >= 3.5;
      if (tm.fa === undefined) tm.fa = fa;
      else if (fa !== tm.fa) {
        tm.faAt ??= t + lerpIn(T.take[m.k === 0 ? 0 : 1], roll(this.seed, u.id, m.n, Math.round(t * 10), 218));
        if (t >= tm.faAt) { tm.fa = fa; tm.faAt = undefined; }
      } else tm.faAt = undefined;
      if (e === undefined) e = this.threat(u);
      if (behind === undefined) {
        // With its own foot, on close ground: the foot leads, the tanks keep behind its line (as tanks).
        const b = this.b, close = CLOSE.includes(groundOf(b.field, u.x, u.y)), [fx, fy] = fwd(u.face);
        behind = Infinity;
        if (close) for (const f of b.units) if (f.side === u.side && fighting(f) && FOOT_KINDS.includes(f.kind) && b.gap(u, f) < 150) behind = Math.min(behind, (f.x - u.x) * fx + (f.y - u.y) * fy + f.d / 2 - 15);
      }
      this.mind(sq, m, tm, tanks, e, behind);
      if (m.pose === 'halt' && m.shot !== undefined && t - m.shot < 1.5) m.pose = 'fire';
    }
  }

  /** A tank's own mind as she is given her first order: she takes it up at battle time next. */
  private mindOf(sq: Squad, m: Man, next: number): NonNullable<Man['tm']> {
    return { next, ph: sq.phase, bnd: m.k % 2 ? 'cover' : 'go', halt: 0, settle: lerpIn(DR.tankmind.settle, roll(this.seed, sq.u.id, m.n, 221)), nx: 0, nCyc: 0, vs: sq.speed };
  }

  /**
   * Where a tank left behind by her block makes for: the place her own orders give her (mind, tanks). Sent to a rifleman's
   * place in the line instead, at the other end of the block, she swung about at every order till she had caught up.
   */
  private tankPlace(sq: Squad, m: Man): [number, number] {
    const u = sq.u, ph = m.tm?.ph ?? sq.phase;
    if (ph === 'column') return toWorld(u, sq.heading, 0, u.d / 2 - 10 - Math.max(0, this.up(sq).filter((x) => x.role === 'tank').indexOf(m)) * 22);
    const [a, l] = m.tm ? this.mindPlace(u, m, ph === 'deploy' || ph === 'bound' ? 'wedge' : 'line') : this.placeOf(u, u.figures0 - 1 - m.k);
    return toWorld(u, u.face, a, l);
  }

  /**
   * Her own place in her block (across, along): in a line abreast, or a wedge with the platoon leader (k 0) at its point.
   * She keeps to the same side of him in both: the fourth tank crossed the whole block behind her mates each time it
   * went from the one to the other. (The wedge is the one the rules lay their lanes through the hedges by: sim laneOn.)
   */
  private mindPlace(u: LandUnit, m: Man, form: 'line' | 'wedge'): [number, number] {
    const T = DR.tankmind, n0 = Math.max(1, u.figures0), gap = n0 > 1 ? clamp((u.w - 20) / (n0 - 1), T.gap[0], T.gap[1]) : 0;
    const ja = T.jit * (2 * roll(this.seed, u.id, m.n, 211) - 1), jl = T.jit * (2 * roll(this.seed, u.id, m.n, 212) - 1);
    // (how many places to the leader's right: from left to right 3, 1, 0, 2 in a platoon of four)
    const r = (m.k % 2 ? -1 : 1) * Math.ceil(m.k / 2);
    let a: number, l: number;
    if (form === 'line') { a = (r + Math.floor(n0 / 2) - (n0 - 1) / 2) * gap; l = u.d * 0.15; }
    else { a = r * gap * 0.75; l = u.d * 0.3 - Math.abs(r) * 14; }
    return [clamp(a + ja, -u.w * 0.45, u.w * 0.45), clamp(l + jl, -u.d * 0.4, u.d * 0.4)];
  }

  /** Her hull, standing: toward the enemy block, her own way off it (DR.tankmind.hull each way). */
  private hullTo(sq: Squad, m: Man, e: LandUnit | null): number | undefined {
    return e ? bearing(m.x, m.y, e.x, e.y) + DR.tankmind.hull * (2 * roll(this.seed, sq.u.id, m.n, 233) - 1) : undefined;
  }

  /**
   * Her own target: at a block of tanks, her share of its line by where she stands in her own (the left of hers at the
   * left of theirs), kept while it stands; at any other block, as tankAim.
   */
  private mindAim(sq: Squad, m: Man, tm: TankMind, e: LandUnit | null, tanks: Man[]): [number, number] | undefined {
    if (!e) { tm.tv = undefined; return undefined; }
    const eq = this.squads.get(e.id);
    if (e.kind !== 'arm' || !eq) return this.tankAim(sq, m, e);
    let v = tm.tv && tm.tvOn === e.id && this.stands(eq, tm.tv) ? tm.tv : undefined;
    if (!v) {
      const theirs = this.standing(eq).filter((x) => x.role === 'tank');
      if (!theirs.length) return this.aimAt(m, e);
      const u = sq.u, [rx, ry] = right(u.face), across = (x: Man): number => (x.x - u.x) * rx + (x.y - u.y) * ry;
      const mine = [...tanks].sort((p, q) => across(p) - across(q)), their = [...theirs].sort((p, q) => across(p) - across(q));
      v = their[Math.min(their.length - 1, Math.floor(((mine.indexOf(m) + 0.5) * their.length) / mine.length))];
      tm.tv = v; tm.tvOn = e.id;
    }
    // (she sees her own no more, or never did: another of theirs, or whoever she does see)
    if (!this.sees(m, [v.x, v.y])) return this.pick(m, e, [v.x, v.y]);
    return [v.x, v.y];
  }

  /** Her main gun from the halt: once she has stood still her settle time, and her last round long enough ago. */
  private mindShot(sq: Squad, m: Man, tm: TankMind, e: LandUnit | null): boolean {
    const t = this.b.t;
    if (!e || sq.u.engaged === undefined || tm.still === undefined || t - tm.still < tm.settle || t < tm.nx) return false;
    if (!this.mayFire(sq, m, e)) { tm.nx = t + 1; return false; }
    const r = roll(this.seed, sq.u.id, m.n, Math.round(t * 10), 234), B = BOOK.tank.every;
    tm.nx = t + (this.byBook && e.kind !== 'arm' ? B[0] + (B[1] - B[0]) * r : lerpIn(DR.tankmind.every, r));
    m.shot = t;
    return true;
  }

  /** One tank's think (minds): her phase's drill, as tanks() for the block, by her own clock, place and partner. */
  private mind(sq: Squad, m: Man, tm: TankMind, tanks: Man[], e: LandUnit | null, behind: number): void {
    const u = sq.u, b = this.b, t = b.t, T = DR.tankmind, N = this.nums(u), dir = this.threatDir(sq), h = sq.heading, ph = tm.ph;
    const lone = u.aloneAt !== undefined && t - u.aloneAt < 2, seed = this.seed;
    // (her own pace: her block's as she knows it, a little over or under it)
    const pace = tm.vs * (0.94 + 0.12 * roll(seed, u.id, m.n, 227)), slack = 8 * roll(seed, u.id, m.n, 241);
    if (!this.hatches) m.buttoned = lone || (e !== null && b.gap(u, e) < 120) || m.cmdDown !== undefined || b.closed(u) || undefined;
    else if (lone || (e !== null && b.gap(u, e) < DR.hatch.near[this.band(u)] * (DR.hatch.own[0] + (DR.hatch.own[1] - DR.hatch.own[0]) * roll(seed, u.id, m.n, 173)))) this.alarm(sq, m, t);
    m.coax = (this.byBook && !!e && FOOT_KINDS.includes(e.kind) && u.engaged !== undefined && b.gap(u, e) < 600) || undefined;
    m.hull = undefined;
    const fast = ph === 'deploy' || (ph === 'bound' && !!tm.fa);
    const [a, l0] = this.mindPlace(u, m, fast || ph === 'bound' ? 'wedge' : 'line'), l = Math.min(l0, behind);
    const s = toWorld(u, u.face, a, l), aim = (): [number, number] | undefined => this.mindAim(sq, m, tm, e, tanks);
    if (ph === 'flee') { m.aim = undefined; this.follow(sq, m, s, 'drive', 1.1, pace, slack); return; }
    if (ph === 'column') { m.aim = undefined; this.follow(sq, m, toWorld(u, h, 0, u.d / 2 - 10 - tanks.indexOf(m) * 22), 'drive', 1, pace, slack); return; }
    if (ph === 'fallback') { this.follow(sq, m, s, 'reverse', 1, pace, slack); m.aim = e ? [e.x, e.y] : undefined; return; }
    const mate = tanks.find((x) => x !== m && x.k === (m.k ^ 1));
    if (fast) {
      // All on: she halts a moment at her own times (one of a pair at a time, never while behind her place), and fires
      // once settled; on the move she fires only rarely.
      if (t < tm.halt) { m.spot = [m.x, m.y]; m.v = 0; m.pose = 'halt'; m.aim = aim(); m.hull = this.hullTo(sq, m, e); if (this.mindShot(sq, m, tm, e)) m.pose = 'fire'; return; }
      if (tm.cycAt === undefined || t >= tm.cycAt) {
        const c = lerpIn(T.fast.cycle, roll(seed, u.id, m.n, tm.nCyc, 224));
        tm.cycAt = t + c; tm.haltAt = t + c * roll(seed, u.id, m.n, tm.nCyc, 225); tm.nCyc++;
      }
      const [hx, hy] = fwd(h), lag = (s[0] - m.x) * hx + (s[1] - m.y) * hy;
      if (ph === 'bound' && e && b.gap(u, e) < 600 && lag < 8 && tm.haltAt !== undefined && t >= tm.haltAt && !(mate?.tm && t < mate.tm.halt)) {
        tm.haltAt = undefined; tm.halt = t + lerpIn(T.fast.halt, roll(seed, u.id, m.n, tm.nCyc, 226));
        m.spot = [m.x, m.y]; m.v = 0; m.pose = 'halt'; m.aim = aim();
        return;
      }
      this.follow(sq, m, s, 'drive', 1, pace, slack);
      m.aim = e && b.gap(u, e) < 900 ? aim() : undefined;
      if (e && u.engaged !== undefined && b.gap(u, e) < 400 && t >= tm.nx && roll(seed, u.id, m.n, Math.round(t * 10), 228) < T.onMove && this.mayFire(sq, m, e)) { m.shot = t; tm.nx = t + lerpIn(T.every, roll(seed, u.id, m.n, Math.round(t * 10), 229)); }
      return;
    }
    if (ph === 'bound') {
      // Slow going: she goes on while her partner covers her from a halt, then halts and covers him.
      const [fx, fy] = fwd(u.face), along = (x: Man): number => (x.x - u.x) * fx + (x.y - u.y) * fy, me = along(m);
      if (tm.bnd === 'go') {
        if (m.pose !== 'drive' && m.pose !== 'reverse') this.go(sq, m, toWorld(u, u.face, a, u.d * 0.4 - T.jit * roll(seed, u.id, m.n, tm.nCyc, 230)), 'drive', lerpIn(T.bound.rush, roll(seed, u.id, m.n, tm.nCyc, 231)), t + 20, dir);
        else if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 2 || t >= m.until) {
          tm.bnd = 'cover'; tm.halt = t + lerpIn(T.bound.rest, roll(seed, u.id, m.n, tm.nCyc, 232)); tm.nCyc++;
          m.v = 0; m.spot = [m.x, m.y]; m.pose = 'halt';
        }
        m.aim = e ? aim() : undefined;
        return;
      }
      m.v = 0; m.spot = [m.x, m.y]; m.aim = aim(); m.hull = this.hullTo(sq, m, e);
      m.pose = this.mindShot(sq, m, tm, e) ? 'fire' : 'halt';
      const covered = !mate || (mate.tm?.bnd === 'cover' && mate.tm.still !== undefined && t - mate.tm.still >= lerpIn(T.bound.cover, roll(seed, u.id, m.n, tm.nCyc, 235)) && (along(mate) >= me - 3 || t < mate.tm.halt));
      if (me < -u.d * 0.35 || (t >= tm.halt && covered && me < u.d * 0.2)) tm.bnd = 'go';
      return;
    }
    // Halted: in a fight, holding, shaken. Her place in the line, and in a fight her alternate posts (tanks), all to one
    // side and then the other, so her mates' spacing holds.
    const shaken = ph === 'pinned' || u.state === 'wavering';
    const posts = N.scoot > 0 && !shaken && !lone && u.engaged !== undefined;
    if (!posts && m.cyc) { m.cyc = undefined; m.post = 0; }
    const n0 = Math.max(1, u.figures0), P = Math.min(DR.tanks.post, 0.3 * (n0 > 1 ? clamp((u.w - 20) / (n0 - 1), T.gap[0], T.gap[1]) : DR.tanks.post / 0.3));
    const D = DR.tanks, [rx, ry] = right(u.face), off = [0, 1, 0, -1][(m.post ?? 0) % 4] * P;
    const want: [number, number] = shaken ? [s[0] - dir[0] * 25, s[1] - dir[1] * 25] : [s[0] + rx * off, s[1] + ry * off];
    // (her place gone on or back from her: she goes after it once it is her own few metres off, so not with her mates)
    if (Math.hypot(want[0] - m.slotAt[0], want[1] - m.slotAt[1]) > (m.cyc ? 30 : 10) + slack || (m.pose === 'drive' && t >= m.until && !m.cyc)) {
      m.cyc = undefined;
      this.go(sq, m, want, shaken ? 'reverse' : 'drive', shaken ? 1.6 + 0.8 * roll(seed, u.id, m.n, 236) : 3 + 2 * roll(seed, u.id, m.n, 236), t + 3 + 2 * roll(seed, u.id, m.n, tm.nCyc, 243), dir);
      m.aim = e ? aim() : undefined;
      return;
    }
    if (m.cyc) {
      const there = Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 2;
      m.aim = e ? aim() : undefined;
      if (!there && t < m.until) return;
      const next = m.cyc === 'back' ? this.nextPost.get(m) : undefined;
      if (next) {
        // (out of sight: she loads and moves on, and comes up somewhere else)
        if (next.from === undefined) { next.from = t + lerpIn(OWN_LINE.hide.wait, roll(seed, u.id, m.n, Math.round(t), 648)); m.v = 0; m.spot = [m.x, m.y]; m.pose = 'halt'; }
        if (t < next.from) return;
        this.nextPost.delete(m);
        m.cyc = 'up'; m.spot = next.up; m.pose = 'drive'; m.v = 3 + roll(seed, u.id, m.n, Math.round(t), 649); m.until = t + 16;
        return;
      }
      if (m.cyc === 'back') {
        m.post = (m.post ?? 0) + 1;
        const o = [0, 1, 0, -1][m.post % 4] * P, p: [number, number] = [s[0] + rx * o, s[1] + ry * o];
        m.cyc = 'over'; m.slotAt = p; m.spot = this.leash(sq, [p[0] - dir[0] * D.back, p[1] - dir[1] * D.back], -4); m.pose = 'drive'; m.v = 3 + roll(seed, u.id, m.n, m.post, 237); m.until = t + 12;
        return;
      }
      if (m.cyc === 'over') {
        const best = this.seek(sq, m, m.slotAt, dir, sq.men);
        m.cyc = 'up'; m.spot = [best.x, best.y]; m.cover = best.kind; m.pose = 'drive'; m.v = 2 + roll(seed, u.id, m.n, m.post ?? 0, 238); m.until = t + 8;
        return;
      }
      m.cyc = undefined; m.shots = 0;
      if (this.clearline) m.pose = 'halt';
    }
    if (m.pose === 'reverse' && t < m.until) return;
    if (m.pose === 'reverse') { const best = this.seek(sq, m, m.slotAt, dir, sq.men); m.spot = [best.x, best.y]; m.cover = best.kind; m.pose = 'drive'; m.v = 3; m.until = t + 4; return; }
    if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1.5) return;
    m.v = 0;
    m.hull = this.hullTo(sq, m, e);
    if (!e || (u.engaged === undefined && b.gap(u, e) > 600)) { m.pose = 'halt'; m.aim = e ? [e.x, e.y] : undefined; return; }
    m.aim = aim();
    // (nobody in sight of her own gun: after a few seconds she shifts to where there is)
    if (this.clearline && m.aim && u.engaged !== undefined && !shaken) {
      if (this.sees(m, m.aim)) this.blindAt.delete(m);
      else if (t - (this.blindAt.get(m) ?? t) < OWN_LINE.shift) this.blindAt.set(m, this.blindAt.get(m) ?? t);
      else {
        this.blindAt.set(m, t + 4 * roll(seed, u.id, m.n, Math.round(t), 646));
        const p = this.lookout(sq, m, e, dir);
        if (p) { m.cyc = 'up'; m.spot = p; m.pose = 'drive'; m.v = 2.5 + roll(seed, u.id, m.n, 647); m.until = t + 14; return; }
      }
    }
    const need = D.shots[0] + Math.floor(roll(seed, u.id, m.n, m.post ?? 0, 23) * (D.shots[1] - D.shots[0] + 1));
    if (this.clearline) {
      if (posts && (m.shots ?? 0) >= need && m.shot !== undefined && t - m.shot >= 1.5 && this.shift(sq, m, e, dir, need)) return;
    } else if (posts && (m.shots ?? 0) >= need && m.shot !== undefined && t - m.shot >= 1.5 + roll(seed, u.id, m.n, m.post ?? 0, 239) * 2) {
      m.cyc = 'back'; m.spot = this.leash(sq, [m.x - dir[0] * D.back, m.y - dir[1] * D.back], -4); m.pose = 'reverse'; m.v = 2 + roll(seed, u.id, m.n, m.post ?? 0, 240); m.until = t + 8;
      return;
    }
    if (this.mindShot(sq, m, tm, e)) { m.pose = 'fire'; m.shots = (m.shots ?? 0) + 1; }
    else m.pose = 'halt';
  }

  /** Her round's odds at a tank (Drill.tankmind; AI-10): her first at this one, or one after, by the range (DR.tankmind.duel). */
  private duelOdds(m: Man, on: number, v: Man, range: number): number {
    const D = DR.tankmind.duel, key = on * 1000 + v.k, was = this.duels.get(m), n = was && was.key === key ? was.n : 0;
    this.duels.set(m, { key, n: n + 1 });
    const r = D.range;
    let f = r[r.length - 1][1];
    for (let i = 1; i < r.length; i++) if (range <= r[i][0]) { const [x0, y0] = r[i - 1], [x1, y1] = r[i]; f = y0 + ((y1 - y0) * (range - x0)) / Math.max(1e-9, x1 - x0); break; }
    return (n ? D.after : D.first) * f;
  }

  private tanks(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, N = this.nums(u), e = this.threat(u), dir = this.threatDir(sq), ph = sq.phase, h = sq.heading;
    const tanks = this.up(sq).filter((m) => m.role === 'tank');
    const lone = u.aloneAt !== undefined && t - u.aloneAt < 2;
    const v = Math.max(1, sq.speed);
    // With its own foot, on close ground: the foot leads, the tanks keep behind its line.
    const close = CLOSE.includes(groundOf(b.field, u.x, u.y));
    const foot = b.units.filter((f) => f.side === u.side && fighting(f) && FOOT_KINDS.includes(f.kind) && b.gap(u, f) < 150);
    const [fx, fy] = fwd(u.face);
    let behind = Infinity;
    if (close && foot.length) for (const f of foot) behind = Math.min(behind, (f.x - u.x) * fx + (f.y - u.y) * fy + f.d / 2 - 15);
    tanks.forEach((m, i) => {
      // (hatches: each commander by his own nerve, alarm and hatchNow; else the block's as one, the enemy inside 120 m)
      if (!this.hatches) m.buttoned = lone || (e !== null && b.gap(u, e) < 120) || m.cmdDown !== undefined || b.closed(u) || undefined;
      else if (lone || (e !== null && b.gap(u, e) < DR.hatch.near[this.band(u)] * (DR.hatch.own[0] + (DR.hatch.own[1] - DR.hatch.own[0]) * roll(this.seed, u.id, m.n, 173)))) this.alarm(sq, m, t);
      // The drill book: her machine guns on the enemy's foot while her block fights it.
      m.coax = (this.byBook && !!e && FOOT_KINDS.includes(e.kind) && u.engaged !== undefined && b.gap(u, e) < 600) || undefined;
      const n = sq.u.figures0 - 1 - m.k;
      const [wa, wl] = this.placeOf(u, n);
      if (ph === 'flee') { m.aim = undefined; this.follow(sq, m, toWorld(u, u.face, wa, wl), 'drive', 1.1); return; }
      if (ph === 'column') { m.aim = undefined; this.follow(sq, m, toWorld(u, h, 0, u.d / 2 - 10 - i * 22), 'drive'); return; }
      let l = wl;
      if (behind < Infinity) l = Math.min(l, behind);
      const s = toWorld(u, u.face, wa, l);
      if (ph === 'fallback') {
        // Backing off, guns still on the enemy.
        this.follow(sq, m, s, 'reverse'); m.aim = e ? [e.x, e.y] : undefined; return;
      }
      if (ph === 'deploy' || (ph === 'bound' && v >= 3.5)) {
        // All on, a tank halting a moment to fire where one is in reach: for a shot (1.5 s of each 4, her own), and never
        // while she is behind her place, or she would fall far behind a block going on at 10 m a second.
        const [hx, hy] = fwd(h), lag = (s[0] - m.x) * hx + (s[1] - m.y) * hy, at = t + roll(this.seed, u.id, m.n, 41) * 4;
        const halt = ph === 'bound' && e && b.gap(u, e) < 600 && lag < 6 && at % 4 < 1.5 && roll(this.seed, u.id, m.n, Math.floor(at / 4)) < 0.25;
        if (halt) { m.spot = [m.x, m.y]; m.v = 0; m.pose = this.tankShot(sq, m, e, N) ? 'fire' : 'halt'; m.aim = this.tankAim(sq, m, e); }
        else { this.follow(sq, m, s, 'drive'); m.aim = e && b.gap(u, e) < 900 ? [e.x, e.y] : undefined; }
        return;
      }
      if (ph === 'bound') {
        // Slow going: the pairs leapfrog.
        const pair = m.k < 2 ? 0 : 1, cyc = N.tankRush + N.tankHalt, off = pair ? cyc / 2 : 0;
        const moving = (t + off + 100 * cyc) % cyc < N.tankRush;
        if (moving) {
          if ((m.pose !== 'drive' && m.pose !== 'reverse') || t >= m.until) { const [hx, hy] = fwd(h); this.go(sq, m, [s[0] + hx * v * cyc * 0.45, s[1] + hy * v * cyc * 0.45], 'drive', v * cyc / N.tankRush, t + N.tankRush, dir); }
          m.aim = e ? [e.x, e.y] : undefined;
        } else if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 2 || (m.pose !== 'drive' && m.pose !== 'reverse')) {
          m.v = 0; m.spot = [m.x, m.y]; m.pose = e && this.tankShot(sq, m, e, N) ? 'fire' : 'halt'; m.aim = this.tankAim(sq, m, e);
        }
        return;
      }
      // Halted: in a fight, holding, shaken. Her firing place near her own: hull-down where the ground gives one. In a
      // fight she fights from alternate posts (every army but a mass): a few shots from one, then out of sight backward,
      // across behind the line and up again at the next, to one side of her own place and then the other.
      const shaken = ph === 'pinned' || u.state === 'wavering';
      const posts = N.scoot > 0 && !shaken && !lone && u.engaged !== undefined;
      if (!posts && m.cyc) { m.cyc = undefined; m.post = 0; }
      const T = DR.tanks, [rx, ry] = right(u.face), off = [0, 1, 0, -1][(m.post ?? 0) % 4] * (m.k % 2 ? 1 : -1) * T.post;
      const want: [number, number] = shaken ? [s[0] - dir[0] * 25, s[1] - dir[1] * 25] : [s[0] + rx * off, s[1] + ry * off];
      if (Math.hypot(want[0] - m.slotAt[0], want[1] - m.slotAt[1]) > (m.cyc ? 30 : 10) || (m.pose === 'drive' && t >= m.until && !m.cyc)) {
        m.cyc = undefined;
        this.go(sq, m, want, shaken ? 'reverse' : 'drive', shaken ? 2 : 4, t + 4, dir);
        m.aim = e ? [e.x, e.y] : undefined;
        return;
      }
      if (m.cyc) {
        const there = Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) < 2;
        m.aim = e ? [e.x, e.y] : undefined;
        if (!there && t < m.until) return;
        if (m.cyc === 'back') {
          // Out of sight: across behind the line to the back of her next post.
          m.post = (m.post ?? 0) + 1;
          const o = [0, 1, 0, -1][m.post % 4] * (m.k % 2 ? 1 : -1) * T.post, p: [number, number] = [s[0] + rx * o, s[1] + ry * o];
          m.cyc = 'over'; m.slotAt = p; m.spot = this.leash(sq, [p[0] - dir[0] * T.back, p[1] - dir[1] * T.back], -4); m.pose = 'drive'; m.v = 3.5; m.until = t + 12;
          return;
        }
        if (m.cyc === 'over') {
          // Up to it: hull-down where the ground gives one.
          const best = this.seek(sq, m, m.slotAt, dir, sq.men);
          m.cyc = 'up'; m.spot = [best.x, best.y]; m.cover = best.kind; m.pose = 'drive'; m.v = 2.5; m.until = t + 8;
          return;
        }
        m.cyc = undefined; m.shots = 0;
      }
      if (m.pose === 'reverse' && t < m.until) return;
      if (m.pose === 'reverse') { m.spot = [m.slotAt[0], m.slotAt[1]]; const best = this.seek(sq, m, m.slotAt, dir, sq.men); m.spot = [best.x, best.y]; m.cover = best.kind; m.pose = 'drive'; m.v = 3; m.until = t + 4; return; }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1.5) return;
      m.v = 0;
      if (!e || (u.engaged === undefined && b.gap(u, e) > 600)) { m.pose = 'halt'; m.aim = e ? [e.x, e.y] : undefined; return; }
      m.aim = this.tankAim(sq, m, e);
      // Her shots from this post told, and the last of them seen go: out of sight backward, to move to her next.
      const need = T.shots[0] + Math.floor(roll(this.seed, u.id, m.n, m.post ?? 0, 23) * (T.shots[1] - T.shots[0] + 1));
      if (posts && (m.shots ?? 0) >= need && m.shot !== undefined && t - m.shot >= 1.5) {
        m.cyc = 'back'; m.spot = this.leash(sq, [m.x - dir[0] * T.back, m.y - dir[1] * T.back], -4); m.pose = 'reverse'; m.v = 2.5; m.until = t + 8;
        return;
      }
      if (u.engaged !== undefined && this.tankShot(sq, m, e, N)) { m.pose = 'fire'; m.shots = (m.shots ?? 0) + 1; }
      else m.pose = 'halt';
    });
    // A tank that has just fired shows it a moment (the 3D plays the round by its stamp).
    for (const m of tanks) if (m.pose === 'halt' && m.shot !== undefined && t - m.shot < 1.5) m.pose = 'fire';
  }

  /**
   * Whether this tank fires now (each about every 6 to 10 s while her block fights; the drill book: at foot, a round
   * every BOOK.tank.every seconds at a weapon, her machine guns doing the rest).
   */
  private tankShot(sq: Squad, m: Man, e: LandUnit | null, N: Nums): boolean {
    if (!e || sq.u.engaged === undefined) return false;
    const r = roll(this.seed, sq.u.id, m.n, 31), T = BOOK.tank.every;
    const t = this.b.t, every = this.byBook && e.kind !== 'arm' ? T[0] + (T[1] - T[0]) * r : 6 + 4 * r;
    if (m.shot !== undefined && t - m.shot < every) return false;
    if (!this.mayFire(sq, m, e)) return false;
    m.shot = t;
    void N;
    return true;
  }

  // ---- Guns ---------------------------------------------------------------------------------------------------------

  /**
   * A battery. Moving, its guns are towed behind its tractor in column. Standing, they unlimber in a line behind the
   * block's middle, each in the best place near its own: behind a crest (firing over it at what it cannot see) or a
   * wood's edge. They fire by the style's drill: together, as fast as each can, or one after another down the line;
   * over open sights when the enemy is close or its tanks are near. Shelled, the crews go down a moment. A spotter goes
   * up with the friendly foot nearest the target while the guns fire far.
   *
   * An anti-tank battery (release 2, LAND.atguns) stands in cover that looks out on the ground before it, its tractors
   * further back, and fires over open sights only, each gun as fast as its crew can. A gun whose crew is dead is silent.
   */
  private guns(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, N = this.nums(u), dir = this.threatDir(sq), h = sq.heading;
    const e = this.stillIn(u.aim !== undefined ? b.unit(u.aim) ?? null : u.engaged !== undefined ? b.unit(u.engaged) ?? null : null, u);
    const atg = u.team === 'atg';
    const guns = this.up(sq).filter((m) => m.role === 'gun'), tractor = sq.veh[0];
    // Drawn as sections, each gun has her own tractor (her crew aboard it: pairs), just ahead of her.
    const own = sq.tier >= 1 && sq.veh.length > 1;
    if (sq.phase === 'limbered' || sq.phase === 'flee' || sq.phase === 'fallback') {
      sq.gunsAt = undefined;
      guns.forEach((g, i) => { g.aim = undefined; this.follow(sq, g, toWorld(u, h, 0, -10 - i * (own ? 26 : 18)), 'towed'); if (g.v === 0) g.pose = 'towed'; });
      if (own) guns.forEach((g) => { if (g.ml) return; const v = this.lorryOf(sq, g); this.follow(sq, v, toWorld(g, g.face, 0, 7), 'drive'); });
      else if (tractor) { this.follow(sq, tractor, toWorld(u, h, 0, 8), 'drive'); }
      this.spotter(sq, null, false); // the pair stays where it is, watching, till the guns fire again
      return;
    }
    sq.veh.forEach((tr, i) => {
      if (!own && i > 0) return;
      const s = toWorld(u, u.face, own ? (i - (sq.veh.length - 1) / 2) * 16 : 0, -u.d / 2 - (atg ? DR.teams.atg.back : 50));
      if (Math.hypot(s[0] - tr.slotAt[0], s[1] - tr.slotAt[1]) > 20) { tr.spot = this.stand(sq, tr, s); tr.slotAt = s; tr.pose = 'drive'; tr.v = 4; } else if (Math.hypot(tr.x - tr.spot[0], tr.y - tr.spot[1]) < 2) { tr.pose = 'parked'; tr.v = 0; }
    });
    const firing = u.engaged !== undefined && !!e;
    const direct = !!e && (atg || b.gap(u, e) < LAND.guns.closeAt || (e.kind === 'arm' && b.gap(u, e) < 800));
    const hit = t - sq.shelledAt < DR.pin.shelled || sq.harm > DR.pin.harm;
    // The salvo clock; the drill book: over the crest, its spotter's mission (ranging, the bracket, fire for effect).
    let fireNow: (g: Man, i: number) => boolean = () => false;
    const ranging = this.byBook && firing && !direct && e ? this.mission(sq, guns, e, 1, N) : undefined;
    if (this.byBook && firing && !direct) fireNow = (g) => g.due !== undefined && t >= g.due;
    else if (atg && firing) {
      const every = N.gunEvery * DR.teams.atg.every;
      fireNow = (g) => t - (g.shot ?? sq.since) >= every * (0.7 + 0.6 * roll(this.seed, u.id, g.n, Math.floor((g.shot ?? 0) * 10), 83));
    } else if (firing && t >= sq.salvoAt) {
      if (N.salvo === 'battery') { sq.salvoAt = t + N.gunEvery; fireNow = () => true; }
      else if (N.salvo === 'ripple') { const i0 = sq.ripple % Math.max(1, guns.length); sq.ripple++; sq.salvoAt = t + N.gunEvery / Math.max(1, guns.length); fireNow = (_g, i) => i === i0; }
      else { sq.salvoAt = t + 0.5; fireNow = (g) => g.shot === undefined || t - g.shot >= N.gunEvery * (0.7 + 0.3 * roll(this.seed, u.id, g.n, Math.floor(t / 10))); }
    }
    const G = GUN_LANE, now = sq.gunsAt;
    const set = now && Math.hypot(u.x - now.x, u.y - now.y) <= G.moved && Math.abs(wrap(u.face - now.face)) <= G.wheel ? now : (sq.gunsAt = { x: u.x, y: u.y, face: u.face });
    guns.forEach((g, i) => {
      const [a, l] = this.slot(sq, g, 'line');
      const s = toWorld(set, set.face, a, l);
      if (Math.hypot(s[0] - g.slotAt[0], s[1] - g.slotAt[1]) > 12) { this.go(sq, g, s, 'towed', 3, t + 4, dir); g.spot = this.openLane(sq, g, g.spot); g.aim = undefined; return; }
      if (Math.hypot(g.x - g.spot[0], g.y - g.spot[1]) > 1.5) return;
      g.v = 0;
      if (atg && !this.manned(sq, g)) { g.pose = 'deployed'; g.aim = undefined; g.hidden = undefined; return; } // (nobody left to serve it)
      g.hidden = hit && roll(this.seed, u.id, g.n, Math.floor(t)) < 0.5 ? true : undefined; // the crew down a moment
      if (firing && fireNow(g, i) && !g.hidden && (!atg || !e || this.mayFire(sq, g, e))) { g.shot = t; g.pose = 'fire'; g.due = undefined; }
      else if (g.pose !== 'fire' || (g.shot !== undefined && t - g.shot > 2.5)) g.pose = 'deployed';
      g.aim = !e ? undefined : ranging?.[0] === g ? ranging[1] : this.liftAim(sq, g, e, 'gun');
      if (this.clearline && atg && e) g.aim = this.aimAt(g, e);
      g.buttoned = direct || undefined; // over open sights
      // (a house in her new line of fire: pushed clear of it)
      if (firing && g.aim && this.houses && g.pose === 'deployed' && t - (g.shoved ?? -G.again) >= G.again) {
        const d = Math.hypot(g.aim[0] - g.x, g.aim[1] - g.y) || 1, ux = (g.aim[0] - g.x) / d, uy = (g.aim[1] - g.y) / d, on = Math.min(d - 5, G.long);
        if (on > 5 && this.houses.meets(g.x, g.y, g.x + ux * on, g.y + uy * on, 0.5)) {
          const p = this.openLane(sq, g, [g.x, g.y], [ux, uy]);
          g.shoved = t;
          if (Math.hypot(p[0] - g.x, p[1] - g.y) > 1.5) { g.spot = p; g.pose = 'towed'; g.v = 3; g.until = t + 4; }
        }
      }
    });
    this.spotter(sq, e, !atg && firing && !!e && b.gap(u, e) > DR.ranges.fo);
  }

  /** An anti-tank gun has someone of its crew on his feet (its crew drawn at all: drawn as sections). */
  private manned(sq: Squad, g: Man): boolean {
    return !g.hasSec || sq.men.some((m) => m.j !== undefined && m.fell === undefined && m.doom === undefined && (m.sec ?? m.k) === g.k);
  }

  /**
   * A support team (release 2; Brian, 21 November 2026, 03:49Z: "attack from the back of the battle"): a machine-gun
   * team's guns on their tripods or a mortar team's tubes, each with its crew, carried by hand (no tractor). On the move
   * the crews carry them in file behind the block's middle; standing, they set up in a line, each in the best place near
   * its own. The machine guns fire on whatever their block fights, each gun its own long bursts (Drill.fire); the mortars
   * fire by the style's drill as a battery does, faster than field guns, always over the crest, and send a spotter up
   * with the foot when they fire far. Shelled, the crews go down a moment.
   */
  private teams(sq: Squad): void {
    // (support teams at work: each weapon with its crew, in its own time)
    if (this.teamwork) { this.atWork(sq); return; }
    const u = sq.u, b = this.b, t = b.t, N = this.nums(u), dir = this.threatDir(sq), h = sq.heading, T = DR.teams, mg = u.team === 'mg';
    const e = this.stillIn(u.aim !== undefined ? b.unit(u.aim) ?? null : u.engaged !== undefined ? b.unit(u.engaged) ?? null : null, u);
    const crews = this.up(sq).filter((m) => CREWED.has(m.role));
    if (sq.phase === 'limbered' || sq.phase === 'flee' || sq.phase === 'fallback') {
      crews.forEach((g, i) => { g.aim = undefined; g.hidden = undefined; this.follow(sq, g, toWorld(u, h, i % 2 ? 1.5 : -1.5, -4 - i * T.file), sq.phase === 'flee' ? 'flee' : 'walk'); });
      this.spotter(sq, null, false); // a mortar team's pair stays where it is, watching, till the tubes fire again
      return;
    }
    const firing = u.engaged !== undefined && !!e;
    const hit = t - sq.shelledAt < DR.pin.shelled || sq.harm > DR.pin.harm;
    // The mortars' salvo clock: a battery's, at the mortar's quicker rate.
    let fireNow: (g: Man, i: number) => boolean = () => false;
    const ranging = this.byBook && !mg && firing && e ? this.mission(sq, crews, e, BOOK.mission.mortar, N) : undefined;
    if (this.byBook && !mg && firing) fireNow = (g) => g.due !== undefined && t >= g.due;
    else if (!mg && firing && t >= sq.salvoAt) {
      const every = N.gunEvery * T.mortar.every;
      if (N.salvo === 'battery') { sq.salvoAt = t + every; fireNow = () => true; }
      else if (N.salvo === 'ripple') { const i0 = sq.ripple % Math.max(1, crews.length); sq.ripple++; sq.salvoAt = t + every / Math.max(1, crews.length); fireNow = (_g, i) => i === i0; }
      else { sq.salvoAt = t + 0.5; fireNow = (g) => g.shot === undefined || t - g.shot >= every * (0.7 + 0.3 * roll(this.seed, u.id, g.n, Math.floor(t / 10))); }
    }
    crews.forEach((g, i) => {
      const [a, l] = this.slot(sq, g, 'line');
      const s = toWorld(u, u.face, a, l);
      if (Math.hypot(s[0] - g.slotAt[0], s[1] - g.slotAt[1]) > 12) { this.go(sq, g, s, 'run', T.pace, t + 4, dir); g.aim = undefined; return; }
      if (Math.hypot(g.x - g.spot[0], g.y - g.spot[1]) > 1.5) return;
      g.v = 0;
      g.hidden = hit && roll(this.seed, u.id, g.n, Math.floor(t)) < 0.5 ? true : undefined; // the crew down a moment
      if (mg) g.pose = firing && !g.hidden ? 'fire' : 'deployed';
      else if (firing && fireNow(g, i) && !g.hidden) { g.shot = t; g.pose = 'fire'; g.due = undefined; }
      else if (g.pose !== 'fire' || (g.shot !== undefined && t - g.shot > 2.5)) g.pose = 'deployed';
      g.aim = !e ? undefined : ranging?.[0] === g ? ranging[1] : this.liftAim(sq, g, e, mg ? 'mg' : 'mortar');
    });
    this.spotter(sq, e, !mg && firing && !!e && b.gap(u, e) > DR.ranges.fo);
  }

  // ---- Support teams at work (release 2, Drill.teamwork) --------------------------------------------------------------

  /**
   * Support teams at work (Drill.teamwork; DR.teamwork). Each weapon of a machine-gun or mortar team works with its crew.
   * Standing, each is set up at a place of its own near its place in the line, a machine gun where it sees the enemy from
   * cover (a bank, a wood's or the houses' edge, higher ground), a mortar behind a rise under open sky; its crew reach it
   * and set it up in their own time, and it opens fire in its own moment. A machine gun fires in spells, each gun its own,
   * one keeping on while another pauses to re-lay, changes its barrel or lets it cool; each sweeps its own share of the
   * target, the shares crossing, faster as its own foot go in, pulled over to the target's far side as they close and
   * lifted beyond it as they reach it (mgFire). A mortar's tubes fire their mission (ranging, the bracket, the salvos), each
   * as its bomb goes down, lifting into the depth as its own foot close. Under fire one weapon at a time goes to another
   * place while the others fire on (displace). Ordered on, each is picked up in its own moment, a machine gun firing on to
   * cover the rest; in a rout they snatch them up and run (carry). Each of its crew at his own part: crewMan.
   */
  private atWork(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, f = b.field, C = DR.teamwork, mg = u.team === 'mg';
    const e = this.aimOf(u), n = u.engaged !== undefined ? b.unit(u.engaged) : undefined;
    const tw = (sq.tw ??= { guns: new Map<Man, Work>(), runs: 0 });
    const guns = this.up(sq).filter((m) => CREWED.has(m.role));
    for (const g of guns) if (!tw.guns.has(g)) tw.guns.set(g, this.work(sq, g));
    const firing = !!n && live(n) && !!e;
    if (sq.phase === 'limbered' || sq.phase === 'flee' || sq.phase === 'fallback') {
      this.carry(sq, guns, tw, e, firing);
      this.spotter(sq, null, false); // a mortar team's pair stays where it is, watching, till the tubes fire again
      return;
    }
    tw.go = undefined;
    const dir = this.threatDir(sq), N = this.nums(u);
    const W = (g: Man): Work => tw.guns.get(g)!;
    const seats = (g: Man): [number, number][] => guns.filter((o) => o !== g && W(o).at).map((o) => W(o).at!);
    // Its place: chosen afresh where its place in the line has moved (the block came on, or swung its line), one set up
    // going in its own moment; then its crew carry it there.
    for (const g of guns) {
      const w = W(g);
      w.pack = undefined; w.pick = undefined;
      const [a, l] = this.slot(sq, g, 'line'), s = toWorld(u, u.face, a, l);
      const moved = !w.slot || Math.hypot(s[0] - w.slot[0], s[1] - w.slot[1]) > 12;
      // (a place its block has left so far behind that the block's ring draws its crew away from it is given up at once)
      const lost = !!w.at && this.leash(sq, w.at) !== w.at;
      if (w.at && !moved && !lost) continue;
      // (its line swung by an order to move or to fall back, about to go: a gun set up stays till the team goes)
      if (w.at && !lost && w.set <= t && (u.order?.kind === 'move' || u.order?.kind === 'withdraw')) continue;
      if (w.at && !lost && w.set <= t) {
        // (still within reach of its new place in the line, it stays where it is set up; out of reach, it goes in its own
        // moment, and only while none other of the team is on its way or setting up)
        if (Math.hypot(w.at[0] - s[0], w.at[1] - s[1]) <= C.site.reach) { w.slot = s; w.resite = undefined; continue; }
        if (w.resite === undefined) w.resite = t + C.resite * roll(this.seed, u.id, g.n, Math.floor(t), 241);
        if (t < w.resite || guns.some((o) => o !== g && W(o).at && W(o).set > t)) continue;
      }
      w.resite = undefined; w.slot = s;
      const seat = this.siteOf(sq, g, s, dir, seats(g)) ?? s, here: [number, number] = [g.x, g.y];
      // (a place within a few metres of where he stands is where he stands: he never picks the gun up for a hop)
      const stay = g.x >= 3 && g.x <= f.w - 3 && g.y >= 3 && g.y <= f.h - 3 && Math.hypot(seat[0] - g.x, seat[1] - g.y) < C.site.hop && !MOVING.has(g.pose) && !seats(g).some((q) => Math.hypot(q[0] - g.x, q[1] - g.y) < C.site.apart);
      if (stay && w.at && w.set <= t) { w.at = here; continue; }
      w.at = stay ? here : seat;
      w.set = Infinity; w.shift = undefined; w.run = undefined;
    }
    // Which are set up at their places, in a spell of fire (no barrel change), and with their gunners up.
    const ready = (g: Man): boolean => { const w = W(g); return !!w.at && w.set <= t && !w.shift && Math.hypot(g.x - w.at[0], g.y - w.at[1]) <= 1.5; };
    const inSpell = (g: Man): boolean => { const w = W(g); return ready(g) && w.on && !(w.cool !== undefined && t < w.cool) && w.jam === undefined && w.ammo >= (mg ? 0.5 : 1); };
    const down = new Map<Man, boolean>();
    for (const g of guns) down.set(g, ready(g) && this.crewDown(sq, g, mg && inSpell(g)));
    const talking = (g: Man): boolean => inSpell(g) && !down.get(g);
    // The machine guns in their order across the team's front as they face the enemy (their shares cross: mgFire).
    const f0 = e ? bearing(u.x, u.y, e.x, e.y) : Math.atan2(dir[0], dir[1]), [rx, ry] = right(f0);
    const order = [...guns].sort((p, q) => (p.x - u.x) * rx + (p.y - u.y) * ry - ((q.x - u.x) * rx + (q.y - u.y) * ry) || p.k - q.k);
    const near = e ? this.friendsAt(u, e) : null;
    // The enemy's foot coming on at the own line: the team's final protective fire (DR.teamwork.fpl).
    const fpl = this.finalLine(sq, tw, e, firing);
    // A mortar team's mission at its target (ranging, the bracket, the salvos), the drill book or not (none while it
    // fires its final protective fire, each tube at its own quick time).
    const up = guns.filter((g) => ready(g) && !down.get(g));
    const ranging = !mg && firing && e && !fpl ? this.mission(sq, up, e, BOOK.mission.mortar, N) : undefined;
    for (const g of guns) {
      const w = W(g), at = w.at!;
      g.hidden = undefined;
      if (Math.hypot(g.x - at[0], g.y - at[1]) > 1.5) {
        // On the way to its place, carried at a run (a new place is never a hop: siteOf).
        if (g.v === 0 || Math.hypot(g.spot[0] - at[0], g.spot[1] - at[1]) > 0.5) { g.spot = at; g.slotAt = w.slot ?? at; g.pose = 'run'; g.v = DR.teams.pace; g.until = t + 4; }
        g.aim = undefined; g.lay = undefined; g.rapid = undefined;
        continue;
      }
      // There: set up in its own time (its gunner kneeling by it meanwhile); it opens fire in its own moment after.
      g.v = 0;
      if (w.set === Infinity) {
        const S = mg ? C.setup.mg : C.setup.mortar;
        w.set = t + (S[0] + (S[1] - S[0]) * roll(this.seed, u.id, g.n, w.moves, 242)) * (w.shift ? C.move.setup : 1);
        w.shift = undefined; w.from = w.set; w.on = false;
        w.spell = w.set + C.open[0] + (C.open[1] - C.open[0]) * roll(this.seed, u.id, g.n, w.moves, 243);
      }
      const lay = e ? bearing(g.x, g.y, e.x, e.y) : Math.atan2(dir[0], dir[1]);
      if (t < w.set) { g.pose = 'wait'; g.aim = undefined; g.lay = lay; g.rapid = undefined; continue; }
      if (mg) this.mgFire(sq, g, w, e, firing, !!down.get(g), order, near, guns, talking, lay, fpl);
      else {
        // A mortar: its bomb goes as its time in the mission comes (its gunner on the tube, its number two at the muzzle);
        // in final protective fire, each tube at its own quick time on the enemy's way in. A bomb that misfires: its
        // crew lie by the tube a while in case it goes, then clear it (DR.teamwork.misfire). None with no bombs left.
        const F = C.fpl, M = C.misfire;
        if (w.mis && t >= w.mis[1]) w.mis = undefined;
        if (fpl && firing && e && g.due === undefined && !w.mis && w.ammo >= 1) g.due = (g.shot ?? t) + F.bombs[0] + (F.bombs[1] - F.bombs[0]) * roll(this.seed, u.id, g.n, w.burnt, 294);
        const due = firing && !!e && !w.mis && g.due !== undefined && t >= g.due && up.includes(g) && w.ammo >= 1;
        // (in its final protective fire, where this bomb falls: none just now where it would fall among its own)
        const fa = due && fpl ? this.fpfAim(sq, g, fpl) : null;
        if (w.mis) { g.pose = t < w.mis[0] ? 'hide' : 'wait'; g.due = undefined; }
        else if (due && fa && !fa.aim) g.due = t + 1; // (it holds that bomb a moment)
        else if (due && e) {
          g.due = undefined; w.burnt++; w.ammo--;
          if (roll(this.seed, u.id, g.n, w.burnt, 295) < M.p) {
            const a = M.wait[0] + (M.wait[1] - M.wait[0]) * roll(this.seed, u.id, g.n, w.burnt, 441);
            w.mis = [t + a, t + a + M.clear[0] + (M.clear[1] - M.clear[0]) * roll(this.seed, u.id, g.n, w.burnt, 442)];
            g.pose = 'hide';
          } else {
            g.shot = t; g.pose = 'fire';
            g.aim = fa?.aim ?? (ranging?.[0] === g ? ranging[1] : this.bombAim(sq, g, e, near));
          }
        } else if (g.pose !== 'fire' || g.shot === undefined || t - g.shot > C.drop) {
          // between bombs on the tube, now and then up on his knees checking his aiming posts (a spell of his own)
          const P = C.posts, every = P.every[0] + (P.every[1] - P.every[0]) * roll(this.seed, u.id, g.n, 287), at2 = t + every * roll(this.seed, u.id, g.n, 288);
          const win = Math.floor(at2 / every), len = P.for[0] + (P.for[1] - P.for[0]) * roll(this.seed, u.id, g.n, win, 289), on = firing && at2 - win * every < len;
          // (begun only with no bomb due before it is over; begun, held its own length)
          if (on && w.posts !== win && (g.due === undefined || g.due - t > len)) w.posts = win;
          g.pose = on && w.posts === win ? 'wait' : 'deployed';
        }
        if (!firing) g.aim = undefined;
        // (in its final protective fire, the tube laid on the middle of its band)
        const band = fpl && firing && e ? this.fpfAim(sq, g, fpl, false) : null;
        g.lay = band ? bearing(g.x, g.y, band.mid[0], band.mid[1]) : lay;
      }
      // Under fire, after a spell at one place, it goes to another: one weapon of the team at a time, while another fires.
      this.displace(sq, g, w, guns, dir, seats(g), talking, firing);
      // Its ammunition: running down, a bearer brings more up, each in turn (DR.teamwork.supply).
      if (w.run && (w.run.m.fell !== undefined || !w.run.m.pr || w.run.m.cj !== 'ammo')) w.run = undefined;
      if (!w.run && !w.shift && w.ammo < (mg ? C.supply.mg.call : C.supply.mortar.call)) {
        const bearers = sq.men.filter((m) => m.cj === 'ammo' && m.pr && this.stands(sq, m) && this.leadOf(sq, m) === g);
        if (bearers.length) w.run = { m: bearers[tw.runs++ % bearers.length], stage: 'fetch', t1: t + 30 };
      }
    }
    this.spotter(sq, e, !mg && firing && !!e && b.gap(u, e) > DR.ranges.fo);
  }

  /** A team's weapon's work as it is first seen (atWork): set up where it stands if its team stands, its own dice drawn. */
  private work(sq: Squad, g: Man): Work {
    const u = sq.u, t = this.b.t, C = DR.teamwork, r = (i: number): number => roll(this.seed, u.id, g.n, i);
    const lerp = (p: [number, number] | number[], x: number): number => p[0] + (p[1] - p[0]) * x;
    const B = C.barrel.quick.includes(this.armyKey(u.nat)) ? C.barrel.change : C.barrel.cool;
    // (drawn up where the battle opens, or standing where it is: set up there)
    const still = sq.phase !== 'flee' && g.v === 0 && !MOVING.has(g.pose);
    const [a, l] = this.slot(sq, g, 'line');
    return {
      at: still ? [g.x, g.y] : undefined, slot: still ? toWorld(u, u.face, a, l) : undefined, set: still ? t : Infinity,
      per: lerp(C.sweep.every, r(260)), ph: r(261), on: false, spell: t + lerp(C.open, r(262)), hot: 0, limit: lerp(B, r(263)),
      from: t, stay: lerp(C.move.after, r(264)), most: lerp(C.move.most, r(265)), moves: 0,
      ammo: lerp(g.role === 'hmg' ? C.supply.mg.start : C.supply.mortar.start, r(266)), burnt: 0, jamAt: lerp(C.jam.every, r(443)),
    };
  }

  /** The army whose drawn weapons a block's are (DR.teamwork.seat.right): its nation's (the Commonwealth's Britain's), letters only. */
  private armyKey(nat: string): string { return this.armyOf(nat).replace(/[^A-Za-z].*$/, ''); }

  /** The friendly foot block nearest block e within the teams' lift reach (DR.teamwork.lift), and how far it is from it. */
  private friendsAt(u: LandUnit, e: LandUnit): { u: LandUnit; gap: number } | null {
    const L = DR.teamwork.lift;
    let best: LandUnit | null = null, gap = Math.max(L.rapid, L.mortar);
    for (const f of this.b.units) if (f.side === u.side && fighting(f) && FOOT_KINDS.includes(f.kind)) { const d = this.b.gap(f, e); if (d < gap) { gap = d; best = f; } }
    return best ? { u: best, gap } : null;
  }

  /**
   * A team's final protective fire (atWork; DR.teamwork.fpl): its target an enemy foot block coming on at the own line,
   * within fpl.within of the own foot block nearest it (or of the team itself) and closing on it at fpl.closing metres a
   * second or more over fpl.every seconds; it lasts fpl.hold seconds from the last time it was seen coming on, and ends
   * with the team's fire. The enemy block and the own one it comes at, or none.
   */
  private finalLine(sq: Squad, tw: TeamWork, e: LandUnit | null, firing: boolean): TeamWork['fpl'] {
    const u = sq.u, b = this.b, t = b.t, F = DR.teamwork.fpl;
    const ow = tw.fpl ? b.unit(tw.fpl.own) : undefined;
    if (tw.fpl && (t > tw.fpl.until || !firing || tw.fpl.on !== e?.id || !ow || !fighting(ow))) tw.fpl = undefined;
    if (!firing || !e || !FOOT_KINDS.includes(e.kind) || !fighting(e)) { tw.ep = undefined; tw.fpl = undefined; return tw.fpl; }
    let own: LandUnit = u, gap = b.gap(u, e);
    for (const f of b.units) if (f.side === u.side && f !== u && !f.team && fighting(f) && FOOT_KINDS.includes(f.kind)) { const d = b.gap(f, e); if (d < gap) { gap = d; own = f; } }
    if (gap > F.within) { tw.ep = undefined; return tw.fpl; }
    const ep = tw.ep;
    if (!ep || ep.id !== e.id) { tw.ep = { id: e.id, x: e.x, y: e.y, t }; return tw.fpl; }
    if (t - ep.t < F.every) return tw.fpl;
    const dx = own.x - e.x, dy = own.y - e.y, dl = Math.hypot(dx, dy) || 1, v = ((e.x - ep.x) * dx + (e.y - ep.y) * dy) / dl / (t - ep.t);
    tw.ep = { id: e.id, x: e.x, y: e.y, t };
    if (v >= F.closing) tw.fpl = { until: t + F.hold, on: e.id, own: own.id };
    return tw.fpl;
  }

  /**
   * A team's mortar in its final protective fire (atWork; DR.teamwork.fpl): the band its bombs fall in, on the enemy's
   * way in between the own block's edge and the enemy's, measured along the line between them with each block's own
   * extent that way (fpl.fpf metres out from the own edge, never nearer it than one and a half times the bombs' spread,
   * never more than fpl.reach short of the enemy's near edge), as wide as the narrower of the two fronts across it; the
   * middle of the band (the tube lies on it) and, drawing a bomb, where it falls: within the tube's arc of its facing
   * (sweep.arc), no further than fpl.reach from the enemy's box, and never on or within fpl.clear metres of any block of
   * its own side (a few tries; else no fall: the tube holds that bomb, as it does till it is laid on its band). None
   * where the enemy is too near the own line for
   * a band between (the bombs go on the enemy itself: bombAim).
   */
  private fpfAim(sq: Squad, g: Man, fl: NonNullable<TeamWork['fpl']>, draw = true): { mid: [number, number]; aim?: [number, number] } | null {
    const b = this.b, u = sq.u, F = DR.teamwork.fpl, own = b.unit(fl.own), e = b.unit(fl.on), f = b.field;
    if (!own || !e) return null;
    const vx = e.x - own.x, vy = e.y - own.y, D = Math.hypot(vx, vy) || 1, ux = vx / D, uy = vy / D, px = uy, py = -ux;
    const oe = reachOf(own, ux, uy), G = Math.max(0, D - oe - reachOf(e, -ux, -uy));
    const R = DR.rounds.indirect.mortar, sig = R[0] + R[1] * Math.hypot(g.x - own.x, g.y - own.y);
    const lo = Math.max(F.fpf[0], 1.5 * sig, G - F.reach), hi = Math.min(F.fpf[1], G);
    if (hi < lo) return null;
    const half = Math.max(5, Math.min(spanOf(own, px, py), spanOf(e, px, py)));
    const at = (out: number, across: number): [number, number] => [clamp(own.x + ux * (oe + out) + px * across, 1, f.w - 1), clamp(own.y + uy * (oe + out) + py * across, 1, f.h - 1)];
    const mid = at((lo + hi) / 2, 0);
    // (a bomb only once the tube is laid on its band)
    if (!draw || Math.abs(wrap(bearing(g.x, g.y, mid[0], mid[1]) - g.face)) > DR.teamwork.sweep.arc) return { mid };
    for (let k = 0; k < 4; k++) {
      let [x, y] = at(lo + (hi - lo) * roll(this.seed, u.id, g.n, b.t * 10, k, 445), (roll(this.seed, u.id, g.n, b.t * 10, k, 446) - 0.5) * 2 * half);
      // (no further from the enemy's box than its reach, wherever along its front)
      const [nx, ny] = nearIn(e, x, y), dn = Math.hypot(x - nx, y - ny);
      if (dn > F.reach) { x = nx + ((x - nx) * F.reach) / dn; y = ny + ((y - ny) * F.reach) / dn; }
      // (within the tube's arc of where it faces: turned in to it, the same way out)
      const r = Math.hypot(x - g.x, y - g.y), off = wrap(bearing(g.x, g.y, x, y) - g.face), A = DR.teamwork.sweep.arc;
      if (Math.abs(off) > A) { const [fx, fy] = fwd(g.face + Math.sign(off) * A); x = clamp(g.x + fx * r, 1, f.w - 1); y = clamp(g.y + fy * r, 1, f.h - 1); }
      if (!b.units.some((o) => o.side === u.side && live(o) && inBox(o, x, y, F.clear))) return { mid, aim: [x, y] };
    }
    return { mid };
  }

  /**
   * A team's machine gun set up, this think (atWork): its spells of fire and pauses, one gun keeping on while another
   * pauses; a new target taken up in its own moment; its barrel changed (the MG 34 and 42, its gunner up on his knees to
   * help) or let cool (the other air-cooled guns; the Vickers and the Maxim never), never two of the team's at once; its
   * sweep over its own share of the target, and its gunner's lay on the middle of it.
   */
  private mgFire(sq: Squad, g: Man, w: Work, e: LandUnit | null, firing: boolean, down: boolean, order: Man[], near: { u: LandUnit; gap: number } | null, guns: Man[], talking: (g: Man) => boolean, lay: number, fpl?: TeamWork['fpl']): void {
    const u = sq.u, t = this.b.t, C = DR.teamwork, army = this.armyKey(u.nat), quick = C.barrel.quick.includes(army);
    if (!firing || !e) { w.on = false; w.spell = Math.max(w.spell, t + C.open[0]); g.pose = 'deployed'; g.aim = undefined; g.lay = lay; g.rapid = undefined; g.short = undefined; return; }
    // (its final protective fire, where the enemy coming on at the own line is its target: DR.teamwork.fpl)
    const S = C.supply.mg, final = fpl?.on === e.id ? fpl : undefined;
    const rapid = (!!near && near.gap < C.lift.rapid) || !!final;
    // A new target: each gun laid on it in its own moment.
    if (w.tgt !== e.id) {
      if (w.tgt !== undefined) { w.on = false; w.spell = t + C.switch[0] + (C.switch[1] - C.switch[0]) * roll(this.seed, u.id, g.n, e.id, 245); }
      w.tgt = e.id;
    }
    // Its barrel: changed, or let cool; never two guns of the team at once.
    if (w.cool !== undefined && t >= w.cool) { w.cool = undefined; w.hot = 0; const B = quick ? C.barrel.change : C.barrel.cool; w.limit = B[0] + (B[1] - B[0]) * roll(this.seed, u.id, g.n, Math.floor(t), 263); }
    if (w.cool === undefined && w.jam === undefined && w.hot >= w.limit && !C.barrel.water.includes(army) && !guns.some((o) => o !== g && sq.tw!.guns.get(o)!.cool !== undefined)) {
      const B = quick ? C.barrel.change : C.barrel.cool;
      w.cool = t + B[2] + (B[3] - B[2]) * roll(this.seed, u.id, g.n, Math.floor(t), 246); w.on = false; w.spell = w.cool;
    }
    const cooling = w.cool !== undefined && t < w.cool;
    // A stoppage: after its own seconds of fire it jams, and its gunner and number two clear it (DR.teamwork.jam).
    if (w.jam === undefined && w.burnt >= w.jamAt) { w.jam = t + C.jam.for[0] + (C.jam.for[1] - C.jam.for[0]) * roll(this.seed, u.id, g.n, Math.floor(w.burnt), 298); w.on = false; w.spell = w.jam; }
    if (w.jam !== undefined && t >= w.jam) { w.jam = undefined; w.jamAt = w.burnt + C.jam.every[0] + (C.jam.every[1] - C.jam.every[0]) * roll(this.seed, u.id, g.n, Math.floor(w.burnt), 297); }
    // Its ammunition: short, sparse bursts far apart; none, silent till its bearer comes (DR.teamwork.supply).
    const jammed = w.jam !== undefined, low = w.ammo < S.low, out = w.ammo < 0.5;
    // Its spells: firing, then a pause to re-lay; the last gun firing keeps on rather than the team fall silent at once.
    if (t >= w.spell && !cooling && !jammed) {
      const r = roll(this.seed, u.id, g.n, Math.floor(t * 2), 247), P = C.spell;
      const [a0, a1] = low ? P.lowOn : final ? P.finalOn : rapid ? P.rapidOn : P.on, [b0, b1] = low ? P.lowOff : final ? P.finalOff : rapid ? P.rapidOff : P.off;
      if (!w.on) { w.on = true; w.spell = t + a0 + (a1 - a0) * r; }
      else if (guns.length < 2 || guns.some((o) => o !== g && talking(o))) { w.on = false; w.spell = t + b0 + (b1 - b0) * r; }
      else w.spell = t + 1 + r;
    }
    const sw = this.sweepAim(sq, g, w, e, Math.max(0, order.indexOf(g)), order.length, near, final);
    // (not until its gunner has come round onto his share: the mount follows his facing)
    const on = w.on && !cooling && !jammed && !out && !down && Math.abs(wrap(g.face - sw.lay)) < DR.teamwork.sweep.laid;
    if (on) { w.hot += 0.5; w.burnt += 0.5; w.ammo = Math.max(0, w.ammo - 0.5 * (rapid && !low ? S.rapid : 1)); }
    // (clearing a stoppage, or helping change the barrel: up on his knees at the gun)
    g.pose = on ? 'fire' : (cooling && quick) || jammed ? 'wait' : 'deployed';
    g.aim = sw.aim; g.lay = sw.lay; g.rapid = on && rapid && !low ? t + 1 : undefined; g.short = on && low ? t + 1 : undefined;
  }

  /**
   * Where a team's machine gun's fire falls on block e now, and the facing its gunner keeps (atWork): each gun its own
   * share of the target's front, the shares crossing (the gun on the team's left, as it faces the enemy, on the target's
   * right), the gun sweeping across its share and back in its own time, a little deeper or shallower each sweep; its
   * gunner laid on the middle of its share (the tripod planted: the gun traverses on its mount). Its own foot within
   * lift.shift of the target: the fire pulled in to half its width and over to its far side from them; within lift.lift,
   * beyond its far side.
   */
  private sweepAim(sq: Squad, g: Man, w: Work, e: LandUnit, i: number, n: number, near: { u: LandUnit; gap: number } | null, final?: TeamWork['fpl']): { aim: [number, number]; lay: number } {
    const b = this.b, u = sq.u, t = b.t, S = DR.teamwork.sweep, L = DR.teamwork.lift, f = b.field;
    const f0 = bearing(u.x, u.y, e.x, e.y), [fx, fy] = fwd(f0), [rx, ry] = right(f0);
    const span = Math.max(20, e.w) * S.share, share = span / Math.max(1, n), s = Math.max(0, n - 1 - i);
    const mid = ((s + 0.5) / Math.max(1, n) - 0.5) * span, half = share * (0.5 + S.over);
    const cyc = t / w.per + w.ph, ph = cyc - Math.floor(cyc), tri = ph < 0.5 ? ph * 4 - 1 : 3 - ph * 4;
    const deep = (roll(this.seed, u.id, g.n, Math.floor(cyc), 248) - 0.5) * e.d * 0.4;
    let ax = e.x + rx * (mid + half * tri) + fx * deep, ay = e.y + ry * (mid + half * tri) + fy * deep;
    let mx = e.x + rx * mid, my = e.y + ry * mid;
    // Final protective fire (DR.teamwork.fpl): low on the ground in front of the enemy's near edge, toward the own line
    // it comes on at, its rounds grazing into the men coming on (the own line holding: not pulled over to the far side as
    // for own foot going in; lifted beyond only once the enemy is all but on it, within lift.lift).
    const own = final && !(near && near.gap < L.lift) ? b.unit(final.own) : undefined;
    if (own) {
      // (its share of a strip along the enemy's near edge, across the way it comes on, never within 10 m of the own line)
      const vx = own.x - e.x, vy = own.y - e.y, vl = Math.hypot(vx, vy) || 1, ux = vx / vl, uy = vy / vl;
      const lead = e.d / 2 + Math.min(DR.teamwork.fpl.short * roll(this.seed, u.id, g.n, Math.floor(cyc * 2), 444), Math.max(0, b.gap(own, e) - 10));
      const cx = e.x + ux * lead, cy = e.y + uy * lead;
      // (across the way it comes on, with the same hand as right(f0) above: the shares still cross)
      ax = cx - uy * (mid + half * tri); ay = cy + ux * (mid + half * tri);
      mx = cx - uy * mid; my = cy + ux * mid;
    }
    if (!own && near && near.gap < L.shift) {
      const vx = e.x - near.u.x, vy = e.y - near.u.y, vl = Math.hypot(vx, vy) || 1, ux = vx / vl, uy = vy / vl;
      const off = near.gap < L.lift ? Math.max(e.w, e.d) / 2 + L.beyond : Math.max(e.w, e.d) * 0.3;
      ax = e.x + (ax - e.x) * 0.5 + ux * off; ay = e.y + (ay - e.y) * 0.5 + uy * off;
      mx = e.x + (mx - e.x) * 0.5 + ux * off; my = e.y + (my - e.y) * 0.5 + uy * off;
    }
    // (never more than S.arc either side of his facing: the gun swings on its mount, the belt into its box)
    const lay = bearing(g.x, g.y, mx, my), off = wrap(bearing(g.x, g.y, ax, ay) - lay);
    if (Math.abs(off) > S.arc) {
      const r = Math.hypot(ax - g.x, ay - g.y), [dx, dy] = fwd(lay + Math.sign(off) * S.arc);
      ax = g.x + dx * r; ay = g.y + dy * r;
    }
    return { aim: [clamp(ax, 1, f.w - 1), clamp(ay, 1, f.h - 1)], lay };
  }

  /** Where a team's mortar's next bomb is laid on block e (atWork): anywhere in it, or past its far side from its own foot once they are within lift.mortar of it. */
  private bombAim(sq: Squad, g: Man, e: LandUnit, near: { u: LandUnit; gap: number } | null): [number, number] {
    const u = sq.u, t = this.b.t, L = DR.teamwork.lift, f = this.b.field;
    let x = e.x + (roll(this.seed, u.id, g.n, t * 10, 249) - 0.5) * e.w * 0.6, y = e.y + (roll(this.seed, u.id, g.n, t * 10, 250) - 0.5) * e.d * 0.6;
    if (near && near.gap < L.mortar) {
      const vx = e.x - near.u.x, vy = e.y - near.u.y, vl = Math.hypot(vx, vy) || 1, deep = Math.max(e.w, e.d) / 2 + L.deep;
      x += (vx / vl) * deep; y += (vy / vl) * deep;
      // (its scatter too, no further past the target's far edge than its lift and a little: it is still fired at it)
      const dx = x - e.x, dy = y - e.y, dl = Math.hypot(dx, dy), cap = Math.max(e.w, e.d) / 2 + L.deep + 10;
      if (dl > cap) { x = e.x + (dx / dl) * cap; y = e.y + (dy / dl) * cap; }
    }
    return [clamp(x, 1, f.w - 1), clamp(y, 1, f.h - 1)];
  }

  /**
   * The best place near p for a team's weapon (atWork): within reach of p inside its block's box, apart from the team's
   * others ('taken'), on ground a man can lie on. A machine gun where it sees and is hidden: the shelter of a bank or a
   * wood's or the houses' edge toward the enemy, ground higher than 60 m ahead, not deep in a wood or behind one. A mortar
   * behind a rise, lower than the ground ahead, under open sky (never among trees or roofs that would burst its bombs).
   * From: moving off a place it fired from, a new one between move.far metres off it (never a hop), or none where there is none.
   */
  private siteOf(sq: Squad, g: Man, p: [number, number], dir: [number, number], taken: [number, number][], from?: [number, number]): [number, number] | null {
    const f = this.b.field, u = sq.u, S = DR.teamwork.site, F = DR.teamwork.move.far, mg = g.role === 'hmg';
    const rings = from ? [F[0], (F[0] + F[1]) / 2, F[1]] : [S.reach * 0.5, S.reach];
    const cand: [number, number][] = from ? [] : [p];
    const a0 = roll(this.seed, u.id, g.n, from ? Math.floor(this.b.t) : 0, 239) * Math.PI * 2;
    rings.forEach((r, j) => { for (let i = 0; i < 8; i++) { const a = a0 + (i * Math.PI) / 4 + (j % 2 ? Math.PI / 8 : 0); cand.push([p[0] + Math.sin(a) * r, p[1] + Math.cos(a) * r]); } });
    let best: [number, number] | null = null, score = -Infinity;
    for (const [x0, y0] of cand) {
      const x = clamp(x0, 3, f.w - 3), y = clamp(y0, 3, f.h - 3);
      const [qx, qy] = this.leash(sq, [x, y], -2);
      if (qx !== x || qy !== y) continue;
      const gr = groundOf(f, x, y);
      if (LAND.pace.foot[gr] <= 0 || gr === 'water' || gr === 'blown' || gr === 'marsh') continue;
      if (taken.some(([tx, ty]) => Math.hypot(tx - x, ty - y) < S.apart)) continue;
      if (from && Math.hypot(from[0] - x, from[1] - y) < S.shift) continue;
      const h0 = heightOf(f, x, y), ahead = heightOf(f, x + dir[0] * 60, y + dir[1] * 60), fore = groundOf(f, x + dir[0] * 15, y + dir[1] * 15);
      const c = this.shelter(x, y, gr, dir, true, false);
      let s = mg
        ? c.v + S.height * clamp(h0 - ahead, -5, 5) + (CLOSE.includes(fore) ? S.blind : 0)
        : (c.kind === 'crest' ? S.crest : 0) + S.height * clamp(ahead - h0, -5, 5) + (CLOSE.includes(gr) ? S.trees : 0) + (gr === 'open' || gr === 'field' || gr === 'park' ? S.open : 0);
      s -= S.near * Math.hypot(x - p[0], y - p[1]);
      if (s > score) { score = s; best = [x, y]; }
    }
    return best;
  }

  /**
   * A team's weapon set up and firing (atWork) moves to another place: after it has fired from one place its own spell
   * while shelled lately or under fire (a machine gun after its own longer spell in any case), one weapon of the team at
   * a time, and a machine gun only while another of the team fires on. Its crew carry it there at a run and set it up
   * again (a little quicker).
   */
  private displace(sq: Squad, g: Man, w: Work, guns: Man[], dir: [number, number], taken: [number, number][], talking: (g: Man) => boolean, firing: boolean): void {
    const u = sq.u, t = this.b.t, C = DR.teamwork, mg = g.role === 'hmg', W = sq.tw!.guns;
    if (!firing || !w.at || w.set > t || w.shift) return;
    const shelled = t - sq.shelledAt < C.move.shelled, hurt = sq.harm > DR.pin.harm;
    if (!((t - w.from > w.stay && (shelled || hurt)) || (mg && t - w.from > w.most))) return;
    if (guns.some((o) => o !== g && (W.get(o)!.shift || W.get(o)!.set > t))) return;
    if (mg && guns.length > 1 && !guns.some((o) => o !== g && talking(o))) return;
    w.moves++;
    const r = (i: number): number => roll(this.seed, u.id, g.n, w.moves, i);
    w.stay = C.move.after[0] + (C.move.after[1] - C.move.after[0]) * r(251); w.most = C.move.most[0] + (C.move.most[1] - C.move.most[0]) * r(252);
    w.from = t;
    const seat = this.siteOf(sq, g, w.at, dir, taken, w.at);
    if (!seat) return;
    w.at = seat; w.set = Infinity; w.shift = true; w.on = false; w.run = undefined;
    g.spot = seat; g.pose = 'run'; g.v = DR.teams.pace; g.aim = undefined; g.lay = undefined; g.rapid = undefined; g.until = t + 4;
  }

  /**
   * A support team ordered on (atWork): each weapon picked up in its own moment over the first seconds (its gunner kneeling
   * by it to take it down), a machine gun firing then the last of the team, covering the rest a few seconds more while its
   * block is near; then carried in file behind the block's middle, each crew a little to one side or the other. In a rout
   * they snatch them up and run.
   */
  private carry(sq: Squad, guns: Man[], tw: TeamWork, e: LandUnit | null, firing: boolean): void {
    const u = sq.u, t = this.b.t, C = DR.teamwork, T = DR.teams, h = sq.heading, flee = sq.phase === 'flee', mg = u.team === 'mg';
    if (tw.go !== undefined && flee && !tw.fled) tw.go = undefined;
    if (tw.go === undefined) {
      tw.go = t; tw.cover = undefined; tw.fled = flee;
      const order = [...guns].sort((p, q) => roll(this.seed, u.id, p.n, Math.floor(t), 253) - roll(this.seed, u.id, q.n, Math.floor(t), 253));
      order.forEach((g, i) => {
        const w = tw.guns.get(g)!, r = roll(this.seed, u.id, g.n, Math.floor(t), 254);
        const covers = !flee && mg && firing && order.length > 1 && i === order.length - 1 && w.set <= t && w.jam === undefined && !(w.cool !== undefined && t < w.cool);
        w.pack = t + (flee ? C.flee * r : covers ? C.cover[0] + (C.cover[1] - C.cover[0]) * r : C.pack[0] + ((C.pack[1] - C.pack[0]) * (i + r)) / order.length);
        w.pick = undefined;
        if (covers) tw.cover = g;
      });
    }
    guns.forEach((g, i) => {
      const w = tw.guns.get(g)!;
      const s = toWorld(u, h, (i % 2 ? 1 : -1) * (1.5 + 1.5 * roll(this.seed, u.id, g.n, 255)), -4 - i * T.file);
      const setUp = !!w.at && w.set <= t && Math.hypot(g.x - w.at[0], g.y - w.at[1]) <= 1.5 && g.v === 0;
      // (near: its place in the team's line, as the block stands now, has not gone on far from it)
      const [la, ll] = this.slot(sq, g, 'line'), ls = toWorld(u, u.face, la, ll), close = Math.hypot(ls[0] - g.x, ls[1] - g.y) < C.lag;
      if (setUp && close && w.pack !== undefined && t < w.pack) {
        // Still set up: the machine gun covering the rest fires on (once laid, with its barrel in, not stopped, and with
        // rounds left); the rest wait their moment.
        if (w.jam !== undefined && t >= w.jam) { w.jam = undefined; w.jamAt = w.burnt + C.jam.every[0] + (C.jam.every[1] - C.jam.every[0]) * roll(this.seed, u.id, g.n, Math.floor(w.burnt), 297); }
        const cooling = w.cool !== undefined && t < w.cool, stopped = w.jam !== undefined;
        if (mg && firing && e && !flee && g === tw.cover && !cooling && !stopped && w.ammo >= 0.5) {
          const sw = this.sweepAim(sq, g, w, e, 0, 1, null), laid = Math.abs(wrap(g.face - sw.lay)) < C.sweep.laid;
          g.pose = laid ? 'fire' : 'deployed'; g.aim = laid ? sw.aim : undefined; g.lay = sw.lay;
          if (laid) w.ammo -= 0.5;
        } else { g.pose = cooling || stopped ? 'wait' : 'deployed'; g.aim = undefined; }
        g.rapid = undefined;
        return;
      }
      // Taking it down (a moment, each in its own, even with its block already going on; none in a rout), then carried.
      if (setUp && !flee) {
        w.pick ??= t + C.pick[0] + (C.pick[1] - C.pick[0]) * roll(this.seed, u.id, g.n, Math.floor(tw.go!), 256);
        if (t < w.pick) { g.pose = 'wait'; g.aim = undefined; g.rapid = undefined; return; }
      }
      w.at = undefined; w.slot = undefined; w.set = Infinity; w.shift = undefined; w.resite = undefined; w.run = undefined; w.on = false;
      g.aim = undefined; g.lay = undefined; g.hidden = undefined; g.rapid = undefined;
      this.follow(sq, g, s, flee ? 'flee' : 'walk');
      // (ahead of its place with its block going on, its crew ease off and let the line come up to them: never set it down)
      if (g.v === 0 && sq.speed > 0.4) { const [hx, hy] = fwd(h); g.spot = [g.x + hx * 4, g.y + hy * 4]; g.v = sq.speed * 0.5; g.pose = flee ? 'flee' : 'walk'; }
    });
  }

  /**
   * Whether a man of a team at work is down under a burst near it now (atWork, crewMan): at each new burst (the block's
   * shelledAt) he goes down after his own moment for his own time (raw men longer, veterans less); a machine gun's gunner
   * firing goes down only a share of the time by his team's experience (he keeps the gun going).
   */
  private crewDown(sq: Squad, m: Man, gunner: boolean): boolean {
    const u = sq.u, t = this.b.t, D = DR.teamwork.duck, at = sq.shelledAt;
    if (t - at < DR.pin.shelled && m.dk !== at) {
      m.dk = at;
      const band = this.band(u), z = Math.round(at * 10);
      if (!gunner || roll(this.seed, u.id, m.n, z, 271) < D.gunner[band]) {
        const lag = D.lag * roll(this.seed, u.id, m.n, z, 272), len = (D.for[0] + (D.for[1] - D.for[0]) * roll(this.seed, u.id, m.n, z, 273)) * (band === 0 ? D.raw : band === 2 ? D.vet : 1);
        const still = !!m.dn && t < m.dn[1];
        m.dn = [still ? Math.min(m.dn![0], at + lag) : at + lag, Math.max(still ? m.dn![1] : 0, at + lag + len)];
      }
    }
    return !!m.dn && t >= m.dn[0] && t < m.dn[1];
  }

  /**
   * Where the i-th of a team weapon's crew (pairs' count) has his post, metres [across, along] of its gunner L in the
   * frame of its lay (crewMan): the number two at the belt or the tube on his army's feed side, the man with the glasses
   * off its other side, the bearers in rows behind, either side.
   */
  private post(sq: Squad, m: Man, L: Man, i: number): [number, number] {
    const C = DR.teamwork, mg = L.role === 'hmg', feed = C.seat.right.includes(this.armyKey(sq.u.nat)) ? 1 : -1;
    if (i === 0) return mg ? [feed * C.seat.mg[0], C.seat.mg[1]] : [C.seat.mortar[0], C.seat.mortar[1]];
    if (i === 1) return mg ? [-feed * C.nco.mg[0], C.nco.mg[1]] : [C.nco.mortar[0], C.nco.mortar[1]];
    const k = i - 2, A = mg ? C.ammo.mg : C.ammo.mortar;
    return [(k % 2 ? feed : -feed) * A[0] * (1 + 0.3 * Math.floor(k / 2)) + m.jx * 0.15, A[1] - Math.floor(k / 2) * A[2] + m.jy * 0.15];
  }

  /**
   * A team's target as its crews are drawn at work (atWork, pairs): the block its fire order names while that block is
   * still in the field, else the one the rules have it engaged on while that one is; none once both have gone off or
   * withdrawn (a team is never drawn firing on men leaving the field).
   */
  private aimOf(u: LandUnit): LandUnit | null {
    const b = this.b, a = u.aim !== undefined ? b.unit(u.aim) : undefined, n = u.engaged !== undefined ? b.unit(u.engaged) : undefined;
    return a && live(a) ? a : n && live(n) ? n : null;
  }

  /** A place brought onto the field, 3 m in from its edges (as siteOf keeps a gun's): a crew's posts and dump. */
  private onField(p: [number, number]): [number, number] {
    const f = this.b.field;
    return [clamp(p[0], 3, f.w - 3), clamp(p[1], 3, f.h - 3)];
  }

  /**
   * A man of a team's weapon at work, its gunner L set up at its place (pairs, Drill.teamwork): each at his own part. Its
   * number two (the first of them) at the belt or the tube (DR.teamwork.seat, by army: the feed side), serving it, a
   * mortar's at its muzzle as each bomb goes; its second man lying off its other side, watching the fall of its fire
   * through his glasses in spells of his own; its bearers lying in cover behind (a mortar's kneeling at the bombs), one
   * of them watching a flank in turn, and each in turn bringing ammunition up to the gun (bent low under fire) and
   * crawling back. Under a burst each goes down in his own moment for his own time. False where L is not set up there
   * (on the move pairs keeps them by it), or in a rout; set up, whatever its block is doing (rallying, or ordered on and
   * the gun not yet picked up), its crew keep their parts.
   */
  private crewMan(sq: Squad, m: Man, L: Man, i: number, room?: Room): boolean {
    // (crewMan's posts: the number two by the gun, the man with the glasses, the bearers in their rows: post)
    const w = sq.tw?.guns.get(L);
    if (!w || !w.at || sq.phase === 'flee' || L.v > 0 || MOVING.has(L.pose) || Math.hypot(L.x - w.at[0], L.y - w.at[1]) > 1.5) return false;
    const u = sq.u, t = this.b.t, C = DR.teamwork, mg = L.role === 'hmg';
    const n = u.engaged !== undefined ? this.b.unit(u.engaged) : undefined, fight = !!n && live(n);
    // (where each goes: by the gunner's lay; the number two, and a bearer handing up at the gun, by the gun's mount as it
    // stands now, which turns to the lay at its own pace: walk)
    const feed = C.seat.right.includes(this.armyKey(u.nat)) ? 1 : -1, face = L.lay ?? L.face, mount = L.face;
    m.cj = i === 0 ? 'two' : i === 1 ? 'nco' : 'ammo';
    const k = i - 2, two = this.post(sq, m, L, 0), own = this.post(sq, m, L, i);
    const run = w.run?.m === m ? w.run : undefined, S = C.supply;
    if (run && (run.stage === 'fetch' || run.stage === 'up') && t > run.t1) run.stage = 'back';
    // (a bearer sent for ammunition goes back to the team's, a little to the feed side behind its gun, and kneels there
    // filling up; bringing it, he kneels at the gun just behind its number two)
    const fetch = !!run && (run.stage === 'fetch' || run.stage === 'load');
    // (the dump: marked on the ground as the run is sent, out on the feed side of the bearers' rows, behind the gun)
    if (run && fetch && !run.dump) run.dump = this.onField(this.leash(sq, toWorld(L, face, feed * S.lane, -(S.dump[0] + (S.dump[1] - S.dump[0]) * roll(this.seed, u.id, L.n, w.moves, 447))), -4));
    const o: [number, number] = run && run.stage !== 'back' ? [two[0] + (mg ? feed : 1) * 0.8, two[1] - 0.9] : own;
    // (the number two by the gun's mount once it is set up; till then at his post as it will lie)
    const hand = !!run && (run.stage === 'up' || run.stage === 'at'), seated = m.cj === 'two' && !run && w.set <= t;
    m.hand = hand ? true : undefined;
    let p = fetch ? run!.dump! : this.onField(this.leash(sq, toWorld(L, seated || hand ? mount : face, o[0], o[1]), -4));
    if (room) { p = this.leash(sq, this.clear(room, sq, m, p), -4); this.bookRoom(room, m, p); }
    // (the number two's place by the gun, in its mount's frame: walk keeps him there as it traverses)
    if (seated) { const dx = p[0] - L.x, dy = p[1] - L.y; m.feed = [dx * Math.cos(mount) - dy * Math.sin(mount), dx * Math.sin(mount) + dy * Math.cos(mount)]; }
    else m.feed = undefined;
    m.spot = p; m.cover = L.cover; m.until = t + 0.5; m.hidden = undefined; m.aim = undefined;
    const d = Math.hypot(p[0] - m.x, p[1] - m.y);
    // (to the dump and back up, a bearer keeps to a lane outboard of his mates' rows: out to it first, then along it, and
    // in to the gun only once level with it; each turn taken before he reaches the corner, so he never stops at it)
    if (run && (run.stage === 'fetch' || run.stage === 'up')) {
      const dx = m.x - L.x, dy = m.y - L.y, ma = (dx * Math.cos(face) - dy * Math.sin(face)) * feed, ml = dx * Math.sin(face) + dy * Math.cos(face);
      if (run.stage === 'fetch' && ma < S.lane - 0.8 && ml > -12) m.spot = this.onField(this.leash(sq, toWorld(L, face, feed * (S.lane + 1), Math.min(ml, -1) - 6), -4));
      if (run.stage === 'up' && ml < -1.5) m.spot = this.onField(this.leash(sq, toWorld(L, face, feed * S.lane, 3), -4));
    }
    const under = t - sq.shelledAt < C.move.shelled || sq.harm > DR.pin.harm, down = this.crewDown(sq, m, false);
    if (run) {
      if (run.stage === 'fetch') {
        if (d > 0.6) { m.pose = under ? 'creep' : 'run'; m.v = under ? 2.5 : 4.5; m.lay = undefined; return true; }
        run.stage = 'load'; run.t1 = t + S.load[0] + (S.load[1] - S.load[0]) * roll(this.seed, u.id, m.n, Math.floor(t), 448);
      }
      if (run.stage === 'load') {
        m.v = 0; m.pose = 'wait'; m.lay = face + Math.PI;
        if (t >= run.t1) { run.stage = 'up'; run.t1 = t + 25; }
        return true;
      }
      if (run.stage === 'up') {
        if (d > 0.45) { m.pose = under ? 'creep' : 'run'; m.v = under ? 2.5 : 4.5; m.lay = undefined; return true; }
        run.stage = 'at'; run.t1 = t + C.run.at[0] + (C.run.at[1] - C.run.at[0]) * roll(this.seed, u.id, m.n, Math.floor(t), 281);
      }
      if (run.stage === 'at') {
        m.v = 0; m.pose = 'wait'; m.lay = face;
        if (t >= run.t1) {
          // (his load handed over: the gun's now)
          run.stage = 'back';
          const B = mg ? C.supply.mg.bring : C.supply.mortar.bring;
          w.ammo += B[0] + (B[1] - B[0]) * roll(this.seed, u.id, m.n, Math.floor(t), 296);
        }
        return true;
      }
      if (d > 0.45) { m.pose = under ? 'crawl' : 'creep'; m.v = under ? 1.4 : 2.5; m.lay = undefined; return true; }
      w.run = undefined;
    }
    // (the number two settled at his gun is kept on his place by walk as it traverses: he creeps only when well off it)
    if (d > (seated && !MOVING.has(m.pose) ? 1 : 0.45)) {
      const far = d > 8;
      m.pose = far ? 'run' : down || under ? 'crawl' : 'creep'; m.v = far ? 4.5 : m.pose === 'crawl' ? 1.4 : 2.5; m.lay = undefined;
      return true;
    }
    m.v = 0;
    let pose: Pose, lay: number | undefined = face + (roll(this.seed, u.id, m.n, 283) - 0.5) * 0.6;
    if (m.cj === 'two') {
      // At the belt or the muzzle; lying by the tube after a misfire, then at its muzzle as it is cleared; up on his knees
      // clearing a stoppage with the gunner; with nothing left to fire, up looking back for the bearer.
      lay = face;
      if (down) pose = 'hide';
      else if (w.mis) pose = t < w.mis[0] ? 'hide' : 'deployed';
      else if (mg && w.jam !== undefined) pose = 'wait';
      else if (fight && w.ammo < (mg ? 0.5 : 1)) { pose = 'wait'; lay = face + Math.PI; }
      else pose = !mg && L.shot !== undefined && t - L.shot < C.drop ? 'fire' : 'deployed';
    }
    else if (m.cj === 'nco') {
      const G = C.glasses, every = G.every[0] + (G.every[1] - G.every[0]) * roll(this.seed, u.id, m.n, 284), at = t + every * roll(this.seed, u.id, m.n, 285);
      const win = Math.floor(at / every), len = G.for[0] + (G.for[1] - G.for[0]) * roll(this.seed, u.id, m.n, win, 286);
      pose = down ? 'cower' : fight && at - win * every < len ? 'observe' : under ? 'hide' : 'wait';
      if (pose === 'observe' && n) { m.aim = [n.x, n.y]; lay = undefined; }
    } else {
      // One bearer of the crew on the watch over a flank, in turn; the rest lie in cover (a mortar's kneel at the bombs).
      const nb = sq.men.filter((x) => x.pr && x.cj === 'ammo' && this.stands(sq, x) && this.leadOf(sq, x) === L).length;
      const K = C.watch.keep, keep = K[0] + (K[1] - K[0]) * roll(this.seed, u.id, L.n, 291), win = Math.floor((t + keep * roll(this.seed, u.id, L.n, 292)) / keep);
      const watch = nb > 0 && k === win % Math.max(1, nb) && !down && !under;
      // (a mortar's: the bearer after the one on the watch kneels at the bombs readying the next rounds, the rest lie by)
      const bombs = !mg && nb > 1 && k === (win + 1) % nb;
      pose = down ? 'cower' : watch || (bombs && !under) ? 'wait' : 'hide';
      if (watch) lay = face + (win % 2 ? 1 : -1) * (C.watch.arc[0] + (C.watch.arc[1] - C.watch.arc[0]) * roll(this.seed, u.id, L.n, win, 293));
      else if (bombs) lay = bearing(m.x, m.y, L.x, L.y);
    }
    m.pose = pose; m.lay = lay;
    return true;
  }

  /**
   * A battery's or a mortar team's mission at block e (the drill book, tactics.ts missionStep): steps it, sets each
   * gun's time for the salvo called (all within a second or two; rippled down the line where its style ripples), and
   * gives the gun to fire a ranging round and where it lands (over or short of the target along the line of fire).
   * k: the times' share (a mortar team's quicker).
   */
  private mission(sq: Squad, guns: Man[], e: LandUnit, k: number, N: Nums): [Man, [number, number]] | undefined {
    const u = sq.u, t = this.b.t, z = Math.round(t * 2);
    const [ms, shoot] = missionStep(sq.ms, e.id, t, k, (i) => roll(this.seed, u.id, z, i, 81));
    sq.ms = ms;
    const ready = guns.filter((g) => !g.hidden && Math.hypot(g.x - g.spot[0], g.y - g.spot[1]) <= 1.5);
    if (!shoot || !ready.length) return undefined;
    if (shoot === 'salvo') {
      ready.forEach((g, i) => { g.due = t + (N.salvo === 'ripple' ? i * 0.5 : 1.5 * roll(this.seed, u.id, g.n, z, 82)); });
      return undefined;
    }
    const g = ready[0], dx = e.x - g.x, dy = e.y - g.y, d = Math.hypot(dx, dy) || 1, o = (shoot === 'over' ? 1 : -1) * (e.d / 2 + BOOK.mission.range);
    g.due = t;
    return [g, [clamp(e.x + (dx / d) * o, 1, this.b.field.w - 1), clamp(e.y + (dy / d) * o, 1, this.b.field.h - 1)]];
  }

  /**
   * The battery's spotter and his signaller: with the friendly foot block nearest the guns' target, on the highest
   * ground or the tallest house within its stretch, lying with his glasses on the target. Where no friendly foot is near
   * the target, at the battery's own front, on its highest ground. Out once the guns first fire far, the pair stays out
   * to the end: when the shoot moves to another block, or its host goes on, they go up to the new place (running, the
   * last 30 m crawling) and are never made anew; while the guns are quiet they lie where they are, watching.
   */
  private spotter(sq: Squad, e: LandUnit | null, on: boolean): void {
    const u = sq.u, b = this.b, t = b.t, f = b.field;
    if (!on || !e) {
      sq.foOn = undefined;
      if (sq.fo) for (const m of sq.fo) if (m.v === 0) { m.aim = undefined; m.pose = m.k === 200 ? 'observe' : 'wait'; }
      return;
    }
    const friends = b.units.filter((x) => x.side === u.side && fighting(x) && FOOT_KINDS.includes(x.kind) && b.gap(x, e) < 900);
    let host = friends.reduce<LandUnit | null>((m, x) => (!m || b.gap(x, e) < b.gap(m, e) ? x : m), null);
    // He keeps to the block he is with unless another is clearly nearer the target: he never runs between two abreast.
    const cur = friends.find((x) => x.id === sq.foWith);
    if (cur && host && b.gap(cur, e) < b.gap(host, e) + 100) host = cur;
    const base = host ?? u;
    const gone = sq.foAt ? Math.hypot(base.x - sq.foAt[0], base.y - sq.foAt[1]) : Infinity;
    if (!sq.fo || sq.foWith !== base.id || sq.foOn !== e.id || gone > 60) {
      // His place: the best view toward the target within the host's stretch, not another battery's spotters' (two
      // batteries spotting from one block each have their own place: the 3D scene, 21 November 21:17Z).
      const taken = [...this.squads.values()].filter((o) => o !== sq && o.fo && o.u.side === u.side && (!this.exits || live(o.u))).map((o) => o.fo![0].slotAt);
      let best: [number, number] = [base.x, base.y], score = -Infinity;
      for (let i = 0; i < 25; i++) {
        const a = (i % 5 - 2) * base.w / 5, l = (Math.floor(i / 5) - 2) * base.d / 3;
        const p = toWorld(base, base.face, a, l);
        const g = groundOf(f, p[0], p[1]);
        if (LAND.pace.foot[g] <= 0 || g === 'water' || g === 'blown') continue;
        if (taken.some((q) => Math.hypot(q[0] - p[0], q[1] - p[1]) < 12)) continue;
        const sc = heightOf(f, p[0], p[1]) + storeysOf(f, p[0], p[1]) * 3 + (g === 'woods' ? 1 : 0) - Math.hypot(p[0] - e.x, p[1] - e.y) * 0.002;
        if (sc > score) { score = sc; best = p; }
      }
      const face = bearing(best[0], best[1], e.x, e.y), [rx, ry] = right(face);
      const at = (dx: number): [number, number] => [best[0] + rx * dx, best[1] + ry * dx];
      if (!sq.fo) {
        // First out: the pair crawls up to it from 30 m behind.
        const mk = (k: number, dx: number): Man => {
          const s = at(dx);
          return { k, n: k, role: 'fo', team: 0, x: s[0] - Math.sin(face) * 30, y: s[1] - Math.cos(face) * 30, face, pose: 'creep', v: 2, spot: s, cover: 'none', until: t + 1, slotAt: best, jx: 0, jy: 0 };
        };
        sq.fo = [mk(200, 0), mk(201, 2.5)];
      } else if (Math.hypot(best[0] - sq.fo[0].slotAt[0], best[1] - sq.fo[0].slotAt[1]) > 15) {
        sq.fo.forEach((m, i) => { m.spot = at(i * 2.5); m.slotAt = best; m.v = 2; });
      }
      for (const m of sq.fo) m.cover = this.shelter(m.spot[0], m.spot[1], groundOf(f, m.spot[0], m.spot[1]), [Math.sin(face), Math.cos(face)], true, false).kind;
      sq.foWith = base.id; sq.foOn = e.id; sq.foAt = [base.x, base.y];
    }
    // The drill book: his signaller on the handset for each call of the guns' mission (the radio man's call_support).
    if ((this.byBook || (this.teamwork && !!sq.u.team)) && sq.ms && sq.ms.on === e.id && sq.fo[1].call !== sq.ms.call) { sq.fo[1].call = sq.ms.call; sq.fo[1].callAt = [e.x, e.y]; }
    for (const m of sq.fo) {
      const d = Math.hypot(m.x - m.spot[0], m.y - m.spot[1]);
      if (d < 1 && m.v === 0) { m.pose = m.k === 200 ? 'observe' : 'wait'; m.aim = [e.x, e.y]; }
      else if (d > 30) { m.pose = 'run'; m.v = 6; m.aim = undefined; }
      else if (d >= 1) { m.pose = 'creep'; m.v = 2; m.aim = undefined; }
    }
  }

  // ---- Moving each man a step ---------------------------------------------------------------------------------------

  private walk(sq: Squad): void {
    const u = sq.u, f = this.b.field, t = this.b.t;
    let e: LandUnit | null | undefined;
    // Drawn as sections, the men on foot where they stand, by 2 m cell: a man on the move steps round a mate in his way.
    // (made only where a man on foot is on the move as the step begins: no one else looks at it, and no man sets off
    // within a step but at its end)
    const crowd = sq.tier >= 1 && sq.men.some((m) => m.v > 0 && m.fell === undefined && MOVING.has(m.pose) && !VEHICLE.has(m.role)) ? new Map<number, Man[]>() : null;
    if (crowd) for (const m of sq.men) {
      if (m.fell !== undefined || m.job || VEHICLE.has(m.role) || CARRIED.has(m.pose)) continue;
      const key = Math.floor(m.x / SPACE.cell) * 65536 + Math.floor(m.y / SPACE.cell);
      let l = crowd.get(key);
      if (!l) crowd.set(key, (l = []));
      l.push(m);
    }
    const step = (m: Man): void => {
      if (m.fell !== undefined) { m.went = 0; return; }
      if (m.hp) { m.went = 0; return; } // (under a far gun's shell: heeds)
      const x0 = m.x, y0 = m.y;
      // (a man on foot steps over a stone wall but never means to stop in its line: bound for a place there he was put out
      // of it as he halted, and went back in with his next order, over and over)
      if (this.houses && m.v > 0 && !m.job && MOVING.has(m.pose) && !VEHICLE.has(m.role)) this.clearSpot(m, girthOf(m).r, true);
      walkOne(m);
      // (never inside a house or a wall of the 3D field: GROUND-5, GROUND-13)
      if (this.houses) this.clearOf(m, x0, y0);
      if (this.trunks && VEHICLE.has(m.role)) this.offTrunks(sq, m, x0, y0);
      // (nor further in a step than he can go, whatever carried him: a block that runs on leaves him to come after it)
      const most = topOf(m) * DT, gone = Math.hypot(m.x - x0, m.y - y0);
      if (gone > most) { m.x = x0 + ((m.x - x0) * most) / gone; m.y = y0 + ((m.y - y0) * most) / gone; }
      m.went = Math.min(gone, most) / DT;
      if (m.role === 'tank') m.way = Math.max(m.went, (m.way ?? 0) - TANK_SHED * DT);
      // (Men in lorries: the way a lorry has come over her last metre of road, held while she stands: the 3D game faces
      // her so, never as the drill swings her nose, and her men come down behind her as it shows her: landing)
      if (this.b.trucks && m.role === 'lorry') {
        if (!m.road) m.road = [x0, y0];
        if (Math.hypot(m.x - m.road[0], m.y - m.road[1]) >= 1) { m.roadF = Math.atan2(m.x - m.road[0], m.y - m.road[1]); m.road = [m.x, m.y]; }
      }
    };
    const walkOne = (m: Man): void => {
      if (m.role === 'gun' && this.ford && this.onHitch(sq, m)) return;
      // (out of a vehicle's way, clearOfVehicles: he goes there first and stays till she is by)
      if (m.aside) {
        if (t >= m.aside[2] || m.fell !== undefined || CARRIED.has(m.pose)) m.aside = undefined;
        else if (Math.hypot(m.aside[0] - m.x, m.aside[1] - m.y) > 0.4) { m.pose = 'run'; m.v = Math.max(m.v, 3.5); m.aim = undefined; m.spot = [m.aside[0], m.aside[1]]; }
        else if (MOVING.has(m.pose)) { m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; }
      }
      // A man firing, kneeling or lying is still: he goes nowhere until his next order gets him up.
      if (m.v > 0 && !MOVING.has(m.pose) && !CARRIED.has(m.pose)) { m.v = 0; m.spot = [m.x, m.y]; }
      // (support teams at work: a number two at his gun shuffles round with it as it traverses, on his own place by it)
      if (m.feed && m.v === 0 && !MOVING.has(m.pose) && m.pr) {
        const L = this.leadOf(sq, m);
        if (L && L.v === 0 && !MOVING.has(L.pose)) {
          const [fx, fy] = toWorld(L, L.face, m.feed[0], m.feed[1]), dd = Math.hypot(fx - m.x, fy - m.y);
          if (dd > 0.01 && dd < 1.2) { const s = Math.min(dd, DR.teamwork.seat.slide * DT) / dd; m.x += (fx - m.x) * s; m.y += (fy - m.y) * s; m.spot = [m.x, m.y]; }
        }
      }
      if (m.role === 'tank') m.v = Math.min(m.v, tankTop(sq));
      const veh = m.role === 'tank' || m.role === 'lorry' || m.role === 'gun';
      const rate = (m.role === 'tank' ? TURN.tank : veh ? TURN.wheels : m.pose === 'ride' ? TURN.ride : TURN.foot) * DT;
      // On foot across hedged fields, he makes for the gate in the hedge ahead of him first (never through the bank). A
      // vehicle too (GROUND-4), and over a bridge where the river is in her way (GROUND-6); her place is never on a bank
      // nor in the river.
      if (veh && m.deck && this.ford) this.onward(sq, m);
      if (veh && (this.b.hedges.length || this.wet) && !(m.role === 'lorry' && sq.hop !== undefined)) { if (!m.deck) this.offBank(sq, m); if (this.ford) this.offFord(m); else if (this.wet) this.offWater(m); }
      const gaps = this.b.gates.length > 0 || this.b.lanes.length > 0;
      let gap = MOVING.has(m.pose) && (veh ? (gaps || this.wet) : gaps) ? this.via(sq, m) : null;
      // (a corner of her way, not her place: what stands there she goes round, and doesn't halt short of)
      let corner = !!gap && !m.deck && !m.lined && !!m.legs?.length && m.legs[0].k === undefined && gap[0] === m.legs[0].x && gap[1] === m.legs[0].y;
      // (and round the 3D field's houses on the way there, by their corners)
      if (this.houses && m.v > 0 && MOVING.has(m.pose) && !m.deck && m.pose !== 'mounted') {
        const tail = gap ? null : this.toTail(sq, m);
        gap ??= tail;
        const [tx, ty] = gap ?? m.spot, anyWay = sq.phase === 'flee' || !!m.astray, hulks = this.clearsHulls(sq, m);
        let p = this.roundTo(m, tx, ty, anyWay, hulks);
        // (no way round the vehicles alone, one parked in the very gate he makes for: he squeezes by)
        if (hulks && p && p[0] === m.x && p[1] === m.y) { m.turn = undefined; p = this.roundTo(m, tx, ty, anyWay); }
        // (on foot, and his place behind a long row of houses: he takes his place on this side of it; left behind by his
        // block he comes after it by whatever way there is: called on and halted by turns he ran on the spot at the wall)
        // (her tail stands against something: he climbs in from where he is)
        if (p && p[0] === m.x && p[1] === m.y) { if (tail) m.turn = undefined; else m.spot = p; gap = null; } else if (p) { gap = p; corner = true; }
      }
      // (and round the big trees on the way there, but on a bridge: wind)
      const bend = veh && this.trunks && !m.deck && m.v > 0 && MOVING.has(m.pose) && !(m.role === 'lorry' && sq.hop !== undefined) ? this.wind(sq, m, gap ?? m.spot) : null, via = bend ?? gap;
      if (!veh) m.bend = via ? [via[0], via[1]] : undefined;
      const dx = (via ? via[0] : m.spot[0]) - m.x, dy = (via ? via[1] : m.spot[1]) - m.y, d = Math.hypot(dx, dy);
      if (m.v > 0 && (d > 0.05 || MOVING.has(m.pose))) {
        // A step toward his spot, turning toward it as fast as he can turn; a last step under 5 cm still arrives (no tank
        // drives on the spot).
        let s = Math.min(d, m.v * DT);
        // (hulls apart, AI-2: a vehicle's way round the others, and how far she may go: steer)
        let sw: number | undefined, cap = Infinity, stop = false;
        if (d > 0.3) {
          let way = Math.atan2(dx, dy);
          if (!veh && this.b.crossing) { const by = this.byHedge(m, dx, dy, d); if (by !== undefined) sw = way = by; }
          if (veh && this.hullGrid) { const st = this.steer(sq, m, way, d, !bend && !corner); if (st.way !== way) sw = way = st.way; cap = st.cap; stop = st.stop; }
          // A tank whose next place is behind her backs into it, her front to the enemy (never her thin rear).
          if (m.role === 'tank' && m.pose === 'drive' && (bend ? Math.hypot(m.spot[0] - m.x, m.spot[1] - m.y) : d) < 30 && !m.deck && !m.lined && Math.abs(wrap(way - m.face)) > 1.9) { m.pose = 'reverse'; m.v = Math.min(m.v, 4); s = Math.min(d, m.v * DT); }
          const want = way + (m.pose === 'reverse' ? Math.PI : 0), f0 = m.face;
          // (among big trees she eases onto her way: turned at her full rate she swung over it and back with every new point)
          m.face = turnTo(m.face, want, veh && this.trunks ? Math.min(rate, DR.trunks.ease * STEPS * Math.abs(wrap(want - m.face)) + 0.002) : rate);
          // He turns before he goes: a man about-turns on the spot, a tank, a lorry or a gun slows while her nose is off
          // her way and pivots where it is far off: no one walks backward or crabs.
          const c = Math.cos(wrap(want - m.face));
          // (among big trees she slows the more, or her tail would swing into one: bend)
          s = Math.min(d, m.v * DT * (c <= 0 ? 0 : veh ? Math.max(bend ? c ** DR.trunks.slow : c, 0.15) : c));
          // A lorry slows in a turn, so the men seated in her bed (swung about her middle as she turns) go no further a
          // step than she can.
          if (m.role === 'lorry') s = Math.min(s, Math.max(0, 16 * DT - 0.85 * Math.abs(wrap(m.face - f0))));
        }
        // A tank gathers way as a tank does: no faster this step than TANK_GAIN past the way she has on.
        if (m.role === 'tank') s = Math.min(s, ((m.way ?? 0) + TANK_GAIN * DT) * DT);
        // Through the hedges (LAND.crossing): he climbs a standing bank slowly, each man at his own pace, and runs through
        // a gap in it.
        if (this.b.crossing && !veh && s > 0) { const c = this.b.climbAt(m.x, m.y, this.trodden); if (c < 1) s *= Math.min(1, c * (0.75 + 0.5 * roll(this.seed, u.id, m.n, 601))); }
        if (stop) { s = 0; m.spot = [m.x, m.y]; }
        else { s = Math.min(s, cap); if (sw !== undefined && s >= d - 1e-9) s = Math.max(0, d - 0.06); }
        if (d > 0 && !stop) {
          let ux = sw !== undefined ? Math.sin(sw) : dx / d, uy = sw !== undefined ? Math.cos(sw) : dy / d;
          // (round a big tree she goes where her nose points, not sideways toward her next point: never into the river)
          if (bend) {
            const way = Math.atan2(ux, uy), nose = way + clamp(wrap((m.pose === 'reverse' ? m.face + Math.PI : m.face) - way), -DR.trunks.nose, DR.trunks.nose);
            if (!this.river(m.x + Math.sin(nose) * s, m.y + Math.cos(nose) * s)) { ux = Math.sin(nose); uy = Math.cos(nose); }
          }
          // On foot and short of his place, he steps round a mate closer than SPACE.men ahead of him or beside his way: his
          // way bends (at most a third of a right angle; the room pass keeps their places apart). Only the push across his
          // way bends it; a mate dead ahead (two men running in file for far places) sends him out by a side of his own.
          // Where their ways cross (a loader whose place is on the far side of his running gunner), the lesser man (the
          // later in his section, the key man never) checks his pace and lets the other by; but one who only crawls or creeps
          // on (under SPACE.pass of his own pace) he steps past, or he would go at his elbow all the way.
          if (crowd && !veh && s > 0.02 && s < d - 1e-9 && MOVING.has(m.pose)) {
            let rx = 0, ry = 0, slow = 1, lim = Math.PI / 6;
            const cx = Math.floor(m.x / SPACE.cell), cy = Math.floor(m.y / SPACE.cell);
            for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const q of crowd.get((cx + i) * 65536 + cy + j) ?? NOBODY) {
              if (q === m || q.fell !== undefined) continue;
              const ox = m.x - q.x, oy = m.y - q.y;
              if (!nearer(ox, oy, SPACE.men)) continue;
              const od = Math.hypot(ox, oy);
              if (ox * ux + oy * uy > 0.5 * od) continue; // behind him: no matter
              const w = (SPACE.men - od) / SPACE.men, along = od > 1e-6 ? (ox * ux + oy * uy) / od : -1;
              let px = od > 1e-6 ? ox / od - along * ux : 0, py = od > 1e-6 ? oy / od - along * uy : 0;
              const pl = Math.hypot(px, py);
              if (pl < 0.2) { const side = roll(this.seed, u.id, m.n, 59) < 0.5 ? 1 : -1; px = uy * side; py = -ux * side; }
              else { px /= pl; py /= pl; }
              rx += px * w; ry += py * w;
              const mj = m.j ?? 0, qj = q.j ?? 0;
              if (q.v > 0 && (q.went ?? 0) < SPACE.pass * m.v) lim = Math.PI / 3;
              else if (ox * ux + oy * uy < 0 && (mj > qj || (mj === qj && m.n > q.n))) slow = Math.min(slow, Math.max(0.35, od / SPACE.men));
            }
            s *= slow;
            if (rx || ry) {
              let bx = ux + rx * 1.5, by = uy + ry * 1.5;
              const bl = Math.hypot(bx, by) || 1; bx /= bl; by /= bl;
              const turnBy = Math.atan2(ux * by - uy * bx, ux * bx + uy * by), a = clamp(turnBy, -lim, lim);
              const ca = Math.cos(a), sa = Math.sin(a);
              [ux, uy] = [ux * ca - uy * sa, ux * sa + uy * ca];
            }
          }
          const nx = m.x + ux * s, ny = m.y + uy * s;
          if (veh && this.b.crossing && this.b.hedges.length) this.tread(m.x, m.y, nx, ny);
          // (men who leave the field: a routing block's men run on past its edge, as its middle does, and never halt on it)
          const on = this.exits && sq.phase === 'flee';
          // (and one a rout carried past it whose block then rallied comes back onto the field on his own feet: he is
          // never put back on it in one step, nor sent further out; leftEdge)
          const [ylo, yhi] = this.exits ? this.leftEdge(m) : [1, f.h - 1];
          m.x = clamp(nx, 1, f.w - 1); m.y = on ? ny : clamp(ny, ylo, yhi);
          // At the field's edge he can go no further that way: he halts there (no one marches on the spot against it).
          if (!on && s > 0.05 && Math.hypot(nx - m.x, ny - m.y) > 0.8 * s && MOVING.has(m.pose)) { m.spot = [m.x, m.y]; this.arrive(sq, m); }
        }
        // (in line for a bridge, up to those before her: her hull along the road)
        if (m.road1 !== undefined && d < 0.3 && m.role === 'tank') m.face = turnTo(m.face, m.road1, rate);
        if ((stop || s >= d - 1e-9) && !via && MOVING.has(m.pose) && m.role !== 'lorry' && sq.phase !== 'column' && sq.phase !== 'limbered' && sq.boarding === undefined) this.arrive(sq, m);
      } else {
        // Still: toward what he fires at, else toward the enemy, turning as he can.
        m.turn = undefined;
        let want: number | undefined;
        let turn = rate;
        // (support teams at work: a gunner keeps his tripod laid on the middle of his share as his fire sweeps it, a
        // bearer on the watch his flank)
        if (m.lay !== undefined) { want = m.lay; if (CREWED.has(m.role)) turn = Math.min(rate, DR.teamwork.sweep.turn * DT); }
        // (tanks with minds of their own: her hull to the enemy her own way, her turret on her target)
        else if (m.road1 !== undefined) want = m.road1;
        else if (m.hull !== undefined) want = m.hull;
        else if (m.aim) want = bearing(m.x, m.y, m.aim[0], m.aim[1]);
        else if (m.v === 0 && fighting(u)) {
          if (e === undefined) e = this.threat(u);
          if (e) want = bearing(m.x, m.y, e.x, e.y);
          // Squad life: a man watching looks his own way round his arc, turning as a man looks, not as he snaps to a target.
          if (this.life && want !== undefined && WATCHING.has(m.pose) && !veh && !CREWED.has(m.role) && m.role !== 'holder') { want += this.scan(sq, m); turn = Math.min(rate, DR.life.scan.rate * DT); }
        }
        // (Men in lorries: a lorry standing never pivots where she stands; the 3D game faces her the way she drove, and her
        // men get down behind her as it shows her)
        if (want !== undefined && !(this.b.trucks && m.role === 'lorry')) m.face = turnTo(m.face, want, turn);
      }
      // Never far from his block: the block is the truth (the rules' box, and a margin round it). Left outside it, where
      // the block turned or went on without him, he runs back into it on his own feet (his tracks, its wheels), facing
      // his way: never thrown, never dragged. Only the block's going carries him, and only beyond the ring round its box
      // (a turn of the box never moves the ring).
      // (Men in lorries: a lorry stands where she is while her men get down over her tailboard, and HOP.clear more while
      // they clear her tail, the block's box or no)
      if (m.role === 'lorry' && (sq.hop !== undefined || (sq.left !== undefined && t < sq.left + HOP.clear && sq.phase !== 'flee'))) return;
      // (nor out of his place in the trench, a step past the box's edge: digIn)
      if (m.dig !== undefined) { m.late = m.astray = undefined; return; }
      const extra = m.role === 'lorry' ? 120 : 0;
      // (squad life: each man on foot his own few metres of slack, so a line the block leaves behind gets up man by man)
      const slack = this.life && !veh && !CREWED.has(m.role) ? DR.life.react.leash * roll(this.seed, u.id, m.n, 153) : 0;
      const here: [number, number] = [m.x, m.y], in1 = this.leash(sq, here, extra + slack);
      if (in1 === here) { m.late = m.astray = undefined; return; } // inside it, as he nearly always is
      const gd = Math.hypot(in1[0] - m.x, in1[1] - m.y);
      if (gd === 0) return;
      m.astray = gd > 2;
      // (stood aside for a vehicle, he waits till she is by: called on from here and halted there by turns, he ran on the spot)
      if (m.aside) return;
      const fast = m.role === 'tank' ? tankTop(sq) : veh ? 16 : m.pose === 'ride' || m.pose === 'mounted' ? 14 : CATCH_UP, need = m.late ? fast : Math.min(fast, Math.max(3, sq.speed * 1.25));
      // Mounting again, he makes for his lorry or his horse, wherever the block has got to (board).
      const own = m.role !== 'holder' && m.pose !== 'ride' && m.pose !== 'mounted' && sq.boarding === undefined;
      // Well outside, he makes for his own place in the block as it is now (men making for the box's nearest point
      // would bunch on it); just outside, for his spot brought inside.
      if (own && gd > 2 && m.role !== 'lorry') {
        // (an armoured car or an AA vehicle: the place she keeps by the block she goes with, as outriders last gave it her)
        if (m.role === 'tank') { if (!sq.esc) m.slotAt = this.tankPlace(sq, m); }
        else {
          const [a, l] = this.slot(sq, m, sq.phase === 'rest' ? 'rest' : 'line');
          m.slotAt = toWorld(u, sq.phase === 'deploy' || sq.phase === 'bound' ? sq.front ?? u.face : u.face, a, l);
        }
        m.spot = this.leash(sq, m.slotAt, -4);
      } else if (sq.boarding === undefined) m.spot = this.leash(sq, m.spot, extra ? extra - 4 : -4);
      // A tank backs into a place close behind her (no faster than 4), as in walk's own switch.
      const back = (p: [number, number]): boolean => m.role === 'tank' && !m.deck && !m.lined && Math.hypot(p[0] - m.x, p[1] - m.y) < 30 && Math.abs(wrap(Math.atan2(p[0] - m.x, p[1] - m.y) - m.face)) > 1.9;
      if (own && (!MOVING.has(m.pose) ? gd > 0.05 : gd > 2 && m.v < (m.pose === 'reverse' ? Math.min(need, 4) : need))) {
        // Running to catch up, never sliding over the ground lying down.
        if (gd <= 2 || m.role === 'lorry') m.spot = this.leash(sq, m.slotAt, extra ? extra - 4 : -4);
        m.aim = undefined; m.hidden = undefined;
        const rev = back(m.spot);
        m.v = rev ? Math.min(need, 4) : need;
        m.pose = rev ? 'reverse' : m.role === 'tank' || m.role === 'lorry' ? 'drive' : m.role === 'gun' ? 'towed' : sq.phase === 'flee' ? 'flee' : m.pose === 'run' || m.pose === 'advance' ? m.pose : sq.phase === 'bound' || sq.phase === 'fight' ? 'advance' : 'run';
        m.until = t + 1;
      }
      // A lorried man or a trooper may be further out (running to his lorry or his horse) before the ring takes him.
      // (Men in lorries: a lorried man may be HOP.ring further out again, so one just down off a lorry left standing behind
      // the block, as it stands while its men get down, runs after it on his feet and is never carried off the tailboard)
      this.ring(sq, m, extra || (u.kind === 'mot' || u.kind === 'cav' ? RIDERS_RING + (this.b.trucks && u.kind === 'mot' && m.role !== 'lorry' ? HOP.ring : 0) : 0));
    };
    for (const m of sq.veh) step(m);
    for (const m of sq.men) {
      if (m.fell !== undefined) { m.went = 0; continue; }
      // A bearer on a carry goes his own way (litters).
      if (m.job) continue;
      // Aboard: he sits in his seat in his lorry, wherever it goes (in the stride he climbs in, from beside it to his seat).
      if (m.pose === 'mounted' && (u.kind === 'mot' || m.role === 'crew') && sq.veh.length) {
        // (Men in lorries: on his way down over her tailboard he is already where he will stand behind her, unseen: the 3D
        // game walks him there, and so takes him up there as he is on his feet)
        const lorry = this.lorryOf(sq, m), x0 = m.x, y0 = m.y, p = m.off ? this.landing(sq, m) : this.seat(sq, m);
        m.x = p[0]; m.y = p[1]; m.face = turnTo(m.face, lorry.face, TURN.foot * DT); m.went = m.off ? 0 : Math.hypot(m.x - x0, m.y - y0) / DT; m.spot = p; m.v = lorry.v;
        continue;
      }
      // Mounting again: to his lorry or his horse, wherever it is now; up once within a stride of it.
      if (sq.boarding !== undefined && m.role !== 'holder' && !CARRIED.has(m.pose) && this.stands(sq, m)) {
        const at = this.mountAt(sq, m);
        if (at) {
          const x0 = m.x, y0 = m.y;
          m.spot = at;
          step(m);
          if (Math.hypot(at[0] - m.x, at[1] - m.y) < (u.kind === 'mot' ? MOUNT.climb : MOUNT.saddle)) {
            if (this.mayMount(sq, m)) {
              // Up: into the lorry (he has run to his seat in her bed), or into the saddle where he stands by his horse.
              m.pose = u.kind === 'mot' ? 'mounted' : 'ride'; m.v = 0; m.aim = undefined; m.cover = 'none';
              if (u.kind === 'mot') { m.x = at[0]; m.y = at[1]; m.went = Math.hypot(m.x - x0, m.y - y0) / DT; }
              m.spot = [m.x, m.y];
            } else if ((m.went ?? 0) < 0.5 && MOVING.has(m.pose)) { m.pose = 'wait'; m.v = 0; m.spot = [m.x, m.y]; }
            // (else he runs on beside it till it halts)
          }
          continue;
        }
      }
      step(m);
    }
    // The spotter's pair, with another block: up to its place at a run, the last stretch crawling, then watching.
    if (sq.fo) for (const m of sq.fo) {
      const dx = m.spot[0] - m.x, dy = m.spot[1] - m.y, d = Math.hypot(dx, dy);
      m.went = 0;
      if (m.v > 0) {
        let s = Math.min(d, m.v * DT);
        if (d > 0.3) { const want = Math.atan2(dx, dy); m.face = turnTo(m.face, want, TURN.foot * DT); s *= Math.max(0, Math.cos(wrap(want - m.face))); }
        if (d > 0) { m.x += (dx / d) * s; m.y += (dy / d) * s; m.went = s / DT; }
        if (s >= d - 1e-9) { m.v = 0; m.pose = m.k === 200 ? 'observe' : 'wait'; m.until = t + 1; }
      } else if (m.aim) m.face = turnTo(m.face, bearing(m.x, m.y, m.aim[0], m.aim[1]), TURN.foot * DT);
      if (this.houses) this.clearOf(m, m.x, m.y);
    }
  }

  /**
   * A lorried man bound for his seat: his lorry's tail first (landing), to climb in there, never through her side: close by
   * her (TAIL_WAY) he goes along her side to her back corner and round it. Null once he is at her tail, or in her.
   */
  private toTail(sq: Squad, m: Man): [number, number] | null {
    if (sq.boarding === undefined || sq.u.kind !== 'mot' || VEHICLE.has(m.role) || !sq.veh.length) { if (m.climbs) m.climbs = undefined; return null; }
    const v = this.lorryOf(sq, m), [L, W] = this.hullOf(sq, v), f = this.hullFace(v), ox = m.x - v.x, oy = m.y - v.y, sn = Math.sin(f), cs = Math.cos(f);
    const on = ox * sn + oy * cs, l = ox * cs - oy * sn, across = Math.abs(l), T = TAIL_WAY;
    // (in her bed, or behind her and no further out than her sides: in he goes, though a mate shoulders him over her side)
    m.climbs = on < L / 2 && on > -HOP.tail - 1 && across < W / 2 + (m.climbs ? T.by : 0);
    if (m.climbs) return null;
    if (on > -L / 2 - 0.1 && on < L / 2 + T.by && across < W / 2 + T.by) {
      const s = l < 0 ? -1 : 1, out = W / 2 + T.out, at = on > L / 2 && across < W / 2 + T.out / 2 ? L / 2 + 0.1 : -L / 2 - T.past;
      return [v.x + at * sn + s * out * cs, v.y + at * cs - s * out * sn];
    }
    return this.landing(sq, m);
  }

  /** Whether a man on foot keeps clear of the vehicles that stand and the wrecks: all but gun crews about their gun, and lorried men climbing in. */
  private clearsHulls(sq: Squad, m: Man): boolean {
    return !VEHICLE.has(m.role) && sq.u.kind !== 'art' && !CARRIED.has(m.pose) && (sq.boarding === undefined || sq.u.kind === 'cav' || this.toTail(sq, m) !== null);
  }

  /** Whether a point lies in a vehicle that stands or a wreck, or within a man's breadth of it. */
  private inHull(x: number, y: number): boolean {
    const g = this.hullGrid;
    if (!g) return false;
    const cx = Math.floor(x / 10), cy = Math.floor(y / 10), r = CLEAR.by.r;
    for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const h of g.get((cx + i) * 65536 + cy + j) ?? NOBODY) {
      if (!Drill.rests(h)) continue;
      const f = this.hullFace(h.m), sn = Math.sin(f), cs = Math.cos(f), ox = x - h.m.x, oy = y - h.m.y;
      if (Math.abs(ox * sn + oy * cs) < h.l + r && Math.abs(ox * cs - oy * sn) < h.w + r) return true;
    }
    return false;
  }

  /** Where he makes for next on his way to a point where houses stand in it (Houses.next), a vehicle never by the river's edge: null, straight there. */
  private roundTo(m: Man, x: number, y: number, on = false, hulks = false): [number, number] | null {
    const F = VEHICLE.has(m.role) ? this.ford : undefined;
    return this.houses!.next(m, m.x, m.y, x, y, VEHICLE.has(m.role) ? girthOf(m) : hulks ? (on ? CLEAR.goneBy : CLEAR.by) : on ? CLEAR.gone : CLEAR.man, F ? (a, b) => F.bars(a, b) : undefined);
  }

  /**
   * Keeps a man, a vehicle or a gun out of the 3D field's houses and stone walls (solidsOn; GROUND-5, GROUND-13): one inside
   * a house's box, or within his breadth of its wall, is put out by its nearest face, and a man at rest in a stone wall's
   * line on his own side of it (a man on the move steps over a wall, as a man does); a spot of his inside a house is brought
   * out to its face. The way round a house is Houses.next's, so on his feet he hardly ever touches one. Given where he
   * stood as the step began, he gets no further from there than he walked, or than COME_OUT: one who finds himself deep in
   * a house comes out of it over some steps, never at a jump. Looks only.
   */
  private clearOf(m: Man, x0?: number, y0?: number): void {
    if (!this.houses || m.fell !== undefined || m.job || m.pose === 'mounted') return;
    const H = this.houses!, r = girthOf(m).r, still = !(MOVING.has(m.pose) && m.v > 0), at = H.out(m.x, m.y, r, still);
    if (at && (at[0] !== m.x || at[1] !== m.y)) {
      if (x0 !== undefined && y0 !== undefined) {
        const most = Math.max(Math.hypot(m.x - x0, m.y - y0), COME_OUT * DT), d = Math.hypot(at[0] - x0, at[1] - y0);
        if (d > most) { at[0] = x0 + ((at[0] - x0) * most) / d; at[1] = y0 + ((at[1] - y0) * most) / d; }
      }
      m.x = at[0]; m.y = at[1];
    }
    // (and where he is going, if it is inside a house: to its face)
    this.clearSpot(m, r, still);
  }

  /**
   * The place nearest to p from where a gun's shells clear the houses in front of her (GUN_LANE), or one of those with the
   * most of her front clear.
   */
  private openLane(sq: Squad, g: Man, p: [number, number], [dx, dy] = this.threatDir(sq)): [number, number] {
    const H = this.houses;
    if (!H) return p;
    const G = GUN_LANE, way = Math.atan2(dx, dy), [px, py] = right(way), r = girthOf(g).r;
    const shut = (x: number, y: number): number => [0, G.fan, -G.fan].reduce((n, a, i) => n + (H.meets(x, y, x + Math.sin(way + a) * G.long, y + Math.cos(way + a) * G.long, 0.5) ? (i ? 1 : 3) : 0), 0);
    let best = p, least = shut(p[0], p[1]);
    if (!least) return p;
    const at: [number, number, number][] = [];
    for (const on of G.on) for (let by = -G.by; by <= G.by; by += G.step) at.push([p[0] + px * by + dx * on, p[1] + py * by + dy * on, Math.hypot(by, on)]);
    for (const q of at.sort((a, b) => a[2] - b[2])) {
      const [x, y] = this.leash(sq, [q[0], q[1]], -4), out = H.out(x, y, r, true);
      if ((out && (out[0] !== x || out[1] !== y)) || LAND.pace.foot[groundOf(this.b.field, x, y)] <= 0 || this.river(x, y)) continue;
      if (this.up(sq).some((o) => o !== g && o.role === 'gun' && nearer(o.spot[0] - x, o.spot[1] - y, G.apart))) continue;
      const n = shut(x, y);
      if (n < least) { best = [x, y]; least = n; if (!n) break; }
    }
    return best;
  }

  /** Where he is going, brought out of a house, and out of a stone wall's line where 'walls' says so (Houses.out). */
  private clearSpot(m: Man, r: number, walls: boolean): void {
    const to = this.houses!.out(m.spot[0], m.spot[1], r, walls);
    if (to && (to[0] !== m.spot[0] || to[1] !== m.spot[1])) m.spot = to;
  }

  /** A place in a box's own frame: along its length, across it. */
  private inBox(b: Box, p: readonly [number, number]): [number, number] {
    const dx = p[0] - b.x, dy = p[1] - b.y;
    return [dx * b.c + dy * b.s, -dx * b.s + dy * b.c];
  }

  /** Every man of a block (its vehicles, its spotters) put clear of the houses and walls where they stand (clearOf). */
  private clearAll(sq: Squad): void {
    if (!this.houses) return;
    // (a battery's guns first, each with the men about her: they stand where no house is in front of them)
    if (sq.u.kind === 'art') for (const g of sq.men) {
      if (g.role !== 'gun' || g.pose !== 'deployed') continue;
      const [x, y] = this.openLane(sq, g, [g.x, g.y]), dx = x - g.x, dy = y - g.y;
      if (dx || dy) for (const m of sq.men) if (m === g || (m.j !== undefined && (m.sec ?? m.k) === g.k)) { m.x += dx; m.y += dy; m.spot = [m.spot[0] + dx, m.spot[1] + dy]; }
    }
    for (const m of sq.men) this.clearOf(m);
    for (const m of sq.veh) this.clearOf(m);
    if (sq.fo) for (const m of sq.fo) this.clearOf(m);
  }

  /** The ring round the block's box: the routing block's (its men scatter wider), so when it rallies they come in on their feet. */
  private ring(sq: Squad, m: Man, extra: number): void {
    const u = sq.u, mrg = 70 + extra, R = Math.hypot(u.w / 2 + mrg, u.d / 2 + mrg), cx = m.x - u.x, cy = m.y - u.y, r = Math.hypot(cx, cy);
    if (r <= R) { m.behind = undefined; return; }
    if (m.behind) return; // (he lay while they went on: back on his own feet, never thrown)
    const x = u.x + (cx * R) / r, y = u.y + (cy * R) / r;
    // (a vehicle is never carried over the river, GROUND-6: she comes round by her bridge, unless she is far behind)
    // (nor ever, where the 3D game's bridges are known: she comes over one on her own tracks or wheels, and where none
    // stands she stays on her bank, for the ring drew her into the water at its edge, a step at a time)
    if (this.ford && VEHICLE.has(m.role) && ((this.ford.runs.length && (m.deck || m.late)) || !this.ford.clear(m.x, m.y, x, y))) return;
    if (this.wet && VEHICLE.has(m.role) && r < R + DR.ways.ringRiver && !this.clearLeg(m.x, m.y, x, y, 0)) return;
    m.x = x; m.y = y;
  }

  // ---- Big trees (release 2): the vehicles go round the trunks they cannot push over ----------------------------------

  /** The radius of the thickest trunk she pushes over (DR.trunks): by her size on tracks, little on wheels, a gun none. */
  private pushes(sq: Squad, m: Man): number {
    let r = this.pushOf.get(m);
    if (r === undefined) {
      const K = DR.trunks, ml = m.ml?.split('|')[0], wheels = m.role === 'lorry' ? !ml || K.soft.includes(ml) : !!ml && K.soft.includes(ml);
      const [L, W] = this.hullOf(sq, m);
      r = m.role === 'gun' && !ml ? 0 : wheels ? K.wheels : K.tracks * clamp(Math.sqrt((L * W) / K.size), K.least, K.most);
      this.pushOf.set(m, r);
    }
    return r;
  }

  /** Whether a point is in the river, for a vehicle: as the 3D game drew it where its bridges are known (decksOn), else by the rules' squares. */
  private river(x: number, y: number): boolean {
    return this.ford ? this.ford.wet(x, y) : this.wet && riverAt(groundOf(this.b.field, x, y));
  }

  /** A trunk in a lane or a gate of the hedge goes over with the bank as she comes through: she passes it by only where that is easy. */
  private laneTrunk(i: number): boolean {
    const T = this.trunks!, x = T.x[i], y = T.y[i], R = LAND.crossing.width / 2 + T.r[i];
    for (const l of [this.b.lanes, this.b.gates]) for (const g of l) if (Math.abs(g.x - x) < R && Math.abs(g.y - y) < R) return true;
    return false;
  }

  /** Where she stands for a place: it, or the nearest clear of the big trees as she faces with her block. */
  private stand(sq: Squad, m: Man, p: [number, number]): [number, number] {
    const T = this.trunks, f = this.b.field;
    if (!T) return p;
    const [L, W] = this.hullOf(sq, m), o = T.off(p[0], p[1], sq.u.face, L / 2 + DR.trunks.stand, W / 2 + DR.trunks.stand, this.pushes(sq, m), 12);
    return o ? [clamp(p[0] + o[0], 1, f.w - 1), clamp(p[1] + o[1], 1, f.h - 1)] : p;
  }

  /**
   * The next point on her way round the big trees between her and where she makes for, or null where the straight way is
   * clear. She looks DR.trunks.look metres on; a way once found she keeps, its side of each tree with it, and only adds to
   * its end as her place moves on with her block: she looks for a new one where that end no longer leads there.
   */
  private wind(sq: Squad, m: Man, to: readonly [number, number]): [number, number] | null {
    const T = this.trunks!, K = DR.trunks, f = this.b.field, dx = to[0] - m.x, dy = to[1] - m.y, d = Math.hypot(dx, dy);
    if (d < 0.5) { m.wind = undefined; return null; }
    const W = this.hullOf(sq, m)[1], half = W / 2 + K.side, lim = this.pushes(sq, m), look = Math.min(d, K.look);
    let w = m.wind;
    // (the end of what she looks at, off any trunk; past the field's edge where she is leaving it, or it would lie behind her)
    const end = (): [number, number] => {
      const [x, y] = T.clear(m.x + (dx / d) * look, m.y + (dy / d) * look, half + 0.1, lim);
      return [clamp(x, 1, f.w - 1), m.lv !== undefined ? y : clamp(y, 1, f.h - 1)];
    };
    const open = (x0: number, y0: number, p: readonly [number, number]): boolean =>
      T.leg(x0, y0, p[0], p[1], half, lim, w?.thru) && (!this.wet || (this.ford ? this.ford.clear(x0, y0, p[0], p[1]) : this.clearLeg(x0, y0, p[0], p[1], half))) && (!this.b.hedges.length || !this.b.hedgeMeet(x0, y0, p[0], p[1]));
    if (w) {
      // Past a point, or the next one straight ahead already: on to that.
      while (w.pts.length && (Math.hypot(w.pts[0][0] - m.x, w.pts[0][1] - m.y) < 0.8 || (w.pts.length > 1 && open(m.x, m.y, w.pts[1])))) w.pts.shift();
      if (!w.pts.length) w = m.wind = undefined;
      else if (farther(to[0] - w.to[0], to[1] - w.to[1], K.again)) {
        const last = w.pts[w.pts.length - 1], was = w.pts.length > 1 ? w.pts[w.pts.length - 2] : [m.x, m.y], e = end();
        const on = (e[0] - last[0]) * (last[0] - was[0]) + (e[1] - last[1]) * (last[1] - was[1]) > 0 && w.pts.length < 8;
        if (on && open(last[0], last[1], e)) { w.pts.push(e); w.to = [to[0], to[1]]; }
        else w = m.wind = undefined;
      }
    }
    // (never through a house: 'to' lies clear of them, roundTo, but a way found from elsewhere, or for another place, may not)
    const shut = (p: readonly [number, number]): boolean => this.houses?.meets(m.x, m.y, p[0], p[1], girthOf(m).r) === true;
    if (w && shut(w.pts[0])) w = m.wind = undefined;
    if (!w) {
      const e = end();
      if (T.leg(m.x, m.y, e[0], e[1], half, lim)) return null;
      const found = this.windFrom(m, e, half, lim);
      if (!found) return null;
      w = m.wind = shut(found.pts[0]) && !shut(to) ? { pts: [[to[0], to[1]]], thru: new Set(), to: [to[0], to[1]] } : { ...found, to: [to[0], to[1]] };
    }
    return w.pts[0];
  }

  /** Her way round the big trees to a point (Trunks.way): over no river, and through a bank or a house only where nothing else is left. */
  private windFrom(m: Man, e: [number, number], half: number, lim: number): { pts: [number, number][]; thru: Set<number> } | undefined {
    const b = this.b, f = b.field, x0 = Math.min(m.x, e[0]) - 16, x1 = Math.max(m.x, e[0]) + 16, y0 = Math.min(m.y, e[1]) - 16, y1 = Math.max(m.y, e[1]) + 16;
    // The banks, the ways through them and the houses about her.
    const segs = new Set<number[]>(), g = this.bankSegs(), R = half + 0.5;
    if (g) for (let c = Math.floor(x0 / 25); c <= Math.floor(x1 / 25); c++) for (let r = Math.floor(y0 / 25); r <= Math.floor(y1 / 25); r++) for (const s of g.get(c * 4096 + r) ?? []) segs.add(s);
    const banks = [...segs], ways = banks.length ? [...b.gates, ...b.lanes].filter((q) => q.x > x0 && q.x < x1 && q.y > y0 && q.y < y1) : [];
    const houses = this.boxes.filter((q) => !q.wall && Math.abs(q.x - (x0 + x1) / 2) < (x1 - x0) / 2 + q.hl && Math.abs(q.y - (y0 + y1) / 2) < (y1 - y0) / 2 + q.hl);
    const ground = this.wet || banks.length || houses.length ? (x: number, y: number): 'river' | 'house' | 'bank' | null => {
      if (this.river(x, y)) return 'river';
      for (const q of houses) { const [u, v] = this.inBox(q, [x, y]); if (Math.abs(u) < q.hl + half && Math.abs(v) < q.hd + half) return 'house'; }
      for (const s of banks) {
        const dx = s[2] - s[0], dy = s[3] - s[1], l2 = dx * dx + dy * dy, k = l2 > 0 ? clamp(((x - s[0]) * dx + (y - s[1]) * dy) / l2, 0, 1) : 0, qx = s[0] + dx * k - x, qy = s[1] + dy * k - y;
        if (qx * qx + qy * qy < R * R) return ways.some((q) => !farther(q.x - x, q.y - y, R + 0.5)) ? null : 'bank';
      }
      return null;
    } : undefined;
    return this.trunks!.way(m.x, m.y, e[0], e[1], half, lim, DR.trunks.going, ground, banks.length ? (i) => this.laneTrunk(i) : undefined);
  }

  /**
   * After each step: a vehicle touching a big tree is put off it, by the least way and no further than DR.trunks.off a
   * step. One she has driven well into all the same (no way round it) goes over, as the 3D game fells it; and those that
   * have held her DR.trunks.jam seconds are in her way no longer: she drives through them, and the 3D game fells them as
   * she does.
   */
  private offTrunks(sq: Squad, m: Man, x0: number, y0: number): void {
    const T = this.trunks!, K = DR.trunks;
    if (m.fell !== undefined) return;
    // (on a bridge she keeps to her lane: no tree by its ends puts her off it)
    if (m.deck) m.wind = undefined;
    const goes = MOVING.has(m.pose) && m.v > 0, touches = !m.deck && this.putOff(sq, m, K.off * STEPS, m.wind?.thru);
    if (!goes) { m.wind = undefined; m.jam = undefined; return; }
    const [L, W] = this.hullOf(sq, m), lim = this.pushes(sq, m);
    T.fell(m.x, m.y, this.hullFace(m), L / 2, W / 2, lim);
    if (!touches || Math.hypot(m.x - x0, m.y - y0) > 0.05) { if (m.jam !== undefined) m.jam = Math.max(0, m.jam - DT) || undefined; return; }
    m.jam = (m.jam ?? 0) + DT;
    if (m.jam < K.jam) return;
    m.jam = undefined;
    T.give(m.x, m.y, this.hullFace(m), L / 2 + 0.6, W / 2 + 0.3, lim);
  }

  /** Puts a vehicle off the big trees she touches, 'most' metres at the most (the men seated in a lorry with her). Whether she touched any. */
  private putOff(sq: Squad, m: Man, most: number, thru?: ReadonlySet<number>): boolean {
    const f = this.b.field, [L, W] = this.hullOf(sq, m), o = this.trunks!.off(m.x, m.y, this.hullFace(m), L / 2, W / 2, this.pushes(sq, m), most, thru);
    if (!o) return false;
    const x = clamp(m.x + o[0], 1, f.w - 1), y = m.lv !== undefined ? m.y + o[1] : m.y < 0 || m.y > f.h ? m.y : clamp(m.y + o[1], 1, f.h - 1), dx = x - m.x, dy = y - m.y;
    if ((!dx && !dy) || this.river(x, y)) return true;
    m.x = x; m.y = y;
    // (a lorry is drawn facing her way over her last metre of road: being eased off a tree is no part of it)
    if (m.road) m.road = [m.road[0] + dx, m.road[1] + dy];
    if (m.v === 0 || !MOVING.has(m.pose)) m.spot = [x, y];
    if (m.role === 'lorry' && sq.veh.includes(m)) for (const q of sq.men) if (q.pose === 'mounted' && q.fell === undefined && this.lorryOf(sq, q) === m) { q.x += dx; q.y += dy; q.spot = [q.x, q.y]; }
    return true;
  }

  /** A block's vehicles put clear of the big trees where they stand, at once (as the field is laid). */
  private clearTrunks(sq: Squad): void {
    for (const m of sq.men) if (VEHICLE.has(m.role) && m.fell === undefined) this.putOff(sq, m, 12);
    for (const m of sq.veh) if (m.fell === undefined) this.putOff(sq, m, 12);
  }

  /**
   * The 3D field's tree trunks as it laid them (LiveBattle.trunks): x, y, radius at the foot and at chest height of each, metres,
   * one after another. From now on every drawn vehicle goes round those she cannot push over, and those standing now are put clear at once.
   * Looks only: the fight never reads them. A list given again replaces the last. How many were taken.
   */
  trunksOn(list: ArrayLike<number>): number {
    const f = this.b.field, T = new Trunks(list, f.w, f.h);
    this.trunks = T.n ? T : null; this.crossings = [];
    for (const sq of this.squads.values()) { for (const m of [...sq.men, ...sq.veh]) m.wind = undefined; if (this.trunks) this.clearTrunks(sq); }
    if (this.trunks && this.b.t <= 0) for (let i = 0; i < 4; i++) { this.hullsApart(Infinity); this.hullGrid = null; for (const sq of this.squads.values()) this.clearTrunks(sq); }
    return T.n;
  }

  // ---- Trenches (release 2): men dug in stand in them and fire over the bank -------------------------------------------

  /**
   * The places for men in the trenches the 3D field dug (LiveBattle.trenches): x, y, what each is in and which trench it is
   * (digs.ts), one after another. From now on the men of a block dug in there hold their line in them; before the clock
   * has run they stand there at once. Looks only: the fight never reads them. A list given again replaces the last. How
   * many were taken.
   */
  trenchesOn(list: ArrayLike<number>): number {
    const f = this.b.field, D = new Digs<Man>(list, f.w, f.h);
    this.digs = D.n ? D : null;
    for (const sq of this.squads.values()) {
      sq.dig = undefined;
      for (const m of sq.men) m.dig = undefined;
      if (this.digs && this.b.t <= 0) this.digStart(sq);
    }
    return D.n;
  }

  /** Whether a block holds its line in the trenches it dug. */
  private digsIn(sq: Squad): boolean {
    const u = sq.u;
    return u.dug && isFoot(u) && u.kind !== 'cav' && !sq.esc && sq.boarding === undefined && sq.hop === undefined && (u.kind !== 'mot' || sq.down) && live(u)
      && Math.hypot(u.x - u.home[0], u.y - u.home[1]) <= LAND.dug.keep && (sq.phase === 'hold' || sq.phase === 'startline' || sq.phase === 'fight' || sq.phase === 'pinned' || sq.phase === 'rest');
  }

  /** Gives the men of a block dug in their places in its trenches: once, till the block moves off or turns. */
  private digPlaces(sq: Squad): void {
    const D = this.digs!, u = sq.u, was = sq.dig;
    if (was && Math.hypot(u.x - was.x, u.y - was.y) < 4 && Math.abs(wrap(u.face - was.face)) < 0.3) return;
    D.leave(u.id);
    for (const m of sq.men) m.dig = undefined;
    const [rx, ry] = right(u.face), [fx, fy] = fwd(u.face), men: Digger<Man>[] = [], by = new Map<Man, Man[]>(), all = sq.men.filter((m) => this.stands(sq, m));
    const mine = (m: Man): boolean => m.fell === undefined && !m.job && !VEHICLE.has(m.role) && !CREWED.has(m.role) && m.role !== 'holder' && m.role !== 'crew' && m.role !== 'fo';
    for (const m of all) if (mine(m) && m.pr) { const L = this.leadOf(sq, m); if (L && mine(L)) by.set(L, [...(by.get(L) ?? []), m]); }
    const kept = new Set([...by.values()].flat());
    for (const m of all) if (mine(m) && !kept.has(m)) {
      const [a, l] = this.slot(sq, m, 'line'), [x, y] = toWorld(u, u.face, a, l);
      men.push({ who: m, x, y, as: m.role === 'mg' ? 'gun' : m.role === 'officer' ? 'staff' : 'rifle', by: by.get(m) ?? [] });
    }
    // (the block's own two guns before its sections')
    men.sort((a, c) => (a.who.j === undefined ? 0 : 1) - (c.who.j === undefined ? 0 : 1));
    const open = (s: { x: number; y: number }): boolean => { const dx = s.x - u.x, dy = s.y - u.y; return Math.abs(dx * rx + dy * ry) < u.w / 2 + 3 && Math.abs(dx * fx + dy * fy) < u.d / 2 + 3; };
    const got = D.share(u.id, men, open, (m, i) => roll(this.seed, u.id, m.n, i, 811));
    for (const [m, i] of got) m.dig = i;
    sq.dig = { x: u.x, y: u.y, face: u.face, n: got.size, hot: false };
  }

  /** As the field is laid: the men of a block dug in stand in their trenches from the first. */
  private digStart(sq: Squad): void {
    if (!this.digsIn(sq)) return;
    sq.dig = undefined;
    this.digPlaces(sq);
    for (const m of sq.men) if (m.dig !== undefined) { const s = this.digs!.slots[m.dig]; m.x = s.x; m.y = s.y; m.spot = [s.x, s.y]; m.cover = 'works'; }
  }

  /**
   * After each look a block takes, while it holds its line in its trenches: each man at his place in them, whatever place
   * on the works the drill found him, doing there as it told him; one away from it goes there. Not one with work of his
   * own (a stretcher, a tank he lies in wait for, a comrade he helps), nor one gone out to counter-attack.
   */
  private digIn(sq: Squad): void {
    const D = this.digs!, u = sq.u, t = this.b.t;
    if (!this.digsIn(sq)) {
      if (!sq.dig) return;
      D.leave(u.id); sq.dig = undefined;
      for (const m of sq.men) m.dig = undefined;
      return;
    }
    this.digPlaces(sq);
    // (in a fight with the enemy still beyond his rifles' reach they hold their fire, and stand to: fightBook)
    const e = this.threat(u), hold = schoolNums(u.nat).hold ?? BOOK.hold.rifle[this.band(u)];
    sq.dig!.hot = sq.phase === 'pinned' || (sq.phase === 'fight' && !!e && this.b.gap(u, e) <= hold);
    for (const m of sq.men) {
      if (m.dig === undefined) continue;
      if (m.fell !== undefined) { m.dig = undefined; continue; }
      if (m.job || m.hp || m.aside || m.aid !== undefined || m.el === 2 || m.hidden || (m.hunt && m.hunt[0] >= t)) continue;
      const s = D.slots[m.dig], d = Math.hypot(s.x - m.x, s.y - m.y);
      m.spot = [s.x, s.y];
      if (d < 0.3) {
        m.x = s.x; m.y = s.y; m.v = 0; m.cover = 'works';
        if (MOVING.has(m.pose)) { m.pose = 'wait'; m.until = Math.min(m.until, t + 0.5); }
        continue;
      }
      m.aim = undefined; m.until = t + 0.6;
      m.pose = d > 6 ? 'run' : d > 2 ? 'advance' : 'creep'; m.v = d > 6 ? 4.5 : d > 2 ? 3 : 1.6;
    }
  }

  /**
   * How a man at his place in a trench is drawn, whatever the drill has him at on open ground: on his feet at its front
   * wall, his rifle over the bank, firing or standing to; ducked below it for a moment under fire, or with a fresh clip;
   * standing easy while nothing is near. No one lies on its floor nor kneels aiming into its wall.
   */
  private inTrench(sq: Squad, m: Man, o: MenOut): void {
    const s = this.digs?.slots[m.dig!];
    if (!s || Math.hypot(m.x - s.x, m.y - s.y) > 0.35 || CARRIED.has(m.pose) || m.job) return;
    o.c = 'trench';
    const hot = !!sq.dig?.hot;
    switch (o.p) {
      case 'fire_kneel': case 'fire_prone': o.p = 'fire_stand'; break;
      case 'hide': o.p = hot || m.hp ? 'cower' : m.role === 'mg' ? 'fire_stand' : 'idle'; break;
      // (a sentry, a leader and most of the rest stand to; some stand easy, each for a spell of his own)
      case 'wait': case 'creep': case 'crawl':
        o.p = hot ? 'cower' : m.sentry || m.role === 'mg' || roll(this.seed, sq.u.id, m.n, Math.floor(this.b.t / 14 + roll(this.seed, sq.u.id, m.n, 813)), 812) < 0.7 ? 'fire_stand' : 'idle';
        break;
      default: break;
    }
    o.v = 0;
  }

  // ---- What the 3D game reads ---------------------------------------------------------------------------------------

  /**
   * Every block's men, as one side sees them: an enemy block not yet identified (fog, b464(2)) sends none, so the 3D
   * game draws its plain stand. Fallen men stay to the end of the fight where they fell.
   */
  // ---- Rounds: every shot with its odds, landing where it lands ----------------------------------------------------

  /**
   * The rounds fired in the last few seconds (DR.rounds.keep), oldest first, each numbered n in the order fired (read
   * those past the last n you took). As a side sees them where one is given: rounds at an enemy block it does not know
   * are left out, and an unseen shooter is not named.
   */
  rounds(as?: Side): (Round & { n: number })[] {
    const b = this.b, out: (Round & { n: number })[] = [];
    for (const r of this.shots) {
      const on = b.unit(r.on), by = r.by !== undefined ? b.unit(r.by) : undefined;
      if (as !== undefined && on && on.side !== as && !b.known(on)) continue;
      const o = { ...r };
      if (as !== undefined && by && by.side !== as && !b.known(by)) { delete o.by; delete o.k; delete o.j; }
      out.push(o);
    }
    return out;
  }

  /**
   * Each shot of this step (a tank's, a gun's, an anti-tank round, a grenade: a new stamp) becomes a round; and each
   * rifleman and machine gun in a firing pose fires his next shot, burst by burst.
   */
  private fire(sq: Squad): void {
    const u = sq.u, t = this.b.t, R = DR.rounds;
    if (!live(u)) return;
    for (const m of sq.veh.length ? [...sq.men, ...sq.veh] : sq.men) {
      if (m.k < 100 ? !this.stands(sq, m) : m.fell !== undefined) continue;
      if (m.hp) { m.burst = undefined; continue; } // (under a far gun's shell he fires nothing: heeds)
      if (m.shot !== undefined && m.shot !== m.fired) {
        m.fired = m.shot;
        const w: Weapon | undefined = m.role === 'tank' || (m.role === 'gun' && u.team === 'atg') ? 'tank' : m.role === 'gun' ? 'gun' : m.role === 'mortar' ? 'mortar' : m.pose === 'throw_grenade' ? 'grenade' : m.role === 'at' ? 'at' : undefined;
        if (w && m.aim && m.shot > t - DT + 0.05) this.round(sq, m, w, m.aim);
      }
      // A support team's machine gun on its tripod fires long bursts, close together, all the while it is firing; a
      // tank's machine guns (the drill book) bursts at the enemy's foot between her main gun's rounds.
      const hmg = m.role === 'hmg' && m.pose === 'fire', coax = m.role === 'tank' && !!m.coax && m.pose !== 'fire';
      if (m.aim && (hmg || coax || (SMALL_ARMS.has(m.pose) && m.role !== 'at' && !VEHICLE.has(m.role)))) {
        // (support teams at work: a tripod gun's slow fire, or rapid while its own foot go in: DR.teamwork.burst)
        const tw = hmg && this.teamwork, quick = m.rapid !== undefined && t < m.rapid, short = tw && m.short !== undefined && t < m.short;
        const w: Weapon = m.role === 'mg' || hmg || coax ? 'mg' : 'rifle', [lo, hi] = tw ? DR.teamwork.burst[short ? 'low' : quick ? 'rapid' : 'slow'] : hmg ? DR.teams.hmg.burst : R.smallArms[w];
        // Covering his mates' rushes (the drill book): rapid fire.
        const k = tw ? 1 : (coax ? 2 : 1) * (quick ? BOOK.rapid : 1);
        // (a gun low on rounds fires its few short bursts from the start of its brief spell)
        if (m.burst === undefined) m.burst = t + k * (short ? lo * 0.3 : hi) * roll(this.seed, u.id, m.n, t * 10, 41);
        else if (t >= m.burst) {
          if (!coax && !hmg && this.holds(sq, m, m.aim)) continue;
          m.burst = t + k * (lo + (hi - lo) * roll(this.seed, u.id, m.n, t * 10, 42)); this.round(sq, m, w, m.aim);
        }
      } else m.burst = undefined;
    }
  }

  /** Whether a man holds his next burst (LANE): not turned to his target yet, or a friend in the way; he may step across to a clear line then. */
  private holds(sq: Squad, m: Man, aim: [number, number]): boolean {
    const t = this.b.t, dx = aim[0] - m.x, dy = aim[1] - m.y, d = Math.hypot(dx, dy);
    if (d < 1) return false;
    if (Math.abs(wrap(Math.atan2(dx, dy) - m.face)) > LANE.off) { m.burst = t + DT; return true; }
    const far = Math.min(d - 1, LANE.long), tall = Math.max(1, tallOf(m.pose)), o = this.barred(m, sq.u.side, m.x, m.y, dx / d, dy / d, far, tall);
    if (!o) { m.bar = undefined; return false; }
    m.burst = t + LANE.again;
    m.bar ??= t;
    // (one who keeps by a gun, an officer or a tank, or has a window or a trench, keeps his place and waits)
    if (t - m.bar < LANE.wait || (o !== 'house' && o.v > 0) || m.v > 0 || m.pr || m.esc || m.hand || CREWED.has(m.role) || m.cover === 'building' || m.cover === 'works' || sq.boarding !== undefined) return true;
    const side = roll(this.seed, sq.u.id, m.n, 631) < 0.5 ? 1 : -1;
    for (const by of LANE.by) for (const a of [by * side, -by * side]) {
      const x = m.x + (dy / d) * a, y = m.y - (dx / d) * a, p = this.leash(sq, [x, y], -4);
      if (p[0] !== x || p[1] !== y || LAND.pace.foot[groundOf(this.b.field, x, y)] <= 0 || this.houses?.meets(m.x, m.y, x, y, 0.4) || !this.roomAt(m, x, y)) continue;
      const ax = aim[0] - x, ay = aim[1] - y, l = Math.hypot(ax, ay);
      if (this.barred(m, sq.u.side, x, y, ax / l, ay / l, far, tall)) continue;
      const low = tallOf(m.pose) === 0;
      m.spot = [x, y]; m.pose = low ? 'crawl' : tallOf(m.pose) === 2 ? 'walk' : 'creep'; m.v = low ? BODY.pace : 1.4;
      m.until = t + by / m.v + 0.3; m.aim = undefined; m.burst = undefined; m.bar = undefined;
      return true;
    }
    m.bar = t; // (nowhere to go: he looks again in a while)
    return true;
  }

  /** Whether a place is SPACE.men clear of every mate, and of where he is going. */
  private roomAt(m: Man, x: number, y: number): boolean {
    for (const o of this.squads.values()) {
      if (!live(o.u) || !nearer(o.u.x - x, o.u.y - y, Math.hypot(o.u.w, o.u.d) / 2 + RING + 2)) continue;
      for (const q of this.memo(o).stand) if (q !== m && (nearer(q.x - x, q.y - y, SPACE.men) || nearer(q.spot[0] - x, q.spot[1] - y, SPACE.men))) return false;
    }
    return true;
  }

  /**
   * Who of a man's own side is in his line of fire from (x, y) along (ux, uy), 'far' metres out (LANE): a man on his feet
   * or, for one who fires from a knee or lying, on his knee; or a vehicle that is no wreck. Or a house, whosever it is.
   */
  private barred(m: Man, side: Side, x: number, y: number, ux: number, uy: number, far: number, tall: number): Man | 'house' | undefined {
    // (one at a window fires from the house itself)
    if (m.cover !== 'building' && this.houses?.meets(x, y, x + ux * far, y + uy * far, 0)) return 'house';
    const mx = x + (ux * far) / 2, my = y + (uy * far) / 2;
    for (const o of this.squads.values()) {
      if (o.u.side !== side || !live(o.u) || !nearer(o.u.x - mx, o.u.y - my, Math.hypot(o.u.w, o.u.d) / 2 + RING + far / 2)) continue;
      for (const q of this.memo(o).stand) {
        const ox = q.x - x, oy = q.y - y, along = ox * ux + oy * uy;
        if (along < 0.6 || along > far || q === m || Math.abs(ox * uy - oy * ux) > LANE.man || VEHICLE.has(q.role) || CARRIED.has(q.pose) || tallOf(q.pose) < tall) continue;
        return q;
      }
    }
    if (this.hullGrid) for (let i = Math.floor((mx - far / 2 - 5) / 10), i1 = Math.floor((mx + far / 2 + 5) / 10); i <= i1; i++) for (let j = Math.floor((my - far / 2 - 5) / 10), j1 = Math.floor((my + far / 2 + 5) / 10); j <= j1; j++) for (const h of this.hullGrid.get(i * 65536 + j) ?? NOBODY) {
      if (h.fixed || h.sq.u.side !== side || h.m === m) continue;
      // His line in her own frame: along her length and across it.
      const f = this.hullFace(h.m), s = Math.sin(f), c = Math.cos(f), ox = x - h.m.x, oy = y - h.m.y;
      let k0 = 0.3, k1 = far;
      for (const [o, v, e] of [[ox * s + oy * c, ux * s + uy * c, h.l], [ox * c - oy * s, ux * c - uy * s, h.w]]) {
        if (Math.abs(v) < 1e-6) { if (Math.abs(o) > e) k1 = -1; continue; }
        const a = (-e - o) / v, z = (e - o) / v;
        k0 = Math.max(k0, Math.min(a, z)); k1 = Math.min(k1, Math.max(a, z));
      }
      if (k0 < k1) return h.m;
    }
    return undefined;
  }

  /** The enemy block a point is in (or nearest, within 60 m of its ground). */
  private blockAt(side: Side, p: [number, number]): LandUnit | undefined {
    let on: LandUnit | undefined, gap = 60;
    for (const e of this.b.units) {
      if (e.side === side || !live(e)) continue;
      const g = Math.max(0, Math.hypot(e.x - p[0], e.y - p[1]) - Math.max(e.w, e.d) / 2);
      if (g < gap) { gap = g; on = e; }
    }
    return on;
  }

  /** A block's models that can be struck: its men and tanks and guns standing, and its lorries. */
  private standing(sq: Squad): Man[] { return this.memo(sq).struck; }

  /** Where a model will be dt battle seconds on, going on as it goes now (a round lands at Round.l). */
  private ahead(v: Man, dt: number): [number, number] {
    const go = (v.went ?? 0) * dt * (v.pose === 'reverse' ? -1 : 1);
    if (go === 0) return [v.x, v.y];
    const [fx, fy] = fwd(v.face);
    return [clamp(v.x + fx * go, 1, this.b.field.w - 1), clamp(v.y + fy * go, 1, this.b.field.h - 1)];
  }

  /** Whether a point lies within r of a vehicle standing anywhere on the field (where it will be in dt), or of a wreck. */
  private onVehicle(x: number, y: number, r: number, dt: number): boolean {
    for (const sq of this.squads.values()) {
      const u = sq.u;
      if (Math.hypot(u.x - x, u.y - y) > Math.max(u.w, u.d) / 2 + 80) continue;
      for (const q of this.standing(sq)) {
        if (!VEHICLE.has(q.role) || (this.exits && q.lv !== undefined)) continue;
        const [qx, qy] = this.ahead(q, dt);
        if (Math.hypot(qx - x, qy - y) < r) return true;
      }
    }
    for (const z of this.b.wrecks) { const [zx, zy] = this.wreckSpot(z); if (Math.hypot(zx - x, zy - y) < r) return true; }
    return false;
  }

  /** The face of a vehicle toward a point: its front, its left or right side, or its rear. */
  private faceOf(v: Man, x: number, y: number): Face {
    const rel = wrap(bearing(v.x, v.y, x, y) - v.face), a = Math.abs(rel);
    return a <= Math.PI / 4 ? 'front' : a >= (3 * Math.PI) / 4 ? 'rear' : rel > 0 ? 'right' : 'left';
  }

  /** Where on a face a round strikes: [across, height], a tank's turret DR.rounds.turret of the time. */
  private spotOn(v: Man, ...ns: number[]): [number, number] {
    const a = roll(this.seed, ...ns, 51), c = roll(this.seed, ...ns, 52), up = roll(this.seed, ...ns, 53);
    const h = v.role === 'tank' ? (up < DR.rounds.turret ? 0.7 + 0.25 * c : 0.15 + 0.45 * c) : v.role === 'lorry' ? 0.2 + 0.6 * c : 0.2 + 0.5 * c;
    return [Math.round((a - 0.5) * 160) / 100, Math.round(h * 100) / 100];
  }

  /**
   * Puts a round in the list, and its scar on what it struck (kept to the end, the first DR.rounds.marks of them). A hole
   * (a round that went in, the killing one above all) always shows: with the list full it takes the place of the oldest
   * scar that is not a hole (else of the oldest hole), so a tank knocked out after many hits still shows where the shell
   * that killed her went in (HITS-8).
   */
  private book(r: Round, v?: Man, mark?: Mark[3]): void {
    if (this.shellwise) this.flinch(r);
    const snp = r.by !== undefined ? this.b.unit(r.by) : undefined;
    this.shots.push({ ...r, n: ++this.fired, ...(snp?.team === 'snp' ? { sn: 1 as const, ...(snp.hid ? { hd: 1 as const } : {}) } : {}) });
    if (v && mark && r.fc && r.u !== undefined && r.h !== undefined) {
      const mk = (v.marks ??= []);
      if (mark === 'hole' && mk.length >= DR.rounds.marks) { const i = mk.findIndex((x) => x[3] !== 'hole'); mk.splice(i >= 0 ? i : 0, 1); }
      if (mk.length < DR.rounds.marks) mk.push([r.fc, r.u, r.h, mark, Math.round(r.l * 10) / 10]);
    }
  }

  /**
   * Whether a heavy round that strikes a tank, and is no glance by her face, goes in as drawn (HITS-1): only into the tank
   * the rules take next (her block's last standing model, k = figures - 1), once less than DR.rounds.through of her is
   * left; any other tank it gouges, but for a rare one (DR.rounds.wornLive) that goes in and leaves her fighting, her hole
   * showing. A lorry or a gun as before.
   */
  private through(tq: Squad, v: Man, by: number, n: number, k0: number): boolean {
    const u = tq.u, R = DR.rounds;
    if (v.role !== 'tank') return true;
    if (v.k === u.figures - 1 && u.tray * u.str - (u.figures - 1) < R.through) return true;
    return roll(this.seed, by, n, k0, 72) < R.wornLive;
  }

  /**
   * One round from a man, a tank or a gun at a point: what it is fired at (the enemy model nearest the point; for a
   * tank's, a launcher's or a gun's, a vehicle where one is near), whether it strikes (DR.rounds: the odds by range, a
   * moving shooter or target, cover, the crew), and where it lands. It never kills: only the rules take a model
   * (killRound). A man is never struck short of that: a round at men lands near.
   */
  private round(sq: Squad, m: Man, w: Weapon, aim: [number, number]): void {
    const u = sq.u, t = this.b.t, R = DR.rounds;
    const on = this.blockAt(u.side, aim), tq = on && this.squads.get(on.id);
    if (!on || !tq) return;
    const alive = this.standing(tq);
    if (!alive.length) return;
    const heavy = w === 'tank' || w === 'at' || w === 'gun' || w === 'mortar';
    const pool = heavy && alive.some((x) => VEHICLE.has(x.role) && Math.hypot(x.x - aim[0], x.y - aim[1]) < 60) ? alive.filter((x) => VEHICLE.has(x.role)) : alive;
    let v = pool[0], dd = Infinity;
    for (const x of pool) { const d = Math.hypot(x.x - aim[0], x.y - aim[1]); if (d < dd) { dd = d; v = x; } }
    const range = Math.hypot(v.x - m.x, v.y - m.y);
    if (range > ((w === 'mg' || w === 'rifle') ? 900 : 4000)) return;
    const l = Math.round((t + range / R.speed[w]) * 10) / 10, k0 = Math.round(t * 10);
    // (hatches: a round at a tank sends her commander down as it lands, and by their experience her mates')
    if (this.hatches && v.role === 'tank' && !tq.esc) for (const x of alive) if (x.role === 'tank') this.alarm(tq, x, l, x !== v);
    const base: Round = { t: Math.round(t * 10) / 10, l, by: u.id, k: m.k, w, on: on.id, x: 0, y: 0, r: 'miss' };
    if (m.j !== undefined) base.j = m.j;
    if (w === 'mg' && m.role === 'tank') base.g = this.tankGun(u, m, aim, k0);
    const [lx, ly] = range > 0.01 ? [(v.x - m.x) / range, (v.y - m.y) / range] : fwd(m.face);
    // Everything is placed where it will be when the round lands (at l): what it is fired at, and every vehicle near.
    const fly = l - t;
    // A gun firing over the crest (not over open sights), or a mortar (always so): its round lands round its aim,
    // striking a vehicle's top where it falls on one of the block it was fired at.
    // (his own line shut, clearline: a battery's gun over open sights lobs hers over what stands there; any other round goes no further than that)
    const far = this.clearline && w !== 'mortar' && w !== 'grenade' && (w !== 'gun' || m.buttoned) ? this.lineTo(m, v.x, v.y) : Infinity;
    if (far < Infinity && w !== 'gun') {
      const on = Math.max(1, far - 0.4), ec = gauss(roll(this.seed, u.id, m.n, k0, 70), roll(this.seed, u.id, m.n, k0, 71)) * Math.min(2, 0.004 * on);
      const x = clamp(m.x + lx * on + ly * ec, 1, this.b.field.w - 1), y = clamp(m.y + ly * on - lx * ec, 1, this.b.field.h - 1);
      if (heavy) this.duck(x, y);
      this.book({ ...base, l: Math.round((t + on / R.speed[w]) * 10) / 10, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10 });
      return;
    }
    if ((w === 'gun' && (!m.buttoned || far < Infinity)) || w === 'mortar') {
      const [i0, i1] = w === 'mortar' ? R.indirect.mortar : R.indirect.sigma;
      const sg = i0 + i1 * Math.hypot(aim[0] - m.x, aim[1] - m.y);
      const ea = gauss(roll(this.seed, u.id, m.n, k0, 61), roll(this.seed, u.id, m.n, k0, 62)) * sg, ec = gauss(roll(this.seed, u.id, m.n, k0, 63), roll(this.seed, u.id, m.n, k0, 64)) * sg * 0.4;
      let x = clamp(aim[0] + lx * ea + ly * ec, 1, this.b.field.w - 1), y = clamp(aim[1] + ly * ea - lx * ec, 1, this.b.field.h - 1);
      const hitV = alive.find((q) => { if (q.role !== 'tank') return false; const [qx, qy] = this.ahead(q, fly); return Math.hypot(qx - x, qy - y) < R.indirect.onVehicle; });
      if (hitV) {
        const [a, h] = this.spotOn(hitV, u.id, m.n, k0), [hx, hy] = this.ahead(hitV, fly);
        const glance = roll(this.seed, u.id, m.n, k0, 65) < R.glance.top || !this.through(tq, hitV, u.id, m.n, k0);
        this.duck(hx, hy);
        const cm = this.commanderHit(hitV, BOOK.tankMg.splinter, u.id, m.n, k0);
        this.book({ ...base, ok: hitV.k, x: Math.round(hx * 10) / 10, y: Math.round(hy * 10) / 10, r: glance ? 'glance' : 'worn', fc: 'top', u: a, h, ...(cm ? { cm: 1 as const } : {}) }, hitV, 'scorch');
        return;
      }
      // On any other vehicle (a lorry or a gun it would wreck, which the rules never do; another block's tank or a wreck
      // it would strike with no hit booked): it falls just past them.
      for (let i = 0; i < 6 && this.onVehicle(x, y, R.indirect.onVehicle, fly); i++) { x = clamp(x + lx * 3, 1, this.b.field.w - 1); y = clamp(y + ly * 3, 1, this.b.field.h - 1); }
      // (veterans hear it coming: heard on its way down, and the men it does not send down duck as it bursts, not as it is fired)
      if (this.shellwise && this.hears(u, x, y, l)) this.bursts.push([x, y, l]);
      else this.duck(x, y);
      this.book({ ...base, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10 });
      return;
    }
    // Aimed: the odds it strikes (a vehicle; a man is never struck short of the rules taking him).
    const isV = VEHICLE.has(v.role);
    const small = w === 'mg' || w === 'rifle';
    // A tank's, a launcher's or a gun's round at a lorry or a gun would wreck it, which the rules never do: those miss.
    // A sniper's round never strikes a vehicle: at a tank it is at her commander's head, and it misses (he drops inside:
    // the rules close her up, LAND.closed, and her hatch reads closed(u)).
    const may = isV && (v.role === 'tank' || small) && u.team !== 'snp';
    let p = 0;
    if (may) {
      const [best, half] = R.odds[w];
      p = this.tankmind && w === 'tank' && m.role === 'tank' && v.role === 'tank' ? this.duelOdds(m, on.id, v, range) : best / (1 + (range / half) ** 2);
      if ((m.went ?? 0) > 0.5) p *= R.shooterMoving;
      if ((v.went ?? 0) > 0.5) p *= R.targetMoving;
      p *= R.cover[v.cover] ?? 1;
      p *= R.xp[0] + R.xp[1] * clamp(u.xp, 0, 1);
    }
    if (may && roll(this.seed, u.id, m.n, k0, 66) < p) {
      const fc = this.faceOf(v, m.x, m.y), [a, h] = this.spotOn(v, u.id, m.n, k0), [vx, vy] = this.ahead(v, fly);
      const at = { ...base, ok: v.k, x: Math.round(vx * 10) / 10, y: Math.round(vy * 10) / 10, fc, u: a, h };
      // Small arms only rattle a tank (no scar); they hole a lorry and pock a gun's shield. A grenade scorches.
      if (v.role === 'tank' && small) this.book({ ...at, r: 'glance', ...(this.commanderHit(v, BOOK.tankMg.commander, u.id, m.n, k0) ? { cm: 1 as const } : {}) });
      else if (small) this.book({ ...at, r: v.role === 'lorry' ? 'worn' : 'glance' }, v, 'pocks');
      else if (w === 'grenade') this.book({ ...at, r: 'glance' }, v, 'scorch');
      else { const glance = roll(this.seed, u.id, m.n, k0, 67) < R.glance[fc] || !this.through(tq, v, u.id, m.n, k0); this.book({ ...at, r: glance ? 'glance' : 'worn' }, v, glance ? 'gouge' : 'hole'); }
      return;
    }
    // A miss: short or over along the line of fire, a little to one side, never on what it was fired at.
    const [s0, s1, c0, c1] = R.spread[w];
    let ea = gauss(roll(this.seed, u.id, m.n, k0, 68), roll(this.seed, u.id, m.n, k0, 69)) * (s0 + s1 * range);
    let ec = gauss(roll(this.seed, u.id, m.n, k0, 70), roll(this.seed, u.id, m.n, k0, 71)) * (c0 + c1 * range);
    const least = isV ? 2.5 : 0.6, off = Math.hypot(ea, ec);
    if (off < least) { const g = off > 1e-6 ? least / off : 1; ea = off > 1e-6 ? ea * g : least; ec *= g; }
    const [vx, vy] = this.ahead(v, fly);
    let x = clamp(vx + lx * ea + ly * ec, 1, this.b.field.w - 1), y = clamp(vy + ly * ea - lx * ec, 1, this.b.field.h - 1);
    // Nor on another vehicle (of any block) or a wreck: a round landing there would have struck it. It goes on over,
    // past them all.
    for (let i = 0; i < 6 && this.onVehicle(x, y, 2.5, fly); i++) { x = clamp(x + lx * 3, 1, this.b.field.w - 1); y = clamp(y + ly * 3, 1, this.b.field.h - 1); }
    // (a sniper's miss: the man ducks and his mates go to ground, as under a shell)
    if (heavy || u.team === 'snp') this.duck(x, y);
    this.book({ ...base, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10 });
  }

  // ---- A tank's machine guns, seen firing (Drill.tankmg): its helpers stand just above mgKill(), below this line ----
  /**
   * Whether the man (model k, or a section's man as the block's count of losses) a tank block took off the enemy's
   * foot went to her machine guns, not her main gun's shells (BOOK.tankMg.kill: more in the open). The drill book only;
   * fixed by the blocks and the count, never the battle's dice. Looks only: the rules took him either way.
   */
  mgKill(by: LandUnit, t: LandUnit, k: number): boolean {
    if (!this.byBook || by.kind !== 'arm' || !FOOT_KINDS.includes(t.kind) || t.kind === 'fort') return false;
    const close = CLOSE.includes(groundOf(this.b.field, t.x, t.y)) || t.dug;
    return roll(this.seed, by.id, t.id, k, 97) < (close ? BOOK.tankMg.kill.cover : BOOK.tankMg.kill.open);
  }

  /**
   * Which of a tank's machine guns fires this burst (BOOK.tankMg): the commander's on the roof only in the armies that
   * carried one, only with him up in his hatch, a share of the time; the hull gunner's at what is before her bow; else
   * the coaxial beside the main gun.
   */
  private tankGun(u: LandUnit, m: Man, at: [number, number], n: number): 'coax' | 'hull' | 'roof' {
    const T = BOOK.tankMg;
    if (!m.buttoned && m.cmdDown === undefined && T.roof.includes(u.nat) && roll(this.seed, u.id, m.n, n, 98) < T.roofShare) return 'roof';
    const off = Math.abs(wrap(bearing(m.x, m.y, at[0], at[1]) - m.face)) * (180 / Math.PI);
    return off <= T.hullArc ? 'hull' : 'coax';
  }

  /** A round striking a tank strikes her commander, up in his hatch, this share of the time: he drops inside, and she buttons up. */
  private commanderHit(v: Man, odds: number, ...ns: number[]): boolean {
    if (v.role !== 'tank' || v.buttoned || v.cmdDown !== undefined || roll(this.seed, ...ns, 99) >= odds) return false;
    v.cmdDown = this.b.t;
    v.buttoned = true;
    return true;
  }

  /**
   * Who else of block `by`'s side could be seen to fire the shell that costs `v` a model, where none of the block's own
   * sees him (killer's blind): the nearest tank, anti-tank gun or launcher of any block that has an open line and is not
   * loading; for a vehicle, where there is none, a man on foot close by with a launcher in his hands (STAND_IN). Without
   * him she would burst into flames with no flash, no shot in the air and nobody there.
   */
  private standIn(by: LandUnit, v: Man, at: [number, number]): { s: Man; u: LandUnit; w: Weapon } | null {
    const t = this.b.t, S = STAND_IN, veh = VEHICLE.has(v.role), zb = veh ? OWN_LINE.tank : OWN_LINE.foot, c: { s: Man; u: LandUnit; w: Weapon; d: number }[] = [];
    for (const sq of this.squads.values()) {
      const u = sq.u;
      if (u.side !== by.side || !live(u) || sq.esc || sq.phase === 'flee' || Math.hypot(u.x - at[0], u.y - at[1]) > S.gun + u.w + u.d) continue;
      for (const x of this.standing(sq)) {
        const gun = x.role === 'tank' || (x.role === 'gun' && u.kind !== 'art'), tube = veh && x.role === 'at', man = veh && !gun && !tube && AFOOT.has(u.kind) && !u.team && S.hands.has(x.role);
        if (!gun && !tube && !man) continue;
        const d = Math.hypot(x.x - at[0], x.y - at[1]), k = this.took.get(x);
        if (d > (gun ? S.gun : tube ? S.tube : S.man) || x.doom !== undefined || x.lv !== undefined || x.job || (k !== undefined && k <= t && t - k < OWN_LINE.reload)) continue;
        c.push({ s: x, u, w: gun && x.role === 'tank' ? 'tank' : 'at', d: d + (man ? S.gun : 0) });
      }
    }
    c.sort((p, q) => p.d - q.d);
    return c.slice(0, S.tries).find((q) => this.far(q.s.x, q.s.y, this.eye(q.s), at[0], at[1], true, zb) === Infinity) ?? null;
  }

  /**
   * Where a man nobody sees fires on a vehicle from, when no one of the side that struck her has an open line (killer,
   * standIn): a window in a wall that faces her, toward the block that struck her, with none of her own side beside it. In
   * a town a tank mostly falls to one launcher in a house 20 to 60 m off, long before anyone knows he is there.
   */
  private lair(by: LandUnit, v: Man, on: LandUnit): [number, number, number] | undefined {
    if (!this.houses) return undefined;
    const L = STAND_IN.lair, S = this.b.lines(), to = Math.atan2(by.x - v.x, by.y - v.y), own: Man[] = [];
    for (const sq of this.squads.values()) if (sq.u.side === on.side && Math.hypot(sq.u.x - v.x, sq.u.y - v.y) < L.far + sq.u.w + sq.u.d) for (const x of this.standing(sq)) if (Math.hypot(x.x - v.x, x.y - v.y) < L.far + L.clear) own.push(x);
    const c = this.houses.windows(v.x, v.y, L.near, L.far).map(([x, y]) => ({ x, y, d: Math.hypot(x - v.x, y - v.y), off: Math.abs(wrap(Math.atan2(x - v.x, y - v.y) - to)) })).filter((q) => q.off <= L.off);
    c.sort((p, q) => Math.abs(p.d - L.best) + 25 * p.off - Math.abs(q.d - L.best) - 25 * q.off);
    for (const q of c.slice(0, L.tries)) {
      if (own.some((x) => Math.hypot(x.x - q.x, x.y - q.y) < L.clear)) continue;
      const first = roll(this.seed, on.id, v.n, Math.round(q.x), 243) < 0.5 ? 0 : 1;
      for (const h of [L.up[first], L.up[1 - first]]) if (this.far(q.x, q.y, h, v.x, v.y, true, OWN_LINE.tank) === Infinity) return [Math.round(q.x * 10) / 10, Math.round(q.y * 10) / 10, h];
    }
    return undefined;
  }

  /**
   * The man of block `by` who fires the round that costs `v` a model (killRound): its tank or gun (a shell, p) or, on
   * foot, its man nearest who could have fired it (on a tank: its anti-tank man, else a grenade), and the weapon. None
   * where the block has no one standing who could have.
   */
  private killer(by: LandUnit | undefined, v: Man, at: [number, number], shellAt: boolean): { s?: Man; w: Weapon; from: Man[]; blind: boolean; of?: LandUnit } {
    const t = this.b.t, tq = by ? this.squads.get(by.id) : undefined;
    let s: Man | undefined, w: Weapon = shellAt ? (by?.kind === 'arm' || by?.team === 'atg' ? 'tank' : by?.team === 'mor' || (this.ownmortars && by && by.kind !== 'art') ? 'mortar' : 'gun') : 'rifle';
    let from: Man[] = [], blind = false;
    if (tq) {
      const shells = (x: Man): boolean => x.role === 'tank' || x.role === 'gun' || x.role === 'mortar';
      // A tank block's man taken by no shell went to her machine guns (BOOK.tankMg).
      const mg = !shellAt && by?.kind === 'arm';
      // (support teams at work: a weapon carried, not yet set up, or after a misfire is not the one that fired)
      const setUp = (x: Man): boolean => { const g = tq.tw?.guns.get(x); return !g || (!!g.at && g.set <= t && !g.mis && x.v === 0 && !MOVING.has(x.pose)); };
      // (a man whose own killing round is in flight fires none: HITS-5)
      const can = this.standing(tq).filter((x) => x.role !== 'lorry' && x.role !== 'holder' && x.role !== 'spotter' && (mg ? x.role === 'tank' : shellAt ? shells(x) : !shells(x)) && setUp(x) && !(this.exits && x.lv !== undefined) && x.doom === undefined);
      const pref = v.role === 'tank' && !shellAt && by?.team !== 'mg' ? can.filter((x) => x.role === 'at') : can.filter((x) => SMALL_ARMS.has(x.pose) || shells(x) || (x.role === 'hmg' && (!tq.tw || x.pose === 'fire')));
      from = pref.length ? pref : tq.tw && by?.team === 'mg' ? can.filter((x) => x.role === 'hmg') : can;
      // (tanks with minds of their own, HITS-6: a tank's killing shell from one standing, where one of hers stands)
      if (this.tankmind && shellAt && by?.kind === 'arm') { const still = from.filter((x) => x.role !== 'tank' || (x.went ?? 0) < 0.3); if (still.length) from = still; }
      // (one gun, one shell at a time, clearline: a tank, a gun or a launcher that has just taken another is loading, and the
      // round is a mate's; nobody's who is seen, where they are all loading)
      const loading = (x: Man): boolean => { const k = this.took.get(x); return k !== undefined && k <= t && t - k < OWN_LINE.reload; };
      const heavy = this.clearline && (shellAt || (v.role === 'tank' && !mg && from.some((x) => x.role === 'at')));
      if (heavy && from.some(loading)) { const up = from.filter((x) => !loading(x)); if (up.length) from = up; else blind = !this.lobs(by, shellAt); }
      let dd = Infinity;
      for (const x of from) { const d = Math.hypot(x.x - at[0], x.y - at[1]); if (d < dd) { dd = d; s = x; } }
      // (the nearest who sees him, clearline; a battery's gun and a mortar need not)
      if (this.clearline && s && !blind && !this.lobs(by, shellAt) && !this.lineOpen(s, at[0], at[1])) {
        const near = from.map((x) => ({ x, d: Math.hypot(x.x - at[0], x.y - at[1]) })).sort((p, q) => p.d - q.d).slice(1, 10);
        const o = near.find(({ x }) => this.lineOpen(x, at[0], at[1]));
        if (o) s = o.x; else blind = true;
      }
    }
    // (a shell or a launcher's bomb from a block none of whose own sees him: another of its side who does fires it, standIn)
    if (blind && by && this.clearline && (shellAt ? w === 'tank' : VEHICLE.has(v.role))) {
      const o = this.standIn(by, v, at);
      if (o) return { s: o.s, w: o.w, from, blind: false, of: o.u };
    }
    if (!shellAt && s) w = s.role === 'hmg' || s.role === 'tank' ? 'mg' : v.role === 'tank' ? (s.role === 'at' ? 'at' : 'grenade') : s.role === 'mg' ? 'mg' : 'rifle';
    return { s, w, from, blind };
  }

  /** The men of 'pool' whom men or tanks of block `by` have in their sights now, their own lines open (clearline): each shooter's nearest within a few metres of his aim. */
  private firedAt(by: LandUnit, shell: boolean, pool: readonly Man[]): Man[] {
    const tq = this.squads.get(by.id), out: Man[] = [];
    if (!tq) return out;
    for (const x of this.standing(tq)) {
      if (out.length >= 6) break;
      if (!x.aim || VEHICLE.has(x.role) !== (by.kind === 'arm' || (shell && by.kind === 'art')) || !this.sees(x, x.aim)) continue;
      let near: Man | undefined, d = 10;
      for (const q of pool) { const dd = Math.hypot(q.x - x.aim[0], q.y - x.aim[1]); if (dd < d) { d = dd; near = q; } }
      if (near && !out.includes(near)) out.push(near);
    }
    return out;
  }

  /** Whether block `by` strikes over what stands in the way: a battery's shells and a mortar's bombs. */
  private lobs(by: LandUnit | undefined, shell: boolean): boolean { return !by || (by.kind === 'art' && shell && by.team !== 'atg'); }

  /**
   * Where a man on foot will be `fly` seconds on (HITS-5): on his way to his place at his pace (no further than it), or
   * where he is if he is still. His killing round lands there, and he is sent there to meet it (doomTo).
   */
  private ahead2(m: Man, fly: number): [number, number] {
    if (fly <= 0 || m.v <= 0 || !MOVING.has(m.pose)) return [m.x, m.y];
    const dx = m.spot[0] - m.x, dy = m.spot[1] - m.y, d = Math.hypot(dx, dy);
    if (d < 1e-6) return [m.x, m.y];
    const go = Math.min(d, m.v * fly);
    return [m.x + (dx / d) * go, m.y + (dy / d) * go];
  }

  /** A man whose killing round is in flight (HITS-5): on his feet till it lands, going to where it will strike him. */
  private doomTo(sq: Squad, m: Man, at: [number, number], lands: number): void {
    const t = this.b.t, d = Math.hypot(at[0] - m.x, at[1] - m.y);
    m.doom = lands; m.doomAt = [at[0], at[1]];
    if (d > 0.05) { m.spot = [at[0], at[1]]; m.v = d / Math.max(DT, lands - t + DT); }
    sq.memo = undefined;
  }

  /**
   * Where the shell that costs block id its model k lands (sim.ts shell): where that man will be when it reaches him from
   * the striker's gun nearest him (HITS-5); a vehicle where she stands. Null where no such man is drawn.
   */
  manAt(id: number, k: number, by?: number): [number, number] | null {
    const sq = this.squads.get(id);
    const m = sq?.men.find((x) => x.k === k);
    if (!m) return null;
    if (by === undefined || VEHICLE.has(m.role) || m.fell !== undefined) return [m.x, m.y];
    const e = this.b.unit(by), { s, w } = this.killer(e, m, [m.x, m.y], true), sp = DR.rounds.speed[w as keyof typeof DR.rounds.speed];
    return s && sp ? this.ahead2(m, Math.hypot(s.x - m.x, s.y - m.y) / sp) : [m.x, m.y];
  }

  /**
   * The round that cost a model the rules took: from the striking block's tank or gun (a shell, Drill.shelled, landing
   * at p) or, on foot, its man nearest who could have fired it (killer). Fired now; on a man on foot it lands after its
   * flight from its shooter (HITS-5: a mortar bomb some seconds, a far gun's shell its time, a bullet a moment), where he
   * will be then, and he falls as it reaches him (the landing time, returned; doom); a mate of a burst (m: 1) lands
   * with that burst (land). On a vehicle it lands as it is fired, as the rules lay her wreck, and leaves the hole it
   * went in by. In a close assault some of the men are the assaulters' grenades' (ODDS-12, DR.rounds.grenadeKill).
   */
  private killRound(by: LandUnit | undefined, vq: Squad, v: Man, p?: [number, number], mate = false, crush?: Man, land?: number): number {
    const t = this.b.t, R = DR.rounds, foot = !VEHICLE.has(v.role);
    let { s, w, from, blind, of } = this.killer(by, v, p ?? [v.x, v.y], !!p);
    // (a close assault: a man taken within a grenade's throw of an assaulter goes to his grenade a share of the time;
    // the thrower is a rifleman of the block, and he is seen throwing it)
    if (foot && !p && !crush && !mate && by && by.kind !== 'arm' && by.kind !== 'art' && s && w === 'rifle') {
      const tq = this.squads.get(by.id), near = from.filter((x) => (x.role === 'rifle' || x.role === 'leader' || x.role === 'sapper' || x.role === 'officer') && !x.pr && Math.hypot(x.x - v.x, x.y - v.y) <= DR.ranges.grenade);
      if (tq && near.length && (tq.phase === 'fight' || tq.phase === 'bound') && roll(this.seed, by.id, vq.u.id, v.n, 504) < R.grenadeKill) {
        s = near[Math.floor(roll(this.seed, by.id, vq.u.id, v.n, 505) * near.length) % near.length];
        w = 'grenade';
      }
    }
    // (infantry with tanks: run over by an enemy tank, her tracks the round: no shot, no burst)
    if (crush) { s = crush; w = 'track'; }
    // (clearline: none of the block that struck him sees him, so nobody is seen to fire it: a round out of the smoke and the
    // houses, as from an enemy not yet known; the block's all the same)
    const unseen = blind && !crush && w !== 'grenade';
    // Its flight: from its shooter (or his block, where none stands) to where the man will be as it lands.
    let at: [number, number] = p ?? [v.x, v.y], l = t;
    if (foot && !crush) {
      if (mate && land !== undefined) l = Math.max(t, land);
      else {
        const o: [number, number] | undefined = s ? [s.x, s.y] : by ? [by.x, by.y] : undefined, sp = R.speed[w as keyof typeof R.speed];
        if (o && sp) {
          const fly = Math.hypot(at[0] - o[0], at[1] - o[1]) / sp;
          if (!p) at = this.ahead2(v, fly);
          l = t + fly;
        }
      }
    }
    const L = Math.max(Math.round(t * 10) / 10, Math.round(l * 10) / 10);
    const r: Round = { t: Math.round(t * 10) / 10, l: L, w, on: vq.u.id, ok: v.k, x: Math.round(at[0] * 10) / 10, y: Math.round(at[1] * 10) / 10, r: 'kill' };
    if (v.j !== undefined) r.oj = v.j;
    if (by) r.by = (s && !unseen && of ? of : by).id;
    if (mate) r.m = 1;
    // (nobody of that side sees her: out of a house that does, with a launcher)
    const hid = unseen && by && !mate && VEHICLE.has(v.role) && (w === 'at' || w === 'tank') ? this.lair(by, v, vq.u) : undefined;
    if (hid) { r.hid = hid; r.w = 'at'; }
    if (s && !unseen) {
      r.k = s.k;
      if (s.j !== undefined) r.j = s.j;
      if (w === 'mg' && s.role === 'tank' && by) r.g = this.tankGun(by, s, at, Math.round(t * 10));
      // Its shot is seen: a tank's, a gun's, a launcher's or a grenade's stamp (small arms are in the firing already).
      if (((w !== 'rifle' && w !== 'mg') || by?.team === 'snp') && w !== 'track' && !mate) {
        s.shot = t; s.fired = t; s.aim = [v.x, v.y];
        if (this.clearline && w !== 'grenade') this.took.set(s, t);
        if (s.role === 'gun' || s.role === 'mortar') s.pose = 'fire';
        // (a man on foot who fires for a block that did not see: on his knee, and a moment longer)
        else if (of && !VEHICLE.has(s.role)) { s.pose = 'fire_kneel'; s.v = 0; s.spot = [s.x, s.y]; s.until = t + STAND_IN.kneel; }
        // (a grenade at a man: the thrower stops and throws it)
        else if (w === 'grenade' && foot && !CARRIED.has(s.pose)) { s.pose = 'throw_grenade'; s.v = 0; s.spot = [s.x, s.y]; }
      }
      // (tanks with minds of their own: a tank on the move halts for her killing shot, and stands a moment after it)
      if (this.tankmind && s.tm && w === 'tank' && (s.went ?? 0) >= 0.3) { s.v = 0; s.spot = [s.x, s.y]; s.pose = 'fire'; s.tm.halt = Math.max(s.tm.halt, t + 2); }
    }
    if (VEHICLE.has(v.role)) {
      const fc: Face = w === 'gun' || w === 'mortar' ? 'top' : hid ? this.faceOf(v, hid[0], hid[1]) : s ? this.faceOf(v, s.x, s.y) : 'front', [a, h] = this.spotOn(v, vq.u.id, v.n, Math.round(t * 10), 9);
      // A tank's end, by her measured armour: a rear hit burns more often (Brian, 22 November 04:16Z).
      if (v.role === 'tank') r.fate = fateOf(vq.esc ? null : this.b.vehicle(vq.u), fc === 'front' ? 'front' : fc === 'rear' ? 'rear' : 'side', roll(this.seed, vq.u.id, v.n, 96), roll(this.seed, vq.u.id, v.n, 95));
      this.book({ ...r, fc, u: a, h }, v, 'hole');
    } else this.book(r);
    // (a man on foot whose round is in flight: on his feet till it reaches him, going to meet it)
    // (with the infantry's own mortars: a shell finds him where he is then, some way off its burst, and he runs to none)
    if (foot && L > t + 1e-6 && v.fell === undefined) this.doomTo(vq, v, this.ownmortars && p ? this.ahead2(v, l - t) : at, L);
    return L;
  }

  /**
   * The 3D field's houses and stone walls as laid (LiveBattle.solids; land fix 15 Dec, GROUND-5 and GROUND-13: men,
   * lorries and a gun's crew were drawn standing inside them, as the rules know nothing of the 3D houses). From now on
   * every man on foot, lorry and gun keeps clear of them (clearOf); the men standing now are put clear at once. Looks
   * only: the fight never reads them. A list given again replaces the last. How many boxes were taken.
   */
  solidsOn(list: readonly Solid[]): number {
    this.boxes = []; this.boxAt.clear();
    for (const q of Array.isArray(list) ? list : []) {
      if (!q || typeof q !== 'object') continue;
      const { x, y, yaw, long, deep } = q;
      if (![x, y, yaw, long, deep].every((v) => typeof v === 'number' && Number.isFinite(v)) || !(long > 0) || !(deep > 0) || long > 500 || deep > 500) continue;
      const i = this.boxes.push({ x, y, c: Math.cos(yaw), s: Math.sin(yaw), hl: long / 2, hd: deep / 2, wall: q.wall === true }) - 1;
      const R = Math.hypot(long, deep) / 2 + CLEAR.tank.r + CLEAR.tank.gap + 0.1;
      for (let gx = Math.floor((x - R) / BOX_CELL); gx <= Math.floor((x + R) / BOX_CELL); gx++)
        for (let gy = Math.floor((y - R) / BOX_CELL); gy <= Math.floor((y + R) / BOX_CELL); gy++) {
          const k = boxKey(gx * BOX_CELL, gy * BOX_CELL);
          let l = this.boxAt.get(k);
          if (!l) this.boxAt.set(k, (l = []));
          l.push(i);
        }
    }
    this.houses = new Houses(this.boxes, this.boxAt); this.crossings = [];
    for (const sq of this.squads.values()) this.clearAll(sq);
    return this.boxes.length;
  }

  view(as?: Side): MenBlock[] {
    const b = this.b, out: MenBlock[] = [];
    const r1 = (v: number): number => Math.round(v * 10) / 10, r2 = (v: number): number => Math.round(v * 100) / 100;
    const one = (m: Man): MenOut => {
      // A rifle section's key man is its leader (the 3D game gives him his army's leader's weapon).
      const o: MenOut = { k: m.k, r: (m.hasSec && m.role === 'rifle') || m.lead ? 'leader' : m.role, x: r1(m.x), y: r1(m.y), f: r2(wrap(m.face)), p: m.pose, v: MOVING.has(m.pose) || CARRIED.has(m.pose) ? r1(m.went ?? 0) : 0, c: m.cover };
      if (m.j !== undefined) o.j = m.j;
      if (m.aim) o.a = [r1(m.aim[0]), r1(m.aim[1])];
      if (m.shot !== undefined) o.s = r1(m.shot);
      if (m.fell !== undefined) o.d = r1(m.fell);
      if (m.hidden) o.h = 1;
      if (m.buttoned) o.b = 1;
      if (m.marks?.length) o.mk = m.marks.map((x) => [...x] as Mark);
      if (m.el && this.byBook) o.e = m.el;
      if (m.call !== undefined) o.cl = r1(m.call);
      if (m.wd !== undefined) o.wd = r1(m.wd);
      if (m.cy) o.cy = m.cy.map((c) => [r1(c[0]), r1(c[1]), c[2], c[3]]);
      if (m.gone !== undefined) o.gone = r1(m.gone);
      if (m.back !== undefined) o.back = r1(m.back);
      if (m.br) o.br = 1;
      if (m.call !== undefined && m.callAt) o.cs = [r1(m.callAt[0]), r1(m.callAt[1])];
      if (m.sw) o.sw = { ...m.sw };
      if (this.leavingNow(m)) o.lv = 1;
      if (m.role === 'sniper' || m.role === 'spotter') { o.r = 'rifle'; o.sn = m.role === 'sniper' ? 1 : 2; }
      if (m.ml) {
        o.ml = m.ml;
        // (a self-propelled gun is drawn as a tank: driving where the battery's guns are towed, halted where they stand)
        if (m.role === 'gun') {
          o.r = 'tank';
          o.p = m.pose === 'towed' ? (o.v > 0 ? 'drive' : 'halt') : m.pose === 'deployed' || m.pose === 'parked' || m.pose === 'idle' ? 'halt' : m.pose;
          delete o.h;
        }
      }
      return o;
    };
    // (armoured infantry, LandBattle.mech: drawn with their armoured block's own men, under its id)
    const byId = new Map<number, MenBlock>();
    for (const sq of this.squads.values()) {
      const u = sq.u;
      const lead = this.leads.get(u.side), mark = lead && lead[0] === u.id ? lead[1] : undefined;
      if (as !== undefined && u.side !== as && !b.known(u)) continue;
      // (a man whose killing round is still in flight as his block leaves the fight is drawn where he stands till it
      // lands, then falls: dooms; HITS-5)
      if (u.state === 'withdrawn' && !sq.men.some((m) => m.fell !== undefined || m.doom !== undefined) && !(this.exits && this.leavingIn(u.id))) continue;
      const men: MenOut[] = [], on = live(u);
      for (const m of sq.men) {
        if (!(m.fell !== undefined || m.job !== undefined || (this.stands(sq, m) && (on || m.doom !== undefined)) || this.leavingNow(m))) continue;
        const o = one(m);
        // (squad life: under the enemy's rifles in the open he is drawn bent low, AI-15)
        if (m.low && m.fell === undefined) o.p = this.bentLow(sq, m);
        // (a far gun's shell coming down by him: flat on the ground, or not yet; heeds)
        if (m.hp && m.fell === undefined) { o.p = m.hp === 'flat' ? 'hide' : MOVING.has(m.pose) ? 'idle' : m.pose; o.v = 0; delete o.a; }
        if (m.dig !== undefined && m.fell === undefined) this.inTrench(sq, m, o);
        if (b.trucks && m.pose === 'mounted' && m.fell === undefined && sq.veh.length) o.sv = m.out !== undefined ? [this.lorryOf(sq, m).k, this.seatNo(sq, m), Math.round(m.out * 100) / 100] : [this.lorryOf(sq, m).k, this.seatNo(sq, m)];
        if (mark !== undefined && m.fell === undefined && grp(m) === mark && m.role !== 'lorry' && m.role !== 'holder') o.ld = 1;
        men.push(o);
      }
      for (const v of sq.veh) if (on || this.leavingNow(v)) men.push(one(v));
      if (sq.of !== undefined) { const own = byId.get(sq.of); if (own) own.men.push(...men); continue; }
      const blk: MenBlock = { id: u.id, ph: sq.phase, men };
      byId.set(u.id, blk);
      if (sq.fo && live(u)) { blk.fo = sq.fo.map(one); blk.foWith = sq.foWith; blk.foOn = sq.foOn; }
      else if (this.exits && sq.fo?.some((m) => this.leavingNow(m))) blk.fo = sq.fo.filter((m) => this.leavingNow(m)).map(one);
      if (b.phones && b.phonesSeen(as)) { const ln = this.linemen(u.id); if (ln.length) blk.ln = ln; }
      out.push(blk);
    }
    return out;
  }

  /**
   * Field telephone lines (release 2; LandBattle.phones): the linemen out on this block's wire now, one for each mend.
   * He leaves the headquarters at the mend's t0 with the cable reel ('reel'), walking the wire at foot pace to the cut,
   * kneels there splicing ('splice') from t1, as he gets there, until the mend's t, then walks back along it ('walk') and
   * is gone once he is home. Worked out from the mend alone, as the clock stands: looks only, and nothing here draws.
   * Numbered k 300 on by the mend's man (the spotter's pair are 200 and 201).
   */
  private linemen(id: number): MenOut[] {
    const b = this.b, t = b.t, out: MenOut[] = [], pace = LAND.speed.inf;
    const r1 = (v: number): number => Math.round(v * 10) / 10, r2 = (v: number): number => Math.round(v * 100) / 100;
    for (const m of b.wireMends) {
      const w = b.wires[m.wire - 1];
      if (!w || w.unit !== id || t < m.t0) continue;
      const [hx, hy] = w.hq, d = Math.hypot(m.x - hx, m.y - hy), home = m.t + d / pace;
      if (t >= home) continue;
      const out1 = bearing(hx, hy, m.x, m.y);
      // Out along the wire, at the cut, or back along it: how far out from the headquarters he stands (0 to 1).
      const k = t < m.t1 ? (m.t1 > m.t0 ? (t - m.t0) / (m.t1 - m.t0) : 1) : t < m.t ? 1 : d > 0 ? Math.max(0, 1 - ((t - m.t) * pace) / d) : 0;
      const p: Pose = t < m.t1 ? 'reel' : t < m.t ? 'splice' : 'walk';
      out.push({ k: 300 + m.man, r: 'rifle', x: r1(hx + (m.x - hx) * k), y: r1(hy + (m.y - hy) * k), f: r2(wrap(p === 'walk' ? out1 + Math.PI : out1)), p, v: p === 'splice' ? 0 : pace, c: 'none', ln: 1 });
    }
    return out;
  }

  // ---- Sniper teams (release 2; Brian, 25 November 2026, 16:07Z; LAND.snipers) ---------------------------------

  /**
   * A sniper team's men (looks only; ruling 217): each sniper lies in his cover with his spotter beside him on his glasses
   * (pairs: 'observe'), still ('hide'), and fires one aimed round on his own rhythm (SNIPER_DRILL.every, each his own) at
   * the man who matters most in the block his team fires on (sniperMark). A round never kills (round): most land near him,
   * he ducks, a tank's commander drops inside (hatches' alarm, in round); the rules take a man (killRound: the sniper's
   * round). Going to a new place: crawling while the team is hidden, running once it is found.
   */
  private snipers(sq: Squad): void {
    const u = sq.u, b = this.b, t = b.t, D = SNIPER_DRILL;
    const e = u.engaged !== undefined ? b.unit(u.engaged) ?? null : null;
    const away = sq.phase === 'flee' || sq.phase === 'fallback' || sq.phase === 'limbered';
    // Never two of a team on one tick (the firm rule of 25 November): one due while a mate fires waits his next tick.
    let fired = this.up(sq).some((m) => m.role === 'sniper' && m.shot === t);
    this.up(sq).filter((m) => m.role === 'sniper').forEach((m, i) => {
      if (away) { m.aim = undefined; m.burst = undefined; this.follow(sq, m, toWorld(u, sq.heading, i % 2 ? 4 : -4, -4 - i * 8), sq.phase === 'flee' ? 'flee' : 'walk'); return; }
      const s = toWorld(u, u.face, ...this.slot(sq, m, 'line'));
      if (Math.hypot(s[0] - m.slotAt[0], s[1] - m.slotAt[1]) > 12) { this.go(sq, m, s, u.hid ? 'crawl' : 'run', u.hid ? 1.4 : 4.5, t + 4); m.aim = undefined; m.burst = undefined; return; }
      if (Math.hypot(m.x - m.spot[0], m.y - m.spot[1]) > 1.5) return;
      m.v = 0;
      m.due ??= t + D.first * roll(this.seed, u.id, m.n, 341);
      if (e && t >= m.due && !fired) {
        fired = true;
        m.due = t + D.every[0] + (D.every[1] - D.every[0]) * roll(this.seed, u.id, m.n, Math.floor(t), 342);
        const v = this.sniperMark(e, m);
        // (his own shot only: the small arms' bursts (fire) never take his rifle up)
        if (v) { m.shot = t; m.fired = t; m.aim = [v.x, v.y]; m.pose = this.firePose(m); m.burst = t + 1e6; this.round(sq, m, 'rifle', [v.x, v.y]); return; }
      }
      // A moment on his sights after the shot; then lying still on his rifle, no shot (hide).
      if (m.shot !== undefined && t - m.shot < D.hold) return;
      m.pose = 'hide'; m.aim = undefined; m.burst = undefined;
    });
  }

  /**
   * The man a sniper picks in block e (looks only): a tank's commander up in his hatch first, then an officer, a leader,
   * a machine gunner or another sniper, then the rest, and a tank closed up or a lorry last; nearer first within each,
   * each sniper his own way of weighing them (his roll, changed every half minute). None beyond SNIPER_DRILL.range.
   */
  private sniperMark(e: LandUnit, m: Man): Man | undefined {
    const tq = this.squads.get(e.id), t = this.b.t;
    if (!tq) return undefined;
    const rank = (x: Man): number => x.role === 'tank' ? (x.buttoned || x.cmdDown !== undefined ? 5 : 0)
      : x.role === 'officer' ? 1 : x.lead || (x.hasSec && x.role === 'rifle') ? 2
      : x.role === 'mg' || x.role === 'hmg' || x.role === 'sniper' ? 3 : VEHICLE.has(x.role) ? 6 : 4;
    let best: Man | undefined, bs = Infinity;
    for (const x of this.standing(tq)) {
      const d = Math.hypot(x.x - m.x, x.y - m.y);
      if (d > SNIPER_DRILL.range) continue;
      const sc = rank(x) * 1e4 + d * (0.6 + 0.8 * roll(this.seed, m.n, x.n, Math.floor(t / 30), 343));
      if (sc < bs) { bs = sc; best = x; }
    }
    return best;
  }

  /** The block's men, for tests and the browser page. */
  squad(id: number): { phase: Phase; men: Man[]; veh: Man[]; fo: Man[] | null } | undefined {
    const sq = this.squads.get(id);
    return sq ? { phase: sq.phase, men: sq.men, veh: sq.veh, fo: sq.fo } : undefined;
  }
}

/**
 * Who is on a block's tray, model by model (the rules lift the last first, so model 0 stands longest): a full tray of
 * foot has its officer, two machine guns (one a team), its anti-tank man and its riflemen, the two teams interleaved
 * so both thin together; engineers carry charges in their last two; a cavalry tray's every fourth man holds the horses
 * once they are off; a regiment's thin tray has a machine gun and riflemen. Tanks and guns are each their own, and so
 * is each of a support team's machine guns or mortars (release 2), with its crew.
 */
export function rolesFor(kind: Kind, tray: number, n: number, team?: Team): [Role, 0 | 1 | 2][] {
  const out: [Role, 0 | 1 | 2][] = [];
  for (let k = 0; k < n; k++) {
    if (kind === 'arm') { out.push(['tank', (k % 2 ? 2 : 1)]); continue; }
    if (kind === 'art') { out.push([team === 'mg' ? 'hmg' : team === 'mor' ? 'mortar' : team === 'snp' ? 'sniper' : 'gun', 0]); continue; }
    if (tray >= 8) {
      if (k === 0) out.push(['officer', 0]);
      else if (k === 1) out.push(['mg', 1]);
      else if (k === 2) out.push(['mg', 2]);
      else if (k === 3) out.push([kind === 'fort' ? 'mg' : 'at', kind === 'fort' ? 1 : 0]);
      else {
        const team: 1 | 2 = k % 2 ? 2 : 1;
        if (kind === 'eng' && k >= tray - 2) out.push(['sapper', team]);
        else if (kind === 'cav' && k % 4 === 3) out.push(['holder', team]);
        else out.push(['rifle', team]);
      }
    } else out.push(k === 0 ? ['mg', 1] : ['rifle', k % 2 ? 2 : 1]);
  }
  return out;
}

/**
 * The rest of a model's section, drawn as sections (Drill.sections; DR.sections): each [role, keeps by its weapon or
 * officer (Drill.pairs), a scout]. A rifle section by its army: its automatic weapon, that weapon's number twos and
 * ammunition bearers, its scouts, its riflemen (its key man is its leader). The headquarters: the officer's runners. A
 * machine-gun section: two loaders and its leader. An anti-tank team: the loader. Assault pioneers: two more with
 * charges, and riflemen. A horse holder: two more. A field gun: her crew. A support team's weapon (drawn with its three):
 * its ammunition bearers. A tank: none (her crew is inside).
 */
/** A man's group in his block: his section (its key man's k), and drawn as platoons which of its groups (Man.sub). */
const grp = (m: Man): number => (m.sec ?? m.k) * 8 + (m.sub ?? 0);

/** A rifle platoon by army (drawn as platoons): its squads, the key man's own among them, and its headquarters' men. */
export function platoonOf(nat: string): { squads: number; hq: number } {
  const P = DR.sections.platoon, p = P[nat] ?? P.default;
  return { squads: Math.max(1, Math.min(7, p.squads)), hq: Math.max(1, p.hq) };
}

/**
 * How many men a block's key men put on screen at a tier (GR3): 1, each key man and his section; 2, as well a rifle key
 * man's platoon (its other squads, each on its leader, and its headquarters). Counted as the 3D game shows them: a gun,
 * a tank and a lorry are no men (a gun's crew is its section), and a support team's weapon comes with the three the 3D
 * game draws beside it (drill.json sections: hmg 7 and mortar 8 count them).
 */
export const menOnScreen = (r: Role): number => (r === 'hmg' || r === 'mortar' ? 3 : VEHICLE.has(r) ? 0 : 1);
export function menDrawn(nat: string, keys: Role[], tier: 1 | 2): number {
  let c = 0;
  for (const r of keys) {
    c += menOnScreen(r);
    const sec = sectionOf(nat, r);
    c += sec.length;
    if (tier === 2 && r === 'rifle') { const P = platoonOf(nat); c += (P.squads - 1) * (1 + sec.length) + P.hq; }
  }
  return c;
}

export function sectionOf(nat: string, key: Role): [Role, boolean, boolean][] {
  const S = DR.sections, out: [Role, boolean, boolean][] = [];
  const add = (r: Role, c: number, pr = false, scout = false): void => { for (let i = 0; i < c; i++) out.push([r, pr, scout]); };
  switch (key) {
    case 'officer': add('rifle', S.officer - 1, true); break;
    case 'mg': add('loader', 2, true); add('rifle', S.mg - 3); break;
    case 'at': add('loader', S.at - 1, true); break;
    case 'sapper': add('sapper', 2); add('rifle', S.sapper - 3); break;
    case 'holder': add('holder', S.holder - 1, true); break;
    case 'gun': add('crew', S.gun - 1, true); break;
    case 'hmg': add('loader', S.hmg - 3, true); break;
    case 'mortar': add('loader', S.mortar - 3, true); break;
    case 'sniper': add('spotter', 1, true); break;
    case 'rifle': {
      const R = S.rifle[nat] ?? S.rifle.default;
      add('mg', 1); add('loader', R.loaders, true); add('rifle', R.scouts, false, true); add('rifle', R.men - 2 - R.loaders - R.scouts);
      break;
    }
    default: break;
  }
  return out;
}

/**
 * Where a block's n-th wreck lies in its box, metres across (right of its middle) and along (forward): the one formula
 * the rules use to lay a knocked-out tank's wreck (sim.ts wreck) and the drill uses to place each tank, so a tank burns
 * where she stood. Fixed by the block and the count, never by the battle's dice.
 */
export function wreckOffset(id: number, n: number, w: number, d: number): [number, number] {
  return [(mix(id * 977 + n * 131 + 7) - 0.5) * w * 0.9, (mix(id * 613 + n * 389 + 3) - 0.5) * d * 0.8];
}
