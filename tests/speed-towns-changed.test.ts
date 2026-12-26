// What building the campaign map's towns again costs on the Mac, and what the whole-game thread's tc.Speed.TownsChanged
// spares of it (25 December 2026; 0 as it comes, 3ed21c434 on claude/project-thread-9ilk9l). Whenever one town changes,
// BuildTowns raises every town again and lays every square of country afresh: 203 to 278 ms of the game thread on the
// whole world in the Mac's logs of 24 December, twice as a sitting's first war opens and again when a yard is seated
// or a works wrecked. With the switch only the squares that came out different are laid. The game writes a line at
// every building, with the switch off too.
// night-speed.sh's piece speed-townschanged flies one step file four times on the whole world, the switch off, on, on,
// off; townsbuilt.py sets the game's lines side by side, building by building.
// Held here: the piece flies by name only and only in a game that has the switch; four launches, each way twice and
// neither with the first launch alone; the step file opens three wars and plays a month, from saved wars the piece
// unpacks; the reader tells a saving put into made-up logs, calls none where the launches overlap, expects none at
// the launch's own first building, reads two buildings that share one long frame, and says NO READING (so that the
// piece ends unmarked) where the game writes no line, a flight did not hold the switch, one way has no flight, or
// every square was still laid with the switch on.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const steps: string[] = readFileSync(`${tools}/open_war/towns-changed.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

type How = { on: boolean; says?: 'on' | 'off'; line?: boolean; laid?: number; spare?: boolean; raise?: number; extra?: boolean; drift?: number; calm?: boolean };

/** A made-up flight of the step file in the game's own words. */
function flown(how: How): string {
  const out: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  let n = 0;
  const stamp = () => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]`;
  const say = (text: string, kind = 'LogTheater: Display: ') => out.push(stamp() + kind + text);
  const built = (changed: number, first = false): number => {
    n += 1;
    const laidN = first || !how.on ? 554 : how.laid ?? changed;
    const laid = (how.spare ?? true) ? Math.round((140 * laidN) / 554) : 140;
    const raised = (how.raise ?? 96) + (n % 2), summed = how.on ? 4 : 0, rest = 12;
    const total = raised + summed + laid + rest + (how.drift ?? 0);
    if (how.line ?? true) say(`Towns built in ${total} ms: raised in ${raised}, summed in ${summed}, ${laidN} of 554 squares laid again in ${laid} (tc.Speed.TownsChanged ${how.says ?? (how.on ? 'on' : 'off')}), their grounds, flags and lights in ${rest}`, 'LogTheater: ');
    at += total;
    return total;
  };
  const frame = (game: number, jobs: [string, number][], draw = 3) => {
    at += 2;
    say(`Speed: a long frame, ${Math.min(game, 400)} ms (game ${game.toFixed(1)}, draw ${draw.toFixed(1)}, graphics chip 0.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${jobs.map(([j, ms]) => `${j} ${ms.toFixed(1)}`).join(', ') || 'none of the timed jobs'}`);
  };
  const after = () => { at += 60; frame(how.on ? 60 : 120, [], how.on ? 46 : 80); };
  out.push(`LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.TownsChanged=${how.on ? 1 : 0},tc.Speed.TidyAside=0`);
  const a0 = built(554, true);
  frame(2300 + a0, [['LoadTable', 2300 + a0], ['BuildTowns', a0]]);
  say(`Steps: ${steps.length} steps to play from /somewhere/towns-changed.steps.txt`);
  steps.forEach((line, k) => {
    const [verb, target = ''] = line.split('\t');
    if (verb === 'load' && k === 0) {
      // (a sitting's first war: the plots and the yards in the one long frame of LayOutWar)
      const a = built(90), b = built(98);
      frame(3400 + a + b, [['LayOutWar', 3400 + a + b], ['SculptedRead', 1100], ['SetLand', 700], ['BuildTowns', a + b], ['ShowBuildings', b + 3], ['SetTownPlots', a + 2]]);
      after();
    } else if (verb === 'load') {
      const a = built(90);
      frame(900 + a, [['LayOutWar', 900 + a], ['SetTownPlots', a + 2], ['BuildTowns', a]]);
      after();
      const b = built(98);
      frame(b + 20, [['ShowBuildings', b + 3], ['BuildTowns', b]]);
      after();
      if (how.extra) { const c = built(2); frame(c + 20, [['ShowBuildings', c + 3], ['BuildTowns', c]]); }
    } else if (verb === 'end-month') {
      at += 9000;
      // (as the rules play them: Germany's month of January 1944 wrecks no works and builds no town again; America's
      // first of March 1942, the sitting's last, wrecks one)
      if (k === steps.lastIndexOf('end-month') && !how.calm) {
        const a = built(10);
        frame(a + 30, [['ShowWrecked', a + 4], ['BuildTowns', a]]);
        after();
      } else frame(310, [['ShowWar', 300]]);
    }
    at += 1500;
    say(`Steps: ${k + 1} (line ${13 + 2 * k}) ${verb} ${target}: ${verb === 'load' ? 'does' : 'view'}`);
  });
  return `${out.join('\n')}\n`;
}

function read(flights: [string, How | null, string?][]): string {
  const dir = mkdtempSync(join(tmpdir(), 'towns-'));
  for (const [name, how] of flights) if (how) writeFileSync(join(dir, `${name}.log`), flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/townsbuilt.py`, dir, ...flights.map(([name, how, asked]) => `${name}=${asked ?? (how?.on ? 1 : 0)}`)], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}
const four = (off: Partial<How> = {}, on: Partial<How> = {}): [string, How][] => [['t-1', { on: false, ...off }], ['t-2', { on: true, ...on }], ['t-3', { on: true, ...on }], ['t-4', { on: false, ...off }]];

describe('what building the towns again costs, and what only the changed squares spare (speed-townschanged)', () => {
  it('flies by name only, four launches on the whole world, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-townschanged');
    expect(night).toMatch(/^#   speed-townschanged 13 min BY NAME ONLY/m);
    const body = night.slice(night.indexOf('townschanged() {'), night.indexOf('\n# the stops while the fine ground of a new part of the world is modelled'));
    expect(body.length).toBeGreaterThan(400);
    expect(body.match(/\bfly /g)).toHaveLength(1);
    // (each way twice, and neither with the first launch alone: the first after a build or a restart reads its files slower)
    expect(body).toContain('for way in 0 1 1 0; do i=$((i + 1))');
    expect(body).toContain('towns_once "$n-$i" "-TheaterSet=tc.Speed.TownsChanged=$way"; r=$?; [ $r = 0 ] || c=$r; told+=("$n-$i=$way"); done');
    // (Brian's own map: the whole world, the rows as shipped)
    expect(body).toContain('"-TheaterSteps=$O/towns/towns-changed.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"');
    // (flights that priced nothing are not marked as flown)
    expect(body).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    // (the unpacked wars do not stay on the Mac's disk)
    expect(body).toContain('rm -f "$O/towns/"*-late-war.json "$O/towns/usa-1942-03-landings-on.json"');
    // (four wars and two months: a launch has nine minutes for them)
    expect(body).toContain('fly "$D/tool/timed.sh" "$n" 540 take');
    const asks = night.slice(night.indexOf('  speed-townschanged) if'), night.indexOf('  speed-openwar) if'));
    expect(asks).toContain('if ! has "tc.Speed.TownsChanged" Campaign/CampaignMapActor.cpp; then out "$n"');
    expect(asks).toContain('else once "$NOW$n" townschanged "$n"; fi;;');
    // (and only from a tree that has the war whose month wrecks a works)
    expect(asks).toContain('elif [ ! -e "$T/pacific_run/saves/usa-1942-03-landings-on.json.gz" ]; then out "$n"');
  });

  it('opens four wars in one sitting and plays two months, from saved wars the piece unpacks, the same place looked at each time', () => {
    const verbs = steps.map((l) => l.split('\t')[0]);
    expect(verbs.filter((v) => v === 'load')).toHaveLength(4);
    expect(verbs[0]).toBe('load');
    expect(verbs.filter((v) => v === 'end-month')).toHaveLength(2);
    verbs.forEach((v, k) => { if (v === 'end-month') expect(verbs[k + 1]).toBe('close'); });
    // (the second month is the one that surely changes a town: America's first of March 1942 wrecks a works at Kiev,
    // by the rules played in the cloud; Germany's of January 1944 wrecks none)
    expect(steps[steps.lastIndexOf('end-month') - 3]).toBe('load\tusa-1942-03-landings-on.json\tdoes');
    expect(steps[steps.lastIndexOf('end-month') - 1]).toBe('look-at\tKiev near');
    expect(steps.slice(-2)).toEqual(['look-at\tKiev near', 'look-at\tKiev far']);
    const body = night.slice(night.indexOf('townschanged() {'), night.indexOf('towns_once() {'));
    for (const line of steps.filter((l) => l.startsWith('load\t'))) {
      const [, file, word] = line.split('\t');
      expect(word).toBe('does');
      const folder = body.includes(`"$MONTHS/${file.replace('.json', '')}"`) ? 'speed_night/month_wait' : body.includes(`"$OPENWAR/${file.replace('.json', '')}"`) ? 'speed_night/open_war'
        : body.includes(`"$T/pacific_run/saves/${file.replace('.json', '')}"`) ? 'pacific_run/saves' : '';
      expect(folder, file).not.toBe('');
      expect(existsSync(`${tools}/../${folder}/${file}.gz`), file).toBe(true);
    }
    // (near for the plots and yards, far for the towns' far form; after every war and after the month)
    const looks = steps.filter((l) => l.startsWith('look-at\t')).map((l) => l.split('\t')[1]);
    expect(new Set(looks)).toEqual(new Set(['Berlin near', 'Berlin middle', 'Berlin far', 'Kiev near', 'Kiev far']));
    steps.forEach((l, k) => { if (l.startsWith('load\t') || l === 'close') expect(steps[k + 1], l).toBe('look-at\tBerlin near'); });
  });

  it('tells a saving put into made-up logs, building by building, step by step and for the sitting', () => {
    const out = read(four());
    expect(out).toContain("== WHAT BUILDING THE CAMPAIGN MAP'S TOWNS AGAIN COSTS, AND WHAT tc.Speed.TownsChanged SPARES, ms of the game thread (the switch off in t-1, on in t-2, on in t-3, off in t-4)");
    // (the table's own first building lays every square whatever the switch says)
    expect(out).toMatch(/   the launch, the table's first building \(every square is laid, with the switch too\): 1 building\n      building 1  off 24\d ms: raised in 9\d, 554 of 554 squares laid in 140, summed in 0, the rest 12\n      building 1  on  25\d ms: raised in 9\d, 554 of 554 squares laid in 140, summed in 4, the rest 12\n                  the same but for the summing, as it should be; its long frame's BuildTowns off 24\d, on 25\d\n/);
    // (the first war: both buildings in LayOutWar's one long frame, read once)
    expect(out).toMatch(/   step 1, load ger-1943-09-late-war\.json: 2 buildings\n      building 1  off 24\d ms: raised in 9\d, 554 of 554 squares laid in 140, summed in 0, the rest 12\n      building 1  on  13\d ms: raised in 9\d, 90 of 554 squares laid in 23, summed in 4, the rest 12\n                  SPARES 113 ms; its long frame's BuildTowns off 497, on 273 \(the frame's 2 buildings together\), inside LayOutWar; the long frame after it, game and draw thread: off 120 and 80, on 60 and 46\n/);
    expect(out).toMatch(/      building 2  on  13\d ms: raised in 9\d, 98 of 554 squares laid in 25, summed in 4, the rest 12\n                  SPARES 111 ms; its long frame is the building's before it\n/);
    // (a later war: a long frame each)
    expect(out).toMatch(/   step 5, load ger-1944-01-late-war\.json: 2 buildings\n(.*\n){2}                  SPARES 113 ms; its long frame's BuildTowns off 24\d, on 13\d, inside LayOutWar; /);
    expect(out).toMatch(/SPARES 111 ms; its long frame's BuildTowns off 24\d, on 13\d, inside ShowBuildings; /);
    // (in play: a works wrecked as the second month ends; the first month changes no town and has no building)
    expect(out).not.toContain('   step 7, end-month');
    expect(out).toMatch(/   step 17, end-month: 1 building\n(.*\n){2}                  SPARES 13\d ms; its long frame's BuildTowns off 24\d, on 11\d, inside ShowWrecked; /);
    expect(out).toContain('== step 1, load ger-1943-09-late-war.json: its 2 buildings together 497 ms off, 273 on: SPARES 224 ms');
    expect(out).toContain('== step 14, load usa-1942-03-landings-on.json: its 2 buildings together 497 ms off, 273 on: SPARES 224 ms');
    expect(out).toMatch(/== step 17, end-month: its building 24\d ms off, 11\d on: SPARES 13\d ms/);
    expect(out).toMatch(/== SO, the whole sitting after its launch: the towns' buildings take 223\d ms of the game thread off and 120\d on: SPARES 102\d ms/);
    // (which month's end priced anything is said in so many words)
    expect(out).toContain('   the months played: step 7 changed no town and built none (it prices nothing); step 17 built the towns again\n');
    expect(out).not.toContain("NO MONTH'S END BUILT THE TOWNS AGAIN");
    // (what no log told before: how a building splits)
    expect(out).toMatch(/   a building on average, the switch off: 24\d ms: raising 9\d, summing 0, laying 554 of 554 squares 140, grounds, flags and lights 12/);
    expect(out).toMatch(/   a building on average, the switch on : 13\d ms: raising 9\d, summing 4, laying 85 of 554 squares 22, grounds, flags and lights 12/);
    expect(out).not.toContain('THE RAISING DIFFERS');
    expect(out).toContain("   TO LOOK AT: the steps' pictures of t-2 beside t-1's, step for step");
    expect(out).not.toContain('NO READING');
  });

  it('calls no saving where the launches overlap, and says when the launches differ by themselves', () => {
    // (the laying as dear with the switch as without, and the two flights of each way 30 ms apart)
    const dir: [string, How][] = [['t-1', { on: false }], ['t-2', { on: true, spare: false }], ['t-3', { on: true, spare: false, drift: -30 }], ['t-4', { on: false, drift: -30 }]];
    const none = read(dir);
    expect(none).toMatch(/NOT TO BE TOLD \([+-]\d+ ms with the switch, the launches overlap\)/);
    expect(none).toMatch(/== SO, the whole sitting after its launch: .*: NOT TO BE TOLD/);
    expect(none).not.toMatch(/SPARES \d/);
    // (one launch each way: a hint)
    const two = read([['t-1', { on: false }], ['t-2', { on: true }]]);
    expect(two).toContain('SPARES 113 ms by one launch each way: a hint');
    // (the raising, which no switch touches, a third dearer in the flights with it)
    const raised = read(four({}, { raise: 140 }));
    expect(raised).toMatch(/   THE RAISING DIFFERS BETWEEN THE TWO WAYS \(9\d ms off, 14\d on\), which no switch touches: the launches differ by themselves/);
    // (a building more in the flights with the switch: said, and only the shared ones set side by side)
    const more = read(four({}, { extra: true }));
    expect(more).toMatch(/   step 5, load ger-1944-01-late-war\.json: 3 buildings; ANOTHER COUNT OF BUILDINGS from flight to flight \(2 off, 3 on\)/);
    expect(more).toContain('      building 3  off none');
    expect(more).toMatch(/== step 5, load ger-1944-01-late-war\.json: its 2 buildings together /);
  });

  it('says NO READING where nothing was priced', () => {
    expect(read(four({ line: false }, { line: false }))).toMatch(/: NO READING: no flight writes the line "Towns built in" \(a game without the switch's commit, or no campaign table was laid\)/);
    expect(read(four({}, { says: 'off' }))).toMatch(/: NO READING: THE SWITCH DID NOT HOLD in t-2 \(asked on, the game says off\)/);
    expect(read(four({}, { laid: 554 }))).toMatch(/: NO READING: WITH THE SWITCH ON EVERY SQUARE WAS STILL LAID AGAIN \(554 of 554 in each of 18 buildings after the launch's own\)/);
    // (no month's end changed a town: the wars' openings are still priced, and it is said that the months are not)
    const calm = read(four({ calm: true }, { calm: true }));
    expect(calm).toContain("   the months played: step 7 changed no town and built none (it prices nothing); step 17 changed no town and built none (it prices nothing)\n   NO MONTH'S END BUILT THE TOWNS AGAIN in these flights: what the switch spares at a month's end is not told here, only at a war's opening\n");
    expect(calm).toMatch(/== SO, the whole sitting after its launch: .*: SPARES \d+ ms/);
    expect(calm).not.toContain('NO READING');
    // (the flights with the switch were not begun, the night being over)
    const half = read([['t-1', { on: false }], ['t-2', null, '1']]);
    expect(half).toContain('   no log of t-2 in ');
    expect(half).toMatch(/: NO READING: no flight with the switch on/);
  });
});
