// What an air battle's two cloud cuts save the chip (the thread "Improve graphics while cutting waste", 25 December
// 2026, cc3d4f215 on claude/project-thread-5fwj7q: tc.Speed.AirSkyOnce paints every puff once at the strength of two
// coats, tc.Speed.AirSkyTrim draws only the pieces of the cloud mesh that hold puffs; both 0 as they come, both live).
// Agreed with that thread: it builds, the speed thread prices inside one launch. night-speed.sh's pieces
// speed-airsky-oahu and speed-airsky-bremen bill a raid with the settings taking turns and two views held for stills,
// gputurns.py sets each window's passes against the base windows beside it, and airsky.py says of its lines what the
// see-through pass saved and whether the game laid the cloud mesh that way at all.
// Held here: the pieces fly by name only and only in a game that has both switches; the raid is billed through
// price() with the turns begun by the clock and the launch's own picture between every two settings; the reader finds
// savings put into a made-up bill, gives no price where the Mac's cloud paint is too old for the single coat or the
// game never laid a setting, calls a loss a loss, and says NO READING where there is none.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the readers)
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
const asked = (): string => {
  const found = night.match(/^AIRSKY="-TheaterLookTime=([^"]+)"/m);
  expect(found).not.toBeNull();
  return found![1];
};

type How = {
  /** ms taken off the see-through pass by the single coat and by the trim, and off the base pass by the trim */
  once?: number; trim?: number; base?: number;
  old?: boolean; lines?: boolean; neverPieces?: boolean; windows?: boolean;
};

/** A made-up billed raid in the game's own words: 60 frames a second, every window 14.0 ms for the chip. */
function flown(how: How): { csv: string; log: string } {
  const sets = asked().split('|').map((t) => ({ name: t.split(':')[0], vars: t.includes(':') ? t.slice(t.indexOf(':') + 1) : '' }));
  const cols = ['EVENTS', 'GPU/Translucency', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Unaccounted', 'FrameTime', 'GPUTime', 'GameThreadTime', 'RenderThreadTime', 'RHIThreadTime'];
  const rows: string[] = [];
  const log: string[] = [];
  let f = 0;
  const tag = (): string => `[2026.12.28-04.00.00:000][${String(f % 1000).padStart(3, ' ')}]`;
  const of = (name: string) => {
    const vars = sets.find((s) => s.name === name)!.vars;
    return { once: vars.includes('tc.Speed.AirSkyOnce=1'), trim: vars.includes('tc.Speed.AirSkyTrim=1') };
  };
  const frame = (name: string): void => {
    const { once, trim } = of(name);
    const see = 3 - (once && !how.old ? how.once ?? 0 : 0) - (trim ? how.trim ?? 0 : 0) + 0.03 * ((Math.floor(f / 210) % 3) - 1);
    const base = 5 - (trim ? how.base ?? 0 : 0);
    rows.push(['', see.toFixed(3), base.toFixed(3), '2.000', '0.500', '16.7', '14.0', '4.0', '16.0', '1.0'].join(','));
    f += 1;
    if (f % 100 === 0) log.push(`${tag()}LogTheater: Display: Speed census, on screen: 20 parts (5 throwing shadows)`);
  };
  const lay = (name: string): void => {
    const { once, trim } = of(name);
    if (how.lines === false) return;
    const pieces = trim && !how.neverPieces;
    if (once && how.old) log.push(`${tag()}LogTheater: Warning: Air battle sky: tc.Speed.AirSkyOnce is on, but this M_CloudTurned was made before it (run Tools/build_content.sh with TC_REBUILD=M_CloudTurned): every puff is painted twice, as before.`);
    log.push(`${tag()}LogTheater: Display: Air battle sky: every puff painted ${once ? 'once, at the strength of two coats' : 'twice, as before'} (tc.Speed.AirSkyOnce); the clouds' mesh made in ${pieces ? '15 pieces' : '1 piece'}, ${once ? 288000 : 576000} triangles (tc.Speed.AirSkyTrim ${pieces ? 'on: only the pieces that hold puffs are drawn' : 'off: the whole of it is drawn, as before'}).`);
  };
  log.push(`${tag()}LogTheater: Display: Whole look timing: ${sets.length} settings read; they take turns from 25 s after the game's start, field or no field (-TheaterLookTimeFrom=), until the game is closed`);
  for (let i = 0; i < 1500; i += 1) frame('base');
  let slot = 0;
  let windows = 0;
  let was = 'base';
  while (f < 12000) {
    const name = sets[slot % 2 === 0 ? 0 : 1 + (Math.floor(slot / 2) % (sets.length - 1))].name; // (WholeLook's LookTimeSetOf)
    if (name !== was) lay(name);
    was = name;
    for (let i = 0; i < 210; i += 1) frame(name);
    windows += 1;
    if (how.windows !== false) log.push(`${tag()}LogTheater: Display: Whole look timing: window ${windows}, ${name}: 59.8 frames a second (game 4.00 ms, draw 16.00 ms, graphics chip 14.00 ms), 120 frames timed, 0 longer than 0.1 s left out`);
    slot += 1;
  }
  log.push(`${tag()}LogTheater: Display: Whole look timing: view 1, base: still /tmp/held-1-base.png`);
  log.push(`${tag()}LogTheater: Display: Whole look timing: view 1, once: still /tmp/held-1-once.png`);
  return { csv: `${[cols.join(','), ...rows, cols.join(','), '[HasHeaderRowAtEnd],1'].join('\n')}\n`, log: `${log.join('\n')}\n` };
}

/** The night's own way: gputurns.py's every line into a file, airsky.py over the log and that file. */
function read(how: How): string {
  const dir = mkdtempSync(join(tmpdir(), 'airsky-'));
  const made = flown(how);
  writeFileSync(join(dir, 'speed-airsky-oahu.csv'), made.csv);
  writeFileSync(join(dir, 'speed-airsky-oahu.log'), made.log);
  const bill = spawnSync('python3', ['-I', `${tools}/gputurns.py`, join(dir, 'speed-airsky-oahu.csv'), join(dir, 'speed-airsky-oahu.log'), 'GPU/', '-v'], { encoding: 'utf8' });
  expect(bill.status, bill.stderr).toBe(0);
  writeFileSync(join(dir, 'turns.txt'), bill.stdout);
  const ran = spawnSync('python3', ['-I', `${tools}/airsky.py`, join(dir, 'speed-airsky-oahu.log'), join(dir, 'turns.txt')], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('what the air battles\' two cloud cuts save (speed-airsky-oahu, speed-airsky-bremen)', () => {
  it('fly by name only, and only in a game that has both switches and turns that begin by the clock', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-airsky');
    expect(night).toMatch(/^#   speed-airsky-oahu  9 min  BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-airsky-bremen 9 min BY NAME ONLY/m);
    const asks = night.slice(night.indexOf('  speed-airsky-oahu|speed-airsky-bremen|speed-airsky-whole) if'), night.indexOf('  speed-brisk-bremen|speed-brisk-vin) if'));
    expect(asks).toContain('! has "tc.Speed.AirSkyOnce" Battle/AirBattleSkyLean.cpp || ! has "tc.Speed.AirSkyTrim" Battle/AirBattleSkyLean.cpp; then out ');
    expect(asks).toContain('! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out ');
    expect(asks).toContain('[ ! -e "$P/Content/Data/AirBattles/bremen-b17.json" ]; then out ');
    expect(asks).toContain('[ ! -e "$P/Content/Data/AirBattles/oahu.json" ]; then out ');
    // (Pearl Harbor launched as speed-parts-oahu launches it, so its "noclouds" is the most either cut can save there)
    expect(asks).toContain('once "$NOW$n" airsky "$n" 45,150 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A; fi;;');
    expect(night).toContain('partsbill "$n" 16000 1.5 2 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A "$OAHUPARTS$(tight)"');
    expect(asks).toContain('once "$NOW$n" airsky "$n" 60,180 -TheaterAirBattle=bremen-b17');
    expect(asks.length).toBeGreaterThan(600);
  });

  it('fly Bremen once more with both cuts on from the launch, the one flight in which the battle opens on the lean mesh', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list![1]).not.toContain('speed-airsky-whole');
    expect(night).toMatch(/^#   speed-airsky-whole 7 min  BY NAME ONLY/m);
    const asks = night.slice(night.indexOf('  speed-airsky-oahu|speed-airsky-bremen|speed-airsky-whole) if'), night.indexOf('  speed-brisk-bremen|speed-brisk-vin) if'));
    expect(asks).toContain('[ "$n" != speed-airsky-oahu ] && [ ! -e "$P/Content/Data/AirBattles/bremen-b17.json" ]; then out ');
    expect(asks).toContain('elif [ "$n" = speed-airsky-whole ]; then once "$NOW$n" airskywhole "$n"');
    const body = night.slice(night.indexOf('airskywhole() {'), night.indexOf("# (25 Dec) what a setting saves of the processor's named jobs"));
    expect(body.length).toBeGreaterThan(300);
    // (both switches in the launch's one -TheaterSet= word, no turns, no bill: the raid as it would be played with them)
    expect(body).toContain('-TheaterAirBattle=bremen-b17 "-TheaterAirBattleShots={OUT}" -TheaterFightEveryLook -TheaterSet=tc.Speed.AirSkyOnce=1,tc.Speed.AirSkyTrim=1; c=$?');
    expect(body).not.toContain('TheaterLookTime');
    expect(body).not.toContain('csvGpuStats');
    expect(body).toContain('case "$r" in *"NO READING"*|*"OLDER THAN THE SINGLE COAT"*) c=1;; esac');
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
  });

  it('bill the raid through price() with once, trim and both in turns, the launch\'s own picture first, and two views held', () => {
    expect(asked()).toBe('base|once:tc.Speed.AirSkyOnce=1|trim:tc.Speed.AirSkyTrim=1|both:tc.Speed.AirSkyOnce=1,tc.Speed.AirSkyTrim=1');
    const body = night.slice(night.indexOf('airsky() {'), night.indexOf("# (25 Dec) what a setting saves of the processor's named jobs"));
    expect(body.length).toBeGreaterThan(400);
    expect(body).toContain('G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=16000 ');
    expect(body).toContain('price "$n" -TheaterLookTimeFrom=25 -TheaterLookTimeSettle=1.5 -TheaterLookTimeMeasure=2 "-TheaterLookTimeHold=$hold" "-TheaterLookTimeStills=$O/skypairs/$n" "$@" "$AIRSKY"');
    // (every line of gputurns.py, so that the see-through pass is there whatever it saved)
    expect(body).toContain('"$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ -v > "$O/gpu/$n.turns.txt"');
    expect(body).toContain('python3 -I "$s" "$O/gpu/$n.log" "$O/gpu/$n.turns.txt"');
    // (a flight that priced nothing, or not the single coat, flies again)
    expect(body).toContain('case "$r" in *"NO READING"*|*"OLDER THAN THE SINGLE COAT"*) c=1;; esac');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
  });

  it('finds each cut\'s saving in the see-through pass although every window says 14.0 ms for the chip', () => {
    const out = read({ once: 0.42, trim: 0.11 });
    expect(out).toMatch(/   once: \d+ windows; the game laid it so \d+ times, 1 piece, 288000 triangles/);
    expect(out).toMatch(/   trim: \d+ windows; the game laid it so \d+ times, 15 pieces, 576000 triangles/);
    expect(out).toMatch(/   both: \d+ windows; the game laid it so \d+ times, 15 pieces, 288000 triangles/);
    const saved = [...out.matchAll(/GPU\/Translucency\)\s+[\d.]+ ->\s+[\d.]+\s+saved ([+-][\d.]+) give or take [\d.]+\s+(.+)$/gm)];
    expect(saved).toHaveLength(3);
    expect(Number(saved[0][1])).toBeCloseTo(0.42, 1);
    expect(Number(saved[1][1])).toBeCloseTo(0.11, 1);
    expect(Number(saved[2][1])).toBeCloseTo(0.53, 1);
    expect(saved.map((s) => s[2])).toEqual(['A GAIN', 'A GAIN', 'A GAIN']);
    expect(out).toMatch(/all the chip's passes together\s+saved \+0\.4\d give or take [\d.]+\s+A GAIN/);
    expect(out).toMatch(/== A GAIN in the see-through pass: once 0\.4\d, trim 0\.1\d, both 0\.5\d ms\. Look at the held stills/);
    expect(out).toContain('held views for the eye: view 1 under base, once');
    expect(out).not.toContain('other passes that moved');
  });

  it('gives the single coat no price where the Mac\'s cloud paint is older than it', () => {
    const out = read({ once: 0.42, trim: 0.11, old: true });
    expect(out).toContain("THE MAC'S M_CloudTurned IS OLDER THAN THE SINGLE COAT");
    expect(out).toContain('TC_REBUILD=M_CloudTurned');
    const saved = [...out.matchAll(/GPU\/Translucency\).*give or take [\d.]+\s+(.+)$/gm)].map((s) => s[1]);
    expect(saved).toEqual(['no price', 'A GAIN', 'no price']);
    expect(out).toMatch(/== A GAIN in the see-through pass: trim 0\.1\d ms\./);
  });

  it('gives a setting no price where the game never laid the mesh that way', () => {
    const out = read({ once: 0.42, trim: 0.11, neverPieces: true });
    expect(out.match(/THE GAME NEVER LAID IT SO: the setting did not act, its figures are no price/g)).toHaveLength(2);
    const saved = [...out.matchAll(/GPU\/Translucency\).*give or take [\d.]+\s+(.+)$/gm)].map((s) => s[1]);
    expect(saved).toEqual(['A GAIN', 'no price', 'no price']);
  });

  it('calls a cut that costs a loss, names another pass that moved, and tells nothing of a hundredth', () => {
    const dear = read({ once: 0.01, trim: -0.2, base: 0.3 });
    const saved = [...dear.matchAll(/GPU\/Translucency\).*give or take [\d.]+\s+(.+)$/gm)].map((s) => s[1]);
    expect(saved).toEqual(['nothing to be seen', 'A LOSS', 'A LOSS']);
    expect(dear).toMatch(/other passes that moved: Basepass \+0\.30/);
    const none = read({});
    expect(none).toContain('== NO GAIN TOLD in the see-through pass.');
  });

  it('reads a whole raid flown with both cuts: the opening\'s laying and the trim\'s own count', () => {
    const whole = (lines: string[]): string => {
      const dir = mkdtempSync(join(tmpdir(), 'airsky-whole-'));
      writeFileSync(join(dir, 'speed-airsky-whole.log'), `${lines.map((l) => `[2026.12.28-04.20.00:000][ 10]LogTheater: ${l}`).join('\n')}\n`);
      const ran = spawnSync('python3', ['-I', `${tools}/airsky.py`, join(dir, 'speed-airsky-whole.log')], { encoding: 'utf8' });
      expect(ran.status, ran.stderr).toBe(0);
      return ran.stdout;
    };
    const lean = "Display: Air battle sky: every puff painted once, at the strength of two coats (tc.Speed.AirSkyOnce); the clouds' mesh made in 15 pieces, 288000 triangles (tc.Speed.AirSkyTrim on: only the pieces that hold puffs are drawn).";
    const old = "Display: Air battle sky: every puff painted twice, as before (tc.Speed.AirSkyOnce); the clouds' mesh made in 1 piece, 576000 triangles (tc.Speed.AirSkyTrim off: the whole of it is drawn, as before).";
    const count = (pieces: number, bare: number) => `Air battle sky, 30 s (tc.Speed.AirSkyTrim): ${pieces} of the mesh's 15 pieces drawn, 2210 puffs laid of 6000 puffs' room; none drawn in ${bare} frames of 1800 (no cloud in the picture); every puff painted once.`;
    const good = whole([lean, count(5, 200), count(7, 400), count(6, 300)]);
    expect(good).toContain('THE RAID OPENED WITH BOTH CLOUD CUTS: its first laying is the lean one (painted once, 15 pieces, 288000 triangles), laid 1 time in all');
    expect(good).toContain("the trim by the game's own count (3 lines of 30 s): 5 to 7 of the mesh's 15 pieces drawn, 2210 puffs laid of 6000; no cloud drawn at all in 900 frames of 5400 (17 %)");
    expect(good).not.toContain('NO READING');
    // (the battle made the old mesh first: the switches did not hold as it opened, whatever came after)
    const late = whole([old, lean, count(5, 200)]);
    expect(late).toContain("NO READING OF THE OPENING: the battle's first laying is not the lean one (painted twice, 1 piece, 576000 triangles, the trim off)");
    expect(whole([lean, lean, count(5, 200)])).toContain('laid 2 times in all (MORE THAN ONCE: something turned a switch in the raid)');
    expect(whole([lean])).toContain("NO LINE OF THE TRIM'S COUNT");
    expect(whole(['Display: Air battle: the raid begins'])).toMatch(/NO READING: the game has no line "Air battle sky: every puff painted"/);
    const paint = whole(['Warning: Air battle sky: tc.Speed.AirSkyOnce is on, but this M_CloudTurned was made before it (run Tools/build_content.sh with TC_REBUILD=M_CloudTurned): every puff is painted twice, as before.', lean, count(5, 200)]);
    expect(paint).toContain("THE MAC'S M_CloudTurned IS OLDER THAN THE SINGLE COAT");
  });

  it('says NO READING where the game has no line of its sky or the bill holds no window', () => {
    expect(read({ once: 0.4, lines: false })).toMatch(/NO READING: the game has no line "Air battle sky: every puff painted"/);
    expect(read({ once: 0.4, windows: false })).toMatch(/NO READING: no setting's windows in the bill/);
  });
});
