// The campaign map's sea like the real one (release 2, tc.Map.TrueSea; Brian, 23 December 2026: "i want this to look like a
// 3d movie production"). What the paint draws, that its two ends meet and that the paper map is as it was is proved with the
// real paint by Tools/true_sea/run.sh. Here: that it waits for his pick, that the old sea is still there and unchanged beside
// it, and that the Mac's steps and notes ask for things that are there.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8') as string;
const campaign = (name: string): string => at('Source', 'TheaterCommand', 'Campaign', name);
const sea = campaign('CampaignTrueSea.cpp');
const map = campaign('CampaignMapActor.cpp');
const paint = at('Tools', 'build_content.py');

describe('the switch', () => {
  it('is off in the game by itself, and on by his pick on the ship list, which names it', () => {
    expect(sea).toMatch(/TEXT\("tc\.Map\.TrueSea"\), 0,/);
    expect(at('Source', 'TheaterCommand', 'Release2Ship.cpp')).toMatch(/\{ TEXT\("truesea"\), EKind::Variable, TEXT\("Map: a sea like the real one"\), TEXT\("(?:[^"\\]|\\.)+"\), TEXT\("tc\.Map\.TrueSea"\), true, TEXT\("[^"]*ON by Brian's pick of 25 December 2026/);
  });

  it('can be tried for one launch, on or off', () => {
    expect(sea).toContain('TEXT("TheaterTrueSea=")');
    expect(sea).toContain('TEXT("TheaterTrueSea")');
  });

  it('leaves the old sea, its waves and the wakes as they were where it is off or its material is missing', () => {
    expect(map).toMatch(/bTrueSea = false;\s*SurfFromHere = 1\.0f;/);
    expect(map).toContain('bTrueSea ? TrueSea::SwellAt(CameraDistance) : 1.0f - FMath::SmoothStep(13000.0f, 20000.0f, CameraDistance)');
    const taken = map.slice(map.indexOf('if (TrueSea::On())'), map.indexOf('SeaMaterial = UMaterialInstanceDynamic::Create(SeaParent, this);'));
    expect(taken).toMatch(/if \(UMaterialInterface\* AsItLooks = TrueSea::Material\(\)\)\s*\{\s*SeaParent = AsItLooks;\s*bTrueSea = true;/);
    for (const name of ['Foam', 'Band']) expect(taken).toContain(`TEXT("${name}"), TrueSea::Wake${name}`);
    for (const name of ['Centre', 'Contrast', 'Sharp']) expect(taken).toContain(`TEXT("${name}"), TrueSea::Wake${name}`);
    expect(map.split('TrueSea::Wake')).toHaveLength(6); // (and nowhere else)
  });
});

describe('the content step', () => {
  it('makes the new material when it is missing, and the two pictures it needs are in the tree', () => {
    expect(paint).toMatch(/"M_SeaTrue" in REBUILD\.split\(","\) or not eal\.does_asset_exist\(f"\{MATERIALS\}\/M_SeaTrue"\)/);
    for (const name of ['T_MapSea', 'T_MapFoam']) {
      expect(paint).toContain(`sea_film_sheet("${name}", "true_sea", "make_sea_pictures.py")`);
      expect(existsSync(`unreal/TheaterCommand/Tools/true_sea/${name}.png`)).toBe(true);
    }
  });

  it('paints the wake\'s two colours, and breaks its foam up, by the names the map sets', () => {
    const wake = paint.slice(paint.indexOf('def build_wake():'), paint.indexOf('def build_flag():'));
    for (const name of ['Foam', 'Band']) expect(wake).toContain(`vector(m, "${name}"`);
    for (const name of ['Centre', 'Contrast', 'Sharp']) expect(wake).toContain(`scalar(m, "${name}"`);
  });
});

describe('what the Mac is asked to do', () => {
  const notes = at('Tools', 'map_feel', 'NOTES-truesea.md');
  const names = (file: string): string[] => (JSON.parse(readFileSync(`src/generated/${file}`, 'utf8') as string) as { regions: { name: string }[] }).regions.map((r) => r.name);

  for (const [file, places, count] of [['truesea.steps.txt', 'campaign-map.json', 12], ['truesea-world.steps.txt', 'world-whole.json', 7]] as const) {
    it(`numbers every step of ${file} above it and looks only at places on that map`, () => {
      const steps = at('Tools', 'map_feel', file);
      const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
      const known = new Set(names(places));
      expect(orders).toHaveLength(count);
      for (let i = 4; i <= count; i++) if (i !== 11 && i !== 12) expect(steps).toMatch(new RegExp(`^# 0*${i}(-\\d+)?: `, 'm'));
      const looks = orders.filter((l) => /^(look-at|pan-zoom)\t/.test(l));
      expect(looks).toHaveLength(count - 3);
      for (const order of looks) {
        const [, name] = order.match(/^[\w-]+\t(.+) (near|middle|far)$/)!;
        expect([name, known.has(name)]).toEqual([name, true]);
      }
      expect(notes).toContain(`\`${file}\``);
    });
  }

  it('names the words it is flown with, the content step, the proof and the log lines the game really writes', () => {
    for (const said of ['`-TheaterTrueSea`', '`-TheaterTrueSea=0`', '`TC_REBUILD=M_SeaTrue`', '`Tools/true_sea/run.sh`']) expect(notes).toContain(said);
    for (const said of ['dark water with the wind on it, and surf where it blows in', 'even blue, a pale line round the land']) {
      expect(notes).toContain(said);
      expect(sea).toContain(said);
    }
    for (const [, name] of notes.slice(notes.indexOf('## If it is only a little off'), notes.indexOf('## Send back')).matchAll(/`(?:-TheaterTrueSeaLook=)?([A-Z]\w+):[\d.]+`/g)) {
      expect(sea).toMatch(new RegExp(`TEXT\\("${name}:?=?"\\)|\\b${name}\\b`));
    }
  });
});
