// A campaign with a date that waits for a war he has not started (campaign-bridge.ts clockRow). The newcomer's night
// playtest of 26 December 2026: Japan of August 1941, its southern army on the quays, "Oil for the fleet" decided in ten
// months, and the chief's list spoke of Chungking alone.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own modules, as the other tests take them
import { readFileSync } from 'node:fs';
// @ts-ignore
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { declareWar } from '../src/campaign/game';
import { NIGHT } from '../src/campaign/nightpresses';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as any).TC;
const kept: string = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-03-southern-army-gathered.json.gz')).toString();
/** The same war so many months later, by the calendar alone. */
const at = (turn: number, change: (g: Game) => void = () => {}): { t: string; tip: string } | undefined => {
  const g = loadGame(kept)!;
  g.turn = turn;
  change(g);
  TC.load(saveGame(g));
  return (TC.view().todo as { t: string; tip: string }[]).find((r) => /CAMPAIGN: \d+ MONTHS? LEFT/.test(r.t));
};

describe('the list says when a campaign is nearly over', () => {
  beforeAll(() => { NIGHT.clock = true; });

  it('Japan reads it in the last twelve months, with who holds what and how its landing forces stand', () => {
    expect(at(21)).toBeUndefined();
    const row = at(22)!;
    expect(row.t).toBe('SHORT CAMPAIGN: 12 MONTHS LEFT');
    expect(row.tip).toMatch(/^The short campaign, Oil for the fleet: Hold Singapore, Manila, Batavia and Palembang by the end of May 1942\. This is decided in 12 months, and you are at peace with those who hold what it still asks for: /);
    expect(row.tip).toMatch(/Singapore \(the United Kingdom\)|Singapore, .*\(the United Kingdom\)/);
    expect(row.tip).toMatch(/Manila \(the United States\)/);
    expect(row.tip).toMatch(/That war is yours to start: open DIPLOMACY, which says what it would cost before you choose\./);
    expect(row.tip).toMatch(/Your landing forces for it stand ready: THE SOUTHERN ARMY says where each could land\.$/);
    expect(at(33)!.t).toBe('SHORT CAMPAIGN: 1 MONTH LEFT');
  }, 120000);

  it('not once the war is on, and not with its line switched off', () => {
    expect(at(24, (g) => { declareWar(g, 'JAP', 'UK'); declareWar(g, 'JAP', 'USA'); })).toBeUndefined();
    NIGHT.clock = false;
    try { expect(at(24)).toBeUndefined(); } finally { NIGHT.clock = true; }
    expect(at(24)).toBeDefined();
  }, 120000);

  // (The late wars of 26 December 2026: Germany, with Moscow taken, lost its long campaign as December 1945 was played out,
  // and nothing on the list had said that its time was running out.)
  it('with the war in hand it counts the last six months of a campaign that is half won, amber for the last three', () => {
    const war = (mine: string[]) => (g: Game): void => { declareWar(g, 'JAP', 'UK'); declareWar(g, 'JAP', 'USA'); for (const n of ['Singapore', 'Manila', 'Batavia', 'Palembang']) g.byName[n].ctrl = mine.includes(n) ? 'JAP' : 'UK'; };
    const three = war(['Manila', 'Batavia', 'Palembang']);
    expect(at(27, three)).toBeUndefined();
    const six = at(28, three) as { t: string; tip: string; tone?: number };
    expect(six.t).toBe('SHORT CAMPAIGN: 6 MONTHS LEFT');
    expect(six.tip).toBe('The short campaign, Oil for the fleet, is decided when May 1942 has been played: six months, this one counted. Still open: Singapore in your hands. Click to open GOALS.');
    expect(six.tone ?? 0).toBe(0);
    expect(at(31, three)).toMatchObject({ t: 'SHORT CAMPAIGN: 3 MONTHS LEFT', tone: 1 });
    expect(at(33, three)!.tip).toContain('May 1942 has been played: this is its last month.');
    // Not for one that is hardly begun, nor for one that only waits for its day.
    expect(at(31, war(['Manila']))).toBeUndefined();
    expect(at(31, war(['Singapore', 'Manila', 'Batavia', 'Palembang']))).toBeUndefined();
  }, 120000);
});
