// What a computer staff does with idle money at Anything goes (release 2; noscript.ts). History's lists laid down the
// ships there and founded the air groups; with the lists put away a navy or an air force has only what its country
// builds, and the staffs' own programme (arsenal.ts aiProgramme) orders for a war alone, and mostly to make good its
// losses. So a treasury at peace filled to its bank and bought nothing.
//
// Here a staff with money over the price of its next corps spends it as a player would: on a new factory, a shipyard or
// a larger one, a ship, or a wing of aircraft, one order a month, each in its turn. It buys from the arsenal by the
// player's own offers, at his prices and under his rules of yard, factory, plans and technology, and orders nothing its
// income could not keep. In peace and at war, after everything else the staff buys. Never for the player's country.
//
// Every number is in data/campaign/sandbox.json, 'staff'. No dice of the war are drawn.

import type { Game, Region, ShipClass } from './types';
import { ARSENAL, isCity, offers, orderOffer, whyNoFactory, yardLevel, type Offer, type Wing } from './arsenal';
import { BUDGET, PRODUCTION, corpsCost, income, upkeepTotal } from './economy';
import { fleetsOf } from './navy';
import { SANDBOX, homeWorks, noScript } from './noscript';
import { armyIdle } from './world';

type Arm = 'works' | 'ships' | 'air';
const ARMS: Arm[] = ['works', 'ships', 'air'];

/** What the staff wants most of an arm, by how far each kind stands behind its share of the whole: the arsenal's keys, the most wanted first. */
export function shareWants(g: Game, nat: string, arm: 'ships' | 'air'): string[] {
  const n = g.nations[nat], due = (what: string, item: string): number => n.queue.filter((b) => b.what === what && b.item === item).length;
  const rows: [string, number][] = [];
  if (arm === 'ships') {
    for (const [cls, share] of Object.entries(SANDBOX.staff.ships)) {
      if (due('ship', cls) >= SANDBOX.staff.each) continue;
      rows.push([`ship:${cls}`, fleetsOf(g, nat).reduce((t, f) => t + (f.ships[cls as ShipClass] ?? 0), 0) / share]);
    }
  } else {
    for (const [wing, share] of Object.entries(SANDBOX.staff.air)) {
      if (due('air', wing) >= SANDBOX.staff.each) continue;
      rows.push([`air:${wing}`, g.airFleets.reduce((t, f) => t + (f.nat === nat ? f[wing as Wing] : 0), 0) / share]);
    }
  }
  return rows.sort((a, b) => a[1] - b[1]).map((r) => r[0]);
}

/**
 * Whether an arm is as large as the factories its country holds at home can keep up: 'most' ships or aircraft for each,
 * the aircraft on top of those every country opens with. Nothing else ended the buying: a country left in peace for
 * years bought a wing every season, and Liberia's three factories had 2,700 aircraft by 1946, more than America and
 * Britain together. (The aircraft of a carrier are her own.)
 */
export function armFull(g: Game, nat: string, arm: 'ships' | 'air'): boolean {
  const { most } = SANDBOX.staff, works = homeWorks(g, nat);
  if (arm === 'ships') return fleetsOf(g, nat).reduce((t, f) => t + Object.values(f.ships).reduce((a, b) => a + b, 0), 0) >= most.ships * works;
  return g.airFleets.reduce((t, f) => t + (f.nat === nat && f.ship === undefined ? f.ftr + f.bmr : 0), 0) >= SANDBOX.air.least + most.air * works;
}

/** The town the next factory goes to: the home city with the most works that has room for one more. And the harbour for a shipyard: the best yard that can grow, or the best town by the sea. */
function worksAt(g: Game, nat: string): [string, Region][] {
  const n = g.nations[nat], building = (item: string): boolean => n.queue.some((b) => b.what === 'work' && b.item === item);
  const home = g.regions.filter((r) => r.owner === nat && r.ctrl === nat && !r.overseas);
  const out: [string, Region][] = [];
  if (!building('factory') && whyNoFactory(g, nat) === null) {
    for (const r of home.filter((x) => isCity(x)).sort((a, b) => b.fac - a.fac || a.id - b.id).slice(0, SANDBOX.staff.look)) out.push(['work:factory', r]);
  }
  if (!building('yard')) {
    const ports = home.filter((x) => x.port).sort((a, b) => yardLevel(g, b) - yardLevel(g, a) || b.fac - a.fac || a.id - b.id), works = home.reduce((t, r) => t + r.fac, 0);
    const want = SANDBOX.staff.yards.filter((least) => works >= least).length;
    if (ports.length && yardLevel(g, ports[0]) < want) out.push(['work:yard', ports[0]]);
  }
  return out;
}

/** The month's one order with idle money, or nothing. */
export function idleOrder(g: Game, nat: string): void {
  const n = g.nations[nat], S = SANDBOX.staff;
  if (!noScript(g) || nat === g.human || !n?.alive || n.capital < 0 || g.regions[n.capital].ctrl !== nat) return;
  // The price of its next corps stays in the bank, while it has a use for one.
  const over = n.pp - PRODUCTION.aiReserve - (armyIdle(g, nat) ? 0 : corpsCost(g, nat, 'inf'));
  if (over < S.least) return;
  const spare = income(g, nat) - upkeepTotal(g, nat);
  const fits = (o: Offer | undefined): o is Offer => !!o && o.at >= 0 && o.why === null && o.cost <= over && spare >= o.upkeep * BUDGET.debt.aiMargin;
  let list: Offer[] | null = null;
  for (let k = 0; k < ARMS.length; k++) {
    const arm = ARMS[(g.turn + k) % ARMS.length];
    if (arm === 'works') {
      for (const [key, r] of worksAt(g, nat)) {
        const cost = ARSENAL.works[key === 'work:factory' ? 'factory' : 'yard'].cost;
        if ((Array.isArray(cost) ? cost[Math.min(3, yardLevel(g, r) + 1)] : cost) > over) continue;
        const o = offers(g, nat, r.id).find((x) => x.key === key);
        if (fits(o) && orderOffer(g, nat, key, r.id)) return;
      }
      continue;
    }
    if (armFull(g, nat, arm)) continue;
    list ??= offers(g, nat);
    for (const key of shareWants(g, nat, arm)) {
      const o = list.find((x) => x.key === key);
      if (fits(o) && orderOffer(g, nat, key, o.at)) return;
    }
  }
}
