// Anti-tank guns of their own (release 2, switched; Brian, 23 December 2026: "also dont forget anti tank cannon
// placements", "generals can place them in the starting deployment phase if they have them", "if their crews get killed
// then the anti tank gun is out of action"): the field's anti-tank batteries, carved out of the corps that have the guns
// (LAND.atguns). Kept apart from sample.ts so the 3D game's bundle (live.ts) needs nothing of the campaign's.

import type { FieldTicket, ForceTicket, SideTicket } from '../core/types';
import type { LandPlace } from './field';
import { LAND } from './rules';
import { partsFor } from './units';

/**
 * A ticket with anti-tank batteries (LAND.atguns, the switch 'atguns'). Only a corps that has the guns gives any
 * ("if they have them"): foot and lorried infantry whose country has researched anti-tank guns (ForceKit.atGuns, the same
 * mark LAND.pierce reads). Those corps give LAND.atguns.share of their power and .men of their men, pro rata, to one battery for every
 * LAND.atguns.per of their blocks, at least one and at most LAND.atguns.most a side, so each side's power and men add up
 * to what the card counted. A battery is its corps' own: its nation, strength, experience, kit and place in the line, and
 * its losses are billed to it. The corps that give most get the first batteries. Corps still to come up bring none.
 */
export function withAtGuns(t: FieldTicket<LandPlace>): FieldTicket<LandPlace> {
  const S = LAND.atguns;
  const add = (s: SideTicket): SideTicket => {
    const have = s.forces.filter((f) => S.kinds.includes(f.kind) && f.share > 0 && f.kit?.atGuns);
    if (!have.length) return s;
    const parts = partsFor(s.forces), blocks = s.forces.reduce((a, f, i) => a + (have.includes(f) ? parts[i].length : 0), 0);
    const n = Math.max(1, Math.min(S.most, Math.ceil(blocks / S.per)));
    const share = have.reduce((a, f) => a + f.share, 0) * S.share, men = have.reduce((a, f) => a + f.men, 0) * S.men;
    // The corps by what they give, the most first (the first of equals); each in turn a battery till there are n.
    const from = have.map((f, i) => ({ f, i })).sort((a, b) => b.f.share - a.f.share || a.i - b.i).map(({ f }) => f);
    const forces = s.forces.map((f): ForceTicket => (have.includes(f) ? {
      ...f, share: f.share * (1 - S.share), men: Math.round(f.men * (1 - S.men)),
      ...(f.divisions ? { divisions: f.divisions.map((d) => ({ ...d, men: Math.round(d.men * (1 - S.men)) })) } : {}),
    } : f));
    const nth = new Map<ForceTicket, number>();
    for (let k = 0; k < n; k++) {
      const f = from[k % from.length], first = (nth.get(f) ?? 0) + 1;
      nth.set(f, first);
      forces.push({
        corps: f.corps, name: 'Anti-Tank Battalion', nat: f.nat, kind: 'atg', divs: 1, men: Math.max(12, Math.round(men / n)),
        str: f.str, org: f.org, xp: f.xp, ...(f.mor !== undefined ? { mor: f.mor } : {}), share: share / n, first: k + 1, kit: f.kit,
        ...(f.cross === false ? { cross: false } : {}), ...(f.wear !== undefined ? { wear: f.wear } : {}), ...(f.fresh !== undefined ? { fresh: f.fresh } : {}),
      });
    }
    return { ...s, forces };
  };
  return { ...t, att: add(t.att), def: add(t.def) };
}
