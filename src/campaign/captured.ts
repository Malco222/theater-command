// Captured orders (release 2, behind g.flags.captured, off as shipped; Brian, 23 December 2026 02:52Z, "keep going" on
// the idea as it was put to him: "overrun an enemy headquarters and for one month see his real plan as arrows on the
// map; he can capture yours the same way; the computer honestly uses only what it captured, same fog").
//
// The headquarters is a general's: commanders.ts already takes a general prisoner, or kills him, as his corps is
// destroyed in battle. With this rule on his orders go to the country that beat him, by the same roll (no new die is
// thrown, so the war's own dice fall as they did). What orders hold, for their captor and nobody else, until the end
// of the month after:
//   - The armies they name: the loser's side's provinces within 'reach' provinces of the place are seen as if a man of the
//     captor's stood in each (intel.ts sightOf), by the player and by a computer staff alike, and the corps standing
//     in them that day are identified (intel.ts identify: an attack on them is weighed on true odds, not a band).
//     A staff's whole picture is built on that sight and those reports (staffknows.ts), so it uses what it captured
//     and nothing more.
//   - Which of those armies are no armies: a dummy army in one of those provinces is seen through (the player's by a
//     staff: staffchecks.ts; a staff's by the player: spyreport.ts).
//   - The plan, where the loser is a computer staff and the captor the player: the orders that staff last gave its
//     army (staff.ts, the month's plan phase; ai.ts notes them here as they go out, this month's if its month came
//     before the battle, else last month's), which the player's map draws as arrows and his news says in a sentence.
//     A player keeps no staff's orders, so a staff that takes his gets the first two only. Orders are a copy: the
//     staff may change its plan next month, and the copy does not follow.
//
// No plan is ever worked out for a reader: a staff's plan is decided once, in its own month, and deciding it leaves
// marks (staff.ts keeps its choices in flags), so the note is taken there and only read here. Nothing here is read
// with the switch off, and nothing is written.

import { aAn } from './articles';
import data from '../../data/campaign/captured.json';
import { turnToDate } from '../core/ticket';
import { allied, atWar, headline, theWords } from './game';
import { identify } from './intel';
import { fieldCtrl } from './siege';
import { foundOut } from './spyreport';
import { staffReadOrders } from './staffchecks';
import { enemyDummies, enemyDummiesLive } from './staffdummy';
import { inOrAt } from './towns';
import type { BattleReport, Corps, Game, General, OrdersPlan, OrdersTaken, PlanPhase, Region } from './types';

export const CAPTURED = data as unknown as { months: number; reach: number; arrows: number };

// ---- The switch -------------------------------------------------------------------------------------------

/** Captured orders are in play in this campaign. */
export const capturedOn = (g: Game): boolean => g.flags.open === 1 && g.flags.captured === 1;

/** The Options switch. Off, every set of orders in anybody's hands is forgotten. */
export function setCaptured(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.captured = 1;
  else { delete g.flags.captured; delete g.intel.taken; delete g.intel.issued; }
  return capturedOn(g) === on;
}

/** For measuring (tools/general, the tests): told of each set of orders taken. Null in play. */
export const ordersWatch: { tell: ((e: { by: string; from: string; at: number; seen: number[]; dummies: number }) => void) | null } = { tell: null };

// ---- Taking them ------------------------------------------------------------------------------------------

/** The orders a nation holds that still tell it anything. */
export function ordersHeld(g: Game, nat: string | null): OrdersTaken[] {
  if (nat === null || !capturedOn(g)) return [];
  return (g.intel.taken?.[nat] ?? []).filter((o) => g.turn <= o.until && g.nations[o.from]?.alive);
}

/**
 * The provinces a set of orders names the armies of: the loser's side's ground within 'reach' provinces of the place
 * by land, whoever holds the ground between (a corps destroyed in a pocket still carried the orders of the army
 * outside it).
 */
function named(g: Game, from: string, at: number): number[] {
  const ours = (r: Region): boolean => allied(g, from, fieldCtrl(g, r)) || allied(g, from, r.ctrl);
  const seen = new Set<number>([at]);
  const out: number[] = ours(g.regions[at]) ? [at] : [];
  let ring = [at];
  for (let d = 1; d <= CAPTURED.reach && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) {
      if (seen.has(j)) continue;
      seen.add(j);
      next.push(j);
      if (ours(g.regions[j])) out.push(j);
    }
    ring = next;
  }
  return out.sort((a, b) => a - b);
}

/**
 * A computer staff has given its army the month's orders (ai.ts, as its month opens): they are noted, places by id,
 * for whoever takes one of its generals this month or next. A country with no orders worth the name (at peace with
 * everyone, on the defensive, keeping nothing back) has no note. Nothing with the switch off.
 */
export function ordersIssued(g: Game, nat: string, ph: PlanPhase | null): void {
  if (!capturedOn(g) || nat === g.human) return;
  const plan = ph ? planFrom(g, nat, ph) : null;
  const idle = !plan || (plan.posture === 'defend' && !g.nations[nat]?.atWar.length && !plan.hold.length && !plan.declare.length && !plan.landings.length && !plan.fast.length);
  if (idle) { if (g.intel.issued) { delete g.intel.issued[nat]; if (!Object.keys(g.intel.issued).length) delete g.intel.issued; } return; }
  (g.intel.issued ??= {})[nat] = plan;
}

/** The orders a staff last gave its army, where it gave them this month or last. Null where it has none that fresh. */
export function planOf(g: Game, nat: string): OrdersPlan | null {
  const p = capturedOn(g) ? g.intel.issued?.[nat] : undefined;
  return p && g.turn - p.issued <= 1 && g.turn >= p.issued ? p : null;
}

/** A staff's month's orders copied with places by id. */
function planFrom(g: Game, nat: string, ph: PlanPhase): OrdersPlan {
  const ids = (names?: string[]): number[] => (names ?? []).map((nm) => g.byName[nm]?.id).filter((id): id is number => id !== undefined);
  // (The coast watch is a standing order of every month, a corps a harbour: not what a general's orders are read for.)
  const hold = Object.entries(ph.staging ?? {}).filter(([nm]) => !ph.watch?.includes(nm) && g.byName[nm])
    .map(([nm, corps]) => ({ at: g.byName[nm].id, corps })).sort((a, b) => b.corps - a.corps || a.at - b.at);
  // A landing: from where the corps it names stands, to the first shore on its list the enemy still holds.
  const landings: { from: number; to: number }[] = [];
  for (const l of ph.landings ?? []) {
    const c = g.regions.flatMap((r) => r.units).find((u) => u.nat === nat && !u.dead && u.name === l.corps);
    const to = ids(l.to).find((id) => !allied(g, nat, fieldCtrl(g, g.regions[id])));
    if (c && to !== undefined && !landings.some((x) => x.to === to)) landings.push({ from: c.reg, to });
  }
  const effort = ph.effort !== undefined;
  return {
    issued: g.turn, posture: ph.posture, name: ph.name ?? '', enemies: [...(ph.enemies ?? [])],
    targets: ids(ph.targets), main: ids(ph.main), axis: ids(ph.axis), gather: ids(ph.assembly),
    fast: ids([...(ph.armour ?? []), ...Object.keys(ph.concentrate ?? {})]), hold,
    declare: [...(ph.declare ?? [])], landings, abandon: ids(ph.abandon),
    ...(ph.quiet ? { quiet: true } : {}),
    ...(ph.massing ? { massing: true } : {}),
    ...(effort ? { strike: ph.massing ? g.turn + 1 : g.turn, last: ph.to } : {}),
  };
}

/** A copy that no later month writes on. (The 3D game's engine is the language alone, JavaScriptCore: it has no structuredClone.) */
const copied = (p: OrdersPlan | null): OrdersPlan | null => JSON.parse(JSON.stringify(p));

/**
 * A general has gone into the bag, or been killed, as his corps was destroyed (commanders.ts hazard): his orders go to
 * the country that beat him, where the two are at war. Nothing with the switch off.
 */
export function ordersTaken(g: Game, gen: General, c: Corps, rep: BattleReport, by: string): void {
  if (!capturedOn(g) || !g.nations[by]?.alive || !g.nations[c.nat]?.alive || by === c.nat || !atWar(g, by, c.nat)) return;
  const at = rep.region, r = g.regions[at];
  if (!r) return;
  const me = g.human, mine = by === me, his = c.nat === me;
  // (Two generals lost in one battle carried the same papers: one set of orders a place, a loser and a month.)
  const had = (g.intel.taken?.[by] ?? []).filter((x) => x.from === c.nat && x.turn === g.turn);
  if (had.some((x) => x.at === at)) return;
  const o: OrdersTaken = {
    from: c.nat, at, turn: g.turn, until: g.turn + CAPTURED.months, general: gen.name, corps: c.name,
    seen: named(g, c.nat, at), plan: mine && !his ? copied(planOf(g, c.nat)) : null,
  };
  const book = (g.intel.taken ??= {});
  // (Orders past their use are dropped as new ones come: nothing else reads them by then.)
  book[by] = [...(book[by] ?? []).filter((x) => g.turn <= x.until), o];
  for (const k of Object.keys(book)) if (k !== by) { book[k] = book[k].filter((x) => g.turn <= x.until); if (!book[k].length) delete book[k]; }
  // The corps the orders name are known to their captor from that day, as corps an agent had counted would be (the
  // player's reports, and a staff's own: intel.ts identify).
  identify(g, o.seen.flatMap((id) => g.regions[id].units.filter((u) => !u.dead && allied(g, u.nat, c.nat))), by, 'agent');
  const until = turnToDate(o.until).label, adj = g.nations[c.nat].adj, around = r.name;
  let dummies = 0;
  if (mine) {
    // His forward posts' dummy armies in the provinces the orders name: the orders list what stands there, and they are not on it.
    if (enemyDummiesLive(g)) for (const x of enemyDummies(g, c.nat)) if (!x.out && o.seen.includes(x.reg)) {
      foundOut(g, x, 'orders', `The orders taken with ${gen.name} name every ${adj} corps round ${around}, and the army your forward posts reported ${inOrAt(g.regions[x.reg])} is not among them: ${aAn(adj)} ${adj} dummy army.`);
      dummies++;
    }
    // (A second set from the same army in the same month is the same orders: they are said once.)
    // (His own result card says so at once: ordersWonLine below. Written only where the captor is the player.)
    rep.orders = gen.name;
    const plan = !o.plan ? '' : had.some((x) => x.plan) ? ` They are the orders taken ${inOrAt(g.regions[had.find((x) => x.plan)!.at])}.` : ` ${planWords(g, o.from, o.plan)}`;
    headline(g, 'event', `${gen.name}'s orders were taken with him ${inOrAt(r)}. Until the end of ${until} your map shows the ${adj} army round ${around} as it stands, three provinces deep.${plan}`, c.nat, at, { arm: 'land', head: `Orders captured ${inOrAt(r)}` });
  } else if (his) {
    dummies = staffReadOrders(g, by, o.seen);
    const who = g.nations[by].adj;
    headline(g, 'event', `${gen.name}'s orders were lost with ${c.name} ${inOrAt(r)}. Until the end of ${until} the ${who} staff knows where your armies round ${around} stand, three provinces deep${dummies ? ', and which of them were dummies' : ''}.`, c.nat, at, { arm: 'land', head: `Your orders are captured ${inOrAt(r)}` });
  }
  ordersWatch.tell?.({ by, from: c.nat, at, seen: o.seen, dummies });
}

// ---- What they say ----------------------------------------------------------------------------------------

const list = (names: string[]): string => (names.length <= 1 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`);
const places = (g: Game, ids: number[], most = 3): string => list(ids.slice(0, most).map((id) => g.regions[id].name));

const NUM = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const corpsN = (n: number): string => `${NUM[n] ?? n} corps`;
const cap = (s: string): string => s.charAt(0).toUpperCase() + s.slice(1);

/** The rest of a copied plan, whatever its posture: the reserve it keeps, landings, ground it gives up, a war it means to open. */
function planRest(g: Game, p: OrdersPlan): string {
  const out: string[] = [];
  if (p.hold.length) out.push(cap(`${list(p.hold.slice(0, 3).map((h) => `${corpsN(h.corps)} at ${g.regions[h.at].name}`))} ${p.hold.length === 1 && p.hold[0].corps === 1 ? 'is' : 'are'} to be kept back.`));
  if (p.landings.length) out.push(`A landing is ordered from the sea at ${places(g, p.landings.map((l) => l.to))}.`);
  if (p.abandon.length) out.push(`${places(g, p.abandon)} ${p.abandon.length === 1 ? 'is' : 'are'} to be given up before the road home is cut.`);
  if (p.declare.length) out.push(`They speak of war with ${list(p.declare.map((e) => g.nations[e]?.name ?? e))}.`);
  return out.length ? ` ${out.join(' ')}` : '';
}

/**
 * A staff's copied orders in a sentence or two, the player's side's words. They are the orders of the month they were
 * given ('issued'): the month they were taken in, or the one before.
 */
export function planWords(g: Game, from: string, p: OrdersPlan): string {
  const who = g.nations[from]?.name ?? from;
  const foes = list(p.enemies.map((e) => g.nations[e]?.name ?? e));
  const rest = planRest(g, p), dated = `Dated ${turnToDate(p.issued).label}, they show`;
  if (p.posture === 'redeploy') {
    const what = p.name.replace(/^Building up: /, '');
    const at = p.gather.length ? ` Its army is gathering round ${places(g, p.gather)}${p.fast.length ? `, the fast troops at ${places(g, p.fast, 2)}` : ''}.` : '';
    return theWords(`${dated} a stroke being built up: ${what}.${at}${rest}`);
  }
  if (p.posture === 'attack') {
    // What it is still to take, as the ground stands: the blow's own places first, then the rest of the month's bound.
    const foe = (id: number): boolean => !allied(g, from, fieldCtrl(g, g.regions[id]));
    const first = p.main.length ? p.main : p.targets;
    const blow = first.filter(foe), more = p.targets.filter((id) => foe(id) && !first.includes(id));
    const fall = blow.length ? `the blow is to fall on ${places(g, blow)}`
      : more.length ? `its first objectives are taken, and it presses on towards ${places(g, more)}`
      : first.length ? `the places it names, ${places(g, first)}, are taken` : 'no place is named';
    if (p.strike !== undefined) {
      const name = p.name.replace(/^The /, 'the ');
      const when = p.massing ? `Its army masses in ${turnToDate(p.issued).label} and strikes from ${turnToDate(p.strike).label}` : 'Its attacks are under way';
      return theWords(`${dated} ${who}'s main effort, ${name}: ${fall}. ${when}, until ${turnToDate(p.last ?? p.strike).label}.${rest}`);
    }
    const way = p.axis.filter(foe);
    const axis = blow.length && way.length > 1 ? `, the armoured thrust by way of ${places(g, way)}` : '';
    return theWords(`${dated} ${who} on the offensive${foes ? ` against ${foes}` : ''}: ${fall}${axis}.${rest}`);
  }
  const fast = p.fast.length ? ` Its fast troops are being gathered at ${places(g, p.fast, 2)} for a later stroke.` : '';
  return theWords(`${dated} ${who} standing on the defensive: no attack is ordered${p.quiet ? ', and none in answer to yours: the army is being saved' : ''}.${fast}${rest}`);
}

/** An arrow of a copied plan on the player's map: where the blow is to come from, and where it is to fall. */
export interface OrdersArrow { from: number; to: number; nat: string; kind: 'blow' | 'thrust' | 'gather' | 'landing'; corps: number }

/**
 * The arrows of one copied plan, as the ground stands now: a blow from the province beside its target where most of
 * that army's own field corps stand (none where none of them stands beside it), the armoured thrust leg by leg,
 * for a stroke still being built up the roads its fast troops gather on, and a landing from where its corps stood to
 * the shore it is to make for. At most 'arrows' of them.
 */
export function planArrows(g: Game, from: string, p: OrdersPlan): OrdersArrow[] {
  const out: OrdersArrow[] = [];
  const field = (id: number): number => g.regions[id].units.filter((u) => u.nat === from && !u.dead && u.kind !== 'fort' && u.town === undefined).length;
  // (Only from where its own field corps stand: a staff's orders also name its allies' bounds, and those are theirs to march.)
  const door = (to: number): number | null => {
    let best: number | null = null, most = 0;
    for (const j of g.regions[to].nb) {
      if (!allied(g, from, fieldCtrl(g, g.regions[j]))) continue;
      const n = field(j);
      if (n > most) { most = n; best = j; }
    }
    return best;
  };
  const put = (a: number | null, to: number, kind: OrdersArrow['kind']): void => {
    if (a === null || a === to || out.some((x) => x.from === a && x.to === to)) return;
    out.push({ from: a, to, nat: from, kind, corps: field(a) });
  };
  const foe = (id: number): boolean => !allied(g, from, fieldCtrl(g, g.regions[id]));
  if (p.posture === 'attack') {
    for (const t of p.main.length ? p.main : p.targets) if (foe(t)) put(door(t), t, 'blow');
    for (let i = 0; i + 1 < p.axis.length; i++) if (foe(p.axis[i + 1])) put(foe(p.axis[i]) ? p.axis[i] : door(p.axis[i + 1]), p.axis[i + 1], 'thrust');
    if (p.main.length) for (const t of p.targets) if (foe(t)) put(door(t), t, 'blow');
  } else if (p.posture === 'redeploy') {
    for (const a of p.fast.length ? p.fast : p.gather) for (const j of g.regions[a].nb) if (foe(j) && p.enemies.concat(p.declare).includes(fieldCtrl(g, g.regions[j]))) put(a, j, 'gather');
  }
  for (const l of p.landings) if (foe(l.to)) put(l.from, l.to, 'landing');
  return out.slice(0, CAPTURED.arrows);
}

/**
 * What the player's own result card adds where the battle just fought took a general's orders: one sentence, or ''.
 * (The month's news says it too, but a month later; the map changes at once, and a change nobody announced is missed.)
 */
export function ordersWonLine(g: Game, rep: BattleReport): string {
  if (!capturedOn(g) || !rep.orders || !g.human) return '';
  const o = ordersHeld(g, g.human).find((x) => x.at === rep.region && x.turn === rep.turn && x.general === rep.orders);
  if (!o) return '';
  const arrows = o.plan ? planArrows(g, o.from, o.plan).length : 0;
  return `${o.general}'s orders were taken with him: until the end of ${turnToDate(o.until).label} your map shows the ${g.nations[o.from].adj} army round ${g.regions[o.at].name} as it stands${arrows ? ', and the arrows on it are what his staff has ordered' : ''}.`;
}

/** One set of orders in the player's hands, for an interface. */
export interface OrdersView { from: string; name: string; at: number; place: string; general: string; until: number; untilLabel: string; line: string; seen: number[]; arrows: OrdersArrow[] }

/** The orders the player holds that still tell him anything, the latest first, with their arrows as the ground stands now. */
export function ordersView(g: Game): OrdersView[] {
  const me = g.human;
  // (Two sets taken from one army in one month are one plan: its arrows are drawn once, with the latest set.)
  const drawn = new Set<string>();
  const once = (o: OrdersTaken): boolean => { const k = `${o.from}:${o.plan!.issued}`; if (drawn.has(k)) return false; drawn.add(k); return true; };
  return ordersHeld(g, me).slice().reverse().map((o) => ({
    from: o.from, name: g.nations[o.from]?.name ?? o.from, at: o.at, place: g.regions[o.at]?.name ?? '', general: o.general,
    until: o.until, untilLabel: turnToDate(o.until).label,
    line: `${o.general}'s orders, taken ${inOrAt(g.regions[o.at])} in ${turnToDate(o.turn).label}. ${o.plan ? planWords(g, o.from, o.plan) : `They name the ${g.nations[o.from]?.adj ?? ''} armies round ${g.regions[o.at].name}.`}`,
    seen: o.seen, arrows: o.plan && once(o) ? planArrows(g, o.from, o.plan) : [],
  }));
}

/** The provinces a nation sees by the orders it holds (intel.ts sightOf reads the record itself: this is for the tests and the tools). */
export function ordersSeen(g: Game, nat: string): number[] {
  return [...new Set(ordersHeld(g, nat).flatMap((o) => o.seen))];
}

export function capturedHelp(g: Game): string {
  return capturedOn(g)
    ? `Captured orders are on: a general taken or killed as his corps is destroyed loses his orders to the country that beat him. For ${CAPTURED.months === 1 ? 'a month' : `${CAPTURED.months} months`} its map shows the loser's armies round the place as they stand, his dummy armies there are seen through, and where they were a computer staff's you read its plan. He can take yours the same way.`
    : 'Captured orders are off: a general lost with his corps takes his orders with him.';
}
