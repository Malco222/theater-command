// Whether the Mac's graphics chip draws every solid shape twice for nothing (26 December 2026; the thread "Continue
// cutting waste from the graphics" asked). night-speed.sh's speed-onedepthmake-nor makes the shaders once,
// speed-onedepth-nor flies one battle as built, drawn once, drawn once, as built, and onedepth.py sets the passes side
// by side under each held eye. Held here: both fly by name only; the words are the launch's alone and reach the game's
// shipped settings nowhere; a launch that made shaders under its eyes, or in which the words did not hold, or whose sun
// throws its shadows another way, is no reading; a gain in the open and a loss under leaves is told as both.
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
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('ONEDEPTHWORDS="'), night.indexOf('\n# what a field of beet costs (26 Dec, asked by the graphics thread;'));
const COLUMNS = ['FrameTime', 'GPUTime', 'GPU/Prepass', 'GPU/RenderVelocities', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Unaccounted', 'RenderThreadTime', 'PhysicalUsedMB'];

interface Launch { first: number[]; paint: number[]; shade?: number; making?: number; add?: number }
/** A made-up launch: three eyes of 400 frames from frame 1500 on, each with its own price of the first drawing and of the paint. */
function made({ first, paint, shade = 2, making, add = 0 }: Launch): { csv: string; log: string } {
  const rows: string[] = [], log: string[] = ['LogInit: made up'];
  const say = (n: number, text: string): number => log.push(`[2026.12.28-04.${String(30 + Math.floor(n / 2700))}.${String(Math.floor(n / 45) % 60).padStart(2, '0')}:000][${String(n % 1000).padStart(3)}]LogTheater: Display: ${text}`);
  for (let n = 0; n < 2700; ++n) {
    const eye = n < 1500 ? -1 : Math.floor((n - 1500) / 400), into = n < 1500 ? 0 : (n - 1500) % 400;
    if (n % 100 === 0) say(n, 'Speed: made');
    if (eye >= 0 && into === 0) { if (eye > 0) say(n, `Land battle: placed eye 0${eye - 1} done at 40.0 s: 1 stills`); say(n, `Land battle: placed eye 0${eye} from ${4 + eye * 40}.0 s for 36 s: at 1, 1, 2.0 m up, looking at 3, 3`); }
    if (n === making) say(n, 'Speed: shader jobs under way, 12 as of this frame: a material first drawn');
    // (the first two seconds under an eye and a frame with a still in it are dear: they must not be read)
    const odd = into < 90 ? 7 : 0, still = into === 200, f = eye < 0 ? 9 : first[eye], p = (eye < 0 ? 9 : paint[eye]) + odd + add;
    rows.push(`,${still ? 400 : 25},${f + p + shade + 8},${(f * 0.2).toFixed(3)},${(f * 0.8).toFixed(3)},${p.toFixed(3)},${shade},3,14,${f > 0.25 ? 10200 : 8200}`);
  }
  return { csv: `EVENTS,FrameTime\n${rows.join('\n')}\nEVENTS,${COLUMNS.join(',')}\n[HasHeaderRowAtEnd],1,[platform],Mac\n`, log: `${log.join('\n')}\n` };
}
const BUILT: Launch = { first: [2.8, 3, 2.6], paint: [3.5, 4, 3.8] };
function read(launches: Launch[], names = ['built', 'once', 'once', 'built']): string {
  const room = mkdtempSync(join(tmpdir(), 'once-'));
  launches.forEach((l, k) => { const { csv, log } = made(l); writeFileSync(join(room, `n-${k + 1}.csv`), csv); writeFileSync(join(room, `n-${k + 1}.log`), log); });
  const ran = spawnSync('python3', ['-I', `${tools}/onedepth.py`, room, ...launches.map((_, k) => `n-${k + 1}=${names[k]}`)], { encoding: 'utf8' });
  return ran.stdout + ran.stderr;
}

describe('every solid shape drawn once (speed-onedepthmake-nor, speed-onedepth-nor)', () => {
  it('flies by name only, and the words are the launch\'s alone', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    expect(list).not.toContain('onedepth');
    expect(night).toMatch(/^#   speed-onedepthmake-nor {2}30 to 50 min {2}BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-onedepth-nor 14 min BY NAME ONLY/m);
    const words = spawnSync('bash', ['-c', `${fn.split('\n')[0]}\necho "$ONEDEPTHWORDS"`], { encoding: 'utf8' }).stdout.trim();
    const set = '[/Script/Engine.RendererSettings]:r.';
    expect(words).toBe(`-ini:Engine:${set}Nanite=0,${set}DBuffer=0,${set}VirtualTextures=0,${set}VelocityOutputPass=1,${set}EarlyZPass=0`);
    expect(words).not.toContain('ProjectEnabled'); // (the sun's virtual shadows ask for it since Unreal 5.6)
    const ini: string = readFileSync('unreal/TheaterCommand/Config/DefaultEngine.ini', 'utf8');
    for (const word of ['r.Nanite', 'r.DBuffer', 'r.VelocityOutputPass', 'r.EarlyZPass']) expect(ini).not.toContain(word);
  });

  it('says what it saves eye by eye, without the cut, the stills and the run up to the eye', () => {
    const said = read([BUILT, { first: [0, 0, 0], paint: [4.3, 5, 4.6] }, { first: [0, 0, 0], paint: [4.3, 5, 4.6] }, BUILT]);
    expect(said).toMatch(/== eye 0:[^\n]*\n +drawing for depth and movement +2\.80 -> +0\.00 +saved +\+2\.80 give or take 0\.00\n +painting \(GPU\/Basepass\) +3\.50 -> +4\.30 +saved +-0\.80/);
    expect(said).toMatch(/== eye 2:[\s\S]*ALL PASSES +8\.40 -> +6\.60 +saved +\+1\.80 give or take 0\.00/);
    expect(said).toMatch(/memory the game holds, MB +10200 -> +8200 +saved +\+2000/);
    expect(said).toContain('IT PAYS under every eye, 1.8 to 2.0 ms of the chip a frame');
  });

  it('tells a gain in the open and a loss under leaves as both', () => {
    const once: Launch = { first: [0, 0, 0], paint: [4, 7.6, 6.4] };
    expect(read([BUILT, once, once, BUILT])).toContain('MIXED: drawn once it is cheaper under eye 0 and dearer under eye 1');
    const dear: Launch = { first: [0, 0, 0], paint: [7, 8, 7] };
    expect(read([BUILT, dear, dear, BUILT])).toContain('DRAWING ONCE IS DEARER under eye 0, eye 1, eye 2');
    // (a difference no larger than the launches' own is none)
    expect(read([BUILT, { first: [0, 0, 0], paint: [5.5, 6.2, 5.6] }, { first: [0, 0, 0], paint: [5.5, 6.2, 5.6], add: 2 }, { ...BUILT, add: 2 }])).toContain('NO SURE DIFFERENCE');
  });

  it('takes no launch for a reading that is not what its name says', () => {
    const once: Launch = { first: [0, 0, 0], paint: [4.3, 5, 4.6] };
    const late = read([BUILT, { ...once, making: 1900 }, once, BUILT]);
    expect(late).toContain('n-2 (drawn once): NOT COUNTED; shaders were made 1 times under its eyes');
    expect(late).toContain('Only one good launch of a kind');
    expect(read([BUILT, { ...once, making: 700 }, once, BUILT])).not.toContain('NOT COUNTED'); // (before the eyes it does no harm)
    expect(read([BUILT, BUILT, BUILT, BUILT])).toMatch(/THE WORDS DID NOT HOLD[\s\S]*NO READING/);
    expect(read([BUILT, { ...once, shade: 0.1 }, { ...once, shade: 0.1 }, BUILT])).toMatch(/THE SUN'S SHADOWS ARE DRAWN IN ANOTHER WAY[^\n]*NO READING/);
  });

  /** The piece itself, with stand-ins for the launches. */
  const flown = (call: string, free: number, logs: string[] = []): { said: string; code: number | null; words: string } => {
    const room = mkdtempSync(join(tmpdir(), 'onedepth-'));
    for (const d of ['logs', 'shots', 'o/gpu', 'o/onedepth', 'tool', 'w']) mkdirSync(join(room, d), { recursive: true });
    const once: Launch = { first: [0, 0, 0], paint: [4.3, 5, 4.6] };
    [BUILT, once, once, BUILT].forEach((l, k) => { const { csv, log } = made(l); writeFileSync(join(room, `${k + 1}.csv`), csv); writeFileSync(join(room, `${k + 1}.log`), log); });
    logs.forEach((log, k) => writeFileSync(join(room, `make-${k + 1}.log`), log));
    writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; W="${room}/w"; TC="${room}"; HOME="${room}"; END=99999999999; ONEDEPTHFREE=${free}
clean() { sed 's/^.*Display: //'; }
levels() { echo "sg.ShadowQuality=2"; }
dirname() { echo "${resolve(tools)}"; }
tornstop() { :; }
price() { local n="$1"; echo "$n: \${#G[@]} \${G[*]} $*" >> "$D/words"; cp "$D/\${n##*-}.csv" "$O/gpu/$n.csv"; cp "$D/\${n##*-}.log" "$O/gpu/$n.log"; }
fly() { local n="$2"; echo "$*" >> "$D/words"; cp "$D/make-\${n##*-}.log" "$D/logs/$n.log"; }
${fn}
${call}
`);
    const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
    return { said: ran.stdout + ran.stderr, code: ran.status, words: existsSync(join(room, 'words')) ? readFileSync(join(room, 'words'), 'utf8') : '' };
  };

  it('flies as built, once, once, as built, and reads the four', () => {
    const { said, code, words } = flown('onedepth speed-onedepth-nor', 20000);
    expect(words.trim().split('\n').map((l) => l.includes('r.EarlyZPass=0'))).toEqual([false, true, true, false]);
    expect(words).not.toContain('-csvCategories'); // (it may switch on a drawing of the engine's own)
    expect(said).toContain('IT PAYS under every eye');
    expect(code).toBe(0);
  });

  it('is not begun on a full disk', () => {
    for (const call of ['onedepth speed-onedepth-nor', 'onedepthmake speed-onedepthmake-nor']) {
      const { said, code, words } = flown(call, 3000);
      expect(said).toContain('not begun: 3000 MB free on the disk');
      expect(words).toBe('');
      expect(code).toBe(1);
    }
  });

  it('makes the shaders in one launch, or two where the first was not done', () => {
    const line = (text: string): string => `[2026.12.28-04.31.00:000][500]LogTheater: Display: ${text}\n`;
    const ready = line('Land battle: the materials ready after 212.4 s'), done = line('Speed: shader jobs done: at most 900 under way over 1210.50 s (90 frames, the longest 80 ms, 3 of them over 33 ms); none for 60 frames since');
    const under = line('Speed: shader jobs under way, 340 as of this frame: a material first drawn');
    const one = flown('onedepthmake speed-onedepthmake-nor', 20000, [under + ready + done]);
    expect(one.words.trim().split('\n')).toHaveLength(1);
    expect(one.words).toContain('r.EarlyZPass=0');
    expect(one.words).toContain('-TheaterSet=sg.ShadowQuality=2'); // (the paints of the picture levels the priced launches fly at)
    expect(one.said).toContain('1 spells of making shaders, 1210 s in all');
    expect(one.code).toBe(0);
    expect(flown('onedepthmake speed-onedepthmake-nor', 20000, [under + ready + done + under, ready]).words.trim().split('\n')).toHaveLength(2);
    expect(flown('onedepthmake speed-onedepthmake-nor', 20000, [under + done, ready]).words.trim().split('\n')).toHaveLength(2);
  });
});
