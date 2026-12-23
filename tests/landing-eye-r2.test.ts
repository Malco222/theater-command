// The landing card's line on what the player cannot see (release 2; the campaign playtest, 22 December 2026). Britain,
// April 1942, one corps for Nantes: "the enemy can bring about 1 division ... Your staff would expect to hold it", in
// green, with 14 divisions within reach of the beach. Two corps of them stood on his own map as a flag and a count, and
// the card took them, and all the dark ground behind them, for nobody. With 'The enemy under your fog' on the player's
// staff reckons as a computer's does (ashore.ts playersEye, staffknows.ts): what is counted counts, what is out of sight
// is guessed from the size of that army, and a staff that sees less than half of the ground promises nothing in green.
// The gate: with the switch off the card says what it always said; and on, it tells him nothing his map does not.
import { describe, expect, it } from 'vitest';
import { STRENGTH, ashoreSays, playersEye, reckon } from '../src/campaign/ashore';
import { addCorps, allied, atWar, createGame } from '../src/campaign/game';
import { SIGHT, setFog, sightOf } from '../src/campaign/intel';
import { saveGame } from '../src/campaign/save';
import { fieldCtrl } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { setStaffFog } from '../src/campaign/staffknows';
import type { Corps, Game, Region } from '../src/campaign/types';

const S = STRENGTH!;
const put = (g: Game, r: Region, divs: number): Corps => addCorps(g, 'GER', `Test Corps ${g.nextCorps}`, 'inf', divs, r.id, {});
/** Marches from a province over ground either side of Britain's war holds, as the reckoning counts them. */
function marches(g: Game, from: Region): Map<number, number> {
  const d = new Map([[from.id, 0]]);
  for (const id of d.keys()) {
    if (d.get(id)! >= S.months) continue;
    for (const j of g.regions[id].nb) { const c = fieldCtrl(g, g.regions[j]); if (!d.has(j) && (c === 'UK' || allied(g, 'UK', c) || atWar(g, 'UK', c))) d.set(j, d.get(id)! + 1); }
  }
  return d;
}

/** September 1939, Britain the player's, the fog on, Germany's field army off the map: the German harbour with most of the ground behind it dark. */
function harbour(on = true): { g: Game; P: Region; inland: Region[]; hidden: Region[]; force: Corps[] } {
  const g = startOpen(createGame(25, null));
  g.human = 'UK';
  setFog(g, true);
  if (on) expect(setStaffFog(g, true)).toBe(true);
  for (const c of g.corps) if (c.nat === 'GER' && !c.dead && c.kind !== 'fort' && !c.town) { const u = g.regions[c.reg].units; u.splice(u.indexOf(c), 1); c.dead = true; }
  g.corps = g.corps.filter((c) => !c.dead); // (the size of an army is counted from this list)
  const sight = sightOf(g, 'UK');
  for (const P of g.regions) {
    if (P.owner !== 'GER' || P.ctrl !== 'GER' || !P.port || !P.seas.length || P.overseas) continue;
    const d = marches(g, P);
    const inland = [...d.keys()].filter((id) => id !== P.id && atWar(g, 'UK', fieldCtrl(g, g.regions[id]))).map((id) => g.regions[id]);
    const hidden = inland.filter((r) => sight[r.id] === SIGHT.none);
    if (hidden.length < 4 || hidden.length <= inland.length / 2 || [...d.keys()].some((id) => g.regions[id].units.some((u) => u.nat === 'UK' || allied(g, 'UK', u.nat)))) continue;
    return { g, P, inland, hidden, force: g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && !c.town && g.regions[c.reg].owner === 'UK').slice(0, 5) };
  }
  throw new Error('no German harbour fits the test');
}
/** An air photograph of a province taken this month: it and the ground round it are seen. */
const photograph = (g: Game, r: Region): void => { g.intel.scout = { ...(g.intel.scout ?? {}), [r.id]: g.turn }; };

describe('the landing card and what nobody has seen', () => {
  it('with the switch off says what it always said, a hidden army counted as nobody', () => {
    const { g, P, hidden, force } = harbour(false);
    for (let k = 0; k < 10; k++) put(g, hidden[0], 6);
    expect(playersEye(g, 'UK', P)).toBeNull();
    const s = ashoreSays(g, force, P)!;
    expect(s.line).toBe(`No enemy army can reach ${P.name} by land within three months, by your reports.`);
    expect(s.tone).toBe('holds');
  });

  it('with it on guesses at the army out of his sight, and says how much of the ground he sees', () => {
    const { g, P, inland, hidden, force } = harbour();
    for (let k = 0; k < 60; k++) put(g, hidden[k % hidden.length], 6);
    const s = ashoreSays(g, force, P)!;
    expect(s.divs.theirs).toBeGreaterThan(3);
    expect(s.tone).toBe('lost');
    expect(s.line).toMatch(/^Within three months the enemy can bring about \d+ divisions against /);
    expect(s.line).toContain(`Your staff would not expect this force to be still ashore by then. That is partly a guess: you see only ${inland.length - hidden.length} of the ${inland.length} enemy provinces in reach. An agent or an air photograph there would tell you more.`);
    expect(s.warn!.text).toContain("against it, by your reports and your staff's guess, and you would have about");
    // With the fog lifted nothing is guessed.
    setFog(g, false);
    expect(ashoreSays(g, force, P)!.line).not.toMatch(/guess|you see/);
  });

  it('tells him nothing of where a hidden army stands: the line is the same wherever it is', () => {
    const a = harbour(), b = harbour();
    const far = b.g.regions.filter((r) => r.ctrl === 'GER' && r.owner === 'GER' && !marches(b.g, b.P).has(r.id) && sightOf(b.g, 'UK')[r.id] === SIGHT.none);
    expect(far.length).toBeGreaterThan(0);
    for (let k = 0; k < 20; k++) { put(a.g, a.hidden[0], 6); put(b.g, far[0], 6); }
    expect(ashoreSays(a.g, a.force, a.P)).toEqual(ashoreSays(b.g, b.force, b.P));
    // The truth is far apart.
    expect(reckon(a.g, 'UK', a.P, a.force)!.divs.theirs).toBeGreaterThan(1.5 * reckon(b.g, 'UK', b.P, b.force)!.divs.theirs);
  });

  it('counts an army he has only a flag and a number of, and one in full sight by his staff\'s estimate', () => {
    const { g, P, inland, hidden, force } = harbour();
    const before = ashoreSays(g, force, P)!.divs.theirs;
    for (let k = 0; k < 6; k++) put(g, hidden[0], 6);
    const eye = playersEye(g, 'UK', P)!;
    eye.sight[hidden[0].id] = SIGHT.glimpse;
    const seen = reckon(g, 'UK', P, force, 0, undefined, undefined, undefined, eye)!;
    expect(seen.corps).toBe(6);
    expect(seen.inland).toEqual({ all: inland.length, seen: inland.length - hidden.length + 1 });
    photograph(g, hidden[0]);
    const s = ashoreSays(g, force, P)!;
    expect(s.divs.theirs).toBeGreaterThan(before + 15);
    expect(s.tone).toBe('lost');
  });

  it('promises nothing in green where he sees less than half of the ground, and does where he sees it', () => {
    const { g, P, inland, force } = harbour();
    // Germany has no field army at all here: known only to be small.
    const dark = ashoreSays(g, force, P)!;
    expect(dark.chance).toBeGreaterThanOrEqual(S.sure);
    expect(dark.tone).toBe('even');
    expect(dark.line).toMatch(/Your staff would expect to hold it\. That is partly a guess: you see only \d+ of the/);
    expect(dark.warn).toBeUndefined();
    for (const r of inland) photograph(g, r);
    const lit = ashoreSays(g, force, P)!;
    expect(lit.tone).toBe('holds');
    expect(lit.line).toBe(`No enemy army can reach ${P.name} by land within three months, by your reports.`);
  });

  it('counts a report he has not checked, as his attack card does, on ground he sees and for countries at war with him', () => {
    const { g, P, inland, hidden, force } = harbour();
    for (const r of inland) photograph(g, r);
    const told = { nat: 'GER', reg: inland[0].id, corps: 3, divs: 12 };
    const without = ashoreSays(g, force, P)!;
    expect(ashoreSays(g, force, P, 'UK', [told])!.divs.theirs - without.divs.theirs).toBe(12);
    expect(ashoreSays(g, force, P, 'UK', [{ ...told, nat: 'SWE' }])).toEqual(without);
    g.intel.scout = {};
    told.reg = hidden[0].id;
    expect(ashoreSays(g, force, P, 'UK', [told])).toEqual(ashoreSays(g, force, P));
  });

  it('says so where its call turns on a report he has not checked', () => {
    const { g, P, inland, force } = harbour();
    for (const r of inland) photograph(g, r);
    put(g, inland[0], 1);
    const plain = ashoreSays(g, force, P)!;
    expect(plain.tone).toBe('holds');
    const told = { nat: 'GER', reg: inland[0].id, corps: 5, divs: 60 };
    const s = ashoreSays(g, force, P, 'UK', [told])!;
    expect(s.tone).toBe('lost');
    expect(s.line).toContain('still ashore by then. It turns on a report not yet checked: if that is false, your staff would expect to hold it.');
    // Lost either way, or well either way: nothing hangs on it.
    expect(ashoreSays(g, force, P, 'UK', [{ ...told, divs: 1 }])!.line).not.toContain('It turns on');
    for (let k = 0; k < 20; k++) put(g, inland[0], 6);
    expect(ashoreSays(g, force, P, 'UK', [told])!.line).not.toContain('It turns on');
  });

  it('counts the corps of his side near the beach only where they can walk to it over ground his side holds', () => {
    const { g, P, inland, force } = harbour();
    const alone = ashoreSays(g, force, P)!;
    const d = marches(g, P);
    const X = inland.find((r) => d.get(r.id) === 2 && !P.nb.includes(r.id))!;
    X.ctrl = 'UK';
    addCorps(g, 'UK', 'Far Corps', 'inf', 40, X.id, {});
    const R = reckon(g, 'UK', P, force, 0, undefined, undefined, undefined, playersEye(g, 'UK', P))!;
    expect(R.friends).toBe(0);
    expect(R.apart).toBe(40);
    const cut = ashoreSays(g, force, P)!;
    expect(cut.divs.ours).toBe(alone.divs.ours);
    expect(cut.line).toContain(`you would have about ${cut.divs.ours} divisions there. Another 40 divisions of your side are near, but with enemy ground between. Your staff `);
    // The province between them taken too, they can come, and nothing more is said of them.
    const between = X.nb.map((id) => g.regions[id]).find((r) => P.nb.includes(r.id) && inland.includes(r))!;
    between.ctrl = 'UK';
    const open = ashoreSays(g, force, P)!;
    expect(open.divs.ours).toBe(alone.divs.ours + 40);
    expect(open.line).not.toContain('enemy ground between');
    // A computer's staff reckons as it always has.
    between.ctrl = 'GER';
    expect(reckon(g, 'UK', P, force)!.friends).toBeGreaterThan(0);
    expect(reckon(g, 'UK', P, force)!.apart).toBeUndefined();
  });

  it('writes nothing into the war', () => {
    const { g, P, force } = harbour();
    const was = saveGame(g);
    ashoreSays(g, force, P);
    expect(saveGame(g)).toBe(was);
  });
});
