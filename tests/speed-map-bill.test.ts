// Where the graphics chip's time goes on the campaign map, pass by pass (26 December 2026; asked by the thread "Continue
// cutting waste from the graphics": by its fit of the Mac's logs some 14 ms of the chip's frame are explained by no piece on
// the map, and the engine's bill had been flown in battles only). night-speed.sh's speed-mapbill-mid, -top and -oldsea hold
// one view with the bill running and hide the sea, the land and the models in turns; gputurns.py --bill reads the bill
// itself, what each hidden kind takes out of it, and with --beside another launch's bill in a second column.
// Held here: the pieces fly by name only; the names hidden are the game's own; the reader takes the photographer's rounds as
// it takes a battle's windows, and gives back the bill that was put in; a launch without its table is not marked as flown.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs its functions)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join, resolve } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const campaign = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const five = night.match(/^MAPFIVE="[^"]+"$/m)![0];
const fn = night.slice(night.indexOf('MAPBILLTURNS="'), night.indexOf('\n# what the ground torn up by shells and tracks costs the chip, PASS BY PASS'));
const stop = night.slice(night.indexOf('tornstop() {'), night.indexOf('\ntornbill() {'));
const piece = night.slice(night.indexOf('  speed-mapbill-mid|speed-mapbill-top|speed-mapbill-oldsea) if'), night.indexOf('  speed-tornbill-pro|speed-tornbill-nor) if'));
const COLUMNS = ['FrameTime', 'GPUTime', 'GPU/TemporalSuperResolution', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Tiny', 'GPU/Unaccounted'];
const SETS = ['base', 'nosea', 'base', 'noland', 'base', 'nomodels', 'base', 'big'];

/** A made-up launch: 900 frames until the view stands, then the rounds. The sea's paint costs `sea` ms, the land's 2, the models 0.5 and 0.4 of shadow. */
function made(sea: number, water: string, hot = 0): { csv: string; log: string } {
  const rows: string[] = [], log: string[] = [];
  const say = (n: number, text: string): number => log.push(`[2026.12.28-04.30.00:000][${String(n % 1000).padStart(3)}]LogTheater: Display: ${text}`);
  const row = (tsr: number, paint: number, shade: number): number => rows.push(`,22.0,${(tsr + paint + shade + 1.02).toFixed(3)},${tsr.toFixed(3)},${paint.toFixed(3)},${shade.toFixed(3)},0.02,1`);
  let n = 0;
  say(0, `The campaign map's sea: ${water}`);
  for (; n < 900; ++n) row(50, 50, 50); // (the game's start: in no window)
  say(n, 'Timing: 8 settings, 8 rounds');
  for (let k = 0; n < 7000; ++k) {
    const name = SETS[k % 8], big = name === 'big' ? 2 : 1;
    if (name.startsWith('no')) say(n, `Speed probe: tc.Speed.ProbeHide "${name}" hid 9 parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    for (let j = 0; j < 270; ++j, ++n) {
      if (j < 90) { row(30, 30, 30); continue; } // (settling: in no window either)
      row((4 + hot) * big, (1 + (name === 'nosea' ? 0 : sea) + (name === 'noland' ? 0 : 2) + (name === 'nomodels' ? 0 : 0.5)) * big, name === 'nomodels' ? 0.6 : 1);
      if (j % 100 === 0) say(n, 'Speed: 5.0 s, 45.0 frames a second');
    }
    say(n, `Timing: round ${Math.floor(k / 8) + 1}, ${name}: 45.0 frames a second (game 6.0 ms, draw 5.0 ms, graphics chip 14.0 ms), 0 of 180 frames over 33 ms`);
  }
  say(n, 'Timing: MIDDLE OF 8 ROUNDS, base: 45.0 frames a second (game 6.0 ms, draw 5.0 ms, graphics chip 14.0 ms)');
  return { csv: `EVENTS,FrameTime\n${rows.join('\n')}\nEVENTS,${COLUMNS.join(',')}\n[HasHeaderRowAtEnd],1,[platform],Mac\n`, log: `${log.join('\n')}\n` };
}

const NEW = 'dark water with the wind on it, and surf where it blows in', OLD = 'even blue, a pale line round the land';

function flown(flights: Array<[string, { csv: string; log: string } | null]>): { said: string; code: number | null } {
  const room = mkdtempSync(join(tmpdir(), 'mapbill-'));
  for (const d of ['logs', 'shots', 'o', 'tool', 'w', 'p/Saved/Profiling/CSV']) mkdirSync(join(room, d), { recursive: true });
  for (const [name, flight] of flights) {
    writeFileSync(join(room, `${name}.flown`), flight ? flight.log : made(1, OLD).log);
    if (flight) writeFileSync(join(room, `${name}.table`), flight.csv);
  }
  // (price() stands in: the log first, then the table, and the "game" runs until it is stopped)
  writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; W="${room}/w"; P="${room}/p"; TC="${room}"; HOME="${room}"; TORNPOLL=0.05; TORNCAP=${flights.some(([, f]) => !f) ? 1 : 30}
clean() { sed 's/^.*Display: //'; }
dirname() { echo "${resolve(tools)}"; }
price() { local n="$1" t="$P/Saved/Profiling/CSV/Profile(1).csv" i=0; echo "WORDS $* \${G[*]}"; cp "$D/$n.flown" "$D/logs/$n.log"; cp "$D/logs/$n.log" "$O/gpu/$n.log"; sleep 0.3
  [ ! -e "$D/$n.table" ] || cp "$D/$n.table" "$t"
  while [ ! -e "$W/$n.stop" ] && [ $i -lt 60 ]; do sleep 0.1; i=$((i + 1)); done; [ -e "$t" ] || return 1; mv "$t" "$O/gpu/$n.csv"; }
${five}
${stop}
${fn}
${flights.map(([name]) => `mapbill ${name} "Berlin:1"${name.endsWith('oldsea') ? ' -TheaterR2Without=truesea' : ''}`).join('\n')}
`);
  const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
  return { said: ran.stdout + ran.stderr, code: ran.status };
}

describe('the campaign map\'s bill, pass by pass (speed-mapbill-mid, -top, -oldsea)', () => {
  it('flies by name only, in a game with the probe and the rounds, the old sea only where there is a new one', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    for (const name of ['speed-mapbill-mid', 'speed-mapbill-top', 'speed-mapbill-oldsea']) {
      expect(list).not.toContain(name);
      expect(night).toMatch(new RegExp(`^#   ${name} 5 min +BY NAME ONLY`, 'm'));
    }
    expect(piece).toContain('! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has \'TEXT("TheaterTime=")\' Campaign/CampaignPhotographer.cpp');
    expect(piece).toContain('*-mid) once "$NOW$n" mapbill "$n" "Berlin:0.45";;');
    expect(piece).toContain('*-top) once "$NOW$n" mapbill "$n" "Berlin:1";;');
    expect(piece).toContain('if has \'"truesea"\' Release2Ship.cpp; then once "$NOW$n" mapbill "$n" "Berlin:1" -TheaterR2Without=truesea; else out "$n"');
  });

  it('hides the sea, the land and the models by the names the game gives them, the plain map between every two', () => {
    const turns = fn.match(/MAPBILLTURNS="([^"]+)"/)![1].split('|');
    expect(turns.map((t) => t.split(':')[0])).toEqual(SETS);
    expect(turns.filter((t) => t.includes('ProbeHide')).map((t) => t.split('ProbeHide=')[1])).toEqual(['WorldSea+Sea+SheetSea', 'Terrain+LandTile', '$MAPFIVE+Body+Hull']);
    const map: string = readFileSync(`${campaign}/CampaignMapActor.cpp`, 'utf8');
    for (const made of ['MakeStill(TEXT("Terrain")', 'MakeStill(TEXT("Sea")', 'Make(this, TEXT("WorldSea"))', 'Make(this, TEXT("SheetSea"))', 'Make(this, TEXT("LandTile"))']) expect(map).toContain(made);
    // (the photographer's line as the game writes it, filled in, is a window to the reader; its last summary is none)
    const photographer: string = readFileSync(`${campaign}/CampaignPhotographer.cpp`, 'utf8');
    expect(photographer).toContain('TEXT("Timing: round %d, %s: %.1f frames a second (game %.1f ms, draw %.1f ms, graphics chip %.1f ms), %d of %d frames over 33 ms")');
    const pattern = new RegExp(readFileSync(`${tools}/gputurns.py`, 'utf8').match(/^MAP = re\.compile\(r"(.+)"\)$/m)![1]);
    expect(pattern.exec('Timing: round 2, nosea: 45.0 frames a second (game 6.0 ms, draw 5.0 ms, graphics chip 14.0 ms), 3 of 180 frames over 33 ms')?.slice(1)).toEqual(['2', 'nosea', '180']);
    expect(pattern.test('Timing: MIDDLE OF 8 ROUNDS, base: 45.0 frames a second (game 6.0 ms, draw 5.0 ms, graphics chip 14.0 ms)')).toBe(false);
  });

  it('gives back the bill that was put in, and each kind\'s share of it, without the game\'s start and the settling', () => {
    const { said, code } = flown([['speed-mapbill-top', made(3, NEW)]]);
    expect(said).toMatch(/WORDS speed-mapbill-top -TheaterWorld -TheaterFar -TheaterR2RowsAsShipped -TheaterScreenSize=medium -TheaterGrand=GER,0 -TheaterLook=Berlin:1 -TheaterTimeRounds=8 -TheaterTime=base\|nosea:\S+ -csvGpuStats/);
    expect(said).toContain("The campaign map's sea: dark water with the wind on it");
    const bill = said.slice(said.indexOf('== THE BILL of the base windows'), said.indexOf('== nosea: '));
    expect(bill).toMatch(/GPU\/Basepass +6\.50 \(swings 0\.00\) +56\.4 %/);
    expect(bill).toMatch(/GPU\/TemporalSuperResolution +4\.00 \(swings 0\.00\) +34\.7 %/);
    expect(bill).toMatch(/GPU\/ShadowDepths +1\.00 \(swings 0\.00\) +8\.7 %/);
    expect(bill).toMatch(/ALL PASSES \(without Unaccounted\) +11\.52/);
    expect(bill).not.toContain('GPU/Tiny');
    const share = (name: string): string => said.slice(said.indexOf(`== ${name}: `)).split('\n\n')[0];
    expect(share('nosea')).toMatch(/GPU\/Basepass +6\.50 -> +3\.50 +saved +\+3\.00 give or take 0\.00/);
    expect(share('noland')).toMatch(/GPU\/Basepass +6\.50 -> +4\.50 +saved +\+2\.00/);
    expect(share('nomodels')).toMatch(/GPU\/ShadowDepths +1\.00 -> +0\.60 +saved +\+0\.40/);
    expect(share('big')).toMatch(/GPU\/TemporalSuperResolution +4\.00 -> +8\.00 +saved +-4\.00/);
    expect(code).toBe(0);
  });

  it('sets the old sea\'s bill beside the new one\'s, and says so when the new sea was drawn all the same', () => {
    const { said, code } = flown([['speed-mapbill-top', made(3, NEW)], ['speed-mapbill-oldsea', made(1.8, OLD, 0.2)]]);
    const second = said.slice(said.lastIndexOf('== THE BILL of the base windows'));
    expect(second).toMatch(/GPU\/Basepass +5\.30 \(swings 0\.00\) +\d+\.\d % +beside +6\.50 +\+1\.20/);
    expect(second).toMatch(/GPU\/TemporalSuperResolution +4\.20 \(swings 0\.00\) +\d+\.\d % +beside +4\.00 +-0\.20/);
    expect(said).toContain('a pass that has nothing to do with the sea (the upscaler) says by how much');
    expect(code).toBe(0);
    const held = flown([['speed-mapbill-oldsea', made(3, NEW)]]);
    expect(held.said).toContain('speed-mapbill-top has not flown in this night: the bill stands alone');
    expect(held.said).toContain('THE NEW SEA WAS DRAWN in the launch that should have the old one');
    expect(held.code).toBe(1);
  });

  it('does not mark a launch without its table', () => {
    const { said, code } = flown([['speed-mapbill-mid', null]]);
    expect(said).toContain('no table after 1 s (its 10,000 frames were not reached): stopped');
    expect(said).toContain('no bill of the map from this launch: not marked');
    expect(code).toBe(1);
  });
});
