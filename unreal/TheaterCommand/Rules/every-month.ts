// EVERY MONTH: what the player says once about his towns and need not press again (25 December 2026).
//
// Seven countries played 24 months each by a plain player (the thread "Keep the campaign fixes coming"): the two rows
// that came back most were TOWNS ARE WORTH BUILDING IN, in seven to nine months of ten, and TOWNS DAMAGED, in five of
// ten, each the same one press on a page behind it. Handing the desk Towns and trade to the staff ends both, and hands
// it his trade agreements too. These two orders are the presses themselves, given once: as his month opens the staff
// orders its building plan and repairs what is damaged, until he stops it. They stand on YOUR STAFF beside SEND THEM UP
// and HOLD THEM EVERY MONTH, so that everything that goes on by itself is in one place.
//
// The plan spends up to half of what he can spare (one building at the least), so that an army can still be paid for:
// the press spends all of it, but on the day he chooses. Nothing is ordered while a building he queued himself waits for
// its money. A repair comes back in about four months, so repairs ask only for the money in hand. Both leave alone what
// he saves for (staffspends.ts putBy). While his staff runs Towns and trade neither is carried out: the desk does both.
// The half that is kept is told of (MONEY LIES IDLE, the doorway's idleBar) once it would pay for a corps.
//
// Played on the same dice, 24 months each, with and without the four orders of EVERY MONTH: Germany 4.4 presses a month
// against 2.4, twice, and the same 48 provinces; Britain 5.0 against 3.2 and 4.2 against 2.6, 417 provinces against 410
// and 419 against 433.

import { REPAIR_BACK, damagedTowns, lostPay, repairCity, repairPays } from '../../../src/campaign/repairs';
import { boughtWords, putBy, spentLine } from '../../../src/campaign/staffspends';
import { planKeeps, type WorthPlan } from '../../../src/campaign/townworth';
import type { Build, Game } from '../../../src/campaign/types';
import { NOT_UP, listed, type PageButton, type PageRow } from './page-words';

type Order = 'plan' | 'repairs';
const KEY: Record<Order, string> = { plan: 'plank', repairs: 'repk' };
/** Whether he has said it once for every month. */
export const townsKept = (g: Game, what: Order): boolean => !!g.human && g.flags[`${KEY[what]}:${g.human}`] === 1;
export function keepTowns(g: Game, what: Order, on: boolean): void {
  if (on) g.flags[`${KEY[what]}:${g.human}`] = 1; else delete g.flags[`${KEY[what]}:${g.human}`];
}

type Orders = WorthPlan['list'];
/** Of the plan's orders, the best return first, those the standing order places at once: up to half of what he can spare, and the first of them in any case. */
export function planPart(g: Game, list: Orders): Orders {
  const nat = g.human!, half = Math.max(0, g.nations[nat].pp - planKeeps(g, nat)) / 2;
  let sum = 0;
  const cut = list.findIndex((o, i) => (sum += o.cost) > half + 1e-9 && i > 0);
  return cut < 0 ? list : list.slice(0, cut);
}

/** The damaged towns repaired as his month opens: those whose damage is worth the price, the dearest first, as REPAIR ALL takes them. (A town hit a little is left until its damage is worth more than the least price of a repair: hit a little every month, it would cost that price every month.) */
export function repairMonth(g: Game): string[] {
  const nat = g.human!, done: string[] = [];
  for (const t of damagedTowns(g, nat)) {
    if (t.why && !t.poor) continue;
    if (t.cost > t.lost * REPAIR_BACK || !repairPays(t.cost, lostPay(g, g.regions[t.region], nat)) || g.nations[nat].pp - t.cost < putBy(g, nat)) continue;
    if (repairCity(g, nat, t.region)) done.push(t.town);
  }
  return done;
}

/**
 * What both orders do as his month opens, told in one line of the month's report: repairs first. `plan`: what his staff
 * would order now with this much kept in hand, and `build`: places one of those orders (the doorway's own, both).
 */
export function townsMonth(g: Game, plan: (keep: number) => Orders, build: (region: number, line: string) => Build | null, waits: () => boolean): string | null {
  const nat = g.human!, n = g.nations[nat], had = n.pp;
  const mended = townsKept(g, 'repairs') ? repairMonth(g) : [], built: Build[] = [];
  if (townsKept(g, 'plan') && !waits()) {
    for (const o of planPart(g, plan(putBy(g, nat)))) { const b = build(o.region, o.line); if (b) built.push(b); }
  }
  if (!mended.length && !built.length) return null;
  const bought = [...(mended.length ? [`repairs at ${mended.length > 3 ? `${mended.slice(0, 2).join(', ')} and ${mended.length - 2} more towns` : listed(mended)}`] : []), ...boughtWords(g, built, (b) => b.name)];
  const said = `Your staff ${spentLine(g, nat, had - n.pp, bought, [])}`;
  g.headlines.push({ turn: g.turn, week: g.week, kind: 'info', text: said, nat, desk: 'towns' });
  return said;
}

const PLAN_ON = 'As each month opens your staff orders the buildings worth their price, the best return first, with up to half of what you can spare. The rest is there for your armies, and what you save for is left alone.';
/** The button that gives or stops the order on repairs, on DAMAGED TOWNS and on YOUR STAFF. */
export function repairButton(g: Game, up: boolean): PageButton {
  return townsKept(g, 'repairs')
    ? { label: 'STOP REPAIRING THEM', act: 'repair:keep:0', ok: up, tip: up ? 'Takes the order back: from next month damaged towns wait until you repair them.' : NOT_UP }
    : { label: 'REPAIR THEM EVERY MONTH', act: 'repair:keep:1', ok: up, tip: up ? 'Repairs what is worth its price now, and from now on what is damaged as each month opens, without another press. A town hit a little waits until its damage is worth a repair.' : NOT_UP };
}
/** Both orders as rows of YOUR STAFF. */
export function townRows(g: Game, up: boolean): PageRow[] {
  const nat = g.human!, plan = townsKept(g, 'plan'), mend = townsKept(g, 'repairs');
  return [
    {
      nat, title: plan ? 'Your towns are built up by themselves' : 'Towns build only what you order',
      lines: [plan ? PLAN_ON : 'You can say it once: then your staff orders the buildings worth their price as each month opens, with up to half of what you can spare.'],
      buttons: [plan ? { label: 'STOP BUILDING THEM UP', act: 'home:plan:stop', ok: up, tip: up ? 'Takes the order back: from next month your towns build what you order. What is going up goes on.' : NOT_UP }
        : { label: 'BUILD THEM UP EVERY MONTH', act: 'home:plan:every', ok: up, tip: up ? `Orders the best of them now, and goes on every month. ${PLAN_ON}` : NOT_UP }],
    },
    {
      nat, title: mend ? 'Damaged towns are repaired by themselves' : 'Damaged towns wait until you repair them',
      lines: [mend ? 'As each month opens every town whose damage is worth a repair is mended, the ones that cost you most first. A repair comes back in about four months.' : 'You can say it once: then they are repaired as each month opens, as REPAIR ALL does.'],
      buttons: [repairButton(g, up)],
    },
  ];
}

type Chore = Order | 'send' | 'hold';
/** The presses of a month's chores, and where the order stands that has each done every month. */
const CHORES: { what: Chore; press: RegExp; where: string }[] = [
  { what: 'plan', press: /^home:plan:\d+$/, where: 'BUILD THEM UP EVERY MONTH, on YOUR STAFF,' },
  { what: 'repairs', press: /^repair:all$/, where: 'REPAIR THEM EVERY MONTH, on the same page,' },
  { what: 'send', press: /^moves:send$/, where: 'SEND THEM UP EVERY MONTH, on the same page,' },
  { what: 'hold', press: /^postidle$/, where: 'HOLD THEM EVERY MONTH, on MOVE THE ARMY,' },
];
const CHORE = { told: 3, again: 6, gap: 2 };
let pressed: { nat: string; turn: number; by: Partial<Record<Chore, { turn: number; n: number }>> } = { nat: '', turn: 0, by: {} };
/**
 * What the answer to a chore adds the third time he gives it in a row (a month between is let pass), and every six times
 * after that: that he can say it once. '' otherwise. Counted while he plays, not in the saved war.
 */
export function sayOnce(g: Game, act: string): string {
  const c = CHORES.find((x) => x.press.test(act)), nat = g.human;
  if (!c || !nat) return '';
  if (pressed.nat !== nat || g.turn < pressed.turn) pressed = { nat, turn: g.turn, by: {} };
  pressed.turn = g.turn;
  const was = pressed.by[c.what];
  if (was?.turn === g.turn) return '';
  const n = was && g.turn - was.turn <= CHORE.gap ? was.n + 1 : 1;
  pressed.by[c.what] = { turn: g.turn, n };
  return n >= CHORE.told && (n - CHORE.told) % CHORE.again === 0 ? `You give this order nearly every month. ${c.where} has it done by itself until you stop it.` : '';
}
