// What a player plays for where nothing is scripted (release 2, 24 December 2026, part of noscript.ts).
//
// The goals of goals.json were written against the war that was fought: Germany's asks for Warsaw, Oslo and Paris by the
// end of 1940, France's to beat Germany. At Anything goes the wars and the strengths are dealt afresh, so the goals are
// too, for every country alike and by the war's seed: the ground it wants from a neighbour, a larger country than it
// began as, and the bold one, to beat that neighbour. The neighbour is the one it is at war with on the first day, else
// the one its dealt claim is on, else for an island the nearest shore. goals.ts judges them as it judges all others.

import type { Goal, GoalKey } from './goals';
import { theName } from './game';
import { SANDBOX, borders, dealtClaims, firstHome, scriptDraw, shoresNear } from './noscript';
import type { Game, Region } from './types';

/** The country a player has a quarrel with, and the ground wanted from it: the same all through the campaign. */
export function quarrelOf(g: Game, nat: string): { foe: string; ground: string } | null {
  const claim = dealtClaims(g).find((c) => c.nat === nat);
  const fights = Object.keys(g.nations).sort().find((e) => g.flags[`war:${nat}:${e}`] === 1 || g.flags[`war:${e}:${nat}`] === 1);
  if (claim && (!fights || claim.on === fights)) return { foe: claim.on, ground: claim.name };
  const was = (r: Region): string => r.first ?? r.owner;
  // (A country whose only neighbours are colonies looks over that border before it looks over the sea: Thailand, Nepal.)
  const next = new Map<string, Region[]>();
  for (const r of g.regions) if (firstHome(r) === nat) for (const j of r.nb) { const q = g.regions[j], b = was(q); if (q.overseas && b !== nat && !next.get(b)?.includes(q)) (next.get(b) ?? next.set(b, []).get(b)!).push(q); }
  const near = next.size ? next : shoresNear(g, nat);
  const foe = fights ?? [...near.keys()].sort()[Math.floor(scriptDraw(g, 'quarrel', nat) * near.size)];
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
  if (!q) return undefined;
  return key === 'short' ? { title: row.title, text, own: [q.ground], by: row.month } : { title: row.title, text, own: [cap], beaten: [q.foe], by: row.month };
}
