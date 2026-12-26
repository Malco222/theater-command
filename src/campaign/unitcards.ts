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
// All three are the player's own orders (a computer staff gives them only under 'The staff prepares', staffcards.ts),
// and none moves anything while its switch is off: the fields they set (Build vet, vetXp, vetMen, vetLost, rush,
// rushPaid; Corps cadreAt, refill) are never set then.

import data from '../../data/campaign/unitcards.json';
import { EASTERN, headline, onPortStores, onStores, placeName, weather } from './game';
import { BUDGET, budgeted, canRaiseKind, corpsCost, corpsList, needsOf, orderCorps, raiseSite, specOf } from './economy';
import { byHand } from './depth';
import { drawMen, menLeft, returnMen } from './manpower';
import { RETRAINED, atHome, drafted, grade, inLine, noteCorps, raisedXp } from './stories';
import { shutIn } from './siege';
import { ownShare } from './drawn';
import { isTeam } from './teams';
import { campXp } from './buildings';
import data2 from '../../data/campaign/production.json';
import { forgetMarch } from './marches';
import { locked } from './tech';
import { riverBetween } from './rivers';
import { turnToDate } from '../core/ticket';
import { DIVISIONS, divisionsOf, stripesOf, type DivisionCard } from './armies';
import { quick } from './quickbuild';
import { KIND, MEN_PER_DIV, type Build, type Corps, type Game, type Kind, type Region } from './types';
import { COMMAND, generalOf } from './commanders';
import { techMul } from './research';
import { lentDiv } from './ground';
import { whyNoPlace } from './billets';
import { inOrAt } from './towns';
import { noRifles } from './rifles';

export const CADRE = (data as unknown as { cadre: { minXp: number; minStr: number; str: number; xp: number; share: number; every: number } }).cadre;
export const RUSH = (data as unknown as { rush: { price: number; xp: number; most: number } }).rush;
export const REFILL = (data as unknown as { refill: { premium: number; least: number; small?: number } }).refill;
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

/** The player's own country in the grand campaign's budget, whoever has its recruitment desk. */
const his = (g: Game, nat: string): boolean => budgeted(g) && nat === g.human && !!g.nations[nat]?.alive;
/** The same with recruitment on his own desk: what a corps learns is asked of him only then (whyNoTrait). */
const mine = (g: Game, nat: string): boolean => his(g, nat) && byHand(g, nat, 'build');

// (Release 2, staffcards.ts 'The staff prepares'; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent plans
// like a general with what December added.) A computer staff gives four of these orders for its own country while
// that switch is on: replacements sent at once, a rushed order, a corps raised round veterans, a battle group. They
// are the player's orders by the player's rules, at the player's prices; only who may give them is wider. The hand
// is held only while the staff's own rule runs (asStaff), so nobody else's order ever reaches a computer's corps.
let staffHand: string | null = null;
/** 'The staff prepares', as set (any month of a grand campaign). */
export const staffCardsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.staffCards === 1;
/** For the measuring harness alone: the only staffs that give these orders (null, as the game leaves it: every computer staff). */
export const staffOnly: { nats: Set<string> | null } = { nats: null };
/** Runs a computer staff's own orders from the cards: for its own country, never the player's, and only with the switch on. */
export function asStaff<T>(g: Game, nat: string, run: () => T): T | null {
  if (!staffCardsOn(g) || nat === g.human || !g.nations[nat]?.alive || (staffOnly.nats && !staffOnly.nats.has(nat))) return null;
  const was = staffHand;
  staffHand = nat;
  try { return run(); } finally { staffHand = was; }
}
/**
 * (Release 2, staffretools.ts 'The enemy retools', the same ask's piece 5) The same hand, held while a staff's order runs
 * under another rule's own switch (`on`): a corps of its own sent to retrain. Never for the player's country.
 */
export function asStaffUnder<T>(g: Game, nat: string, on: boolean, run: () => T): T | null {
  if (!on || nat === g.human || !g.nations[nat]?.alive) return null;
  const was = staffHand;
  staffHand = nat;
  try { return run(); } finally { staffHand = was; }
}
/** True where these orders may be given for this country now: by the player at his own desk, or by its staff in its own rule. */
// (The newcomer's playtest of 26 December 2026: with recruitment on his staff's desk, as FIRST COMMAND begins, the player's
// own corps said "Only your own corps can be sent replacements." His staff sends none and retrains none by itself, so the
// orders on a corps' card are his at every depth, as an order from the BUILD screen is.)
const mayOrder = (g: Game, nat: string): boolean => his(g, nat) || (staffHand === nat && nat !== g.human && budgeted(g) && !!g.nations[nat]?.alive);

/** True where its own supply line reaches a corps: what the drafts need (game.ts, the month's drafts). */
export const draftsReach = (g: Game, c: Corps): boolean => c.supplied && !onPortStores(g, c) && !shutIn(g, c) && !onStores(g, c);

// ---- Veteran cadres ---------------------------------------------------------------------------------------------

/** A corps that could give men for a new corps' cadre, apart from the months since it last gave. */
function couldGive(g: Game, c: Corps): boolean {
  return !c.dead && c.kind !== 'fort' && !isTeam(c) && !c.vol && !c.raised && !c.fortress && c.garr !== 1 && !c.school && !c.retrain && !(c.leave !== undefined && c.leave > g.turn) && c.xp >= CADRE.minXp - 1e-9 && c.str >= CADRE.minStr - 1e-9 && draftsReach(g, c);
}

/** The months before a corps may give men again (0: it may now). */
export const cadreWait = (g: Game, c: Corps): number => (c.cadreAt === undefined ? 0 : Math.max(0, c.cadreAt + CADRE.every - g.turn));

/** The corps of this country that could give men to a new corps now, the most experienced first ('ok': only these, a staff's own choice). */
export function cadreDonors(g: Game, nat: string, ok?: (c: Corps) => boolean): Corps[] {
  return g.corps.filter((c) => c.nat === nat && couldGive(g, c) && cadreWait(g, c) === 0 && (!ok || ok(c))).sort((a, b) => b.xp - a.xp || a.id - b.id);
}

/** What raising this kind round veterans would mean: the corps that gives, what the new one forms with, what the old one loses. */
export function vetTerms(g: Game, nat: string, kind: Kind, region: number, ok?: (c: Corps) => boolean): { donor: Corps; xp: number; men: number; lost: number } | null {
  const donor = cadreDonors(g, nat, ok)[0];
  if (!donor) return null;
  const base = raisedXp(g, nat) + campXp(g, region);
  return { donor, xp: base + CADRE.share * Math.max(0, donor.xp - base), men: CADRE.str * donor.divs, lost: CADRE.xp };
}

/** Why no corps of this kind can be raised round veterans now, apart from money and a place; null when it can. */
export function whyNoVet(g: Game, nat: string, kind: Kind): string | null {
  if (!vetCadresOn(g)) return 'Veteran cadres are switched off in Options.';
  if (!mayOrder(g, nat)) return 'Only your own corps can be raised round veterans.';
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
export function orderVetCorps(g: Game, nat: string, kind: Kind, region: number, sized?: { divs: number; cost: number; months: number }, ok?: (c: Corps) => boolean): Build | null {
  if (whyNoVet(g, nat, kind) !== null) return null;
  const t = vetTerms(g, nat, kind, region, ok);
  if (!t) return null;
  const b = orderCorps(g, nat, kind, region, undefined, sized);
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
  if (!mayOrder(g, nat)) return 'Only your own orders can be rushed.';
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

/**
 * (The Pacific playtest of 24 December 2026: the Guam garrison, 750 men, read 5% and "It is at full strength.") A corps
 * at its ceiling. One whose own ceiling is well under a division's (a setup row's 'est', under unitcards.json
 * refill.small) says that it is small by design, so that its card's low figure is not read as losses nobody makes good.
 */
function fullWords(c: Corps): string {
  const top = (c.full ?? 1) * ownShare(c);
  if (c.full === undefined || top >= (REFILL.small ?? 0)) return 'It is at full strength.';
  return `It is a small ${c.town !== undefined || /garrison/i.test(c.name) ? 'garrison' : 'unit'} by design: ${Math.round(c.divs * top * MEN_PER_DIV).toLocaleString('en-US')} men is its full strength.`;
}

/** Why a corps cannot be sent replacements now; null when it can. (Already sent: the order can be taken back.) */
export function whyNoRefill(g: Game, c: Corps): string | null {
  if (!refillOn(g)) return 'Refill from the card is switched off in Options.';
  if (c.dead || !mayOrder(g, c.nat)) return 'Only your own corps can be sent replacements.';
  if (c.refill) return 'Its replacements are on their way: they reach it as the next month opens.';
  if (c.vol) return 'A volunteer legion takes its men from its own country.';
  if (!draftsReach(g, c)) return 'It is cut off: no replacements can reach it until its supply line is open again.';
  const t = refillTerms(g, c);
  if (t.men < REFILL.least * c.divs - 1e-9) return fullWords(c);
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

// ================================================================================================================
// The second three (Brian, 9 December 2026 20:49Z "yes to add", confirmed 23:02Z): Retrain a corps, Build your own
// corps, Battle traits. Each has its own switch, on in the release 2 list, with an Options row to turn it off.
//
// - Retrain a corps ('retrain'): a corps of the player's standing quiet at home, in supply, is retrained as another arm
//   (infantry as tanks, cavalry as motorised infantry). It keeps its name, its record and its men, and most of its
//   experience; it pays a share of a new corps' price and is out of the line for some months. Driven from home or cut
//   off meanwhile, the retraining is cut short and the money is lost.
// - Build your own corps ('ownCorps'): a new corps raised at the size the player picks, one division at a time, each at
//   its share of the arm's price; a corps bigger than the arm's own takes longer to form.
// - Battle traits ('battleTraits'): a corps that reaches Veteran takes one specialty (street fighting, river crossing,
//   winter fighting, rough ground), worth more strength where it applies, for as long as it stays seasoned. The
//   player picks his on the corps' card; a computer staff's veterans take theirs by where they stand. Battle rules
//   are every nation's.
//
// None moves anything while its switch is off: the fields they set (Corps retrain, trait) are never set then, and a
// corps raised at its arm's own size is ordered exactly as before.

const RETRAIN = (data as unknown as { retrain: { price: number; months: number; keep: number; kinds: Kind[]; from: Kind[] } }).retrain;
export const SIZES = (data as unknown as { sizes: { least: number; most: number; slower: number } }).sizes;
export const TRAITS = (data as unknown as { traits: { minXp: number; keep: number; gain: number; list: Record<string, { name: string; short: string; card: string; text: string }> } }).traits;
export { RETRAIN };

/** The arms in plain words, for the news and the buttons. */
export const ARM_WORDS: Record<string, string> = { inf: 'infantry', mtn: 'mountain troops', mot: 'motorised infantry', arm: 'tanks', cav: 'cavalry' };
/** The arms as a card's RETRAIN AS buttons say them. */
export const ARM_CARDS: Record<string, string> = { inf: 'INFANTRY', mtn: 'MOUNTAIN', mot: 'MOTORISED', arm: 'TANKS', cav: 'CAVALRY' };

/** 'Retrain a corps', as set. */
export const retrainOn = (g: Game): boolean => g.flags.open === 1 && g.flags.retrain === 1;
/** 'Build your own corps', as set. */
export const ownCorpsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.ownCorps === 1;
/** 'Battle traits', as set. */
export const traitsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.battleTraits === 1;

/** The Options switch. Off, no corps can be sent to retrain; one already retraining finishes. */
export function setRetrain(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.retrain = on ? 1 : 0;
  return retrainOn(g);
}
/** The Options switch. Off, every new corps is raised at its arm's own size; those already ordered form as ordered. */
export function setOwnCorps(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.ownCorps = on ? 1 : 0;
  return ownCorpsOn(g);
}
/** The Options switch. Off, no specialty counts in battle and none is taken; those taken are kept for when it is on again. */
export function setTraits(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.battleTraits = on ? 1 : 0;
  return traitsOn(g);
}

// ---- Retrain a corps --------------------------------------------------------------------------------------------

/** What retraining this corps as this arm would cost and take: a share of a new corps of that arm, for as many divisions as it has. */
export function retrainTerms(g: Game, c: Corps, to: Kind): { price: number; months: number; xp: number } | null {
  const spec = specOf(g, to);
  if (!spec || !spec.divs) return null;
  return {
    price: tenth(RETRAIN.price * corpsList(g, c.nat, to) * (c.divs / spec.divs)),
    months: Math.max(1, Math.ceil(RETRAIN.months * spec.months - 1e-9)),
    xp: Math.max(Math.min(c.xp, raisedXp(g, c.nat)), c.xp * RETRAIN.keep),
  };
}

/** The arms this corps could be retrained as, apart from money and place. */
export const retrainKinds = (c: Corps): Kind[] => (RETRAIN.from.includes(c.kind) ? RETRAIN.kinds.filter((k) => k !== c.kind) : []);

/** Why this corps cannot be retrained as this arm now; null when it can. */
export function whyNoRetrain(g: Game, c: Corps, to: Kind): string | null {
  if (!retrainOn(g)) return 'Retraining is switched off in Options.';
  if (c.dead || !mayOrder(g, c.nat)) return 'Only your own corps can be retrained.';
  if (c.retrain) return `It is retraining as ${ARM_WORDS[c.retrain.to] ?? c.retrain.to} already, until ${turnToDate(c.retrain.eta).label}.`;
  if (!RETRAIN.from.includes(c.kind) || isTeam(c) || c.kind === 'fort') return 'Only infantry, mountain, motorised, armoured and cavalry corps can be retrained.';
  if (!RETRAIN.kinds.includes(to) || to === c.kind) return `It cannot be retrained as ${ARM_WORDS[to] ?? to}.`;
  if (c.elite) return 'One of the nation\'s special formations keeps its arm.';
  if (c.vol || c.raised) return 'It answers to another country\'s army: it keeps its arm.';
  if (c.school) return 'It is at the battle schools this month.';
  if (c.leave !== undefined) return 'It is at home, out of the line, already.';
  if (c.joint !== undefined) return "It marches with an ally's army, and takes that army's orders.";
  if (c.job) return 'Its engineers have work in hand here.';
  if (c.lent || c.lending !== undefined) return 'It fights as part of a battle group: call the lent division back first.';
  if (!atHome(g, c)) return "Retraining is done at home: the corps must stand on its own country's soil.";
  if (inLine(g, c)) return 'It stands in the line, face to face with the enemy: pull it back from the front first.';
  if (c.town !== undefined) return 'A garrison keeps to its town: order it out to take the field first.';
  if (!c.supplied) return 'It is cut off from supply.';
  if (c.fought) return 'It has fought this month already. Retraining starts on a quiet month.';
  if (c.ap < c.apMax) return 'It has marched this month already. Retraining starts on a quiet month.';
  const lock = locked(g, c.nat, `corps:${to}`);
  if (lock) return `Needs the technology ${lock.name}. Open Research to begin it.`;
  const r = g.regions[c.reg];
  if (!canRaiseKind(g, c.nat, r, to)) {
    const need = needsOf(g, to), at = raiseSite(g, c.nat, to, -1);
    const there = at >= 0 && at !== c.reg ? ` March it to ${g.regions[at].name} first.` : '';
    return r && r.fac < need ? `${r.name} has ${r.fac < 1 ? 'no factory' : r.fac === 1 ? '1 factory' : `${r.fac} factories`}, and ${ARM_WORDS[to]} take ${need}.${there}` : `${ARM_WORDS[to][0].toUpperCase()}${ARM_WORDS[to].slice(1)} cannot be trained at ${r?.name ?? 'this place'}.${there}`;
  }
  const t = retrainTerms(g, c, to);
  if (!t) return `It cannot be retrained as ${ARM_WORDS[to] ?? to}.`;
  const pp = g.nations[c.nat].pp;
  if (pp < t.price) return `Retraining it costs ${money(t.price)}; the treasury has ${money(pp)}.`;
  return null;
}

/** Sends a corps to be retrained as another arm: paid now, out of the line until it is done. */
export function orderRetrain(g: Game, id: number, to: Kind): string | null {
  const c = g.corps.find((x) => x.id === id);
  if (!c) return 'There is no such corps.';
  const why = whyNoRetrain(g, c, to);
  if (why) return why;
  const t = retrainTerms(g, c, to)!;
  g.nations[c.nat].pp -= t.price;
  c.retrain = { to, eta: g.turn + t.months, paid: t.price, from: g.turn };
  c.ap = 0;
  forgetMarch(g, [c.id]);
  return null;
}

/** Calls a corps back from retraining in the month it was sent: the money comes back and it is free to march. */
export function cancelRetrain(g: Game, id: number): string | null {
  const c = g.corps.find((x) => x.id === id && !x.dead);
  if (!c?.retrain || c.nat !== g.human) return 'It is not retraining.';
  if (c.retrain.from !== g.turn) return 'Its retraining is under way: it can no longer be called back.';
  g.nations[c.nat].pp += c.retrain.paid;
  delete c.retrain;
  c.ap = c.apMax;
  return null;
}

/**
 * The month opens (game.ts, the month's drafts) for a corps that is retraining: it is done when its months are up, as
 * the new arm, with most of its experience; driven from home or cut off before then, it is cut short and keeps its
 * old arm, and the money is lost. Returns true while it is still retraining (it takes no orders this month).
 */
export function retrainMonth(g: Game, c: Corps): boolean {
  const r = c.retrain;
  if (!r) return false;
  const place = g.regions[c.reg]?.name ?? 'home';
  const to = ARM_WORDS[r.to] ?? r.to;
  if (!atHome(g, c) || !c.supplied) {
    delete c.retrain;
    if (c.nat === g.human) headline(g, 'info', `${c.name}'s retraining as ${to} was cut short: ${!atHome(g, c) ? 'it was driven from home' : 'it was cut off from supply'}. It is still ${ARM_WORDS[c.kind] ?? 'as it was'}, and ready for orders.`, c.nat, c.reg);
    return false;
  }
  if (g.turn < r.eta) return true;
  const t = retrainTerms(g, c, r.to);
  const was = c.kind;
  delete c.retrain;
  c.kind = r.to;
  if (t) c.xp = t.xp;
  noteCorps(g, c, 'retrained', c.reg, Math.max(0, RETRAINED.indexOf(r.to)));
  // (Release 2, the third three, behind their switches) Its first battle it fights the old way; its old guns stay in the depot.
  if (oldHabitsOn(g)) c.habit = { was, turn: g.turn };
  leaveGuns(g, c, was);
  if (c.nat === g.human) {
    const habit = habitMul(g, c) < 1 ? ` It fights its first battle the old way, unless a general who knows ${to} leads it.` : '';
    const guns = depotAt(g, c.nat, was, c.reg) === g.turn ? ` Its old guns wait in the depot: the next corps of ${ARM_WORDS[was] ?? 'its old arm'} raised there costs ${Math.round(HAND_DOWN.off * 100)}% less.` : '';
    headline(g, 'info', `${c.name} has finished retraining at ${place} as ${to}. It keeps its name and its record, ${grade(c.xp).toLowerCase()}, and is ready for orders.${habit}${guns}`, c.nat, c.reg);
  }
  return false;
}

// ---- Build your own corps ---------------------------------------------------------------------------------------

/** What a corps of this arm raised at this size would cost and take: its share of the arm's price, and longer if bigger. */
export function sizeTerms(g: Game, nat: string, kind: Kind, divs: number): { divs: number; cost: number; months: number } | null {
  const spec = specOf(g, kind);
  if (!spec || !spec.divs) return null;
  return {
    divs,
    cost: tenth(corpsCost(g, nat, kind) * (divs / spec.divs)),
    // (Release 2, quickbuild.ts: with Quick building a bigger corps takes no longer; its price is the difference.)
    months: quick(g) ? spec.months : spec.months + Math.max(0, divs - spec.divs) * SIZES.slower,
  };
}

/**
 * Why a corps of this arm cannot be raised at this size, apart from what any new corps needs; null when it can. (Named,
 * the place it would be raised: old guns in its depot take their share off the price, as orderCorps does.)
 */
export function whyNoSize(g: Game, nat: string, kind: Kind, divs: number, region = -1): string | null {
  if (!ownCorpsOn(g)) return 'Building your own corps is switched off in Options.';
  // (Also while his staff runs the building desk: he may order the arm's own size then, and a small country's treasury
  // seldom covers that. Hungary with 3,249 in hand read "The treasury cannot cover it" on a division at 1,600.)
  if (nat !== g.human || !budgeted(g) || !g.nations[nat]?.alive) return 'Only your own corps can be built to size.';
  if (isTeam({ kind }) || kind === 'fort') return 'A support team is one brigade.';
  if (!specOf(g, kind)) return 'That arm cannot be raised.';
  if (!Number.isInteger(divs) || divs < SIZES.least || divs > SIZES.most) return `A corps has ${SIZES.least} to ${SIZES.most} divisions.`;
  const full = whyNoPlace(g, nat, kind, divs, region);
  if (full) return full;
  const t = sizeTerms(g, nat, kind, divs)!;
  const cost = handDownPrice(g, nat, kind, region, t.cost);
  if (g.nations[nat].pp < cost) return `A corps of ${divs} division${divs === 1 ? '' : 's'} costs ${money(cost)}; the treasury has ${money(g.nations[nat].pp)}.`;
  if (menLeft(g, nat) < divs - 1e-9) return `The reserve of men cannot fill ${divs} division${divs === 1 ? '' : 's'}.`;
  // (China arms its new corps from a store of rifles: rifles.ts. The order was refused for want of them without a word.)
  return noRifles(g, nat, divs, kind);
}

/** Orders a corps of this arm at the size the player picked (economy.ts orderCorps, with its own price and months). */
export function orderSizedCorps(g: Game, nat: string, kind: Kind, region: number, divs: number): Build | null {
  const spec = specOf(g, kind);
  if (!spec) return null;
  if (divs === spec.divs) return orderCorps(g, nat, kind, region);
  if (whyNoSize(g, nat, kind, divs, region) !== null) return null;
  return orderCorps(g, nat, kind, region, undefined, sizeTerms(g, nat, kind, divs)!);
}

/** A corps raised round veterans at the size the player picked: the veterans' order, with the corps' own price and months. */
export function orderVetSized(g: Game, nat: string, kind: Kind, region: number, divs: number): Build | null {
  const spec = specOf(g, kind);
  if (!spec) return null;
  if (divs === spec.divs) return orderVetCorps(g, nat, kind, region);
  if (whyNoSize(g, nat, kind, divs, region) !== null) return null;
  return orderVetCorps(g, nat, kind, region, sizeTerms(g, nat, kind, divs)!);
}

// ---- Battle traits ----------------------------------------------------------------------------------------------

/** The specialties, in the order the card shows them. */
export const TRAIT_KEYS = Object.keys(TRAITS.list);

/** The specialty a corps fights with now: none with the switch off, or once its experience has fallen too low. */
export const traitOf = (g: Game, c: Corps): string | null => (traitsOn(g) && c.trait && c.xp >= TRAITS.keep - 1e-9 ? c.trait.k : null);

/** True where a corps may take a specialty: a fighting corps, Veteran or better. */
const canTake = (c: Corps): boolean => !c.dead && c.kind !== 'fort' && !isTeam(c) && c.xp >= TRAITS.minXp - 1e-9;

/** True for the ground a 'rough ground' specialty fights on. */
const ROUGH = new Set(['forest', 'hills', 'mountain', 'marsh']);
/** The eastern winter on this ground this month, whatever the kit (the ground is frozen). */
const wintry = (g: Game, r: Region): boolean => weather(g).winter && EASTERN.deepOwners.includes(r.owner);

/** Why this corps cannot take this specialty now; null when it can. (A choice made this month can be changed.) */
export function whyNoTrait(g: Game, c: Corps, k: string): string | null {
  if (!traitsOn(g)) return 'Battle traits are switched off in Options.';
  if (c.dead || !mine(g, c.nat)) return 'Only your own corps take a specialty from you.';
  if (!TRAITS.list[k]) return 'There is no such specialty.';
  if (c.kind === 'fort' || isTeam(c)) return 'Only a fighting corps takes a specialty.';
  if (c.trait && c.trait.turn !== g.turn) return `It is ${TRAITS.list[c.trait.k]?.short.toLowerCase() ?? 'a specialist'} already: a corps learns one trade.`;
  if (c.trait?.k === k) return `It has taken ${TRAITS.list[k].name.toLowerCase()} already.`;
  if (c.xp < TRAITS.minXp - 1e-9) return `It takes a specialty once it is ${grade(TRAITS.minXp).toLowerCase()}: it is ${grade(c.xp).toLowerCase()}.`;
  return null;
}

/** The player gives a veteran corps its specialty (or changes the one he gave it this month). */
export function orderTrait(g: Game, id: number, k: string): string | null {
  const c = g.corps.find((x) => x.id === id);
  if (!c) return 'There is no such corps.';
  const why = whyNoTrait(g, c, k);
  if (why) return why;
  c.trait = { k, turn: g.turn };
  noteCorps(g, c, 'trait', c.reg, Math.max(0, TRAIT_KEYS.indexOf(k)));
  return null;
}

/** The specialty a computer staff's veteran picks, by the ground it stands on: frozen, rough, by a river, or else the towns. */
function pickFor(g: Game, c: Corps): string {
  const r = g.regions[c.reg];
  if (r && EASTERN.deepOwners.includes(r.owner)) return 'winter';
  if (r && ROUGH.has(r.terrain)) return 'rough';
  if (r && r.nb.some((j) => riverBetween(g, r.id, j))) return 'river';
  return 'street';
}

/**
 * The month opens (game.ts, the month's drafts), for every corps: a specialty kept while the corps stays seasoned is
 * lost once green drafts have thinned it too far; a computer staff's corps that has become a veteran takes one; the
 * player hears when one of his has become a veteran ('before', its experience before the month's drafts). Nothing
 * with the switch off.
 */
export function traitMonth(g: Game, c: Corps, before: number): void {
  if (!traitsOn(g) || c.dead) return;
  if (c.trait && c.xp < TRAITS.keep - 1e-9) {
    const was = TRAITS.list[c.trait.k]?.name.toLowerCase() ?? 'its specialty';
    delete c.trait;
    if (c.nat === g.human) headline(g, 'info', `${c.name} has lost its ${was}: too few of its old hands are left.`, c.nat, c.reg);
    return;
  }
  if (c.trait || !canTake(c)) return;
  if (c.nat !== g.human) {
    const k = pickFor(g, c);
    c.trait = { k, turn: g.turn };
    noteCorps(g, c, 'trait', c.reg, Math.max(0, TRAIT_KEYS.indexOf(k)));
  } else if (before < TRAITS.minXp - 1e-9 && mine(g, c.nat)) {
    headline(g, 'info', `${c.name} is ${grade(c.xp).toLowerCase()} now and can learn a battle specialty: pick one on its card.`, c.nat, c.reg);
  }
}

/** What its specialty is worth to a corps attacking this place ('town': storming the town itself; 'river': over a river). */
export function traitAttackMul(g: Game, c: Corps, target: Region, town: boolean, river: boolean): number {
  const k = traitOf(g, c);
  if (!k) return 1;
  const fits = k === 'street' ? town || target.terrain === 'urban'
    : k === 'river' ? river
      : k === 'winter' ? wintry(g, target)
        : k === 'rough' ? !town && ROUGH.has(target.terrain) : false;
  return fits ? 1 + TRAITS.gain : 1;
}

/** What its specialty is worth to a corps holding this place ('town': inside its walls). River crossers gain nothing holding. */
export function traitDefenceMul(g: Game, d: Corps, target: Region, town: boolean): number {
  const k = traitOf(g, d);
  if (!k) return 1;
  const fits = k === 'street' ? town || target.terrain === 'urban'
    : k === 'winter' ? wintry(g, target)
      : k === 'rough' ? !town && ROUGH.has(target.terrain) : false;
  return fits ? 1 + TRAITS.gain : 1;
}

/** The corps of these whose specialty told in this fight, by name and specialty, for the battle's ticket. */
export function traitNamesOf(g: Game, cs: Corps[], mul: (c: Corps) => number): string[] {
  return cs.filter((c) => mul(c) > 1).map((c) => `${c.name} (${TRAITS.list[traitOf(g, c)!]?.short.toLowerCase() ?? 'specialists'})`);
}

// ---- The third three (release 2) --------------------------------------------------------------------------------
// (Brian, 10 December 2026 13:26Z, "yes to all": each on in the release 2 list, with an Options row to turn it off.)
//
// - Old habits ('oldHabits'): a corps that has just finished retraining fights its first battle the old way, a little
//   weaker attacking and holding, unless its general knows its new arm (a leader of fast troops for tanks and lorried
//   infantry; any general for men on foot). One battle, or some months, and it has learned.
// - Hand-me-down guns ('handDown'): a retrained corps leaves its old arm's guns in the depot where it retrained; the next
//   corps of that arm the player raises there within the year costs less.
// - Battle groups ('battleGroups'): one of the player's corps lends one division to a corps of the other arm in the same
//   province, tanks to men on foot or men on foot to tanks. The division counts with the battle group's combined arms
//   and fights, bleeds and is filled up with it, until it is called back where both stand; if its own corps is lost it
//   stays with the battle group for good, and if the battle group is lost it goes home to its own corps where that
//   stands beside it. Battle rules are every nation's; only the player gives these orders.
//
// None moves anything while its switch is off: the fields they set (Corps habit, lent, lending; Build handDown; the
// depots' flags 'hd:...') are never set then.

export const HABITS = (data as unknown as { habits: { mul: number; months: number } }).habits;
export const HAND_DOWN = (data as unknown as { handDown: { off: number; months: number } }).handDown;
export const GROUPS = (data as unknown as { groups: { keep: number; arms: Kind[]; foot: Kind[] } }).groups;

/** 'Old habits', as set. */
export const oldHabitsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.oldHabits === 1;
/** 'Hand-me-down guns', as set. */
export const handDownOn = (g: Game): boolean => g.flags.open === 1 && g.flags.handDown === 1;
/** 'Battle groups', as set. */
export const battleGroupsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.battleGroups === 1;

/** The Options switch. Off, no corps fights the old way; those that would have keep the habit for when it is on again. */
export function setOldHabits(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.oldHabits = on ? 1 : 0;
  return oldHabitsOn(g);
}
/** The Options switch. Off, the old guns are not used and no more are left; those in the depots stay for when it is on again. */
export function setHandDown(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  g.flags.handDown = on ? 1 : 0;
  return handDownOn(g);
}
/** The Options switch. Off, every lent division goes back to its own corps at once, wherever the two stand. */
export function setBattleGroups(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (!on) for (const c of [...g.corps]) if (c.lent) endGroup(g, c, false);
  g.flags.battleGroups = on ? 1 : 0;
  return battleGroupsOn(g);
}

// ---- Old habits -------------------------------------------------------------------------------------------------

/** The men of each arm, for the battle's ticket ("tank crews new to infantry"). */
const MEN_WORDS: Record<string, string> = { inf: 'infantrymen', mtn: 'mountain men', mot: 'lorried infantry', arm: 'tank crews', cav: 'cavalrymen' };

/** True where this corps' general knows its arm: a leader of fast troops for tanks and lorried infantry; any general for men on foot. */
export function knowsArm(g: Game, c: Corps): boolean {
  const gen = generalOf(g, c);
  if (!gen) return false;
  if (!KIND[c.kind].mobile) return true;
  return gen.rec.fast > 0 || gen.traits.some((t) => COMMAND.traits[t]?.mobile);
}

/** What its old habits cost a newly retrained corps in battle: exactly 1 once it has learned, under a general who knows its arm, or with the switch off. */
export const habitMul = (g: Game, c: Corps): number => (c.habit && oldHabitsOn(g) && !knowsArm(g, c) ? HABITS.mul : 1);

/** The corps of these that fought the old way in this fight, by name and what they were, for the battle's ticket. */
export const habitNamesOf = (g: Game, cs: Corps[]): string[] =>
  cs.filter((c) => habitMul(g, c) < 1).map((c) => `${c.name} (${MEN_WORDS[c.habit!.was] ?? 'old hands'} new to ${ARM_WORDS[c.kind] ?? 'the arm'})`);

/**
 * The month opens (game.ts, the month's drafts, before retraining): a corps that fought in the month gone, or has had
 * its months, has learned its new arm. (Its first fight is the one it fought the old way.)
 */
export function habitMonth(g: Game, c: Corps): void {
  if (!c.habit) return;
  if (!c.fought && g.turn - c.habit.turn < HABITS.months) return;
  const fought = c.fought;
  delete c.habit;
  if (fought && c.nat === g.human && oldHabitsOn(g)) headline(g, 'info', `${c.name} has its first battle as ${ARM_WORDS[c.kind] ?? 'its new arm'} behind it: the old habits are gone.`, c.nat, c.reg);
}

// ---- Hand-me-down guns ------------------------------------------------------------------------------------------

const depotKey = (nat: string, region: number, kind: string): string => `hd:${nat}:${region}:${kind}`;

/** The month a retrained corps left this arm's guns in the depot here, while they wait there still (and the switch is on); null where none do. */
export function depotAt(g: Game, nat: string, kind: string, region: number): number | null {
  if (!handDownOn(g) || region < 0) return null;
  const t = g.flags[depotKey(nat, region, kind)];
  const r = g.regions[region];
  if (t === undefined || !r || r.ctrl !== nat || g.turn - t >= HAND_DOWN.months) return null;
  return t;
}

/** What a new corps of this arm raised here costs, with the old guns in the depot taken off: the price as it was where there are none. */
export const handDownPrice = (g: Game, nat: string, kind: string, region: number, cost: number): number =>
  (cost > 0 && depotAt(g, nat, kind, region) !== null ? tenth(cost * (1 - HAND_DOWN.off)) : cost);

/** A corps was ordered on the old guns (economy.ts orderCorps): they go with it, out of the depot. */
export function handDownTaken(g: Game, nat: string, b: Build): void {
  const t = depotAt(g, nat, b.kind ?? '', b.region);
  if (t === null) return;
  b.handDown = t;
  delete g.flags[depotKey(nat, b.region, b.kind ?? '')];
}

/** An order raised on the old guns was taken back in the month it was given (economy.ts cancelBuild): they go back to the depot. */
export function handDownCancelled(g: Game, nat: string, b: Build): void {
  if (b.handDown === undefined) return;
  g.flags[depotKey(nat, b.region, b.kind ?? '')] = b.handDown;
}

/** A corps has finished retraining (retrainMonth): it leaves its old arm's guns in the depot where it stands. */
function leaveGuns(g: Game, c: Corps, was: Kind): void {
  if (!handDownOn(g) || c.nat !== g.human) return;
  g.flags[depotKey(c.nat, c.reg, was)] = g.turn;
}

// ---- Battle groups ----------------------------------------------------------------------------------------------

const TANKS = new Set<Kind>(GROUPS.arms), FOOT_ARMS = new Set<Kind>(GROUPS.foot);
/** True where these two arms make a battle group: tanks with men on foot. */
const pairs = (a: Kind, b: Kind): boolean => (TANKS.has(a) && FOOT_ARMS.has(b)) || (FOOT_ARMS.has(a) && TANKS.has(b));
/** A division of each arm, as the news and the ticket say it. */
export const DIV_WORDS: Record<string, string> = { inf: 'infantry', mtn: 'mountain', mot: 'motorised', arm: 'tank', cav: 'cavalry' };

/** Why this corps cannot be part of a battle group now, apart from the other corps; null where it can. */
function whyNotGrouped(g: Game, c: Corps): string | null {
  if (c.dead || !mayOrder(g, c.nat)) return 'Only your own corps make battle groups.';
  if (!TANKS.has(c.kind) && !FOOT_ARMS.has(c.kind)) return 'A battle group is tanks with men on foot.';
  if (c.retrain) return 'It is retraining.';
  if (c.school) return 'It is at the battle schools this month.';
  if (c.leave !== undefined) return 'It is at home, out of the line.';
  if (c.town !== undefined) return 'A garrison keeps to its town: order it out to take the field first.';
  if (c.joint !== undefined) return "It marches with an ally's army, and takes that army's orders.";
  if (c.vol || c.raised) return "It answers to another country's army.";
  return null;
}

/** Why this corps cannot lend one of its divisions to that one now (or to any, with none named); null where it can. */
export function whyNoLend(g: Game, c: Corps, to?: Corps): string | null {
  if (!battleGroupsOn(g)) return 'Battle groups are switched off in Options.';
  const own = whyNotGrouped(g, c);
  if (own) return own;
  if (c.lending !== undefined) return `It has lent a division to ${g.corps.find((x) => x.id === c.lending)?.name ?? 'another corps'} already.`;
  if (c.lent) return 'It has a division of another arm with it already.';
  if (c.divs < GROUPS.keep + 1) return 'It has only one division: none to spare.';
  if (!to) return null;
  if (to.id === c.id) return 'A corps cannot lend to itself.';
  const theirs = whyNotGrouped(g, to);
  if (theirs) return `${to.name}: ${theirs[0].toLowerCase()}${theirs.slice(1)}`;
  if (!pairs(c.kind, to.kind)) return 'A battle group is tanks with men on foot: these two are not.';
  if (to.reg !== c.reg) return 'The two corps must stand in the same province.';
  if (to.lent) return `${to.name} has a division of another arm with it already.`;
  if (to.lending !== undefined) return `${to.name} has lent one of its own divisions.`;
  return null;
}

/** The corps this one could lend a division to now: the player's own, of the other arm, beside it. */
export const lendTargets = (g: Game, c: Corps): Corps[] =>
  (whyNoLend(g, c) ? [] : g.regions[c.reg]?.units.filter((x) => x !== c && whyNoLend(g, c, x) === null) ?? []);

/** One of the player's corps lends a division to a corps of the other arm beside it: the two fight as a battle group. */
export function orderLend(g: Game, id: number, toId: number): string | null {
  const c = g.corps.find((x) => x.id === id && !x.dead), to = g.corps.find((x) => x.id === toId && !x.dead);
  if (!c || !to) return 'There is no such corps.';
  const why = whyNoLend(g, c, to);
  if (why) return why;
  // (The division that goes is the corps' last by number: it takes its place again when it comes back.)
  const name = divisionsOf(g, c)[c.divs - 1]?.name ?? `${DIV_WORDS[c.kind] ?? 'lent'} division`;
  c.divs -= 1;
  c.lending = to.id;
  to.lent = { from: c.id, kind: c.kind, rel: c.str / Math.max(0.05, to.str), xp: c.xp, turn: g.turn, name };
  noteCorps(g, c, 'lentdiv', c.reg, to.id);
  noteCorps(g, to, 'gotdiv', to.reg, c.id);
  return null;
}

/**
 * (Release 2, staffcards.ts) A lend as a staff weighs it before it gives the order: the two corps set as orderLend sets
 * them, with no word in either's record, so the battle card can be read with the battle group formed. Returns what
 * takes it back exactly (nothing but these fields is touched), or null where the order could not be given.
 */
export function lendOnTrial(g: Game, c: Corps, to: Corps): (() => void) | null {
  if (whyNoLend(g, c, to) !== null) return null;
  c.divs -= 1;
  c.lending = to.id;
  to.lent = { from: c.id, kind: c.kind, rel: c.str / Math.max(0.05, to.str), xp: c.xp, turn: g.turn, name: '' };
  return () => { c.divs += 1; delete c.lending; delete to.lent; };
}

/** The lent division's strength now: it shares its battle group's losses and drafts. */
const lentStr = (c: Corps): number => (c.lent ? Math.min(1, Math.max(0, c.lent.rel * c.str)) : 0);

/** Takes a division of this strength and experience into a corps, as one of its own. */
function takeIn(c: Corps, str: number, xp: number): void {
  c.str = (c.str * c.divs + str) / (c.divs + 1);
  c.xp = (c.xp * c.divs + xp) / (c.divs + 1);
  c.divs += 1;
}

/**
 * Ends the battle group this corps is part of. Called back ('gone' false): the lent division goes home to its own
 * corps. Lost ('gone' true, game.ts removeCorps): a division it had lent stays with its battle group for good, and one
 * lent to it goes home to its own corps where that stands beside it, if enough of it is left, and is lost otherwise.
 */
export function endGroup(g: Game, c: Corps, gone: boolean): void {
  if (c.lending !== undefined) {
    const to = g.corps.find((x) => x.id === c.lending && x !== c && !x.dead);
    delete c.lending;
    if (to?.lent && to.lent.from === c.id) {
      const str = lentStr(to), xp = to.lent.xp;
      delete to.lent;
      if (gone) takeIn(to, str, xp); else takeIn(c, str, xp);
    }
  }
  if (c.lent) {
    const from = g.corps.find((x) => x.id === c.lent!.from && x !== c && !x.dead);
    const str = lentStr(c), xp = c.lent.xp;
    delete c.lent;
    if (from && from.lending === c.id) {
      delete from.lending;
      if (!gone || (from.reg === c.reg && str >= 0.1)) takeIn(from, str, xp);
    }
  }
}

/** The two halves of the battle group this corps is part of: the corps that lent the division and the one it fights with. */
export function groupOf(g: Game, c: Corps): { from: Corps; to: Corps } | null {
  const to = c.lending !== undefined ? g.corps.find((x) => x.id === c.lending && !x.dead) : c.lent ? c : undefined;
  const from = c.lent ? g.corps.find((x) => x.id === c.lent!.from && !x.dead) : c.lending !== undefined ? c : undefined;
  return to?.lent && from && from.lending === to.id && to.lent.from === from.id ? { from, to } : null;
}

/** Why the division lent in this corps' battle group cannot be called back now; null where it can. */
export function whyNoCallBack(g: Game, c: Corps): string | null {
  const pair = c.nat === g.human ? groupOf(g, c) : null;
  if (!pair) return 'It is not part of a battle group.';
  const { from, to } = pair;
  if (from.reg !== to.reg) return `The division comes back where both stand: ${from.name} is ${g.regions[from.reg] ? inOrAt(g.regions[from.reg]) : 'at another place'}.`;
  return null;
}

/** Calls a lent division back to its own corps (either corps may be named): where both stand. */
export function orderCallBack(g: Game, id: number): string | null {
  const c = g.corps.find((x) => x.id === id && !x.dead);
  if (!c) return 'There is no such corps.';
  const why = whyNoCallBack(g, c);
  if (why) return why;
  endGroup(g, groupOf(g, c)!.to, false);
  return null;
}

/** A battle group as its corps' card says it: the division with it, or the division it has lent; '' for neither. */
/**
 * (Battle groups; the Mac's pictures of 11 December 2026: while the 23rd Panzer Division was lent, Berlin's army read
 * 120,000 men and 8 divisions and its flag 120k, though the division had not left Berlin.) The division a corps has
 * been lent, as a card of its own for the corps' row of divisions, so the army counts it where it stands: its name, its
 * arm, its strength and its men, its experience. Null where none is lent, or with the switch off.
 */
export function lentCard(g: Game, c: Corps): DivisionCard | null {
  const lent = lentDiv(g, c);
  if (!lent || !c.lent) return null;
  const xp = Math.min(1, Math.max(0, c.lent.xp));
  return {
    slot: c.divs, no: 0, name: c.lent.name, short: c.lent.name.replace(/ Division$/, ''), kind: lent.kind, nat: c.nat,
    str: lent.w, men: Math.round(lent.w * MEN_PER_DIV), xp, grade: grade(xp), stripes: stripesOf(xp), hardened: xp >= DIVISIONS.hardened,
  };
}

export function groupLine(g: Game, c: Corps): string {
  const pair = groupOf(g, c);
  if (!pair || !c.lent && c.lending === undefined) return '';
  return c.lent ? `Battle group: the ${pair.to.lent!.name} of ${pair.from.name} fights with it.` : `Lent the ${pair.to.lent!.name} to ${pair.to.name}, as a battle group.`;
}

/** The month opens (game.ts, the month's drafts): a battle group whose other half has gone without word (at sea, struck off) ends. */
export function groupMonth(g: Game, c: Corps): void {
  if (c.lent && !g.corps.some((x) => x.id === c.lent!.from && !x.dead && x.lending === c.id)) delete c.lent;
  if (c.lending !== undefined && !g.corps.some((x) => x.id === c.lending && !x.dead && x.lent?.from === c.id)) delete c.lending;
}

/**
 * What its lent division adds to a battle group in this fight, as a share of the corps' own weight there: the
 * division's strength, training and kit against the corps' own, and what each arm is worth on this ground beside these
 * arms ('arm', for one division of an arm). 0 where it has none, or with the switch off.
 */
export function lentShare(g: Game, c: Corps, arm: (k: Kind) => number): number {
  const ld = lentDiv(g, c);
  if (!ld || !c.lent) return 0;
  const kit = (k: Kind): number => techMul(g, c.nat, k === 'arm' || k === 'mot' ? 'armour' : 'infantry');
  const own = c.divs * c.str * (0.85 + 0.4 * c.xp) * kit(c.kind) * arm(c.kind);
  if (own <= 1e-9) return 0;
  return (ld.w * (0.85 + 0.4 * c.lent.xp) * kit(ld.kind) * arm(ld.kind)) / own;
}

/** The battle groups of these that fought in this fight, by name and the division with them, for the battle's ticket. */
export const groupNamesOf = (g: Game, cs: Corps[]): string[] =>
  cs.filter((c) => lentDiv(g, c)).map((c) => {
    const word = DIV_WORDS[c.lent!.kind] ?? 'lent';
    return `${c.name} with ${/^[aeiou]/.test(word) ? 'an' : 'a'} ${word} division of ${g.corps.find((x) => x.id === c.lent!.from)?.name ?? 'another corps'}`;
  });
