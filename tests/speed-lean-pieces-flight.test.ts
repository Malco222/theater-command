// The campaign's bridge on the whole world, as the flight flies it (-TheaterWorld -TheaterFar).
import { vi } from 'vitest';

vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

// @ts-ignore (node's own, not typed here)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own, not typed here)
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore (node's own, not typed here)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own, not typed here)
import { join } from 'node:path';
// @ts-ignore (node's own, not typed here)
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import campaignMap from '../src/generated/campaign-map.json';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/*
 * Speed, 26 December 2026: the Mac flight that prices the whole-game thread's tc.Speed.LeanStill 2 (the models of the
 * campaign map's armies, air groups and fleets keep their points in the chip's form; its own proof is
 * tests/waste-lean-still.test.ts on that thread's branch): the hitch as the eye goes down over the armies and up again.
 * The flight is speed-leanpieces, the reader zoomride.py.
 *
 * Nothing here runs Unreal: the reader is tried on made-up logs written in the game's own words, the wars are read by
 * the game's own rules, and the heights of the ride are worked out from the camera's own numbers.
 */

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const speed: string = read('Campaign/TheaterSpeed.cpp');
const stepper: string = read('Campaign/CampaignStepPlayer.cpp');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const steps: string[] = readFileSync(`${tools}/month_wait/lean-pieces.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

const war = 'load\tger-1943-09-late-war.json\tdoes';
const between = 'load\tsui-1944-03-late-war.json\tdoes';
const down = 'wheel\tin 5\tview', up = 'wheel\tout 5\tview';
const ride = [down, down, down, up, up, up];

type How = { reached?: boolean; moves?: boolean; set?: boolean; last?: number; heat?: number };

/** A made-up launch of the step file in the game's own words: each crossing of 7,000 units turns 850,087 points over at 1. */
function flown(how: How = {}): string {
  const out: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0), window = at;
  let way = 1, block = 0, zoom = 0.8, over = 0, points = 0, flips = 0, worst = 0, long = 0;
  const stamp = (): string => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]`;
  const say = (text: string, ms = 1): void => { at += ms; out.push(`${stamp()}LogTheater: Display: ${text}`); };
  const pass = (ms: number): void => {
    const end = at + ms;
    while (window + 5000 <= end) {
      window += 5000;
      at = Math.max(at, window);
      say(`Speed: 5.0 s, 59.8 frames a second (worst frame ${(long ? 47.9 : 17.4).toFixed(1)} ms; ${long} of 299 over 33 ms, 0 of those beside the step player's look); game 3.9 ms, draw 16.6 ms, graphics chip 13.1 ms`, 0);
      say(`Speed: ms a frame (jobs inside others are counted in both): PlayerTick 1.09 (worst 3.6), StillModelHandOver ${(over / 299).toFixed(2)} (worst ${worst.toFixed(1)}), Slate 0.99 (worst 2.4)`, 0);
      say(`Speed: made: 60 tiles of ground stood up, 62 still models handed to the draw thread (${points} points)${flips ? `, ${flips} pieces' shadows switched` : ''}; fine sheets now: 0 standing, 0 on the shelf, 0 being modelled; new ground was being modelled in 0 of the 299 frames, and 0 of the 0 over 33 ms not beside the step player's look fell in those; the game holds ${way >= 2 ? 6900 : 7100 + block} MB of memory`, 0);
      over = points = flips = worst = long = 0;
    }
    at = Math.max(at, end);
  };
  out.push('LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.LeanStill=1,tc.Speed.SteadyGlide=0');
  say('Speed: tc.Speed.LeanStill set to 1 (-TheaterSet)');
  const shown = steps.slice(0, how.last ?? steps.length);
  shown.forEach((line, k) => {
    const [verb, target = ''] = line.split('\t');
    if (verb === 'set' && (how.set ?? true)) {
      const was = way;
      way = Number(target.split('=')[1]);
      block += 1;
      say(`Speed: tc.Speed.LeanStill set to ${way}, was ${was} (a step of the step player)`, 1000);
    } else if (verb === 'load') {
      say("Speed: a long frame, 400 ms (game 2627.0, draw 16.0, graphics chip 15.0 ms); its jobs in ms (inner jobs counted in their outer ones too): LayOutWar 2627.0, StillModelHandOver 210.0", 2627);
      say("Speed: made in that frame: 700 still models handed to the draw thread (5000000 points), 200 pieces' shadows switched; 0 fine sheets being modelled on other threads");
      while (window + 5000 <= at) window += 5000;
    } else if (verb === 'look-at') {
      zoom = 0.8;
    } else if (verb === 'wheel' && (how.moves ?? true)) {
      const was = zoom, notches = Number(target.split(' ')[1]) * (target.startsWith('out') ? 1 : -1);
      zoom = Math.min(1, was + Math.max(-0.2, Math.min(0.2, 0.045 * notches)));
      const height = (z: number): number => 750 * 40 ** z;
      if ((height(was) < 7000) !== (height(zoom) < 7000)) {
        const lean = way >= 2 && (how.reached ?? true), job = lean ? 1.2 : 33.1 + (how.heat ?? 0.5) * block, mine = lean ? 0 : 850087;
        over += job; worst = Math.max(worst, job); points += mine + 73892; flips += 106;
        if (!lean) {
          long += 1;
          say(`Speed: a long frame, ${Math.round(job + 6)} ms (game 8.4, draw 16.7, graphics chip 13.9 ms); its jobs in ms (inner jobs counted in their outer ones too): StillModelHandOver ${job.toFixed(1)}, PlayerTick 1.4`, 500);
          say(`Speed: made in that frame: 103 still models handed to the draw thread (${mine + 73892} points), 106 pieces' shadows switched; 0 fine sheets being modelled on other threads`);
          say(`Speed: still models of that frame by kind, the most points first: Body 102 (${mine} points), TreeSquare 1 (73892 points)`);
        }
      }
    }
    pass(3500);
    out.push(`${stamp()}LogTheater: Display: Steps: ${k + 1} (line ${30 + k}) ${verb} ${target}: ${verb === 'wheel' && !(how.moves ?? true) ? 'DEAD  ** NOT AS EXPECTED **' : 'DID'}`);
    // (the step player's own look, in no figure)
    say("Speed: a long frame, 193 ms (game 7.9, draw 0.5, graphics chip 14.7 ms) [beside the step player's look]; its jobs in ms (inner jobs counted in their outer ones too): HarnessLook 4.5, Rules 4.5", 190);
  });
  return `${out.join('\n')}\n`;
}

function told(how: How = {}): string {
  const file = join(mkdtempSync(join(tmpdir(), 'ride-')), 'speed-leanpieces.log');
  writeFileSync(file, flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/zoomride.py`, file], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

/** What the player of a saved war sees, by the game's own rules. */
function seen(save: string): any {
  const TC = (globalThis as any).TC;
  TC.load(gunzipSync(readFileSync(`${tools}/month_wait/${save}.json.gz`)).toString());
  const view = TC.view();
  return typeof view === 'string' ? JSON.parse(view) : view;
}

/** The army pieces of a view: one for each country in a province, and which corps it stands for (AArmyPiece::SetArmy). */
function armies(view: any): Map<string, string> {
  const pieces = new Map<string, string>();
  for (const c of view.corps) pieces.set(`${c.reg}|${c.nat}`, `${pieces.get(`${c.reg}|${c.nat}`) ?? ''}|${c.id}`);
  return pieces;
}

describe('the eye down over the armies and up again: the Mac flight (speed-leanpieces)', () => {
  it('opens the war four times in one sitting, 1, 2, 2, 1, and rides down and up twice in each', () => {
    const known = new Set([...stepper.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const line of steps) expect(known.has(line.split('\t')[0]), line).toBe(true);
    const block = [war, 'look-at\tVienna far', 'look-at\tVienna far', 'wheel\tout 2\tview', ...ride, ...ride, 'wheel\tout 1\tview', 'wheel\tout 1\tview'];
    const blocks = steps.join('\n').split(/\nset\ttc\.Speed\.LeanStill=[^\n]*\n/).map((b) => b.split('\n'));
    expect(blocks).toHaveLength(4);
    blocks.forEach((b, k) => expect(b).toEqual(k < 3 ? [...block, between] : block));
    expect(steps.filter((l) => l.startsWith('set\t'))).toEqual(['set\ttc.Speed.LeanStill=2', 'set\ttc.Speed.LeanStill=2', 'set\ttc.Speed.LeanStill=1']);
  });

  it('passes every height at which the map changes its pieces, each well inside a turn of the wheel', () => {
    const pawn = read('Campaign/CampaignCameraPawn.h'), eye = read('Campaign/CampaignCameraPawn.cpp'), map = read('Campaign/CampaignMapActor.cpp');
    const least = Number((pawn.match(/float MinDistance = ([\d.]+)f;/) as RegExpMatchArray)[1]), most = Number((pawn.match(/float MaxDistance = ([\d.]+)f;/) as RegExpMatchArray)[1]);
    expect(eye).toContain('return MinDistance * FMath::Pow(MaxDistance / MinDistance, Zoom);');
    expect(eye).toContain('FMath::Clamp(TargetZoom + Steps * 0.045f, 0.0f, 1.0f)');
    expect(eye).toContain('FMath::Clamp(Asked, Zoom - 0.2f, Zoom + 0.2f)');
    expect(stepper).toContain('Height == TEXT("far") ? 0.8f : 0.45f, true)');
    const height = (z: number): number => least * (most / least) ** z;
    const zooms = [0.89, 0.69, 0.49, 0.29];
    expect(zooms.map((z) => Math.round(height(z) / 10) * 10)).toEqual([19990, 9560, 4570, 2190]);
    expect(map).toContain('const bool bAny = CameraDistance < 7000.0f;');
    expect(map).toContain('CameraDistance < (AArmyPiece::bCampsNear ? 12500.0f : 12000.0f)');
    expect(map).toContain('CameraDistance < (bParkedClose ? 3500.0f : 3200.0f)');
    // (and none of them within 2 hundredths of the zoom from where a turn ends, so that every ride crosses it in the same turn)
    for (const edge of [18000, 12500, 12000, 7000, 3500, 3200]) {
      const z = Math.log(edge / least) / Math.log(most / least);
      expect(z > 0.29 && z < 0.89, String(edge)).toBe(true);
      for (const stop of zooms) expect(Math.abs(z - stop), `${edge} beside ${stop}`).toBeGreaterThan(0.02);
    }
  });

  it('opens a war between two blocks that leaves none of the pieces on the table', () => {
    const mine = seen('ger-1943-09-late-war'), pieces = armies(mine), other = armies(seen('sui-1944-03-late-war'));
    expect(pieces.size).toBeGreaterThan(250);
    // (a piece stands for a country in a province and for these corps: only the same ones would stay as they are)
    expect(read('Campaign/CampaignMapActor.cpp')).toContain('const FString Key = FString::Printf(TEXT("%d|%s"), Unit.Region, *Unit.Nation);');
    expect(read('Campaign/ArmyPiece.cpp')).toContain('NewSignature += FString::Printf(TEXT("|%d%s%s%s%s"), Unit.Id,');
    expect([...pieces].filter(([key, corps]) => other.get(key) === corps)).toEqual([]);
    // (and the models are made again with the piece: the switch is read as a model is made)
    expect(read('Campaign/ArmyPiece.cpp')).toContain('Body = UTheaterStillMesh::Make(this, TEXT("Body"));');
    // Vienna, within the reach of the shadows at 7,000 units (1.1 times the height and 500, at 10 units to the map's one)
    const places: any[] = (campaignMap as any).regions, at = places.find((r) => r.name === 'Vienna');
    const near = [...pieces.keys()].map((k) => places[Number(k.split('|')[0])]).filter((r) => r && Math.hypot(r.x - at.x, r.y - at.y) < (7000 * 1.1 + 500) / 10);
    expect(near.length).toBeGreaterThan(90);
  }, 60000);

  it('is flown by its name only, in one launch, and only in a game that has all it needs', () => {
    expect(night).toMatch(/^#   speed-leanpieces    8 min BY NAME ONLY \(26 Dec\)/m);
    const dflt = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(dflt.length).toBeGreaterThan(100);
    expect(dflt).not.toContain('leanpieces');
    const fn = night.slice(night.indexOf('leanpieces() {'), night.indexOf('\n# a held view beside the same view moving'));
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('take "-TheaterSteps=$O/months/lean-pieces.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.LeanStill=1,tc.Speed.SteadyGlide=0${LPMORE:+,$LPMORE}"');
    expect(fn).toContain('rm -f "$O/months/$w.json" "$O/months/$v.json"');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    expect(fn).toContain(`(${steps.filter((l) => l.startsWith('wheel')).length} is right)`);
    const piece = night.slice(night.indexOf('  speed-leanpieces) if'), night.indexOf('  speed-piecesspread) if'));
    expect(piece).toContain('if ! has "LeanPieceKinds" Campaign/TheaterStillMesh.cpp; then out "$n"');
    expect(piece).toContain(`! has 'TEXT("wheel")' Campaign/CampaignStepPlayer.cpp; then out "$n"`);
    for (const file of ['lean-pieces.steps.txt', 'ger-1943-09-late-war.json.gz', 'sui-1944-03-late-war.json.gz']) {
      expect(piece).toContain(`[ ! -e "$MONTHS/${file}" ]`);
      expect(existsSync(`${tools}/month_wait/${file}`), file).toBe(true);
    }
    expect(piece).toContain('else once "$NOW$n" leanpieces "$n"; fi;;');
  });

  it('reads the lines as the game writes them', () => {
    for (const words of ['TEXT("Speed: a long frame, %.0f ms (game %.1f, draw %.1f, graphics chip %.1f ms)%s; its jobs in ms (inner jobs counted in their outer ones too): %s")', 'TEXT(" [beside the step player\'s look]")',
      'TEXT("Speed: made in that frame: %s%s%d fine sheet%s being modelled on other threads")', 'TEXT("still models handed to the draw thread")', 'TEXT("pieces\' shadows switched")', 'TEXT("piece\'s shadow switched")', 'TEXT(" (%lld points)")',
      'TEXT("Speed: still models of that frame by kind, the most points first: %s")', 'TEXT("Speed: ms a frame (jobs inside others are counted in both): %s")', 'TEXT("Speed: %s set to %s, was %s (a step of the step player)")'])
      expect(speed, words).toContain(words);
    expect(read('Campaign/TheaterStillMesh.cpp')).toContain('THEATER_SPEED_SCOPE(StillModelHandOver);');
  });

  it('gives back what was put in: the crossings\' frames gone with the switch, the war\'s own opening and the looks in no figure', () => {
    const out = told();
    expect(out).toContain('WITHOUT AND WITH tc.Speed.LeanStill 2 (block 1 at 1, block 2 at 2, block 3 at 2, block 4 at 1)');
    expect(out).toContain('== the switch reached the pieces: in the frames that switch their shadows at most 850087 points of theirs were turned over without it, 0 with it');
    expect(out).toContain('== frames over 33 ms in a ride: 4 without the switch, 0 with it: SPARES 4.0');
    expect(out).toContain('== the longest frame of a ride, ms (0: none over 33): 39 and 41 without the switch, 0 with it: SPARES 40 ms');
    expect(out).toContain('== the most StillModelHandOver in one frame, ms: 33.1 and 34.6 without the switch, 1.2 with it: SPARES 32.6 ms');
    expect(out).toContain('== points handed over in a whole ride, millions: 3.70 without the switch, 0.30 with it: SPARES 3.40 million');
    expect(out).toMatch(/block 1 at 1 \(as launched\): 15 turns of the wheel, 424 shadows of pieces switched, 3\.70 million points handed over, 13\d ms of StillModelHandOver in all, at most 33\.1 in one frame; 4 frames over 33 ms \(39, 39, 39, 39\)/);
    // (the crossing of 7,000 units: the second turn down and the second turn up of each of the two ways)
    expect(out.match(/^ {6}turn +(\d+)/gm)?.map((l) => Number(l.trim().split(/ +/)[1]))).toEqual([3, 6, 9, 12]);
    expect(out).toContain("a hint at best: the launch goes on holding what an earlier war left; two launches tell it): 7100 and 7103 without the switch, 6900 with it: SPARES 202 MB");
    expect(out).not.toMatch(/2627|193|NO READING|NOT TWINS/);
  });

  it('says so where the switch did not reach the pieces, the eye did not move, a ride is cut short or nothing was set', () => {
    const missed = told({ reached: false, heat: 0 });
    expect(missed).toContain('== THE SWITCH DID NOT REACH THE PIECES: in the frames that switch their shadows 850087 points of theirs were turned over without it, 850087 with it. Nothing in this log prices it');
    expect(missed).toContain('the most StillModelHandOver in one frame, ms: 33.1 without the switch, 33.1 with it: NOT TO BE TOLD');
    expect(told({ moves: false })).toMatch(/NO READING: no frame of a ride without the switch says that many pieces' shadows were switched/);
    const cut = told({ last: steps.length - 8 });
    expect(cut).toContain('THE RIDE IS MISSING OR CUT SHORT IN BLOCK 4');
    expect(cut).toContain('SPARES 39 ms with a single twin on one side: a hint');
    expect(told({ set: false })).toMatch(/NO READING: the log has no step that set the switch/);
  });
});
