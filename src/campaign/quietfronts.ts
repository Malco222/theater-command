// Quiet fronts keep fighting (release 2, behind g.flags.quietfronts; built 26 December 2026 by the Pacific thread).
//
// The find (a lead of the computer opponent thread's, "Japan's war in China stands still", measured here in whole
// wars between the computers, the whole world, History's shape). In a war where Japan strikes south early its staff
// made 24 attacks on China in 59 months, almost all of them before the strike: from April 1941 to April 1944 the
// front saw no Japanese attack in 31 months of 36. Played as China, Japan attacked in seven months of 1940, in one of
// 1941 and in none of 1942.
//
// Why. A computer country has one plan a month. While its offensive is pressed on ground the plan names (the strike
// south's objectives: eighteen places in India, Malaya and the Indies in July 1942, none in China), the army attacks
// that ground and nothing else (ai.ts fightOn): the attacks of a quiet front, "a quiet front is not a truce" (staff.ts
// probing, ai.ts localAttacks), are a quiet month's business, and Japan's months were never quiet again. On the old
// chart the same silence was cured for armies that stand apart (sidewar.ts); that rule leaves the far side alone.
//
// With this on, a computer staff whose offensive is confined to named ground also makes its quiet fronts' attacks
// that month, on the far side of the world, into the own country of an enemy the offensive does not name: the empty
// province beside its line, the weak point where one attack has good odds. They are the attacks it would make on a
// front gone quiet, by the same test (staff.ts probing: an enemy it has not fought for the terms of open.json, or one
// who has attacked it in this war where hitback.ts is on), at the same odds, as few a month, with no pursuit. Only
// corps that are free go: a garrison row keeps its hold, so about a quarter of Japan's army in China is there to
// attack, as the record has it, and ground taken asks its garrison like any other (staff.ts garrisonMonth).
//
// An enemy's own country, and no more: ground he owns and holds that is not overseas ground (China's provinces, the
// Soviet Far East, Manchukuo, Thailand, Australia; never a colony, a mandate or an island base). The first form of
// the rule struck at any enemy the offensive did not name, and in whole wars Japan then fell about a year later in
// five wars of seven, though nine in ten of its attacks were on China: islands and colonies are the landing staffs'
// business, and a war there is not a front gone quiet.
//
// What it costs, measured in nine pairs of whole wars (seeds 3 to 19, the month of Japan's fall, September 1939 = 0):
// without the rule 56, 64, 58, 59, 59, 56, 61, 63, 65 (60 on average); with it 68, 58, 73, 64, 67, 60, 75, 69, 62
// (66 on average; later in seven pairs, sooner in two; the record's end is 71). Japan attacked China 72 times a war
// against 43, and China struck back half again as often. Japan's army, its divisions at home and the Chinese ground
// it held were no different at months 30 to 54. A trial that left the rule's attacks out of every staff's memory of
// who fought whom (nations.lastFight, offStart) gave the same war in five seeds of eight, and in the other three
// Japan still outlasted its war without the rule (66 against 58; 71 against 56; standing at 80 against 61): the
// months come from the fighting, not from staffs that read "Japan fought lately". No one cause was found; each pair
// tells its own story (in seed 3 the Soviet Union came ten months later and Japan's oil lasted
// eight months longer). It shifts when a great power falls, so the choice was put to the player on a card; the
// coordinator took the recommended option for him on 26 December 2026 (not his own pick), and the ship list has the
// row on with its Options switch. (An extra battle shifts the dice of the whole world, so one pair proves nothing;
// read the spread.)
//
// What it leaves alone: the player's own country; the old chart and the Americas; a general offensive (one that names
// no ground: every enemy is its business already); an army with a staff of its own; the stops that keep the book,
// where the record's line and its dated operations are Japan's war in China. Nothing follows the calendar.
//
// Nothing here is read with the switch off, and nothing is written.

import { stopDef } from './history';
import { farOn } from './world';
import type { Game } from './types';

/** The rule is in play in this campaign: the switch is on, the chart reaches the far side, and the stop keeps no book. */
export const quietFrontsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.quietfronts === 1 && farOn(g) && !stopDef(g).book;

/** The Options switch as it stands. */
export const quietFrontsSet = (g: Game): boolean => g.flags.quietfronts === 1;

/** The Options switch. The rule keeps nothing of its own in a save. */
export function setQuietFronts(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.quietfronts = 1;
  else delete g.flags.quietfronts;
  return (g.flags.quietfronts === 1) === on;
}

/** The line the Options screen shows when the switch is thrown. */
export function quietFrontsHelp(g: Game): string {
  return g.flags.quietfronts === 1
    ? 'Quiet fronts keep fighting: while a computer country presses an offensive on one front in Asia or the Pacific, its army inside another enemy\'s own country still strikes at weak points there. Japan\'s army in China goes on attacking after Japan strikes south.'
    : 'A computer country in Asia or the Pacific attacks only where its offensive is. While Japan presses south, its army in China attacks nothing.';
}

/** For measuring (the tests, whole-war tools): told of each month a staff makes its quiet fronts' attacks beside an offensive, whom the offensive names, where those attacks came to battle, and the empty provinces walked into. Nothing in the game listens. */
export const quietFrontsWatch: { tell: ((e: { turn: number; nat: string; pressed: string[]; fights: number; struck: string[]; walked: string[] }) => void) | null } = { tell: null };
