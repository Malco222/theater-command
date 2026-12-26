// speed-allsame-vin (the Mac's speed flights, 26 December 2026): every saving of a land battle's that changes no picture,
// on at once and in turns with the game as built, through the film of Vinnitsa's fight. Each saving has its own job in the
// speed log, so they need no turns of their own. It is also the only flight that shows what a camera's cut costs in grass
// laid afresh: the general's walk of speed-straight-nor never cuts. Held here: the launch, on a stand-in for the game, that
// it asks for every such switch the game has and for no other, that the jobs it reads are the game's own, and settle.py's
// lines on the grass, over a log made up in the game's words.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's shell and Python tools)
import { execFileSync, spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const speed: string = readFileSync(`${root}/Source/TheaterCommand/Campaign/TheaterSpeed.cpp`, 'utf8');
const SAVINGS = ['LeanTracks', 'StraightMesh', 'SettleAhead', 'LeanPuffs', 'BriskPuffs', 'PuffsCores', 'NewsCores'];

const stamp = (s: number): string => `[2026.12.29-03.${String(Math.floor(s / 60)).padStart(2, '0')}.${String(Math.floor(s % 60)).padStart(2, '0')}:${String(Math.round((s % 1) * 1000)).padStart(3, '0')}][  1]LogTheater: Display: `;

/** Four minutes of the film: a cut every seven seconds, whose grass takes 12 ms as built and 4 over the cores. */
function flown(cuts: boolean): string {
  const events: [number, string][] = [[30, 'Whole look timing: begun, 2 settings (the first, base, the baseline, between every two others), each settled 2.5 s and timed 7.5 s, until the battle ends']];
  const on = (s: number): boolean => s >= 30 && Math.floor((s - 30) / 10) % 2 === 1;
  for (let w = 1; 30 + w * 10 <= 270; w++) {
    events.push([30 + w * 10, `Whole look timing: window ${w}, ${on(30 + w * 10 - 1) ? 'all' : 'base'}: 40.0 frames a second (game 12.00 ms, draw 21.00 ms, graphics chip 22.00 ms), 300 frames timed, 0 longer than 0.1 s left out`]);
  }
  const cut: number[] = [];
  for (let at = 33.2; cuts && at < 270; at += 7) {
    cut.push(at);
    events.push([at, 'Land battle: the film cuts at 9.00 s of battle: a track shot of 43, the film\'s last left for track; the lens at 1.00 2.00 3.00 looks at 4.00 5.00 6.00 through 18.2 degrees high']);
  }
  for (let at = 5.1; at < 270; at += 5.01) {
    const all = on(at - 2.5), worst = cut.some((c) => c > at - 5.01 && c <= at) ? (all ? 4 : 12) : 0.6;
    events.push([at, `Speed: 5.0 s, 40.0 frames a second (worst frame 40.0 ms; 9 of 200 over 33 ms, 0 of those beside the step player's look); game ${all ? '10.0' : '12.0'} ms, draw 21.0 ms, graphics chip 22.0 ms`]);
    events.push([at + 0.001, `Speed: ms a frame (jobs inside others are counted in both): LandTick 8.00 (worst 20.0), LandDrawArmour ${all ? '0.60' : '1.60'} (worst 5.0), LandPumpLive 0.50 (worst 9.0), LandClutter 0.10 (worst ${worst.toFixed(1)}), LandClutterMade 0.08 (worst ${(worst - 0.5).toFixed(1)})`]);
  }
  if (cuts) events.push([95.5, 'Speed: a long frame, 41 ms (game 28.0, draw 20.0, graphics chip 22.0 ms); its jobs in ms (inner jobs counted in their outer ones too): LandTick 24.0, LandClutter 12.0, LandClutterMade 11.5']);
  return `LogInit: Command Line: made up\n${events.sort((a, b) => a[0] - b[0]).map(([at, text]) => stamp(at) + text).join('\n')}\n`;
}

/** The night's own lines for the piece, in a game with these switches, the launch played by a stand-in. */
function rehearsed(switches: string, ticket = true): { said: string; words: string[] } {
  const folder = mkdtempSync(join(tmpdir(), 'allsame-'));
  try {
    mkdirSync(join(folder, 'game/Source/TheaterCommand/Campaign'), { recursive: true });
    writeFileSync(join(folder, 'game/Source/TheaterCommand/Campaign/TheaterSpeed.cpp'), switches);
    for (const made of ['tool', 'logs']) mkdirSync(join(folder, made));
    for (const reader of ['jobturns.py', 'settle.py', 'stutters.py']) writeFileSync(join(folder, 'tool', reader), readFileSync(`${tools}/${reader}`));
    writeFileSync(join(folder, 'made-up.log'), flown(true));
    if (ticket) writeFileSync(join(folder, 'vinnitsa.json'), '{}');
    writeFileSync(join(folder, 'words'), '');
    const part = (first: string, end: string): string => {
      const at = night.indexOf(first) + 1;
      expect(at, first).toBeGreaterThan(0);
      return night.slice(at, night.indexOf(end, at) + end.length);
    };
    writeFileSync(join(folder, 'fn.sh'), `D="${folder}"; O="${folder}/speed"; P="${folder}/game"; TC="${folder}"; TICKET="${folder}/vinnitsa.json"; NOW=""; mkdir -p "$O"
${part('\nhas() {', '\n')}
clean() { sed -E 's/^\\[[^]]*\\]\\[ *[0-9]+\\]LogTheater: (Display: )?//'; }
fly() { printf '%s\\n' "$@" > "$D/words"; cp "$D/made-up.log" "$D/logs/$2.log"; }
out() { echo "LEFT OUT $*"; }
once() { shift; "$@"; }
${part('\njobturns() {', 'return $c; }\n')}
${part('\nstutters() {', '; }\n')}
${part('\nallsame() {', 'return $c; }\n')}
n=speed-allsame-vin
case "$n" in
${part('\n  speed-allsame-vin) if', 'fi;;\n')}esac
`);
    const ran = spawnSync('bash', [join(folder, 'fn.sh')], { encoding: 'utf8' });
    expect(ran.stderr.replace(/.*heat\/heat.*\n/g, '')).toBe('');
    return { said: ran.stdout, words: readFileSync(join(folder, 'words'), 'utf8').trim().split('\n') };
  } finally {
    rmSync(folder, { recursive: true, force: true });
  }
}
const game = (names: string[]): string => names.map((name) => `TEXT("tc.Speed.${name}"), 0,`).join('\n');

describe('every saving that changes no picture, together, in the film (speed-allsame-vin)', () => {
  it('turns all of them on at once, only those the game has, and leaves itself out without the first', () => {
    const { words } = rehearsed(game(SAVINGS));
    expect(words).toContain(`-TheaterLookTime=base|all:${SAVINGS.map((name) => `tc.Speed.${name}=1`).join(',')}`);
    expect(words).toContain('-TheaterLandSide=none'); // (both staffs fight, the film has the camera)
    expect(words.some((w) => w.startsWith('-TheaterLandTicket=') && w.endsWith('vinnitsa.json'))).toBe(true);
    expect(rehearsed(game(['LeanTracks', 'NewsCores'])).words).toContain('-TheaterLookTime=base|all:tc.Speed.LeanTracks=1,tc.Speed.NewsCores=1');
    expect(rehearsed(game(['NewsCores'])).said).toContain('LEFT OUT speed-allsame-vin');
    expect(rehearsed(game(SAVINGS), false).said).toContain('LEFT OUT speed-allsame-vin no ticket');
  });

  it('asks for switches that are off as the game comes and say of themselves that the picture is the same', () => {
    for (const name of SAVINGS) {
      expect(speed, name).toMatch(new RegExp(`TEXT\\("tc\\.Speed\\.${name}"\\), 0,\\s*TEXT\\("[^"]*[Tt]he same (battle and the same )?picture either way`));
    }
  });

  it('reads jobs the game times', () => {
    const folder = `${root}/Source/TheaterCommand`;
    const sources = (['Battle', 'Effects'] as const).flatMap((part) => (readdirSync(`${folder}/${part}`) as string[]).filter((file) => file.endsWith('.cpp')).map((file) => readFileSync(`${folder}/${part}/${file}`, 'utf8') as string)).join('\n');
    const jobs = /\nallsame\(\) \{.*?JOBSOF="([^"]+)"/.exec(night)![1]!.split(' ');
    expect(jobs).toContain('LandDrawArmour');
    for (const job of jobs.filter((name) => name !== 'LandClutterMade')) { // (that one comes with the graphics thread's d2c798770)
      const named = job.startsWith('Land') ? `LAND_SCOPE(${job.slice(4)})` : job;
      expect(sources.includes(named) || sources.includes(`"${job}"`) || sources.includes(`(${job})`), job).toBe(true);
    }
  });

  it("says what each job's saving is, and the grass of the camera's cuts by setting", () => {
    const { said } = rehearsed(game(SAVINGS));
    const tracks = /\n +LandDrawArmour +(.*)/.exec(said)![1]!.trim().split(/ +/).map(Number);
    expect(tracks.slice(0, 3)).toEqual([1.6, 0.6, 1]);
    expect(said).toMatch(/\n {4}base +the grass 1 in 120 s .*worst 12\.0; in all 0\.10 ms a frame, worst frame 12\.0 at the middle of \d+ windows with a cut in them, 12\.0 of all\n/);
    expect(said).toMatch(/\n {4}all +the grass none in 120 s; in all 0\.10 ms a frame, worst frame 4\.0 at the middle of \d+ windows with a cut in them, 4\.0 of all\n/);
    expect(said).toMatch(/speed-allsame-vin: \d\d cuts of the film/);
    expect(said).toContain('speed-allsame-vin: what held the game thread in its long pictures:');
  });

  it('owns up where the camera never cut, as in speed-straight-nor', () => {
    const folder = mkdtempSync(join(tmpdir(), 'nocut-'));
    try {
      writeFileSync(join(folder, 'speed-straight-nor.log'), flown(false));
      const said = execFileSync('python3', ['-I', `${tools}/settle.py`, join(folder, 'speed-straight-nor.log')], { encoding: 'utf8' });
      expect(said).toMatch(/\n {4}all +the grass none in 120 s; in all no window with a cut of the film in it\n/);
    } finally {
      rmSync(folder, { recursive: true, force: true });
    }
  });
});
