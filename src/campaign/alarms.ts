// The alarms the player is shown (release 2; the campaign playtest of 24 December 2026, find 3).
//
// danger.ts homeAlarms reads every enemy army on the player's home ground and all of it in enemy hands, nearest the
// capital first; the red band, the cabinet and the run of quiet months go by it, and it is unchanged. For a big country
// it is a wall: the Soviet Union had 7 such rows in June 1941, 17 in August, 29 in December, on one card that said "1 of
// 29". 47 of 123 ended "No army of yours can come", and 16 of 41 that said "Right-click X to send it" read under an even
// chance on the attack card itself. So of those rows this file makes what the card shows:
//   shownAlarms  three rows at most, by what is at stake; the rest counted in one row more; and an army sent only where
//                its own attack card gives an even chance or better.
// All of it is the map as it stands and only what his own side can see (his sightOf). Nothing is written, no dice are
// thrown and no computer country reads it: only the bridge imports this file.
import { alarmLook, heldName, homeAlarms, type HomeAlarm } from './danger';
import { allied, atWar, fights, gunsRule } from './game';
import { sightOf } from './intel';
import { armyOf } from './joint';
import { roadsClosedBy } from './leftempty';
import { fieldCtrl } from './siege';
import type { Outlook } from './turn';
import type { Corps, Game, Region } from './types';

/** The most alarms the card shows by themselves; one row more counts the rest. */
export const ALARMS_SHOWN = 3;
/** The chance on the attack card from which a row asks him to send an army there. */
export const SEND_FROM = 0.5;

/** A row as the 3D game draws it. 'more' is the row that counts the rest: it centres on a place and picks up nobody. */
export interface AlarmRow { case: HomeAlarm['case'] | 'more'; region: number; by: string; lines: string[]; help: number; pick: number[]; to: number; hand: string }

/** What a place weighs: its victory points, then its industry, then its town. */
const byRank = (g: Game) => (a: number, b: number): number => {
  const x = g.regions[a], y = g.regions[b];
  return Number(y.cap) - Number(x.cap) || y.vp - x.vp || y.fac - x.fac || Number(y.port) - Number(x.port);
};
const listed = (names: string[]): string => (names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`);
export const corpsWord = (n: number): string => (n === 1 ? 'one corps' : `${n} corps`);

/** The chance the attack card gives, for the question whether to send an army: its best guess where the band is too wide to plan on, if that is the lower. */
const chanceOf = (look: Outlook): number => (look.wide ? Math.min(look.guess, look.chance) : look.chance);
const canWin = (look: Outlook): boolean => Math.round(chanceOf(look) * 100) >= SEND_FROM * 100;

/** A corps that threatens the place it stands beside: at war with him, and one that marches (under the guns' rule, one that fights). */
export const threatTo = (g: Game, nat: string) => (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));

/** The other army that could make an attack on `at` stronger: the largest of his within two provinces, by friendly land, of the ground the attack goes in from, that no enemy he can see stands beside; never the capital's. Null where there is none. */
function reserveFor(g: Game, nat: string, at: Region, seen: Uint8Array): { region: number; corps: number; steps: number } | null {
  const foe = threatTo(g, nat), mine = (id: number): boolean => allied(g, nat, fieldCtrl(g, g.regions[id]));
  const pressed = (id: number): boolean => g.regions[id].nb.some((j) => seen[j] && g.regions[j].units.some(foe));
  const far = new Map<number, number>(), walk = at.nb.filter(mine);
  for (const id of walk) far.set(id, 0);
  let best: { region: number; corps: number; steps: number } | null = null, most = 0;
  for (let i = 0; i < walk.length; i++) {
    const id = walk[i], d = far.get(id)!;
    if (d > 0 && id !== g.nations[nat].capital) {
      const there = g.regions[id].units.filter((c) => !c.dead && armyOf(c) === nat && c.kind !== 'fort' && c.leave === undefined && fights(c));
      const weight = there.reduce((sum, c) => sum + c.divs * c.str, 0);
      if (weight > most && !pressed(id)) { most = weight; best = { region: id, corps: there.length, steps: d }; }
    }
    if (d < 2) for (const j of g.regions[id].nb) if (!far.has(j) && mine(j)) { far.set(j, d + 1); walk.push(j); }
  }
  return best;
}

/** A row's own words for the card: its sentences, with the capital's before the help. */
const plain = (a: HomeAlarm): AlarmRow => ({
  case: a.case, region: a.region, by: a.by, lines: [a.lines[0], a.lines[1], a.capital, a.lines[2]].filter((t): t is string => !!t),
  help: a.help ? a.help.region : -1, pick: a.help?.corps ?? [], to: a.help?.to ?? a.region, hand: a.hand ?? '',
});

/**
 * The rows of the red card. With three alarms or fewer they are homeAlarms' own, in its order. With more: the capital
 * first (an army with an open road to it, one that can come to it next month); then a province whose loss would leave an
 * army of his with no road home; then by what the place is worth; and the distance from the capital last. A row no army
 * of his can answer comes after every row he can act on, but never behind the capital's: that he has nobody to send
 * there is the first thing he must know. `say` is the attack card's own word for a chance.
 */
export function shownAlarms(g: Game, nat: string, say: (look: Outlook) => string, seen: Uint8Array = sightOf(g, nat)): AlarmRow[] {
  const all = homeAlarms(g, nat, seen);
  const cap = g.nations[nat]?.capital ?? -1;
  const seat = (a: HomeAlarm): boolean => a.case === 'open' || !!a.capital || a.region === cap;
  const near = (a: HomeAlarm): boolean => seat(a) || a.reach.includes(cap);
  const closes = new Map<HomeAlarm, { place: number; region: number; corps: number }>();
  let rows = all;
  if (all.length > ALARMS_SHOWN) {
    // (The walk over the roads is made only where the capital's rows leave room for another.)
    if (all.filter(near).length < ALARMS_SHOWN) {
      const at = (a: HomeAlarm): number[] => (allied(g, nat, g.regions[a.region].ctrl) ? [a.region, ...a.reach] : a.reach);
      const cut = roadsClosedBy(g, nat, all.flatMap(at));
      for (const a of all) {
        const worst = at(a).filter((id) => cut.has(id)).sort((x, y) => cut.get(y)!.corps - cut.get(x)!.corps)[0];
        if (worst !== undefined) closes.set(a, { place: worst, ...cut.get(worst)! });
      }
    }
    const place = new Map(all.map((a, i) => [a, i] as const)), rank = byRank(g);
    const tier = (a: HomeAlarm): number => (seat(a) ? 0 : near(a) ? (a.help ? 1 : 2) : !a.help ? 5 : closes.has(a) ? 3 : 4);
    rows = [...all].sort((a, b) => tier(a) - tier(b) || (tier(a) < 3 ? 0 : rank(a.region, b.region)) || place.get(a)! - place.get(b)!);
  }
  const top = rows.slice(0, ALARMS_SHOWN), rest = rows.slice(ALARMS_SHOWN);
  const out = top.map((a) => {
    const row = plain(a), known = alarmLook(a), road = closes.get(a);
    // (What is at stake where the capital is not: the reason this row stands before the others.)
    if (road && !near(a)) row.lines.splice(row.lines.length - 1, 0, `If ${g.regions[road.place].name} falls, ${road.corps === 1 ? 'a corps of yours' : `${road.corps} corps of yours`} at ${g.regions[road.region].name} ${road.corps === 1 ? 'has' : 'have'} no road back.`);
    if (!a.help || !known || canWin(known.look)) return row;
    // (Find 3: "send it" stands only from an even chance. Under it the row gives the card's own figure, and what the army
    // can do instead; danger.ts said this already where the card calls the attack lost, without the figure.)
    const name = g.regions[a.region].name, from = a.help.region, chance = say(known.look), held = `${heldName(g, a.help)} is in hand. The attack card gives it ${chance} at ${name}`;
    const more = reserveFor(g, nat, g.regions[a.region], seen);
    const stronger = more ? ` The ${corpsWord(more.corps)} at ${g.regions[more.region].name}, ${more.steps === 1 ? 'a province' : 'two provinces'} behind, would make it stronger.` : '';
    let then = 'Bring up more troops before you attack.', hand = `${held}: bring up more troops first.`;
    row.to = a.region;
    if (known.stand === from) { then = `Keep it at ${g.regions[from].name}, where the enemy can come next month.`; hand = `${held}: keep it at ${g.regions[from].name}.`; row.to = from; }
    else if (known.stand >= 0) { then = `Send it to ${g.regions[known.stand].name} instead, where the enemy can come next month.`; hand = `${held}: right-click ${g.regions[known.stand].name} to hold that instead.`; row.to = known.stand; }
    row.lines[row.lines.length - 1] = `Nearest help: ${a.help.name}, in reach this month but too weak: its attack card gives ${chance}. ${then}${stronger}`;
    row.hand = hand;
    return row;
  });
  if (rest.length) out.push(moreRow(g, rest, say));
  return out;
}

/** The row that counts the alarms with no row of their own, and names the largest places and the best chances among them. */
function moreRow(g: Game, rest: HomeAlarm[], say: (look: Outlook) => string): AlarmRow {
  const ids = [...new Set(rest.map((a) => a.region))].sort(byRank(g)), n = ids.length;
  const names = ids.slice(0, n === 4 ? 4 : 3).map((id) => g.regions[id].name), over = n - names.length;
  const first = `${n} more ${n === 1 ? 'place' : 'places'} on your home ground ${n === 1 ? 'has' : 'have'} the enemy in ${n === 1 ? 'it' : 'them'} or ${n === 1 ? 'is' : 'are'} in enemy hands: ${over ? `${names.join(', ')} and ${over} more` : listed(names)}.`;
  // (The staff knows its chances at each already, from homeAlarms: what could be won back is said, not hidden with the rest.)
  const good = rest.map((a) => ({ a, look: alarmLook(a)?.look })).filter((x): x is { a: HomeAlarm; look: Outlook } => !!x.look && canWin(x.look)).sort((x, y) => chanceOf(y.look) - chanceOf(x.look));
  const open = rest.filter((a) => a.case === 'empty' && a.help?.months === 0);
  const said = [
    good.length ? `Your best ${good.length === 1 ? 'chance' : 'chances'} among them this month: ${listed(good.slice(0, 3).map((x) => `${g.regions[x.a.region].name} (${say(x.look)})`))}.` : '',
    open.length ? `An army of yours can march into ${listed(open.slice(0, 3).map((a) => g.regions[a.region].name))} this month: nobody holds ${open.length === 1 ? 'it' : 'them'}.` : '',
  ].filter(Boolean);
  if (!said.length) said.push('None of them asks for an order this month that the three above do not.');
  return { case: 'more', region: good[0]?.a.region ?? open[0]?.region ?? ids[0], by: '', lines: [first, ...said], help: -1, pick: [], to: good[0]?.a.region ?? open[0]?.region ?? ids[0], hand: '' };
}
