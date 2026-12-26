// THE WAY ROUND: what the list and the page MOVE THE ARMY say when the front has stood still for months (release 2; find 47
// of the campaign playtest of 25 December 2026: "Germany's front stands still for a year, and the list has nothing to say").
// From December 1940 to August 1941 the list had no safe attack in five German wars of six, 19 corps watched the borders of
// countries at peace, and no row, page or aim named the way through Luxembourg, which gave attacks in 3 to 7 months of ten.
//
//   stoodStill   whether a month opens with armies at the front, those told to hold among them, no attack of 70% or better,
//                no open ground beside them and nothing taken the month before: the bridge keeps the count of such months;
//   waysRound    the countries at peace with him that lie between an army of his and new ground of an enemy his front
//                faces, where the attack would be a safe one if he were at war with them: the list of attacks
//                (goodattacks.ts), read on a copy of the war. A small country comes before a great power, whatever the
//                chance at its first place;
//   aroundHalf   their rows on the page, each with what the war would bring; the war itself is declared on the map as
//                ever, on the card that asks for it;
//   stillRow     the chief's row, in the first month from the third on that has such a way, and again after half a year.
//
// (Played by the same tester that evening, twelve pairs of German wars: through Luxembourg and Switzerland the Germany that
// followed held 12 to 38 provinces more after two years. The row of March 1940 named the Soviet Union first, at 90% against
// Bern's 81: that way led to Poland's last province, and the French army was never touched.)
//
// It reads and says; it orders nothing, and no computer country asks it.
import { greatPower } from '../../../src/campaign/arsenal';
import { atWar, fieldArmy, theName } from '../../../src/campaign/game';
import { SURE, attacksNow, type GoodAttack } from '../../../src/campaign/goodattacks';
import { frontNow } from '../../../src/campaign/openground';
import { truceBars } from '../../../src/campaign/parley';
import { armyRound, unheld } from '../../../src/campaign/round';
import { declarable } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { cap, listed, type RoomPage } from './page-words';

/** `from`: the months a front must stand still before a way round it is named; `again`: the months until the chief's list says so once more; `rows`: how many ways the page shows. */
export const STILL = { from: 3, again: 6, rows: 3 } as const;

export interface Way { nat: string; x: GoodAttack; /** The provinces that this country's ground borders, of the enemies his front faces. */ beyond: number[]; /** A great power: the divisions of its field army, which the war would bring against him. */ great?: number }

export function stoodStill(s: Game): boolean {
  const me = s.human;
  if (s.flags.open !== 1 || !me || !s.nations[me]?.atWar.length) return false;
  const free = unheld(s), f = frontNow(free);
  if (!f.armies.length || f.goals.length || attacksNow(free).some((x) => x.sure)) return false;
  return !s.regions.some((r) => r.ctrl === me && r.owner !== me && r.since >= s.turn - 1);
}

/** Whether the chief's list says it in this month, the `months`-th of a front that stands still; `last`: the month of it in which it said so last, 0 for never. The bridge asks in a month whose list has no danger on it. */
export const stillTold = (months: number, last: number, ways: () => Way[]): boolean =>
  months >= STILL.from && (!last || months >= last + STILL.again) && ways().length > 0;

/** `ifWar`: the war as it would stand with that country in it (the bridge's ifAtWar), or null where it cannot be declared. The small countries first, then the best chance. */
export function waysRound(s: Game, ifWar: (on: string) => Game | null): Way[] {
  const me = s.human;
  if (!me) return [];
  const mine = new Set(s.corps.filter((c) => !c.dead && c.nat === me && c.kind !== 'fort').map((c) => c.reg)), out: Way[] = [];
  // What his front stands before today: the enemies it faces, and the ground of theirs it needs no way round to.
  const before = new Set<number>(), faced = new Set<string>();
  for (const a of armyRound(unheld(s))) if (a.front) for (const j of s.regions[a.reg].nb) if (atWar(s, me, s.regions[j].ctrl)) { before.add(j); faced.add(s.regions[j].ctrl); }
  for (const nat of declarable(s)) {
    if (truceBars(s, me, nat)) continue; // (his word holds him)
    const own = s.regions.filter((r) => r.ctrl === nat);
    if (!own.some((r) => r.nb.some((j) => mine.has(j))) || !own.some((r) => r.nb.some((j) => faced.has(s.regions[j].ctrl) && !before.has(j)))) continue;
    const war = ifWar(nat);
    const best = war && attacksNow(unheld(war)).find((x) => x.what === 'attack' && x.sure && s.regions[x.at].ctrl === nat);
    if (!best) continue;
    // (By land from the place it takes, over that country's own ground: the Dutch in Guiana are beside France, those in Brabant are not.)
    const over = new Set([best.at]), beyond = new Set<number>();
    for (const id of over) for (const j of s.regions[id].nb) { if (s.regions[j].ctrl === nat) over.add(j); else if (faced.has(s.regions[j].ctrl)) beyond.add(j); }
    if ([...beyond].some((j) => !before.has(j))) out.push({ nat, x: best, beyond: [...beyond], ...(greatPower(s, nat) ? { great: Math.max(1, Math.round(fieldArmy(s, nat))) } : {}) });
  }
  return out.sort((a, b) => Number(!!a.great) - Number(!!b.great) || b.x.chance - a.x.chance || a.x.at - b.x.at);
}

const pct = (x: number): number => Math.min(99, Math.max(1, Math.round(x * 100)));
const names = (s: Game, ids: number[], most = 3): string => listed([...ids.slice(0, most).map((id) => s.regions[id].name), ...(ids.length > most ? [`${ids.length - most} more`] : [])]);
const monthsSaid = (n: number): string => `${['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'][n] ?? n} months`;

/** The section of the page: `months` the front has stood still, `price` the first things the question of war would tell of that country. */
export function aroundHalf(s: Game, up: boolean, months: number, ifWar: (on: string) => Game | null, price: (on: string) => string[]): RoomPage['sections'] {
  if (!up || months < STILL.from) return [];
  const ways = waysRound(s, ifWar);
  if (!ways.length) return [];
  return [{
    heading: 'ANOTHER WAY ROUND',
    text: `Your front has stood still for ${monthsSaid(months)}: no attack there has had ${Math.round(SURE * 100)}% or better. ${ways.length === 1 ? 'This country is' : 'These countries are'} at peace with you and ${ways.length === 1 ? 'lies' : 'lie'} beside your enemy's ground. War on ${ways.length === 1 ? 'it' : 'one of them'} opens a new front, and it is a step you cannot take back.`,
    rows: ways.slice(0, STILL.rows).map(({ nat, x, beyond }) => {
      const bill = price(nat), from = s.regions[x.from[0]].name, place = s.regions[x.at].name, land = cap(theName(s.nations[nat]));
      return {
        nat, title: `Through ${theName(s.nations[nat])}  \u00B7  about ${pct(x.chance)}% at ${place}`,
        lines: [`${x.corps.length} corps from ${names(s, x.from)} against ${x.foes} there. ${land} borders ${names(s, beyond)}, held by your enemy.`, ...bill],
        tones: ['', ...bill.map(() => 'amber')],
        buttons: [
          { label: 'PICK UP THE ARMY', act: `goto:army:${x.from[0]}`, ok: true, tip: `Takes the army at ${from} in hand on the map. Right-click ${place} with it: the game asks whether you want this war and tells you all that follows from it. Nothing happens unless you say yes.` },
          { label: 'GO THERE', act: `goto:region:${x.at}`, ok: true, tip: 'Looks at the place on the map.' },
        ],
      };
    }),
  }];
}

/** The chief's row, in a month stillTold names; its first sentence is the one a run of quiet months stops on. */
export function stillRow(s: Game, months: number, all: Way[]): { k: string; t: string; tip: string; offer: boolean; said: string } | null {
  if (!all.length) return null;
  // (Beside a small country no great power is named as another such way: the page has it last, with its divisions.)
  const { nat, x, great } = all[0], land = theName(s.nations[nat]), more = all.slice(1, STILL.rows).filter((w) => great || !w.great).map((w) => theName(s.nations[w.nat]));
  return {
    k: 'page:moves', t: 'YOUR FRONT STANDS STILL',
    tip: `Your front has stood still for ${monthsSaid(months)}, and there is another way round, through ${land}. It is at peace with you and lies beside your enemy's ground.${great ? ` It is a great power, with ${great === 1 ? 'one division' : `${great} divisions`} in the field.` : ''} At war with it, your staff gives your army at ${s.regions[x.from[0]].name} about ${pct(x.chance)}% at ${s.regions[x.at].name}.${more.length ? ` ${cap(listed(more))} ${more.length === 1 ? 'is another such way' : 'are other such ways'}.` : ''} A press opens MOVE THE ARMY, where each way stands with its price.`,
    offer: true, said: 'your front stands still (MOVE THE ARMY)',
  };
}
