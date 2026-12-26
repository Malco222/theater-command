// THE WAR COMES TO HIM: a card for the month another country goes to war with the player's, and one for the month a country
// joins his League (release 2; the second night of whole campaigns, 26 December 2026).
//
// Germany's war on Norway, Spain, Romania and France was one line of the month's report, and the list said nothing of it: the
// greatest turn of a small country's war had less said of it than Luxembourg's fall. Spain's was worse. Its player had taken
// up the aim "A league with Portugal"; Denmark and Sweden joined it with a line of news each; three months later Germany
// attacked Denmark, and that was war on Spain. So:
//
//   the war's card      who, and why now (its own declaration, the League's word, a friend it stands by); where its armies
//                       stand from his ground; who fights beside him; its divisions and his.
//   the League's card   who joined, that war on it is war on him from today, and the strongest army beside it.
//
// Words only: read from the war as it stands when the month is over, nothing written, no dice. A war of his own making is
// not told here (he pressed the button), nor a small country's that only follows its friends into a war he is in already.
import { allied, atWar, fieldArmy, theName } from '../../../src/campaign/game';
import { leagueMembers } from '../../../src/campaign/league';
import { majorsOf } from '../../../src/campaign/diplomacy';
import { NAME } from '../../../src/campaign/goodname';
import { whyNotLeave } from '../../../src/campaign/ownroad';
import { turnToDate } from '../../../src/core/ticket';
import { townName } from '../../../src/campaign/towns';
import type { Game, Headline, Region } from '../../../src/campaign/types';
import { cap, listed } from './page-words';

export interface ComesCard { nat: string; title: string; text: string; more: string; good: boolean; kicker: string; facts: { label: string; value: string }[]; region: number }
type News = Headline & { head?: string };

/** What is kept as he hands the month over, to tell afterwards what changed. */
export interface Before { foes: ReadonlySet<string>; league: ReadonlySet<string> | null; gone: ReadonlySet<string> }
export function warBefore(s: Game, me: string | null): Before {
  const n = me ? s.nations[me] : undefined;
  // (The late wars' third round, 26 December 2026.) A country that was gone and is free again this month has a card of its own.
  const gone = new Set(Object.values(s.nations).filter((x) => !x.alive).map((x) => x.id));
  return { foes: new Set(n?.atWar ?? []), league: n?.league ? new Set(leagueMembers(s).map((m) => m.id)) : null, gone };
}

/** An army under this part of his own that is far from every border of his is no card: Nepal stands by Britain. */
export const TELL_FROM = 0.1;
const divs = (n: number): string => (Math.round(n) === 1 ? 'one division' : Math.round(n) < 1 ? 'less than one division' : `${Math.round(n).toLocaleString('en-US')} divisions`);
const named = (s: Game, id: string): string => theName(s.nations[id]);
const own = (name: string): string => `${name}${/s$/.test(name) ? "'" : "'s"}`;
const town = (r: Region): string => townName(r);

/** Where he and this enemy, or a friend of it that is at war with him too, stand side by side: his province and theirs, the capital's and the dearest first. */
function border(s: Game, me: string, foe: string): { his: Region; theirs: Region } | null {
  let best: { his: Region; theirs: Region } | null = null, most = -1;
  for (const r of s.regions) {
    if (r.ctrl !== me) continue;
    for (const j of r.nb) {
      const t = s.regions[j];
      if (t.ctrl !== foe && !t.units.some((u) => !u.dead && u.nat === foe && u.kind !== 'fort')) continue;
      const w = (r.id === s.nations[me].capital ? 100 : 0) + (r.overseas ? 0 : 50) + r.vp + r.fac;
      if (w > most) { most = w; best = { his: r, theirs: t }; }
    }
  }
  return best;
}

/** Whether an army of this enemy could walk to his home ground, and the countries at peace with it that stand in between: null where only the sea leads there. */
function between(s: Game, me: string, foe: string): string[] | null {
  const from = s.regions.filter((r) => r.ctrl === foe && !r.overseas).map((r) => r.id);
  const via = new Map<number, number>(from.map((id) => [id, -1])), walk = [...from];
  for (let i = 0; i < walk.length; i++) {
    const r = s.regions[walk[i]];
    if (r.ctrl === me && !r.overseas) {
      const past: string[] = [];
      for (let at = via.get(r.id)!; at >= 0; at = via.get(at)!) { const c = s.regions[at].ctrl; if (c !== foe && c !== me && !allied(s, c, foe) && !past.includes(c)) past.unshift(c); }
      return past;
    }
    for (const j of r.nb) if (!via.has(j)) { via.set(j, r.id); walk.push(j); }
  }
  return null;
}

/** Why this war came, in one sentence. */
function cause(s: Game, me: string, foe: string, news: readonly News[]): string {
  const Foe = theName(s.nations[foe], true);
  const league = news.find((h) => h.head === `You are at war with ${named(s, foe)}` && /\bLeague\b/.test(h.text));
  if (league) return league.text;
  // (With the line's own reason behind it, where it gives one: "It has watched your army taken up against Bulgaria".)
  const said = `${Foe} declares war on ${named(s, me)}.`, line = news.find((h) => h.kind === 'war' && h.text.startsWith(said));
  if (line) return `${Foe} has declared war on ${named(s, me)}.${line.text.slice(said.length)}`;
  const by = s.nations[me].atWar.filter((x) => x !== foe && s.nations[x]?.alive && allied(s, x, foe)).sort((a, b) => fieldArmy(s, b) - fieldArmy(s, a))[0];
  return by ? `${Foe} stands by ${named(s, by)}, which is at war with ${named(s, me)}.` : `${Foe} is at war with ${named(s, me)}.`;
}

/** Ground of his, at home or over the sea, that this enemy holds. */
const taken = (s: Game, me: string, foe: string, abroad: boolean): Region[] => s.regions.filter((r) => r.owner === me && !!r.overseas === abroad && r.ctrl === foe).sort((a, b) => b.vp - a.vp || b.fac - a.fac);

/**
 * The card of a war that came to him this month, or null. One of the new enemies leads it and the others are named: a
 * great power before a small one, and among those the one that began it. (America, February 1942: Japan declared war and
 * took Davao, Guam and Wake, America declared war on Germany and Italy the same month, and the card was Germany's.)
 * (The late wars' third round: Germany read POLAND IS AT WAR WITH YOU and only then POLAND IS FREE, Japan the same of China. One that
 * was gone and is free again has its own card, which says that it returns to the war beside his enemies.)
 */
export function warComesCard(s: Game, me: string, was: Before, news: readonly News[], month: number): ComesCard | null {
  const mine = fieldArmy(s, me), great = majorsOf(s);
  const come = s.nations[me].atWar.filter((x) => !was.foes.has(x) && !was.gone.has(x) && s.nations[x]?.alive)
    .map((id) => ({ id, army: fieldArmy(s, id), at: border(s, me, id), began: news.some((h) => h.kind === 'war' && h.text.startsWith(`${theName(s.nations[id], true)} declares war on ${named(s, me)}.`)) || taken(s, me, id, true).length + taken(s, me, id, false).length > 0 }))
    .filter((x) => great.includes(x.id) || !!x.at || x.army >= mine * TELL_FROM)
    .sort((a, b) => Number(great.includes(b.id)) - Number(great.includes(a.id)) || Number(b.began) - Number(a.began) || b.army - a.army);
  const first = come[0];
  if (!first) return null;
  const foe = first.id, Foe = theName(s.nations[foe], true), rest = come.slice(1);
  const lines = [cause(s, me, foe, news)];
  if (rest.length) lines.push(`${cap(listed(rest.map((x) => named(s, x.id))))} ${rest.length === 1 ? 'is' : 'are'} at war with you from this month too.`);
  const past = first.at ? null : between(s, me, foe);
  // Ground of his that it took in the weeks since: the enemy moves before he does.
  const home = taken(s, me, foe, false), abroad = taken(s, me, foe, true);
  const held = (at: Region[]): string => (at.length > 3 ? `${listed(at.slice(0, 2).map(town))} and ${at.length - 2} more places` : listed(at.map(town)));
  if (abroad.length) lines.push(`${Foe} has already taken ${held(abroad)} from you.`);
  if (home.length) lines.push(`Its armies have crossed your border: ${held(home)} ${home.length === 1 ? 'is' : 'are'} in its hands${first.at ? `, and it stands before ${town(first.at.his)}` : ''}.`);
  else if (first.at) lines.push(`Its ground touches yours: ${town(first.at.theirs)} lies beside ${town(first.at.his)}.`);
  else if (past?.length) lines.push(`No border of yours touches it. By land its armies would have to come through ${listed(past.map((x) => named(s, x)))}; by sea they can come sooner.`);
  else if (past) lines.push('No army of it stands on your border yet, but the road to you is open to it.');
  else lines.push('No road leads from its ground to your home: if it comes, it comes by sea or from the air.');
  const beside = Object.values(s.nations).filter((n) => n.id !== me && n.alive && !n.dormant && atWar(s, n.id, foe) && allied(s, me, n.id)).sort((a, b) => fieldArmy(s, b.id) - fieldArmy(s, a.id)).map((n) => n.id);
  const alone = !beside.length ? Object.values(s.nations).filter((n) => n.id !== me && n.alive && !n.dormant && atWar(s, n.id, foe)).sort((a, b) => fieldArmy(s, b.id) - fieldArmy(s, a.id)).map((n) => n.id) : [];
  const few = (ids: string[]): string => (ids.length > 3 ? `${ids.slice(0, 2).map((x) => named(s, x)).join(', ')} and ${ids.length - 2} more` : listed(ids.map((x) => named(s, x))));
  if (beside.length) lines.push(`${cap(few(beside))} ${beside.length === 1 ? 'fights' : 'fight'} it beside you.`);
  else if (alone.length) lines.push(`${cap(few(alone))} ${alone.length === 1 ? 'fights' : 'fight'} it too, but ${alone.length === 1 ? 'is no ally' : 'are no allies'} of yours.`);
  else lines.push('Nobody else is at war with it: you stand alone.');
  return {
    nat: foe, title: `${named(s, foe)} is at war with you`.toUpperCase(), kicker: `The war comes to you \u00B7 ${turnToDate(month).label}`, good: false,
    text: lines.join(' '),
    more: first.at || home.length ? 'Leave no town on that border empty. A red warning names each one it can reach next month, and your nearest army.'
      : 'The month its army can reach a town of yours, a red warning names the town and your nearest army. Every quiet month before that is one to build and to dig in.',
    facts: [{ label: cap(own(named(s, foe))) + ' army', value: divs(first.army) }, { label: 'Your army', value: divs(mine) }],
    region: first.at?.his.id ?? s.nations[me].capital,
  };
}

/** The cards of the countries that joined his League of their own accord this month. (One he invited himself he knows of.) */
export function leagueCards(s: Game, me: string, was: Before, month: number): ComesCard[] {
  if (!was.league || !s.nations[me]?.league) return [];
  return leagueMembers(s).filter((n) => n.id !== me && !was.league!.has(n.id)).map((n) => {
    // The strongest army beside it that is no member's: the war it could bring him.
    const edge = new Set<string>();
    for (const r of s.regions) if (r.ctrl === n.id) for (const j of r.nb) { const c = s.regions[j].ctrl; if (c !== n.id && s.nations[c]?.alive && !s.nations[c].league) edge.add(c); }
    const near = [...edge].map((id) => ({ id, army: fieldArmy(s, id), war: s.nations[id].atWar.length > 0 })).sort((a, b) => b.army - a.army)[0];
    const it = theName(n), It = theName(n, true);
    return {
      nat: n.id, title: `${it} joins your League`.toUpperCase(), kicker: `The League of Free Nations \u00B7 ${turnToDate(month).label}`, good: true,
      text: `${It} asked for a place in the League, and has it. From today an attack on ${it} is an attack on you, as it is on every member, and it goes to war for you.${near && (near.war || near.army > 2 * fieldArmy(s, n.id)) && near.army >= 1 ? ` ${theName(s.nations[near.id], true)} stands beside it with ${divs(near.army)} in all${near.war ? ', and is at war already' : ''}.` : ''}`,
      more: `${It} brings ${divs(fieldArmy(s, n.id))}. The League stands under YOUR COUNTRY'S PATH in DIPLOMACY.${me === s.human && !whyNotLeave(s) ? ` The way out of it is there too, under WHERE YOU STAND: ${NAME.leave.notice} months' notice.` : ''}`,
      facts: [{ label: 'Members now', value: String(leagueMembers(s).length) }, { label: 'Their divisions together', value: String(Math.round(leagueMembers(s).reduce((sum, m) => sum + fieldArmy(s, m.id), 0))) }],
      region: n.capital,
    };
  });
}
