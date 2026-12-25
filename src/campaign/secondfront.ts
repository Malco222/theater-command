// The second front comes when the map says so (release 2, behind g.flags.secondfront, off as shipped).
//
// The find (the computer opponent thread, 25 December 2026: whole wars between the computers on the whole world,
// seven years each, on the rules of that night's update): Britain and America opened no real second front in
// Europe. Of eight wars read landing by landing, four had no western landing in France before Germany fell, and
// four had one British landing of three or four corps two to four months before the end; America took Sardinia in
// two. The Soviet Union beat Germany alone between August 1943 and June 1945 and ended the war holding Germany,
// northern Italy and part of France. Britain kept eleven to twenty-six corps at home for five years.
//
// Two gates stood in the way, and both went by the calendar:
//   - history's months for the great landings (open.json 'descent.planned', 'from'; history.json 'shores', 'usual';
//     the design director's rulings 60 and 233): at the dial's usual stop no computer staff opened on the Italian
//     mainland before July 1943 or on France before May 1944, whatever stood on the map. In these wars the east
//     was decided before either month came;
//   - Britain's floor at home (middle-east.json 'floor', ruling 229): a third of its field army to June 1941 and a
//     quarter to the end of 1942. It was written when the field army was the army of Europe's chart. On the whole
//     world that army counts the corps of India, Malaya and Africa too, and a quarter of it is more than every corps
//     in Britain: nobody could leave.
//
// With this on, both go by the map as the staff knows it (Brian, 16 December 2026: "if they see your bogged down in
// one thearter they might try and take advantage of it else where", "I want you to really work well and try and
// support your allies", "it doesnt always happen the same way"; and the project's rule that nothing is decided by
// the calendar):
//   - a shore of the staff's list is open before history's month while the staff has read an opening on the enemy
//     who holds it (opening.ts: his army, as its own side sees it and has been told, taken up against his other
//     enemies and away from that shore by more than this staff's eye asks for this war, or a friend he is pressing).
//     Each staff's eye is dealt afresh every war, so one war's second front comes in 1942, another's in 1944, and in
//     a war where Germany keeps its army in the west it waits for history's month as before. Every test of a landing
//     stands whole: the crossing's risk, the forecast of the sea behind the beach, the odds on a defended beach, the
//     army within a march of it, the test of strength, the build-up across the ocean;
//   - Britain's staff keeps at home what covers the corps an enemy could really put ashore: his field corps
//     standing two and more together on the quays he holds (the gathering a coast watch reports, to a player too),
//     from which his troopships have a way to the home coast at a risk a staff would run, and no more of them than
//     his shipping carries in two months. An enemy who gathers an army on the Channel and can cross it pins
//     Britain's army at home; one whose army has gone east, or whose ships the fleet keeps off the narrow seas,
//     frees it. The guard is never more than the record's share: the rule frees corps and pins none.
//
// Those two alone moved no landing (twelve test wars of the same night, a bare coast among them): THE CALENDAR WAS
// NOT THE BRAKE. The staffs read their opening from the summer of 1941 and landed in the same months, because no
// force ever stood ready. So the rule has a second half, the invasion army, in four pieces:
//   - the plan ('plan', planOn, planFor): a staff that reads an opening holds a plan against that enemy for
//     'plan.stand' months past its last reading (the reading lapses as he weakens, the month the calendar would
//     have begun). While it stands the shore stays open, the staffs of one alliance reckon each other's landing
//     forces beside their own wave (staff.ts planBeside: each alone was refused by its own test of strength in
//     every month of every war), America's Atlantic share of ships rises to 'plan.atlantic' until 'plan.army' field
//     corps stand across (world.ts oceanShares; the Pacific's runs and banks untouched, by that thread's terms),
//     and after the months the war dealt the staff to prepare it lands the month every test passes, without the
//     monthly dice. (planFor is also the call a promise between allies makes for each month it stands: the
//     allied meetings thread's pledges.ts, not in this tree.);
//   - the landing force at home (ai.ts invasionQuay, mass, hold, watchRelief; staff.ts seaBase): the quay is
//     filled by rail, tanks and all, with fighting corps at 'plan.fit' of their men, and kept 'plan.wait' months
//     through a shut lane. Machine-gun, mortar and anti-tank brigades stand the harbour watch in the corps' place
//     while the home commands cover the guard the staff reckons. (Britain's "force of three" at Cornwall had been
//     three machine-gun brigades, which may not land alone, for a year.);
//   - the armies abroad (staff.ts abroad, lodgment; ai.ts callToQuay, quayInTheatre): the map says whether an army
//     overseas has work left, enemy troops the staff knows of within 'plan.clear' marches of its harbours, and not
//     a quiet season or empty enemy ground somewhere on its continent. With none left it is called to a quay, from
//     as far as 'plan.reach' marches, and sails on: the army of the Nile down the Red Sea, then for Rhodes,
//     Sardinia, Sicily and the mainland;
//   - three older faults of the whole-world map, each found by replaying a war and mended only behind this switch:
//     a colonial landing read as short against armies a continent away; a quay named three marches outside its
//     theatre's ground, which nobody was called to for seventeen months; and a quay named for garrison remnants
//     that can make no landing force.
//
// What eight whole wars show with all of it on, against the same eight seeds with it off (History's shape, the
// whole world, seven years each; the same seed is another war once a staff rule differs, so they read as two
// samples of eight and not as pairs):
//   - a western landing in France before Germany fell in eight of eight (four of eight off), the first of them 1 to
//     39 months before the fall, ten in the middle (two to four off); up to 3 to 18 western corps stood in France,
//     eight in the middle (none to six off);
//   - Italy's own ground (Sardinia, Sicily, Naples, Apulia) was landed on in six wars (two off), Rhodes in seven;
//   - of thirty-five landings four were thrown back at the beach, and one beachhead (Bordeaux, August 1942) was
//     lost and taken again in 1944: every test of a landing is the staff's own, and the corps on the ground decide;
//   - Germany fell no sooner: month 50 to 74, mean 59.9 (58.6 off). What changes is who stands where at the end;
//   - Japan fell in month 52 to 79, mean 66.9 (63.6 off): three months later, inside the spread of eight wars and
//     not shown to be the rule's doing, though the ships that carry America's army to Europe carry none west.
//
// Nothing here is read with the switch off, and nothing is written: four plays of eight to sixty months, seated and
// unseated, on Europe's chart and the whole world, give the same save to the last character. It needs 'Countries
// take their chance' for the reading; with that off the dates stand as they did and only the guard at home changes.

import data from '../../data/campaign/secondfront.json';
import type { Game } from './types';

export const SECONDFRONT = data as unknown as { hold: number; guard: { cover: number; waves: number; least: number; keep: number }; plan: { stand: number; fit: number; atlantic: number; army: number; clear?: number; wait?: number; reach?: number; far?: number } };

/** The rule is in play in this campaign. */
export const secondFrontOn = (g: Game): boolean => g.flags.open === 1 && g.flags.secondfront === 1;

/** The Options switch. */
export function setSecondFront(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.secondfront = 1;
  else {
    delete g.flags.secondfront;
    // (What a staff read and reckoned under the rule goes with it: staff.ts earlyRead and homeGuard.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:early:') || k.startsWith('st:guard:') || k.startsWith('st:guardAt:') || k.startsWith('st:plan:') || k.startsWith('st:planFrom:')) delete g.flags[k];
  }
  return secondFrontOn(g) === on;
}

/**
 * The plan (the second half): the month a staff last read an opening on an enemy from any shore of its list that he
 * holds within a landing of the seas it sails from, shut by history's month or open (staff.ts earlyMonth), and the
 * month that run of readings began. While the reading is fresh the staff has a plan for a second front against him:
 * its home army turns to him (staff.ts seaFoe), its quay is filled by rail (ai.ts mass), its ships carry its army
 * across the ocean faster (world.ts oceanShares) and it lands the month every test passes (ai.ts crossSea).
 */
export const planKey = (nat: string, e: string): string => `st:plan:${nat}:${e}`;
export const planFromKey = (nat: string, e: string): string => `st:planFrom:${nat}:${e}`;
/** True while a staff's plan for a second front against an enemy stands: it read its opening on him this month or within the 'hold'. False with the rule off. */
export function planOn(g: Game, nat: string, e: string): boolean {
  if (!secondFrontOn(g)) return false;
  const at = g.flags[planKey(nat, e)] ?? 0;
  return at > 0 && g.turn + 1 - at < SECONDFRONT.plan.stand;
}
/** How many months the plan has stood, counting this one, from the first of its run of readings; 0 with no plan. */
export function planAge(g: Game, nat: string, e: string): number {
  return planOn(g, nat, e) ? Math.max(1, g.turn + 2 - (g.flags[planFromKey(nat, e)] ?? g.turn + 1)) : 0;
}
/**
 * A plan made by a promise and not by a reading (for an agreement between allies, when one is built: a computer
 * staff that has promised a second front against an enemy holds its plan against him from this month, as though it
 * had read its opening on him). Called in each month the promise stands; the plan then stands as long past the last
 * call as one made by a reading does, and does what such a plan does and no more: every test of a landing stands,
 * so a staff that promised still sails only where its own forecast lets it. False, and nothing written, with the
 * rule off, for the player's own country, and for an enemy it is not at war with.
 */
export function planFor(g: Game, nat: string, e: string): boolean {
  if (!secondFrontOn(g) || nat === g.human || !g.nations[nat]?.alive || !g.nations[nat].atWar.includes(e)) return false;
  if (!planOn(g, nat, e)) g.flags[planFromKey(nat, e)] = g.turn + 1;
  g.flags[planKey(nat, e)] = g.turn + 1;
  return true;
}

/** For measuring (the tests, whole-war tools): told each month what a staff read and what it keeps at home. Null in play. */
export const secondFrontWatch: { tell: ((e: { turn: number; nat: string; what: 'early' | 'guard' | 'plan'; on?: string; why?: string; tied?: number; threat?: number; guard?: number; home?: number }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function secondFrontHelp(g: Game): string {
  return secondFrontOn(g)
    ? 'The second front comes when the map says so: computer-run Britain and America may land in France or Italy before history\'s months once their staffs see the army that holds that coast tied down elsewhere. A staff that sees it makes a plan and keeps it a year: it gathers a landing force of full-strength corps at its quay, America ships its army across the Atlantic faster, the allies count each other\'s forces as one invasion, and they land the month every test passes. Their armies overseas sail on once no enemy troops are left near them. Britain keeps at home only what covers the troops an enemy could really ship across, never more than before. Every test of a landing still stands.'
    : 'The second front keeps history\'s order: computer-run Britain and America open no front of their own on the Italian mainland before July 1943 or in France before May 1944, and Britain keeps a third and then a quarter of its field army at home until the end of 1942.';
}
