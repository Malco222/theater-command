// Small corps made into bigger ones (release 2, the campaign's seventh round; the small countries' playtest of
// 25 December 2026, find 11: "A small country's army can't be concentrated").
//
// A province holds five corps, whatever their size. A small country raises corps of one division, because it never has
// the men for three at once: Turkey's whole front at Suez was five corps with six divisions between them, nine more
// waited behind it with no place to go, and the front stood still for twenty months. Two worn corps can be folded
// into one (fold.ts), two parts of one corps put together again (breakup.ts); two healthy small ones could not be joined.
//
// So where the front has no place for corps that wait, small corps of one arm that stand together can be joined, up to
// the size a corps of that arm is raised with. Nothing is gained or lost by it: each division keeps its men, its name and
// its number (breakup.ts putTogether), the corps with the most divisions keeps its name, and the better of the generals
// commands it. The player's own order, one press for a place or for all of them; no computer country does it.
//   planJoins    where it would open places at the front, and what would stand there afterwards
//   joinSmall    the order

import { divisionsOf } from './armies';
import { putTogether } from './breakup';
import { appoint, generalOf } from './commanders';
import { specOf } from './economy';
import { command } from './fold';
import { allied, fights, headline, roomless } from './game';
import { roomLeft } from './islands';
import { marchOf } from './marches';
import { unmet } from './promised';
import type { Reserves } from './reserves';
import { binds } from './rifles';
import { holdsLine, standsThisMonth } from './round';
import { waitsForStorm } from './stormwait';
import { isTeam } from './teams';
import { canOrder } from './turn';
import { type Corps, type Game } from './types';

/** Corps that become one, the one that keeps its name first. */
export type Join = Corps[];
export interface JoinPlace {
  region: number;
  /** A place at the front; else corps that wait in the rear. */
  front: boolean;
  /** His corps there that can fight, and the divisions they have between them. */
  corps: number;
  divs: number;
  joins: Join[];
  /** How many corps fewer stand there afterwards; and, at the front, how many of those places others can take (none where more than five stand there and five still do). */
  fewer: number;
  opens: number;
}

/** The size a corps of this arm is raised with: no joined corps is bigger. */
const usual = (g: Game, c: Corps): number => specOf(g, c.kind)?.divs ?? 0;
/** An ordinary corps of his in the field, whole and supplied, with no order of its own, that has room for another division. (China's corps carry their arms by the rifle, and are left out as the BUILD board leaves them out: billets.ts hosts.) */
const small = (g: Game, c: Corps): boolean => !c.dead && c.nat === g.human && fights(c) && c.kind !== 'eng' && c.kind !== 'fort' && !isTeam(c) && !binds(g, c.nat) && c.divs < usual(g, c)
  && canOrder(g, c) && c.supplied && c.town === undefined && c.joint === undefined && !c.elite && !c.airborne && !c.vol && !c.raised && c.full === undefined && !c.drew && !c.rowed && c.out === undefined && c.kept === undefined
  && !c.lent && c.lending === undefined && c.whole === undefined && c.part === undefined && !c.kit && c.rear === undefined && c.stay !== true && c.garr !== 1 && !c.job
  && marchOf(g, c) < 0 && !standsThisMonth(g, c) && !waitsForStorm(g, c);
/** A corps the army knows by a name it has earned, or with honours: it takes others in, and is never the one that ends. */
const honoured = (c: Corps): boolean => !!c.nick || !!c.hon?.length;

/** The small corps among these, put together into as few as their arm's size allows. */
export function joinsAmong(g: Game, cs: readonly Corps[]): Join[] {
  const by = new Map<string, Corps[]>();
  for (const c of cs) if (small(g, c)) { const k = `${c.kind}|${holdsLine(g, c)}`; by.set(k, [...(by.get(k) ?? []), c]); }
  const out: Join[] = [];
  for (const them of by.values()) {
    const most = usual(g, them[0]), made: Join[] = [];
    for (const c of them.sort((a, b) => Number(honoured(b)) - Number(honoured(a)) || b.divs - a.divs || b.xp - a.xp || a.id - b.id)) {
      const into = made.find((j) => !honoured(c) && j.reduce((n, x) => n + x.divs, c.divs) <= most);
      if (into) into.push(c); else made.push([c]);
    }
    out.push(...made.filter((j) => j.length > 1));
  }
  return out;
}

/** Where his small corps, joined, would open places at the front for corps that wait: the full places at the front, the thinnest first, then the corps that wait together behind it. Nothing while the front has a place for each of them. */
export function planJoins(g: Game, now: Reserves | null): JoinPlace[] {
  if (!now || !g.human || now.eve || !now.fronts.length || now.waiting.length <= now.places) return [];
  const me = g.human, out: JoinPlace[] = [], count = unmet(g);
  const add = (region: number, front: boolean, cs: Corps[]): void => {
    // (promised.ts: his ally counts the corps there first.)
    if (count.has(region)) return;
    const joins = joinsAmong(g, cs), r = g.regions[region], fewer = joins.reduce((n, j) => n + j.length - 1, 0), stand = r.units.filter((u) => allied(g, u.nat, me) && !roomless(g, u)).length;
    const free = (n: number): number => Math.max(0, Math.floor(roomLeft(g, r, me, n) + 1e-9)), opens = front && fewer ? free(stand - fewer) - free(stand) : 0;
    if (front ? opens : fewer) out.push({ region, front, corps: cs.length, divs: cs.reduce((n, c) => n + c.divs, 0), joins, fewer, opens });
  };
  for (const f of now.fronts) if (!f.coast) add(f.region, true, f.held.filter((c) => c.nat === me && c.kind !== 'fort'));
  const rear = new Map<number, Corps[]>();
  for (const c of now.waiting) rear.set(c.reg, [...(rear.get(c.reg) ?? []), c]);
  for (const [region, cs] of [...rear].sort((a, b) => b[1].length - a[1].length || a[0] - b[0])) add(region, false, cs);
  return out;
}

/** Joins the small corps of these places, and says so in the news. */
export function joinSmall(g: Game, places: readonly JoinPlace[]): void {
  for (const p of places) {
    for (const [into, ...rest] of p.joins) for (const c of rest) {
      const { lead } = command(g, into, c);
      putTogether(g, c, into);
      // (Its divisions' names are written out only where its own name and numbers would not give them.)
      const written = into.names;
      delete into.names;
      if (written && divisionsOf(g, into).some((d, i) => d.name !== written[i]?.[0])) into.names = written;
      if (lead && generalOf(g, into) !== lead) appoint(g, lead, into);
    }
    headline(g, 'info', `At ${g.regions[p.region].name} ${p.corps} corps are now ${p.corps - p.fewer === 1 ? 'one' : p.corps - p.fewer}, with the same ${p.divs} divisions.`, g.human!, p.region);
  }
}
