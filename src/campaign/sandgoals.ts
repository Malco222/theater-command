// What a player plays for where nothing is scripted (release 2, 24 December 2026, part of noscript.ts).
//
// The goals of goals.json were written against the war that was fought: Germany's asks for Warsaw, Oslo and Paris by the
// end of 1940, France's to beat Germany. At Anything goes the wars and the strengths are dealt afresh, so the goals are
// too, for every country alike and by the war's seed: the ground it wants from a neighbour, a larger country than it
// began as, and the bold one, to beat that neighbour. The neighbour is the one it is at war with on the first day, else
// the one its dealt claim is on, else a country of about its own strength beside it at home (it may get along with every
// neighbour its claim could have fallen on, sandclaims.ts, and still has a rival to measure itself against), else for an
// island one on a shore within reach. A country with none of these plays to keep every province and to raise an army
// worth leaving alone. goals.ts judges them as it judges all others.

import type { Goal, GoalKey } from './goals';
import { allied, theName } from './game';
import { SANDBOX, borders, dealtClaim, firstHome, mapStrength, scriptDraw, shoresNear } from './noscript';
import type { Game, Region } from './types';

const FOE = (nat: string): string => `ns:qf:${nat}`, GROUND = (nat: string): string => `ns:qg:${nat}`;
/** Noted for a country that had no quarrel to find: nobody beside it that it is a match for, and no shore within reach. */
const NONE = -1;

/** The country a player has a quarrel with, and the ground wanted from it: the same all through the campaign once it is noted. */
export function quarrelOf(g: Game, nat: string): { foe: string; ground: string } | null {
  // (noted as having none: it plays the goals of a country on its own, and they do not change under it later)
  if (g.flags[FOE(nat)] === NONE) return null;
  const at = g.regions[g.flags[GROUND(nat)] ?? -1], who = Object.keys(g.nations)[(g.flags[FOE(nat)] ?? 0) - 1];
  return at && who ? { foe: who, ground: at.name } : findQuarrel(g, nat);
}
/** Notes a country's quarrel in the war, on the first day or in the month its campaign is turned to Anything goes. */
export function pinQuarrel(g: Game, nat: string): void {
  if (g.flags[FOE(nat)]) return;
  const q = findQuarrel(g, nat);
  if (q) { g.flags[FOE(nat)] = Object.keys(g.nations).indexOf(q.foe) + 1; g.flags[GROUND(nat)] = g.byName[q.ground].id; }
  else g.flags[FOE(nat)] = NONE;
}

function findQuarrel(g: Game, nat: string): { foe: string; ground: string } | null {
  const claim = dealtClaim(g, nat);
  const fights = Object.keys(g.nations).sort().find((e) => g.flags[`war:${nat}:${e}`] === 1 || g.flags[`war:${e}:${nat}`] === 1);
  if (claim && (!fights || claim.on === fights)) return { foe: claim.on, ground: claim.name };
  const was = (r: Region): string => r.first ?? r.owner;
  // (A country whose only neighbours are colonies looks over that border before it looks over the sea: Thailand, Nepal.)
  const next = new Map<string, Region[]>();
  for (const r of g.regions) if (firstHome(r) === nat) for (const j of r.nb) { const q = g.regions[j], b = was(q); if (q.overseas && b !== nat && !next.get(b)?.includes(q)) (next.get(b) ?? next.set(b, []).get(b)!).push(q); }
  // The shores within reach: of those it is a match for, else of whoever is nearest to its own strength.
  const near = next.size ? next : shoresNear(g, nat, SANDBOX.goals.seas), own = mapStrength(g, nat);
  const even = (b: string): number => { const his = mapStrength(g, b); return Math.min(own, his) / Math.max(own, his, 1); };
  const all = [...near.keys()].filter((b) => mapStrength(g, b) > 0).sort(), fair = all.filter((b) => even(b) >= SANDBOX.claims.peer);
  // (the rival at home: a living country along its own border, about as strong as itself, that it is not allied to)
  const rivals = [...(borders(g).get(nat)?.keys() ?? [])].filter((b) => g.nations[b]?.alive && !g.nations[b].dormant && !allied(g, nat, b) && even(b) >= SANDBOX.claims.peer).sort();
  const foe = fights ?? (rivals.length ? rivals[Math.floor(scriptDraw(g, 'rival', nat) * rivals.length)] : fair.length ? fair[Math.floor(scriptDraw(g, 'quarrel', nat) * fair.length)] : all.sort((x, y) => even(y) - even(x))[0]);
  if (!foe) return null;
  // The ground nearest to its own: along the border at home, then where their colonies meet, then the nearest shore, then
  // any harbour. A capital is asked for only where there is nothing else.
  const theirs = g.regions.filter((r) => was(r) === foe);
  const roads = [borders(g).get(nat)?.get(foe) ?? [], theirs.filter((r) => r.nb.some((j) => was(g.regions[j]) === nat)), near.get(foe) ?? [], theirs.filter((r) => r.port && !r.overseas), theirs];
  const list = (roads.map((l) => l.filter((r) => !r.cap)).find((l) => l.length) ?? theirs).map((r) => r.name).sort();
  return list.length ? { foe, ground: list[Math.floor(scriptDraw(g, 'prize', nat) * list.length)] } : null;
}

/** A country's goal where nothing is scripted, or undefined where it has none. */
export function sandGoal(g: Game, nat: string, key: GoalKey): Goal | undefined {
  const S = SANDBOX.goals, n = g.nations[nat], q = quarrelOf(g, nat);
  if (!n) return undefined;
  const cap = g.regions[n.capital]?.name ?? n.name, foe = q ? theName(g.nations[q.foe]) : '';
  const home = g.regions.reduce((k, r) => k + (firstHome(r) === nat ? 1 : 0), 0), more = Math.max(S.least, Math.round(S.perRoot * Math.sqrt(home)));
  const fill = (t: string): string => t.replace(/\{Capital\}/g, cap).replace(/\{Foe\}/g, foe).replace(/\{Ground\}/g, q?.ground ?? '').replace(/\{more\}/g, String(more));
  const row = S[key], text = fill(row.text);
  if (key === 'long') return { title: row.title, text, own: [cap], land: (g.flags['goal:land0'] ?? 0) + more, until: row.month };
  if (!q) {
    // (A country with nobody to quarrel with, Switzerland among three great powers, plays to stay whole and to be worth
    // leaving alone. The playtester's six wars of 24 December 2026: 18 of 384 seats had one campaign to win in place of three.)
    const A = S.alone[key === 'short' ? 'short' : 'bold'];
    if (key === 'short') return { title: A.title, text: fill(A.text), all: true, until: A.month };
    let now = 0;
    for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort') now += c.divs;
    const divs = (g.flags['goal:div0'] ?? now) + S.alone.bold.perMore * more;
    return { title: A.title, text: fill(A.text).replace(/\{divs\}/g, String(divs)), own: [cap], div: divs, until: A.month };
  }
  return key === 'short' ? { title: row.title, text, own: [q.ground], by: row.month } : { title: row.title, text, own: [cap], beaten: [q.foe], by: row.month };
}
