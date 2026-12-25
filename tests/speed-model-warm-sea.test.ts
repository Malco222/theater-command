// The carrier aircraft a sea battle shows are read ahead with the map's other models (25 December 2026).
// Brian, 25 December: "i dont want to compromise the graphics but finding ways to make it run smoother".
// On the campaign map the game reads its models' files ahead on a thread of its own (tc.Speed.ModelWarm): 82 files
// within some seven seconds of the table's coming up, by the Mac's logs of 24 December. That queue is filled from the
// map's own tables, and no table of the map names a carrier aircraft. So the first Wildcat, Hellcat, Dauntless,
// Devastator, Kate or Val to come over a fleet in a sea battle was read in the frame that showed it, in sight: one
// frame of 92 ms for a Dauntless off Samar. (An air battle reads its own at once under its opening black since the
// air thread's mend of 24 December, and is not touched here.)
//   tc.Speed.ModelWarmSea  0 as it comes, until the MacBook Air has timed it. 1 puts those names in the queue, after
//                          the nations' own machines; a name with no file of its own is passed over.
//   latereads.py           for any log, a test flight's or a sitting Brian played: what the queue read ahead, and
//                          every model read late after the table's first frame, with the frame it cost.
// Held here: that the switch is off as it comes and the queue is then as before, where the names are queued, that the
// list holds every aircraft the sea battle's own code can name which the map's table does not, and the reader on
// made-up logs. Nothing here judges a flight.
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
const source = `${root}/Source/TheaterCommand`;
const tools = `${root}/Tools/speed_night`;
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head: string = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const models: string = readFileSync(`${source}/Campaign/CampaignMiniatures.cpp`, 'utf8');
const aircraft: string = readFileSync(`${source}/Campaign/CampaignAircraft.cpp`, 'utf8');
const sea: string = readFileSync(`${source}/Battle/SeaBattle.cpp`, 'utf8');
const seaShow: string = readFileSync(`${source}/Battle/SeaShow.cpp`, 'utf8');

/** The text of one function of a file, from its first line to the next function's. */
function body(text: string, from: string, to: string): string {
  const a = text.indexOf(from);
  const b = text.indexOf(to, a + from.length);
  expect(a, from).toBeGreaterThan(-1);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
}

const warm = body(models, 'void FMiniatureMesh::WarmModels(', 'void FMiniatureMesh::PumpWarm(');
const stop = body(models, 'void FMiniatureMesh::StopWarm()', 'void FMiniatureMesh::Stamp(');

/** The names the queue is given for a sea battle, as the source lists them. */
function carried(): string[] {
  const m = warm.match(/for \(const TCHAR\* Each : \{ ([^}]+) \}\)\s*\{\s*Add\(Carried, Each, false\);/);
  expect(m, 'the list of carrier aircraft in WarmModels').not.toBeNull();
  return m![1].split(',').map((k: string) => k.trim().replace(/^TEXT\("/, '').replace(/"\)$/, ''));
}

describe('tc.Speed.ModelWarmSea: off as it comes, and then nothing changes', () => {
  it('is declared at 0, with its reader and its paragraph in the header', () => {
    expect(speed).toMatch(/TEXT\("tc\.Speed\.ModelWarmSea"\), 0,/);
    expect(speed).toMatch(/int32 ModelWarmSea\(\)\s*\{\s*return CVarModelWarmSea\.GetValueOnGameThread\(\);/);
    expect(head).toContain('int32 ModelWarmSea();');
    expect(head).toMatch(/tc\.Speed\.ModelWarmSea 0 \(default, until the Mac has timed it/);
  });

  it('queues the names only behind the switch, once for a table', () => {
    expect(warm).toMatch(/if \(!bWarmSea && TheaterSpeed::ModelWarmSea\(\) != 0\)\s*\{\s*bWarmSea = true;/);
    // (nothing else in the file reads the switch, so at 0 the queue is filled as before)
    expect(models.split('TheaterSpeed::ModelWarmSea()').length - 1).toBe(1);
    // (a table begun again queues them again; what is read is not read twice: Add passes it over)
    expect(stop).toContain('bWarmSea = false;');
    expect(models).toMatch(/\n\tbool bWarmSea = false;/);
  });

  it('puts them after the nations\' own machines and before the rest, and tells the log how many', () => {
    const later = warm.indexOf('WarmQueue.Append(Later);');
    const mine = warm.indexOf('WarmQueue.Append(Carried);');
    const rest = warm.indexOf('if (!bWarmAll && TheaterSpeed::ModelWarmMB() > 0)');
    expect(later).toBeGreaterThan(-1);
    expect(mine).toBeGreaterThan(later);
    expect(rest).toBeGreaterThan(mine);
    expect(warm).toContain('TEXT("Speed: %d carrier aircraft a sea battle can show are queued to be read ahead (tc.Speed.ModelWarmSea)"), Carried.Num()');
  });

  it('passes over a name that has no file, as every other name of the queue', () => {
    // (the one Add of the queue: asked once, and only where Content/Models has the file)
    const add = body(warm, 'auto Add = [](TArray<FString>& Into, FString Name, bool bSoon)', 'auto Names = ');
    expect(add).toContain('WarmAsked.Add(Name);');
    expect(add).toMatch(/FPaths::FileExists\(ModelPath\(Name, OldVehiclesFlag\(\)\)\)\)\s*\{\s*Into\.Add\(Name\);/);
  });
});

describe('the list holds every aircraft a sea battle can name that the map does not', () => {
  // (the map's own aircraft: the table of Campaign/CampaignAircraft.cpp, which the queue reads without this switch)
  const table = [...aircraft.slice(aircraft.indexOf('static const MiniatureParts::FModel Models[] = {')).matchAll(/\{ TEXT\("([A-Za-z0-9-]+)"\), &/g)].map((m) => m[1]);
  // (a strike's aircraft: SeaBattle.cpp ModelName's list of the rules' names against the model files' names)
  // (the head without its last bracket: another thread's tree gives ModelName a year as well)
  const named = body(sea, 'static FString ModelName(const FString& Model, const FString& Nation, bool bFighter', 'static TMap<FString, FString> Found;');
  const known = new Map<string, string>([...named.matchAll(/\{ TEXT\("([^"]+)"\), TEXT\("([A-Za-z0-9-]+)"\) \}/g)].map((m) => [m[1], m[2]] as [string, string]));
  const strikes = [...known.values()];
  // (what the battle itself names: SeaShow.cpp gives a strike's and a cover's aircraft a model by the carrier's nation,
  // by the rules' name where ModelName knows one. A name that ends in a colon is a plain stand-in and matches nothing here;
  // a name right after "==" is a nation.)
  const cover = seaShow.split('\n').filter((line: string) => /\bA\.Model = /.test(line))
    .flatMap((line: string) => [...line.matchAll(/(?<!== )"([A-Za-z0-9]+)"/g)].map((m) => m[1]))
    .map((k: string) => known.get(k) ?? k);

  it('reads the three lists out of the sources', () => {
    expect(table).toContain('Zero');
    expect(table.length).toBeGreaterThan(20);
    expect(strikes).toEqual(expect.arrayContaining(['Kate', 'Val', 'Dauntless', 'Devastator', 'Wildcat']));
    expect(cover).toEqual(expect.arrayContaining(['Hellcat', 'Wildcat', 'Zero', 'Seafire', 'Dauntless', 'Avenger', 'Val', 'Kate', 'Skua', 'Swordfish', 'Stuka']));
    expect(cover).not.toContain('USA');
    expect(cover).not.toContain('SBD');
  });

  it('names each of them once, and none the map\'s table already has', () => {
    const mine = carried();
    expect(new Set(mine).size).toBe(mine.length);
    for (const name of mine) {
      expect(table, `${name} is one of the map's own aircraft and is read without the switch`).not.toContain(name);
    }
  });

  it('leaves out no aircraft of a strike or of the cover', () => {
    const mine = carried();
    for (const name of [...strikes, ...cover]) {
      // (a new name in the sea battle's code fails here: add it to the list in WarmModels and to latereads.py's CARRIED)
      expect(table.includes(name) || mine.includes(name), `${name}: a sea battle can show it, and neither the map's table nor tc.Speed.ModelWarmSea reads it ahead`).toBe(true);
    }
  });

  it('is the list the reader knows', () => {
    const reader: string = readFileSync(`${tools}/latereads.py`, 'utf8');
    const m = reader.match(/CARRIED = \(([^)]+)\)/);
    expect(m).not.toBeNull();
    const known = m![1].split(',').map((k: string) => k.trim().replace(/'/g, ''));
    expect(known.sort()).toEqual(carried().sort());
  });
});

describe('latereads.py: what was read ahead, and what was read late in sight', () => {
  const dir: string = mkdtempSync(join(tmpdir(), 'latereads-'));
  const at = (s: number, frame: number) => {
    const whole = Math.floor(s);
    const ms = Math.round((s - whole) * 1000);
    const mm = Math.floor(whole / 60);
    return `[2026.12.26-21.${String(mm).padStart(2, '0')}.${String(whole % 60).padStart(2, '0')}:${String(ms).padStart(3, '0')}][${String(frame % 1000).padStart(3, ' ')}]`;
  };
  const line = (s: number, frame: number, text: string) => `${at(s, frame)}LogTheater: Display: ${text}`;

  it('tells a played sitting whose sea battle read a carrier aircraft late', () => {
    const log = [
      line(0, 0, 'Release 2 ship list: the launch words now: -windowed'),
      line(9.0, 2, 'Speed: model Panther was read late, in the frame that asked, 19 ms'),
      line(9.1, 2, 'Speed: model Spitfire was read late, in the frame that asked, 96 ms'),
      line(10.0, 60, 'Speed: model Bf109 read aside in 130 ms'),
      line(16.0, 400, 'Speed: model Rider_Sun read aside in 30 ms'),
      line(300.0, 500, 'Sea battle: samar, The action off Samar (October 1944), 219 views'),
      line(306.2, 870, 'Speed: model Kate was read late, in the frame that asked, 168 ms'),
      line(306.21, 871, 'Speed: a long frame, 184 ms (game 183.0, draw 16.6, graphics chip 14.3 ms); its jobs in ms (inner jobs counted in their outer ones too): SculptedRead 170.2, PlayerTick 1.4'),
      '',
    ].join('\n');
    const path = join(dir, 'session-played.log');
    writeFileSync(path, log);
    const run = spawnSync('python3', ['-I', `${tools}/latereads.py`, path], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    expect(run.stdout).toContain('read ahead by the queue: 2 files, 160 ms on its own thread, done 16 s after the game\'s first line');
    expect(run.stdout).toContain('read late at the table\'s first frame, behind the loading screen: 2 files, 115 ms');
    expect(run.stdout).toContain('READ LATE AFTER THAT, in the frame that asked: 1 reads, 168 ms in all');
    expect(run.stdout).toMatch(/306\.2 s\s+Kate\s+168 ms\s+\(sea battle, the frame stood 184 ms\)/);
    expect(run.stdout).toContain('In all: 1 late reads after the table\'s first frame in 1 logs, 168 ms.');
    expect(run.stdout).not.toContain('launch word');
  });

  it('tells the same sitting with the switch: queued, read aside, none late', () => {
    const log = [
      line(0, 0, 'Release 2 ship list: the launch words now: -windowed -TheaterSet=tc.Speed.ModelWarmSea=1'),
      line(9.0, 2, 'Speed: model Panther was read late, in the frame that asked, 19 ms'),
      line(9.5, 3, 'Speed: 6 carrier aircraft a sea battle can show are queued to be read ahead (tc.Speed.ModelWarmSea)'),
      line(10.0, 60, 'Speed: model Bf109 read aside in 130 ms'),
      line(14.0, 300, 'Speed: model Wildcat read aside in 113 ms'),
      line(14.2, 312, 'Speed: model Hellcat read aside in 120 ms'),
      line(14.4, 324, 'Speed: model Dauntless read aside in 75 ms'),
      line(14.6, 336, 'Speed: model Devastator read aside in 164 ms'),
      line(14.8, 348, 'Speed: model Kate read aside in 168 ms'),
      line(15.0, 360, 'Speed: model Val read aside in 150 ms'),
      line(300.0, 500, 'Sea battle: samar, The action off Samar (October 1944), 219 views'),
      '',
    ].join('\n');
    const path = join(dir, 'session-with.log');
    writeFileSync(path, log);
    const run = spawnSync('python3', ['-I', `${tools}/latereads.py`, path], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    expect(run.stdout).toContain('read late after that: none');
    expect(run.stdout).toContain('tc.Speed.ModelWarmSea: 6 carrier aircraft queued; read aside: Wildcat 113 ms, Hellcat 120 ms, Dauntless 75 ms, Devastator 164 ms, Kate 168 ms, Val 150 ms');
    expect(run.stdout).not.toContain('STILL READ LATE');
  });

  it('says of a battle begun by a launch word that the queue had not run', () => {
    const log = [
      line(0, 0, 'Release 2 ship list: the launch words now: -windowed -TheaterSeaBattle=samar -TheaterSet=tc.Speed.ModelWarmSea=1'),
      line(3.0, 75, 'Sea battle: samar, The action off Samar (October 1944), 219 views'),
      line(8.0, 294, 'Speed: model Dauntless was read late, in the frame that asked, 75 ms'),
      line(8.01, 295, 'Speed: a long frame, 92 ms (game 91.5, draw 16.6, graphics chip 14.3 ms); its jobs in ms (inner jobs counted in their outer ones too): SculptedRead 79.2, PlayerTick 1.4'),
      '',
    ].join('\n');
    const path = join(dir, 'samar-flight.log');
    writeFileSync(path, log);
    const run = spawnSync('python3', ['-I', `${tools}/latereads.py`, dir], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    expect(run.stdout).toContain('read ahead by the queue: none (a battle begun by a launch word: the queue had not run)');
    expect(run.stdout).toMatch(/8\.0 s\s+Dauntless\s+75 ms\s+\(sea battle, the frame stood 92 ms\)/);
    // (the folder holds all three logs: two late reads in sight, one of them in a battle begun by a launch word)
    expect(run.stdout).toContain('In all: 2 late reads after the table\'s first frame in 3 logs, 243 ms. 1 of the logs with any are battles begun by a launch word, which open before the queue has run.');
  });
});
