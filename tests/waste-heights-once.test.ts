// tc.Speed.HeightsOnce (the 3D game's campaign ground; waste, 25 December 2026). Every terrain of the campaign table
// read elevation.bin afresh and kept a list of its heights for itself, 5.1 MB: the map's own terrain, the world's
// coarse one and each fine sheet beyond Europe, of which up to 19 are kept standing or on the shelf.
//
// With the switch on the file is read once and every terrain reads the one list. That is the same ground only while
// what stands here holds: with the switch off each terrain still has a list of its own; MetresAt reads whichever list
// it is through one pointer and nothing else reads either; the pointer is set again at every building; no terrain is
// ever copied; the shared list is made by one thread and never written again; and the switch is read on the game's
// own thread. The heights and the painted bytes themselves are held against each other by Tools/ground_rivers/run.sh.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/ground_rivers';
const terrain = (): string => readFileSync(`${root}/Campaign/CampaignTerrain.cpp`, 'utf8');
const terrainHeader = (): string => readFileSync(`${root}/Campaign/CampaignTerrain.h`, 'utf8');
const map = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');

/** A source without its comment lines and the comments that end a line, each line without its indent. */
const bare = (source: string): string => source.split('\n')
  .map((line) => line.replace(/\s\/\/ .*$/, '').trim())
  .filter((line) => line !== '' && !line.startsWith('//')).join('\n');

/** From the line that opens a function to the first line that closes one at its own depth. */
const body = (source: string, firstLine: string, close: string): string => {
  const from = source.indexOf(firstLine);
  expect(from, firstLine).toBeGreaterThan(0);
  const till = source.indexOf(close, from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

describe('the map\'s file of heights is kept once for every sheet of ground (tc.Speed.HeightsOnce)', () => {
  it('the switch is off as it comes, is read on the game\'s own thread and handed to every terrain by value', () => {
    const actor = map();
    expect(actor).toMatch(/TAutoConsoleVariable<int32> CVarHeightsOnce\(\s*TEXT\("tc\.Speed\.HeightsOnce"\), 0,/);
    // (three makers, and what tc.Speed.GroundAhead made is held against: waste-ground-ahead.test.ts)
    expect(actor.match(/CVarHeightsOnce\./g)).toHaveLength(4);
    expect(actor.match(/CVarHeightsOnce\.GetValueOnGameThread\(\)/g)).toHaveLength(4);
    expect(actor).toContain('\t\tAsked.HeightsOnce = CVarHeightsOnce.GetValueOnGameThread();');
    expect(actor).toMatch(/\tTerrain\.Build\(Data, CVarHeightsOnce\.GetValueOnGameThread\(\)\);/);
    expect(actor).toMatch(/\tWorldTerrain\.BuildOver\(.*, 6\.0, true, CVarHeightsOnce\.GetValueOnGameThread\(\)\);/);
    expect(actor).toMatch(/const int32 HeightsOnceThen = CVarHeightsOnce\.GetValueOnGameThread\(\);\s*Sheet->Building = TheaterSpeed::ModelAside\(Quiet, \[[^\]]*\bHeightsOnceThen\b[^\]]*\]\(\)/);
    expect(actor).toMatch(/Sheet->Shape\.BuildOver\(.*, 1\.5, true, HeightsOnceThen\);/);
    // (no other terrain is built anywhere, and the terrain reads no console variable: it is built on other threads)
    expect(actor.match(/\.BuildOver\(/g)).toHaveLength(2);
    expect(actor.match(/\bTerrain\.Build\(/g)).toHaveLength(1);
    expect(terrain()).not.toMatch(/TAutoConsoleVariable|IConsoleManager|GetValueOn(Game|Any|Render)Thread/);
    // (and who hands in nothing gets a list of its own, as before: the map's cloud preview does)
    expect(terrainHeader()).toMatch(/void Build\(const FCampaignMapData& Data, int32 HeightsOnce = 0\);/);
    expect(terrainHeader()).toMatch(/void BuildOver\(.*, bool bLandFromHeights, int32 HeightsOnce = 0\);/);
  });

  it('a terrain sets which list it reads afresh each time it is built: its own with the switch off, the shared one with it on', () => {
    const code = bare(terrain());
    expect(bare(body(terrain(), '\nvoid FCampaignTerrain::LoadElevation(bool bShared)\n', '\n}\n'))).toBe([
      'void FCampaignTerrain::LoadElevation(bool bShared)',
      '{',
      'if (bShared)',
      '{',
      'const FMapHeights& Kept = SharedMapHeights();',
      'Elevation.Empty();',
      'ElevationWidth = Kept.Wide;',
      'ElevationHeight = Kept.High;',
      'Heights = Kept.Metres.GetData();',
      'return;',
      '}',
      'FMapHeights Own = ReadMapHeights();',
      'Elevation = MoveTemp(Own.Metres);',
      'ElevationWidth = Own.Wide;',
      'ElevationHeight = Own.High;',
      'Heights = Elevation.GetData();',
    ].join('\n'));
    // (asked for once, as a building begins, and from nowhere else)
    expect(code.match(/\bLoadElevation\(/g)).toHaveLength(2);
    expect(code).toMatch(/void FCampaignTerrain::BuildOver\([^\n]*\)\n\{\nconst double StartTime = FPlatformTime::Seconds\(\);\nLoadElevation\(HeightsOnce != 0\);/);
  });

  it('nothing but MetresAt reads the heights, through the one pointer, and nothing writes them after they are read', () => {
    const source = terrain();
    const rest = source.slice(source.indexOf('\nvoid FCampaignTerrain::LoadElevation('));
    const after = bare(rest.slice(rest.indexOf('\n}\n')));
    expect(after.match(/\bElevation\b/g)).toBeNull();
    expect(after.match(/\bHeights\b/g)).toHaveLength(1);
    expect(after).toContain('const int16* Row0 = Heights + Y0 * ElevationWidth + X0;\nconst int16* Row1 = Row0 + ElevationWidth;');
    expect(after).not.toMatch(/\b(SharedMapHeights|ReadMapHeights)\b/);
    // (the list is only ever lent out to be read)
    const header = bare(terrainHeader());
    expect(header).toContain('TArray<int16> Elevation;\nconst int16* Heights = nullptr;');
    expect(header.indexOf('private:')).toBeLessThan(header.indexOf('TArray<int16> Elevation;'));
    expect(header).not.toMatch(/\bfriend\b/);
  });

  it('the shared list is made by whichever thread asks first, whole, and is never changed', () => {
    const shared = bare(body(terrain(), '\tconst FMapHeights& SharedMapHeights()\n', '\n\t}\n'));
    expect(shared).toContain('static const FMapHeights Kept = []()\n{\nFMapHeights Read = ReadMapHeights();');
    expect(shared).not.toMatch(/ParallelFor|bLooked/);
    expect(shared.trimEnd().endsWith('return Kept;')).toBe(true);
    expect(bare(terrain()).match(/\bSharedMapHeights\(\)/g)).toHaveLength(2); // (itself, and LoadElevation's ask)
  });

  it('no terrain is copied: a copy would go on reading the first one\'s list', () => {
    const header = terrainHeader();
    expect(header).toContain('FCampaignTerrain(const FCampaignTerrain&) = delete;');
    expect(header).toContain('FCampaignTerrain& operator=(const FCampaignTerrain&) = delete;');
    // (nor kept where a list of them would move about: they stand by themselves, and in a fine sheet that is only pointed to)
    const files = (readdirSync(root, { recursive: true }) as string[]).filter((name) => /\.(h|cpp)$/.test(name));
    for (const name of files) {
      expect(readFileSync(`${root}/${name}`, 'utf8'), name).not.toMatch(/TArray<\s*(FCampaignTerrain|FFineSheet)\s*>|TMap<[^;]*,\s*(FCampaignTerrain|FFineSheet)\s*>|=\s*MoveTemp\((World)?Terrain\)/);
    }
  });

  it('the proof paints with the switch on, off and alone, and asks both kinds of terrain for every height', () => {
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    expect(run).toContain('-DPROOF_HAS_HEIGHTS');
    expect(run).toContain('for Switch in 7 0; do');
    expect(run).toContain('for Switch in 1 2 4; do');
    expect(run).toContain('0 heights -TheaterWorld -TheaterFar');
    const proof = readFileSync(`${tools}/rivers_proof.cpp`, 'utf8');
    expect(proof).toContain('#define PROOF_HEIGHTS(Switches) , (((Switches) >> 2) & 1)');
    expect(proof.match(/ PROOF_HEIGHTS\(Switches\)\);/g)).toHaveLength(3); // (Europe's, the coarse sheet's, a fine sheet's)
    expect(proof).toContain('HEIGHTS HOLD');
  });
});
