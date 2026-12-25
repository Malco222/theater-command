// The second front comes when the map says so (release 2, behind g.flags.secondfront, off as shipped).
//
// The find (the computer opponent thread, 25 December 2026: sixteen whole wars between the computers on the whole
// world, seven years each, on the rules of that night's update): Britain and America never opened a second front in
// Europe. Not once did a western corps stand on French, Italian or German ground before Germany fell; the Soviet
// Union beat Germany alone between May 1943 and March 1945 and ended the war holding Germany, northern Italy and
// part of France. Britain kept eleven to twenty-six corps at home for five years and sent none across the Channel.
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
//     frees it.
//
//     The guard is never more than the record's share: the rule frees corps and pins none;
//   - a staff that means to cross against an enemy it holds a fresh reading on fills its quay by rail, tanks and
//     all, as America fills its door quay (staff.ts earlyDoor, ai.ts mass): an army at home stands a corps to a
//     harbour, and a quay was filled only from places with two.
//
// What the test wars showed (the same night; twelve more wars on Europe's chart and the whole world, a bare coast
// among them): THE CALENDAR WAS NOT THE BRAKE. With this on the staffs read their opening from the summer of 1941
// (Britain's on Germany in 13 to 30 months of a war, America's from 1942) and land in the same months as with it
// off. What holds them is the force:
//   - of Britain's nine to fourteen corps at home, eight are home commands that hold in place (ruling 229) and one
//     to three are free; a landing asks three at one quay and a wave the beach's defenders cannot throw back
//     (ashore.ts): the staff's own test of strength refused every French harbour, guarded or bare;
//   - the corps Britain raises are shipped to Egypt as they come (middleeast.ts reinforce) and, on the whole
//     world, to India, Malaya and the islands: 56 to 86 corps in all by 1942-43, eleven to fourteen of them at home;
//   - America's staff waits for nine corps across the ocean (open.json 'with') and they arrive one in two or three
//     months: nine stood in Britain in May 1944;
//   - German aircraft close the Channel to troopships; the way round to Brittany runs a risk of 0.18 to 0.33
//     against the 0.25 a staff runs, by where the Home Fleet stands that month.
// So this rule is the first half of a second front and moves nothing alone: the second half is an invasion army,
// a staff that reads the opening and keeps what it raises at home for it, with America's shipping beside it. It
// stays off, and is not offered to the player, until that half is built and the two are measured together.
//
// Nothing here is read with the switch off, and nothing is written. It needs 'Countries take their chance' for the
// reading; with that off the dates stand as they did and only the guard at home changes.

import data from '../../data/campaign/secondfront.json';
import type { Game } from './types';

export const SECONDFRONT = data as unknown as { hold: number; guard: { cover: number; waves: number; least: number; keep: number } };

/** The rule is in play in this campaign. */
export const secondFrontOn = (g: Game): boolean => g.flags.open === 1 && g.flags.secondfront === 1;

/** The Options switch. */
export function setSecondFront(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.secondfront = 1;
  else {
    delete g.flags.secondfront;
    // (What a staff read and reckoned under the rule goes with it: staff.ts earlyRead and homeGuard.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:early:') || k.startsWith('st:guard:') || k.startsWith('st:guardAt:')) delete g.flags[k];
  }
  return secondFrontOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told each month what a staff read and what it keeps at home. Null in play. */
export const secondFrontWatch: { tell: ((e: { turn: number; nat: string; what: 'early' | 'guard'; on?: string; why?: string; tied?: number; threat?: number; guard?: number; home?: number }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function secondFrontHelp(g: Game): string {
  return secondFrontOn(g)
    ? 'The second front comes when the map says so: computer-run Britain and America may land in France or Italy before history\'s months once their staffs see the army that holds that coast tied down elsewhere, and Britain keeps at home only what covers the troops an enemy could really ship across, never more than before. Every test of a landing still stands.'
    : 'The second front keeps history\'s order: computer-run Britain and America open no front of their own on the Italian mainland before July 1943 or in France before May 1944, and Britain keeps a third and then a quarter of its field army at home until the end of 1942.';
}
