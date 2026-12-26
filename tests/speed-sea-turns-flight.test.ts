// The Mac flight that prices the sea's speed switches (speed-seaturns, 26 December 2026), asked for by the graphics
// thread: in the Mac's sea logs of 24 December the game thread, not the chip, held the hottest minutes back. One launch
// plays the two battle lines from just before the first salvo to the end, with the switches in turns of ten seconds and
// today's way between every two; jobturns.py reads the speed log's named jobs. Nothing here runs Unreal: the launch's
// words are held against the game's own source, and the shell's part and the reader are run on logs made up in the
// game's own words (tests/speed-sea-aside.test.ts holds the switch itself).
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's shell and Python tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const sea = read('Battle/SeaBattle.cpp');
const look = read('Look/WholeLook.cpp');

/** A shell function of the night's script, whole. */
function shell(name: string): string {
  const at = night.indexOf(`\n${name}() {`) + 1;
  expect(at, name).toBeGreaterThan(0);
  const oneLine = night.slice(at, night.indexOf('\n', at));
  if (/; \}( #.*)?$/.test(oneLine)) return oneLine;
  return night.slice(at, night.indexOf('return $c; }\n', at) + 'return $c; }\n'.length);
}

type Sea = { aside?: boolean; end?: number; foam?: boolean };

/** A made-up launch: eleven seconds of start, then the fight, its smoke growing; the settings take turns as WholeLook has them. */
function flown(how: Sea = {}): string {
  const names = ['aside', 'puffs', ...(how.foam ? ['foam'] : []), 'all'];
  const events: [number, string][] = [[36, `Whole look timing: begun, ${names.length + 1} settings (the first, base, the baseline, between every two others), each settled 2.5 s and timed 7.5 s, until the battle ends`]];
  const end = how.end ?? 400;
  const setting = (s: number): string => {
    const slot = Math.max(0, Math.floor((s - 36) / 10));
    return slot % 2 === 0 ? 'base' : names[Math.floor(slot / 2) % names.length];
  };
  for (let w = 1; 36 + w * 10 < end; w++) {
    events.push([36 + w * 10, `Whole look timing: window ${w}, ${setting(36 + w * 10 - 1)}: 55.0 frames a second (game 12.00 ms, draw 9.00 ms, graphics chip 14.00 ms), 400 frames timed, 0 longer than 0.1 s left out`]);
  }
  for (let at = 5.2; at < end; at += 5.01) {
    const share = (what: (name: string) => number): number => (what(setting(at)) + what(setting(Math.max(0, at - 4.9)))) / 2;
    const scene = at > 12; // (before it, the launch's own reports, with no scene in them)
    const kit = (1 + at / 200) * share((s) => (s === 'puffs' || s === 'all' ? 2 / 3 : 1));
    const foam = 2.5 * share((s) => (how.foam && (s === 'foam' || s === 'all') ? 0.4 : 1));
    const away = (how.aside ?? true) ? share((s) => (s === 'aside' || s === 'all' ? 1 : 0)) : 0;
    const send = share((s) => (s === 'puffs' || s === 'all' ? 0.2 : 0.8));
    const map = share((s) => (s === 'all' ? 0.02 : 1.5));
    const wait = away * Math.max(0, kit - foam);
    const tick = 3 + foam + kit * (1 - away) + wait + send;
    const game = scene ? 2 + tick + map : 80;
    const jobs = scene
      ? [`SeaTick ${tick.toFixed(2)} (worst 20.0)`, `SeaMarks ${foam.toFixed(2)} (worst 4.0)`, `MapUpdate ${map.toFixed(2)} (worst 3.0)`, `EffectsSend ${send.toFixed(2)} (worst 1.0)`,
        ...(away < 1 ? [`EffectsKitHere ${(kit * (1 - away)).toFixed(2)} (worst 5.0)`] : []), ...(away > 0 ? [`EffectsKitOnWorker ${(kit * away).toFixed(2)} (worst 5.0)`, `EffectsWait ${wait.toFixed(2)} (worst 3.0)`] : [])]
      : ['LayOutWar 40.00 (worst 900.0)', 'MapUpdate 9.00 (worst 60.0)'];
    events.push([at, `Speed: 5.0 s, 55.0 frames a second (worst frame 30.0 ms; 0 of 275 over 33 ms, 0 of those beside the step player's look); game ${game.toFixed(1)} ms, draw 9.0 ms, graphics chip 14.0 ms`]);
    events.push([at + 0.001, `Speed: ms a frame (jobs inside others are counted in both): ${jobs.join(', ')}`]);
  }
  events.push([end, "Sea battle: frame times over 21000 frames (385 s, 1441x878): mean 18.0 ms (55 a second), middle 17.0, 95th in the hundred 22.0, 99th 27.0, worst 60.0; 1 frames apart (skips ahead, 0 pictures)."]);
  events.push([end + 0.01, 'Sea battle: the bench run is over; quitting.']);
  const stamp = (s: number): string => `[${new Date(Date.UTC(2026, 11, 29, 3, 0, 0) + Math.round(s * 1000)).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][  1]LogTheater: Display: `;
  return `LogInit: Command Line: made up\n${events.sort((a, b) => a[0] - b[0]).map(([at, text]) => stamp(at) + text).join('\n')}\n`;
}

/** The piece as the night flies it, the launch itself played by a stand-in that lays the made-up log down. */
function rehearsed(log: string | null, more = ''): { status: number; said: string; words: string } {
  const folder = mkdtempSync(join(tmpdir(), 'seaturns-'));
  const game = join(folder, 'game');
  mkdirSync(join(game, 'Source/TheaterCommand/Campaign'), { recursive: true });
  writeFileSync(join(game, 'Source/TheaterCommand/Campaign/TheaterSpeed.cpp'), `TEXT("tc.Speed.SeaAside")${more}`);
  mkdirSync(join(folder, 'tool'));
  mkdirSync(join(folder, 'logs'));
  writeFileSync(join(folder, 'tool/jobturns.py'), readFileSync(`${tools}/jobturns.py`));
  if (log) writeFileSync(join(folder, 'made-up.log'), log);
  const script = `D="${folder}"; O="${folder}/speed"; P="${game}"; TC="${folder}"; mkdir -p "$O"
${shell('has')}
clean() { sed -E 's/^\\[[^]]*\\]\\[ *[0-9]+\\]LogTheater: (Display: )?//'; }
fly() { printf '%s\\n' "$@" > "$D/words"; [ ! -e "$D/made-up.log" ] || cp "$D/made-up.log" "$D/logs/$2.log"; }
${shell('jobturns')}
${shell('seaturns')}
seaturns speed-seaturns -TheaterMore=1
`;
  const file = join(folder, 'fn.sh');
  writeFileSync(file, script);
  const ran = spawnSync('bash', [file], { encoding: 'utf8' });
  expect(ran.stderr.replace(/.*heat\/heat.*\n/g, '')).toBe('');
  return { status: ran.status, said: ran.stdout, words: existsSync(join(folder, 'words')) ? readFileSync(join(folder, 'words'), 'utf8') : '' };
}

/** What the reader says a setting saves of a job: the middle of its reports. */
function saved(said: string, setting: string, job: string): number {
  const block = said.slice(said.indexOf(`${setting}: `));
  const row = new RegExp(`\\n\\s+${job}\\s+[\\d.]+\\s+[\\d.]+\\s+-?[\\d.]+\\s+(-?[\\d.]+)`).exec(block);
  expect(row, `${setting} ${job}`).not.toBeNull();
  return Number(row![1]);
}

describe("the sea's speed switches in turns: the Mac flight (speed-seaturns)", () => {
  it('launches the battle from before its first salvo to its end, in words the game knows', () => {
    const { words } = rehearsed(flown());
    const asked = words.trim().split('\n');
    expect(asked).toEqual([expect.stringMatching(/tool\/timed\.sh$/), 'speed-seaturns', '620', 'take', '-TheaterSeaBattle=two-lines', '-TheaterSeaBattleFrom=245', '-TheaterSeaBench=15,end',
      '-TheaterLookTimeFrom=25', '-TheaterMore=1', '-TheaterFightEveryLook', '-TheaterLookTimeSettle=2.5', '-TheaterLookTimeMeasure=7.5', expect.stringMatching(/^-TheaterLookTime=base\|/)]);
    for (const word of ['TheaterSeaBattle=', 'TheaterSeaBattleFrom=', 'TheaterSeaBench=']) {
      expect(sea + read('Campaign/CampaignGameMode.cpp'), word).toContain(`TEXT("${word}")`);
    }
    for (const word of ['TheaterLookTime=', 'TheaterLookTimeFrom=', 'TheaterLookTimeSettle=', 'TheaterLookTimeMeasure=']) {
      expect(look, word).toContain(`TEXT("${word}")`);
    }
    // ("15,end": no number, so the scene plays to the battle's end and closes the game itself)
    expect(sea).toContain('BenchUntil = BenchSpan > 0.0 ? ThreadsFrom + FMath::Max(10.0, BenchSpan) : 1.0e12;');
    expect(sea).toMatch(/if \(BenchUntil > 0\.0 && \(RealT >= BenchUntil \|\| S\.BattleT >= S\.EndT \+ 12\.0\)\)\s*\{\s*Quit\(/);
    // (the recording: the fleets in range of each other just after the flight begins, and the whole of it inside the flight's limit)
    const lines = JSON.parse(readFileSync(`${root}/Content/Data/SeaBattles/two-lines.json`, 'utf8'));
    const first = lines.views.flatMap((v: any) => v.events).find((e: any) => e.what === 'contact').t, last = lines.views[lines.views.length - 1].t;
    expect(first).toBeGreaterThan(245);
    expect(first).toBeLessThan(260);
    expect(30 + last + 12 - 245).toBeLessThan(620 - 120); // (half a minute to start, twelve seconds past the end, and two minutes to spare)
  });

  it("turns only switches the game has, each read every frame, with today's way between every two", () => {
    const sets = rehearsed(flown()).words.match(/-TheaterLookTime=(.*)/)![1].split('|');
    expect(sets).toEqual(['base', 'aside:tc.Speed.SeaAside=1', 'puffs:tc.Speed.LeanPuffs=1,tc.Speed.BriskPuffs=1', 'all:tc.Speed.SeaAside=1,tc.Speed.LeanPuffs=1,tc.Speed.BriskPuffs=1,tc.Speed.HoldAway=1']);
    for (const name of sets.join(',').match(/tc\.Speed\.\w+/g)!) {
      expect(speed, name).toMatch(new RegExp(`TEXT\\("${name.replace(/\./g, '\\.')}"\\), 0,`));
    }
    expect(look).toContain('return Slot % 2 == 0 ? 0 : 1 + (Slot / 2) % (LookTimeSets.Num() - 1);');
    // (the graphics thread's switch for the foam, once the built game has it)
    expect(rehearsed(flown({ foam: true }), ' TEXT("tc.Speed.LeanFoam")').words).toContain('|foam:tc.Speed.LeanFoam=2|all:tc.Speed.SeaAside=1,tc.Speed.LeanPuffs=1,tc.Speed.BriskPuffs=1,tc.Speed.HoldAway=1,tc.Speed.LeanFoam=2');
  });

  it('reads what each setting takes off the game thread, and by which job', () => {
    const { status, said } = rehearsed(flown());
    expect(status, said).toBe(0);
    // (aside: the shorter of the foam, 2.5 ms, and the kit, 1.2 to 3; puffs: a third of the kit and the sending's 0.6; all: the table's 1.5 as well)
    expect(saved(said, 'aside', 'EffectsKitHere')).toBeGreaterThan(1.2);
    expect(saved(said, 'aside', 'game')).toBeGreaterThan(1.2);
    expect(saved(said, 'aside', 'game')).toBeLessThan(2.6);
    expect(Math.abs(saved(said, 'aside', 'SeaMarks'))).toBeLessThan(0.05);
    expect(saved(said, 'puffs', 'EffectsSend')).toBeCloseTo(0.6, 1);
    expect(Math.abs(saved(said, 'puffs', 'MapUpdate'))).toBeLessThan(0.05);
    expect(saved(said, 'all', 'MapUpdate')).toBeCloseTo(1.48, 1);
    expect(saved(said, 'all', 'game')).toBeGreaterThan(saved(said, 'aside', 'game') + 1.5);
    expect(said).toMatch(/SeaWrecks +never ran/); // (a job with no line in the log is said to be so, not given as 0)
    expect(said).toContain('Sea battle: the bench run is over; quitting.');
    expect(said).not.toContain('NEVER WENT');
    // (five or more reports of each: one odd window cannot carry the middle)
    for (const name of ['aside', 'puffs', 'all']) {
      expect(Number(new RegExp(`${name}: (\\d+) reports`).exec(said)![1]), name).toBeGreaterThanOrEqual(5);
    }
  });

  it("leaves the launch's own seconds out: only reports with the scene in them count", () => {
    const { said } = rehearsed(flown());
    const count = Number(/windows, (\d+) speed reports/.exec(said)![1]);
    expect(count).toBe([...flown().matchAll(/SeaTick /g)].length);
    expect(count).toBeLessThan([...flown().matchAll(/Speed: 5\.0 s/g)].length);
  });

  it('is not marked as flown where the switch did not reach the scene, or the launch was too short, or left no log', () => {
    const still = rehearsed(flown({ aside: false }));
    expect(still.status).not.toBe(0);
    expect(still.said).toContain('THE KIT NEVER WENT TO THE OTHER CORE');
    const short = rehearsed(flown({ end: 45 }));
    expect(short.status).not.toBe(0);
    expect(short.said).toContain('no reading of aside in this flight');
    expect(rehearsed(null).status).not.toBe(0);
  });

  it('is flown by name only, and stays out of a game without the switch', () => {
    const list = night.slice(night.indexOf('\n[ $# -gt 0 ] || set -- '));
    expect(list.slice(0, list.indexOf('\n', 1))).not.toContain('speed-seaturns');
    expect(night).toMatch(/speed-seaturns\) if ! has "tc\.Speed\.SeaAside" Campaign\/TheaterSpeed\.cpp; then out "\$n"/);
    expect(night).toMatch(/#   speed-seaturns +8 min BY NAME ONLY/);
  });
});
