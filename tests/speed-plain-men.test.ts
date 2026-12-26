// What the far dressed men's plainer body saves (the thread "Improve graphics while cutting waste", 25 December 2026:
// tc.Speed.PlainMen, 0 as it comes; 1 a plainer body, 0.63 of the points and 0.83 of the triangles of a dressed man's
// farthest size, is made as each set of men is first dressed and worn by men under 26 of the window's lines tall; 2
// made, worn by no one; live between 1 and 2). Its guess is 0.2 to 0.35 ms of the graphics chip a frame from the
// general's height. Two flights, with and without, cannot tell so little: two launches differ by some 2 ms from the
// fanless Mac's heat alone. night-speed.sh's pieces speed-plainmen-vin and speed-plainmen-nor each fly ONE launch that
// begins with 2 under two placed eyes at the general's height and turn the switch to 1 and back, the launch's own
// picture between every two; plainmen.py sets each worn window against the launch's own beside it.
// Held here: the pieces fly by name only and only in a game that has the switch; the launch begins with 2 and turns
// to 1, never from 0 (a launch begun with 0 gives the body only to sets dressed after the turn); the eyes stand on
// the field at the general's height, one after another inside the fight as it was fought in the cloud, each long
// enough for 25 pairs; the reader tells a gain put into a made-up log, calls none where there is none, says what
// the body does to the game thread, counts the men who wore it, and says NO READING where the game has no such
// line, no body was made, nobody wore one, or nothing was turned. Its error takes in that two neighbouring pairs
// share the window between them.
// A third piece, speed-plainmen-ride, is the hand-over to look at (asked by the land thread): Normandy twice, the
// switch at 1 and at 2 from the launch, one placed eye riding straight in over kneeling, firing men from twice the
// hand-over's distance to half of it, a still every second, no timing.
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
  const found = night.match(new RegExp(`(?:^|; )${name}="([^"]+)"`, 'm'));
  expect(found, name).not.toBeNull();
  return found![1];
};
const eyes = (name: string): number[][] => word(name).split(',').map((e) => e.split('/').map(Number));

type How = {
  /** ms of the chip the plainer body saves in an eye, by the eye's number */
  gains: number[];
  /** ms the game thread pays for it in an eye, by the eye's number */
  costs?: number[];
  swing?: number; eyes?: string; began?: number; turns?: string; line?: boolean; made?: boolean; wore?: boolean; tail?: boolean;
};

/** A made-up flight in the game's own words: the turns under the eyes, the base drifting as the Mac warms. */
function flown(how: How): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  const asked = how.turns ?? word('PLAINTURNS');
  const sets = asked.split('|').map((t) => t.split(':')[0]);
  const began = how.began ?? 2;
  const made = how.made ?? true;
  const wore = how.wore ?? true;
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none -TheaterLandEyes=${word(how.eyes ?? 'PLAINNOR')} -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.PlainMen=${began},tc.Speed.TidyAside=0 -TheaterLookTime=${asked} -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5`);
  line('Speed: the machine: heat moderate (2 of 4)');
  if (how.line ?? true) {
    const files = [['US_Rifleman', 348, 532, 514, 595], ['US_Gunner', 372, 580, 540, 640], ['GER_Rifleman', 348, 532, 514, 595]] as const;
    files.forEach(([name, points, was, tris, trisWas], k) => line(made
      ? `Land battle: the dressed men's set ${k} (${name}): a plainer far body of ${points} points for ${was}, ${tris} triangles for ${trisWas} (32 pieces, 5 in the finer cells, 0 left as they were)`
      : `Land battle: the dressed men's set ${k} (${name}): no plainer far body (too little to gain, or it could not be made), its far men as before: ${was} points, ${trisWas} triangles`));
    line("Land battle: the dressed men's set 3 (US_Torn): no plainer far body (men torn by a shell keep theirs), its far men as before: 540 points, 600 triangles");
    line(`Land battle: the far dressed men's plainer body (tc.Speed.PlainMen ${began}): made for ${made ? 3 : 0} of the 4 sets dressed now, ${made ? 3 : 0} of 4 in all; ${began === 1 ? "worn under 26 of the window's lines tall" : 'made, worn by no one (2)'}`);
  }
  let slot = 0;
  let n = 0;
  eyes(how.eyes ?? 'PLAINNOR').forEach((e, k) => {
    const place = `placed eye 0${k}`;
    line(`Land battle: ${place} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2, slot += 1) { // (a battle second lasts two real ones)
      const set = slot % 2 === 0 || sets.length < 2 ? sets[0] : sets[1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
      const worn = set === 'worn' && made && wore && (how.line ?? true);
      at += 2000;
      n += 1;
      const chip = 15 + 0.01 * n + (how.swing ?? 0) * (n % 4 < 2 ? 1 : -1) - (worn ? how.gains[k] ?? 0 : 0);
      const game = 6.1 + (worn ? how.costs?.[k] ?? 0 : 0);
      line(`Whole look timing: window ${n}, ${set}: ${(1000 / Math.max(chip, 16.7)).toFixed(1)} frames a second (game ${game.toFixed(2)} ms, draw 14.00 ms, graphics chip ${chip.toFixed(2)} ms), 88 frames timed, 0 longer than 0.1 s left out`);
      line(`Whole look timing: sent in window ${n}, ${set}: RHI thread 5.20 ms a frame, ${1210 + (worn ? 3 : 0)} draw calls`);
      if (s % 10 === 8) {
        // (the men's own line every 10 s: made and worn frames alike, so half of those who wore it)
        const tail = how.tail ?? (how.line ?? true) ? `; of the farthest ${made && wore ? 800 : 0} a frame in the plainer body (tc.Speed.PlainMen ${set === 'worn' ? 1 : began})` : '';
        line(`Land battle: dressed men a frame, near to far: 0, 2, 9, 1650; bones sent for 150 lines in 26 runs${tail}`);
      }
    }
    line(`Land battle: ${place} done at ${(e[0] + e[1]).toFixed(1)} s: 2 stills`);
    at += 1000;
  });
  return `${lines.join('\n')}\n`;
}

function read(log: string): string {
  const dir = mkdtempSync(join(tmpdir(), 'plainmen-'));
  const path = join(dir, 'speed-plainmen-nor.log');
  writeFileSync(path, log);
  const ran = spawnSync('python3', ['-I', `${tools}/plainmen.py`, path], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe("what the far dressed men's plainer body saves (speed-plainmen-vin, speed-plainmen-nor)", () => {
  it('flies by name only, one launch a battle, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-plainmen');
    expect(night).toMatch(/^#   speed-plainmen-vin  6 min  BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-plainmen-nor  6 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('plainmen() {'), night.indexOf('\n# the hand-over itself'));
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    // (the launch begins with the body made and worn by no one, and turns it to worn and back: never from 0, which
    // gives the body only to sets of men first dressed after the turn)
    expect(body).toContain('-TheaterSet=tc.Speed.PlainMen=2 "-TheaterLookTime=$PLAINTURNS" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5');
    expect(word('PLAINTURNS')).toBe('base|worn:tc.Speed.PlainMen=1');
    // (nobody in command: the battle runs under the eyes, and a turn shows only while it runs)
    expect(body).toContain('take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60');
    expect(body).not.toContain('TheaterLookTimeHold');
    // (a launch that priced nothing is not marked as flown)
    expect(body).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    const asks = night.slice(night.indexOf('  speed-plainmen-vin|speed-plainmen-nor|speed-plainmen-ride) if'), night.indexOf('  speed-grandwar-pro|speed-grandworst-pro) if'));
    expect(asks).toContain('if ! has "tc.Speed.PlainMen" Battle/LandClothPlain.cpp; then out "$n"');
    expect(asks).toContain('elif [ "$n" = speed-plainmen-nor ]; then once "$NOW$n" plainmen "$n" "$PLAINNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11\n');
    expect(asks).toContain('elif [ -e "$TICKET" ]; then once "$NOW$n" plainmen "$n" "$PLAINVIN" "-TheaterLandTicket=$TICKET"; else out "$n" "no ticket at $TICKET"; fi;;');
  });

  it("holds two eyes a battle at the general's height, one after another inside the fight, each long enough for 25 pairs", () => {
    // (the fights as fought in the cloud on 25 December: Vinnitsa's ends at second 256, Normandy's at 287; both fields 3000 by 2000 m)
    for (const [name, ends] of [['PLAINVIN', 256], ['PLAINNOR', 287]] as const) {
      const found = eyes(name);
      expect(found, name).toHaveLength(2);
      let free = 0;
      for (const [from, secs, x, y, up, lookX, lookY, lookUp, lens] of found) {
        expect(from).toBeGreaterThanOrEqual(free);
        free = from + secs + 4;
        // (a base and a worn window are 4 real seconds, and a battle second lasts two: 25 pairs and more under each eye)
        expect(secs).toBeGreaterThanOrEqual(50);
        expect(secs).toBeLessThanOrEqual(180);
        expect(up).toBe(70);
        expect(lookUp).toBe(2);
        expect(lens).toBeGreaterThanOrEqual(50);
        expect(lens).toBeLessThanOrEqual(60);
        for (const [a, most] of [[x, 3000], [lookX, 3000], [y, 2000], [lookY, 2000]]) {
          expect(a).toBeGreaterThanOrEqual(60);
          expect(a).toBeLessThanOrEqual(most - 60);
        }
        // (every man in the view is past the mark from there: the nearest ground in the picture is over 65 m off)
        expect(Math.hypot(lookX - x, lookY - y)).toBeGreaterThan(300);
      }
      expect(free - 4, name).toBeLessThanOrEqual(ends - 10);
    }
  });

  it('tells a gain put into a made-up log, eye by eye and together, and that the game thread pays nothing', () => {
    const out = read(flown({ gains: [0.3, 0.2], swing: 0.1 }));
    expect(out).toContain("== WHAT THE FAR MEN'S PLAINER BODY SAVES (tc.Speed.PlainMen), ms a frame (the game: made for 3 of 4 sets of men, 0.65 of the points and 0.86 of the triangles where made; the launch began with 2, the body made and worn by no one)");
    expect(out).toMatch(/eye 00, the general's view, from battle second 6 \(at 1450, 100, 70\.0 m up, looking at 1450, 800\): 15\.\d ms of the chip/);
    expect(out).toMatch(/      the chip         \+0\.3[01] give or take 0\.0\d  A GAIN  \(33 pairs; a plus is what the body saves\)/);
    expect(out).toMatch(/      the chip         \+0\.(?:19|20) give or take 0\.0\d  A GAIN  \(33 pairs/);
    expect(out.match(/      the game thread  [+-]0\.00 give or take 0\.00  nothing added/g)).toHaveLength(2);
    expect(out).toContain('RHI thread +0.00, +3 draw calls with it');
    // (the men's own line counts made and worn frames alike: twice as many wore it while it was worn)
    expect(out.match(/      the men a frame, near to far: 0, 2, 9, 1650 \(13 lines of the game's own\); of the farthest 1650, 800 a frame in the plainer body over made and worn frames alike: about 1600 wore it while it was worn/g)).toHaveLength(2);
    expect(out).toMatch(/== SO, the general's view \(eyes 00 and 01 together\): the plainer body saves \+0\.25 ms of the chip a frame, give or take 0\.0\d: A GAIN THE SPEED THREAD CAN READ; the game thread nothing added/);
  });

  it('calls no gain where there is none, and says what the body costs the game thread where it costs', () => {
    const none = read(flown({ gains: [0, 0], swing: 0.3 }));
    expect(none.match(/      the chip         [+-]0\.0\d give or take 0\.\d\d  no gain to be seen/g)).toHaveLength(2);
    expect(none).toMatch(/== SO, the general's view \(eyes 00 and 01 together\): the plainer body saves [+-]0\.0\d ms of the chip a frame, give or take 0\.\d\d: NO GAIN TO BE SEEN \(under twice its error: the bar for 1 by default is a gain that can be read\)/);
    const costly = read(flown({ gains: [0.3, 0.3], costs: [0.2, 0.2], swing: 0.1 }));
    expect(costly.match(/      the game thread  -0\.20 give or take 0\.00  IT COSTS 0\.20 ms THERE/g)).toHaveLength(2);
    expect(costly).toMatch(/A GAIN THE SPEED THREAD CAN READ; the game thread it costs 0\.20 ms there/);
    const dearer = read(flown({ gains: [-0.4, -0.4], swing: 0.1 }));
    expect(dearer).toMatch(/      the chip         -0\.(?:39|4[01]) give or take 0\.0\d  DEARER WITH IT/);
    expect(dearer).toMatch(/the plainer body saves -0\.40 ms of the chip a frame, give or take 0\.0\d: THE CHIP IS SLOWER WITH IT/);
  });

  it('gives an error that knows two neighbouring pairs share the window between them', () => {
    // (the made-up swing goes two windows up, two down: every pair is +swing or -swing in turn, a pair going against the
    // next, so the launch's own figure is under nothing and the error is the plain one: 0.3 over the root of 64 pairs less two)
    const out = read(flown({ gains: [0, 0], swing: 0.3 }));
    const err = Number(out.match(/the chip         [+-]0\.0\d give or take (0\.\d\d)/)![1]);
    expect(err).toBeGreaterThanOrEqual(0.05);
    expect(err).toBeLessThanOrEqual(0.06);
    // (pairs that go with their neighbours: the reader's own functions on pairs that climb and fall in long waves)
    const ran = spawnSync('python3', ['-I', '-c', [
      'import importlib.util, math',
      `s = importlib.util.spec_from_file_location("plainmen", "${tools}/plainmen.py"); m = importlib.util.module_from_spec(s); s.loader.exec_module(m)`,
      'wave = [dict(chip=[0.3 * math.sin(k / 3.0) for k in range(30)])]',
      'still = [dict(chip=[0.3 * (1 if k % 2 else -1) for k in range(30)])]',
      'a, b = m.swing(wave, "chip"), m.swing(still, "chip")',
      'print("%.2f %.2f %.2f %.2f" % (a[1], b[1], m.error(a, 30) / (a[0] / 30 ** 0.5), m.error(b, 30) / (b[0] / 30 ** 0.5)))',
    ].join('\n')], { encoding: 'utf8' });
    expect(ran.status, ran.stderr).toBe(0);
    const [goes, against, wider, same] = ran.stdout.trim().split(' ').map(Number);
    expect(goes).toBe(0.5); // (never over a half)
    expect(against).toBe(0); // (never under nothing)
    expect(wider).toBeGreaterThan(1.35);
    expect(same).toBe(1);
  });

  it('says NO READING where the game has no such line, made no body, nobody wore one, or nothing was turned', () => {
    expect(read(flown({ gains: [0.3, 0.3], line: false }))).toMatch(/NO READING: the game has no line "the far dressed men's plainer body" \(a game without tc\.Speed\.PlainMen, a launch that began with 0, or no land battle opened\)/);
    expect(read(flown({ gains: [0.3, 0.3], made: false }))).toMatch(/NO READING: NO PLAINER BODY WAS MADE for any of the 4 sets of men dressed \(men torn by a shell keep theirs; too little to gain, or it could not be made\)/);
    const nobody = read(flown({ gains: [0.3, 0.3], wore: false, swing: 0.2 }));
    expect(nobody).toMatch(/== NO READING: NOBODY WORE THE PLAINER BODY under these eyes/);
    expect(nobody).not.toContain('== SO,');
    expect(read(flown({ gains: [0.3, 0.3], turns: 'base' }))).toMatch(/NO READING: the launch did not turn the switch \(asked: base\)/);
    const noeye = flown({ gains: [0.3, 0.3] }).split('\n').filter((l) => !l.includes('placed eye')).join('\n');
    expect(read(noeye)).toMatch(/NO READING: no placed eye in this log/);
    // (a launch begun with 1 has no picture of "made, worn by no one": said in the head)
    expect(read(flown({ gains: [0.3, 0.3], began: 1 }))).toContain('the launch BEGAN WITH 1, NOT 2');
  });
});

describe('the hand-over to look at (speed-plainmen-ride)', () => {
  it('rides one eye straight in over the kneeling men, from twice the hand-over distance to half of it', () => {
    const found = eyes('PLAINRIDE');
    expect(found).toHaveLength(1);
    const [from, secs, x, y, up, lookX, lookY, lookUp, lens, toX, toY, toUp] = found[0];
    expect(found[0]).toHaveLength(12);
    // (the timed window's 878 lines: a man takes the body about 65 m off at the 50 degree lens)
    expect(lens).toBe(50);
    expect(Math.abs(Math.hypot(x - lookX, y - lookY) - 130)).toBeLessThan(3);
    expect(Math.abs(Math.hypot(toX - lookX, toY - lookY) - 35)).toBeLessThan(3);
    // (straight in: the three points lie on one line, within a metre)
    const cross = (toX - x) * (lookY - y) - (toY - y) * (lookX - x);
    expect(Math.abs(cross) / Math.hypot(lookX - x, lookY - y)).toBeLessThan(1);
    // (30 s or more, at a walk: under 2 m a second)
    expect(secs).toBeGreaterThanOrEqual(30);
    expect(Math.hypot(toX - x, toY - y) / secs).toBeLessThan(2);
    // (2 to 4 m up, so that the men stand against the ground)
    for (const h of [up, toUp]) {
      expect(h).toBeGreaterThanOrEqual(2);
      expect(h).toBeLessThanOrEqual(4);
    }
    expect(lookUp).toBeLessThanOrEqual(2);
    // (the kneeling, firing men of the battle fought in the cloud: round 1245, 1025 from second 200 to 270)
    expect(from).toBeGreaterThanOrEqual(200);
    expect(from + secs).toBeLessThanOrEqual(270);
    expect(Math.hypot(lookX - 1245, lookY - 1025)).toBeLessThan(15);
  });

  it('flies Normandy twice, worn and then made, a still every second, and times nothing', () => {
    expect(night).toMatch(/^#   speed-plainmen-ride 5 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('plainride() {'), night.indexOf("\n# what the grand land battle's two drawn looks cost"));
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    expect(body).toContain('for way in worn=1 made=2; do i="$n-${way%=*}"');
    expect(body).toContain('-TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none "-TheaterLandEyes=$PLAINRIDE" -TheaterLandEyesEvery=1 "-TheaterSet=tc.Speed.PlainMen=${way#*=}"');
    expect(body).not.toContain('TheaterLookTime');
    // (116 stills: half a second into the eye and every second after, for 58 battle seconds, which last twice as long)
    const secs = eyes('PLAINRIDE')[0][1];
    expect(Math.floor(2 * secs - 0.5) + 1).toBe(116);
    expect(body).toContain('stills of the ride (116)');
    // (232 stills want room on a Mac whose disk is nearly full: not begun under 1500 MB free, and then not marked)
    expect(body).toContain('[ "${f:-9999}" -ge 1500 ] || { echo "    $n: not begun: $f MB free on the disk, and its 232 stills want room (1500 MB and more)"; return 1; }');
    // (a ride that did not ride, or under which nobody wore the body, is not marked as flown)
    expect(body).toContain("THE EYE DID NOT RIDE (no 'placed eye 00 rides to' in the log)");
    expect(body).toContain('NOBODY WORE THE PLAINER BODY under the ride');
    const asks = night.slice(night.indexOf('  speed-plainmen-vin|speed-plainmen-nor|speed-plainmen-ride) if'), night.indexOf('  speed-grandwar-pro|speed-grandworst-pro) if'));
    expect(asks).toContain('elif [ "$n" = speed-plainmen-ride ]; then once "$NOW$n" plainride "$n"\n');
  });
});
