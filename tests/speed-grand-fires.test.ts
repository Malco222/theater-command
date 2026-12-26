// What burning fields cost a land battle (row fieldfires of the thread "Make land battles grand and epic", 26 December
// 2026: ripe wheat and dry grass that catch fire round burning tanks). The flames and their smoke are one mesh,
// "LandFieldFires", the black ground one mesh "LandBurnt" for each 32 m that has burned. The row is on, with farfront
// and battlesmoke, for the update after Saturday 26 December's, and its price on the MacBook Air decides whether it stays.
// The speed thread's budgets, 0.4 ms of the graphics chip in the general's view and 0.6 ms in the film's, are for all
// three rows together. night-speed.sh's piece speed-grandfires-pro flies the grand pieces' battle once more under four
// eyes round its fires, hides the flames and smoke, the black ground, and all four kinds of mesh in turns, and
// grandprice.py --fires tells the prices.
// Held here: it flies by name only and only in a game that has the row; its eyes stand inside the fight and look at the
// places where fields burn with the battle's own seed; the reader tells prices put into made-up logs, says by how much a
// view is over, leaves out an eye before which nothing burned, and says NO READING where no eye had a fire or the row
// was off. (A place found in the film maker's pictures showed no fire in the game's own version of the battle: which
// shell sets a field on fire goes by the seed, and the film maker had thrown other dice. And a fight in the cloud without
// the rules the game ships burns other fields than the game's own: the eyes stood by those for a night.)
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const word = (name: string): string => {
  const found = night.match(new RegExp(`^${name}="([^"]+)"`, 'm'));
  expect(found, name).not.toBeNull();
  return found![1].replace(/\$(\w+)/g, (_, inner: string) => word(inner));
};
const eyes = (): number[][] => word('GRANDFIRES').split(',').map((e) => e.split('/').map(Number));
/** Where fields catch in Prokhorovka's live battle, seed 17, as it was fought in the cloud on 26 December with every rule
 * the game ships (it ends at battle second 231): x, y, the battle second. */
const FIELDS = [[1274, 1393, 30], [1606, 621, 45], [1774, 1189, 165], [2050, 962, 165]];

type How = {
  /** ms of the chip in each eye: [the flames and smoke, the black ground, the skyline and the banks] */
  costs: number[][];
  /** how far the chip swings from window to window, ms either way, with no beat of its own (every fourth window hides all) */
  swing?: number; row?: boolean; lit?: number[][]; own?: number;
};

/** A made-up flight in the game's own words. */
function flown(how: How): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 29, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  const asked = word('FIRETURNS');
  const sets = asked.split('|').map((t) => ({ name: t.split(':')[0], kinds: t.includes('ProbeHide=') ? t.split('ProbeHide=')[1] : '' }));
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandEyes=${word('GRANDFIRES')} -TheaterR2With=farfront,battlesmoke,fieldfires -TheaterLookTime=${asked} -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1`);
  line('Speed: the machine: heat moderate (2 of 4)');
  line('Land battle look: the war beyond the field ("farfront") laid, 23 pieces, its size 0.71; the smoke over the fight ("battlesmoke") on; one sees 5200 m; in 2.4 ms.');
  if (how.row ?? true) line('Land battle look: ripe corn and dry grass can catch fire ("fieldfires"): 5 fires at the most, 3 of them from shells.');
  const lit = (how.row ?? true) ? (how.lit ?? FIELDS) : [];
  let slot = 0;
  let n = 0;
  let told = 0;
  eyes().forEach((e, k) => {
    for (; told < lit.length && lit[told][2] < e[0]; told += 1) line(`Land battle look: a field has caught fire at ${lit[told][0]}, ${lit[told][1]} (${lit[told][2].toFixed(1)} s of the battle; ${told + 1} so far)`);
    const place = `placed eye 0${k}`;
    line(`Land battle: ${place} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2, slot += 1) { // (a battle second lasts two real ones)
      const set = slot % 2 === 0 ? sets[0] : sets[1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
      const hid = [set.kinds.includes('LandFieldFires'), set.kinds.includes('LandBurnt'), set.kinds.includes('LandFarWar') && set.kinds.includes('LandBanks')];
      if (set.kinds) {
        at += 20;
        line(`Speed probe: tc.Speed.ProbeHide "${set.kinds}" hid ${hid.filter(Boolean).length} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
        at -= 20;
      }
      at += 2000;
      n += 1;
      const chip = 18 + 0.01 * n + (how.swing ?? 0) * (((n * 7919) % 101) / 50 - 1) - hid.reduce((sum, is, j) => sum + (is ? how.costs[k][j] : 0), 0);
      line(`Whole look timing: window ${n}, ${set.name}: ${(1000 / Math.max(chip, 16.7)).toFixed(1)} frames a second (game 6.10 ms, draw 14.00 ms, graphics chip ${chip.toFixed(2)} ms), 58 frames timed, 0 longer than 0.1 s left out`);
      if (how.own !== undefined && s % 6 === 4) line(`Speed: ms a frame (jobs inside others are counted in both): LandTick 4.10 (worst 9.0), LandWar 0.11 (worst 0.4), LandFields ${how.own.toFixed(2)} (worst 1.7), LandEye 0.05 (worst 0.2)`);
    }
    line(`Land battle: ${place} done at ${(e[0] + e[1]).toFixed(1)} s: 3 stills`);
    at += 1000;
  });
  return `${lines.join('\n')}\n`;
}

function read(log: string): string {
  const path = join(mkdtempSync(join(tmpdir(), 'grandfires-')), 'speed-grandfires-pro.log');
  writeFileSync(path, log);
  const ran = spawnSync('python3', ['-I', `${tools}/grandprice.py`, '--fires', path], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('what burning fields cost a land battle (speed-grandfires-pro)', () => {
  it('flies by name only, on the grand pieces\' launch, and only in a game that has the row', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list![1]).not.toContain('speed-grandfires');
    expect(night).toMatch(/^#   speed-grandfires-pro 7 min  BY NAME ONLY/m);
    const asks = night.slice(night.indexOf('  speed-grandwar-pro|speed-grandworst-pro|speed-grandfires-pro) if'), night.indexOf('else once "$NOW$n" grandwar "$n"; fi;;'));
    expect(asks).toContain('elif [ "$n" = speed-grandfires-pro ]; then if has \'"fieldfires"\' Release2Ship.cpp && has \'TEXT("LandFieldFires")\' Battle/LandBattleWar.cpp; then once "$NOW$n" grandwar "$n" "$GRANDFIRES" --fires farfront,battlesmoke,fieldfires "$FIRETURNS" 20; else out ');
    // (each mesh by the name the game hangs it under; all four kinds every second hidden turn, since the budgets are for the
    // three rows together and an eye holds only ten to fifteen hidden windows)
    const all = 'all:tc.Speed.ProbeHide=LandFarWar+LandBanks+LandFieldFires+LandBurnt';
    expect(word('FIRETURNS')).toBe(`base|${all}|fires:tc.Speed.ProbeHide=LandFieldFires|${all}|burnt:tc.Speed.ProbeHide=LandBurnt`);
  });

  it('places two eyes close to a fire and two at the general\'s height, each on a field that burns by then', () => {
    const found = eyes();
    expect(found).toHaveLength(4);
    let free = 0;
    for (const [from, secs, x, y, up, lookX, lookY] of found) {
      expect(2 * secs).toBeGreaterThanOrEqual(60); // (four rounds of turns, 16 real seconds each)
      expect(from).toBeGreaterThanOrEqual(free);
      free = from + secs + 4;
      const near = FIELDS.filter(([fx, fy, s]) => s < from && Math.hypot(fx - lookX, fy - lookY) < 50); // (a fire creeps with the wind)
      expect(near.length, `${lookX}, ${lookY}`).toBeGreaterThan(0);
      const off = Math.hypot(x - lookX, y - lookY);
      expect(up === 9 ? off > 20 && off < 60 : up === 70 && off > 140 && off < 160, `${x}, ${y}, ${up}: ${off}`).toBe(true);
    }
    expect(found.map((e) => e[4])).toEqual([9, 9, 70, 70]);
    expect(free - 4).toBeLessThanOrEqual(231 - 3);
  });

  it('tells the flames, the black ground and all of it in each view, how near a field burned, and the game thread\'s share', () => {
    const out = read(flown({ costs: [[0.31, 0.04, 0.12], [0.28, 0.03, 0.12], [0.1, 0.05, 0.06], [0.1, 0.05, 0.09]], own: 0.14 }));
    expect(out).toContain('WHAT BURNING FIELDS COST CLOSE TO THEM AND FROM HIGH UP');
    expect(out).toContain('the budget for all of it together: 0.4 in the general\'s view, 0.6 in the film\'s');
    expect(out).toContain('a field was lit 39 m from what it looks at, at battle second 45; the game\'s own thread spent 0.14 ms a frame on the fires, 1.7 in its worst');
    expect(out).toMatch(/      fires  fieldfires  \+0\.3\d give or take 0\.0\d  a price  \(the flames and smoke of burning fields; \d pairs\)/);
    expect(out).toMatch(/      burnt  fieldfires  \+0\.0\d give or take/);
    expect(out).toMatch(/      all    all three   \+0\.4\d give or take/);
    expect(out).toMatch(/== THE BUDGET, where fields burn: the film's view \(eyes 00 and 01 together\) WITHIN 0\.6 ms: 0\.4\d give or take 0\.0\d; the general's view \(eyes 02 and 03 together\) WITHIN 0\.4 ms: 0\.2\d give or take 0\.0\d\. Look at each eye's still first/);
    expect(out).not.toMatch(/OVER/);
  });

  it('says by how much a view is over, for the land thread to thin the smoke', () => {
    const out = read(flown({ costs: [[1.1, 0.04, 0.12], [0.9, 0.03, 0.12], [0.1, 0.05, 0.06], [0.1, 0.05, 0.09]] }));
    expect(out).toMatch(/the film's view \(eyes 00 and 01 together\) OVER 0\.6 ms: 1\.1\d give or take 0\.0\d, 0\.5\d too much/);
    expect(out).toMatch(/the general's view \(eyes 02 and 03 together\) WITHIN 0\.4 ms/);
    expect(out).toContain('Tell the land thread by how much it is over: it thins the smoke near the lens first.');
  });

  it('judges nothing where the chip swings more than the budget is wide', () => {
    const out = read(flown({ costs: [[0.31, 0.04, 0.12], [0.28, 0.03, 0.12], [0.1, 0.05, 0.06], [0.1, 0.05, 0.09]], swing: 0.6 }));
    expect(out).toMatch(/NOT TO BE TOLD against/);
    expect(out).not.toMatch(/ OVER /);
  });

  it('leaves out an eye before which nothing burned, and reads nothing where no eye had a fire or the row was off', () => {
    const costs = [[0.3, 0.04, 0.1], [0.3, 0.03, 0.1], [0.1, 0.05, 0.06], [0.1, 0.05, 0.09]];
    // (the shell that lit the field at 1606, 621 lit nothing on the Mac)
    const less = read(flown({ costs, lit: FIELDS.filter((f) => f[0] !== 1606) }));
    expect(less).toContain('NO FIELD BURNED within 120 m of what it looks at: it prices no fire and is left out below');
    expect(less).toMatch(/the film's view \(eye 00\) WITHIN 0\.6 ms/);
    expect(read(flown({ costs, lit: [] }))).toMatch(/NO READING: 0 fields caught fire \(none\) and none within 120 m/);
    expect(read(flown({ costs, lit: [[400, 400, 90]] }))).toMatch(/NO READING: 1 field caught fire \(400, 400 at second 90\) and none within 120 m/);
    expect(read(flown({ costs, row: false }))).toMatch(/NO READING: the game does not say that its fields can catch fire/);
  });
});
