// A common enemy (release 2): the month a great power of the Axis or the Allies fights the same enemy as the player's
// small country, he is told that the bloc is open to him.
//
// A small country in the player's hands chooses its own path (league.ts): where a computer's China stands with the
// Allies the month Japan is at war with them, a player's China stays alone until he says otherwise. That is his to
// decide, but nothing said that the choice had come: a player's China fought Japan beside Britain and America for
// years as a stranger to both, with neither their supply lines nor leave to cross their land.
//
// So, while the country belongs to no bloc and may join one whose great power is at war with an enemy of its own:
//   - one headline, in the month the cause is first common;
//   - a row in the to-do list for `SHOWN` months, which opens DIPLOMACY;
//   - a sentence at the head of YOUR COUNTRY'S PATH for as long as it holds.
// Nothing is decided for him and no number changes. Both maps, the grand campaign only.
//
// The same holds for the hour history itself would have moved him (the campaign's eighth batch, 26 December 2026; the
// Pacific thread's Thailand played by hand, at peace for five years of a world war). An event that takes a small country
// into an alliance passes the one in his hands by: Berlin's pact for the Danube, Japan's army at the border of Thailand,
// Brazil after its ships are sunk. That month he is asked (`askedIn`): the headline once, and the same row.

import type { Game, Nation } from './types';
import { atWar, bloc, headline, newsName, theName } from './game';
import { ownPath, pathOptions, small } from './league';

/** Months the to-do list carries the row, the month of the headline counted. */
const SHOWN = 3;

export interface CommonCause {
  bloc: 'axis' | 'allies';
  /** The enemy the two share. */
  foe: string;
  /** The bloc's great powers at war with it, in the order of the nations' list. */
  powers: string[];
}

const sideName = (b: 'axis' | 'allies'): string => (b === 'axis' ? 'the Axis' : 'the Allies');
const cap = (s: string): string => s[0].toUpperCase() + s.slice(1);
const listOf = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const say = (n: Nation): string => (n.id === 'UK' ? newsName(n) : theName(n));

/** The bloc that fights an enemy of the player's small country and would take it in today, or null. */
export function commonCause(g: Game): CommonCause | null {
  const nat = g.human;
  const n = nat ? g.nations[nat] : null;
  if (!nat || !n?.alive || !n.atWar.length || bloc(n)) return null;
  let best: CommonCause | null = null;
  for (const o of pathOptions(g, nat)) {
    if (!o.ok || (o.id !== 'axis' && o.id !== 'allies')) continue;
    const b = o.id;
    for (const foe of n.atWar) {
      if (!g.nations[foe]?.alive) continue;
      const powers = Object.values(g.nations).filter((x) => x.alive && !x.dormant && !small(x.id) && bloc(x) === b && atWar(g, x.id, foe)).map((x) => x.id);
      // (With two causes, the one more great powers fight for.)
      if (powers.length && powers.length > (best?.powers.length ?? 0)) best = { bloc: b, foe, powers };
    }
  }
  return best;
}

/** "Britain and the United States are at war with Japan, as you are." */
export function causeLine(g: Game, c: CommonCause): string {
  const who = c.powers.map((x) => say(g.nations[x]));
  return `${cap(listOf(who))} ${who.length > 1 ? 'are' : 'is'} at war with ${say(g.nations[c.foe])}, as you are.`;
}

const told = (g: Game, b: string): string => `cause:${g.human}:${b}`;

/** As a month opens, once who stands where is read: the headline, once for each bloc. */
export function commonCauseMonth(g: Game): void {
  const c = commonCause(g);
  if (!c || g.flags[told(g, c.bloc)] !== undefined) return;
  g.flags[told(g, c.bloc)] = g.turn;
  headline(g, 'event', `${cap(sideName(c.bloc))} would take ${theName(g.nations[g.human!])} in. ${causeLine(g, c)} The choice is yours: open DIPLOMACY, YOUR COUNTRY'S PATH.`, g.human!);
}

const asked = (id: string, b: string): string => `asked:${id}:${b}`;
const mayJoin = (g: Game, id: string, b: 'axis' | 'allies'): boolean => pathOptions(g, id).some((o) => o.id === b && o.ok);
/** "Germany and Italy are at war with France and Britain.": the bloc's great powers and the great powers they fight; '' where they are at peace. */
function theirWar(g: Game, b: 'axis' | 'allies'): string {
  const great = Object.values(g.nations).filter((n) => n.alive && !n.dormant && !small(n.id)), of = great.filter((n) => bloc(n) === b && n.atWar.some((x) => great.some((y) => y.id === x)));
  const foes = great.filter((n) => of.some((x) => x.atWar.includes(n.id)));
  return of.length ? `${cap(listOf(of.map(say)))} ${of.length > 1 ? 'are' : 'is'} at war with ${listOf(foes.map(say))}.` : '';
}
/** An event of this month would have taken his own small country into this alliance, and leaves it to him (diplomacy.ts fire): he is told, once for each bloc. */
export function askedIn(g: Game, id: string, b: 'axis' | 'allies'): void {
  if (id !== g.human || !small(id) || !ownPath(g, id) || g.flags[asked(id, b)] !== undefined || !mayJoin(g, id, b)) return;
  g.flags[asked(id, b)] = g.turn;
  headline(g, 'event', `${cap(sideName(b))} ${b === 'axis' ? 'asks' : 'ask'} ${theName(g.nations[id])} to join. ${theirWar(g, b)}${theirWar(g, b) ? ' ' : ''}The choice is yours: open DIPLOMACY, YOUR COUNTRY'S PATH.`, id);
}

/** The bloc that has asked his small country in these last months, while the way to it is open to him. */
const asksNow = (g: Game): 'axis' | 'allies' | undefined => {
  const me = g.human;
  return me && small(me) ? (['axis', 'allies'] as const).find((x) => { const on = g.flags[asked(me, x)]; return on !== undefined && g.turn - on < SHOWN && mayJoin(g, me, x); }) : undefined;
};
/** The same said over YOUR COUNTRY'S PATH, where the row's press brings him: '' where nobody asks. */
export function asksLine(g: Game): string {
  const b = asksNow(g);
  return b ? `${cap(sideName(b))} ${b === 'axis' ? 'asks' : 'ask'} you to join.` : '';
}

/** The to-do list's row, while the news is fresh: its words and its hover. Null once it is old or the choice is made. */
export function causeRow(g: Game): { t: string; tip: string } | null {
  const c = commonCause(g);
  const at = c ? g.flags[told(g, c.bloc)] : undefined;
  if (!c || at === undefined || g.turn - at >= SHOWN) {
    const b = asksNow(g);
    return b ? { t: `${sideName(b).toUpperCase()} ${b === 'axis' ? 'ASKS' : 'ASK'} YOU TO JOIN`, tip: `${theirWar(g, b)}${theirWar(g, b) ? ' ' : ''}In ${sideName(b)} you share supply lines, and your armies may cross each other's land. An alliance, once joined, is not left. Open DIPLOMACY to choose, or stay out of it.` } : null;
  }
  return {
    t: `${sideName(c.bloc).toUpperCase()} WOULD TAKE YOU IN`,
    tip: `${causeLine(g, c)} In ${sideName(c.bloc)} you share supply lines, and your armies may cross each other's land. An alliance, once joined, is not left. Open DIPLOMACY to choose, or fight on alone.`,
  };
}
