// Whether the campaign map pays for rivers, borders, railways, works and buildings nobody can see (26 December 2026; asked
// by the thread "Continue cutting waste from the graphics"). night-speed.sh's speed-mapmesh-sea holds a view of the open
// North Sea and hides the five country-wide models in turns; mapturns.py reads the photographer's timing rounds.
// Held here: the pieces fly by name only; the models' names are the game's own; no land of the game's own chart stands in
// the sea picture, so that all it says is waste; a price put into a made-up launch comes back, a launch that hid nothing
// or was cut short is not marked. In a game with tc.Speed.MapRuns (only the stretches in the picture are sent) the same
// launch turns that switch too, and tells what it gave and what the drawing thread paid for it.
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
const fn = night.slice(night.indexOf('MAPFIVE="'), night.indexOf('\n# what the ground torn up by shells and tracks costs the chip, PASS BY PASS'));
const piece = night.slice(night.indexOf('  speed-mapmesh-sea|speed-mapmesh-ger|speed-mapmesh-top) if'), night.indexOf('  speed-tornbill-pro|speed-tornbill-nor) if'));
const FIVE = fn.match(/MAPFIVE="([^"]+)"/)![1];

/** A made-up launch: the five cost `played` ms as the map is played and `big` ms at the window's full size. */
function log(played: number, big: number, hid: number, rounds: number): string {
  const out = [`LogInit: Command Line: -TheaterWorld -TheaterLook=@360,610:0.25 -TheaterTimeRounds=8 -TheaterTime=base|hidden:x`,
    'LogTheater: Display: Speed: the machine: heat nominal (0 of 4)',
    'LogTheater: Display: Speed census, on screen by kind: CampaignMapActor.Ground 12 (12 sections, 400k triangles, still); CampaignMapActor.Rivers 1 (1 sections, 573k triangles); CampaignMapActor.Borders 1 (3 sections, 429k triangles, still)'];
  for (let r = 1; r <= rounds; ++r) {
    for (const [name, chip] of [['base', 14], ['hidden', 14 - played], ['big', 21], ['bighidden', 21 - big]] as const) {
      if (name.endsWith('hidden')) out.push(`LogTheater: Display: Speed probe: tc.Speed.ProbeHide "${FIVE}" hid ${hid} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
      out.push(`LogTheater: Display: Timing: round ${r}, ${name}: 60.0 frames a second (game 6.0 ms, draw 5.0 ms, graphics chip ${(chip + 0.1 * (r % 3)).toFixed(1)} ms), 0 of 240 frames over 33 ms`);
    }
  }
  return `${out.join('\n')}\n`;
}

/** The same launch in a game with the switch: at 1 it gives `saved` ms of the chip and costs the drawing thread `paid`. */
function runs(saved: number, paid: number, told: boolean): string {
  const word = 'LogTheater: Display: Campaign map: only what is in the picture (tc.Speed.MapRuns 1): 0.5 in a hundred of the whole-map models\' triangles were sent, 900 of 180000 a model, in 2.0 draws a model, for 0.012 ms a model on the drawing thread, over 700 times a model was drawn\n';
  const more = [1, 2, 3, 4, 5, 6].flatMap((r) => ([['runs', 14 - saved], ['bigruns', 21 - saved]] as const).map(([name, chip]) =>
    `LogTheater: Display: Timing: round ${r}, ${name}: 60.0 frames a second (game 6.0 ms, draw ${(5 + paid).toFixed(1)} ms, graphics chip ${(chip + 0.1 * (r % 3)).toFixed(1)} ms), 0 of 240 frames over 33 ms\n`));
  return log(1.2, 1.4, 6, 6) + more.join('') + (told ? word : '');
}

function flown(text: string, look = '@360,610:0.25', switched = false): { said: string; code: number | null } {
  const room = mkdtempSync(join(tmpdir(), 'mapmesh-'));
  for (const d of ['logs', 'shots', 'o', 'tool']) mkdirSync(join(room, d));
  writeFileSync(join(room, 'flown.log'), text);
  writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; TC="${room}"; T="${room}"\nclean() { sed 's/^.*Display: //'; }\nfly() { echo "WORDS $*"; cp "$D/flown.log" "$D/logs/$2.log"; }\nhas() { ${switched ? 'grep -q "$1" "' + resolve('unreal/TheaterCommand/Source/TheaterCommand') + '/$2"' : 'false'}; }\ndirname() { echo "${resolve(tools)}"; }\n${fn}\nmapmesh speed-mapmesh-sea "${look}"\n`);
  const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
  return { said: ran.stdout, code: ran.status };
}

describe('the campaign map\'s country-wide models, hidden in turns (speed-mapmesh-sea, speed-mapmesh-ger)', () => {
  it('flies by name only, and hides the five by the names the game gives them', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    for (const name of ['speed-mapmesh-sea', 'speed-mapmesh-ger', 'speed-mapmesh-top']) {
      expect(list).not.toContain(name);
      expect(night).toMatch(new RegExp(`^#   ${name} 5 min  BY NAME ONLY`, 'm'));
    }
    const map: string = readFileSync(`${campaign}/CampaignMapActor.cpp`, 'utf8');
    for (const kind of FIVE.split('+')) expect(map).toContain(`TEXT("${kind}")`);
    const words = flown('').said;
    expect(words).toContain(`"-TheaterTime=`.slice(1) + `base|hidden:tc.Speed.ProbeHide=${FIVE}|big:size=100|bighidden:size=100,tc.Speed.ProbeHide=${FIVE}`);
    expect(words).toContain('-TheaterTimeRounds=8 ');
    expect(words).not.toContain('MapRuns');
    expect(readFileSync(`${campaign}/CampaignPhotographer.cpp`, 'utf8')).toContain('Key == TEXT("size") ? FString(TEXT("r.ScreenPercentage")) : Key');
  });

  it("looks at open water: no point of the chart's shores stands in the sea picture", () => {
    const [, fx, fy, zoom] = piece.match(/"@(\d+),(\d+):([\d.]+)"/)!.map(Number);
    const pawn: string = readFileSync(`${campaign}/CampaignCameraPawn.h`, 'utf8');
    const near = Number(pawn.match(/MinDistance = ([\d.]+)f/)![1]) / 10, far = Number(pawn.match(/MaxDistance = ([\d.]+)f/)![1]) / 10; // (ten of the world's units a map unit)
    const away = near * (far / near) ** zoom, pitch = ((40 + 34 * zoom ** 0.85) * Math.PI) / 180;
    const wide = Math.tan((21 * Math.PI) / 180), tall = wide / 1.55;
    const { land } = JSON.parse(readFileSync('src/generated/campaign-map.json', 'utf8')) as { land: [number, number][][][] };
    let seen = 0, shore = 0;
    for (const ring of land.flat()) {
      ring.forEach(([x0, y0], i) => {
        const [x1, y1] = ring[(i + 1) % ring.length], steps = Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0) / 2));
        for (let k = 0; k < steps; ++k, ++shore) {
          const right = x0 + ((x1 - x0) * k) / steps - fx, ahead = fy - (y0 + ((y1 - y0) * k) / steps) + away * Math.cos(pitch);
          const deep = ahead * Math.cos(pitch) + away * Math.sin(pitch) ** 2, up = ahead * Math.sin(pitch) - away * Math.sin(pitch) * Math.cos(pitch);
          if (deep > 0 && Math.abs(right / deep) < wide && Math.abs(up / deep) < tall) ++seen;
        }
      });
    }
    expect(shore).toBeGreaterThan(5000);
    expect(seen).toBe(0);
  });

  it('tells a price put into a made-up launch, and marks no launch without one', () => {
    const dear = flown(log(1.2, 1.4, 6, 8));
    expect(dear.said).toContain('Rivers 573k triangles, Borders 429k triangles: 1002k in all');
    expect(dear.said).toMatch(/THE FIVE COST \+1\.20 ms of the chip a frame, give or take 0\.00 \(8 pairs\)/);
    expect(dear.said).toMatch(/THE FIVE COST \+1\.40 ms/);
    expect(dear.said).toContain('SO BOTH PAIRS NAME MORE THAN 0.5 ms');
    expect(dear.code).toBe(0);
    expect(flown(log(0.1, 0.2, 6, 8)).said).toContain('SO BOTH PAIRS NAME LESS THAN 0.5 ms');
    expect(flown(log(0.1, 0.9, 6, 8)).said).toContain('SO NOT TO BE TOLD FROM 0.5 ms');
    for (const none of [flown(log(0, 0, 0, 8)), flown(log(1.2, 1.4, 6, 2))]) {
      expect(none.said).toContain('NO READING');
      expect(none.said).toContain('not marked, to be flown again');
      expect(none.code).toBe(1);
    }
  });

  it('turns tc.Speed.MapRuns in the same launch where the game has it, and tells what it gave', () => {
    const { said, code } = flown(runs(0.9, 0.1, true), '@360,610:0.25', true);
    expect(said).toContain('-TheaterTimeRounds=6 -TheaterSet=tc.Speed.MapRuns=2 ');
    expect(said).toContain('|runs:tc.Speed.MapRuns=1|bigruns:size=100,tc.Speed.MapRuns=1');
    expect(said).toMatch(/THE FIVE COST \+1\.20 ms of the chip a frame, give or take 0\.00 \(6 pairs\)/);
    expect(said).toContain("sent 0.5 in a hundred of the models' triangles, in 2 draws a model, for 0.012 ms a model on the drawing thread (1 times told)");
    expect(said.match(/THE SWITCH GIVES \+0\.90 ms of the chip, give or take 0\.00, and -0\.10 of the draw thread/g)).toHaveLength(2);
    expect(code).toBe(0);
    expect(flown(runs(0, 0, false), '@360,610:0.25', true).said).toContain('NO WORD OF tc.Speed.MapRuns IN THE LOG');
    const mesh: string = readFileSync(`${campaign}/TheaterStillMesh.cpp`, 'utf8');
    expect(mesh).toContain('only what is in the picture (tc.Speed.MapRuns 1): %.1f in a hundred of the whole-map models\' triangles were sent, %.0f of %.0f a model, in %.1f draws a model, for %.3f ms a model on the drawing thread');
  });
});
