// The unit cards' three ideas (release 2; Brian, 9 December 2026 17:59Z, yes to all three: "Veteran cadres, Rush order
// and Refill from the card"). Each has its own switch, on in the release 2 list, with an Options row to turn it off.
// The numbers are in data/campaign/unitcards.json.
//
// - Veteran cadres ('vetCadres'): a new corps is raised round men taken from a seasoned corps of the player's. It
//   forms with some of their experience; the old corps gives a tenth of its men and some of its edge, and cannot give
//   again for some months. The men it gives count towards the new corps, so the reserve gives fewer.
// - Rush order ('rushOrders'): pay a share of a new corps' price to cut a month off a corps that is forming. It comes
//   sooner, a little greener (less time on the ranges); at most half its months can be cut, never below one.
// - Refill from the card ('refill'): send one worn corps its replacements at once. They are paid for now, at a
//   premium over the month's drafts, and reach it as the next month opens, ahead of the drafts and over their monthly
//   limit, as long as its supply line still reaches it; if it does not, the money comes back.
//
// All three are the player's own orders (no computer staff uses them), and none moves anything while its switch is
// off: the fields they set (Build vet, vetXp, vetMen, vetLost, rush, rushPaid; Corps cadreAt, refill) are never set then.

import data from '../../data/campaign/unitcards.json';
import { headline, onPortStores } from './game';
import { BUDGET, budgeted, corpsList, orderCorps, specOf } from './economy';
import { byHand } from './depth';
import { drawMen, menLeft, returnMen } from './manpower';
import { drafted, grade, noteCorps, raisedXp } from './stories';
import { inPocket, shutIn } from './siege';
import { ownShare } from './drawn';
import { isTeam } from './teams';
import { campXp } from './buildings';
import data2 from '../../data/campaign/production.json';
import type { Build, Corps, Game, Kind } from './types';

export const CADRE = (data as unknown as { cadre: { minXp: number; minStr: number; str: number; xp: number; share: number; every: number } }).cadre;
export const RUSH = (data as unknown as { rush: { price: number; xp: number; most: number } }).rush;
export const REFILL = (data as unknown as { refill: { premium: number; least: number } }).refill;
const PER_DIV = (data2 as unknown as { replacementCost: number }).replacementCost;

const tenth = (x: number): number => Math.round(x * 10) / 10;
const pct = (x: number): string => `${Math.round(x * 100)}%`;
/** Money as the player sees it (a production point is BUDGET.scale). */
const money = (pp: number): string => Math.round(Math.max(0, pp) * BUDGET.scale).toLocaleString('en-US');

// ---- The switches -----------------------------------------------------------------------------------------------

/** 'Veteran cadres', as set (any month of a grand campaign). */
export const vetCadresOn = (g: Game): boolean => g.flags.open === 1 && g.flags.vetCadres === 1;
/** 'Rush orders', as set. */
export const rushOn = (g: Game): boolean => g.flags.open === 1 && g.flags.rushOrders === 1;
/** 'Refill from the card', as set. */
export const refillOn = (g: Game): boolean => g.flags.open === 1 && g.flags.refill === 1;

/** The Options switch. Off, no new corps is raised round veterans; one that is forming still forms as ordered. */
export function setVetCadres(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.vetCadres = on ? 1 : 0;
  return vetCadresOn(g);
}
/** The Options switch. Off, nothing more can be rushed; months already cut stay cut. */
export function setRush(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.rushOrders = on ? 1 : 0;
  return rushOn(g);
}
/** The Options switch. Off, no new refill can be sent; one already paid for still goes out. */
export function setRefill(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.refill = on ? 1 : 0;
  return refillOn(g);
}

/** True where the player may give these orders: the grand campaign's budget, his own country, his own desk. */
const mine = (g: Game, nat: string): boolean => budgeted(g) && nat === g.human && !!g.nations[nat]?.alive && byHand(g, nat, 'build');

/** True where its own supply line reaches a corps: what the drafts need (game.ts, the month's drafts). */
export const draftsReach = (g: Game, c: Corps): boolean => c.supplied && !onPortStores(g, c) && !shutIn(g, c) && !inPocket(g, c);

// ---- Veteran cadres ---------------------------------------------------------------------------------------------

/** A corps that could give men for a new corps' cadre, apart from the months since it last gave. */
function couldGive(g: Game, c: Corps): boolean {
  return !c.dead && c.kind !== 'fort' && !isTeam(c) && !c.vol && !c.raised && !c.fortress && c.garr !== 1 && !c.school && !(c.leave !== undefined && c.leave > g.turn) && c.xp >= CADRE.minXp - 1e-9 && c.str >= CADRE.minStr - 1e-9 && draftsReach(g, c);
}

/** The months before a corps may give men again (0: it may now). */
export const cadreWait = (g: Game, c: Corps): number => (c.cadreAt === undefined ? 0 : Math.max(0, c.cadreAt + CADRE.every - g.turn));

/** The corps of this country that could give men to a new corps now, the most experienced first. */
export function cadreDonors(g: Game, nat: string): Corps[] {
  return g.corps.filter((c) => c.nat === nat && couldGive(g, c) && cadreWait(g, c) === 0).sort((a, b) => b.xp - a.xp || a.id - b.id);
}

/** What raising this kind round veterans would mean: the corps that gives, what the new one forms with, what the old one loses. */
export function vetTerms(g: Game, nat: string, kind: Kind, region: number): { donor: Corps; xp: number; men: number; lost: number } | null {
  const donor = cadreDonors(g, nat)[0];
  if (!donor) return null;
  const base = raisedXp(g, nat) + campXp(g, region);
  return { donor, xp: base + CADRE.share * Math.max(0, donor.xp - base), men: CADRE.str * donor.divs, lost: CADRE.xp };
}

/** Why no corps of this kind can be raised round veterans now, apart from money and a place; null when it can. */
export function whyNoVet(g: Game, nat: string, kind: Kind): string | null {
  if (!vetCadresOn(g)) return 'Veteran cadres are switched off in Options.';
  if (!mine(g, nat)) return 'Only your own corps can be raised round veterans.';
  if (isTeam({ kind })) return 'A support team is trained apart: it is not raised round a cadre.';
  if (cadreDonors(g, nat).length) return null;
  const near = g.corps.filter((c) => c.nat === nat && couldGive(g, c)).sort((a, b) => cadreWait(g, a) - cadreWait(g, b))[0];
  if (near) return `${near.name} gave men to a new corps not long ago: it can give again in ${cadreWait(g, near)} month${cadreWait(g, near) === 1 ? '' : 's'}.`;
  return `No corps can spare men: it takes one that is ${grade(CADRE.minXp).toLowerCase()} or better, at ${pct(CADRE.minStr)} strength or more, in supply and in the field.`;
}

/**
 * Orders a corps raised round veterans: a new corps as any other (economy.ts orderCorps: the price, the place, the
 * reserve), and the most experienced corps that can spare men gives them now.
 */
export function orderVetCorps(g: Game, nat: string, kind: Kind, region: number): Build | null {
  if (whyNoVet(g, nat, kind) !== null) return null;
  const t = vetTerms(g, nat, kind, region);
  if (!t) return null;
  const b = orderCorps(g, nat, kind, region);
  if (!b) return null;
  const d = t.donor;
  const lostStr = Math.min(CADRE.str, d.str), lostXp = Math.min(CADRE.xp, d.xp);
  d.str -= lostStr;
  d.xp -= lostXp;
  d.cadreAt = g.turn;
  noteCorps(g, d, 'gavecadre', region);
  // The men it gives are men the new corps needs: the reserve gives that many fewer.
  const men = lostStr * d.divs;
  returnMen(g, nat, men);
  b.vet = d.id;
  b.vetXp = t.xp;
  b.vetMen = men;
  b.vetLost = [lostStr, lostXp];
  return b;
}

/** An order for a corps raised round veterans was taken back in the month it was given: the men go back to their corps. */
export function vetCancelled(g: Game, nat: string, b: Build): void {
  if (b.vet === undefined) return;
  const d = g.corps.find((c) => c.id === b.vet && !c.dead);
  if (!d || !b.vetLost) return; // (gone since: its men stay with the reserve, which cancelBuild has given them back to)
  d.str = Math.min(d.full ?? 1, d.str + b.vetLost[0]);
  d.xp += b.vetLost[1];
  if (d.cadreAt === g.turn) delete d.cadreAt;
  // cancelBuild handed the whole corps' men back to the reserve; these went back to their corps instead.
  drawMen(g, nat, b.vetMen ?? 0);
}

// ---- Rush orders ------------------------------------------------------------------------------------------------

/** The months a corps on order was set to take when it was ordered. */
const monthsOf = (b: Build): number => b.eta + (b.rush ?? 0) - b.ordered;

/** What cutting a month off this corps' forming costs: a share of a new corps of its kind. */
export const rushPrice = (g: Game, nat: string, b: Build): number => tenth(RUSH.price * corpsList(g, nat, b.kind ?? 'inf'));

/** How many more months could be cut off this corps' forming. */
export const rushLeft = (g: Game, b: Build): number => Math.max(0, Math.min(Math.floor(RUSH.most * monthsOf(b) + 1e-9) - (b.rush ?? 0), b.eta - g.turn - 1));

/** Why this order cannot be rushed now; null when it can. */
export function whyNoRush(g: Game, nat: string, b: Build): string | null {
  if (!rushOn(g)) return 'Rush orders are switched off in Options.';
  if (!mine(g, nat)) return 'Only your own orders can be rushed.';
  if (b.what !== 'corps') return 'Only a corps that is forming can be rushed.';
  if (b.surplus !== undefined) return 'It comes from abroad, on the seller\'s time.';
  if (b.eta - g.turn <= 1) return 'It finishes forming next month already.';
  if (rushLeft(g, b) < 1) return `It is forming as fast as it can: no more than ${pct(RUSH.most)} of its months can be cut.`;
  const price = rushPrice(g, nat, b);
  if (g.nations[nat].pp < price) return `Rushing it a month costs ${money(price)}; the treasury has ${money(g.nations[nat].pp)}.`;
  return null;
}

/** Cuts a month off a corps' forming: paid now, part of its price from then on (taken back with it in its first month). */
export function orderRush(g: Game, nat: string, id: number): string | null {
  const b = g.nations[nat]?.queue.find((x) => x.id === id);
  if (!b) return 'There is no such order.';
  const why = whyNoRush(g, nat, b);
  if (why) return why;
  const price = rushPrice(g, nat, b);
  g.nations[nat].pp -= price;
  b.eta--;
  b.rush = (b.rush ?? 0) + 1;
  b.rushPaid = tenth((b.rushPaid ?? 0) + price);
  b.cost = tenth(b.cost + price);
  return null;
}

/**
 * A corps of the player's has formed (economy.ts deliver): what its veterans brought it, and what rushing it cost it.
 * Returns the words its news adds, or '' where nothing was done to it.
 */
export function formedWith(g: Game, c: Corps, b: Build): string {
  const words: string[] = [];
  if (b.vet !== undefined && b.vetXp !== undefined) {
    c.xp = Math.max(c.xp, b.vetXp);
    noteCorps(g, c, 'vetcadre', c.reg, b.vet);
    const d = g.corps.find((x) => x.id === b.vet);
    words.push(`It formed round veterans of ${d ? d.name : 'a seasoned corps'}`);
  }
  if (b.rush) {
    c.xp = Math.max(0, c.xp - RUSH.xp * b.rush);
    words.push(`it was rushed ${b.rush} month${b.rush === 1 ? '' : 's'} sooner, with less time on the ranges`);
  }
  if (!words.length) return '';
  const said = words.join(words.length > 1 ? ', and ' : '');
  return ` ${said[0].toUpperCase()}${said.slice(1)}: it starts ${grade(c.xp).toLowerCase()}.`;
}

// ---- Refill from the card ---------------------------------------------------------------------------------------

/** What a corps is short of, in divisions' worth of men: what the month's drafts would make good. */
export const shortOf = (c: Corps): number => Math.max(0, (c.full ?? 1) * ownShare(c) - c.str) * c.divs;

/** What sending a corps its replacements now would cost, and how many men (in divisions' worth) it takes. */
export function refillTerms(g: Game, c: Corps): { men: number; price: number } {
  const men = shortOf(c);
  return { men, price: tenth(REFILL.premium * PER_DIV * men) };
}

/** Why a corps cannot be sent replacements now; null when it can. (Already sent: the order can be taken back.) */
export function whyNoRefill(g: Game, c: Corps): string | null {
  if (!refillOn(g)) return 'Refill from the card is switched off in Options.';
  if (c.dead || !mine(g, c.nat)) return 'Only your own corps can be sent replacements.';
  if (c.refill) return 'Its replacements are on their way: they reach it as the next month opens.';
  if (c.vol) return 'A volunteer legion takes its men from its own country.';
  if (!draftsReach(g, c)) return 'It is cut off: no replacements can reach it until its supply line is open again.';
  const t = refillTerms(g, c);
  if (t.men < REFILL.least * c.divs - 1e-9) return 'It is at full strength.';
  if (menLeft(g, c.nat) < t.men - 1e-9) return 'The reserve of men cannot fill it: the month\'s drafts share out what there is.';
  const pp = g.nations[c.nat].pp;
  if (pp < t.price) return `Its replacements cost ${money(t.price)}; the treasury has ${money(pp)}.`;
  return null;
}

/** Sends a corps its replacements: paid now, they reach it as the next month opens. */
export function orderRefill(g: Game, id: number): string | null {
  const c = g.corps.find((x) => x.id === id);
  if (!c) return 'There is no such corps.';
  const why = whyNoRefill(g, c);
  if (why) return why;
  const t = refillTerms(g, c);
  g.nations[c.nat].pp -= t.price;
  c.refill = { men: t.men, paid: t.price, turn: g.turn };
  return null;
}

/** Takes back replacements not yet sent: the money comes back. */
export function cancelRefill(g: Game, id: number): string | null {
  const c = g.corps.find((x) => x.id === id && !x.dead);
  if (!c?.refill || c.nat !== g.human) return 'No replacements are on their way to it.';
  g.nations[c.nat].pp += c.refill.paid;
  delete c.refill;
  return null;
}

/**
 * The month opens (game.ts, before the month's drafts): every corps of this country that was sent its replacements
 * takes them in, all at once, as far as its supply line reaches and the reserve holds; what could not be sent is paid
 * back. Returns the corps that were refilled, which ask the month's drafts for nothing more. Nothing with none sent.
 */
export function refillMonth(g: Game, nat: string, reach: (c: Corps) => boolean): Set<number> {
  const done = new Set<number>();
  const n = g.nations[nat];
  for (const c of g.corps) {
    if (c.nat !== nat || !c.refill) continue;
    const r = c.refill;
    delete c.refill;
    if (c.dead) continue;
    const give = reach(c) ? Math.min(r.men, shortOf(c), menLeft(g, nat)) : 0;
    const back = r.men > 0 ? tenth(r.paid * (1 - give / r.men)) : r.paid;
    if (back > 0) n.pp += back;
    if (give <= 1e-9) {
      if (nat === g.human) headline(g, 'info', `${c.name}'s replacements could not reach it: ${reach(c) ? 'it needed none by the time they went out' : 'it is cut off'}. The money has come back.`, nat, c.reg);
      continue;
    }
    drafted(g, c, c.str, give / c.divs);
    c.str += give / c.divs;
    drawMen(g, nat, give);
    done.add(c.id);
    if (nat === g.human) headline(g, 'info', `${c.name} has taken in its replacements and stands at ${pct(c.str)} strength.${back > 0 ? ' Not all were needed: the rest of the money has come back.' : ''}`, nat, c.reg);
  }
  return done;
}

/** True where a corps of this kind could be raised at all under these switches (the board's VETERANS plate). */
export const vetKind = (g: Game, kind: string): boolean => vetCadresOn(g) && !isTeam({ kind }) && !!specOf(g, kind);
