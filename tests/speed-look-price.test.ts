// Which of the new looks is the dear one (Brian's sixteen of 25 December 2026, each to stay only if land battles stay
// smooth). The night of 26 December flies the looks as a pair, "all in" and "all out": that says whether together they
// are too dear and not which of them is. night-speed.sh's two launches speed-lookswith-vin and speed-looksbare-vin hide
// what each of six looks draws in turns under three placed eyes, and lookprice.py says each look's own price: a part's
// cost with its look less what it costs without.
// Held here: the two launches differ by the six rows alone and hide the same parts; the names the probe is given are the
// game's own; the three eyes fit one after another inside the fight, long enough for three rounds of turns; the reader
// tells prices put into made-up logs, counts nothing while a part is not there yet, and says so when the heat differs.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const field: string = readFileSync(`${source}/Battle/LandField.cpp`, 'utf8');
const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const look: string = readFileSync(`${source}/Look/WholeLook.cpp`, 'utf8');

const word = (name: string): string => {
  const found = night.match(new RegExp(`(?:^|; )${name}="([^"]+)"`, 'm'));
  expect(found, name).not.toBeNull();
  return found![1];
};
/** The turns as the launch gets them, the script's own words filled in. */
const turns = (): string => ['LOOKSGRASS', 'WALLS', 'MARKS'].reduce((s, w) => s.replace(`$${w}`, word(w)), word('LOOKSTURNS'));
const kindsOf = (): Record<string, string[]> =>
  Object.fromEntries(turns().split('|').slice(1).map((t) => {
    const [name, sets] = [t.slice(0, t.indexOf(':')), t.slice(t.indexOf(':') + 1)];
    expect(sets.startsWith('tc.Speed.ProbeHide=')).toBe(true);
    return [name, sets.slice('tc.Speed.ProbeHide='.length).split('+')];
  }));
const eyes = (): number[][] => word('LOOKSEYE').split(',').map((e) => e.split('/').map(Number));

/** A made-up flight: the turns under the three eyes, each part's cost in ms of the chip, the base drifting as the Mac warms. */
function flown(withLooks: boolean, costs: Record<string, number>, how: { heat?: number; swing?: number; missing?: string[]; cut?: boolean } = {}): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 27, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  const asked = turns();
  const sets = asked.split('|').map((t) => ({ name: t.split(':')[0], kinds: t.includes('ProbeHide=') ? t.split('ProbeHide=')[1] : '' }));
  lines.push(`LogInit: Command Line: -windowed -TheaterLandSide=none -TheaterLandEyes=${word('LOOKSEYE')} -TheaterR2With${withLooks ? '' : 'out'}=${word('LOOKSROWS')} -TheaterLookTime=${asked} -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1`);
  line(`Speed: the machine: heat moderate (${how.heat ?? 2} of 4)`);
  let slot = 0;
  let n = 0;
  eyes().forEach((e, k) => {
    const place = `placed eye 0${k}`;
    line(`Land battle: ${place} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2, slot += 1) { // (a battle second lasts two real ones)
      const set = slot % 2 === 0 ? sets[0] : sets[1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
      // (tracks: none on the ground before the armour has crossed)
      const there = set.kinds !== '' && !(how.missing ?? []).includes(set.name) && !(set.name === 'tracks' && e[0] + s < 172);
      if (set.kinds) {
        at += 20;
        line(`Speed probe: tc.Speed.ProbeHide "${set.kinds}" hid ${there ? 40 : 0} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
        at -= 20;
      }
      at += 2000;
      n += 1;
      const chip = 21 + 0.01 * n + (how.swing ?? 0) * (n % 4 < 2 ? 1 : -1) - (there ? costs[set.name] : 0);
      line(`Whole look timing: window ${n}, ${set.name}: ${(1000 / chip).toFixed(1)} frames a second (game 9.10 ms, draw 20.00 ms, graphics chip ${chip.toFixed(2)} ms), 48 frames timed, 0 longer than 0.1 s left out`);
    }
    if (!(how.cut && k === 2)) line(`Land battle: ${place} done at ${(e[0] + e[1]).toFixed(1)} s: 2 stills`);
    at += 1500;
  });
  return `${lines.join('\n')}\n`;
}

function read(...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'lookprice-'));
  const paths = logs.map((text: string, i: number) => {
    const p = join(dir, `run-${i}.log`);
    writeFileSync(p, text);
    return p;
  });
  const run = spawnSync('python3', ['-I', `${root}/Tools/speed_night/lookprice.py`, ...paths], { encoding: 'utf8' });
  expect(run.stderr).toBe('');
  expect(run.status).toBe(0);
  return run.stdout as string;
}

const WITH = { ground: 3.2, grass: 0.9, sky: 0.4, river: 0.5, walls: 0.7, tracks: 0.6 };
const BARE = { ground: 2.0, grass: 0.5, sky: 0.9, river: 0, walls: 0.7, tracks: 0.2 };

describe('which of the new looks is the dear one (speed-lookswith-vin, speed-looksbare-vin)', () => {
  it('flies by its name only, the two launches apart by the six rows alone', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
    expect(list).not.toContain('speed-lookswith-vin');
    expect(night).toMatch(/^#   speed-lookswith-vin, speed-looksbare-vin +5 min each +BY NAME ONLY \(25 Dec\)/m);
    expect(night).toContain('looksturns "$n" "-TheaterR2Without=$LOOKSROWS"; else once "$NOW$n" looksturns "$n" "-TheaterR2With=$LOOKSROWS"; fi');
    const rows = word('LOOKSROWS').split(',');
    expect(rows).toEqual(['fieldrows', 'thickgrass', 'filmsky', 'riverwater', 'wallwork', 'trackprints']);
    for (const row of rows) expect(ship).toContain(`{ TEXT("${row}"), EKind::TrialWord,`);
  });

  it('gives the probe the names the game gives its parts', () => {
    const kinds = kindsOf();
    expect(Object.keys(kinds)).toEqual(['ground', 'grass', 'sky', 'river', 'walls', 'tracks']);
    expect(battle).toContain('const TCHAR* Part = TEXT("LandGround")');
    expect(battle).toContain('NewObject<UProceduralMeshComponent>(this, TEXT("LandFilmSky"))');
    expect(battle).toContain('TEXT("LandClouds")');
    expect(battle).toContain('TEXT("LandNearClouds")');
    expect(battle).toMatch(/NewObject<U\w+Component>\(this, TEXT\("LandRiver"\)\)/);
    expect(battle).toContain('TEXT("LandThing_%s_%d_%d"), *LandParts::Wide(Shape.Name), Kind, Shade');
    // (the clutter's own names, as LandField lists its bases)
    for (const kind of [...kinds.grass, 'LandThing_Reed'].filter((k) => k !== 'LandThing_Clut')) expect(field).toContain(`"${kind.replace('LandThing_', '')}"`);
    expect(field).toContain('"Clut0"');
    // (no part belongs to two turns: what one hides, no other does)
    const all = Object.entries(kinds).flatMap(([name, list]) => list.map((k) => ({ name, k })));
    for (const a of all) for (const b of all) if (a.name !== b.name) expect(a.k.startsWith(b.k)).toBe(false);
  });

  it('holds three eyes one after another inside the fight, three rounds of turns in each', () => {
    const list = eyes();
    expect(list).toHaveLength(3);
    list.forEach((e, k) => {
      expect(e).toHaveLength(9);
      if (k > 0) expect(e[0]).toBeGreaterThanOrEqual(list[k - 1][0] + list[k - 1][1] + 6); // (the game hurries between two eyes to within 6 s of the next)
      expect(Math.floor((2 * e[1]) / (2 * 2 * 6))).toBeGreaterThanOrEqual(3);
    });
    const last = list[2];
    expect(last[0] + last[1]).toBeLessThanOrEqual(244); // (the last eye of 24 December's noon-vin ended there)
    expect(night).toContain('-TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1; c=$?');
    expect(look).toContain('return Slot % 2 == 0 ? 0 : 1 + (Slot / 2) % (LookTimeSets.Num() - 1);');
  });

  it('tells each look its own price, the dearest first, and the fewest to take off', () => {
    const told = read(flown(true, WITH, { swing: 0.05 }), flown(false, BARE, { swing: 0.05, missing: ['river'] }));
    expect(told).toMatch(/ground {2}fieldrows +\+1\.2\d give or take 0\.\d\d {2}A PRICE|ground {2}fieldrows +\+1\.1\d give or take 0\.\d\d {2}A PRICE/);
    expect(told).toMatch(/sky +filmsky +-0\.[45]\d give or take 0\.\d\d {2}cheaper than today's/);
    expect(told).toMatch(/walls +wallwork +[+-]0\.0\d give or take 0\.\d\d {2}no price to be seen/);
    expect(told).toMatch(/river +riverwater +\+0\.[45]\d .*without not there/);
    // (tracks: nothing in the first two views, priced on the bank)
    expect(told.match(/tracks +trackprints NOT TOLD/g)).toHaveLength(2);
    expect(told).toMatch(/tracks +trackprints +\+0\.[34]\d give or take/);
    const bank = told.slice(told.indexOf('== LOW ON THE RIVER BANK'));
    expect(bank).toMatch(/DEAREST FIRST: fieldrows 1\.\d ms .*riverwater 0\.\d ms/);
    // (1.2 + 0.4 + 0.5 + 0.4 less the 0.5 the sky saves = 2.0, over the 0.9 or so that two frames a second are)
    expect(bank).toMatch(/2 frames a second are (0\.9|1\.0) ms at this view's 2\d\.\d\. The fewest to take off so that the rest stays within it: fieldrows \(leaves 0\.[789] ms\)/);
    for (const line of told.split('\n')) expect(line.length).toBeLessThanOrEqual(260);
  });

  it('finds nothing where nothing is, and minds the heat and a flight cut short', () => {
    const same = read(flown(true, BARE, { swing: 0.05 }), flown(false, BARE, { swing: 0.05 }));
    expect(same).toContain('NO LOOK HAS A PRICE TO BE SEEN');
    expect(same).not.toContain('A PRICE  (');
    const hot = read(flown(true, WITH, { heat: 3 }), flown(false, BARE, { cut: true }));
    expect(hot.match(/NOT AT THE SAME HEAT/g)).toHaveLength(3);
    expect(hot.match(/CUT SHORT/g)).toHaveLength(1);
    const one = read(flown(true, WITH));
    expect(one).toContain('ONE LAUNCH ALONE');
    expect(one).not.toContain('DEAREST FIRST');
    expect(read('LogInit: Command Line: -windowed\n')).toContain('NO READING: no placed eye');
  });
});
