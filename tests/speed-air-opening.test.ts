// How long an air battle stands behind its black, with and without the switches that go at that wait (26 December 2026;
// the thread "Continue making the whole game faster" asked). night-speed.sh's speed-quickplanes flies the raid on Bremen
// in launches of their own and raidopening.py lays their lines side by side. Held here: it flies by name only and only in
// a game that has the switch; every launch names every switch, so that none is left to what the game comes with; a launch
// ends soon after its opening, the one that is looked at once it has seen the soot; a launch flown again is watched
// again; and a raid that never opened is no reading.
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
const fn = night.slice(night.indexOf('openstop() {'), night.indexOf('\n# (25 Dec, asked for by the graphics thread) the raid on Bremen with both cloud cuts'));

const line = (second: number, text: string): string => `[2026.12.27-05.${String(10 + Math.floor(second / 60)).padStart(2, '0')}.${(second % 60).toFixed(3).padStart(6, '0').replace('.', ':')}][ 71]LogTheater: Display: ${text}\n`;
/** A raid's opening as the Mac's logs of 24 December tell it. */
const opening = (held: number, ready: number, torn: number): string =>
  line(1, 'Air battle: new B-17: her 3 meshes made in 164 ms (her guns with her body).')
  + line(2, `Air battle: wings and tails that tear off: on (the Battle rules card, or -TheaterAirTornOff): the new B-17 in 6 parts and 10 torn ends, cut in 139 ms, their meshes made in ${torn} ms.`)
  + line(5, 'Air battle: painted aircraft: MustangBare: its 1 meshes made in 19 ms.')
  + line(5, `Air battle: the raid's 8 aircraft shapes made ready under the opening's black (24 near and far shapes new this run), with their copies' meshes, in ${ready} ms.`)
  + line(7, `Air battle: the opening held ${held.toFixed(2)} s behind its black frame (12 frames, the slowest 4762 ms; the frames quick again); the flyover begins. (-TheaterAirNoCurtain: the old opening)`);
const soot = (second: number, mesh: number): string => line(second, `Air battle: the soot behind the new B-17's engine 3, stage 3: 31 ms on a thread, its mesh ${mesh.toFixed(1)} ms.`);
const long = (second: number, ms: number): string => line(second, `Speed: a long frame, ${ms} ms (game ${ms}.4, draw 11.2, graphics chip 13.8 ms); its jobs in ms: EffectsWait 4.5`);

function read(logs: Record<string, string>): { said: string; code: number | null } {
  const room = mkdtempSync(join(tmpdir(), 'raidopening-'));
  const args = Object.entries(logs).map(([name, text]) => { writeFileSync(join(room, `${name.split('=')[0]}.log`), text); return `${join(room, name.split('=')[0]!)}.log=${name.split('=')[1]}`; });
  const ran = spawnSync('python3', ['-I', `${tools}/raidopening.py`, ...args], { encoding: 'utf8' });
  return { said: ran.stdout + ran.stderr, code: ran.status };
}

describe('the black before an air battle opens', () => {
  it('flies by name only, and only in a game that has the switch', () => {
    const list = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- '))!;
    expect(list).not.toContain('speed-quickplanes');
    expect(night).toContain(`speed-quickplanes) if has '"tc.Speed.QuickPlanes"' Battle/AirHull.cpp; then once "$NOW$n" quickplanes "$n"; else out "$n"`);
  });

  it('sets each way beside the first, and tells what the soot costs in sight', () => {
    const { said, code } = read({
      'a=as it comes': opening(5.7, 3574, 839) + soot(160, 57.1) + long(160.009, 69) + soot(170, 20) + long(171, 40),
      'b=quick planes': opening(5.0, 2874, 240) + soot(160, 6),
      'c=as it comes': opening(5.9, 3554, 841),
    });
    expect(said).toContain('a.log (as it comes): black for 5700 ms, its slowest frame 4762; 8 aircraft made ready in 3574 ms, of it the new B-17 164, her torn parts 839');
    expect(said).toContain('== as it comes: black for 5.80 s in the middle of 2 launches (0.20 s apart), the aircraft 3.56 s of it');
    expect(said).toContain('== quick planes: black for 5.00 s in the middle of 1 launch, the aircraft 2.87 s of it: -0.80 s on the wait, -0.69 s on the aircraft');
    expect(said).toContain('-- as it comes: soot behind a burning engine made 2 times in sight: its mesh 39 ms in the middle, 57 at the most; 1 of them in a long frame, 69 ms in the middle, 69 at the most');
    expect(said).toContain('-- quick planes: soot behind a burning engine made 1 times in sight: its mesh 6 ms in the middle, 6 at the most; 0 of them in a long frame\n');
    expect(code).toBe(0);
  });

  it('is no reading where no raid opened', () => {
    const { said, code } = read({ 'a=as it comes': line(1, 'Air battle: begun') });
    expect(said).toContain('NO READING');
    expect(code).toBe(1);
  });

  /** The piece itself, with a stand-in for the launch: it writes its log line by line until it is told to stop. */
  const flown = (has: string, call = 'quickplanes speed-quickplanes', first = 0): { said: string; code: number | null; words: string[] } => {
    const room = mkdtempSync(join(tmpdir(), 'quickplanes-'));
    for (const d of ['logs', 'shots', 'o', 'tool', 'w']) mkdirSync(join(room, d), { recursive: true });
    writeFileSync(join(room, 'open'), opening(5.7, 3574, 839));
    writeFileSync(join(room, 'soot'), soot(100, 30));
    writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; W="${room}/w"; TC="${room}"; END=99999999999; OPENPOLL=0.05; OPENAFTER=0; OPENREST=0; void=${first}
clean() { sed 's/^.*Display: //'; }
dirname() { echo "${resolve(tools)}"; }
has() { case "$1" in ${has}) return 0;; esac; return 1; }
fly() { local n="$2" k=0; echo "$*" >> "$D/words"; rm -f "$W/$n.stop"; cp "$D/open" "$D/logs/$n.log"
  while [ ! -e "$W/$n.stop" ]; do k=$((k + 1)); [ $k -gt 300 ] && { echo "$n: NEVER STOPPED"; break; }; [ $((k % 5)) = 0 ] && cat "$D/soot" >> "$D/logs/$n.log"; sleep 0.05; done
  echo "$n: $(grep -c 'the soot behind' "$D/logs/$n.log") soots by its end"
  [ $void = 1 ] && { void=0; mv "$D/logs/$n.log" "$D/logs/$n-void1.log"; sleep 0.4; fly "$@"; }; return 0; }
${fn}
${call}
`);
    const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
    return { said: ran.stdout + ran.stderr, code: ran.status, words: existsSync(join(room, 'words')) ? readFileSync(join(room, 'words'), 'utf8').trim().split('\n') : [] };
  };
  const set = (words: string[]): string[] => words.map((w) => w.replace(/^.*-TheaterSet=/, '').replace(/tc\.Speed\./g, ''));

  it('flies as it comes, quick, with all three, and as it comes again, every switch named each time', () => {
    const { said, code, words } = flown('*');
    expect(set(words)).toEqual(['QuickPlanes=0,AirFileOnce=0,ModelFlat=0', 'QuickPlanes=1,AirFileOnce=0,ModelFlat=0', 'QuickPlanes=1,AirFileOnce=1,ModelFlat=1', 'QuickPlanes=0,AirFileOnce=0,ModelFlat=0']);
    for (const w of words) { expect(w).toContain('-TheaterAirBattle=bremen-b17'); expect(w).toContain('-TheaterAirRideType=B17'); }
    expect(said).not.toContain('NEVER STOPPED');
    expect(said).toMatch(/speed-quickplanes-1: [01] soots by its end/);
    expect(said).toMatch(/speed-quickplanes-2: [34] soots by its end/); // (the one that is looked at flies on until the soot is made)
    expect(said).toContain('== all that go at the wait: black for 5.70 s');
    expect(code).toBe(0);
  });

  it('flies three where the game has the one switch only, and watches a launch flown again', () => {
    const { said, code, words } = flown('*QuickPlanes*', undefined, 1);
    expect(set(words)).toEqual(['QuickPlanes=0', 'QuickPlanes=0', 'QuickPlanes=1', 'QuickPlanes=0']);
    expect(said).not.toContain('NEVER STOPPED');
    expect(code).toBe(0);
  });
});
