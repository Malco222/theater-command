// Fog on raids (release 2, airfog.ts behind g.flags.rfog): what the high end of a forecast counts at a place that was
// never seen. Found 23 December 2026 while the pictures for "Scout before you raid" were made: with nothing seen near a
// place, or a place near it seen with no fighters in reach, the band counted no fighters at all, so Hamburg's card read
// "1 to 4%" of the bombers lost and a scouting flight then showed 19%. The high end now counts at least what the side
// has seen of the holder elsewhere (SkyKnown.guess), or airwar.json fog.fightersUnknown where it has seen nothing of him.
import { afterEach, describe, expect, it } from 'vitest';
import { AIRWAR, fighterReach, fightersInReach, km } from '../src/campaign/air';
import { knownDefence, setRaidFog, skyKnown } from '../src/campaign/airfog';
import { createGame, setWar } from '../src/campaign/game';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, previewRaid, raidTargetsFor, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const F = AIRWAR.fog;
const U = { ...F.fightersUnknown! };
afterEach(() => { F.fightersUnknown = { ...U }; });

type Book = Record<string, Record<number, number[]>>;
const bookOf = (g: Game): Book => ((g.intel as unknown as { airSeen?: Book }).airSeen ??= {});

/** The player's Britain at war with Germany in September 1939, fog on raids on, at the opening of his month, with nothing remembered. */
function britain(): Game {
  const g = startOpen(createGame(7, 'UK'));
  setWar(g, 'UK', 'GER');
  setRaidFog(g, true);
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
  bookOf(g).UK = {};
  return g;
}
/** German-held places out of Britain's sight that a raid can be ordered on, the nearest first as the list gives them. */
const unseen = (g: Game): number[] => { const S = sightOf(g, 'UK'); return raidTargetsFor(g, 'bomb').map((x) => x.id).filter((t) => g.regions[t].ctrl === 'GER' && S[t] !== SIGHT.full && !previewRaid(g, 'bomb', t).why); };
const sure = (g: Game, t: number): number => { const hi = knownDefence(g, 'UK', t, 'high'); return fightersInReach(g, t, 'UK').filter(hi.sure).reduce((s, f) => s + f.ftr, 0); };

describe('fog on raids: the high end at a place never seen', () => {
  it('with nothing of its holder seen anywhere, counts what such a country\'s places hold at most as a rule', () => {
    const g = britain();
    const t = unseen(g)[0];
    const k = skyKnown(g, 'UK', t);
    expect(k.ago).toBe(-1);
    expect(k.near).toBe(-1);
    expect(k.guess).toBe(U.industry);
    const hi = knownDefence(g, 'UK', t, 'high'), lo = knownDefence(g, 'UK', t, 'low');
    expect(hi.extra).toBe(Math.max(0, U.industry - sure(g, t)));
    expect(hi.blind).toBe(true);
    // The low end is as it was: only what is known for sure.
    expect(lo.extra).toBe(0);
    expect(lo.blind).toBeUndefined();
    // A country with no aircraft industry of its own in the record: the smaller figure.
    g.regions[t].ctrl = 'HUN';
    expect(skyKnown(g, 'UK', t).guess).toBe(U.small);
  });

  it('with its holder seen elsewhere with more, counts the most fighters last seen in reach of any one place he holds, however far', () => {
    const g = britain();
    const [t] = unseen(g);
    // The farthest German-held place from the target, far outside any fighter's reach of it.
    const far = g.regions.filter((r) => r.ctrl === 'GER' && r.id !== t).sort((a, b) => Math.hypot(b.x - g.regions[t].x, b.y - g.regions[t].y) - Math.hypot(a.x - g.regions[t].x, a.y - g.regions[t].y))[0];
    bookOf(g).UK[far.id] = [g.turn - 1, 420, 3, 1, 0];
    let k = skyKnown(g, 'UK', t);
    expect(k.near).toBe(-1);
    expect(k.guess).toBe(420);
    expect(knownDefence(g, 'UK', t, 'high').extra).toBe(Math.max(0, 420 - sure(g, t)));
    // A smaller sighting does not bring it under the rule's figure.
    bookOf(g).UK[far.id] = [g.turn - 1, 40, 1, 1, 0];
    expect(skyKnown(g, 'UK', t).guess).toBe(U.industry);
    bookOf(g).UK[far.id] = [g.turn - 1, 420, 3, 1, 0];
    // Another country's fighters say nothing of this one's, and a sighting too old to keep says nothing at all.
    const ita = g.regions.find((r) => r.ctrl === 'ITA')!;
    bookOf(g).UK = { [ita.id]: [g.turn - 1, 900, 5, 0, 0] };
    expect(skyKnown(g, 'UK', t).guess).toBe(U.industry);
    bookOf(g).UK = { [far.id]: [g.turn - F.forget, 420, 3, 1, 0] };
    expect(skyKnown(g, 'UK', t).guess).toBe(U.industry);
    // The place itself once seen: its own sighting is the knowledge, and nothing is guessed.
    bookOf(g).UK = { [t]: [g.turn - 1, 30, 1, 0, 0], [far.id]: [g.turn - 1, 420, 3, 1, 0] };
    k = skyKnown(g, 'UK', t);
    expect(k.fighters).toBe(30);
    expect(k.guess).toBe(0);
    expect(knownDefence(g, 'UK', t, 'high').blind).toBeUndefined();
  });

  it('a place near it seen with no fighters in reach is no proof that none reach this one', () => {
    const g = britain();
    const [t] = unseen(g);
    // A sighting right beside the target that showed no fighters: 'near' reads 0, as it did (Hamburg, with
    // Schleswig-Holstein in sight, in the war this was found in).
    const beside = g.regions.filter((r) => r.ctrl === 'GER' && r.id !== t).sort((a, b) => km(g, a.id, t) - km(g, b.id, t))[0];
    expect(km(g, beside.id, t)).toBeLessThanOrEqual(fighterReach(g, 'GER', t));
    bookOf(g).UK[beside.id] = [g.turn - 1, 0, 0, 0, 0];
    const k = skyKnown(g, 'UK', t);
    expect(k.near).toBe(0);
    // Places seen with nobody in reach do not bring the figure under the rule's: the high end still counts it.
    expect(k.guess).toBe(U.industry);
    expect(knownDefence(g, 'UK', t, 'high').extra).toBe(Math.max(0, U.industry - sure(g, t)));
    expect(knownDefence(g, 'UK', t, 'high').blind).toBe(true);
    // Seen elsewhere with more than the rule's figure: the high end counts those.
    const other = g.regions.filter((r) => r.ctrl === 'GER' && r.id !== t && r.id !== beside.id).sort((a, b) => km(g, b.id, t) - km(g, a.id, t))[0];
    bookOf(g).UK[other.id] = [g.turn - 1, U.industry + 160, 2, 0, 0];
    const k2 = skyKnown(g, 'UK', t);
    expect(k2.guess).toBe(U.industry + 160);
    expect(knownDefence(g, 'UK', t, 'high').extra).toBe(Math.max(0, Math.max(k2.near, k2.guess) - sure(g, t)));
    // And the forecast's range reaches at least as far as with that knowledge taken away.
    const wide = previewRaid(g, 'bomb', t).fog!.loss[1];
    delete bookOf(g).UK[other.id];
    expect(wide).toBeGreaterThanOrEqual(previewRaid(g, 'bomb', t).fog!.loss[1]);
  });

  it('says so in the ticket\'s own words, and never that such fighters were seen near the place', () => {
    const g = britain();
    const [t] = unseen(g);
    const p = previewRaid(g, 'bomb', t);
    const line = (label: string) => p.lines.find((l) => l.label === label)!;
    expect(line('Forces').value).toMatch(/known for sure; never seen, so reckoned at the worst: about [\d,]+( more)?$/);
    expect(line('Forces').value).not.toMatch(/last seen near it/);
    const reach = line('In range to intercept');
    if (/^Not scouted/.test(reach.value)) {
      expect(reach.value).toMatch(/^Not scouted, so reckoned at the worst: about .+ fighter squadrons?$/);
      expect(reach.effect).toMatch(/^It was never seen\. About [\d,]+ fighters may meet the raid, or far fewer: a scouting flight tells\.$/);
    } else expect(reach.effect).toMatch(/and the others reckoned at the worst, the place never having been seen: about [\d,]+ fighters may meet the raid\.$/);
    expect(p.fog!.band).toMatch(/^Losses forecast: \d+ to \d+% \(not scouted\)$/);
  });

  it('with the figures left out of the data it counts as it did: only what was seen near the place', () => {
    const g = britain();
    const [t] = unseen(g);
    delete F.fightersUnknown;
    const k = skyKnown(g, 'UK', t);
    expect(k.near).toBe(-1);
    expect(k.guess).toBe(0);
    const hi = knownDefence(g, 'UK', t, 'high');
    expect(hi.extra).toBe(0);
    expect(hi.blind).toBeUndefined();
  });
});
