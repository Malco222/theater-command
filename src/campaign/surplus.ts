// Surplus arms (release 2; Brian, 8 December 2026 23:03Z, "do all 3": "a small country can buy a great power's older
// fighters or tanks cheaply, and they arrive a few months later"). The numbers and the rule's words are in
// data/campaign/smallpowers.json 'surplus'.
//
// A smaller power (not a great power) buys from a great power's old stocks: a wing of the fighters it is retiring, or a
// corps' worth of its older tanks, for a share of what the same unit would cost it new, arriving some months later
// with a share of its machines worn out. The seller is a great power that stands, is at war with nobody (a power at
// war keeps its old machines for itself) and is not allied to a country at war with the buyer. The buyer pays as it
// orders; the seller is paid as the arms are handed over; if the seller has gone to war, or fallen, before then, it
// keeps them and the money goes back. No new coin: an order on the buyer's own books (types.ts Build, 'surplus'),
// delivered as any corps or wing is (economy.ts deliver, arsenal.ts deliverArsenal). As with wings bought abroad
// (arsenal.ts abroadRules), it is the player's own order: no computer staff buys surplus.
//
// The whole of it is switched by the flag 'surplus' (the Options row 'Surplus arms').

import data from '../../data/campaign/smallpowers.json';
import { allied, atWar, headline, theName } from './game';
import { majorsOf } from './diplomacy';
import { budgeted, canRaise, corpsList, corpsName, specOf } from './economy';
import { ARSENAL, stationSite } from './arsenal';
import { byHand } from './depth';
import { whyNoPlace } from './billets';
import { drawMen, raisable, returnMen } from './manpower';
import { fighterTypesOn, olderSellerType } from './fighters';
import { turnToDate } from '../core/ticket';
import { QUICK, quick } from './quickbuild';
import { orderLost } from './wish';
import type { Build, Game } from './types';

export const SURPLUS = (data as unknown as { surplus: { price: number; months: Record<SurplusKind, number>; worn: number } }).surplus;

/** What may be bought from a great power's old stocks: a wing of fighters, or a corps of tanks. */
export type SurplusKind = 'ftr' | 'arm';
export const SURPLUS_KINDS: SurplusKind[] = ['ftr', 'arm'];
const WORD: Record<SurplusKind, string> = { ftr: 'fighters', arm: 'tanks' };

/** The switch 'Surplus arms', as set (any month of a grand campaign). */
export const surplusOn = (g: Game): boolean => g.flags.open === 1 && g.flags.surplus === 1;

/** The Options switch. Off, nothing new may be bought; what is on the way still comes, or is paid back. */
export function setSurplus(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.surplus = on ? 1 : 0;
  return surplusOn(g);
}

// (Release 2, staffretools.ts 'The enemy retools'; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent
// plans like a general with what December added.) A threatened smaller country's own staff buys as the player can,
// while that switch is on. The hand is held only while the staff's own rule runs, so nobody else's order is ever
// placed for a computer's country.
let staffHand: string | null = null;
/** Runs a computer staff's own surplus order: for its own country, never the player's. */
export function asSurplusStaff<T>(g: Game, nat: string, run: () => T): T | null {
  if (nat === g.human || !g.nations[nat]?.alive) return null;
  const was = staffHand;
  staffHand = nat;
  try { return run(); } finally { staffHand = was; }
}

/** True where this country may buy surplus: the switch, the grand campaign's budget, a smaller power, the player's own order (or its own staff's, in that rule). */
export const surplusBuyer = (g: Game, nat: string): boolean => surplusOn(g) && budgeted(g) && !majorsOf(g).includes(nat) && !!g.nations[nat]?.alive && (byHand(g, nat, 'build') || (staffHand === nat && nat !== g.human));

/**
 * The great powers that would sell this country their old stocks, the buyer's allies first, then the nearest, capital
 * to capital: each stands, is at war with nobody and is not allied to a country at war with the buyer.
 */
export function surplusSellers(g: Game, nat: string): string[] {
  const me = g.nations[nat];
  if (!me?.alive) return [];
  const foes = Object.keys(g.nations).filter((x) => x !== nat && g.nations[x].alive && atWar(g, nat, x));
  const home = g.regions[me.capital];
  const out: { id: string; k: number }[] = [];
  for (const x of majorsOf(g)) {
    const n = g.nations[x];
    if (x === nat || !n?.alive || n.dormant || n.capital < 0 || n.atWar.length || foes.some((e) => allied(g, x, e))) continue;
    const cap = g.regions[n.capital];
    const far = home && cap ? Math.hypot(cap.x - home.x, cap.y - home.y) : 1e9;
    out.push({ id: x, k: (allied(g, x, nat) ? 0 : 1e12) + far });
  }
  return out.sort((a, b) => a.k - b.k || (a.id < b.id ? -1 : 1)).map((x) => x.id);
}

/** What the buyer would pay for it new: the fighter wing's home price, the tank corps' list price. */
function newPrice(g: Game, nat: string, kind: SurplusKind): number {
  return kind === 'ftr' ? ARSENAL.air.ftr.cost : corpsList(g, nat, 'arm');
}

/** What a surplus order costs, in production points: a share of the new price, to a tenth. */
export const surplusPrice = (g: Game, nat: string, kind: SurplusKind): number => Math.round(SURPLUS.price * newPrice(g, nat, kind) * 10) / 10;

/** The months from order to arrival. (With Quick building no more than any other order takes: quickbuild.ts.) */
export const surplusMonths = (g: Game, kind: SurplusKind): number => (quick(g) ? Math.min(QUICK.most, SURPLUS.months[kind]) : SURPLUS.months[kind]);

/** The machines that arrive fit: aircraft of a wing, or the strength of a tank corps (0 to 1). */
export const surplusCount = (): number => Math.round(ARSENAL.air.ftr.count * SURPLUS.worn);

/** The order of this kind already on the way to this country, if one is. */
export const onTheWay = (g: Game, nat: string, kind: SurplusKind): Build | undefined =>
  g.nations[nat]?.queue.find((b) => b.surplus !== undefined && (kind === 'ftr' ? b.what === 'air' : b.what === 'corps'));

/** Where a surplus order would be handed over: the airfield a new wing would go to, or the capital for a corps. -1: nowhere. */
function siteOf(g: Game, nat: string, kind: SurplusKind): number {
  const n = g.nations[nat];
  if (kind === 'ftr') return stationSite(g, nat);
  return n.capital >= 0 && canRaise(g, nat, g.regions[n.capital]) ? n.capital : -1;
}

/** Why this country cannot buy this from this seller now, or null when it can. */
export function whyNoSurplus(g: Game, nat: string, seller: string, kind: SurplusKind): string | null {
  if (!surplusOn(g)) return 'Surplus arms are switched off in Options.';
  if (!surplusBuyer(g, nat)) return 'Only a smaller country buys from a great power\'s old stocks, on its own order.';
  if (!surplusSellers(g, nat).includes(seller)) return `${theName(g.nations[seller], true)} has nothing to sell you now: it is at war, or stands with your enemies.`;
  if (onTheWay(g, nat, kind)) return `One order of ${WORD[kind]} is on the way already: a second waits for it.`;
  if (siteOf(g, nat, kind) < 0) return kind === 'ftr' ? 'Needs an airfield to fly from. Build one in a province first.' : 'Your capital is not free to receive them.';
  if (kind === 'arm') { const full = whyNoPlace(g, nat, 'arm', specOf(g, 'arm')!.divs, siteOf(g, nat, kind), true); if (full) return full; }
  if (kind === 'arm' && raisable(g, nat, specOf(g, 'arm')!.divs) < 1) return 'The reserve of men has none left to crew them.';
  const cost = surplusPrice(g, nat, kind);
  if (g.nations[nat].pp < cost) return `The treasury cannot cover it: it costs ${Math.round(cost * 100).toLocaleString('en-US')}.`;
  return null;
}

/** The player buys from a great power's old stocks. Returns why not, or null when the order stands. */
export function orderSurplus(g: Game, nat: string, seller: string, kind: SurplusKind): string | null {
  if (!SURPLUS_KINDS.includes(kind)) return 'Only fighters and tanks are sold from old stocks.';
  const why = whyNoSurplus(g, nat, seller, kind);
  if (why) return why;
  const n = g.nations[nat], at = siteOf(g, nat, kind), cost = surplusPrice(g, nat, kind), S = g.nations[seller];
  n.pp -= cost;
  const b: Build = kind === 'ftr'
    ? { id: g.nextBuild++, what: 'air', item: 'ftr', count: surplusCount(), name: `Older fighters from ${theName(S)} for ${g.regions[at].name}`, region: at, ordered: g.turn, eta: g.turn + surplusMonths(g, 'ftr'), cost, from: seller, surplus: seller }
    : { id: g.nextBuild++, what: 'corps', kind: 'arm', divs: specOf(g, 'arm')!.divs, name: corpsName(nat, 'arm', n.corpsNo++), region: at, ordered: g.turn, eta: g.turn + surplusMonths(g, 'arm'), cost, surplus: seller };
  if (kind === 'ftr' && fighterTypesOn(g)) { const mk = olderSellerType(g, seller); if (mk) b.mark = mk; }
  if (kind === 'arm') drawMen(g, nat, b.divs!);
  n.queue.push(b);
  return null;
}

/**
 * The month's surplus orders, read before they are handed over (economy.ts deliver): an order whose seller has gone to
 * war or fallen is kept by it and paid back; one that is due is paid to its seller. Returns nothing: the queue is
 * changed in place.
 */
export function surplusDue(g: Game, nat: string): void {
  const n = g.nations[nat];
  if (!n?.queue.some((b) => b.surplus !== undefined)) return;
  for (const b of [...n.queue]) {
    if (b.surplus === undefined) continue;
    const S = g.nations[b.surplus];
    if (!S?.alive || S.atWar.length) {
      n.queue.splice(n.queue.indexOf(b), 1);
      n.pp += b.cost;
      orderLost(g, nat, b.id); // (wish.ts: not here, though this was its day)
      // (The corps' number is not given back: others may have been raised since.)
      if (b.what === 'corps') returnMen(g, nat, b.divs ?? 0);
      if (nat === g.human) headline(g, 'info', `${S ? theName(S, true) : 'The seller'} is at war and keeps its old ${b.what === 'air' ? 'fighters' : 'tanks'} for itself: the order is cancelled, and the money comes back.`, nat, b.region);
      continue;
    }
    if (b.eta <= g.turn) S.pp += b.cost;
  }
}

/** Every surplus offer for the player's page: by seller, each kind, with its price, months and why not. */
export function surplusOffers(g: Game, nat: string): { seller: string; kind: SurplusKind; cost: number; months: number; why: string | null }[] {
  if (!surplusBuyer(g, nat)) return [];
  const out: { seller: string; kind: SurplusKind; cost: number; months: number; why: string | null }[] = [];
  for (const seller of surplusSellers(g, nat)) for (const kind of SURPLUS_KINDS) out.push({ seller, kind, cost: surplusPrice(g, nat, kind), months: surplusMonths(g, kind), why: whyNoSurplus(g, nat, seller, kind) });
  return out;
}

/** The surplus orders on the way to a country, for its page: what, from whom, and the month it arrives. */
export function surplusOrders(g: Game, nat: string): { name: string; seller: string; arrives: string }[] {
  return (g.nations[nat]?.queue ?? []).filter((b) => b.surplus !== undefined).map((b) => ({ name: b.name, seller: b.surplus!, arrives: turnToDate(b.eta).label }));
}
