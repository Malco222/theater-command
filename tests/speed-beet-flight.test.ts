// What a field of beet costs the Mac (26 December 2026; asked by the thread "Continue cutting waste from the graphics").
// The land thread's row beetrows stands beet plant by plant in its rows: a metre of row is 471 triangles with no simpler
// form until it stops at 46 m, 4.6 million of them round an eye in the middle of a field, the heaviest clutter counted.
// The row goes off if it costs more than 2 frames a second. night-speed.sh's speed-beet-nor and speed-beet-vin hide the
// beet in turns inside one launch under two placed eyes in the thickest of it, and eyeturns.py reads the price.
// Held here: the pieces fly by name only and only in a game with the row and the probe; what is hidden is the beet and
// nothing else; the two eyes stand over one spot; a launch that found no beet is not marked as flown.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs its function)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join, resolve } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('BEETNOR="'), night.indexOf('\n# the saved war read while the opening screen is looked at (26 Dec;'));
const piece = night.slice(night.indexOf('  speed-beet-nor|speed-beet-vin) if'), night.indexOf('  speed-continueahead) if'));
const eyes = (name: string): number[][] => fn.match(new RegExp(`${name}="([^"]+)"`))![1].split(',').map((e) => e.split('/').map(Number));

/** A made-up launch in the game's own words: the beet costs `ms` of the chip, or the probe finds none. */
function log(ms: number, parts: number): string {
  let at = Date.UTC(2026, 11, 28, 4, 30, 0), n = 0;
  const out = ['LogInit: Command Line: -TheaterR2With=beetrows -TheaterLookTime=base|hidden:tc.Speed.ProbeHide=LandThing_Beet -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1.5'];
  const say = (text: string, wait = 0): void => {
    at += wait;
    out.push(`[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]LogTheater: Display: ${text}`);
  };
  for (const [k, e] of eyes('BEETNOR').entries()) {
    say(`Land battle: placed eye 0${k} from ${e[0].toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4].toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`, 4000);
    for (let i = 0; i < 30; ++i) {
      const hidden = i % 2 === 1;
      if (hidden) say(`Speed probe: tc.Speed.ProbeHide "LandThing_Beet" hid ${parts} parts (${parts * 700} copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
      const chip = 19 + 0.05 * (i % 3) - (hidden && parts > 0 ? ms : 0);
      say(`Whole look timing: window ${++n}, ${hidden ? 'hidden' : 'base'}: ${(1000 / chip).toFixed(1)} frames a second (game 7.00 ms, draw 9.00 ms, graphics chip ${chip.toFixed(2)} ms), 80 frames timed, 0 longer than 0.1 s left out`, 2500);
    }
    say(`Land battle: placed eye 0${k} done at ${(e[0] + e[1]).toFixed(1)} s: 4 stills`, 500);
  }
  return `${out.join('\n')}\n`;
}

describe('what a field of beet costs, hidden in turns (speed-beet-nor, speed-beet-vin)', () => {
  it('flies by name only, and only in a game that has the row, the probe and the thinned stills', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    for (const name of ['speed-beet-nor', 'speed-beet-vin']) {
      expect(list).not.toContain(name);
      expect(night).toMatch(new RegExp(`^#   ${name}    4 min  BY NAME ONLY`, 'm'));
    }
    expect(piece).toContain(`if ! has '"beetrows"' Release2Ship.cpp; then out "$n"`);
    expect(piece).toContain('! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp');
    expect(piece).toContain('beetturns "$n" "$BEETNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11');
    expect(piece).toContain('beetturns "$n" "$BEETVIN" "-TheaterLandTicket=$TICKET"');
    expect(fn.match(/ProbeHide=[^"|]+/g)).toEqual(['ProbeHide=LandThing_Beet']);
  });

  it("hides the beet by the name the game gives it, under eyes no farther off than it is drawn", () => {
    expect(readFileSync(`${battle}/LandBattle.cpp`, 'utf8')).toContain('TEXT("LandThing_%s_%d_%d")');
    const field: string = readFileSync(`${battle}/LandField.cpp`, 'utf8');
    if (field.includes('beetrows')) expect(field).toMatch(/Names\[\] = \{[^}]*"Beet"/);
    for (const name of ['BEETNOR', 'BEETVIN']) {
      const [low, high] = eyes(name);
      // (one spot, a man's eye and the film camera's; the second begins after the first has ended)
      expect([high[2], high[3]]).toEqual([low[2], low[3]]);
      expect(low[4]).toBeLessThan(2);
      expect(high[4]).toBeLessThan(10);
      expect(high[0]).toBeGreaterThanOrEqual(low[0] + low[1]);
      for (const e of [low, high]) {
        expect(e).toHaveLength(9);
        expect(Math.hypot(e[5] - e[2], e[6] - e[3])).toBeLessThan(46);
        expect(e[2] > 46 && e[2] < 2954 && e[3] > 46 && e[3] < 1954).toBe(true);
      }
    }
  });

  it('tells a price put into a made-up launch, and does not mark a launch that found no beet', () => {
    const flown = (text: string): { said: string; code: number | null } => {
      const room = mkdtempSync(join(tmpdir(), 'beet-'));
      for (const d of ['logs', 'shots', 'o', 'tool']) mkdirSync(join(room, d));
      writeFileSync(join(room, 'flown.log'), text);
      writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; TC="${room}"\nclean() { sed 's/^.*Display: //'; }\nfly() { cp "$D/flown.log" "$D/logs/$2.log"; }\ndirname() { echo "${resolve(tools)}"; }\n${fn}\nbeetturns speed-beet-nor "$BEETNOR" -TheaterLandLive=normandy-1944\n`);
      const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
      return { said: ran.stdout, code: ran.status };
    };
    const dear = flown(log(1.4, 14));
    expect(dear.said).toContain('hid 14 parts');
    expect(dear.said.match(/SO what tc\.Speed\.ProbeHide "LandThing_Beet" hides \(14 parts at the most\) costs \+1\.4\d? ms/g)).toHaveLength(2);
    expect(dear.said).toContain('The bar of 2 frames a second is about 1.3 ms a frame where the game runs at 40');
    expect(dear.code).toBe(0);
    const none = flown(log(0, 0));
    expect(none.said).toContain('no price of the beet from this launch');
    expect(none.code).toBe(1);
  });

  it('turns to the far beet (tc.Speed.LeavesNear, the graphics thread) only in a game that has it, begun with 2 so that both forms are made', () => {
    const words = (has: boolean): string => {
      const room = mkdtempSync(join(tmpdir(), 'beet-')), game = join(room, 'p/Source/TheaterCommand/Battle');
      mkdirSync(game, { recursive: true });
      if (has) writeFileSync(join(game, 'LandLeavesNear.cpp'), '');
      writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; P="${room}/p"\nfly() { echo "$*"; return 1; }\n${fn}\nbeetturns speed-beet-nor "$BEETNOR" -TheaterLandLive=normandy-1944\n`);
      return spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' }).stdout;
    };
    const today = words(false), then = words(true);
    expect(today).toContain('-TheaterLandEyes=4/76/');
    expect(today).toContain(',84/76/');
    expect(today).not.toContain('LeavesNear');
    // (one launch prices the beet and its far leaf: each eye half as long again, the second still after the first)
    expect(then).toContain('-TheaterLandEyes=4/112/');
    expect(then).toContain(',120/112/');
    expect(then).toContain('-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=LandThing_Beet|lean:tc.Speed.LeavesNear=1 -TheaterLookTimeSettle=2');
    expect(then).toContain('-TheaterSet=tc.Speed.LeavesNear=2');
  });
});
