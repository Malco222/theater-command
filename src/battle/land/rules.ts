// The land battle's numbers, in one place so they can be tuned (TODO(polish): tune against played battles and the
// fairness table; every value here is a first guess checked only by the parity test).
//
// Abstract on purpose (ruling 217): a block wears down the blocks it is in contact with at a steady rate set by its
// own power, the ground and which side it hits; nerve drains with losses. No weapons, rounds or ballistics.

import type { Ground } from './field';
import ground from '../../../data/campaign/ground.json';
import support from '../../../data/campaign/support.json';

/** The card's own figures for tanks with no infantry beside them (ground.json arms; support.json alone). */
const ARMS = (ground as unknown as { arms: { foot: string[]; alone: Record<string, number>; defence: { alone: Record<string, number> } } }).arms;
const SUPPORT_COVER = (support as unknown as { antiTank: { alone: { cover: number } } }).antiTank.alone.cover;

export type Kind = 'inf' | 'mot' | 'arm' | 'cav' | 'mtn' | 'fort' | 'art' | 'eng';
export type Motion = 'foot' | 'wheels' | 'tracks' | 'guns' | 'fixed';
/**
 * A support team's arm (release 2): a machine-gun team, a mortar team, or a sniper team ('snp': sniper teams, release 2,
 * LAND.snipers; only on the field where its switch put one there, withSnipers). A ticket force of this kind makes one.
 */
export type Team = 'mg' | 'mor' | 'snp' | 'atg';
export const TEAMS: readonly Team[] = ['mg', 'mor', 'snp', 'atg'];

export const MOTION: Record<Kind, Motion> = { inf: 'foot', mtn: 'foot', cav: 'foot', eng: 'foot', mot: 'wheels', arm: 'tracks', art: 'guns', fort: 'fixed' };

/** How near a hedge line counts as on it, metres: a block hiding there (LAND.hide.hedge), a hedge point picked for a cut (LAND.cutters). */
const HEDGE_NEAR = 12;
/** Fire at a block found by its own fire but not yet located: its share, and for how long (LAND.hide.locate); smoke's share too (LAND.smoke). */
const LOCATE = { secs: 25, fire: 0.5 };
/** An army's section smoke (LAND.smoke.means): how far beyond its front it lays the line, how long the screen stands, and how many it lays a battle. */
export interface SmokeMeans { reach: number; hang: number; count?: number }

export const LAND = {
  /** Metres a second over open ground, battle time (the field is 3 km by 2 km; contact comes in a few minutes at x1). */
  speed: { inf: 6, mtn: 5.5, cav: 9, eng: 5.5, mot: 11, arm: 10, art: 4, fort: 0 } as Record<Kind, number>,
  /** Radians a second a block can turn. */
  turn: { inf: 1.1, mtn: 1.1, cav: 1.4, eng: 1.1, mot: 0.9, arm: 0.8, art: 0.5, fort: 0 } as Record<Kind, number>,
  /**
   * How far a block's blows carry, metres between edges. Guns fire over the line from well back. Tanks reach no further
   * than lorried infantry: at 380 they stood off out of the infantry's reach and struck without reply, pricing armour
   * again on top of the card, which counts it already (b418, b420: the desert villages ran 38 points over their card).
   */
  reach: { inf: 200, mtn: 200, cav: 140, eng: 140, mot: 220, arm: 220, art: 1500, fort: 300 } as Record<Kind, number>,
  /**
   * Long shots (release 2; the land playtest's AI-10, 15 December 2026: tanks duelled at about 190 metres, muzzle to
   * muzzle on open steppe; LandBattle.long): a tank block fires on an enemy tank block it can see out to 'reach' metres,
   * and one sent at a tank block stands and fights it from 'stand' of that, not from its reach against foot. Against
   * everything else its reach is as ever (b418: at 380 metres tanks struck foot that could not answer), and the nearest
   * enemy is still its first. Past its old reach a blow weighs less the further it goes, evenly down to 'far' of itself
   * at 'reach'. Needs line of sight (LAND.los): with it off no block knows what hides a tank, so nothing changes.
   *   reach: tank actions in North-West Europe in 1944 and 1945 were fought at 701 yards (640 metres) on average, 556
   *     casualties of the US First and Third Armies and the British Second Army, and most often near 330 yards (300
   *     metres): the Ballistic Research Laboratories' 1951 paper, as Nicholas Moran quotes it ("The Chieftain's Hatch:
   *     Range Maths"). So they open at about the average and close to about the commonest.
   *   far: this game's judgment, set with 'bounds' so that who wins stays as it was: a blow at 600 metres does a quarter
   *     of one at 200.
   *   bounds: what a tank block's fire at tanks keeps while it is on the move ('moving' for everything else): tanks come on
   *     at tanks in turns, some halted and firing while the others drive ("The platoon advances by fire and maneuver, one
   *     section always covering the advance of the infantry and the other section", the US Army's FM 17-30, Tank Platoon,
   *     1942, paragraph 40). Without it the side that must cross those last hundreds of metres paid for the whole way:
   *     attackers fell from 58.6 to 54.6 wins in 100 (348 battles with tanks on both sides, the same seeds).
   */
  long: { reach: 600, stand: 0.55, far: 0.25, bounds: 0.7 },
  /** Frontage and depth in metres. */
  size: { inf: [150, 40], mtn: [140, 40], cav: [150, 50], eng: [120, 40], mot: [140, 60], arm: [130, 60], art: [110, 50], fort: [140, 50] } as Record<Kind, [number, number]>,
  /** Models on a full-strength tray (the art director, 17 November): one fades off for each share lost. */
  figures: { inf: 12, mtn: 12, cav: 12, eng: 12, fort: 12, mot: 6, arm: 4, art: 3 } as Record<Kind, number>,
  /**
   * The share of a block's own power it takes off its target each second, at full strength and in the open. Slow
   * enough that a close fight runs two or three minutes from the first contact, time for three or four choices
   * (ruling 226(2); tests/battle-land.test.ts). A sixth slower since tanks close to their reach (b418), which had cut
   * the quickest fights under a minute and a half.
   */
  rate: 0.00125,
  /** Blows struck on the march, or on a block giving ground at the brink (b496(1)), and by a block that is wavering. */
  moving: 0.4,
  wavering: 0.7,
  /** Guns: their share against what they hit, the extra they take off nerve, and what they can do when the enemy is on top of them. */
  guns: { punch: 0.35, nerve: 1.5, close: 0.3, closeAt: 160 },
  /**
   * Support teams (release 2; Brian, 21 Nov 03:49Z: "units you can place at the begining of a battle on your side and
   * they can then attack from the back of the battle"; 03:57Z: built in the campaign apart from the infantry). A team
   * is a gun block ('art', so it stays back, fires on and is brought up into reach as guns are) with its own numbers:
   *   reach: metres between edges its fire carries. A machine-gun team's tripod guns reach over the heads of its own
   *     line; a mortar team's tubes lob further, short of the guns'.
   *   punch, nerve: as the guns' (above): its share against what it hits, and the extra it takes off nerve. Machine
   *     guns harm little and pin hard; mortars fall between.
   *   close, closeAt: its share when the enemy is within closeAt (a mortar cannot drop its bombs on a man beside it;
   *     a machine gun fights best close).
   *   armour: its share against tanks (bullets and light bombs do little to armour).
   *   speed (m/s, battle time, as LAND.speed), size (frontage and depth, m), figures (models on a full tray).
   * First guesses; the campaign's card prices the teams (stage 2), and the field only shares that out (b418).
   */
  /** The setup step (release 2): metres a placed gun or team keeps clear of every other block. */
  placeClear: 12,
  /**
   * Direct command (release 2; Brian, 22 November: "I want to be able to click a unit and point where I want them to
   * go"). At the double: a 'move' with run goes LAND.double.pace faster by its motion (foot run; lorries and tanks at
   * their best; guns are towed as fast as they go), is struck 'exposed' harder while on the run (upright men in the
   * open), and strikes 'blows' as hard for 'winded' seconds after (men getting their breath). Orders by radio: an order
   * of the player's reaches a block 'delay' seconds after he gives it, 'cut' times that when its headquarters is hit
   * (wavering, or under 'hqAt' of its strength: the runners go instead of the wireless). Neither is felt unless the
   * player orders a run, or the battle is opened with radio on. 'nations': each army's wait as a multiple of 'delay',
   * by the last year it held ([through year, times], the first that covers the battle's year; 1 where not listed):
   * the historian's (22 November 05:20Z, 'L as held'): Soviet 1941-42 twice (few sets below battalion: telephone and
   * runners), Japanese twice, Italian one and a half, German infantry a quarter more (telephone and runners more than
   * wireless); 1943 on, the Soviet a quarter more as the German (ours). A tank block waits as its model's share with a
   * set talks (data/battle/armour.json radio, the modeller's sheet: a radio in every German, American and British
   * tank; two T-34s in five to 1943) and the rest as its army's foot.
   * 'own': with each army its own kit (LandBattle.ownkit), one wait for every army by its kit's year in place of
   * 'nations': a quarter more through the 1942 kit (sets few below battalion, telephone and runners first: the German
   * figure above, the middle of the table), the plain wait from the 1943 kit, when the pack sets came in quantity (the
   * American SCR-536 and SCR-300 "well into 1943", the German Feldfu in the forward echelon: LAND.phones.fallback's own
   * sources). A tank block still waits as its model's share with a set.
   */
  double: { pace: { foot: 1.5, wheels: 1.2, tracks: 1.15, guns: 1, fixed: 0 } as Record<Motion, number>, exposed: 1.25, blows: 0.75, winded: 20 },
  radio: {
    delay: 5, cut: 3.5, hqAt: 0.5,
    nations: { SOV: [[1942, 2], [9999, 1.25]], JAP: [[9999, 2]], ITA: [[9999, 1.5]], GER: [[9999, 1.25]] } as Record<string, [number, number][]>,
    own: [[1942, 1.25], [9999, 1]] as [number, number][],
  },
  /**
   * Measured armour (release 2; Brian, 22 November 04:03Z to 04:16Z; armour.ts): off unless the battle is opened with it
   * (LandBattle.measured). A tank block's blow on a tank block, or a gun's over open sights, weighs the chance its
   * model's gun gets through the face it strikes at that range against the field's par for that face, held within
   * [lo, hi] (a Sherman's 75 on a Tiger's front all but nothing, a Tiger's 88 on a Sherman twice par and more). The
   * computer's tank blocks go round to the flank or rear of a tank block whose front they weigh under 'flankBelow' at
   * 'flankAt' metres, where her side or rear weighs 'flankBetter' times her front or more ('flankFor': the most battle
   * seconds they spend getting there before they go in anyway).
   */
  armour: { lo: 0.15, hi: 3, flankBelow: 0.35, flankBetter: 2, flankAt: 200, flankFor: 150 },
  /**
   * Hidden in the woods (release 2; Brian, 22 November 04:18Z: "if you put units in the forest then they aren't visible
   * to the enemy until you get close or they start shooting. this allows you to do ambushes"). Off unless the battle is
   * opened with it (LandBattle.hideOn). A block standing in woods when the clock starts is hidden from the other side:
   * its blocks never strike it nor are sent at it, and its staff never plans against it. It is found when an enemy
   * block's edge comes within 'sight' metres of its own (by its motion: men lying still under the trees are seen last,
   * engines and tracks are heard first), when it opens fire, when it is struck, or when it leaves the woods; moving
   * inside them keeps it hidden. Until then it holds its fire till an enemy is within 'ambush' metres (by its motion; a
   * machine-gun team's 'mg'; 0: it never holds, as tanks fire at their reach and guns as they always do, and so gives
   * itself away) unless it is ordered to attack or fire. Its first 'surprise.secs' seconds of fire strike 'punch' times as hard and shake 'nerve' times as much: the
   * first volley from close cover at men in the open, the shock of an ambush. Infantry ambushes in close country were
   * sprung at 50 to 150 metres (the US Army's FM 7-10, 1944; German forest-fighting notes, 1943), and troops still and
   * camouflaged under trees were seldom seen beyond 50 to 100. The computer's staff, defending, puts up to
   * 'staff.blocks' foot blocks of its line into woods on the enemy's way in before the clock starts (up to 'staff.ahead'
   * metres forward or 'staff.back' back, 'staff.across' to either side, inside its own ground as the player's are), and
   * keeps every hidden block of its line where it is, holding its fire, until it is found. An attack that sees none of
   * the enemy goes forward 'staff.ahead' metres at a time until it finds them.
   *
   * The historian's check (22 November 05:20Z; the Normandy hedgerows, 1944: "they could not see the Germans, but the
   * Germans could see them"):
   * - A block on a hedge line (within 'hedge.near' metres of one: hedgerow, lane bank, wood edge, garden hedge or wall,
   *   where the 3D game has handed the field's hedges over) hides as in woods. In woods themselves (true forest, sight
   *   25 to 75 m) hidden foot and machine guns hold their fire to 'forest' metres; on a hedge line, to 'ambush'. The men
   *   drawn on foot cross a hedge at its nearest gate (within 'hedge.gap' metres of the gap's middle; looks only).
   * - A hidden block that opens fire is found but not yet located: the fire back at it strikes 'locate.fire' as hard for
   *   'locate.secs' seconds, or until an enemy comes within its 'sight'.
   * - A tank or lorry moving inside cover is heard at 'heard' metres (by its motion; 0: as 'sight').
   * - Its ambush shakes a block caught moving in the open 'surprise.open' times (not 'nerve'), and its side's mortar
   *   teams strike what the ambush is firing on 'surprise.mortar' times as hard in those seconds (pre-sighted on the gaps).
   * - Reconnaissance by fire: a block told to fire on a stretch of cover (the player's land:fire at a point; the
   *   computer's attack once it has been ambushed, at the cover ahead in its lane) strikes a block hidden within
   *   'search.reach' metres of it at 'search.blow', and finds it about 'search.odds' times in 'search.every' seconds.
   * - Snow deadens the field (release 2, off unless the battle is opened with it, LandBattle.hush; Brian, 28 November 2026:
   *   "in winter, gunfire and engines carry half as far, so ambushes get closer before they're heard"; the design
   *   director's ruling DD-0236, form 2): where snow lies on the field at 'snow.from' or more (the depth at which the 3D
   *   game's ground answers shells and tracks as snow), a tank moving in cover is heard only 'snow.heard' as far. His
   *   half, and a cautious one: over 5 to 35 cm of fresh soft snow a sharp sound near the ground was 10 to 19 dB weaker
   *   at 60 m and about 20 at 100 (6 dB is half the distance). It is fresh snow's figure for all snow, the row's one
   *   simplification: over old crusted snow, and on still nights of hard frost, sound carries farther, and the game has no
   *   fact for either. The 3D game's sound takes its half from here (tests/land-snowquiet.test.ts).
   */
  hide: {
    sight: { foot: 60, wheels: 150, tracks: 150, guns: 100, fixed: 0 } as Record<Motion, number>,
    heard: { foot: 0, wheels: 0, tracks: 350, guns: 0, fixed: 0 } as Record<Motion, number>,
    ambush: { foot: 150, wheels: 150, tracks: 0, guns: 0, fixed: 0, mg: 200 } as Record<Motion | 'mg', number>,
    forest: 100,
    surprise: { secs: 20, punch: 1.5, nerve: 2, open: 2.5, mortar: 1.25 },
    locate: LOCATE,
    search: { reach: 60, every: 10, odds: 1 / 3, blow: 0.5, ahead: 300, lane: 150 },
    hedge: { near: HEDGE_NEAR, gap: 3 },
    staff: { blocks: 2, ahead: 400, back: 100, across: 200 },
    guns: { ahead: 100, back: 250, across: 300 },
    snow: { from: 0.5, heard: 0.5 },
  },
  /**
   * Line of sight (release 2; the land playtest's AI-6 and GROUND-1, 15 December 2026: "the rules have no line of
   * sight"; LandBattle.sight, sight.ts). Off unless the battle is opened with it. A block strikes straight only at an
   * enemy block it can see, front to front, along any of three lines (the middles', and either flank's, each end 'flank'
   * of its half width out), asked once every 'every' seconds for each pair. A line is shut by:
   * - a hedge line the 3D game handed over (hedgerow, lane bank, garden hedge, wall; whether or not the bocage row is
   *   on) more than LAND.hide.hedge.near metres beyond either block's own ground, standing higher than the line there
   *   ('hedge', metres over the ground: a Norman bank and hedge 3 to 4 m, LandField.cpp's own; a garden hedge a man's
   *   height, a knob; a wall 1.3 to 1.9 m, LandField.cpp's AddWall, so a tank sees over a wall a man lies behind);
   * - more than LAND.hide.forest metres of woods (in forest a man sees no further: the hidden block's hold, and a sniper
   *   team's edge, LAND.snipers.edge);
   * - more than 'built' metres of houses (buildings and industry; suburb's half, its houses standing apart; a knob: two
   *   cells, a street's houses either side);
   * - the ground above the line anywhere between, each end's eye 'eye' metres over its own ground (by how it moves:
   *   a man kneeling to fire, a tank's sights, a gun's layer; knobs), on the heights as the 3D game draws them (a
   *   river's bed 2 m under its lowest bank: LandField.cpp's mend; the rules' own heights lay it at sea level less 2 m).
   * Fire from far back (not direct: guns beyond their close range, mortar teams) falls on what a block of its side
   * within 'far' metres sees (its observers; the guns' own reach, LAND.reach.art), or, while its side's aircraft are
   * over the field, on a block not in woods or houses. A block on an attack order that cannot see its target walks on
   * at it until it can. A blow struck straight across a hedge the target lines (within its own ground and
   * LAND.hide.hedge.near of its middle) takes the better of its ground's cover and the hedge's: 'bank', the ground in
   * LAND.cover whose figure it gives (an earth bank and hedge, or a lane's bank, as woods; a wall as rock; a garden
   * hedge as rough); men and guns only, never from the air. With hiding on, a block in cover that has gone 'calm'
   * seconds unstruck and not firing, with no enemy within 'clear' metres, hides again (AI-5; a sniper team's slip,
   * LAND.snipers.slip's secs and clear). The card prices none of it (b418): it is the field's own.
   * Ending battles in daylight (22 December 2026: with sight on, the main effort stood on its start line all day when
   * the block it was sent at had gone to ground, and attacks in streets and woods met too late for the clock):
   * - An attack knows where a block that went to ground was last seen, and goes on at that place till it finds it, or
   *   gets there and nobody is there ('press': 1 on, 0 off).
   * - A block that cannot see the one it is sent at, and is in a fight with another within 'stand' of the reach it
   *   closes to, stands and fights that one, never walks past it under its fire (0: walks on); and among trees, houses
   *   and hedges it never walks past one within 'pass' metres (a grenade's throw), whoever it was sent at.
   * - While an attack has found less than half of their line, a block sent at one more than 'front' metres to one side
   *   goes forward in its own lane till it finds one there or is level with him, then turns in on his flank (ai.ts goIn;
   *   0: straight at him, the whole army at the one enemy in sight).
   * - Guns and mortar teams with nobody seen to fire on fire by the map, where an enemy is known to stand or was last
   *   seen, at 'area' of their blow (a place, not a seen target: the rules' own figure, LAND.smoke.share and
   *   LAND.hide.locate.fire; 0: they wait). Straight fire never passes a shut line.
   * - Close fighting: foot and lorried infantry within 'close.within' metres (the hidden man's sight, LAND.hide.sight)
   *   strike men and guns 'close.punch' as hard where either stands on 'close.ground' or lines a hedge: grenades and
   *   submachine guns, either side alike. A knob.
   * - The day runs 'day' times as long: an army that has to find its enemy first meets him later (in a city's streets
   *   by about a minute). In the open the battle is over before it.
   * - At nightfall a defence at 'night.bar' of its breaking point or more, 'night.over' nearer to it than the attack to
   *   its own, with the attack's line still within 'night.near' metres of it, gives up its ground in the dark; else it
   *   holds, as ever (knobs).
   */
  los: {
    every: 1, step: 12.5, flank: 0.6, far: 1500, built: 50,
    eye: { foot: 1.5, wheels: 2.0, tracks: 2.3, guns: 1.2, fixed: 1.0 } as Record<Motion, number>,
    hedge: { hedgerow: 3.5, bank: 3.5, garden: 1.8, wall: 1.6 } as Record<string, number>,
    bank: { hedgerow: 'woods', bank: 'woods', garden: 'rough', wall: 'rock' } as Record<string, Ground>,
    calm: 30, clear: 150,
    press: 1, stand: 1, pass: 30, area: 0.5, front: 250,
    close: { within: 60, punch: 1.5, ground: ['woods', 'buildings', 'industry', 'suburb', 'blown'] as Ground[] },
    day: 1.25,
    night: { bar: 0.6, over: 0.15, near: 200 },
  },
  /**
   * Night patrol (release 2; Brian, 22 November 17:33Z: "lets do all three but make it where we can toggle it off if
   * someone doesnt want it"; the design director, 18:36Z, Q6 to Q8; LandBattle.patrol): off unless the battle is opened
   * with it, and it needs hiding on (LAND.hide): with hiding off nothing is hidden to find, so no patrol goes out and
   * nothing is drawn. The night before the battle the attack sends one reconnaissance patrol from a block of its line
   * on foot (the computer's always, from its most forward; the player's only by his order while he places his army):
   * settled once as the clock starts, on its own stream ('patrol:' and the seed), never the battle's dice. Two draws,
   * always both, found first: with chance 'found' the defence's most forward hidden post is found before a shot is
   * fired (it springs no ambush, and the attack's first plan counts it); with chance 'caught' the patrol is caught and
   * the defence is alerted, ready but not stronger (the card prices the digging already, b418): one more of its blocks
   * takes a hidden post by the computer's own ambush rule (LAND.hide.staff), a computer defence's reserve starts
   * toward the attack at once as a bold defence's does (styles defShift), and the patrol's block loses the patrol's men
   * from its strength (its nerve untouched). Both can happen: the rear man gets the report home (Infantry Training
   * 1937, sec. 35).
   *   found, caught: the design director's knobs (18:36Z, Q6). No army's rate is sourced; the only tally is approximate,
   *     the 38th (Irish) Brigade's war diary, Italy, December 1944, about 106 patrols: about 24% saw or found something
   *     and about 42% made contact (the tactics thread's readings, 22 November 18:40Z).
   *   size: men in a reconnaissance patrol, by army. USA 4 (FM 21-75, 1944, ¶86g: "three to six men"); the UK and her
   *     kin 3 ("an officer or sergeant and two men who go out at night": a British junior officer, Intelligence Bulletin,
   *     August 1943); SOV 4 ("three- to five-man teams": Sasso, Leavenworth Paper 6, p. 12); JAP 10 ("approximately one
   *     squad (10 men)": Intelligence Bulletin, July 1944); GER 10 (patrols "not less strong than a squad": German
   *     Motorized Infantry Regiment, MIS 1942, ¶40); FRA and VIC 2 (night patrols "by riflemen alone": Passmore 2025;
   *     the count a knob); ITA 4 (unsourced: knob); every other army '_' 4 (knob). Kin follow Britain, Vichy France.
   *     Its pictures, and the men its block loses when it is caught. With each army its own kit (LandBattle.ownkit),
   *     every army's patrol is '_'.
   *   night: battle seconds the patrol is out, before the clock starts (negative: the night before). Looks only, a knob.
   */
  patrol: {
    found: 0.4,
    caught: 0.3,
    size: { USA: 4, UK: 3, CAN: 3, AUS: 3, NZL: 3, SAF: 3, IND: 3, SOV: 4, JAP: 10, GER: 10, FRA: 2, VIC: 2, ITA: 4, _: 4 } as Record<string, number>,
    night: { t0: -2400, t1: -600 },
  },
  teams: {
    mg: { reach: 800, punch: 0.35, nerve: 2.5, close: 1, closeAt: 0, armour: 0.15, speed: 5, size: [70, 30], figures: 3 },
    mor: { reach: 1200, punch: 0.4, nerve: 1.8, close: 0.3, closeAt: 100, armour: 0.5, speed: 4.5, size: [80, 40], figures: 3 },
    // Sniper teams (release 2, LAND.snipers): a few aimed rounds a minute, each at a man who matters; no harm to armour.
    snp: { reach: 600, punch: 0.12, nerve: 4, close: 0.25, closeAt: 80, armour: 0, speed: 5, size: [40, 20], figures: 2 },
    // Anti-tank batteries (release 2, LAND.atguns): guns laid straight at what they see, tanks first.
    atg: { reach: 700, punch: 0.55, nerve: 1.2, close: 1, closeAt: 0, armour: 2.2, speed: 5, size: [70, 30], figures: 3 },
  } as Record<Team, { reach: number; punch: number; nerve: number; close: number; closeAt: number; armour: number; speed: number; size: [number, number]; figures: number }>,
  /**
   * The crews of support weapons under bombs and shells (release 2, sim.shelled; only blocks the `teams` and `atguns`
   * switches put on the field): men who serve a gun in the open are neutralised long before they are killed. Struck by a
   * mortar team or by artillery, their own blows weaken by 'fire' at the most, for 'secs' after each strike: in full where
   * the striker weighs 'bite' of them or more, less where it is lighter.
   */
  crews: { fire: 0.5, secs: 6, bite: 0.6 },
  /**
   * Anti-tank guns of their own (release 2; Brian, 23 December 2026: "generals can place them in the starting deployment
   * phase if they have them", "if their crews get killed then the anti tank gun is out of action"; at-guns.ts,
   * withAtGuns). Only where the switch put them on the field: a support team block ('atg', LAND.teams.atg) of a corps
   * that has the guns, carved from that corps' own power, so the card's odds stand (b418). A battery's weight is its
   * crews': as they fall its guns fall silent, and it strikes with what is left.
   *   share: the share of such a corps' power in its anti-tank guns; men: of its men who serve them (few men, much metal).
   *   kinds: the arms that bring them.
   *   per: one battery for every 'per' of those corps' blocks, at least one, at most 'most' a side.
   *   first: how much nearer a tank block counts than any other when it picks what to fire at (its score's multiplier).
   *   hold: hidden, it lets the enemy come on and opens fire only within these metres: tanks and lorried men ('wheels'),
   *     men on foot ('foot'). Every shot after gives it away, as any hidden block's does (LAND.hide). Not in an attack
   *     once the army's own foot are in the fight: there it is up to help them forward, and fires its whole reach.
   *   cover: the ground it can hide on, beside woods and a hedge line: the edge of a town.
   *   lay: where a staff puts them before the clock starts, metres from its foremost foot ('def', 'att': how far behind
   *     and ahead of it), looking for cover with open ground before it, where tanks will come: 'view' metres of it count.
   *   blast: the harm it takes from shells and mortar bombs, times this: a crew in the open behind a shield.
   */
  atguns: {
    share: 0.06, men: 0.015, kinds: ['inf', 'mot', 'mtn'], per: 4, most: 4,
    first: 0.25,
    hold: { wheels: 450, foot: 150 },
    cover: ['buildings', 'suburb', 'industry'] as Ground[],
    lay: { def: [-150, 40] as [number, number], att: [-200, -30] as [number, number], view: 500 },
    blast: 1.25,
  },
  /**
   * Machine-gun teams in the line (release 2, with the `teams` rule and line of sight both on; Brian, 23 December 2026:
   * "are their mortar and machine gun teams?", "i havent seen them yet"). They fire straight, so they stand where they
   * see: before the clock starts each is sited beside its own division's foot, where the ground lies most open before it
   * (siteTeams), and later comes up only behind foot of its own part of the front, or beside it where houses and trees hide the enemy
   * from behind it, one team to a block (ai.ts teamUp).
   * Drawn up 250 m back with the guns, houses and woods before them, most of them saw nobody all day, and then all went
   * to the one block first in a fight.
   *   lay: how far behind and ahead of the front edge of that foot, metres ('def', 'att'); view: the metres of ground
   *     before it that count; shelter: what cover is worth beside a whole open view (1.5).
   *   across: how far along the front it goes to stand behind a block in a fight, metres.
   *   nest: a defender's line that runs through a town sees nothing past the next houses. Where no place beside that foot
   *     has more than 'under' of an open view, its team takes a nest in the houses up to 'ahead' metres before them.
   */
  teamLine: {
    lay: { def: [-160, 0] as [number, number], att: [-160, -30] as [number, number] }, view: 600, shelter: 0.2,
    across: 300,
    nest: { under: 0.2, ahead: 40 },
  },
  /**
   * Sniper teams (release 2; Brian, 25 November 16:07Z: "should we add snipers? how would that impact the battle?", then
   * "yes" to a small specialist team, not a common unit, small in kills and large in nerve and tempo; the design form at
   * snipers/form.md, ruled by the design director). Only where the switch put them on the field (withSnipers): a team
   * is a support team block ('snp', LAND.teams.snp) carved from its side's own foot power, so the card's odds stand (b418).
   *   share: the share of a side's foot power its army gives its snipers, by doctrine, never by the year (the design
   *     director's ruling of 25 November 16:30Z, Q2: the history start's level of each army's doctrine; the historian
   *     checks the order): the Soviet sniper movement, a sniper in every rifle platoon; Finland; Japan; Germany's
   *     Scharfschuetzen; Britain's sniper section of eight a battalion; a few scoped rifles a company in the US Army;
   *     France; Italy; '_' any other. Read through sniperShare, never here.
   *   kin: a nation that takes its senior partner's share, as smoke's kin do.
   *   foot: the arms that give: the card's own arms on foot (data/campaign/ground.json arms.foot), never tanks, guns,
   *     engineers, fortress troops or teams.
   *   per: one team for every 'per' foot blocks, at least one, at most 'most'. xp: picked men, their foot's own
   *     (power-weighted) plus 'xp', no higher than 'xpTop'.
   *   cover: the ground a sniper team hides on (beside woods and a hedge line, as every block): buildings, rubble, rough.
   *   edge: in woods (off a hedge line) it reaches a target beyond LAND.hide.forest only where its line to it leaves the
   *     woods within 'edge' metres: it shoots from the edge.
   *   find: each second it fires from hiding it is found with odds 1 - (1 - f)^(dt / 'every'), f 'far' while its target
   *     is beyond 'near' metres, 'close' within, times ('xp' - its experience); 'hunt' times that where an enemy sniper
   *     team stands within its reach. Found, it is not yet located for 'locate' seconds. Its own dice, keyed by place.
   *   quiet: any blow that lands on it holds its fire until 'quiet' seconds after the last (MG fire on suspected spots).
   *   slip: found, on its hiding ground, unstruck for 'after' seconds and no enemy within 'clear' metres, it holds its
   *     fire 'secs' seconds while it moves, then hides again if all of that still holds; struck meanwhile, it stays
   *     found. At most 'most' slips a battle, none below 'str' of its strength.
   *   back: at 'back' of its strength, or at the rout nerve, it withdraws to its own edge, never routs.
   *   bite: the weight of its blows against its target: b = min(1, r / 'bite'), r its striking weight (power0 x (0.35 +
   *     0.65 str/str0)) over its target's power0. Every side effect scales with it. 0.6 by the gate (the design
   *     director, 25 November 17:48Z, mend step 2): at 0.15 a team bit a whole block in full and its pin ran attacks
   *     into the clock (practice fields -0.07 attack wins); at 0.6 a division's bite is about SOV 0.16, GER 0.13,
   *     UK 0.10, USA 0.06, ITA 0.05, a second or two of its march, and leaders down a quarter as deep.
   *   pin: a block on foot struck by it moves at pace x (1 - 'pace' x b) for 'secs' seconds, at most LAND.pin.most
   *     seconds a battle (men go to ground and crawl).
   *   lead: for 'secs' after a strike, the block steadies on its xp x (1 - 'xp' x b) (its leaders are the ones shot).
   *   take: once found and located it takes harm 'fragile' times (two men, no depth), and 'blast' more from mortars, guns
   *     and tanks (the window it fires from is blown in).
   *   pick: its choice of target, the score's multiplier (lower first): foot on the move with pin time left, a found
   *     enemy sniper team, a machine-gun team, still foot, guns and mortars, a tank block with heads out, one closed up;
   *     one routing only where nothing else is in reach. The player's order beats them all.
   *   keep, behind: the computer's: it keeps 'keep' metres from any found enemy block, and an attacking team takes
   *     its cover within 'behind' metres behind its leading foot.
   */
  snipers: {
    share: { SOV: 0.03, FIN: 0.03, JAP: 0.03, GER: 0.025, UK: 0.02, USA: 0.012, FRA: 0.012, ITA: 0.01, _: 0.012 } as Record<string, number>,
    kin: { CAN: 'UK', AUS: 'UK', NZL: 'UK', NZ: 'UK', SAF: 'UK', IND: 'UK', VIC: 'FRA' } as Record<string, string>,
    foot: ['inf', 'mtn', 'mot', 'cav'],
    per: 4, most: 3, xp: 0.15, xpTop: 0.9,
    cover: ['buildings', 'suburb', 'industry', 'blown', 'rough', 'rock'] as Ground[],
    edge: 100,
    find: { every: 10, far: 0.15, close: 0.4, near: 300, xp: 1.4, hunt: 2, locate: 60 },
    quiet: 5,
    slip: { after: 20, clear: 150, secs: 30, most: 2, str: 0.75 },
    back: 0.5,
    bite: 0.6,
    pin: { pace: 0.5, secs: 8 },
    lead: { xp: 0.5, secs: 30 },
    take: { fragile: 2.5, blast: 1.5 },
    pick: { moving: 0.5, snp: 0.5, mg: 0.6, still: 1, open: 1.5, closed: 3, routing: 1e6 },
    keep: 250, behind: 150,
  },
  /**
   * Pinned (release 2; the design director's ruling of 25 November 16:30Z, Q3): a block slowed by fire on it (sniper
   * teams now; machine-gun teams' suppression, if it is ruled, the same field): at most 'most' battle seconds a block for
   * the whole battle, from every cause together, counted only while it moves (LandUnit.pinTo, pinSpent). 20 by the
   * gate (the design director, 25 November 17:48Z, mend step 1; 40 as first ruled).
   */
  pin: { most: 20 },
  /**
   * A tank block closed up (release 2): its commanders down inside their hatches, seeing the field through vision slits
   * and periscopes. One meaning for every rule that closes a block up (sniper teams now; the smarter-soldiers thread's
   * fire on her and enemy foot close later): it sets LandUnit.closedTo, never draws a die, and does nothing unless a
   * switch that sets it is on. For 'secs' after the last thing that closed it: its blows on foot weigh 'foot', and it
   * finds a hidden block by sight at 'sight' of the distance.
   */
  closed: { secs: 30, foot: 0.85, sight: 0.5 },
  /** Damage and nerve by where a blow lands: [damage, nerve]. */
  aspect: { front: [1, 1], flank: [1.5, 2], rear: [2, 3] } as Record<'front' | 'flank' | 'rear', [number, number]>,
  /**
   * The damage a block takes on this ground (cover), and the speed it keeps on it, by how it moves. Fieldworks
   * ('works', dug where a block stood dug in) give no cover of their own: a blow on them takes the cover of the ground
   * they were dug into (field.dugInto; 'works' here is only for works with no record). The card counts them in the
   * defence's strength already, and the field shares out the card's own strength (ruling 217; b418: what the card
   * prices, the field draws but never prices again). Counted twice, the plain attack carried 23 points less often than
   * the card said in the campaign's dug-in battles, four in five of all it fights; counted once it lands within 3 (b407).
   */
  cover: { open: 1, field: 0.95, woods: 0.7, rough: 0.85, marsh: 1, water: 1.25, road: 1.05, bridge: 1.2, buildings: 0.55, rock: 0.75, bunker: 0.4, works: 1, blown: 1.25, suburb: 0.75, industry: 0.6, park: 0.9, sea: 0.5, surf: 1, sand: 1 } as Record<Ground, number>,
  pace: {
    foot: { open: 1, field: 0.9, woods: 0.6, rough: 0.7, marsh: 0.35, water: 0.35, road: 1.1, bridge: 1, buildings: 0.7, rock: 0.4, bunker: 0.5, works: 0.8, blown: 0.15, suburb: 0.85, industry: 0.75, park: 1, sea: 0, surf: 0.35, sand: 0.85 },
    wheels: { open: 0.9, field: 0.8, woods: 0.3, rough: 0.4, marsh: 0, water: 0, road: 1.5, bridge: 1.2, buildings: 0.5, rock: 0, bunker: 0, works: 0.5, blown: 0, suburb: 0.7, industry: 0.55, park: 0.85, sea: 0, surf: 0.25, sand: 0.5 },
    tracks: { open: 1, field: 0.9, woods: 0.4, rough: 0.6, marsh: 0.12, water: 0, road: 1.3, bridge: 1, buildings: 0.5, rock: 0, bunker: 0, works: 0.6, blown: 0, suburb: 0.75, industry: 0.55, park: 0.95, sea: 0, surf: 0.5, sand: 0.8 },
    guns: { open: 1, field: 0.9, woods: 0.4, rough: 0.5, marsh: 0.15, water: 0, road: 1.4, bridge: 1, buildings: 0.6, rock: 0, bunker: 0, works: 0.7, blown: 0, suburb: 0.75, industry: 0.6, park: 0.95, sea: 0, surf: 0.25, sand: 0.5 },
    fixed: { open: 0, field: 0, woods: 0, rough: 0, marsh: 0, water: 0, road: 0, bridge: 0, buildings: 0, rock: 0, bunker: 0, works: 0, blown: 0, suburb: 0, industry: 0, park: 0, sea: 0, surf: 0, sand: 0 },
  } as Record<Motion, Record<Ground, number>>,
  /**
   * Tanks are blind in the streets: what they strike and what they take there. Not in woods: the card prices tanks in
   * forest and on hills already (the campaign's ground rules), so the field draws them slow there but never prices them
   * again (b418). Priced twice, the panzers at Sedan carried the Meuse 21 points less often than their card said.
   */
  tanksClose: { punch: 0.6, take: 1.3, ground: ['buildings', 'industry'] as Ground[] },
  /**
   * Tanks that leave their infantry on close ground (the tactics panel, item 7; the design director, ruling 239(5)):
   * tanks see little in woods and streets, and hidden guns and close-assault teams kill those that come on alone. A
   * tank block in contact with enemy foot (the card's foot: 'foot'), with no friendly foot block within 'near' metres
   * (edge to edge), standing in woods or streets or fighting foot in fieldworks, takes that foot's blows times 'take',
   * the card's own figure for tanks alone there (1 over ground.json's arms.alone: forest for woods and fieldworks,
   * urban for streets; a defending tank the card's defence figures), on top of tanksClose. Not where that foot is
   * already in contact with friendly foot: the enemy is fixed, and a tank on its flank is the hook.
   * Never twice (b418): only the tank divisions the card counted as covered by their foot, and paid the attack for
   * fighting together, can be bitten: the card's foot divisions times 'cover' (1 on forest and urban cards, where
   * ground.ts covers a tank division with one of foot; support.json's 2 elsewhere; a defence 1), a regiment a third,
   * the first blocks first. A side with no foot has none covered: the card charged it already. On (b647): the plain
   * order lands within 0.1 point of 8df23b3 on every ground; the computer's tanks are bitten for 0.6% of their contact.
   */
  alone: {
    on: true,
    near: 200,
    foot: ARMS.foot,
    woods: ['woods'] as Ground[],
    streets: ['buildings', 'industry', 'suburb'] as Ground[],
    works: ['works', 'bunker'] as Ground[],
    take: {
      att: { woods: 1 / ARMS.alone.forest, streets: 1 / ARMS.alone.urban, works: 1 / ARMS.alone.forest },
      def: { woods: 1 / ARMS.defence.alone.forest, streets: 1 / ARMS.defence.alone.urban, works: 1 / ARMS.defence.alone.forest },
    } as Record<'att' | 'def', { woods: number; streets: number; works: number }>,
    cover: { close: 1, open: SUPPORT_COVER, def: 1, cards: ['forest', 'urban'] },
  },
  /**
   * Going in together (item 1; 7b): whether the player's group attack carries 'together', holding its tanks and lorries
   * to its foot's pace. Off (the design director, ruling 239's rider, 23:13Z, amending 239(5)): held to the slowest foot
   * of the whole order, the plain order lost 6 points on its card (15 on mountains), as LAND.hold was fitted with its
   * tanks reaching the line first. The player keeps his tanks with his foot by his own orders; the computer's groups
   * keep together by its drill (ai.ts).
   */
  together: { player: false },
  /** Metres a second two blocks standing in each other's ground are eased apart, and the metres enemies keep between their fronts. */
  spread: 4,
  apart: 10,
  /**
   * Overrun (release 2; Brian, 23 November 05:05Z: "vechiles can run over enemy soldiers though which would kill them";
   * the design director, 05:48Z): with LandBattle.escort on, a tank block fighting a foot block in the open, with its own
   * foot within LAND.alone.near and no enemy weapon that can hurt a tank by direct fire in its own reach of the way,
   * drives through that block's ground to its far edge and backs out to its place: once per foot block per contact
   * (until the block breaks or no tank of the enemy is in reach of it), every side, staffs and player alike. Not where the
   * foot carries its own anti-tank weapon. Harm unchanged (b418): the overrun is a picture of losses the rules already
   * take (the men taken from that block while a tank is on its ground die under her tracks, Drill.thin); the blows
   * between the two are struck as between blocks standing face to face. 'reverse': its pace backing out, a share of its
   * pace forward. 'at': from when to when a nation's foot carries its own anti-tank weapon, [from, to) as the year and
   * twelfths (the design director: looks gating only until the historian checks the dates on resumption; the
   * Commonwealth's foot carries Britain's): the US bazooka from November 1942; Britain's Boys rifle 1939-42, then the
   * PIAT; Germany's anti-tank rifles 1939-42, the Panzerschreck and Panzerfaust from late 1943; the Soviet anti-tank
   * rifles from 1941. Japan, Italy and the rest none until the historian names one.
   * 'own': with each army its own kit (LandBattle.ownkit), one year for every army in place of 'at': its foot carries
   * its own anti-tank weapon from its 1943 kit on, the launchers' years (the bazooka from November 1942, the PIAT 1943,
   * the Panzerschreck and Panzerfaust from late 1943), as the pierce ruling's P5 has it that the early anti-tank rifles
   * do not stop a tank driving through (kitReach).
   */
  overrun: {
    reverse: 0.5,
    at: {
      USA: [[1942 + 10 / 12, 9999]],
      UK: [[1939, 9999]],
      GER: [[1939, 1943], [1943 + 9 / 12, 9999]],
      SOV: [[1941, 9999]],
    } as Record<string, [number, number][]>,
    commonwealth: ['CAN', 'AUS', 'NZL', 'NZ', 'SAF', 'IND'],
    own: 1943,
  },
  /**
   * Only anti-tank weapons take a tank (release 2; Brian, 25 November 2026, 15:58Z: "are bullets taking out german
   * tanks? cannon fire or bazookas should be the only think taking them out", and 16:03Z, "ok add all of those": guns,
   * launchers and close assault; the design director's pierce ruling, 25 Nov, P1 to P9; LandBattle.pierce): off unless
   * the battle is opened with it. With it on, a blow that falls on a tank block is weighed by the striker's pierce
   * share (LandBattle.pierceShare), what it carries that can pierce armour, and by nothing else it has:
   *   tanks and field guns: 1 (their punch and the measured armour already apply; field guns from far back are a later
   *     form's question, Q5).
   *   a block on foot ('foot'): the least of 'most' and G + H + C, where
   *     guns (G), its own anti-tank guns, anywhere inside its reach: 'with' where its kit says Anti-tank guns
   *       (ForceKit.atGuns), else 'without' (the early small guns and the anti-tank rifles together, which get no knob
   *       of their own); plus 'destroyers' where its kit says Tank destroyers (atTd); never above guns.most.
   *     hand (H), hand-held launchers: only where its kit says so (atHand), and only within hand.at metres between
   *       the blocks' edges.
   *     close (C), close assault with grenades, charges and bottles: every foot block, only within close.at;
   *       engineers 'eng' in its place.
   *     'close' or 'open' by the ground: close where the tank stands on 'ground' (woods, rough, buildings, industry,
   *       suburb) or the striker stands on 'works' (its fieldworks or a bunker). The plain kit (no field) is guns at the
   *       without level, no launcher, and close assault.
   *   a machine-gun team teams.mg and a mortar team teams.mor, in place of LAND.teams' armour (off keeps 0.15 and 0.5);
   *     a support team this table does not list takes nothing, as a machine-gun team (a test holds 'teams' to
   *     LAND.teams' own keys, so a new team must be given its share here by a ruling).
   *   a fort: 'fort', at its full reach (its guns are in its works; no kit read).
   * LAND.alone (tanks alone) still multiplies what the tank takes, on top, unchanged.
   * Split fire (fixed: the b418 shape, Q2): what a foot block or a support team cannot put into the tank, 1 less its
   * share, lands as a blow on the nearest enemy block in its reach that is not a tank (by targetOf's own score; never a
   * hidden block), with its own aspect, ground, height and take, at the same luck and with no draw of the dice; where
   * there is none it is lost. So kit moves where a block's fire lands and from what distance, never how much it deals:
   * the card has priced the research already, and the field must not price it a second time. No share is above 1,
   * today's weight. Only the blow's weight is multiplied (P1): at any share, even none, it is still a blow on her, with
   * its nerve and its pin as ever, so a machine-gun team's fire takes none of her strength and is owed none of her
   * losses (P4), and shakes her crews only as far as others' blows take strength off her that tick, as it does today.
   * One draw of the dice per blow, as ever, whatever the share.
   * The overrun (P5): with pierce on, foot threatens a hull by its kit alone, at its reach where it has anti-tank guns,
   * else at hand.at where it has launchers, else not at all; with pierce off the overrun's own test is untouched.
   * The foot a tank does drive through strikes her by the gap and the ground as the two stand (P1: "their gap"; the
   * drawing's P9 reads the same gap): its guns and, among its men, its close assault. Weighed from where she began
   * her drive, as the rest of that blow is (b418), such a block put nothing at all into her in a fifth to a half of
   * its blows and its close assault almost never counted (the fairness checker, 25 Nov).
   * Kit comes only from the ticket (P3): the nation's own research on a campaign ticket (ticket.ts), a sample ticket's
   * SAMPLE_KIT (sample.ts), a set piece's own data (pieces.ts). Nothing here reads a nation's name, the date, the
   * card's anti-tank strength, the calendar's guns of the day or LAND.overrun.at.
   * The numbers (P2), each with the range the builder may tune within, fitted by the paired measure
   * (tools/land-gate/paired.ts: off, on and a dice placebo on the same battles, both mirrors, the marks M1 to M6 of
   * P7); 'most', teams.mg, the close ground, split fire and the threat rule are fixed.
   *   guns.with 0.5 [0.4 to 0.6]; guns.without 0.35 [0.15 to 0.35; the ruling's first value 0.25]; guns.destroyers 0
   *   [0 to 0.15; first 0.1]; guns.most 0.65 [0.55 to 0.65] (the three set again on 22 December, below); hand.open 0.2 [0.15 to 0.25]; hand.close 0.35
   *   [0.3 to 0.4]; hand.at 100 [80 to 120]; close.open 0.15 [0.1 to 0.2]; close.close 0.25 [0.2 to 0.3]; close.at 30
   *   [25 to 40]; eng.open 0.3 [0.25 to 0.35]; eng.close 0.5 [0.4 to 0.6]; teams.mor 0.05 [0 to 0.1]; fort 0.6
   *   [0.5 to 0.8].
   * Two were tuned from the first values, for the kit lean with the tanks defending (M5: the field must not price
   * research the card has priced, b418): at the first values the attack's foot won 7.5 points more of its 120 battles
   * with the full kit than with the plain kit (bar 5) and 16.7 more on urban ground (bar 12); with the early guns at
   * 0.35 and Tank destroyers adding nothing, 4.2 and 10.0. So Tank destroyers moves nothing on the field for now (its
   * kit field is read all the same). Every other number stands at its first value.
   * Measured 25 November 2026 over 5,185 battles, 51 marks, 47 passed and 4 failed: it FAILS the pass rule, so the
   * switch stays off (P8, step 5). All four are in the shipping set with the tanks defending, and the worst is the lean
   * (M2): the attack won 59.6% of 240 with it off and 48.8% with it on, 10.8 points toward the side with the tanks
   * (bar 8; the dice placebo moved 0.4), 6 results flipped to the attack and 32 to the defence (net 10.8%, bar 8%),
   * hills at odds 1.2 by 16.7 (bar 15), and endings on the clock from 44 to 57 (5.4% of the battles, bar 5%). No
   * number inside the ranges mends it (guns.with at 0.6: 9.6 points; with close assault and the mortar at their tops
   * too: 10.4), and the ruling's one rule mend changes nothing there, every foot block of that set having anti-tank
   * guns. The standing gate with it on, the same set with the tanks attacking (+2.5), the bare set (+2.4 and -3.6),
   * the kit lean, the set pieces and the purpose marks all passed.
   * Measured again the same day after the checkers' two mends (the share of foot a tank drives through, and a team the
   * table does not list): 5,185 battles, every figure of every set the same, 47 of 51 marks passed, the same 4 failed.
   * With the ruled order's numbers all at their tops the failing set reads 10.4 points, flips 3 and 28, the clock 56.
   * Left to the design director, each with its reading (no bar; neither changes the code):
   *   a split blow counts its whole nerve on the tank and again on the men, and a machine-gun team's fire still
   *     shakes a tank's crews though it takes none of her strength (P1's letter; P4 has it "do nothing"). On the
   *     failing set, with the nerve shared out as the weight is: 10.0 points, flips 5 and 29, the clock 46 (off 44);
   *     with a share of none adding no nerve on her: 11.3 points, the clock 56. Neither mends the lean.
   *   an army all on foot (the pass rule's sets all give the side without tanks a corps of field guns): attacking a
   *     defence with tanks at odds 1.2 it won 69 of 210 off and 42 on with the plain kit (12.9 points; plains 23.3),
   *     49 with the sample kit (9.5); defending against tanks, the attack won 74 off and 83 on (plain), 79 (sample).
   *     tools/land-gate/paired.ts --set SF, a reading with no bar.
   * Set again 22 December 2026 (Brian, 26 November: keep it off until it plays fair). What was unfair was the guns'
   * share, never the rule: a corps' own anti-tank guns are the weapon it stops tanks with, and at 0.5 half its fire on
   * a tank was thrown away, though the card counts all of it. So now guns.with is 0.95 and guns.without 0.7 (the early
   * small guns and the anti-tank rifles, which did stop the tanks of their day), guns.most 1. Rifles and machine guns
   * still take nothing off her; a block's fire on a tank is its anti-tank guns' fire, and past their reach there is
   * none. On 596 battles with tanks, the rules as shipped (tools/land-luck, the same battles off and on): the attack
   * wins 62.3 in 100 off and 62.1 on; with the attack's tanks +0.7, tanks on both sides -0.7, the defence's -1.2.
   *   shy: a staff that knows what its blocks carry (ai.ts, laneFor) sends one whose fire on a tank is worth less than
   *       this at whatever in its lane is not a tank: foot without armour piercing shot. A corps with it stands to tanks.
   */
  pierce: {
    guns: { with: 0.95, without: 0.7, destroyers: 0, most: 1 },
    hand: { open: 0.2, close: 0.35, at: 100 },
    close: { open: 0.15, close: 0.25, at: 30 },
    eng: { open: 0.3, close: 0.5 },
    most: 1,
    teams: { mg: 0, mor: 0.05, snp: 0, atg: 2.2 } as Record<Team, number>,
    fort: 0.6,
    shy: 0.9,
    foot: ['inf', 'mtn', 'cav', 'eng', 'mot'] as Kind[],
    ground: ['woods', 'rough', 'buildings', 'industry', 'suburb'] as Ground[],
    works: ['works', 'bunker'] as Ground[],
  },
  /**
   * A queue, not a pile (the art director, b418): within 'near' metres of ground a block keeps 'hard' of its pace on or
   * less (at a bridge, a pass), a friend in the way of a marching block makes way for it rather than both being eased
   * apart, so a jam reads as one block behind another, each on its own ground. In the open, blocks are eased apart as before.
   */
  queue: { hard: 0.2, near: 75 },
  /** Metres between two friends' boxes where an attack's block takes its own stretch beside a friend standing there (b439). */
  room: 10,
  /** Metres off either end of a bridge kept clear: no attack has a block stand there, so those coming over can (b439). */
  mouth: 50,
  /** Mountain troops on rough ground and rock keep this much more of their pace. */
  mountainFoot: 1.6,
  /** Higher ground: blows from above strike harder, blows from below land softer, past this many metres of rise. */
  height: { over: 8, up: 1.15, down: 0.9 },
  /**
   * Holding its own ground: a defending block within 'within' metres of where it was drawn up takes this share of the
   * damage. Set by the fairness table, ground by ground, so that the plain attack (select all, right-click the nearest,
   * Space) carries the ground about as often as the card says at the telling odds, 1.1 to 1.4 (ruling 226, mark 4), and
   * two computer generals stay fair to it too (ruling 217(3)). Above 1 where the field's own cover (woods, marsh, rock)
   * already gives the defence more than the campaign's odds, which count the ground already, mean it to have. 'river'
   * multiplies it where the defence stands behind a river, 'works' by the works' level: the card counts both already.
   * Level 2 sits between the telling-odds works (an infantry line that keeps a reserve back out of its bunkers) and the
   * practice works (motorized, no reserve): each lands within a tenth of its card (b407). Re-set for b418 (tanks no
   * longer out-reach infantry nor pay twice in woods, works give their own ground's cover, regiments hold a division's
   * frontage, blows a sixth slower, and tanks and lorries find their way round rivers, rock and marsh: mountains held
   * at 1.43 only because the tanks there stood for good at the first outcrop): over five sets of 160 battles a ground,
   * every ground lands within 4 points of its card, about 2 in the attack's favour; the test's own seeds run about 5
   * under that. 'river' 1.51 to 1.5 for b439, once blocks at a bridge made way for each other rather than shove at its
   * foot to a standstill (Sedan's panzers ran out the clock there one fight in eleven). 1.4 to 1.3 for b464(5), once foot
   * waded out of the river at the wading pace instead of crawling up its bank under fire: the practice river and the
   * telling odds behind a river land where they did (+5 and 0 against +6 and -2, the tests' seeds). 1.3 to 1.2, and
   * counted only as far as the attack's tanks and lorries cross, for b494: a river is only ever a cost, so every river
   * attack lands at or below the same attack with no river. Men on foot cross the field's rivers at no cost the field
   * needs to make up (the campaign's river attacks on foot, with no hold, land level with their no-river twins), while
   * an attack whose armour must cross pays dearly at the bridges; 1.3 lifted the telling odds 7.5 points and the
   * practice river 5 over their no-river twins, 1.2 leaves them level (+0.6) and below (-5.8).
   */
  hold: {
    take: { plains: 0.97, forest: 1.035, hills: 0.99, mountain: 1.12, marsh: 1.32, urban: 1.025, desert: 1.045 } as Record<string, number>, within: 300, river: 1.2, works: [1, 1.02, 1.06, 1.07],
    // A capital's and a city's streets (field.ts streetsOf): the card prices the place's ground, not the cover of its
    // houses, so the field takes that cover back off the held defence (b418; b511). With none, cities fell 4 points
    // under the card and capitals 17, most to the clock. A kind of ground may have its own, else the size's (b515(f)):
    // capital 1.1 is the plains capital's fit (48 attacks, captured and hand-made), and the hills' and forest's; an
    // urban capital's core is deepest; a mountain capital, a desert city and a marsh city hold on their own ground.
    // Fitted 18 November, 10 fights each, on 555 capital and city attacks captured from the campaign and hand-made on
    // every kind of ground: capitals -1.0 against the card, cities +0.2, every kind within a tenth (furthest: plains
    // cities captured -9.5, plains capitals captured +9.0 on 8); the practice city +2.0; every other place unchanged.
    // Next (b515(g)): a city's clock follows its built share, and these come back toward 1.
    streets: { city: 1.05, capital: 1.1, 'urban capital': 1.5, 'mountain capital': 1, 'desert city': 1, 'marsh city': 1 } as Record<string, number>,
    // A city's own river up the field beside the heart (b526): where the whole defence stands on one bank its line ends
    // on the river, a flank the attack cannot turn, and the card never priced the river, so the field takes that back
    // off the held defence too. An army broad enough to stand on both banks has no such flank. Fitted 19 November, 10
    // fights each on the 555 capital and city attacks with a river forced up every field the card left dry: 1 cost the
    // attack 2.2 points (mountain cities at close odds 10.7); 1.06 leaves it -0.1 against the same attacks with no river,
    // every kind within a tenth both ways (furthest: plains cities at close odds -6.7), fewer fights to the clock.
    // Re-measured with bridges by the record (b596, three): +0.25, every kind within a tenth, 58 fights to the clock
    // against 75 (1.045 would leave -0.4 but more capitals to the clock, 0 to 5 of 2,420).
    stream: 1.06,
    // A second river along the defence's flank, meeting one across the field behind it (b596(2), the Sava at Belgrade):
    // the defence drawn up beside it has its line's end on the water as up the field. Fitted 19 November on the same 555
    // attacks with the river across and a second one from the west edge on every field the card left dry, bridges 3
    // and 2: 1 left the attack where it was (+0.05) but 18 more fights of 5,550 ran to the clock (75 to 93); 1.06 (as up
    // the field) took the clock back (76) but gave the attack +2.3, two kinds at close odds over a tenth (forest capitals
    // +11.4, hills cities +13.4); 1.045 leaves +1.7, every kind within a tenth (furthest: hills cities at close odds +10.0), 81 fights to the clock.
    join: 1.045,
  },
  /** Dug in: a block is drawn in its works while it stays within this many metres of where it began. */
  dug: { keep: 30 },
  nerve: {
    /** Below 'waver' it fights worse; below 'rout' it runs; a runner rallies at 'rally' when clear of the enemy for 'quiet' seconds. */
    waver: 0.4, rout: 0.2, rally: 0.35, quiet: 15, clear: 450,
    /**
     * Nerve lost for each share of strength lost, before where the blow landed. Divisions break on their nerve long
     * before they are worn away, so a battle fought to its end costs about what the campaign bills for its result
     * (the design director, b356); an attack's nerve goes faster than a defence's on its own ground.
     */
    perLoss: { att: 0.5, def: 0.5 } as Record<'att' | 'def', number>,
    /** A friend breaking within 'near' metres. */
    friendRuns: 0.03, near: 400,
    /** Coming back while not being hit for 'still' seconds, a second; faster for a runner who is clear. */
    recover: 0.01, still: 5, runnerRecover: 0.02,
    /** Shattered: below this much strength a block runs whatever its nerve. */
    shattered: 0.12,
    /** Experience and a general: experience takes this share off every loss of nerve at full; each level of the general 0.03. */
    xp: 0.35, general: 0.03,
  },
  /**
   * Blocks a side: one a division. A side with fewer than 'least' has divisions split into their three regiments until
   * it has enough to handle (ruling 217(c)). No division is ever folded into another (ruling 226(10)).
   */
  blocks: { least: 6, regiments: 3 },
  /**
   * The battle's scale (the true-scale plan, GR1; Brian's standing rule of 22 November 04:14Z: on-screen numbers reflect
   * the units each side brings): one N a battle, the men both sides bring over the figure budget, rounded up to a
   * multiple of step (1 when they fit the budget whole). Looks only: the drill reads it (no block draws more men than
   * its men0 over N) and the recording states it; nothing in the fight does. Tanks and guns join the count with GR2's
   * table; lorries never do (GR6). page: the 2D field page's own budget (GR5, the production lead's option A of 22
   * November 08:03Z): every block's men as plain dots, its men0 over the page's one N, thinning with its strength, with
   * no drill; the Kursk salient's 1,050,000 men draw about 23,400 dots at 1 to 45.
   */
  scale: { budget: 8500, step: 5, page: 24000 },
  /** The army breaks when this share of its power is running or gone. */
  breaks: 0.5,
  /**
   * Or when this share of its power is worn away: what an attack will pay before it is called off, and a defence
   * before it gives up the ground. Set so that a battle fought to its end costs each side about what the campaign's
   * bill charges for the result it hands back (the design director, b356; tests/battle-land.test.ts).
   */
  spent: { att: 0.13, def: 0.18 } as Record<'att' | 'def', number>,
  /**
   * But not while more than this share of its power stands fresh or has not fought: one worn block never takes a fresh
   * army with it (ruling 226(2), b476(1)).
   */
  fought: 0.5,
  /**
   * A block at this share of its strength or more, and steady, is fresh, in contact or not; in an army of this many
   * blocks or fewer (one block a fifth of it or more), the fresh hold the army at the brink as those not yet in the
   * fight do. Larger armies hold by those not yet in the fight alone: the fresh rule there moves the field 8 points off
   * its card, and at six blocks the hills-and-works practice ground 10 (the design director, b476(1) and b480; 356
   * campaign attacks and the nine practice grounds, 18 November). Never a defence behind fortress works or in a fort,
   * whose works the card prices already (b488: Verdun's three divisions behind works ran 8.6 points under their card).
   * Held there, such an army's blocks no longer fresh give ground rather than stand to be ground down (the design
   * director, b496(1): fought out, the Libyan Group at Mechili booked 1.27 of the staff's bill; now 1.06).
   */
  fresh: { str: 0.9, upTo: 5 },
  /**
   * Burning wrecks stay (b477, Brian's pick): every tank a block loses leaves a wreck where it stood, to the end of the
   * fight. Men on foot beside one take light cover, either army's, at the field's own figure for broken ground: a block
   * takes it for the share of its tray that wrecks within its frontage, or 'beside' metres of it, can shelter (one wreck,
   * one model's worth), never better than its ground gives already. 'r' is how far a wreck's shelter reaches, for the 3D
   * game's mark.
   */
  wreck: { cover: 'rough' as Ground, beside: 10, r: 12 },
  /**
   * What a block that leaves the field still loses on the way (stragglers, wounded, guns and lorries left behind), as a
   * share of the strength it had left. A defence driven off its own ground leaves far more behind than an attack that
   * falls back to the lines it came from: the campaign's own bill has the same shape (resolveBattle in game.ts).
   */
  count: { routing: { att: 0.05, def: 0.05 }, gone: { att: 0.1, def: 0.15 } } as { routing: Record<'att' | 'def', number>; gone: Record<'att' | 'def', number> },
  /** Randomness of each blow, so near-even fights do not always go the same way: +- this share. */
  jitter: 0.1,
  /**
   * How much of the card's own run of luck the day carries (ruling 226(4)): 1 draws the day's luck across the whole run,
   * as the card's chance does, so a plain attack at the card's odds wins about as often as the card says.
   */
  fortune: 1,
  /**
   * A stretch of the defence's line is quiet when no enemy stands within this many metres of a block's own lane, left or
   * right, anywhere on the field: that block closes on the fight once the line is struck elsewhere (b407).
   */
  quiet: 350,
  /** Metres a block pressing an attack will go to take the next enemy when its own breaks. */
  press: 600,
  /** Seconds of battle time before the defender is counted as having held. */
  limit: 360,
  /**
   * Neighbours join the fight (release 2): metres a corps from next door walks onto the field from its edge before it
   * stands as a reserve; how far in from a back edge it comes on; metres between its blocks; and how far it looks for
   * clear dry ground to come on at, in field cells in from the edge and along it either way.
   */
  join: { walk: 200, edge: 40, gap: 40, inward: 24, across: 20 },
  /**
   * A capital's or a city's streets (field.ts layCity, streetsOf). inside: the metres inside the ragged edge of its core
   * that the defence's line stands, in the outer streets and never in front of the city (the design director, b529).
   * clock: a city's day is longer by this share of its field that is built (b515(g)): limit * (1 + clock * built), so
   * the march in through the streets and the fight in them do not end on the clock. Measured with the line inside the
   * edge over 555 city and capital fields x 10 seeds (b529's bars: every kind within a tenth of its card, close odds
   * too, and none on the clock more than 1 fight in 10): 0.15 holds both, the widest forest cities at close odds +8.9
   * and marsh cities at close odds 8.7% on the clock; 0.25 and 0.5 put the forest and marsh cities' close odds over
   * a tenth, 0 put marsh and mountain cities on the clock 1 fight in 8.
   */
  city: { inside: 100, clock: 0.15 },
  /** The computer general thinks once a second. */
  think: 1,
  /**
   * Air support (Brian, 2026-11-18 18:58Z; the design director, b533): a side's fighters on call strike when called,
   * the card having counted them already. While a side has strikes left, its blows hold back the card's share for them
   * (SideTicket.air.share), owed to the block each fell on; a strike pays what is owed where its run lands (sim.ts,
   * "Air support"). Seconds are battle time, metres field metres.
   *   first, every: the first strike is ready this long after the armies meet, each next this long after the last call.
   *   wait: a strike left ready this long, the staff call it themselves, for either side (b533(c): the enemy's too,
   *     never aimed sharper).
   *   eta: from the call to the run; speed: metres a second the flight flies, so the run takes its length over it;
   *     out: seconds it is seen pulling away after the run.
   *   len, minRun, wide: the run's longest and shortest, and the strip its guns rake, each side of its line half of it.
   *   near: pointed at a place, the run takes the frontage of the enemy block nearest it within this.
   *   close: no gun fires within this of the caller's own men; a run with less than 'least' of its line clear is refused.
   *   armour: tanks take this much of a strafing run (guns made for men in the open).
   *   nerve: the run's weight on nerve, as a blow from the front.
   *   alt, low: the flight's height coming in and on the run, metres (pictures only). models: planes in a flight;
   *     legs: the staff's strike splits into pairs, a pair down the frontage of each of the blocks owed most.
   *   toss: seconds from a bomb let go to its burst ('land:bomb-drop' then the 'shell'), pictures only.
   *   bombs: how many fall on the run's far third, pictures only (b533(f)): from the nation's first year of
   *     fighter-bombers, before it the run strafes alone. bombsFrom: that year by nation, '_' for every other, from the
   *     historian's list (/mnt/project-files/historian/fighter-bombers.md, 19:35Z): Germany from the Balkans and Russia,
   *     1941; Britain and America 1942; the Soviets from June 1941 (the certain date); Italy 1941; Japan 1943; France
   *     only with the Free French, 1943; Poland never in 1939; the generic fighter 1942.
   */
  air: {
    first: 40, every: 40, wait: 20, eta: 12, speed: 120, out: 6,
    len: 400, minRun: 100, wide: 60, near: 300, close: 60, least: 0.3, armour: 0.6, nerve: 1,
    alt: 150, low: 60, models: 4, legs: 2,
    bombs: 2, toss: 1.5,
    bombsFrom: { GER: 1941, UK: 1942, USA: 1942, SOV: 1941, ITA: 1941, JAP: 1943, FRA: 1943, POL: 9999, _: 1942 } as Record<string, number>,
  },
  /**
   * A landing from the sea (release 2, the beach landing; Brian, 2026-12-26: "Build the beach landing first"; field.ts
   * BEACH and layBeach; LandUnit.craft). The attack begins in its landing craft on the sea, runs in to the surf, wades
   * to the water's edge and fights its way up the sand. The card has priced the landing already (the campaign's
   * `assaultStrength`: the attack cut to its share for coming from the sea), and the field shares out the card's own
   * power, so the beach is drawn and never priced again (b418): the sea is crossed quickly, a block in its craft is a
   * small target that cannot answer, and the sand is open ground like any other. Every figure a first setting, marked M.
   *   craft: metres a second a landing craft runs in, battle time, whatever it carries (about twice a man's march, as
   *     8 knots is to a route march).
   * The grounds' own figures are in cover and pace above: 'sea' takes what LAND.cover.sea says and is entered by no
   * block but one in its craft; 'surf' is waded at the river's pace under the river's exposure; 'sand' is open, a
   * little slower, and heavy going for wheels and towed guns.
   */
  landing: { craft: 12 },
  /**
   * Ships' guns on call (release 2, the shore guns; sim.ts "Ships' guns"): salvos from the side's fleets off a coastal
   * battle, by the book of the fighters on call above: counted on the card, held back from the side's blows while it
   * has salvos left, paid where the shells fall. Every figure is a first setting, marked M: none is fitted to a record.
   *   first, every, wait: seconds after the armies meet until the first salvo is ready, between one call and the next
   *     ready, and how long one left ready waits before the staff fire it. Slower than the fighters: a ship's fire is
   *     corrected by a spotter, salvo by salvo.
   *   eta: seconds from the call to the first shell (the order, the laying of the guns and the shells' flight).
   *   shells, secs: the shells a salvo is drawn as, and the seconds they fall over.
   *   long, wide: the pattern's half-length along the line of fire and its half-width, in metres: naval guns fall
   *     long and short far more than left and right.
   *   burst: metres within which a shell of an aimed salvo takes a block (from the edge of its ground).
   *   close: an aimed salvo is never called nearer than this to the caller's own men (danger close), and `own` is how
   *     near his men a single shell may still fall when it arrives: nearer, it is checked and its share is lost.
   *   nerve: a salvo's weight on nerve, against the blows it was held from.
   *   perW, min, most: salvos a battle, from the card's weight of fire (SeaSide.W): one each perW, never fewer than
   *     min nor more than most.
   */
  sea: { first: 30, every: 40, wait: 15, eta: 20, shells: 8, secs: 6, long: 90, wide: 45, burst: 40, close: 150, own: 60, nerve: 1, perW: 25, min: 2, most: 6 },
  /**
   * Hedge cutters (release 2; Brian, 22 November 14:19Z: "bladed Shermans punch a gap through a hedgerow where the player
   * picks"; the design director's ruling 242, C1-A to C4-A; LandBattle.cutters): off unless the battle is opened with
   * them. A tank block carries cutters from turn 'from' on a field with hedges, whatever its army (C2-A: Brian's standing
   * rule that the battle's mechanics are every playable nation's, 21 November 06:54Z). Told to cut where a hedge line
   * runs (within 'near' metres of one), it drives for that point and on through; as its front reaches the hedge the cut
   * is begun (t0), and 'secs' battle seconds later a gap 'width' metres wide stands open there (t1, a Gate of kind
   * 'cut'), which the drawn men of every block on either side walk through from then. The staffs' tank blocks cut
   * wherever their own way crosses a hedge line with no gap near (C4-A). Looks only (C1-A): nothing in the fight reads
   * a gap, so the fight is the same with the switch on or off. The bocage (C1-B, built as the ruling's 17:45Z amendment
   * asks, "unfitted tanks cross only at gaps"; its own switch, LandBattle.bocage, measured against off): a tank block
   * without cutters crosses a hedge line only at a gap, a gateway or a cut once open, and goes round to one; this is
   * where cutters (and a cut's gap) change the fight, and only with that switch on.
   *   from: turn 59, July 1944. Bradley saw the Culin cutter on 14 July and held it back until Cobra, 25 July 1944; by
   *     then three of every five First Army tanks carried one (Blumenson, Breakout and Pursuit, ch. XI).
   *   share: three tanks in five carried one at Cobra (Blumenson; Zaloga, Operation Cobra 1944): how many of a block's
   *     drawn tanks wear the blades, sent to the 3D game as the block's cutter flag (the bridge's unitOut). Looks only.
   *   secs: battle seconds a cut takes, about 25 real seconds at LAND.smoke.perMin. No source gives one (the historian,
   *     H1, 22 November: not found in ten sources; the one timed sortie bounds a breach and the drive to the next bank at
   *     about 3 real minutes): the design director's looks-only knob (ruling 242 C3), until H1 is sourced.
   *   width: the gap, metres: the 3D game's own gateway width (an M4 is about 2.6 m wide; no source gives a gap's width:
   *     ruling 242 C3).
   *   near: how near a hedge line the point picked must lie, metres: the hedge line's own (LAND.hide.hedge.near).
   */
  cutters: { from: 59, share: 0.6, secs: 6, width: 3.2, near: HEDGE_NEAR },
  /**
   * Hedges slow men on foot, and vehicles clear the way (release 2; Brian, 22 December 2026 21:01Z: "have it that the
   * soldiers can run through hedge rows faster when they are knocked down vs not", "so there is an advantage of having
   * vechicles clear a pay" (a path); LandBattle.crossing): off unless the battle is opened with it. Before, a block on
   * foot walked through a hedge as if none were there. With it, on a field with hedges:
   * - While its middle lies within 'band' metres of a standing hedge across its way, a block on foot goes at 'pace' of its
   *   pace, by the hedge's kind: men climb the bank and push through the bushes a few at a time. A stone wall slows no
   *   one, as before: nothing here knocks one down, and the walled fields of the south have no gates (the land battle
   *   thread's check, 22 December: they would slow every attack there and give nobody's tanks a use).
   * - A block of tanks, or of lorried men not yet in contact, that drives through a hedge flattens a lane for each of its
   *   vehicles, 'width' metres wide, which stays for the battle and serves both sides.
   * - Each gap within the block's front lets the men within 'serves' metres of it either side go through at their own
   *   pace: a block with half its front served loses half as much, and one with its whole front served loses nothing. A
   *   gateway or a cut is one narrow way (45 in 100 crossings have one within half the block's width: were it enough for
   *   the whole block, nobody would need a tank); a lane comes with its neighbours', trodden flat. So the gain is for men
   *   who follow their tanks.
   * - The day is longer by 'day' where there are such hedges, as a city's is for its streets (LAND.city.clock): the attack
   *   has the same ground to win and goes over it more slowly. Without it 14 in 100 ran out of day in place of 9;
   *   with it as many as before.
   * The figures are this game's judgment, measured on and off (tools/crossing-gate.ts, 336 battles in hedged country): the
   * attack won 59.5 in 100 with it and 61.9 without (2.4 fewer, give or take 2.5), where the odds card gives it 56.8;
   * an attack that had tanks 65.2 for 66.7, one without 44.0 for 47.6. A block of a few hundred men loses about 5 seconds of battle time at a
   * Norman bank with no gap, and 1 or 2 behind its tanks (21 marches of 500 m).
   *   lane: looked for every so many ticks; how far ahead of a vehicle block's front its lanes are laid out for the drawn
   *     vehicles to steer by; how far apart two gaps are kept; how far to one side its vehicle must have been eased for
   *     its lane to be laid afresh; and how far ahead of its middle, of its own depth, the hedge may still lie as its
   *     lanes open to men on foot (its first vehicles are through by then).
   *   climb: looks only, the drawn man's own pace within 'reach' metres of the bank, by kind as 'pace' is.
   */
  crossing: {
    band: HEDGE_NEAR, serves: { gate: 15, lane: 35 }, width: 4, day: 1.06,
    pace: { hedgerow: 0.4, bank: 0.4, garden: 0.65 } as Record<string, number>,
    lane: { every: 5, ahead: 30, apart: 6, stray: 15, open: 0.15 },
    climb: { reach: 1.8, pace: { hedgerow: 0.3, bank: 0.3, garden: 0.5 } as Record<string, number> },
  },
  /**
   * Smoke on call (release 2; Brian, 22 November 14:19Z: "a section lays a smoke line to cover a crossing, when and where
   * the player orders it"; the design director's ruling 242, S1-A to S6, amended 17:45Z from the historian's answers;
   * LandBattle.smoke): off unless the battle is opened with it. A block on foot, or lorried infantry, whose army has the
   * means lays a screen across the ground before it: a line no longer than its own front (S2), its middle within its
   * army's 'reach' of its front, standing 'hang' battle seconds; one at a time, and 'count' a battle (S3). While a screen
   * stands, any blow struck straight at its target (direct fire: foot, tanks, a machine-gun team, a gun over open
   * sights) whose line from the shooter to the target crosses it strikes at 'share' (S1-A); fire from far back (guns
   * beyond LAND.guns.closeAt, mortar teams, the air, on fire plans laid before the smoke: the German 1940 handbook) is
   * not touched. It gives no cover and does no harm. With hiding on, nobody is seen through it (the build spec's reading
   * of S1-A; it draws nothing of the dice itself, but a block it keeps hidden is not fired on till found, so the draws
   * after it change as the fight does: LandBattle's Smoke on call). Both staffs lay one as a
   * foot block of theirs goes in to the assault (S5-A); never a defence in its works.
   *   share: fire at a place, not a seen target: the rules' existing share for fire back at a block found but not
   *     located (LAND.hide.locate.fire; the German squad manual: if tanks lay smoke, "fire into the smoke"). Never twice
   *     on one blow: a blow already that vague, or fire on cover at a block still hidden (already a place, not a seen
   *     target: LAND.hide.search.blow), is not halved again. Only the ground's part of a blow: the share a side holds
   *     back for its air strikes is held back whole (the air is not touched).
   *   count: screens a block lays in a battle where its army's means gives none: the design director's knob, pending H7
   *     (ruling 242 S3; the historian found no section load for any army but Britain's).
   *   perMin: battle seconds to a real minute, turning the sources' burn times into battle time (ruling 242 S2, answering
   *     H6): foot moves at 6 m/s of battle time (LAND.speed.inf) against US quick time of 120 steps of 30 inches a minute,
   *     1.52 m/s (FM 22-5).
   *   front: an army that sets its smoke down along its own front (reach 0) lays it there for a line drawn on its own
   *     ground or within this many metres of its front, and refuses one drawn further off (129(d)): a throw, the thrown
   *     reach of the others' grenades (the historian, D: the Italian pot "is thrown or set down, so the 30 m thrown reach
   *     fits").
   *   means: by army: reach, metres beyond its front the line's middle may lie (0: it is laid along its own front);
   *     hang, battle seconds it stands (real minutes times perMin); count, where the army's own load is sourced.
   *     USA: the M19A1 WP rifle grenade to about 195 m (OP 1664); the AN-M8 HC grenade burns 105 to 150 s (FAS), about
   *       2 real minutes. (The 60 mm WP shell came only in January 1945.)
   *     UK: the platoon's 2-inch mortar, smoke to 500 yd, 457 m (canadiansoldiers.com), about 2 real minutes a bomb (the
   *       1966 pamphlet); 6 smoke bombs and 4 smoke grenades a platoon (Memorandum on Platoon Battle Drill, 1942), about
   *       3 a section (the historian, D; ruling 242 as amended: Britain and her kin 3 screens).
   *     GER: smoke hand grenades and candles, thrown (Nebelhandgranate 39, 1 to 2 minutes: Ordnance Bulletin 59,
   *       Intelligence Bulletin January 1943); the 5 cm mortar had no smoke round (MIS Special Series 14).
   *     SOV: the RDG-1 grenade, about 1.5 minutes, about 30 yd of screen, thrown (Intelligence Bulletin, June 1946).
   *     JAP: the Type 89 discharger's smoke round, 45 to 206 yd (Intelligence Bulletin, June 1943); no burn time found
   *       (the historian, H5): 22 s is the design director's knob.
   *     ITA: the 2-kg smoke pot, set down or thrown, burning 1 min 15 s (TTT 38, November 1943): laid along its own
   *       front (ruling 242 as amended).
   *     France 1940 has none (no section smoke in the 1940 platoon or weapons lists: the historian, H5), and no army
   *     not listed has any: no stand-in until a means is found (ruling 242 S2).
   *   kin: a nation that takes its senior partner's means (ruling 242 S2, "the 240 form", as plans.kin on the air
   *     branch's arsenal.json): Canada, Australia, New Zealand, South Africa and India Britain's; Vichy and Free France
   *     France's (none today; theirs too once H5 finds France a means).
   */
  smoke: {
    share: LOCATE.fire,
    count: 2,
    perMin: 15,
    front: 30,
    means: {
      USA: { reach: 195, hang: 30 },
      UK: { reach: 457, hang: 30, count: 3 },
      GER: { reach: 30, hang: 22 },
      SOV: { reach: 30, hang: 22 },
      JAP: { reach: 188, hang: 22 },
      ITA: { reach: 0, hang: 19 },
    } as Record<string, SmokeMeans>,
    kin: { CAN: 'UK', AUS: 'UK', NZL: 'UK', SAF: 'UK', IND: 'UK', VIC: 'FRA', FFR: 'FRA' } as Record<string, string>,
  },
  /**
   * Field telephone lines (release 2; Brian, 22 November 17:33Z: "lets do all three but make it where we can toggle it
   * off if someone doesnt want it"; the design director's rulings, 18:36Z, PHONES Q1 to Q3; LandBattle.phones): off
   * unless the battle is opened with them. Wire was the defence's own means ("Telephones are usually installed down to
   * companies along the main line of resistance", FM 7-25 ¶52; Cherbourg 1944, "Approximately 95% of communications was
   * by wire", Signal Corps Report 63), so as the clock starts every block of the defence on the field has a wire from its
   * headquarters at the middle of its zone's back edge; a corps that comes up from next door has none. The wire head is
   * "pushed close" (FM 7-24 ¶68h): it follows its block, and moving never cuts it. A blow on the block from an enemy gun
   * block or mortar team cuts a line at 'cut' (Q1; machine guns never), and an enemy tank block whose step crosses the
   * wire cuts a line outright (FM 24-20 ¶32d: surface lines "often are broken by passing troops and vehicles"). Once its
   * lines are all cut the wire is down, and every order to that block, the player's or a staff's, waits its army's
   * fallback from when it was given: the wireless (LAND.radio's wait, as the radio switch reckons it) or a runner (the
   * metres from the headquarters over 'runner'). A lineman leaves the headquarters at the first cut, walks the wire to it
   * at foot pace (LAND.speed.inf), splices it in 'splice' seconds and the wire is up again: what was waiting goes at once.
   *   cut: the chance a line is cut by each such blow (each tick's blow of a gun block or a mortar team on the block at
   *     the wire's end): knob (DD 18:36Z). No source counts breaks: the sources say lines were "repeatedly cut by enemy
   *     artillery" (84th Division, Battle Experiences 1945) and "Heavy fire ... was constantly cutting our lines" (100th
   *     Division, 1945).
   *   splice: battle seconds a splice takes: FM 24-20 (1944) ¶15c(3) and ¶15c(5), preparing the splice "should not take
   *     more than 1 minute" and tying it "should be about 1 minute": about 2 real minutes, at LAND.smoke.perMin 15
   *     battle seconds a real minute. Finding the break is not counted (no source).
   *   runner: metres a battle second a runner goes: the rules' own foot speed (LAND.speed.inf); knob (DD 18:36Z).
   *   lines: lines to each block, by army. Germany 2 (DD 18:36Z, Q3, P6): "in the danger zone, therefore, double lines and
   *     heavy insulated wires are used" (German Tactical Doctrine, MIS): a German wire needs two cuts before orders wait.
   *     Every other army 1 ('_').
   *   fallback: by army, [through year, 'radio' or 'runner'], the first that covers the battle's year (as LAND.radio's
   *     nations): how orders go once the wire is down.
   *     USA: runners to 1942, the wireless from 1943: the SCR-536 and SCR-300 "became available in substantial quantities"
   *       only "well into 1943" (Tactical Notebook); FM 7-25 ¶49b, "radio and messengers are the primary means".
   *     UK and her kin (CAN, AUS, NZL, SAF, IND) the wireless, every year: No. 18 sets at company and platoon headquarters
   *       (the Calgary Highlanders' signals platoon, canadiansoldiers.com).
   *     GER: runners to 1942, the wireless from 1943 (the Feldfu b/c pack sets "in the forward echelon", TTT 46, 1944):
   *       "When wire connections fail or are not functioning steadily, the radio is indispensable" (German Tactical Doctrine).
   *     SOV runners: 9,586 sets made in 1941 (SPbGUT); "a broken line often meant losing touch with subordinate troops"
   *       (3DNews). JAP runners: 0 to 4 sets a battalion (TTT 46), "a pool of runners" at company (MIS Bulletin 16).
   *     ITA runners (nothing sourced but the telephone). FRA and VIC runners: "only French heavy tanks had radios" in 1940
   *       (GlobalSecurity). Every other army runners ('_'): knob (DD 18:36Z).
   *   own: with each army its own kit (LandBattle.ownkit), one fallback for every army by its kit's year in place of
   *     'fallback': runners through the 1942 kit, the wireless from the 1943 kit (the American and German rows above,
   *     the two that are dated by a source); and every army's wire one line ('lines' '_').
   */
  phones: {
    cut: 0.12,
    splice: 30,
    runner: 6,
    lines: { USA: 1, UK: 1, CAN: 1, AUS: 1, NZL: 1, SAF: 1, IND: 1, GER: 2, SOV: 1, JAP: 1, ITA: 1, FRA: 1, VIC: 1, _: 1 } as Record<string, number>,
    fallback: {
      USA: [[1942, 'runner'], [9999, 'radio']], UK: [[9999, 'radio']], CAN: [[9999, 'radio']], AUS: [[9999, 'radio']], NZL: [[9999, 'radio']], SAF: [[9999, 'radio']], IND: [[9999, 'radio']],
      GER: [[1942, 'runner'], [9999, 'radio']], SOV: [[9999, 'runner']], JAP: [[9999, 'runner']], ITA: [[9999, 'runner']], FRA: [[9999, 'runner']], VIC: [[9999, 'runner']], _: [[9999, 'runner']],
    } as Record<string, [number, PhoneFallback][]>,
    own: [[1942, 'runner'], [9999, 'radio']] as [number, PhoneFallback][],
  },
  /**
   * Stretcher bearers (release 2; Brian, 22 November 17:33Z: "lets do all three but make it where we can toggle it off";
   * the design director's rulings Q4 and Q5, 18:36Z, and 18:38Z on the light cases; LandBattle.bearers): off unless the
   * battle is opened with them. Of each loss of strength a block suffers, 'killed' are dead and the rest wounded; of the
   * wounded, light.share are dressed and back in the line light.dress seconds later (the only same-battle return in the
   * record, Q5), and the rest are litter cases waiting for the block's bearers. Its bearers ('share' of its strength at the
   * start, counted in its strength) carry them back 'litter' to a case, out to the aid post 'aid' metres behind where it
   * started and back at 'pace': while they are out the block's own blows weaken by the men away (never its strength, its
   * nerve, its count or its size). Nothing here draws on the dice.
   *   killed: the share of each loss killed, by army (the design director, 19:14Z, from the historian's
   *     /mnt/project-files/historian/three-ideas-readings-1122.md; died of wounds counted as killed). The drill draws
   *     the rest of the men who fall as wounded. Sourced, no knob of ours:
   *     USA 0.192: 4.22 wounded to 1 killed (Dupuy).
   *     UK and her kin (CAN, AUS, NZL, SAF, IND) 0.230: 3.35 to 1 (Hansard, 27 June 1944, Italy to Rome).
   *     GER 0.279: 2.58 to 1 (OKW to January 1945, all fronts).
   *     JAP 0.271: 2.69 to 1 (China, 1937 to 1941).
   *     '_', every other army (SOV, ITA, FRA, VIC and the rest): 0.227, the middle of the laid ratios, 3.40 to 1.
   *   share: bearers as a share of a block's men, by army, sourced in kind and rounded:
   *     UK and her kin (CAN, AUS, NZL, SAF, IND) 0.025: a corporal and 19 privates a battalion, "all of these were
   *       infantrymen" (bayonetstrength.uk, The Organisation of the British Infantry Battalion 1938-45, p.10;
   *       britishmilitaryhistory.co.uk, the battalion HQ's medical list).
   *     GER 0.03: a Krankenträger in each platoon headquarters and the company's medical NCO (KStN 131n, 1 May 1944,
   *       battleorder.org): 4 of a company of 142.
   *     SOV 0.035: a medical instructor and 4 orderlies a company of 143 (shtat 04/550, 10 December 1942, battleorder.org).
   *     USA 0.02: two company aid men a company (FM 8-10, 1942, para 28d(1), 33b) and the battalion's 12-man litter
   *       squad (med-dept.com, The WW2 Aid Station).
   *     JAP 0.02: a medical orderly a platoon (TM-E 30-480, Handbook on Japanese Military Forces, evacuation).
   *     ITA, FRA and VIC 0.0275: unsourced; knob (DD 18:36Z), the middle of the sourced 2 to 3.5% (Q4).
   *     '_', every other army: 0.0275, the same knob (DD 18:36Z).
   *   litter: bearers to a stretcher (FM 8-10 para 32a: "Litter squads consist ordinarily of four bearers each").
   *   aid: metres from the block's start place to its aid post, toward its own back edge, kept on the field: the middle
   *     of FM 8-10's 300 to 800 yards (para 31b(3)), 550 yards (the design director, Q4, not the 350 proposed).
   *   pace: metres a battle second out and back: FM 8-10 para 32c, a round trip of 500 yards each way "at least twenty
   *     minutes", 914.4 m in 300 battle seconds (15 battle seconds a real minute). A round trip to 503 m: 330 s.
   *   light: the lightly wounded, back in the same battle (Q5: the only same-battle return; no bigger share for feel):
   *     share: of the wounded, the US "carded for record only", 17.1% (123,836 of 723,560 wounded: the Dupuy Institute,
   *       Carded for Record in WWII): knob (DD 18:36Z).
   *     at: metres from the block where they are dressed. The design director, 18:38Z: "Light cases are dressed at the
   *       block by the company's aid man, or by themselves, and are back in the line after the 30 s dressing knob, with
   *       no walk ... every soldier carried a field dressing." Kept as a knob (DD 18:36Z): 0, no walk.
   *     out, back: their pace going and coming back, times the foot's (LAND.speed.inf), read only where at > 0:
   *       knobs (DD 18:36Z).
   *     dress: battle seconds to dress a wound: knob (DD 18:36Z).
   *   tell: the share of its strength at the start a block has lost when his staff first speak of its bearers (words only):
   *     a knob, a man in thirty. The first trip goes out with the first man hit, two seconds into a battle, and the Mac's
   *     pictures of 24 December opened on "stretcher bearers are carrying the wounded back" over a whole army.
   */
  bearers: {
    killed: { USA: 0.192, UK: 0.23, CAN: 0.23, AUS: 0.23, NZL: 0.23, SAF: 0.23, IND: 0.23, GER: 0.279, JAP: 0.271, _: 0.227 } as Record<string, number>,
    share: { USA: 0.02, UK: 0.025, CAN: 0.025, AUS: 0.025, NZL: 0.025, SAF: 0.025, IND: 0.025, GER: 0.03, SOV: 0.035, JAP: 0.02, ITA: 0.0275, FRA: 0.0275, VIC: 0.0275, _: 0.0275 } as Record<string, number>,
    litter: 4,
    aid: 503,
    pace: 3.048,
    light: { share: 0.17, at: 0, out: 0.5, back: 1, dress: 30 },
    tell: 0.03,
  },
};
/** How orders go to a block whose telephone wire is down (LAND.phones.fallback): by the wireless or by a runner. */
export type PhoneFallback = 'radio' | 'runner';
/** Field telephone lines: the lines to each block of this army (LAND.phones.lines; '_' for an army not listed). */
export const phoneLines = (nat: string): number => LAND.phones.lines[nat] ?? LAND.phones.lines._;
/** Field telephone lines: how this army's orders go in this year once a wire is down (LAND.phones.fallback). */
export const phoneFallback = (nat: string, year: number): PhoneFallback => (LAND.phones.fallback[nat] ?? LAND.phones.fallback._).find(([to]) => year <= to)?.[1] ?? 'runner';

/** How far a block's fire carries: its team's reach, or its kind's. */
export const reachOf = (u: { kind: Kind; team?: Team }): number => (u.team ? LAND.teams[u.team].reach : LAND.reach[u.kind]);
/** Night patrol: the men in an army's reconnaissance patrol (LAND.patrol.size; every army not listed, '_'). */
export const patrolSize = (nat: string): number => LAND.patrol.size[nat] ?? LAND.patrol.size._;
/** Its gun numbers: its team's, or the guns' (only for a gun block). */
export const gunsOf = (u: { team?: Team }): { punch: number; nerve: number; close: number; closeAt: number } => (u.team ? LAND.teams[u.team] : LAND.guns);
/** An army's section smoke (LAND.smoke): its own, or its senior partner's (kin); null where it has none. */
export const smokeMeans = (nat: string): SmokeMeans | null => LAND.smoke.means[LAND.smoke.kin[nat] ?? nat] ?? null;

/**
 * The share of its foot power an army gives its sniper teams (release 2, LAND.snipers; the design director's ruling of
 * 25 November 16:30Z, Q2): its doctrine's, a kin nation its senior partner's, never by the year. The one place it is
 * read, so the share can move into the land quality store as a starting level by changing this line.
 */
export const sniperShare = (nat: string): number => { const S = LAND.snipers; return S.share[S.kin[nat] ?? nat] ?? S.share._; };
/**
 * An army's stretcher bearers, as a share of a block's men (LAND.bearers.share), read only with the bearers on: one share
 * for every army, the '_' row, whatever its flag (the land playtest of 15 December 2026, ODDS-11; Brian's rule 8: the
 * flag never changes the fight, and the men out carrying the wounded strike nothing). The sourced rows by nation stay
 * in the table as the historian's record; 'nat' is kept for the callers.
 */
export const bearerShare = (nat: string): number => { void nat; return LAND.bearers.share._; };
/** An army's share of each loss killed, the rest wounded (LAND.bearers.killed), with the bearers on: one share for every army, the '_' row (ODDS-11). */
export const killedShare = (nat: string): number => { void nat; return LAND.bearers.killed._; };
/**
 * Sound ranging (release 2, a real rule, LandBattle.ranging, off; Brian, 28 November 2026: "every shot from a hidden enemy
 * gun tightens ... [the] circle around it on the map"; the design director's ruling of 02:36Z that day). A gun or mortar
 * battery found by its own fire from far back is located by that fire: the seconds of LAND.hide.locate run only while it
 * fires (or once it stands out of cover), so one that falls silent under cover keeps what is left of its circle, and an
 * enemy within its LAND.hide.sight still locates it at once. From the seconds of fire it still has to give away ('left'):
 *   share: what a blow back at it strikes, from LAND.hide.locate.fire up evenly to the whole;
 *   r: the circle it is known to stand in, metres, from LAND.hide.search.ahead down to LAND.hide.search.reach.
 * The blow and the picture both read this one function, so what the player sees is what his fire is worth. Nobody is
 * needed to range, snow does not touch it, and it has no figure of its own.
 */
export const rangedAt = (left: number): { share: number; r: number } => {
  const { locate: L, search: S } = LAND.hide, k = Math.max(0, Math.min(1, left / L.secs));
  return { share: 1 - (1 - L.fire) * k, r: S.reach + (S.ahead - S.reach) * k };
};
