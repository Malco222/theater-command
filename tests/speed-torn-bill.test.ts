// What the ground torn up by shells and tracks costs the Mac's graphics chip, pass by pass (26 December 2026; the bill the
// thread "Continue cutting waste from the graphics" asked for beside its far shell holes). night-speed.sh's
// speed-tornbill-pro and speed-tornbill-nor hold one placed eye over the most torn ground late in a fight and hide the
// holes, then the vehicles' marks, in turns while the engine's bill is running; gputurns.py reads it from the eye on.
// Held here: the pieces fly by name only; the holes' and the marks' names are the game's own; the launch is stopped only
// once the engine's table is whole (it is written when its frames are reached, and never for a game that quit before);
// the windows of the run up to the eye are not read; a launch that hid nothing is not marked as flown.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs its functions)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join, resolve } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('TORNPRO="'), night.indexOf('\n# what a field of beet costs (26 Dec, asked by the graphics thread;'));
const piece = night.slice(night.indexOf('  speed-tornbill-pro|speed-tornbill-nor) if'), night.indexOf('  speed-beet-nor|speed-beet-vin) if'));
const COLUMNS = ['FrameTime', 'GPUTime', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Unaccounted'];

/** A made-up bill of `frames` frames and its log: the holes cost 0.8 ms (0.5 base pass, 0.3 shadow pages) once the eye stands. */
function made(frames: number, eyeAt: number, hid: number): { csv: string; log: string } {
  const rows: string[] = [], log: string[] = [];
  const say = (n: number, text: string): number => log.push(`[2026.12.28-04.${String(30 + Math.floor(n / 2700))}.${String(Math.floor(n / 45) % 60).padStart(2, '0')}:000][${String(n % 1000).padStart(3)}]LogTheater: Display: ${text}`);
  const sets = ['noholes', 'nomarks', 'holeshade'];
  let n = 0;
  for (let k = 0; n < frames; ++k) {
    const name = k % 2 === 0 ? 'base' : sets[((k - 1) / 2) % 3], from = n;
    const [kinds, parts] = name === 'nomarks' ? ['LandTorn1+LandRuts', 600] : ['LandTorn0+LandCraters', hid];
    if (name.startsWith('no')) say(n, `Speed probe: tc.Speed.ProbeHide "${kinds}" hid ${parts} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    for (; n < from + 120; ++n) {
      if (n === eyeAt) say(n, 'Land battle: placed eye 00 from 204.0 s for 180 s: at 1700, 900, 70.0 m up, looking at 1700, 1300');
      // (before the eye the holes seem to cost 9 ms: windows that must not be read)
      const off = name === 'noholes' ? (n < eyeAt ? 9 : 0.5) : 0, shade = name === 'noholes' ? 0.3 : 0;
      rows.push(`,22.2,${(18 - off - shade).toFixed(3)},${(10 - off).toFixed(3)},${(4 - shade).toFixed(3)},4`);
    }
    say(n, `Whole look timing: window ${k + 1}, ${name}: 45.0 frames a second (game 7.00 ms, draw 9.00 ms, graphics chip ${(18 - (name === 'noholes' ? 0.8 : 0)).toFixed(2)} ms), 68 frames timed, 0 longer than 0.1 s left out`);
  }
  return { csv: `EVENTS,FrameTime\n${rows.join('\n')}\nEVENTS,${COLUMNS.join(',')}\n[HasHeaderRowAtEnd],1,[platform],Mac\n`, log: `${log.join('\n')}\n` };
}

describe("the torn ground's bill, pass by pass (speed-tornbill-pro, speed-tornbill-nor)", () => {
  it('flies by name only, in a game with the probe, under one eye held past the end of the fight', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    for (const name of ['speed-tornbill-pro', 'speed-tornbill-nor']) {
      expect(list).not.toContain(name);
      expect(night).toMatch(new RegExp(`^#   ${name} 6 min BY NAME ONLY`, 'm'));
    }
    expect(piece).toContain('! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp');
    expect(piece).toContain('tornbill "$n" "$TORNPRO" -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17');
    expect(piece).toContain('tornbill "$n" "$TORNNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11');
    for (const name of ['TORNPRO', 'TORNNOR']) {
      const [one, two] = fn.match(new RegExp(`${name}="([^"]+)"`))![1].split(',').map((e) => e.split('/').map(Number));
      expect(one).toHaveLength(9);
      expect(two.slice(2)).toEqual(one.slice(2)); // (180 s is the most one eye takes: the second goes on where it stood)
      expect(two[0]).toBe(one[0] + one[1]);
    }
    // (the eye never ends because the battle's clock stands still 8 s after the fight)
    expect(readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8')).toContain('S.Battle = FMath::Min(S.Rec.End + 8.0, S.Battle + Real * S.SpeedNow / S.Life);');
  });

  it("hides the holes and the marks by the game's own names", () => {
    const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    expect(battle).toContain('TEXT("LandTorn%d_%d_%d"), Piece->Kind, Piece->A, Piece->B');
    expect(battle).toMatch(/Piece->Kind == 0 &&[^\n]*S\.Holes\.Patches\(\)/);
    expect(battle).toMatch(/Piece->Kind == 1 &&[^\n]*S\.Ruts\.Patches\(\)/);
    expect(battle).toContain('TEXT("LandCraters%d")');
    expect(battle).toContain('TEXT("LandRuts%d")');
    expect(fn.match(/tc\.Speed\.Probe(?:Hide|NoShade)=[^"|]+/g)).toEqual(['tc.Speed.ProbeHide=LandTorn0+LandCraters', 'tc.Speed.ProbeHide=LandTorn1+LandRuts', 'tc.Speed.ProbeNoShade=LandTorn0+LandCraters']);
  });

  const flown = (how: 'whole' | 'nothing hidden' | 'no table'): { said: string; code: number | null; stopped: boolean } => {
    const room = mkdtempSync(join(tmpdir(), 'torn-')), { csv, log } = made(6000, 1500, how === 'nothing hidden' ? 0 : 200);
    for (const d of ['logs', 'shots', 'o', 'tool', 'w', 'p/Saved/Profiling/CSV']) mkdirSync(join(room, d), { recursive: true });
    writeFileSync(join(room, 'flown.log'), log);
    writeFileSync(join(room, 'half.csv'), csv.slice(0, csv.length / 2));
    writeFileSync(join(room, 'whole.csv'), csv);
    // (price() stands in: the log first, then half a table, then the whole one; the "game" runs until it is stopped)
    writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; W="${room}/w"; P="${room}/p"; TC="${room}"; HOME="${room}"; TORNPOLL=0.05; TORNCAP=${how === 'no table' ? 1 : 30}
clean() { sed 's/^.*Display: //'; }
has() { return 1; }
dirname() { echo "${resolve(tools)}"; }
price() { local n="$1" t="$P/Saved/Profiling/CSV/Profile(1).csv" i=0; { echo "LogInit: Command Line: $*"; cat "$D/flown.log"; } > "$D/logs/$n.log"; cp "$D/logs/$n.log" "$O/gpu/$n.log"; sleep 0.3
  if [ "${how}" != "no table" ]; then cp "$D/half.csv" "$t"; sleep 0.4; [ -e "$W/$n.stop" ] && echo "STOPPED TOO SOON"; cp "$D/whole.csv" "$t"; fi
  while [ ! -e "$W/$n.stop" ] && [ $i -lt 60 ]; do sleep 0.1; i=$((i + 1)); done; [ "${how}" = "no table" ] && return 1; mv "$t" "$O/gpu/$n.csv"; }
${fn}
tornbill speed-tornbill-pro "$TORNPRO" -TheaterLandLive=prokhorovka-1943
`);
    const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
    return { said: ran.stdout + ran.stderr, code: ran.status, stopped: existsSync(join(room, 'w/speed-tornbill-pro.stop')) };
  };

  it('stops the launch once the table is whole and tells the price put in, from the eye on', () => {
    const { said, code, stopped } = flown('whole');
    expect(stopped).toBe(true);
    expect(said).not.toContain('STOPPED TOO SOON');
    const holes = said.slice(said.indexOf('== noholes: '));
    expect(holes).toMatch(/GPU\/Basepass +10\.00 -> +9\.50 +saved +\+0\.50 give or take 0\.00/);
    expect(holes).toMatch(/GPU\/ShadowDepths +4\.00 -> +3\.70 +saved +\+0\.30 give or take 0\.00/);
    expect(said).toContain('SO what tc.Speed.ProbeHide "LandTorn0+LandCraters" hides (200 parts at the most)');
    expect(said).toContain('SO what tc.Speed.ProbeHide "LandTorn1+LandRuts" hides (600 parts at the most)');
    expect(code).toBe(0);
  });

  // (26 Dec: Unreal's own debug drawing took 0.2 to 0.4 ms of the chip in every list of passes of 24 December and shows
  // nothing. Those launches asked for the shadow maps' figures too, which may be what turned it on)
  it("tells whether the engine's debug drawing runs without the shadow maps' figures", () => {
    const tell = night.slice(night.indexOf('DEBUGASK="'), night.indexOf('\ntornbill() {'));
    const bills = night.split('\n').filter((line) => line.includes('"$DEBUGASK"'));
    expect(bills).toHaveLength(2); // (the map's and the torn ground's)
    for (const line of bills) {
      expect(line).not.toContain('-csvCategories');
      expect(line).toContain('r.ProfileGPU.ShowUI=0'); // (else the list opens a window over the game)
    }
    expect(night.match(/^  debugpass "\$n"$/gm)).toHaveLength(2);
    const pass = (name: string, ms: string): string => `[2026.12.28-04.31.00:000][500]LogRHI: Display:     ┃     0 │      0 │  0.0% ┊          │ 0.003 ms ┃     0 │   1.2% ┊          │  ${ms} ms ┃                   ${name}                    ┃`;
    const tree = ['[2026.12.28-04.31.00:000][500]LogRHI: Display: GPU Profile for Frame 2500 - Graphics pipeline 0 - GPU 0', pass('Tonemap 1441x878 (PS GammaOnly=0)', '0.247')];
    const said = (lines: string[]): string => {
      const room = mkdtempSync(join(tmpdir(), 'debug-'));
      mkdirSync(join(room, 'gpu'));
      writeFileSync(join(room, 'gpu/x.log'), `${lines.join('\n')}\n`);
      writeFileSync(join(room, 'fn.sh'), `O="${room}"\n${tell}\ndebugpass x\n`);
      const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
      return ran.stdout + ran.stderr;
    };
    const runs = said(['r.ShaderPrint = "1"      LastSetBy: Code', ...tree, pass('Debug Drawing', '0.227')]);
    expect(runs).toContain("THE ENGINE'S DEBUG DRAWING RUNS WITHOUT THE SHADOW MAPS' FIGURES TOO: 0.227 ms of the chip");
    expect(runs).toContain('(r.ShaderPrint = "1" LastSetBy: Code)');
    const not = said(['r.ShaderPrint = "0"      LastSetBy: Constructor', ...tree]);
    expect(not).toContain("the engine's debug drawing is not in this launch (r.ShaderPrint = \"0\" LastSetBy: Constructor)");
    expect(said(['nothing'])).toContain('the engine listed no passes');
  });

  it('marks neither a launch that hid no hole nor one without its table', () => {
    const none = flown('nothing hidden');
    expect(none.said).toContain('NOTHING OF LandTorn0+LandCraters WAS HIDDEN');
    expect(none.said).toContain('no bill of the torn ground from this launch');
    expect(none.code).toBe(1);
    const bare = flown('no table');
    expect(bare.said).toContain('no table after 1 s (its frames were not reached): stopped');
    expect(bare.stopped).toBe(true);
    expect(bare.code).toBe(1);
  });
});
