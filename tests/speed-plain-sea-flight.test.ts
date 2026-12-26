// What a battle's sea costs the graphics chip without the paint that never shows (the thread "Continue cutting waste from
// the graphics", 26 December 2026, 4c43fb387 on claude/project-thread-rwqi9j: tc.Speed.PlainSea, 0 as it comes, live; its
// own proof is Tools/plain_sea there). That thread builds, the speed thread prices inside one launch: night-speed.sh's
// speed-plainsea-oahu and speed-plainsea-midway bill a raid with the settings taking turns, today's paint between every
// two, and plainsea.py says what each saved, beside what hiding the whole sea saves.
// Held here: the pieces fly by name only and only in a game with the switch; the launch begins at 2, so that the sea lies
// in blocks, and every turn sets its value by name; the reader finds a saving put into a made-up bill and says NO READING
// where the paints were not made or the switch did not hold.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the readers)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const asked = (): string => night.match(/^PLAINSEA="-TheaterLookTime=([^"]+)"/m)![1];

type How = { far?: number; near?: number; sea?: number; swing?: number; worn?: boolean; missing?: boolean; sheets?: number; windows?: boolean };

/** A made-up billed raid in the game's own words. */
function flown(how: How): { csv: string; log: string } {
  const sets = asked().split('|').map((t) => t.split(':')[0]);
  const cols = ['EVENTS', 'GPU/Translucency', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Unaccounted', 'FrameTime', 'GPUTime', 'GameThreadTime', 'RenderThreadTime', 'RHIThreadTime'];
  const rows: string[] = [];
  const log: string[] = [];
  let f = 0;
  const tag = (): string => `[2026.12.28-04.00.00:000][${String(f % 1000).padStart(3, ' ')}]`;
  const frame = (name: string): void => {
    const saved = name === 'far' ? how.far ?? 0 : name === 'near' ? how.near ?? 0 : name === 'nosea' ? how.sea ?? 2 : 0;
    const base = 5 - saved + (how.swing ?? 0.03) * ((Math.floor(f / 210) % 3) - 1);
    rows.push(['', '3.000', base.toFixed(3), '2.000', '0.500', '16.7', '14.0', '4.0', '16.0', '1.0'].join(','));
    f += 1;
    if (f % 100 === 0) log.push(`${tag()}LogTheater: Display: Speed census, on screen: 20 parts (5 throwing shadows)`);
  };
  if (how.missing) log.push(`${tag()}LogTheater: Warning: Stage: /Game/Campaign/Materials/M_PlainSeaAirFar is missing (run Tools/build_content.sh): the sea keeps its whole paint there, the same to see and slower.`);
  if (how.worn !== false) log.push(`${tag()}LogTheater: Display: Stage: the sea without the paint that never shows (tc.Speed.PlainSea 2): M_PlainSeaAir near, ${how.missing ? 'the same' : 'M_PlainSeaAirFar'} where no whitecap is left, past 10.0 km; ${how.sheets ?? 196} sheets.`);
  for (let i = 0; i < 1500; i += 1) frame('base');
  let windows = 0;
  for (let slot = 0; f < 12000; slot += 1) {
    const name = sets[slot % 2 === 0 ? 0 : 1 + (Math.floor(slot / 2) % (sets.length - 1))]; // (WholeLook's LookTimeSetOf)
    if (name === 'nosea') log.push(`${tag()}LogTheater: Display: Speed probe: tc.Speed.ProbeHide "StageSea" hid 196 parts (196 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    for (let i = 0; i < 210; i += 1) frame(name);
    windows += 1;
    if (how.windows !== false) log.push(`${tag()}LogTheater: Display: Whole look timing: window ${windows}, ${name}: 59.8 frames a second (game 4.00 ms, draw 16.00 ms, graphics chip 14.00 ms), 120 frames timed, 0 longer than 0.1 s left out`);
  }
  for (const name of ['base', 'far', 'near']) log.push(`${tag()}LogTheater: Display: Whole look timing: view 1, ${name}: still /tmp/held-1-${name}.png`);
  return { csv: `${[cols.join(','), ...rows, cols.join(','), '[HasHeaderRowAtEnd],1'].join('\n')}\n`, log: `${log.join('\n')}\n` };
}

/** The night's own way: gputurns.py's every line into a file, plainsea.py over the log and that file. */
function read(how: How): string {
  const dir = mkdtempSync(join(tmpdir(), 'plainsea-'));
  const [csv, log, turns] = ['flight.csv', 'flight.log', 'turns.txt'].map((name) => join(dir, name));
  const made = flown(how);
  writeFileSync(csv, made.csv);
  writeFileSync(log, made.log);
  const bill = spawnSync('python3', ['-I', `${tools}/gputurns.py`, csv, log, 'GPU/', '-v'], { encoding: 'utf8' });
  expect(bill.status, bill.stderr).toBe(0);
  writeFileSync(turns, bill.stdout);
  const ran = spawnSync('python3', ['-I', `${tools}/plainsea.py`, log, turns], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('the sea without the paint that never shows: the Mac flights (speed-plainsea-oahu, speed-plainsea-midway)', () => {
  it('fly by name only, and only in a game that has the switch, the clock\'s turns and the battle', () => {
    expect(night.match(/^\[ \$# -gt 0 \] \|\| set -- .*$/m)![0]).not.toContain('speed-plainsea');
    expect(night).toMatch(/^#   speed-plainsea-oahu 9 min BY NAME ONLY \(26 Dec\)/m);
    expect(night).toMatch(/^#   speed-plainsea-midway 9 min BY NAME ONLY \(26 Dec\)/m);
    const piece = night.slice(night.indexOf('  speed-plainsea-oahu|speed-plainsea-midway) if'), night.indexOf('  speed-seaturns) if'));
    expect(piece).toContain('if ! has "tc.Speed.PlainSea" Campaign/TheaterSpeed.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n"');
    for (const battle of ['oahu', 'midway-fleet']) {
      expect(piece).toContain(`[ ! -e "$P/Content/Data/AirBattles/${battle}.json" ]; then out "$n"`);
      expect(existsSync(`${root}/Content/Data/AirBattles/${battle}.json`), battle).toBe(true);
    }
    // (Pearl Harbor launched as the other two flights of it are, so the three stand side by side)
    expect(piece).toContain('plainsea "$n" 45,150 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A; fi;;');
  });

  it('begin at 2, so that the sea lies in blocks, with today\'s paint between every two settings', () => {
    expect(asked()).toBe('base:tc.Speed.PlainSea=0|far:tc.Speed.PlainSea=2|near:tc.Speed.PlainSea=1|nosea:tc.Speed.ProbeHide=StageSea');
    const body = night.slice(night.indexOf('\nplainsea() {'), night.indexOf('# (25 Dec, asked for by the graphics thread) the raid on Bremen with both cloud cuts on from the launch'));
    expect(body).toContain('price "$n" -TheaterSet=tc.Speed.PlainSea=2 -TheaterLookTimeFrom=25 ');
    expect(body).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    // (a set's own words are read for the first of them too, and all of them are taken back before the next is laid)
    const look = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.cpp`, 'utf8');
    expect(look).toContain('if (!Each.Split(TEXT(":"), &Set.Name, &Vars))');
    expect(look).toContain('for (const TPair<FString, FString>& Each : LookTimeSets[Index].Vars)');
    // (off Samar the paint takes a turn among the battle's parts, only where the game has it)
    const plain = night.split('\n').find((l: string) => l.startsWith('plain() {'))!;
    const said = (game: boolean): string => spawnSync('bash', ['-c', `has() { ${game}; }\n${plain}\nprintf '%s' "base$(plain)"`], { encoding: 'utf8' }).stdout;
    expect(said(true)).toBe('base|plain:tc.Speed.PlainSea=1');
    expect(said(false)).toBe('base');
    expect(night).toContain('"$SAMARPARTS$(tight)$(plain)"');
  });

  it('says what each paint saved, its share of the whole sea\'s price, and whether that is worth turning on', () => {
    const out = read({ far: 0.5, near: 0.2 });
    expect(out).toContain('M_PlainSeaAir near, M_PlainSeaAirFar past 10.0 km, the sea in 196 sheets');
    expect(out).toMatch(/far \(2, [^)]+\): \d+ windows, all the chip's passes saved \+0\.\d\d ms a frame, give or take 0\.0\d, 2\d % of the sea's whole price   A GAIN/);
    expect(out).toMatch(/by pass: Basepass 5\.\d\d -> 4\.\d\d|by pass: Basepass 4\.\d\d -> 4\.\d\d/);
    expect(out).toMatch(/nosea \(the sea not drawn at all: the most any paint could give\): \d+ windows, all the chip's passes saved \+(2\.0|1\.9)\d/);
    expect(out).toContain('view 1 under base, far, near');
    expect(out).toMatch(/== IT PAYS: 0\.(4[5-9]|5[0-5]) ms a frame at 2 \(the bar is 0\.3\)/);
    expect(read({ far: 0.15, near: 0.1 })).toContain('== LESS THAN THE BAR of 0.3 ms');
    expect(read({ swing: 0.4 })).toContain('== NO GAIN TOLD');
    expect(read({ far: 0.5, near: 0.5, sheets: 1 })).toContain('THE SEA LIES IN ONE SHEET');
  });

  it('gives no reading where the paints were not made, the switch did not hold, or nothing was timed', () => {
    expect(read({ missing: true })).toContain('NO READING: M_PlainSeaAirFar not made on this Mac');
    expect(read({ worn: false })).toContain('NO READING: the game never said it wore a plainer sea');
    expect(read({ windows: false })).toContain("NO READING: no setting's windows in the bill");
  });

  it("reads the game's own lines, where the switch is in the tree", () => {
    const stage = readFileSync(`${root}/Source/TheaterCommand/Battle/AirStage.cpp`, 'utf8');
    if (stage.includes('tc.Speed.PlainSea')) {
      expect(stage).toContain('TEXT("Stage: the sea without the paint that never shows (tc.Speed.PlainSea %d): %s near, %s where no whitecap is left, past %.1f km; %d sheets.")');
      expect(stage).toContain('TEXT("Stage: /Game/Campaign/Materials/%s is missing (run Tools/build_content.sh): ');
      expect(stage).toContain('UTheaterStillMesh::Make(this, TEXT("StageSea"))');
    }
  });
});
