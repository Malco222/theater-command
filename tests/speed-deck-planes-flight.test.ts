// The campaign's bridge on the whole world, as the flight flies it (-TheaterWorld -TheaterFar).
import { vi } from 'vitest';

vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { join } from 'node:path';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import campaignMap from '../src/generated/campaign-map.json';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/*
 * Speed, 26 December 2026: the Mac flight that prices the graphics thread's tc.Speed.DeckPlanes (the fighters on the
 * decks of the campaign map's ships in the map's own plain form; its own proof is tests/waste-deck-planes.test.ts), and
 * with it what the map's army and fleet pieces cost the graphics chip at all. The flight is speed-deckplanes.
 *
 * It is the kept ships' flight (tests/speed-keep-ships-flight.test.ts) with another switch and another view, and two
 * things more. In each block the view is held with the pieces, without their models (tc.Speed.ProbeHide) and with them
 * again, so that a block prices the models by itself. And between two blocks another war is opened: a fleet whose ships
 * are the same as before is not made again, and would stand there in the way of the block before.
 *
 * Nothing here runs Unreal: the reader is tried on made-up logs written in the game's own words, the wars are read by
 * the game's own rules.
 */

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const speed: string = read('Campaign/TheaterSpeed.cpp');
const stepper: string = read('Campaign/CampaignStepPlayer.cpp');
const models: string = read('Campaign/CampaignMiniatures.cpp');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const reader: string = readFileSync(`${tools}/piecesspread.py`, 'utf8');
const steps: string[] = readFileSync(`${tools}/month_wait/deck-planes.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

const war = 'load\tusa-1942-03-landings-on.json\tdoes';
const between = 'load\tsui-1944-03-late-war.json\tdoes';
const look = 'look-at\tPeloponnese far';

type How = { reached?: boolean; hides?: boolean; census?: boolean; months?: boolean; set?: boolean; cost?: number; less?: number };

/** A made-up launch of the step file in the game's own words, the chip a little hotter from block to block. */
function flown(how: How = {}): string {
  const out: string[] = [];
  const began = Date.UTC(2026, 11, 28, 4, 10, 0);
  let at = began, window = at, counted = at;
  const stamp = (): string => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]`;
  const say = (text: string, ms = 16): void => { at += ms; out.push(`${stamp()}LogTheater: Display: ${text}`); };
  const long = (game: number, jobs: Record<string, number>): void => {
    say(`Speed: a long frame, ${Math.min(Math.round(game), 400)} ms (game ${game.toFixed(1)}, draw 16.0, graphics chip 15.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${Object.entries(jobs).sort((a, b) => b[1] - a[1]).map(([n, v]) => `${n} ${v.toFixed(1)}`).join(', ')}`, game);
  };
  let way = 0, loads = 0, month = 0, hidden = false;
  // (what the models cost the chip: as asked, less the switch's gain where it reached the ships)
  const cost = (): number => (hidden ? 0 : (how.cost ?? 1.1) - (way > 0 && (how.reached ?? true) ? (how.less ?? 0.6) : 0));
  const pass = (ms: number): void => {
    const end = at + ms;
    for (;;) {
      const next = Math.min(window + 5000, counted + 30000);
      if (next > end) break;
      at = next;
      if (next === window + 5000) {
        window = next;
        out.push(`${stamp()}LogTheater: Display: Speed: 5.0 s, 46.3 frames a second (worst frame 51.5 ms; 4 of 236 over 33 ms, 0 of those beside the step player's look); game 12.0 ms, draw ${(16 + 0.1 * loads).toFixed(1)} ms, graphics chip ${(18 + 0.5 * loads + cost()).toFixed(1)} ms`);
      } else {
        counted = next;
        if (how.census ?? true) {
          const tri = hidden ? 0 : way > 0 && (how.reached ?? true) ? 212 : 693;
          out.push(`${stamp()}LogTheater: Display: Speed census, on screen by kind: CampaignMapActor.Ground 12 (12 sections, 400k triangles, still)${tri ? `; ArmyPiece.Body 31 (36 sections, ${tri}k triangles, still)` : ''}; CampaignMapActor.Rivers 1 (1 sections, 573k triangles)`);
        }
      }
    }
    at = end;
  };
  out.push('LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.DeckPlanes=0,tc.Speed.SteadyGlide=0');
  say('Speed: tc.Speed.DeckPlanes set to 0 (-TheaterSet)');
  for (let k = 0; k < steps.length; k += 1) {
    const [verb, target = ''] = steps[k].split('\t');
    if (verb === 'set' && target.startsWith('tc.Speed.DeckPlanes=')) {
      if (!(how.set ?? true)) { say(`Steps: ${k + 1} (line ${30 + k}) set ${target}: MISSING`, 1200); continue; }
      const was = way;
      way = Number(target.split('=')[1]);
      say(`Speed: tc.Speed.DeckPlanes set to ${way}, was ${was} (a step of the step player)`, 1000);
    } else if (verb === 'set') {
      const names = target.split('=')[1];
      say(`Speed: tc.Speed.ProbeHide set to ${names}, was ${names ? '' : 'Body+Hull'} (a step of the step player)`, 1000);
      hidden = names !== '' && (how.hides ?? true);
      if (names) say(`Speed probe: tc.Speed.ProbeHide "${names}" hid ${hidden ? 178 : 0} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    } else if (verb === 'load') {
      if (steps[k] === between) { long(2900, { LayOutWar: 2900, ShowArmies: 480 }); } else {
        loads += 1;
        month = 0;
        long(loads === 1 ? 2627 : 1400, { LayOutWar: loads === 1 ? 2627 : 1400, ShowArmies: 480 });
      }
      // (the clocks of the five seconds and of the thirty run on through the frame)
      while (window + 5000 <= at) window += 5000;
      while (counted + 30000 <= at) counted += 30000;
    } else if (verb === 'look-at') {
      pass(3500);
    } else if (verb === 'end-month' && (how.months ?? true)) {
      if (month % 2 === 0) {
        say('Speed: the rules took 15800 ms over endMonth', 16000);
        say("Tour near him: over after 0 of 0 stops, the month's last picture laid and the eye sent home, calmly", 2400);
        const game = 756 + 2 * loads - (way > 0 ? 41 : 0);
        long(game, { ShowWar: game - 130, PlayerTick: 300, ShowArmies: 334 - (way > 0 ? 41 : 0), FinishMonth: 290 });
        while (window + 5000 <= at) window += 5000;
        while (counted + 30000 <= at) counted += 30000;
      }
      month += 1;
    }
    pass(1100);
    out.push(`${stamp()}LogTheater: Display: Steps: ${k + 1} (line ${30 + k}) ${verb} ${target}: DID`);
  }
  return `${out.join('\n')}\n`;
}

function told(how: How = {}): string {
  const dir = mkdtempSync(join(tmpdir(), 'decks-'));
  writeFileSync(join(dir, 'speed-deckplanes.log'), flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/piecesspread.py`, '--switch=tc.Speed.DeckPlanes', join(dir, 'speed-deckplanes.log')], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

/** The fleets the player of a saved war sees, by the game's own rules. */
function fleets(save: string): any[] {
  const TC = (globalThis as any).TC;
  TC.load(gunzipSync(readFileSync(save)).toString());
  const view = TC.view();
  return (typeof view === 'string' ? JSON.parse(view) : view).fleets;
}

describe("the fighters on the map's decks in a plain form: the Mac flight (speed-deckplanes)", () => {
  it('opens the war four times in one sitting, the switch 0, 1, 1, 0, the view held with the pieces, without them and with them again', () => {
    const verbs = steps.map((l) => l.split('\t')[0]);
    const known = new Set([...stepper.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const v of verbs) expect(known.has(v), v).toBe(true);
    const block = [war, ...Array(5).fill(look), 'set\ttc.Speed.ProbeHide=Body+Hull', ...Array(6).fill(look), 'set\ttc.Speed.ProbeHide=', ...Array(5).fill(look), 'end-month\twatched', 'end-month\twatched', 'close'];
    const blocks = steps.join('\n').split(/\nset\ttc\.Speed\.DeckPlanes=[^\n]*\n/).map((b) => b.split('\n'));
    expect(blocks).toHaveLength(4);
    blocks.forEach((b, k) => expect(b).toEqual(k < 3 ? [...block, between] : block));
    expect(steps.filter((l) => l.startsWith('set\ttc.Speed.DeckPlanes'))).toEqual(['set\ttc.Speed.DeckPlanes=1', 'set\ttc.Speed.DeckPlanes=1', 'set\ttc.Speed.DeckPlanes=0']);
  });

  it('hides the pieces\' models by the names the probe knows: a part\'s own, without its owner\'s', () => {
    // (the graphics thread's note says ArmyPiece.Body, the census's word: the probe would hide nothing by it)
    const probe = speed.slice(speed.indexOf('tc.Speed.ProbeHide and tc.Speed.ProbeNoShade: a measurement\'s tool'), speed.indexOf('Speed probe: tc.Speed.ProbeHide'));
    expect(probe).toContain('const FString PartKind = Part->GetFName().GetPlainNameString();');
    expect(probe).toContain('if (PartKind.StartsWith(Start, ESearchCase::CaseSensitive))');
    const piece = read('Campaign/ArmyPiece.cpp');
    expect(piece).toMatch(/TEXT\("Body"\)/);
    expect(piece).toMatch(/TEXT\("Hull/);
    // (an empty value puts every part back; the step takes a name with nothing after the =)
    expect(speed).toContain('if (!NameIsValue.Split(TEXT("="), &Name, &Value))');
  });

  it('opens a war between two blocks that leaves none of the fleets in the view on the table', () => {
    const mine = fleets(`${root}/Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz`);
    const other = fleets(`${tools}/month_wait/sui-1944-03-late-war.json.gz`);
    expect(mine.length).toBeGreaterThanOrEqual(35);
    expect(mine.filter((f) => !f.report).length).toBeGreaterThanOrEqual(28);
    // (a piece is made again only where something it shows has changed: AArmyPiece::SetFleet's signature)
    expect(models + read('Campaign/ArmyPiece.cpp')).toMatch(/Signature/);
    const kept = (f: any): string => [f.nat, f.id, f.bb, f.cv, f.ca, f.dd, f.ss, f.stance, Boolean(f.report)].join('|');
    const stays = new Set(other.map(kept));
    expect(mine.filter((f) => stays.has(kept(f))).map((f) => f.nat).sort()).toEqual(['ARG', 'PER']);
    // (the views' own fleets: the Peloponnese's here, London's in speed-keepships, none of them left standing)
    const seas = (campaignMap as any).seas.zones, places = (campaignMap as any).regions;
    const near = (f: any, name: string, far: number): boolean => {
      const place = places.find((r: any) => r.name === name), sea = seas[f.zone];
      if (!sea) return false;
      const [x, y] = sea.center ?? [sea.x, sea.y];
      return Math.hypot(x - place.x, y - place.y) < far;
    };
    for (const name of ['Peloponnese', 'London']) {
      expect(mine.filter((f) => near(f, name, 700)).length, name).toBeGreaterThanOrEqual(4);
      expect(mine.filter((f) => near(f, name, 700) && stays.has(kept(f))), name).toEqual([]);
    }
  });

  it('flies it in one launch, by its name only, the map at its window\'s full size, and only in a game that has all it needs', () => {
    expect(night).toMatch(/^#   speed-deckplanes   12 min BY NAME ONLY \(26 Dec\)/m);
    const dflt = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(dflt.length).toBeGreaterThan(100);
    expect(dflt).not.toContain('deckplanes');
    const fn = night.slice(night.indexOf('deckplanes() {'), night.indexOf('\n# a held view beside the same view moving'));
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/deck-planes.steps.txt" -TheaterScreenSize=medium -TheaterMapSize=100 -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.DeckPlanes=0,tc.Speed.SteadyGlide=0${DPMORE:+,$DPMORE}"');
    expect(fn).toContain('gunzip -c "$T/pacific_run/saves/$w.json.gz" > "$O/months/$w.json" || return 1; gunzip -c "$MONTHS/$v.json.gz" > "$O/months/$v.json" || return 1');
    expect(fn).toContain('rm -f "$O/months/$w.json" "$O/months/$v.json"');
    expect(fn).toContain('python3 -I "$b" --switch=tc.Speed.DeckPlanes "$O/months/$n.log"');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    expect(fn).toContain('some 0.3 ms');
    // (a ship's line as the game writes it)
    expect(read('Campaign/CampaignVehicles.cpp')).toContain('TEXT("Model %s%s built: %d points, %d triangles")');
    expect(fn).toContain('grep -a -o "Model Battleship:[A-Z]* built: .*"');
    const piece = night.slice(night.indexOf('  speed-deckplanes) if'), night.indexOf('  speed-piecesspread) if'));
    expect(piece).toContain('if ! has "tc.Speed.DeckPlanes" Campaign/CampaignMiniatures.cpp; then out "$n"');
    expect(models).toContain('TEXT("tc.Speed.DeckPlanes")');
    expect(piece).toContain('elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has \'"watched"\' Campaign/CampaignStepPlayer.cpp; then out "$n"');
    for (const file of ['$MONTHS/deck-planes.steps.txt', '$T/pacific_run/saves/usa-1942-03-landings-on.json.gz', '$MONTHS/sui-1944-03-late-war.json.gz']) {
      expect(piece).toContain(`elif [ ! -e "${file}" ]; then out "$n"`);
      expect(existsSync(file.replace('$MONTHS', `${tools}/month_wait`).replace('$T', `${root}/Tools`)), file).toBe(true);
    }
    expect(piece).toContain('else once "$NOW$n" deckplanes "$n"; fi;;');
    expect(read('Campaign/CampaignPlayerController.cpp')).toContain('TEXT("TheaterMapSize=")');
  });

  it('reads the game\'s own lines of what is hidden and what is on the screen', () => {
    const pattern = (name: string): RegExp => new RegExp((reader.match(new RegExp(`^${name} = re\\.compile\\(r'(.*)'\\)$`, 'm')) as RegExpMatchArray)[1]);
    expect(speed).toContain('TEXT("Speed: %s set to %s, was %s (a step of the step player)")');
    expect(pattern('HIDE').exec('Speed: tc.Speed.ProbeHide set to Body+Hull, was  (a step of the step player)')?.[1]).toBe('Body+Hull');
    expect(pattern('HIDE').exec('Speed: tc.Speed.ProbeHide set to , was Body+Hull (a step of the step player)')?.[1]).toBe('');
    expect(speed).toContain('TEXT("Speed probe: tc.Speed.ProbeHide \\"%s\\" hid %d parts (%d copies);');
    expect(pattern('HID').exec('Speed probe: tc.Speed.ProbeHide "Body+Hull" hid 178 parts (0 copies); tc')?.slice(1)).toEqual(['Body+Hull', '178']);
    expect(speed).toContain('TEXT(" (%d sections, %lldk triangles%s)")');
    expect(pattern('MODEL').exec('ArmyPiece.Body 31 (36 sections, 693k triangles, still); ArmyPiece.Label 4')?.slice(1)).toEqual(['31', '36', '693']);
    expect(speed).toContain('Speed census, on screen by kind:');
  });

  it('gives back the price that was put in: what the models cost, and what the switch takes off it, the heat left out', () => {
    const out = told();
    expect(out).toContain("== THE CAMPAIGN MAP'S ARMIES AND FLEETS AT A MONTH'S END AND IN A VIEW HELD STILL, WITHOUT AND WITH tc.Speed.DeckPlanes, ms (block 1 at 0, block 2 at 1, block 3 at 1, block 4 at 0)");
    expect(out).toContain("== the pieces' models in that view: 693 thousand triangles at 0, 212 with the switch: it reached the ships");
    expect(out).toMatch(/== WHAT THE PIECES' MODELS COST IN THAT VIEW \(each block's own, the Mac's heat left out\) of the graphics chip, armies and fleets: 1\.10 ms a frame at 0, 0\.50 with the switch: SPARES 0\.60 ms/);
    expect(out).toContain('      and of the draw thread, armies and fleets: 0.00 ms a frame at 0, 0.00 with the switch: NOT TO BE TOLD (no difference, the twins overlap)');
    expect(out).toMatch(/the same view without the pieces' models \(178 parts hidden\): \d+ five seconds' lines, the graphics chip 20\.00 ms a frame for 21\.10 with them; the census counts 693k triangles/);
    // (the frame that lays the month, though this game counts no pieces in it, and the war between two blocks in no figure)
    expect(out).toContain('== month 1, the frame that lays it (with FinishMonth), game thread: 758 and 764 ms at 0, 719 and 721 with the switch: SPARES 41 ms');
    expect(out).toContain('      ShowArmies in it 334 at 0, 293 with the switch; this game times no BuildPiece, so the pieces made in it are not counted');
    expect(out).not.toContain('2900');
    expect(out).not.toContain('NO READING');
  });

  it('tells a price under the bar as it is, and claims nothing where the switch did not reach the ships or nothing was hidden', () => {
    expect(told({ cost: 0.2, less: 0.1 })).toMatch(/armies and fleets: 0\.20 ms a frame at 0, 0\.10 with the switch: SPARES 0\.10 ms/);
    const missed = told({ reached: false });
    expect(missed).toContain('== THE SWITCH DID NOT REACH THE SHIPS: 693 thousand triangles of the models in that view at 0, 693 with it. Nothing in this log prices it');
    expect(missed).toContain('1.10 ms a frame at 0, 1.10 with the switch: NOT TO BE TOLD (no difference, the twins overlap)');
    const bare = told({ hides: false });
    expect(bare).toContain('== NO PRICE OF THE PIECES: the probe hid no part in block 1, 2, 3, 4');
    expect(bare).not.toContain("WHAT THE PIECES' MODELS COST");
    expect(told({ census: false })).toContain('== NOT TO BE TOLD WHETHER THE SWITCH REACHED THE SHIPS: the census names no ArmyPiece.Body or Hull in the view held still both ways');
  });

  it('still tells the view where the months did not end, and says NO READING where the switch was never set', () => {
    const cut = told({ months: false });
    expect(cut).toContain('no month was laid in block 1, 2, 3, 4 (the months did not end, or the launch ran out of time): the view held still is read all the same');
    expect(cut).toContain('1.10 ms a frame at 0, 0.50 with the switch: SPARES 0.60 ms');
    expect(cut).not.toContain('NO READING');
    expect(told({ set: false })).toMatch(/WITHOUT AND WITH tc\.Speed\.DeckPlanes: NO READING: the log has no step that set the switch/);
  });
});
