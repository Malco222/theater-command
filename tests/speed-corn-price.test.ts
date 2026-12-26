// The thick grass where it weighs most (row thickgrass, one of Brian's sixteen looks of 25 December 2026, each to stay
// only if land battles stay smooth). The graphics thread counted Saturday's tree in the cloud
// (/mnt/project-files/art-waste/reports/saturday-looks.md, part 4): the row is lighter in triangles than the grass before
// it and sends nothing from the general's height, but its cards are see-through-tested, and a low eye inside Prokhorovka's
// standing corn sends 9.3 pictures of such dots for the corn alone, where Vinnitsa's corn (the looks pair's own eye) sends
// 2.6 to 3.8. night-speed.sh's two launches speed-cornwith-pro and speed-cornbare-pro stand in that corn under the count's
// two film shots and hide the grass in turns; lookprice.py reads them as it reads the six looks.
// Held here: the two launches differ by the row alone; the eyes are the count's, one after the other in the quiet first two
// minutes; the reader names the eyes as this flight's, tells a price put into made-up logs, and says plainly when the grass
// was not under an eye; such a launch ends unmarked.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const ship: string = readFileSync(`${root}/Source/TheaterCommand/Release2Ship.cpp`, 'utf8');

const word = (name: string): string => {
  const found = night.match(new RegExp(`(?:^|; )${name}="([^"]+)"`, 'm'));
  expect(found, name).not.toBeNull();
  return found![1];
};
const fn = night.slice(night.indexOf('cornturns() {'), night.indexOf("\n# what the far dressed men's plainer body saves the chip"));
const piece = night.slice(night.indexOf('  speed-cornwith-pro|speed-cornbare-pro) if'), night.indexOf('  speed-plainmen-vin|speed-plainmen-nor|speed-plainmen-ride)'));
const eyes = (): number[][] => word('CORNEYES').split(',').map((e) => e.split('/').map(Number));
const asked = (): string => `base|grass:tc.Speed.ProbeHide=${word('LOOKSGRASS')}`;

/** A made-up flight: base and grass in turns under the two eyes, the grass costing so many ms of the chip. */
function flown(withRow: boolean, cost: number, how: { gone?: boolean; cut?: boolean } = {}): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none -TheaterLandEyes=${word('CORNEYES')} -TheaterR2With${withRow ? '' : 'out'}=thickgrass -TheaterLookTime=${asked()} -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1`);
  line('Speed: the machine: heat moderate (2 of 4)');
  let n = 0;
  eyes().forEach((e, k) => {
    line(`Land battle: placed eye 0${k} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2) { // (a battle second lasts two real ones)
      const hid = n % 2 === 1;
      if (hid) {
        at += 20;
        line(`Speed probe: tc.Speed.ProbeHide "${word('LOOKSGRASS')}" hid ${how.gone ? 0 : 24} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
        at -= 20;
      }
      at += 2000;
      n += 1;
      const chip = 19 + (withRow ? cost : 0.6) + 0.004 * n + 0.04 * (n % 4 < 2 ? 1 : -1) - (hid && !how.gone ? cost : 0);
      line(`Whole look timing: window ${n}, ${hid ? 'grass' : 'base'}: ${(1000 / chip).toFixed(1)} frames a second (game 6.10 ms, draw 14.00 ms, graphics chip ${chip.toFixed(2)} ms), 96 frames timed, 0 longer than 0.1 s left out`);
    }
    if (!(how.cut && k === 1)) line(`Land battle: placed eye 0${k} done at ${(e[0] + e[1]).toFixed(1)} s: 2 stills`);
    at += 1500;
  });
  return `${lines.join('\n')}\n`;
}

function read(...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'cornprice-'));
  const paths = logs.map((text: string, i: number) => {
    const p = join(dir, `run-${i}.log`);
    writeFileSync(p, text);
    return p;
  });
  const run = spawnSync('python3', ['-I', `${root}/Tools/speed_night/lookprice.py`, `--views=${word('CORNVIEWS')}`, ...paths], { encoding: 'utf8' });
  expect(run.stderr).toBe('');
  expect(run.status).toBe(0);
  return run.stdout as string;
}

describe('the thick grass where it weighs most (speed-cornwith-pro, speed-cornbare-pro)', () => {
  it('flies by its name only, the two launches apart by the row alone', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
    expect(list).not.toContain('speed-cornwith-pro');
    expect(list).not.toContain('speed-cornbare-pro');
    expect(night).toMatch(/^#   speed-cornwith-pro, speed-cornbare-pro +4 min each +BY NAME ONLY \(25 Dec\) +THE THICK GRASS WHERE IT WEIGHS MOST/m);
    expect(piece).toContain('if [ "$n" = speed-cornbare-pro ]; then once "$NOW$n" cornturns "$n" "-TheaterR2Without=thickgrass"; else once "$NOW$n" cornturns "$n" "-TheaterR2With=thickgrass"; fi;;');
    expect(piece).toContain('! has \'"thickgrass"\' Release2Ship.cpp; then out "$n"');
    expect(ship).toContain('{ TEXT("thickgrass"), EKind::TrialWord,');
    expect(fn.match(/\bfly "\$D\/tool\/timed\.sh"/g)).toHaveLength(1);
    // (Prokhorovka's live battle as the grand pieces fly it, nobody in command, stopped at four minutes: the eyes are done by battle second 76)
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 240 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$CORNEYES" -TheaterLandEyesEvery=30 "$rows" "-TheaterLookTime=base|grass:tc.Speed.ProbeHide=$LOOKSGRASS" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1; c=$?');
    expect(fn).toContain('(this script judges no row)');
  });

  it('stands under the count\'s two film shots at man height, one after the other in the quiet first two minutes', () => {
    const list = eyes();
    expect(list).toHaveLength(2);
    // (film A: 1500/960 looking at 1500/1000, a 45 degree lens; film B: 1530/1010 looking at 1480/1030, a 40 degree lens; both 2.2 m up, looking at 1.2 m)
    expect(list[0].slice(2)).toEqual([1500, 960, 2.2, 1500, 1000, 1.2, 45]);
    expect(list[1].slice(2)).toEqual([1530, 1010, 2.2, 1480, 1030, 1.2, 40]);
    // (fifteen pairs an eye: a pair is base and grass, 2 real seconds each, and a battle second lasts two)
    for (const e of list) expect(Math.floor((2 * e[1]) / 4)).toBeGreaterThanOrEqual(15);
    expect(list[1][0]).toBeGreaterThanOrEqual(list[0][0] + list[0][1] + 4);
    // (done well before the limit, with a minute and more for the launch, the field and the stills)
    expect(2 * (list[1][0] + list[1][1])).toBeLessThanOrEqual(240 - 80);
    expect(word('CORNVIEWS').split('|')).toHaveLength(2);
  });

  it('tells the row\'s price in the corn, with the eyes named as this flight\'s', () => {
    const told = read(flown(true, 3.4), flown(false, 0.6));
    expect(told).toContain('at man height in the corn, looking up the field (eye 00): with the looks');
    expect(told).toContain('at man height in the corn, looking along it (eye 01): with the looks');
    expect(told).not.toContain("the general's height");
    expect(told.match(/grass +thickgrass +\+2\.8\d give or take 0\.\d\d {2}A PRICE {2}\(with 3\.[34]\d\+-0\.\d\d, without 0\.[56]\d\+-0\.\d\d; 1[67] and 1[67] pairs\)/g)).toHaveLength(2);
    expect(told).toMatch(/== AT MAN HEIGHT IN THE CORN, LOOKING UP THE FIELD, DEAREST FIRST: thickgrass 2\.8 ms/);
    // (2 frames a second at this view's 22.4 ms or so are about 1 ms)
    expect(told).toMatch(/2 frames a second are 1\.\d ms at this view's 22\.\d\./);
    for (const line of told.split('\n')) expect(line.length).toBeLessThanOrEqual(260);
    // (the first launch alone: the most the row can cost)
    const one = read(flown(true, 3.4));
    expect(one).toContain('ONE LAUNCH ALONE');
    expect(one.match(/grass +thickgrass +\+3\.[34]\d give or take 0\.\d\d {2}at the most/g)).toHaveLength(2);
  });

  it('says so where the new grass costs what the old did, or less', () => {
    const same = read(flown(true, 0.6), flown(false, 0.6));
    expect(same.match(/no price to be seen/g)).toHaveLength(2);
    expect(same).toContain('== NO LOOK HAS A PRICE TO BE SEEN in any of the views: this look costs nothing that these flights can tell from what it takes the place of');
    const less = read(flown(true, 0.3), flown(false, 0.6));
    expect(less.match(/cheaper than today's/g)).toHaveLength(2);
  });

  it('tells nothing where no grass stood under an eye or a launch was cut, and such a launch ends unmarked', () => {
    const gone = read(flown(true, 3.4, { gone: true }), flown(false, 0.6));
    expect(gone.match(/grass +thickgrass +NOT TOLD: its parts are not in this view's world/g)).toHaveLength(2);
    expect(gone).toContain('== NOTHING TOLD: no look\'s parts were found under any eye of these flights');
    expect(gone).not.toContain('NO LOOK HAS A PRICE');
    expect(read(flown(true, 3.4, { cut: true }), flown(false, 0.6))).toContain('CUT SHORT');
    expect(fn).toContain('case "$r" in *"NO READING"*|*"NOT TOLD"*|*"CUT SHORT"*|*"no such eye"*) echo "    $n: a launch that told nothing of the grass under an eye: not marked, to be flown again"; c=1;; esac; fi');
    // (an older reader beside the script would name these eyes as Vinnitsa's three)
    expect(fn).toContain('elif ! grep -q -- "--views=" "$b"; then echo "    $n: the lookprice.py at $b is an older one (no --views): take this script\'s own beside it"; c=1');
    expect(fn.trimEnd().endsWith('return $c; }')).toBe(true);
  });
});
