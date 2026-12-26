// TROOPSHIPS AS THE MONEY COMES IN (release 2, part of the way to an enemy overseas, wayoverrule.ts).
//
// The find (the second night of whole campaigns, 26 December 2026): America planned its landing in Europe in March 1942
// and its ships carried three corps a month until May 1943, two short of the five that stood on the quay. Its page said
// so, and what one troopship more costs, 1,400 of an income of 6,000 a month. But every month opened with the whole
// treasury gone to the next units it had asked its staff for (wish.ts has the first call), so the press stood dark for
// fourteen months, and 90 divisions stayed at home.
//
// One press on MOVE THE ARMY and his staff orders them as the money comes in, before anything else he has asked it for:
// 'way:ships' holds how many are still to be ordered. Where a month's money does not reach for one, its price stays in
// the treasury until it does (shipsHold, read by wish.ts's month in turn.ts and by the staff's desks, staffspends.ts).
// It ends with the last of them, with the plan, or when his ports can take no more. Where every slip is busy it waits for
// the next free one (the tester who breaks things on purpose, 26 December 2026: a Japan with thirteen warships on its
// slips had the order forgotten the same month, without a word). It is the player's alone: no computer country reads any of it.
import { liftView, offers } from './arsenal';
import { headline, placeName } from './game';
import { plannedCrossing } from './navy';
import { inWords } from './rifles';
import type { Build, Game } from './types';
import { wayOverOn } from './wayoverrule';
import { turnToDate } from '../core/ticket';

const LEFT = 'way:ships';

/** How many troopships his staff still has to order for the crossing he has planned; 0 for none, or with no plan. */
export const shipsNext = (g: Game): number => (g.human && g.flags[LEFT] && wayOverOn(g) && plannedCrossing(g, g.human) ? g.flags[LEFT] : 0);

/** He asks for so many more, or (0) no longer waits for any. */
export function setShipsNext(g: Game, n: number): void { if (n > 0) g.flags[LEFT] = Math.round(n); else delete g.flags[LEFT]; }

/** What one costs him today; 0 where none can be ordered at any price. */
const price = (g: Game): number => { const o = liftView(g, g.human!).room > 0 ? offers(g, g.human!).find((x) => x.key === 'ship:tp') : undefined; return o && (!o.why || o.poor) ? o.cost : 0; };

/** The money that lies ready for the next one, so that nothing else his staff does for him takes it. */
export const shipsHold = (g: Game, nat: string): number => (nat === g.human && shipsNext(g) ? price(g) : 0);

/** As his month opens, before any other order of his is carried out: as many as there is money for. */
export function shipsMonth(g: Game, order: () => Build | null): void {
  if (!g.human || !g.flags[LEFT]) return;
  const left = shipsNext(g);
  if (!left) { setShipsNext(g, 0); return; }
  let n = 0, last = 0;
  while (n < left && price(g) > 0) { const b = order(); if (!b) break; n++; last = Math.max(last, b.eta); }
  const more = Math.min(left - n, liftView(g, g.human).room);
  setShipsNext(g, more);
  if (n) headline(g, 'info', `Your staff has ordered troopships for ${n === 1 ? 'one more corps' : `${inWords(n)} more corps`} a month, for your landing at ${placeName(plannedCrossing(g, g.human)!.to.name)}: ready ${turnToDate(last).label}.${more ? ` ${more === 1 ? 'One corps\' ships are' : `Ships for ${inWords(more)} more are`} still to come.` : ''}`, g.human);
}
