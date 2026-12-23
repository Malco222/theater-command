// The replay map's key names every nation with a bar on it (release 2, the UI director's mark C, 28 November 2026; off
// in the ship list): a corps that is not its side's lead nation's carries its own adjective on the battle ticket, the
// live header then names every nation on the field, and both say nothing where each side is one nation. Words only.
import { describe, expect, it } from 'vitest';
import { newCampaign, offers } from '../src/battle/ui/campaign';
import { LandBattle, landTicket, sampleTicket } from '../src/battle/land';
import { liveTicket, nationsOn } from '../src/battle/land/live';
import { NORMANDY, ticketOf } from '../src/battle/land/pieces';
import type { FieldTicket } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';

/** The ticket with every force's own adjective taken off it. */
const bare = (t: FieldTicket<LandPlace>): FieldTicket<LandPlace> => {
  const off = (s: typeof t.att) => ({ ...s, forces: s.forces.map(({ adj: _adj, ...f }) => f) });
  return { ...t, att: off(t.att), def: off(t.def) };
};

/** A campaign attack on a place at least two corps hold, one of them handed to an ally of the holder's at war with the attacker. */
function allied() {
  const g = newCampaign();
  for (const o of offers(g)) {
    const t = landTicket(g, o.corps, o.target);
    if (!t || t.def.forces.length < 2) continue;
    const lead = t.def.nat;
    const ally = Object.values(g.nations).find((n) => n.id !== lead && n.id !== t.att.nat && n.alive && !!n.adj);
    const c = g.corps.find((x) => x.id === t.def.forces[t.def.forces.length - 1].corps);
    if (!ally || !c) continue;
    const g0 = structuredClone(g), one = landTicket(g0, o.corps.map((x) => g0.corps.find((y) => y.id === x.id)!), g0.regions[o.target.id])!;
    c.nat = ally.id;
    const att = g.nations[t.att.nat];
    att.atWar = [...new Set([...att.atWar, ally.id])];
    ally.atWar = [...new Set([...ally.atWar, t.att.nat])];
    const two = landTicket(g, o.corps, o.target);
    if (two && new Set(two.def.forces.map((f) => f.nat)).size > 1) return { g, one, two, lead, ally };
  }
  throw new Error('no campaign attack found on a place two corps hold');
}

describe("the replay map's nations (release 2)", () => {
  it('a side of one nation carries no adjective of its own, and the header no nations', () => {
    const { one } = allied();
    expect([...one.att.forces, ...one.def.forces].some((f) => 'adj' in f)).toBe(false);
    expect(nationsOn(one)).toBeNull();
    expect('nations' in liveTicket(one, { me: 'att' }).header()).toBe(false);
    expect(nationsOn(ticketOf(NORMANDY, 11))).toBeNull();
    // (the practice armies are no nation's: "Your" and "Enemy" on their sides, no more)
    expect('nations' in liveTicket(sampleTicket('plains', 2), { me: 'att' }).header()).toBe(false);
  });

  it("an ally's corps carries its own adjective, and the header names every nation on the field", () => {
    const { g, two, lead, ally } = allied();
    for (const f of two.def.forces) expect(f.adj).toBe(f.nat === lead ? undefined : g.nations[f.nat].adj);
    expect(two.def.forces.some((f) => f.nat === ally.id && f.adj === ally.adj)).toBe(true);
    const head = liveTicket(two, { me: 'att' }).header() as { nations?: Record<string, string>; blocks: { nat: string }[] };
    expect(head.nations).toEqual({ [ally.id]: ally.adj, [lead]: two.def.adj, [two.att.nat]: two.att.adj });
    // (every block's nation is in it)
    for (const b of head.blocks) expect(head.nations![b.nat]).toBeTruthy();
  });

  it('nothing in the fight reads it: the same battle, blow for blow, with it and without', () => {
    const { two } = allied();
    const fight = (t: FieldTicket<LandPlace>): string => {
      const b = new LandBattle(t);
      for (const s of ['att', 'def'] as const) b.command({ do: 'auto', side: s, on: true }, s);
      for (let i = 0; i < 6000 && !b.over; i++) b.step();
      return JSON.stringify([b.t, b.over, b.units.map((u) => [u.id, u.nat, u.x, u.y, u.str, u.state])]);
    };
    expect(fight(two)).toBe(fight(bare(two)));
  });
});
