// Two rules together (release 2): a landing promised at one shore of the Pacific (meeting.ts, war-shore-r2.test.ts), and
// "Taken islands keep a guard" (islekeep.ts, isle-keep-r2.test.ts). Where the only men in reach of a promised shore stay to
// guard an island they took, the ally's staff notes that, and the player reads it. The gate: with the guard rule off, or
// with nothing promised, the staff notes what it noted before; and the note moves nobody.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { beforeAll, describe, expect, it } from 'vitest';
import { hop, hopWatch } from '../src/campaign/ai';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { setIsleKeep } from '../src/campaign/islekeep';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import * as M from '../src/campaign/meeting';
import { noteShores, openPledges } from '../src/campaign/pledges';
import type { Game, Pledge } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

let first: string;
beforeAll(() => {
  const g = startOpen(createGame(3, 'UK'));
  for (const [a, b] of [['UK', 'JAP'], ['USA', 'JAP'], ['USA', 'GER']]) if (!atWar(g, a, b)) declareWar(g, a, b);
  g.turn = 40;
  // America's one force that may sail stands on Guam, an island it took back; nothing keeps it there but the rule.
  g.fleets = g.fleets.filter((f) => f.nat !== 'JAP');
  g.nations.USA.sealift = 3;
  g.byName['Guam'].prev = 'JAP';
  for (const c of g.corps) if (c.nat === 'USA') c.hold = c.reg !== g.byName['Guam'].id;
  // A strong Japanese force lies within a landing of it.
  for (const c of g.corps) if (c.nat === 'JAP' && c.reg === g.byName['Saipan'].id) c.dead = true;
  const truk = g.byName['Truk'];
  for (const c of g.corps.filter((x) => x.nat === 'JAP' && !x.dead && x.kind === 'inf').slice(0, 2)) { c.reg = truk.id; c.stay = undefined; c.town = undefined; }
  first = saveGame(g);
}, 120_000);

const id = (g: Game, name: string): number => g.byName[name].id;
function war(keep: boolean): Game { const g = loadGame(first)!; M.setMeeting(g, true); expect(setIsleKeep(g, keep)).toBe(true); return g; }
function promise(g: Game, name: string): Pledge {
  noteShores(g, 'USA', { [id(g, name)]: { quay: id(g, 'Guam'), n: 1, no: 'lift' } });
  const R = M.readingOf(g, 'USA'); R.fear = 0; R.loyal = 1;
  const x = [M.shoreAsk(g, id(g, name))], a = M.answer(g, 'USA', x);
  expect(M.shake(g, 'USA', x, a.yes ? [] : a.price ?? []), a.words).not.toBeNull();
  return openPledges(g, 'USA').find((v) => v.at === id(g, name))!;
}
function month(g: Game): string[] {
  const out: string[] = [];
  hopWatch.tell = (e) => { out.push(`${e.kind} ${e.from.name} > ${e.to.name}${e.why ? `: ${e.why}` : ''}`); };
  try { hop(g, 'USA', null); } finally { hopWatch.tell = null; }
  return out;
}

describe('Promised shores where a taken island keeps a guard', () => {
  it('guard rule off: the force sails for the shore it promised', () => {
    const g = war(false), v = promise(g, 'Saipan');
    expect(month(g)).toContain('land Guam > Saipan');
    expect(v.met).toBe(1);
  });
  it('guard rule on: it stays, and the player reads that it guards the island', () => {
    const g = war(true), v = promise(g, 'Saipan'), told = month(g);
    expect(told).toContain("aside Guam > Guam: the island's guard");
    expect(told.some((x) => x.startsWith('land Guam'))).toBe(false);
    expect(v.met).toBeUndefined();
    expect(M.shoreNow(g, 'USA', v.at!)).toMatchObject({ no: 'guard', quay: id(g, 'Guam'), n: 1 });
    expect(M.landingNow(g, v)).toMatch(/^1 corps could sail for it from Guam\. It says: "My men there guard an island we took/);
    expect(loadGame(saveGame(g))!.council!.shores).toEqual(g.council!.shores);
  });
  it('nothing promised: no shore is noted so', () => {
    const g = war(true);
    month(g);
    expect(Object.values(g.council?.shores?.USA?.at ?? {}).map((s) => s.no)).not.toContain('guard');
  });
  it('the enemy in reach gone: nobody is kept, and it sails', () => {
    const g = war(true), v = promise(g, 'Saipan');
    for (const c of g.corps) if (c.nat === 'JAP') c.dead = true;
    g.nations.JAP.sealift = 0;
    expect(month(g)).toContain('land Guam > Saipan');
    expect(v.met).toBe(1);
  });
});
