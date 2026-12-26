// Engineers to a bridge at one press (release 2; the playtest of 26 December 2026, played as a newcomer).
//
// Germany, February 1942: fourteen corps of tanks and guns stood idle from Berlin to Baden because the bridges over the
// Meuse had been down since May 1941, and both of the country's engineer corps had sat in Berlin since the war began. An
// engineer corps rebuilds a bridge in a month from either bank, but only where it stands already, and nothing in the game
// said so. So the army page names the bridges, and one press sends the nearest engineers that have nothing to do:
//   sappersFor    who works on a crossing now, or who could, and in how many months;
//   sendSappers   the order: a march to the bank (marches.ts orderMarch, as a click on the map gives), and the work begins
//                 as they arrive;
//   sappersMonth  as his month opens, after the marches: those that stand on their bank begin.
// The order is kept in one flag a corps, `bridgeAt:<corps>` = the bank's province + 1, there only while it is on its way:
// any other order ends it, as it ends the march. It is the player's own: a computer country's engineers find their work
// by themselves (engineers.ts aiEngineers).
import { hasRoom, manyName, placeName } from './game';
import { orderJob } from './engineers';
import { aboutMonths, farGround, marchOf, marchMonths, orderMarch } from './marches';
import { bridgeDown, crossingsAt, riverName, type Crossing } from './rivers';
import { canOrder, humanUp } from './turn';
import type { Corps, Game } from './types';

const key = (id: number): string => `bridgeAt:${id}`;
/** The bank a corps of engineers is on its way to by that order, or -1. */
export const bankOf = (g: Game, c: Corps): number => { const v = g.flags[key(c.id)]; return v === undefined || marchOf(g, c) !== v - 1 ? -1 : v - 1; };

export interface Sappers {
  /** 'work': they rebuild it now. 'road': on their way. 'free': they could be sent. */
  how: 'work' | 'road' | 'free';
  c: Corps;
  /** The bank they work from, and the months until they stand there (0: this month). */
  bank: number;
  months: number;
}
const mine = (g: Game): Corps[] => g.corps.filter((c) => c.nat === g.human && c.kind === 'eng' && !c.dead);
const months = (c: Corps, cost: number): number => (cost <= c.ap ? 0 : marchMonths(c, c.ap > 0 ? cost - c.ap : cost));

/** Who of his engineers rebuilds this crossing, or is on the way to it, or could be sent soonest; null where nobody is free and a road leads there. */
export function sappersFor(g: Game, x: Crossing): Sappers | null {
  const banks = [x.a, x.b], all = mine(g);
  for (const c of all) if (c.job?.what === 'bridge' && banks.includes(c.job.reg)) return { how: 'work', c, bank: c.job.reg, months: 0 };
  for (const c of all) { const bank = bankOf(g, c); if (banks.includes(bank)) return { how: 'road', c, bank, months: months(c, farGround(g, c).get(bank)?.cost ?? 0) }; }
  let best: (Sappers & { cost: number }) | null = null;
  for (const c of all) {
    if (c.job || c.town !== undefined || marchOf(g, c) >= 0 || !canOrder(g, c)) continue;
    const ground = farGround(g, c);
    for (const bank of banks) {
      const cost = bank === c.reg ? 0 : ground.get(bank)?.cost;
      if (cost === undefined || (bank !== c.reg && !hasRoom(g, g.regions[bank], c)) || (best && cost >= best.cost)) continue;
      best = { how: 'free', c, bank, months: months(c, cost), cost };
    }
  }
  return best && { how: best.how, c: best.c, bank: best.bank, months: best.months };
}

/** Sends the nearest free engineers to a crossing whose bridges are down: what came of it, in one sentence. */
export function sendSappers(g: Game, x: Crossing): { ok: boolean; note: string } {
  const river = riverName(x), at = (id: number): string => placeName(g.regions[id].name);
  if (!g.human || !humanUp(g)) return { ok: false, note: 'It is not your month.' };
  if (!bridgeDown(g, x)) return { ok: false, note: `The bridges over the ${river} stand.` };
  const who = sappersFor(g, x);
  if (!who) return { ok: false, note: 'No engineers of yours are free to go there.' };
  const { c, bank } = who, them = manyName(c.name) ? 'They' : 'It';
  if (who.how === 'work') return { ok: false, note: `${c.name} is rebuilding them already.` };
  if (who.how === 'road') return { ok: false, note: `${c.name} is on the way there already.` };
  if (c.reg !== bank) {
    const done = orderMarch(g, c, bank);
    if (done.why) return { ok: false, note: done.why };
    if (done.kept) { g.flags[key(c.id)] = bank + 1; return { ok: true, note: `${c.name} is on the road to ${at(bank)}, ${aboutMonths(Math.max(1, done.months))} away, and rebuilds the bridges over the ${river} in the month after. Any other order ends it.` }; }
  }
  return orderJob(g, c, 'bridge') ? { ok: true, note: `${c.name} rebuilds the bridges over the ${river} at ${at(bank)}. ${them} will be done when next month begins.` } : { ok: false, note: `${c.name} cannot begin at ${at(bank)} now.` };
}

/** As his month opens: engineers that have reached their bank begin, and an order that has ended is forgotten. */
export function sappersMonth(g: Game): void {
  for (const k of Object.keys(g.flags)) {
    if (!k.startsWith('bridgeAt:')) continue;
    const c = g.corps.find((u) => u.id === Number(k.slice(9)) && !u.dead), bank = g.flags[k] - 1;
    if (c && c.reg !== bank && marchOf(g, c) === bank) continue; // (still on the road)
    delete g.flags[k];
    if (c && c.reg === bank && c.nat === g.human && !c.job && crossingsAt(bank).some((x) => bridgeDown(g, x))) orderJob(g, c, 'bridge');
  }
}
