// What the grand land battle's two drawn looks cost (the thread "Make land battles grand and epic", 25 December 2026:
// row farfront, the war on the skyline beyond the field's edge, one mesh "LandFarWar"; row battlesmoke, the smoke of
// shells, guns and burning tanks gathered in banks, one mesh "LandBanks"). The speed thread gave both together 0.4 ms of
// the graphics chip a frame in the general's view and 0.6 ms in the film's. Two flights, with and without, cannot tell
// so little: two launches differ by some 2 ms from the fanless Mac's heat alone. night-speed.sh's piece
// speed-grandwar-pro flies ONE launch, Prokhorovka's live battle under four placed eyes, hides each mesh in turns and
// both, the launch's own picture between every two, and grandprice.py sets each view against its budget.
// Held here: the piece flies by name only and only in a game that has the rows and the probe; it turns the rows on
// beside everything that ships and types no trial list of its own; the four eyes stand on the field, one after another
// inside the fight as it was fought in the cloud, the general's twice and the film's twice, each long enough for five
// rounds of turns; the reader tells prices put into made-up logs, calls a view over only where it is sure, takes
// a view's eyes together, and says NO READING when the paint is missing, the rows are off or nothing was hidden.
// A second piece, speed-grandworst-pro, flies the same battle under four eyes that stand where the land thread counted
// the most of the picture covered by its cards (105 to 116 %, against 23 to 30 % on the field's mean): the same launch but for the eyes, the same reader with the word --worst, which changes what it
// says of an OVER there and nothing of what it counts.
// The seconds are the battle's, and one of them lasts two real ones. The fight ends at battle second 231 with every rule
// the game ships (26 December; the eyes of the day before stood in a fight without them, which lasted to 333), and an eye
// that is open when the fight ends never finishes: the battle's clock stands still 8 s later.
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
  return found![1];
};
const eyes = (name = 'GRANDEYES'): number[][] => word(name).split(',').map((e) => e.split('/').map(Number));

type How = {
  /** ms of the chip each mesh costs in an eye, by the eye's number: [the far war, the banks] */
  costs: number[][];
  swing?: number; paint?: boolean; far?: boolean; banks?: boolean; line?: boolean; turns?: string; cut?: number;
  /** the battle second at which the fight ends, told before the first eye it ends under */
  over?: number;
  /** the eyes' word in the night's script: the four where the armies meet unless those of the worst places are named */
  eyes?: string;
};

/** A made-up flight in the game's own words: the turns under the eyes, the base drifting as the Mac warms. */
function flown(how: How): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  const asked = how.turns ?? word('GRANDTURNS');
  const sets = asked.split('|').map((t) => ({ name: t.split(':')[0], kinds: t.includes('ProbeHide=') ? t.split('ProbeHide=')[1] : '' }));
  const far = how.far ?? true;
  const banks = how.banks ?? true;
  const paint = how.paint ?? true;
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none -TheaterLandEyes=${word(how.eyes ?? 'GRANDEYES')} -TheaterR2With=farfront,battlesmoke -TheaterLookTime=${asked} -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1`);
  line('Speed: the machine: heat moderate (2 of 4)');
  if (!paint) line('Land battle look: M_LandVeil is missing (run Tools/build_content.sh): no war on the skyline and no smoke lying over the field.');
  else if (how.line ?? true) line(`Land battle look: the war beyond the field ("farfront") ${far ? 'laid' : 'off'}, ${far ? 23 : 0} pieces, its size 0.71; the smoke over the fight ("battlesmoke") ${banks ? 'on' : 'off'}; one sees 5200 m; in 2.4 ms.`);
  let slot = 0;
  let n = 0;
  eyes(how.eyes).forEach((e, k) => {
    if (how.over !== undefined && how.over < e[0] + e[1] && !lines.some((l) => l.includes('over at'))) line(`Land battle (live): over at ${how.over.toFixed(1)} s: the attack holds 1 of 3`);
    const place = `placed eye 0${k}`;
    line(`Land battle: ${place} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    const [farCost, banksCost] = how.costs[k] ?? [0, 0];
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2, slot += 1) { // (a battle second lasts two real ones)
      const set = slot % 2 === 0 || sets.length < 2 ? sets[0] : sets[1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
      const hidFar = paint && far && set.kinds.includes('LandFarWar');
      const hidBanks = paint && banks && set.kinds.includes('LandBanks');
      if (set.kinds) {
        at += 20;
        line(`Speed probe: tc.Speed.ProbeHide "${set.kinds}" hid ${Number(hidFar) + Number(hidBanks)} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
        at -= 20;
      }
      at += 2000;
      n += 1;
      const chip = 15 + 0.01 * n + (how.swing ?? 0) * (n % 4 < 2 ? 1 : -1) - (hidFar ? farCost : 0) - (hidBanks ? banksCost : 0);
      line(`Whole look timing: window ${n}, ${set.name}: ${(1000 / Math.max(chip, 16.7)).toFixed(1)} frames a second (game 6.10 ms, draw 14.00 ms, graphics chip ${chip.toFixed(2)} ms), 58 frames timed, 0 longer than 0.1 s left out`);
    }
    if (how.cut !== k) line(`Land battle: ${place} done at ${(e[0] + e[1]).toFixed(1)} s: 2 stills`);
    at += 1000;
  });
  return `${lines.join('\n')}\n`;
}

function read(log: string, ...words: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'grandwar-'));
  const path = join(dir, words.includes('--worst') ? 'speed-grandworst-pro.log' : 'speed-grandwar-pro.log');
  writeFileSync(path, log);
  const ran = spawnSync('python3', ['-I', `${tools}/grandprice.py`, ...words, path], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('what the war on the skyline and the smoke over a long fight cost (speed-grandwar-pro)', () => {
  it('flies by name only, one launch, and only in a game that has the two rows and the probe', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-grandwar');
    expect(night).toMatch(/^#   speed-grandwar-pro  7 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('grandwar() {'), night.indexOf('\n# a campaign battle too big for the speed it is watched at'));
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    // (Prokhorovka's live battle as the graphics thread's far-paint pair flies it, nobody in command)
    expect(body).toContain('-TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none');
    // (the four eyes where the armies meet unless the piece hands it others)
    expect(body).toContain('grandwar() { local n="$1" eyes="${2:-$GRANDEYES}" how="${3:-}" rows="${4:-farfront,battlesmoke}" turns="${5:-$GRANDTURNS}" every="${6:-60}"');
    expect(body).toContain('"-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=$every');
    // (both rows on for this run beside everything that ships; a typed -TheaterLandTrial= would take the place of the
    // whole list of looks, and the price would be told on a bare field)
    expect(body).toContain('"-TheaterR2With=$rows"');
    expect(body).not.toContain('TheaterLandTrial');
    expect(body).toContain('"-TheaterLookTime=$turns" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1');
    expect(body).toContain('grandprice.py');
    // (a launch that priced nothing is not marked as flown)
    expect(body).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
    const asks = night.slice(night.indexOf('  speed-grandwar-pro|speed-grandworst-pro|speed-grandfires-pro) if'), night.indexOf('else once "$NOW$n" grandwar "$n"; fi;;'));
    expect(asks.length).toBeGreaterThan(300);
    expect(asks).toContain(`! has '"farfront"' Release2Ship.cpp || ! has '"battlesmoke"' Release2Ship.cpp || ! has 'TEXT("LandBanks")' Battle/LandBattleWar.cpp; then out `);
    expect(asks).toContain('! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out ');
  });

  it('hides each mesh by the name the game hangs it under, and both, the launch\'s own picture first', () => {
    expect(word('GRANDTURNS')).toBe('base|far:tc.Speed.ProbeHide=LandFarWar|banks:tc.Speed.ProbeHide=LandBanks|both:tc.Speed.ProbeHide=LandFarWar+LandBanks');
  });

  it('places four eyes on the field, one after another inside the fight, the general\'s view twice and the film\'s twice', () => {
    const found = eyes();
    expect(found).toHaveLength(4);
    let free = 0;
    for (const [from, secs, x, y, up, lookX, lookY, lookUp, lens] of found) {
      // (a placed eye holds at most 180 s; three turns with the base between take 12 real seconds a round, and a battle second
      // lasts two: five rounds)
      expect(2 * secs).toBeGreaterThanOrEqual(60);
      expect(secs).toBeLessThanOrEqual(180);
      expect(from).toBeGreaterThanOrEqual(free);
      free = from + secs + 4; // (the battle runs four times as fast between two eyes)
      // (Prokhorovka's field is 3000 by 2000 m; the attack starts at y 330 and meets the defence round 1550, 1150 to 1300)
      expect(x).toBeGreaterThan(1000);
      expect(x).toBeLessThan(2000);
      expect(y).toBeGreaterThan(200);
      expect(y).toBeLessThan(1000);
      expect(lookY).toBeGreaterThan(y + 300); // (looking with the attack, at the fight and the skyline behind it)
      expect(Math.abs(lookX - x)).toBeLessThan(200);
      expect(lookUp).toBeLessThanOrEqual(up + 2);
      expect(lens).toBeGreaterThanOrEqual(15);
      expect(lens).toBeLessThanOrEqual(60);
    }
    // (the battle fought in the cloud with every rule the game ships, seed 17, nobody in command, ended at second 231: the
    // last eye is done before)
    expect(free - 4).toBeLessThanOrEqual(231 - 3);
    const high = found.filter((e) => e[4] >= 30);
    const low = found.filter((e) => e[4] < 30);
    expect(high).toHaveLength(2);
    expect(low).toHaveLength(2);
    // (each view once early and once when smoke has gathered, from the same place)
    expect(high[0].slice(2)).toEqual(high[1].slice(2));
    expect(low[0].slice(2)).toEqual(low[1].slice(2));
    expect(high[1][0]).toBeGreaterThanOrEqual(high[0][0] + 100);
    expect(low[1][0]).toBeGreaterThanOrEqual(low[0][0] + 100);
  });

  it('tells each mesh\'s price in each view and keeps both views within their budgets where they are cheap', () => {
    const out = read(flown({ costs: [[0.06, 0.05], [0.18, 0.1], [0.06, 0.12], [0.1, 0.22]] }));
    expect(out).toContain('farfront laid, 23 pieces, battlesmoke on');
    expect(out).toContain("eye 00, the general's view, from battle second 50");
    expect(out).toContain("eye 01, the film's view, from battle second 96");
    const lines = out.split('\n');
    const turn = (eye: number, name: string) => {
      const from = lines.findIndex((l) => l.includes(`eye 0${eye},`));
      const found = lines.slice(from + 1, from + 4).find((l) => l.trim().startsWith(name));
      expect(found, `${eye} ${name}`).toBeDefined();
      return Number(found!.match(/([+-]\d+\.\d+) give or take/)![1]);
    };
    expect(turn(0, 'far')).toBeCloseTo(0.06, 1);
    expect(turn(1, 'far')).toBeCloseTo(0.18, 1);
    expect(turn(3, 'banks')).toBeCloseTo(0.22, 1);
    expect(turn(3, 'both')).toBeCloseTo(0.32, 1);
    expect(out.match(/      WITHIN the 0\.4 ms of the general's view/g)).toHaveLength(2);
    expect(out.match(/      WITHIN the 0\.6 ms of the film's view/g)).toHaveLength(2);
    expect(out).toMatch(/== THE BUDGET, over the whole fight: the general's view \(eyes 00 and 02 together\) WITHIN 0\.4 ms: 0\.1\d give or take 0\.0\d; the film's view \(eyes 01 and 03 together\) WITHIN 0\.6 ms: 0\.[23]\d give or take 0\.0\d\. Look at each eye's still first/);
    expect(out).not.toMatch(/      OVER |\) OVER |OVER for sure/);
  });

  it('calls a view over where one eye alone is over for sure, though the view\'s eyes together are not', () => {
    // (smoke that has gathered in front of a low lens: the grand thread's own trap, coats over coats)
    const out = read(flown({ costs: [[0.06, 0.05], [0.05, 0.05], [0.06, 0.12], [0.1, 1.3]] }));
    expect(out).toMatch(/      OVER the 0\.6 ms of the film's view: 1\.4\d give or take 0\.0\d \(hidden together\)/);
    expect(out).toMatch(/the general's view \(eyes 00 and 02 together\) WITHIN 0\.4 ms/);
    expect(out).toMatch(/OVER for sure in eye 03 alone \(1\.4\d\)\. The stills show what stood in each view\./);
  });

  it('calls a view over where all its eyes together are', () => {
    const out = read(flown({ costs: [[0.3, 0.3], [0.1, 0.1], [0.3, 0.4], [0.1, 0.1]] }));
    expect(out).toMatch(/the general's view \(eyes 00 and 02 together\) OVER 0\.4 ms: 0\.6\d give or take/);
    expect(out).toMatch(/the film's view \(eyes 01 and 03 together\) WITHIN 0\.6 ms/);
  });

  it('judges nothing where the chip swings more than the budget is wide, and tells more of a view\'s eyes together than of one', () => {
    const out = read(flown({ costs: [[0.06, 0.05], [0.1, 0.1], [0.06, 0.12], [0.1, 0.22]], swing: 0.5 }));
    expect(out).toMatch(/      NOT TO BE TOLD against the 0\.4 ms of the general's view/);
    expect(out).not.toMatch(/      OVER /);
    const one = Number(out.match(/the 0\.4 ms of the general's view: -?\d+\.\d+ give or take (\d+\.\d+)/)![1]);
    const two = Number(out.match(/\(eyes 00 and 02 together\) [A-Z ]+(?:against )?0\.4 ms: -?\d+\.\d+ give or take (\d+\.\d+)/)![1]);
    expect(two).toBeLessThan(one * 0.8);
  });

  it('says NO READING when the paint is missing, the rows are off, the game has no such line, or nothing was hidden', () => {
    const costs = [[0.1, 0.1], [0.1, 0.1], [0.1, 0.1], [0.1, 0.1]];
    expect(read(flown({ costs, paint: false }))).toMatch(/M_LandVeil IS MISSING on this Mac .* NO READING/);
    expect(read(flown({ costs, far: false, banks: false }))).toMatch(/NEITHER ROW WAS ON .* NO READING/);
    expect(read(flown({ costs, line: false }))).toMatch(/NO READING: the game has no line "Land battle look: the war beyond the field"/);
    expect(read(flown({ costs, turns: 'base' }))).toMatch(/NO READING: the launch hid nothing in turns/);
    const none = flown({ costs }).split('\n').filter((l) => !l.includes('placed eye')).join('\n');
    expect(read(none)).toMatch(/NO READING: no placed eye in this log/);
  });

  it('prices the one row that is on when the other is off, and says which mesh was not there', () => {
    const out = read(flown({ costs: [[0.06, 0.3], [0.18, 0.3], [0.06, 0.3], [0.1, 0.3]], banks: false }));
    expect(out).toContain('farfront laid, 23 pieces, battlesmoke OFF');
    expect(out.match(/      banks  battlesmoke NOT TOLD: its mesh is not in this battle/g)).toHaveLength(4);
    expect(out).toMatch(/      far    farfront    \+0\.1\d give or take/);
    expect(out).toMatch(/the film's view \(eyes 01 and 03 together\) WITHIN 0\.6 ms: 0\.1\d give or take/);
  });

  it('says so where the fight was over under an eye, whose last turns are of a field at rest', () => {
    const costs = [[0.06, 0.05], [0.1, 0.1], [0.06, 0.12], [0.1, 0.22]];
    expect(read(flown({ costs, over: 214 }))).toMatch(/THE FIGHT WAS OVER at second 214, under eye 03: its last turns are of a field at rest/);
    expect(read(flown({ costs, over: 400 }))).not.toContain('THE FIGHT WAS OVER');
  });

  it('flies the same battle once more where the two looks fill the picture, by name only (speed-grandworst-pro)', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list![1]).not.toContain('speed-grandworst');
    expect(night).toMatch(/^#   speed-grandworst-pro 7 min  BY NAME ONLY/m);
    // (the same questions of the game as the first piece, then the same launch with its own eyes and the reader's word)
    const asks = night.slice(night.indexOf('  speed-grandwar-pro|speed-grandworst-pro|speed-grandfires-pro) if'), night.indexOf('else once "$NOW$n" grandwar "$n"; fi;;'));
    expect(asks).toContain('elif [ "$n" = speed-grandworst-pro ]; then once "$NOW$n" grandwar "$n" "$GRANDWORST" --worst\n');
    const body = night.slice(night.indexOf('grandwar() {'), night.indexOf('\n# a campaign battle too big for the speed it is watched at'));
    expect(body).toContain('python3 -I "$b" ${how:+"$how"} "$O/eyes/$n.log"');
    // (the stills are counted against the eyes flown)
    expect(body).toContain("stills of the eyes ($(echo \"$eyes\" | tr ',' '\\n' | awk -F/ -v e=\"$every\" '{ s += int((2 * $2 - 0.5) / e) + 1 }");
    const found = eyes('GRANDWORST');
    expect(found).toHaveLength(4);
    let free = 0;
    for (const [from, secs, x, y, up, lookX, lookY, lookUp, lens] of found) {
      expect(2 * secs).toBeGreaterThanOrEqual(60);
      expect(secs).toBeLessThanOrEqual(180);
      expect(from).toBeGreaterThanOrEqual(free);
      free = from + secs + 4;
      // (the land thread's lens, and its gaze 400 m off along one of its twelve headings)
      expect(lens).toBe(40);
      expect(Math.hypot(lookX - x, lookY - y)).toBeGreaterThan(395);
      expect(Math.hypot(lookX - x, lookY - y)).toBeLessThan(405);
      // (the gaze is the count's own: 0.02 rad upward from the low place, 0.12 rad down from the high one)
      expect(up === 2.5 || up === 70).toBe(true);
      const tilt = Math.atan2(lookUp - up, Math.hypot(lookX - x, lookY - y));
      expect(tilt).toBeCloseTo(up < 30 ? 0.02 : -0.12, 2);
    }
    expect(free - 4).toBeLessThanOrEqual(231 - 3);
    const low = found.filter((e) => e[4] < 30);
    const high = found.filter((e) => e[4] >= 30);
    expect(low).toHaveLength(2);
    expect(high).toHaveLength(2);
    // (the places where the cards were counted to cover the most of the picture in this fight, by the grand thread's own
    // count of 26 December: 1.11 and 1.09 coats before battle second 130, 1.24 and 1.03 after 150; the field's mean is
    // 0.23 to 0.30)
    expect(low.map((e) => e.slice(2, 8))).toEqual([[1800, 1100, 2.5, 1800, 1500, 10], [1900, 1100, 2.5, 1900, 1500, 10]]);
    expect(high.map((e) => e.slice(2, 8))).toEqual([[1800, 1100, 70, 1800, 1500, 22], [1900, 1100, 70, 1900, 1500, 22]]);
    expect(found.map((e) => e[0] < 130)).toEqual([true, true, false, false]);
  });

  it('reads the worst places as it reads the others, and says whose an OVER there is (--worst)', () => {
    const dear = read(flown({ eyes: 'GRANDWORST', costs: [[0.1, 1.2], [0.05, 0.2], [0.1, 0.3], [0.05, 0.6]] }), '--worst');
    expect(dear).toContain('== THE SAME WHERE THE TWO LOOKS COVER MOST OF THE PICTURE');
    expect(dear).toContain('farfront laid, 23 pieces, battlesmoke on');
    expect(dear).toContain("eye 00, the film's view, from battle second 50");
    expect(dear).toContain("eye 03, the general's view, from battle second 198");
    expect(dear).toMatch(/      OVER the 0\.6 ms of the film's view: 1\.3\d give or take 0\.0\d \(hidden together\)/);
    expect(dear).toMatch(/      OVER the 0\.4 ms of the general's view: 0\.6\d give or take 0\.0\d \(hidden together\)/);
    expect(dear).toMatch(/      WITHIN the 0\.4 ms of the general's view: 0\.2\d give or take/);
    expect(dear).toMatch(/== THE BUDGET, where the two looks cover most of the picture: the film's view \(eyes 00 and 02 together\) OVER 0\.6 ms: 0\.[89]\d give or take 0\.0\d; the general's view \(eyes 01 and 03 together\) [A-Z ]+(?:against )?0\.4 ms/);
    expect(dear).toMatch(/OVER for sure in eye 00 alone \(1\.3\d\), eye 03 alone \(0\.6\d\)\. OVER here while speed-grandwar-pro is WITHIN is the land thread's to cure \(thinner smoke near the lens\), no word against the rows\./);
    expect(dear).not.toContain('over the whole fight');
    const cheap = read(flown({ eyes: 'GRANDWORST', costs: [[0.1, 0.3], [0.05, 0.1], [0.1, 0.2], [0.05, 0.2]] }), '--worst');
    expect(cheap).not.toMatch(/      OVER |\) OVER |OVER for sure/);
    expect(cheap.match(/      WITHIN the 0\.[46] ms/g)).toHaveLength(4);
    expect(cheap).toMatch(/Look at each eye's still first: these eyes should stand in the thick of the smoke, or they price less than the worst\./);
    // (the word changes what is said, not what is counted)
    const plain = read(flown({ eyes: 'GRANDWORST', costs: [[0.1, 0.3], [0.05, 0.1], [0.1, 0.2], [0.05, 0.2]] }));
    expect(plain).toContain('== WHAT THE WAR ON THE SKYLINE AND THE SMOKE OVER THE FIGHT COST');
    const figures = (text: string) => text.split('\n').filter((l) => l.startsWith('      ')).join('\n');
    expect(figures(plain)).toBe(figures(cheap));
    // (and it says NO READING there as elsewhere, so a launch that priced nothing is not marked)
    expect(read(flown({ eyes: 'GRANDWORST', costs: [], paint: false }), '--worst')).toMatch(/M_LandVeil IS MISSING on this Mac .* NO READING/);
  });
});
