// What a new war gives that is set up and drawn once instead of twice (the thread "Continue making the whole game
// faster", 26 December 2026: tc.Speed.RowsFirst, 0 as it comes). night-speed.sh's piece speed-rowsfirst begins Germany's
// war and Japan's again and again in one sitting, the switch turned between them, in four launches: as history began and
// at Anything goes, each beginning once without the switch and once with it. rowsfirst.py reads the log.
// Held here: the piece flies by name only and only in a game that has the switch; the four step files made of the one
// change 0 and 1 about, and at Anything goes the countries; each country has two wars each way that count, in the order
// 0 1 1 0; the reader tells a gain put into made-up launches, keeps a launch's first war apart, does not count wars the
// switch did nothing for, and says so where the war is another one, but not for the stamp of its saved text alone.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs it and the reader)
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
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('ROWSF="$(dirname "$0")/rows_first"'), night.indexOf('\n# the rules begun before the campaign table (25 Dec;'));
const piece = night.slice(night.indexOf('  speed-rowsfirst) if'), night.indexOf('  speed-openwar) if'));

type War = { nation: string; way: number; cold: boolean; first: boolean; dial: number };
/** How a made-up game behaves: the ms of a war, and what may be wrong with it. */
type Game = { ms: (w: War, k: number) => number; listed?: (w: War) => boolean; letters?: (w: War) => number; corps?: (w: War) => number };
const ROWS: Record<string, number> = { GER: 340993, JAP: 413380 };

/** The launch of one step file in the game's own words: its log and its steps.jsonl. */
function played(steps: string, dial: number, game: Game): [string, string] {
  let way = 0, n = 0, wars = 0;
  const seen = new Set<string>(), log: string[] = ['LogTheater: Display: Speed: a long frame, 400 ms (game 2900.0, draw 8.0, graphics chip 14.0 ms); its jobs in ms'], told: string[] = [];
  const say = (text: string): void => { log.push(`[2026.12.28-04.30.09:120][ 12]LogTheater: Display: ${text}`); };
  for (const [at, line] of steps.split('\n').entries()) {
    if (!line || line.startsWith('#')) continue;
    const [verb, target] = line.split('\t');
    n++;
    let after: unknown = null;
    if (verb === 'set') {
      say(`Speed: tc.Speed.RowsFirst set to ${target.slice(-1)}, was ${way} (a step of the step player)`);
      way = +target.slice(-1);
    } else {
      const nation = target.split(' ')[0], w: War = { nation, way, cold: wars === 0, first: !seen.has(nation), dial };
      const listed = game.listed ? game.listed(w) : way === 0, ms = game.ms(w, wars++);
      seen.add(nation);
      if (listed) say('Release 2 ship list: this war\'s rule switches set on as release 2 ships them: ["spydroprule"]');
      say(`Rules: the campaign was set up in ${ms} ms (${game.letters ? game.letters(w) : ROWS[nation]} characters of picture)`);
      say(`Campaign started on the campaign rules: September 1939, 145 corps, the player leads ${nation}`);
      say(`Speed: a long frame, ${Math.min(400, ms + 9)} ms (game ${ms + 9}.0, draw 4.5, graphics chip 15.0 ms); its jobs in ms (inner jobs counted in their outer ones too): PlayerTick ${ms + 8}.0`);
      say('Speed: a long frame, 400 ms (game 497.4, draw 2.7, graphics chip 26.5 ms); its jobs in ms (inner jobs counted in their outer ones too): LayWarStep 458.7');
      after = { month: 'September 1939', treasury: 212.5, corps: game.corps ? game.corps(w) : 74, fleets: 6, hand: [], stamp: nation === 'GER' && dial === 3 ? 7000 + way : 5 };
    }
    say(`Steps: ${n} (line ${at + 1}) ${verb} ${target}: ${after ? 'DEAD' : 'DID'}`);
    told.push(JSON.stringify({ n, line: at + 1, verb, target, after }));
  }
  return [`${log.join('\n')}\n`, `${told.join('\n')}\n`];
}

/** The piece's own function with the launch stood in for: its words, its four step files, and what it said. */
function flown(game: Game): { said: string; left: number; asked: string[]; steps: string[] } {
  const room = mkdtempSync(join(tmpdir(), 'rows-first-'));
  for (const d of ['logs', 'shots', 'o']) mkdirSync(join(room, d), { recursive: true });
  const run = (): ReturnType<typeof spawnSync> => spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
  writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; T="${root}/Tools"; TC="${room}"; END=9999999999
clean() { cat; }
fly() { local n="$2" a; shift 4; printf '%s\\n' "$n $*" >> "$D/asked"; mkdir -p "$D/shots/$n"; [ -e "$D/made/$n.log" ] && cp "$D/made/$n.log" "$D/logs/$n.log" && cp "$D/made/$n.steps.jsonl" "$D/shots/$n/steps.jsonl"; return 0; }
${fn}
rowsfirst p; echo "left $?"`);
  run(); // (once without logs, for the step files it makes)
  mkdirSync(join(room, 'made'));
  const steps: string[] = [];
  for (let i = 1; i <= 4; i++) {
    steps.push(readFileSync(join(room, `o/rowsfirst/p-${i}.steps.txt`), 'utf8'));
    const [log, told] = played(steps[i - 1], i === 2 || i === 3 ? 5 : 3, game);
    writeFileSync(join(room, `made/p-${i}.log`), log);
    writeFileSync(join(room, `made/p-${i}.steps.jsonl`), told);
  }
  writeFileSync(join(room, 'asked'), '');
  const ran = run();
  expect(ran.stderr).toBe('');
  const said = ran.stdout as string;
  return { said, left: +said.match(/^left (\d)/m)![1], asked: (readFileSync(join(room, 'asked'), 'utf8') as string).trim().split('\n'), steps };
}
/** Half the time at Anything goes, a tenth less otherwise, twice as slow the first time. */
const gain: Game = { ms: (w, k) => Math.round((w.nation === 'JAP' ? 800 : 200) * (w.way ? (w.dial === 5 ? 0.5 : 0.85) : 1) * (w.cold ? 2 : w.first ? 1.4 : 1)) + k % 3 };
const wars = (steps: string): string[] => {
  let way = '';
  return steps.split('\n').filter((l) => l && !l.startsWith('#')).flatMap((l) => {
    const [verb, target] = l.split('\t');
    if (verb === 'set') { way = target.slice(-1); return []; }
    return [`${target.split(' ')[0]}${way}`];
  });
};

describe('a new war set up and drawn once, priced by wars begun in turns (speed-rowsfirst)', () => {
  it('flies by name only, and only in a game that has the switch', () => {
    expect(night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1]).not.toContain('speed-rowsfirst');
    expect(night).toMatch(/^#   speed-rowsfirst   7 min  BY NAME ONLY/m);
    expect(piece).toContain('speed-rowsfirst) if ! has "tc.Speed.RowsFirst" Campaign/CampaignSession.cpp; then out "$n"');
    expect(piece).toContain('else once "$NOW$n" rowsfirst "$n"; fi;;');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(fn).not.toMatch(/\$\([^)]*\bcase\b/);
    // (what the reader looks for is what the game writes)
    const session: string = readFileSync(`${root}/Source/TheaterCommand/Campaign/CampaignSession.cpp`, 'utf8');
    expect(session).toContain('"Rules: the campaign was set up in %.0f ms (%d characters of picture)"');
    expect(session).toContain("Release 2 ship list: this war's rule switches set on");
    expect(existsSync(`${tools}/rows_first/rows-first.steps.txt`)).toBe(true);
  });

  it('begins ten wars in each of four launches, every country 0 1 1 0 or 1 0 0 1 after its first', () => {
    const { asked, steps, said, left } = flown(gain);
    expect(asked.map((l) => l.match(/-TheaterHistory=(\d) -TheaterSet=tc\.Speed\.RowsFirst=(\d)$/)!.slice(1).join(' '))).toEqual(['3 0', '5 0', '5 1', '3 1']);
    for (const l of asked) expect(l).toContain('-TheaterR2RowsAsShipped -TheaterWorld -TheaterFar');
    expect(steps.map((s) => wars(s).join(' '))).toEqual([
      'GER0 JAP0 JAP0 JAP1 JAP1 JAP0 GER0 GER1 GER1 GER0',
      'JAP0 GER0 GER0 GER1 GER1 GER0 JAP0 JAP1 JAP1 JAP0',
      'JAP1 GER1 GER1 GER0 GER0 GER1 JAP1 JAP0 JAP0 JAP1',
      'GER1 JAP1 JAP1 JAP0 JAP0 JAP1 GER1 GER0 GER0 GER1',
    ]);
    expect(said.match(/10 wars begun \(10 is right\)/g)).toHaveLength(4);
    expect(left).toBe(0);
  });

  it('tells a gain that was put into made-up launches, the first war of a launch apart', () => {
    const { said, left } = flown(gain);
    expect(left).toBe(0);
    expect(said).toMatch(/Germany as history began: 200 20\d 20\d 20\d without it, 170 .* with it: \d+ ms less, 1[45] %, CLEAR; the frame it stands in 2\d\d and 1[78]\d/);
    expect(said).toMatch(/Japan at Anything goes: 80\d .* without it, 40\d .* with it: 40\d ms less, 50 %, CLEAR/);
    expect(said).toMatch(/the first war of its launch, as a player meets it: 1600 without it, 800 with it/);
    expect(said).toContain('the stamp of the saved text differs for Germany as history began');
    expect(said).toContain('the same war both ways');
    expect(said).toMatch(/^== A GAIN WHENEVER A NEW WAR IS BEGUN: Germany as history began \d+ ms; Japan as history began \d+ ms; Germany at Anything goes \d+ ms; Japan at Anything goes \d+ ms$/m);
  });

  it('says a loss, and says nothing where the two overlap', () => {
    expect(flown({ ms: (w, k) => 300 + 60 * w.way + k }).said).toMatch(/^== A LOSS: /m);
    expect(flown({ ms: (_w, k) => 300 + ((k * 7) % 5) * 10 }).said).toMatch(/^== NOT TO BE TOLD: /m);
  });

  it('says ANOTHER WAR where the picture or the armies are not the same with the switch, and leaves with 1', () => {
    const picture = flown({ ...gain, letters: (w) => ROWS[w.nation] + (w.way && w.nation === 'JAP' ? 41 : 0) });
    expect(picture.said).toContain('== ANOTHER WAR WITH THE SWITCH: Japan as history began: a picture of 413421 letters for 413380');
    expect(picture.said).toContain('== THE SWITCH STAYS 0');
    expect(picture.said).not.toContain('== A GAIN');
    expect(picture.left).toBe(1);
    const armies = flown({ ...gain, corps: (w) => (w.way && w.dial === 5 ? 73 : 74) });
    expect(armies.said).toMatch(/ANOTHER WAR WITH THE SWITCH: Germany at Anything goes: .*"corps": 73/);
    expect(armies.left).toBe(1);
  });

  it('counts no war the switch did nothing for, and is not marked without a war each way', () => {
    const { said, left } = flown({ ...gain, listed: () => true });
    expect(said).toContain('== THE SWITCH DID NOT ACT in 20 of 20 wars begun with it');
    expect(said).toContain('== NO READING');
    expect(left).toBe(1);
  });
});
