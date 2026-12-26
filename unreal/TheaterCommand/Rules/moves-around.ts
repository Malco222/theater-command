// THE WAY ROUND: what the list and the page MOVE THE ARMY say when the front has stood still for months (release 2; find 47
// of the campaign playtest of 25 December 2026: "Germany's front stands still for a year, and the list has nothing to say").
// From December 1940 to August 1941 the list had no safe attack in five German wars of six, 19 corps watched the borders of
// countries at peace, and no row, page or aim named the way through Luxembourg, which gave attacks in 3 to 7 months of ten.
//
//   stoodStill   whether a month opens with armies at the front, those told to hold among them, no attack of 70% or better,
//                no open ground beside them and nothing taken or lost the month before: the bridge keeps the count of such months;
//   waysRound    the countries at peace with him that lie between an army of his and new ground of an enemy his front
//                faces, where the attack would be a safe one if he were at war with them: the list of attacks
//                (goodattacks.ts), read on a copy of the war. A small country comes before a great power, whatever the
//                chance at its first place;
//   aroundHalf   their rows on the page, each with what the war would bring; the war itself is declared on the map as
//                ever, on the card that asks for it;
//   boldest      the best attack of his own on that front that the press for all of them leaves to him: what he plays for
//                before a better chance elsewhere;
//   stillRow     the chief's row: his own best attack for as long as the front stands still, and a way round in the first
//                month from the third on that has one, and again after half a year.
//
// (The playtest of late wars, 26 December 2026, find A: July 1945, the Soviet front still for 15 months at five to one. The
// page had Polesie at 74%, 14 corps against 2, the next step to the aim "Free Poland", and yours to call; the list said
// nothing of it and sent the player through neutral Latvia. Pressing only the button the front stood 30 months; pressing
// those from 60% on too, Berlin fell in May 1945.)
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
import { looking } from '../../../src/campaign/look';
import { truceBars } from '../../../src/campaign/parley';
import { armyRound, unheld } from '../../../src/campaign/round';
import { declarable } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { called, reasons, worth } from './moves-attacks';
import { cap, listed, type RoomPage } from './page-words';

/** `from`: the months a front must stand still before a way round it is named; `again`: the months until the chief's list says so once more; `rows`: how many ways the page shows; `bold`: the chance from which an attack that is his to call is named. */
export const STILL = { from: 3, again: 6, rows: 3, bold: 0.6 } as const;

export interface Way { nat: string; x: GoodAttack; /** The provinces that this country's ground borders, of the enemies his front faces. */ beyond: number[]; /** A great power: the divisions of its field army, which the war would bring against him. */ great?: number }

export function stoodStill(s: Game): boolean {
  const me = s.human;
  if (s.flags.open !== 1 || !me || !s.nations[me]?.atWar.length) return false;
  const free = unheld(s), f = frontNow(free);
  if (!f.armies.length || f.goals.length || attacksNow(free).some((x) => x.sure)) return false;
  // (Nor has it stood still where the enemy came forward beside it: Germany of March to June 1944, twenty provinces lost
  // from Vienna to Bavaria, read YOUR FRONT STANDS STILL in three of those four months.)
  return !s.regions.some((r) => r.since >= s.turn - 1 && (r.ctrl === me ? r.owner !== me : atWar(s, me, r.ctrl) && r.nb.some((j) => s.regions[j].ctrl === me)));
}

/** His best attack among those the press for all of them does not take, from STILL.bold on; null where none is, or a sure one stands on the page. */
export function boldest(s: Game): GoodAttack | null {
  const all = attacksNow(s);
  if (all.some((x) => x.sure)) return null;
  const why = reasons(s), good = all.filter((x) => Math.round(x.chance * 100) >= STILL.bold * 100 && !x.seat && !x.vow?.early && !x.report && !x.hungry);
  return good.sort((a, b) => Number(why.has(b.at)) - Number(why.has(a.at)) || b.chance - a.chance || a.at - b.at)[0] ?? null;
}

/** Whether the chief's list says it in this month, the `months`-th of a front that stands still; `last`: the month of it in which it said so last, 0 for never. The bridge asks in a month whose list has no danger on it. */
export const stillTold = (months: number, last: number, ways: () => { length: number }): boolean =>
  months >= STILL.from && (!last || months >= last + STILL.again) && ways().length > 0;

/** `ifWar`: the war `of` as it would stand with that country in it (the bridge's ifAtWar), or null where it cannot be declared. The small countries first, then the best chance. */
export function waysRound(s: Game, ifWar: (on: string, of: Game) => Game | null): Way[] {
  const me = s.human;
  if (!me) return [];
  const mine = new Set(s.corps.filter((c) => !c.dead && c.nat === me && c.kind !== 'fort').map((c) => c.reg)), out: Way[] = [];
  // What his front stands before today: the enemies it faces, and the ground of theirs it needs no way round to.
  const before = new Set<number>(), faced = new Set<string>(), today = unheld(s);
  for (const a of armyRound(today)) if (a.front) for (const j of s.regions[a.reg].nb) if (atWar(s, me, s.regions[j].ctrl)) { before.add(j); faced.add(s.regions[j].ctrl); }
  for (const nat of declarable(s)) {
    if (truceBars(s, me, nat)) continue; // (his word holds him)
    const own = s.regions.filter((r) => r.ctrl === nat);
    if (!own.some((r) => r.nb.some((j) => mine.has(j))) || !own.some((r) => r.nb.some((j) => faced.has(s.regions[j].ctrl) && !before.has(j)))) continue;
    const war = ifWar(nat, today), free = war && unheld(war);
    // (One look at that war, as the page has one at his own: look.ts.)
    const best = free && looking(free, () => attacksNow(free, undefined, (r) => r.ctrl === nat)).find((x) => x.what === 'attack' && x.sure && s.regions[x.at].ctrl === nat);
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
export function aroundHalf(s: Game, up: boolean, months: number, ifWar: (on: string, of: Game) => Game | null, price: (on: string) => string[]): RoomPage['sections'] {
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

/** The chief's row; its first sentence is the one a run of quiet months stops on. `best`: his own best attack; `all`: the ways round, in a month stillTold names. */
export function stillRow(s: Game, months: number, all: Way[], best: GoodAttack | null = null): { k: string; t: string; tip: string; offer: boolean; said: string } | null {
  if (!all.length && !best) return null;
  const row = (tip: string): NonNullable<ReturnType<typeof stillRow>> => ({ k: 'page:moves', t: 'YOUR FRONT STANDS STILL', tip, offer: true, said: 'your front stands still (MOVE THE ARMY)' });
  if (best) {
    const n = best.corps.length, gain = worth(s, best.at);
    return row(`Your front has stood still for ${monthsSaid(months)}, and your best attack waits for your word: ${best.what === 'storm' ? 'a storm on ' : ''}${s.regions[best.at].name}, about ${pct(best.chance)}%, with ${n} corps against ${best.foes || 'the town\'s own guard'}${best.foes ? ' there' : ''}.${gain ? ` ${gain}` : ''} ${called(s, best)} Click to open MOVE THE ARMY, where it has a button of its own.${all.length ? ` Another way round leads through ${theName(s.nations[all[0].nat])}, which is at peace with you: its price stands there too.` : ''}`);
  }
  // (Beside a small country no great power is named as another such way: the page has it last, with its divisions.)
  const { nat, x, great } = all[0], land = theName(s.nations[nat]), more = all.slice(1, STILL.rows).filter((w) => great || !w.great).map((w) => theName(s.nations[w.nat]));
  return row(`Your front has stood still for ${monthsSaid(months)}, and there is another way round, through ${land}. It is at peace with you and lies beside your enemy's ground.${great ? ` It is a great power, with ${great === 1 ? 'one division' : `${great} divisions`} in the field.` : ''} At war with it, your staff gives your army at ${s.regions[x.from[0]].name} about ${pct(x.chance)}% at ${s.regions[x.at].name}.${more.length ? ` ${cap(listed(more))} ${more.length === 1 ? 'is another such way' : 'are other such ways'}.` : ''} Click to open MOVE THE ARMY, where each way stands with its price.`);
}
