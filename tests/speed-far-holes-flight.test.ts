// What the far shell holes' bare level saves late in a fight (the thread "Improve graphics while cutting waste", 25
// December 2026: tc.Speed.FarHolesBare, 0 as it comes; 1 a settled piece of a land battle's shell holes is baked with a
// second level of detail, without the loose soil that does not stand out, drawn from where the piece's nearest point
// is 250 m off; 2 made, held whole; live between 1 and 2). A hole has no end distance and the holes of a battle pile
// up, so the price grows with the fight and a pair in the first minute shows nothing. Two flights, with and without,
// cannot tell it either: two launches differ by some 2 ms from the fanless Mac's heat alone. night-speed.sh's pieces
// speed-farholes-pro and speed-farholes-nor each fly ONE launch that begins with 2 under two placed eyes at the
// general's height late in the fight and turn the switch to 1 and back, the launch's own picture between
// every two; farholes.py sets each bare window against the launch's own beside it, with plainmen.py's sums.
// Held here: the pieces fly by name only and only in a game that has the switch; the launch begins with 2 and turns
// to 1, never from 0 (a launch begun with 0 gives the far level only to pieces baked after the turn); the eyes stand
// at the general's height, late, one after another inside the fight as it was fought in the cloud; the reader tells
// a gain put into a made-up log, calls none where there is none, says what the far level does to the game thread,
// says what the game says of the holes and of the bakes, and says NO READING where the game has no such line, no
// piece was baked with a far level, the game never turned, no turn set a piece free, or nothing was asked to turn.
// Three more pieces are the change of level to look at, each a battle flown twice, the switch at 1 and at 2 from the
// launch, under one placed eye, stills and no timing: speed-farholes-ride (Prokhorovka, the eye riding straight in
// from over 500 m to 100 m, a still every second), speed-farholes-snow and speed-farholes-city (the land thread's
// tickets of Orel in January and Kharkov in July, a held eye, a still every 5 s). A fourth, speed-farholes-dusk, is
// Prokhorovka at seven in the evening by the land thread's -TheaterLandHour=19, the eye looking across the low sun:
// baked holes throw shadows, and far holes must not lose a stubble of small ones.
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
/** How long each live battle lasted when it was fought in the cloud, nobody in command, s: Prokhorovka with every rule the
 * game ships (26 December; the plain fight of the day before lasted to 332), Normandy on 25 December (293 with the rules). */
const fought: Record<string, number> = { FARHOLESPRO: 231, FARHOLESNOR: 287, FARHOLESRIDE: 231 };

type How = {
  /** ms of the chip the far level saves in an eye, by the eye's number */
  gains: number[];
  /** ms the game thread pays for it in an eye, by the eye's number */
  costs?: number[];
  swing?: number; eyes?: string; began?: number; turns?: string; line?: boolean; baked?: boolean; turned?: boolean; freed?: boolean;
};

/** A made-up flight in the game's own words: the turns under the eyes, the base drifting as the Mac warms. */
function flown(how: How): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][123]LogTheater: Display: `;
  const line = (text: string) => lines.push(stamp() + text);
  const asked = how.turns ?? word('FARHOLESTURNS');
  const sets = asked.split('|').map((t) => t.split(':')[0]);
  const began = how.began ?? 2;
  const has = how.line ?? true;
  const baked = how.baked ?? true;
  const turned = how.turned ?? true;
  const freed = how.freed ?? true;
  const given = how.eyes ?? word('FARHOLESPRO');
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none -TheaterLandEyes=${given} -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.FarHolesBare=${began},tc.Speed.TidyAside=1 -TheaterLookTime=${asked} -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5`);
  line('Speed: the machine: heat moderate (2 of 4)');
  let slot = 0;
  let n = 0;
  let now = began;
  let pieces = baked ? 30 : 0;
  let holes = 780;
  if (has) line(`Land battle: far holes bare (tc.Speed.FarHolesBare ${began}): ${pieces} pieces of the holes baked with a far level since the last line, ${pieces * 22000} triangles whole and ${pieces * 9900} at the far level; ${holes} holes lie in all`);
  given.split(',').map((e) => e.split('/').map(Number)).forEach((e, k) => {
    const place = `placed eye 0${k}`;
    line(`Land battle: ${place} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let s = 0; s + 2 <= 2 * e[1]; s += 2, slot += 1) { // (a battle second lasts two real ones)
      const set = slot % 2 === 0 || sets.length < 2 ? sets[0] : sets[1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
      const want = set === 'bare' ? 1 : began;
      if (has && turned && want !== now) {
        line(`Land battle: far holes bare (tc.Speed.FarHolesBare) turned from ${now} to ${want}: ${freed ? pieces : 0} baked pieces of the holes with a far level ${want === 1 ? 'free to go bare from 250 m on' : 'held at their whole level'}.`);
        now = want;
      }
      const bare = set === 'bare' && has && baked && turned && freed;
      at += 2000;
      n += 1;
      const chip = 15 + 0.01 * n + (how.swing ?? 0) * (n % 4 < 2 ? 1 : -1) - (bare ? how.gains[k] ?? 0 : 0);
      const game = 6.1 + (bare ? how.costs?.[k] ?? 0 : 0);
      line(`Whole look timing: window ${n}, ${set}: ${(1000 / Math.max(chip, 16.7)).toFixed(1)} frames a second (game ${game.toFixed(2)} ms, draw 14.00 ms, graphics chip ${chip.toFixed(2)} ms), 88 frames timed, 0 longer than 0.1 s left out`);
      line(`Whole look timing: sent in window ${n}, ${set}: RHI thread 5.20 ms a frame, 1210 draw calls`);
      if (s % 10 === 8) {
        // (the game's own lines every 10 s: the frame's drawing with the slowest bake, then the holes)
        holes += 38;
        const more = baked ? 1 : 0;
        pieces += more;
        line(`Land battle: a frame's drawing: men 1.90 ms, tanks 0.40, effects 0.30, sound 0.10; the ground's clutter 12 places for 480 laid (GS7); the torn ground (GS8) 3 sections sent, ${pieces + 4} baked static, 3 procedural now, the slowest frame's baking ${(24 + (n % 3) * 3).toFixed(2)} ms; the smoke's puffs (FX2) the most 40 drawn, of 44 asked`);
        if (has) line(`Land battle: far holes bare (tc.Speed.FarHolesBare ${now}): ${more} pieces of the holes baked with a far level since the last line, ${more * 22000} triangles whole and ${more * 9900} at the far level; ${holes} holes lie in all`);
      }
    }
    line(`Land battle: ${place} done at ${(e[0] + e[1]).toFixed(1)} s: 2 stills`);
    at += 1000;
  });
  return `${lines.join('\n')}\n`;
}

function read(log: string): string {
  const dir = mkdtempSync(join(tmpdir(), 'farholes-'));
  const path = join(dir, 'speed-farholes-pro.log');
  writeFileSync(path, log);
  const ran = spawnSync('python3', ['-I', `${tools}/farholes.py`, path], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe("what the far shell holes' bare level saves late in a fight (speed-farholes-pro, speed-farholes-nor)", () => {
  it('flies by name only, one launch a battle, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-farholes');
    expect(night).toMatch(/^#   speed-farholes-pro  6 min  BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-farholes-nor  6 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('farholes() {'), night.indexOf('\n# the change of level itself'));
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    // (nobody in command; the launch begins with 2, made and held whole, and turns to 1: a launch begun with 0 would
    // give the far level only to pieces baked after the turn)
    expect(body).toContain('take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.FarHolesBare=2 "-TheaterLookTime=$FARHOLESTURNS"');
    expect(word('FARHOLESTURNS')).toBe('base|bare:tc.Speed.FarHolesBare=1');
    // (a piece changes its level in the next frame: half a second to settle, a second and a half timed)
    expect(body).toContain('-TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5');
    expect(body).toContain('farholes.py');
    // (a launch that priced nothing, or whose reader said nothing, is not marked as flown)
    expect(body).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    expect(body).toContain('[ -n "$r" ] || {');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
    const asks = night.slice(night.indexOf('  speed-farholes-pro|speed-farholes-nor|speed-farholes-ride|speed-farholes-snow|speed-farholes-city|speed-farholes-dusk) if'), night.indexOf('  speed-keepships) if'));
    expect(asks).toContain('if ! has "tc.Speed.FarHolesBare" Battle/LandCraterFar.cpp; then out "$n"');
    expect(asks).toContain('elif [ "$n" = speed-farholes-nor ]; then once "$NOW$n" farholes "$n" "$FARHOLESNOR" 500 -TheaterLandLive=normandy-1944 -TheaterLandSeed=11\n');
    expect(asks).toContain('else once "$NOW$n" farholes "$n" "$FARHOLESPRO" 560 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17; fi;;');
    // (the reader's helpers lie beside it in the tree)
    for (const file of ['farholes.py', 'plainmen.py', 'eyeturns.py']) expect(readFileSync(`${tools}/${file}`, 'utf8').length, file).toBeGreaterThan(1000);
  });

  it('holds its eyes late in the fight, at the general\'s height, one after another, inside the fight as it was fought', () => {
    for (const name of ['FARHOLESPRO', 'FARHOLESNOR']) {
      const found = eyes(name);
      expect(found, name).toHaveLength(2);
      let free = 0;
      for (const e of found) {
        expect(e, name).toHaveLength(9);
        const [at, secs, x, y, up, lookX, lookY, lookUp, fov] = e;
        // (the graphics thread's ask: late in the fight, because the holes' price grows with it: past its half, the second eye past three quarters)
        expect(at / fought[name], name).toBeGreaterThan(free ? 0.75 : 0.5);
        expect(at, name).toBeGreaterThanOrEqual(free);
        free = at + secs;
        // (the general's height, as the far men's eyes)
        expect(up, name).toBe(70);
        expect(lookUp, name).toBeLessThan(5);
        expect(fov, name).toBeGreaterThanOrEqual(50);
        expect(fov, name).toBeLessThanOrEqual(60);
        // (the point looked at is past the 250 m, so the most of the holes in the picture are too)
        expect(Math.hypot(lookX - x, lookY - y), name).toBeGreaterThan(350);
        // (a pair every 4 real seconds: eighteen pairs an eye and more)
        expect(Math.floor((2 * secs) / 4), name).toBeGreaterThanOrEqual(18);
      }
      // (the last eye is done before the fight ends: the clock stands still 8 s after that, and an eye that lasts longer never ends)
      expect(free, name).toBeLessThanOrEqual(fought[name] - 3);
    }
    // (the launch's limit leaves room for the battle's opening before its eyes)
    expect(560 - (eyes('FARHOLESPRO')[1][0] + eyes('FARHOLESPRO')[1][1])).toBeGreaterThanOrEqual(200);
    expect(500 - (eyes('FARHOLESNOR')[1][0] + eyes('FARHOLESNOR')[1][1])).toBeGreaterThanOrEqual(200);
  });

  it('tells a gain that was put into a made-up flight, eye by eye and together', () => {
    const out = read(flown({ gains: [0.5, 0.3], swing: 0.05 }));
    expect(out).toContain("== WHAT THE FAR SHELL HOLES' BARE LEVEL SAVES (tc.Speed.FarHolesBare), ms a frame");
    expect(out).toContain('the launch began with 2, every piece held at its whole level');
    const chips = [...out.matchAll(/the chip\s+([+-][\d.]+) give or take ([\d.]+)\s+(A GAIN|no gain to be seen|DEARER WITH IT)/g)];
    expect(chips).toHaveLength(2);
    expect(Number(chips[0][1])).toBeGreaterThan(0.42);
    expect(Number(chips[0][1])).toBeLessThan(0.58);
    expect(Number(chips[1][1])).toBeGreaterThan(0.22);
    expect(Number(chips[1][1])).toBeLessThan(0.38);
    expect(chips.map((c) => c[3])).toEqual(['A GAIN', 'A GAIN']);
    const so = out.match(/== SO, the general's view \(eyes 00 and 01 together\): the far level saves ([+-][\d.]+) ms of the chip a frame, give or take ([\d.]+): A GAIN THE SPEED THREAD CAN READ/);
    expect(so).not.toBeNull();
    expect(Number(so![1])).toBeGreaterThan(0.3);
    expect(Number(so![1])).toBeLessThan(0.5);
    expect(out).toContain('the game thread nothing added; the draw thread nothing added');
    // (what the game says of the holes: baked pieces, their triangles, the holes lying, the pieces a turn set free)
    expect(out).toMatch(/the game: \d+ pieces of the holes baked with a far level in the whole launch, \d+ triangles whole and \d+ at the far level, 0\.55 of them left out far off; \d+ holes lay at its end/);
    expect(out).toMatch(/the holes under it, by the game's own lines: \d+ lying at its first line, \d+ at its last; 2[45] turns to the far level, \d+ baked pieces set free at the first and \d+ at the last/);
    // (the bakes, to hold against a launch without the switch)
    expect(out).toMatch(/== the bakes: the slowest frame's baking of a piece of torn ground, a 10 s line: [\d.]+ ms at the median, 30\.0 at the most/);
  });

  it('calls no gain where there is none, and says what the far level costs the game thread', () => {
    const none = read(flown({ gains: [0, 0], swing: 0.3 }));
    expect(none).toContain('NO GAIN TO BE SEEN (under twice its error: the bar for 1 by default is a gain that can be read)');
    expect(none).not.toContain('A GAIN THE SPEED THREAD CAN READ');
    const dear = read(flown({ gains: [0.5, 0.5], costs: [0.3, 0.3], swing: 0.05 }));
    expect(dear).toContain('A GAIN THE SPEED THREAD CAN READ');
    expect(dear).toMatch(/the game thread\s+-0\.30 give or take [\d.]+\s+IT COSTS 0\.30 ms THERE/);
    expect(dear).toContain('the game thread it costs 0.30 ms there');
    const slower = read(flown({ gains: [-0.4, -0.4], swing: 0.05 }));
    expect(slower).toContain('THE CHIP IS SLOWER WITH IT');
  });

  it('says NO READING where the launch priced nothing', () => {
    // (a game without the switch, or a launch that began with 0)
    expect(read(flown({ gains: [0.5, 0.5], line: false }))).toMatch(/NO READING: the game has no line "far holes bare" \(a game without tc\.Speed\.FarHolesBare, a launch that began with 0, or no land battle opened\)/);
    // (no piece settled and baked with its far level)
    expect(read(flown({ gains: [0.5, 0.5], baked: false }))).toContain('NO READING: NO PIECE OF THE HOLES WAS BAKED WITH A FAR LEVEL in the whole launch');
    // (the game never saw the turns)
    expect(read(flown({ gains: [0.5, 0.5], turned: false }))).toContain('NO READING: THE SWITCH NEVER TURNED IN THE GAME');
    // (every turn set no piece free)
    const nofree = read(flown({ gains: [0.5, 0.5], freed: false }));
    expect(nofree).toContain('== NO READING: NO BAKED PIECE WAS SET FREE by any turn under these eyes');
    expect(nofree).not.toContain('== SO,');
    // (the launch was not asked to turn it)
    expect(read(flown({ gains: [0.5, 0.5], turns: 'base|same' }))).toMatch(/NO READING: the launch did not turn the switch \(asked: base\|same\)/);
    // (begun with 1: its own picture is the far level already, and nothing ever turns)
    expect(read(flown({ gains: [0, 0], began: 1 }))).toContain('NO READING: THE SWITCH NEVER TURNED IN THE GAME');
  });

  it('says so of an eye that begins before battle second 150', () => {
    const out = read(flown({ gains: [0.5, 0.3], swing: 0.05, eyes: '60/58/1600/500/70/1600/1200/2/60,264/58/1700/900/70/1700/1300/2/55' }));
    expect(out).toContain("(this eye begins at battle second 60, before 150: the holes' price grows with the fight, and so early it is the lower one)");
    expect(out.match(/before 150/g)).toHaveLength(1);
  });
});

describe('the change of level to look at (speed-farholes-ride, speed-farholes-snow, speed-farholes-city, speed-farholes-dusk)', () => {
  const body = night.slice(night.indexOf('farholeslook() {'), night.indexOf("\n# the campaign map's pieces made where they are seen"));
  const asks = night.slice(night.indexOf('  speed-farholes-pro|speed-farholes-nor|speed-farholes-ride|speed-farholes-snow|speed-farholes-city|speed-farholes-dusk) if'), night.indexOf('  speed-keepships) if'));

  it('flies a battle twice, the switch at 1 and at 2 from the launch, under one eye, with no timing', () => {
    expect(night).toMatch(/^#   speed-farholes-ride 9 min  BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-farholes-snow 8 min  BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-farholes-city 8 min  BY NAME ONLY/m);
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    expect(body).toContain('for way in bare=1 whole=2; do i="$n-${way%=*}"');
    expect(body).toContain('take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eye" "-TheaterLandEyesEvery=$every" "-TheaterSet=tc.Speed.FarHolesBare=${way#*=}"');
    // (the stills are the reading: nothing is turned and nothing timed)
    expect(body).not.toContain('TheaterLookTime');
    // (a ride's 232 stills want room; twenty stills do not)
    expect(body).toContain('[ "${f:-9999}" -ge 1500 ] || [ "$stills" -lt 60 ] || {');
    // (not marked where the eye was cut short, a riding eye stood still, or no piece had a far level)
    expect(body).toContain('grep -q "Land battle: placed eye 00 done" "$D/logs/$i.log" || {');
    expect(body).toContain('[ "$rides" = 0 ] || grep -q "Land battle: placed eye 00 rides to" "$D/logs/$i.log" || {');
    expect(body).toContain('[ "${made:-0}" -gt 0 ] || {');
    expect(body).toContain('shots/$n-bare against shots/$n-whole');
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
    // (all five pieces only in a game that has the switch)
    expect(asks).toContain('if ! has "tc.Speed.FarHolesBare" Battle/LandCraterFar.cpp; then out "$n"');
    expect(asks).toContain('elif [ "$n" = speed-farholes-ride ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESRIDE" 1 420 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17\n');
  });

  it('rides in at the general\'s height from over 500 m to 100 m short of the point looked at, late in the fight', () => {
    const found = eyes('FARHOLESRIDE');
    expect(found).toHaveLength(1);
    const [at, secs, x, y, up, lookX, lookY, lookUp, fov, toX, toY, toUp] = found[0];
    expect(found[0]).toHaveLength(12);
    expect(at).toBeGreaterThanOrEqual(170);
    expect(at + secs).toBeLessThanOrEqual(fought.FARHOLESRIDE - 3);
    // (the general's height all the way, through the usual 50 degree lens the 250 m are meant for)
    expect([up, toUp]).toEqual([70, 70]);
    expect(lookUp).toBeLessThan(5);
    expect(fov).toBe(50);
    const from = Math.hypot(lookX - x, lookY - y);
    const to = Math.hypot(lookX - toX, lookY - toY);
    expect(from).toBeGreaterThanOrEqual(500);
    expect(to).toBeCloseTo(100, 0);
    // (straight in: the end lies on the line from the start to the point looked at)
    expect(Math.abs((toX - x) * (lookY - y) - (toY - y) * (lookX - x))).toBeLessThan(1);
    // (a still every real second, half a battle second, moves the eye under 4 m, a sixteenth of a piece's 64 m)
    expect(((from - to) / secs) * 0.5).toBeLessThan(4);
    // (116 real seconds of stills, one a second: 116 a launch, 232 in all)
    expect(Math.floor(2 * secs - 0.5) + 1).toBe(116);
  });

  it('looks at snow and at a city from a held eye, inside each fight as it was fought, and only where the ticket lies', () => {
    // (the land thread's tickets, fought in the cloud on 25 December, nobody in command: Orel in January ends at
    // second 208, Kharkov in July at 230; both shorter than the set pieces, so their eyes begin before second 200)
    const ends: Record<string, number> = { FARHOLESSNOW: 208, FARHOLESCITY: 230 };
    for (const name of ['FARHOLESSNOW', 'FARHOLESCITY']) {
      const found = eyes(name);
      expect(found, name).toHaveLength(1);
      expect(found[0], name).toHaveLength(9); // (held, not riding)
      const [at, secs, x, y, up, lookX, lookY, lookUp, fov] = found[0];
      expect(at, name).toBeGreaterThanOrEqual(150);
      expect(at + secs, name).toBeLessThanOrEqual(ends[name] - 5);
      expect(up, name).toBe(70);
      expect(lookUp, name).toBeLessThan(5);
      expect(fov, name).toBeLessThanOrEqual(55);
      // (the point looked at lies past the 250 m, where the far level is drawn)
      expect(Math.hypot(lookX - x, lookY - y), name).toBeGreaterThan(300);
      // (a still every 5 real seconds: twenty a launch)
      expect(Math.floor((2 * secs - 0.5) / 5) + 1, name).toBe(20);
    }
    expect(asks).toContain('elif [ "$n" = speed-farholes-snow ]; then if [ -e "$S/orel-january.json" ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESSNOW" 5 480 "-TheaterLandTicket=$S/orel-january.json"; else out "$n" "no ticket at $S/orel-january.json"; fi\n');
    expect(asks).toContain('elif [ "$n" = speed-farholes-city ]; then if [ -e "$S/kharkov-city-july.json" ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESCITY" 5 540 "-TheaterLandTicket=$S/kharkov-city-july.json"; else out "$n" "no ticket at $S/kharkov-city-july.json"; fi\n');
  });

  it('looks at an evening fight across a low sun, and only where the low sun has its own light', () => {
    expect(night).toMatch(/^#   speed-farholes-dusk 9 min  BY NAME ONLY/m);
    const found = eyes('FARHOLESDUSK');
    expect(found).toHaveLength(1);
    expect(found[0]).toHaveLength(9); // (held, not riding)
    const [at, secs, x, y, up, lookX, lookY, lookUp, fov] = found[0];
    // (Prokhorovka's live battle, seed 17, fought in the cloud: it ends at second 231; late, where the holes have piled up)
    expect(at).toBeGreaterThanOrEqual(170);
    expect(at + secs).toBeLessThanOrEqual(fought.FARHOLESRIDE - 3);
    expect(up).toBe(70);
    expect(lookUp).toBeLessThan(10);
    expect(fov).toBeGreaterThanOrEqual(50);
    expect(fov).toBeLessThanOrEqual(60);
    expect(Math.hypot(lookX - x, lookY - y)).toBeGreaterThan(300);
    // (a still every 5 real seconds: twenty-four a launch)
    expect(Math.floor((2 * secs - 0.5) / 5) + 1).toBe(24);
    // (the sun by LandDay's own sums, July at 51 degrees north, seven in the evening by the sun: lower than the 8
    // degrees the picture's sun is held at, in the west-north-west; the field's x is east and its y north)
    const deg = Math.PI / 180;
    const decl = 23.44 * deg * Math.sin((2 * Math.PI * (284 + (7 - 1) * 30.4 + 15)) / 365);
    const sinUp = Math.sin(51.03 * deg) * Math.sin(decl) + Math.cos(51.03 * deg) * Math.cos(decl) * Math.cos(15 * (19 - 12) * deg);
    const height = Math.asin(sinUp) / deg;
    expect(height).toBeGreaterThan(5);
    expect(height).toBeLessThan(8);
    const bearing = 360 - Math.acos((Math.sin(decl) - sinUp * Math.sin(51.03 * deg)) / (Math.cos(Math.asin(sinUp)) * Math.cos(51.03 * deg))) / deg;
    expect(bearing).toBeGreaterThan(285);
    expect(bearing).toBeLessThan(305);
    const source = 'unreal/TheaterCommand/Source/TheaterCommand';
    expect(readFileSync(`${source}/Battle/LandDay.h`, 'utf8')).toContain('constexpr double LeastSun = 8.0;');
    // (the eye looks across that light, neither into the sun nor with it: a clod's shadow lies across the picture)
    const looks = (Math.atan2(lookX - x, lookY - y) / deg + 360) % 360;
    const off = Math.abs(((bearing - looks + 540) % 360) - 180);
    expect(off).toBeGreaterThan(45);
    expect(off).toBeLessThan(135);
    // (the hour is the land thread's launch word; the low sun's own light is the row hours', and the shadows the row
    // longshadows': asked on for the run, and the piece leaves itself out of a game without them)
    expect(asks).toContain('elif [ "$n" = speed-farholes-dusk ]; then if has "TheaterLandHour=" Battle/LandBattle.cpp && has \'"hours"\' Release2Ship.cpp && has \'"longshadows"\' Release2Ship.cpp; then\n');
    expect(asks).toContain('FHLOWSUN=1 once "$NOW$n" farholeslook "$n" "$FARHOLESDUSK" 5 420 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandHour=19 -TheaterR2With=hours,longshadows\n');
    expect(asks).toContain("an evening's sun without its own light leaves the ground nearly black");
    expect(readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8')).toContain('TEXT("TheaterLandHour=")');
    const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
    for (const row of ['hours', 'longshadows']) expect(ship, row).toContain(`{ TEXT("${row}"), EKind::TrialWord,`);
    // (a launch whose log has not the low sun's own light is no evening: said, and not marked)
    expect(body).toContain('[ -z "${FHLOWSUN:-}" ] || {');
    expect(body).toContain('grep -q "Land battle look: a low sun\'s light (lowsun, release 2)" "$D/logs/$i.log" || { echo "    $i: THE LOW SUN\'S OWN LIGHT IS NOT IN THIS LAUNCH');
    expect(body).toMatch(/THE LOW SUN'S OWN LIGHT IS NOT IN THIS LAUNCH[^\n]*c=1; \}; \}\n/);
    expect(readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8')).toContain("Land battle look: a low sun's light (lowsun, release 2)");
  });
});
