// What each part of a raid's and of a fleet's picture costs the graphics chip, inside one launch (speed thread, 25
// December 2026). Until then whole kinds of part could be left out in turn only in a land battle: the timing's turns
// (-TheaterLookTime) waited for a land battle's field, and an air raid and a sea battle lay none. The Pearl Harbor raid
// was the one battle of 24 December's flights under 60 frames a second, and nobody could say which part of its picture
// took the chip's time. Two things, held here:
//   - "-TheaterLookTimeFrom=<seconds>" in Look/WholeLook.cpp: the turns begin that many seconds after the game's start,
//     field or no field. Without the word nothing changes: the turns wait for a field as before.
//   - speed-parts-oahu and speed-parts-samar in night-speed.sh, flown BY NAME ONLY: the flight with the engine's bill
//     running while kinds of part are left out in turn, read pass by pass by gputurns.py.
// A measurement's tool only: no word of it is a switch of the game's.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's Python tool)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const look: string = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.cpp`, 'utf8');
const lookHeader: string = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.h`, 'utf8');
const speed: string = readFileSync(`${root}/Source/TheaterCommand/Campaign/TheaterSpeed.cpp`, 'utf8');
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const tool = `${root}/Tools/speed_night/gputurns.py`;
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();
const lines: string[] = night.split('\n');
const line = (start: string): string => lines.find((l: string) => l.startsWith(start)) ?? '';
const count = (text: string, piece: string): number => text.split(piece).length - 1;
const flat = (text: string): string => text.replace(/\s+/g, ' ');

describe('-TheaterLookTimeFrom=: the timing\'s turns in a battle that lays no field', () => {
  it('waits for a field as before unless the launch names a second', () => {
    expect(count(look, 'float LookTimeFrom = -1.0f, LookTimeSince = 0.0f;')).toBe(1);
    // (the one place the turns wait: with no word the first return is taken, as it always was)
    expect(flat(look)).toContain(flat(`
		if (!bFieldOn)
		{
			// (FieldGone ends it; until a field is laid, nothing, unless -TheaterLookTimeFrom= named the second to begin at)
			if (LookTimeFrom < 0.0f)
			{
				return true;
			}
			LookTimeSince += DeltaSeconds;
			if (LookTimeSince < LookTimeFrom)
			{
				return true;
			}
		}
		if (LookTimeHoldAt < 0)`));
    // (nothing else in the file reads or lays the two)
    expect(count(look, 'LookTimeSince')).toBe(3);
    expect(look.match(/LookTimeFrom = /g)).toHaveLength(2);
  });

  it('reads the word once, where the turns\' other words are read, and says which way the turns begin', () => {
    expect(flat(look)).toContain(flat(`
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterLookTimeFrom="), LookTimeFrom))
		{
			LookTimeFrom = FMath::Clamp(LookTimeFrom, 0.0f, 3600.0f);
		}
		LookTimeClock = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickLookTime), 0.0f);
		if (LookTimeFrom < 0.0f)
		{
			UE_LOG(LogTheater, Display, TEXT("Whole look timing: %d settings read; they take turns once a ground battle's field is laid"), LookTimeSets.Num());
		}`));
    expect(look).toContain('TEXT("Whole look timing: %d settings read; they take turns from %.0f s after the game\'s start, field or no field (-TheaterLookTimeFrom=), until the game is closed")');
    expect(count(look, 'TEXT("TheaterLookTimeFrom=")')).toBe(1);
    // (read after the check that a baseline and one other were asked: a launch with the word alone times nothing)
    expect(look.indexOf('TEXT("TheaterLookTimeFrom=")')).toBeGreaterThan(look.indexOf('a baseline and one or more others are timed against it (none timed)'));
    expect(lookHeader).toContain('"-TheaterLookTimeFrom=<seconds>" begins the turns that many seconds after');
  });

  it('leaves the windows\' own lines as the readers know them', () => {
    expect(look).toContain('TEXT("Whole look timing: window %d, %s: %.1f frames a second (game %.2f ms, draw %.2f ms, graphics chip %.2f ms), %d frames timed, %d longer than 0.1 s left out")');
    // (the probe that takes a kind of part out walks every part of the world, a raid's and a fleet's too, from the
    // player's tick, which runs under an air raid and a sea battle)
    expect(speed).toContain('for (TObjectIterator<UPrimitiveComponent> It; It; ++It)');
    expect(speed).toContain('TEXT("Speed probe: tc.Speed.ProbeHide \\"%s\\" hid %d parts (%d copies); tc.Speed.ProbeNoShade \\"%s\\" took the shadow of %d parts (%d copies)")');
  });
});

describe('speed-parts-oahu and speed-parts-samar: a raid\'s and a fleet\'s parts priced in turns', () => {
  it('fly by name only: the night\'s own list is as it was', () => {
    const list: string[] = line('[ $# -gt 0 ] || set -- ').replace('[ $# -gt 0 ] || set -- ', '').trim().split(/\s+/);
    expect(list).toHaveLength(46);
    expect(list).not.toContain('speed-parts-oahu');
    expect(list).not.toContain('speed-parts-samar');
    expect(night).toContain('#   speed-parts-oahu  9 min  BY NAME ONLY');
    expect(night).toContain('#   speed-parts-samar 4 min  BY NAME ONLY');
  });

  it('leave themselves out of a game that cannot fly them', () => {
    const at = lines.findIndex((l: string) => l.startsWith('  speed-parts-oahu|speed-parts-samar) '));
    expect(at).toBeGreaterThan(-1);
    const label = lines.slice(at, at + 5).join('\n');
    expect(label).toContain('if ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n"');
    expect(label).toContain('elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then out "$n"');
    expect(label).toContain('elif [ ! -e "$P/Content/Data/AirBattles/oahu.json" ]; then out "$n" "this game has no Content/Data/AirBattles/oahu.json"');
    expect(label).toContain('once "$NOW$n" partsbill "$n" 11000 1 1.5 -TheaterSeaBattle=samar "-TheaterSeaBattleShots={OUT}" "$SAMARPARTS$(tight)$(plain)"');
    expect(label).toContain('once "$NOW$n" partsbill "$n" 16000 1.5 2 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A "$OAHUPARTS$(tight)"; fi;;');
    // (one more turn where the game has the sea battles' tc.Speed.TightFilm, 26 December: nothing at all where it has not)
    const said = (game: boolean): string => spawnSync('bash', ['-c', `has() { [ "$1 $2" = "tc.Speed.TightFilm Campaign/TheaterSpeed.cpp" ] && ${game}; }\n${line('tight() {')}\nprintf '%s' "base|x$(tight)"`], { encoding: 'utf8' }).stdout;
    expect(said(true)).toBe('base|x|tight:tc.Speed.TightFilm=1');
    expect(said(false)).toBe('base|x');
    // (the same battles' words as the plain bills of them, so the two stand side by side)
    expect(line('seabill() {')).toContain('-TheaterSeaBattle=samar "-TheaterSeaBattleShots={OUT}"');
    expect(line('airbill() {')).toContain('-TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A');
  });

  it('bill the flight through price() with the turns begun by the clock', () => {
    const at = lines.findIndex((l: string) => l.startsWith('partsbill() {'));
    expect(at).toBeGreaterThan(lines.findIndex((l: string) => l.startsWith('price() {')));
    const body = lines.slice(at, at + 12).join('\n');
    expect(body).toContain('G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 "-csvCaptureFrames=$frames" "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1")');
    expect(body).toContain('price "$n" -TheaterLookTimeFrom=25 "-TheaterLookTimeSettle=$settle" "-TheaterLookTimeMeasure=$measure" "$@"; c=$?');
    expect(body).toContain('python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/');
    expect(body).toContain('TOOK NOTHING in any of its');
    // (it reads and prints: nothing of the Mac's is moved or removed by it)
    expect(body).not.toMatch(/\brm\b|\bmv\b/);
  });

  it('name the kinds as the census of the flights of 24 December printed them, the launch\'s own picture first', () => {
    const oahu = line('OAHUPARTS="').replace('OAHUPARTS="-TheaterLookTime=', '').replace(/"$/, '').split('|');
    const samar = line('SAMARPARTS="').replace('SAMARPARTS="-TheaterLookTime=', '').replace(/"$/, '').split('|');
    expect(oahu[0]).toBe('base');
    expect(samar[0]).toBe('base');
    expect(oahu.map((s: string) => s.split(':')[0])).toEqual(['base', 'noclouds', 'nohaze', 'nosea', 'noland', 'noworks', 'noships', 'noplanes', 'nofx', 'noshade']);
    expect(samar.map((s: string) => s.split(':')[0])).toEqual(['base', 'nosea', 'nofoam', 'noships', 'noplanes', 'nofx', 'noshade']);
    // (each other setting lays one probe and nothing else; the last takes shadows only)
    for (const set of [...oahu.slice(1), ...samar.slice(1)]) {
      expect(set).toMatch(/^[a-z]+:tc\.Speed\.Probe(Hide|NoShade)=[A-Za-z_]+(\+[A-Za-z_]+)*$/);
    }
    expect(oahu[9]).toContain('tc.Speed.ProbeNoShade=');
    expect(samar[6]).toContain('tc.Speed.ProbeNoShade=');
    // (census of 24 Dec, Pearl Harbor: AirBattle.AirClouds 576k triangles in one section, AirStage.Stage_land 186k,
    // AirStage.StageSea 74k, the stage's ships as unnamed ProceduralMeshComponent; Samar: AirStage.ShipFineComponent,
    // SeaBattle.SeaFoam, SeaBattle.SeaPlane, SeaBattle.BattleEffects)
    expect(oahu[1]).toBe('noclouds:tc.Speed.ProbeHide=AirClouds');
    expect(oahu[3]).toBe('nosea:tc.Speed.ProbeHide=StageSea');
    expect(oahu[4]).toBe('noland:tc.Speed.ProbeHide=Stage_land+Stage_shallows+Stage_reef');
    expect(oahu[6]).toBe('noships:tc.Speed.ProbeHide=ProceduralMeshComponent+ShipFineComponent');
    expect(samar[2]).toBe('nofoam:tc.Speed.ProbeHide=SeaFoam+SeaMarks');
    expect(samar[4]).toBe('noplanes:tc.Speed.ProbeHide=SeaPlane');
    // (the cloud sheet's name must not also take the cloud shadows: a kind is the START of a name, and "AirClouds"
    // is not the start of "AirCloudShadows")
    expect('AirCloudShadows'.startsWith('AirClouds')).toBe(false);
  });
});

// A stand-in flight whose savings are known: 60 frames a second, the settings in the turns' own order (the baseline in
// every even slot), each window settled and timed. One setting takes 2.0 ms off the see-through pass, one 1.2 ms off the
// base pass, the last 0.8 ms off the shadows.
const standIn = (sets: string[], settle: number, measure: number): { csv: string; log: string } => {
  const cols = ['EVENTS', 'GPU/Translucency', 'GPU/Basepass', 'GPU/ShadowDepths', 'FrameTime', 'GPUTime', 'GameThreadTime', 'RenderThreadTime', 'RHIThreadTime'];
  const rows: string[] = [];
  const log: string[] = [];
  const tag = (f: number): string => `[2026.12.26-04.00.00:000][${String(f % 1000).padStart(3, ' ')}]`;
  let f = 0;
  const frame = (name: string): void => {
    const see = name === 'noclouds' ? 2 : 4;
    const base = name === 'nosea' ? 3.8 : 5;
    const shade = name === 'noshade' ? 1.2 : 2;
    rows.push(['', see.toFixed(3), base.toFixed(3), shade.toFixed(3), '16.7', '14.0', '4.0', '16.0', '1.0'].join(','));
    f += 1;
    // (a real log has a line every few frames: the reader counts the thousands of the frame tag by them)
    if (f % 100 === 0) log.push(`${tag(f)}LogTheater: Display: Speed census, on screen: 20 parts (5 throwing shadows)`);
  };
  log.push(`${tag(0)}LogTheater: Display: Whole look timing: ${sets.length} settings read; they take turns from 25 s after the game's start, field or no field (-TheaterLookTimeFrom=), until the game is closed`);
  for (let i = 0; i < 1700; i += 1) frame('base');
  let slot = 0;
  let windows = 0;
  while (f < 9000) {
    const name = sets[slot % 2 === 0 ? 0 : 1 + (Math.floor(slot / 2) % (sets.length - 1))];
    for (let i = 0; i < Math.round((settle + measure) * 60); i += 1) frame(name);
    windows += 1;
    log.push(`${tag(f)}LogTheater: Display: Whole look timing: window ${windows}, ${name}: 59.8 frames a second (game 4.00 ms, draw 16.00 ms, graphics chip 14.00 ms), ${Math.round(measure * 60)} frames timed, 0 longer than 0.1 s left out`);
    slot += 1;
  }
  return { csv: [cols.join(','), ...rows, cols.join(','), '[HasHeaderRowAtEnd],1'].join('\n') + '\n', log: log.join('\n') + '\n' };
};

describe('gputurns.py over a flight whose turns began by the clock', () => {
  it('finds each saving in its own pass although every window says 14.0 ms for the chip', () => {
    expect(python).not.toBe('');
    const dir: string = mkdtempSync(join(tmpdir(), 'speed-parts-sea-air-'));
    const made = standIn(['base', 'noclouds', 'nosea', 'nofx', 'noshade'], 1.5, 2);
    writeFileSync(join(dir, 'flight.csv'), made.csv);
    writeFileSync(join(dir, 'flight.log'), made.log);
    const done = spawnSync(python, ['-I', tool, join(dir, 'flight.csv'), join(dir, 'flight.log'), 'GPU/'], { encoding: 'utf8' });
    expect(done.status).toBe(0);
    const out: string = String(done.stdout);
    const part = (name: string): string => out.slice(out.indexOf(`== ${name}:`), out.indexOf('\n\n', out.indexOf(`== ${name}:`)) + 1 || undefined);
    expect(part('noclouds')).toMatch(/GPU\/Translucency +4\.00 -> +2\.00 +saved +\+2\.00/);
    expect(part('noclouds')).toMatch(/ALL PASSES \(without Unaccounted\) +saved +\+2\.00/);
    expect(part('nosea')).toMatch(/GPU\/Basepass +5\.00 -> +3\.80 +saved +\+1\.20/);
    expect(part('noshade')).toMatch(/GPU\/ShadowDepths +2\.00 -> +1\.20 +saved +\+0\.80/);
    // (a setting that changes nothing has no pass to show, and the frame's own times say nothing in a held flight)
    expect(part('nofx')).not.toMatch(/GPU\/(Translucency|Basepass|ShadowDepths) /);
    expect(part('noclouds')).toMatch(/GPUTime +14\.00 -> +14\.00 +saved +\+0\.00/);
  });
});
