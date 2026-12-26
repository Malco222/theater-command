// Two savings of the thread "Improve graphics while cutting waste" (25 and 26 December 2026) that only a Mac can price, and
// the pieces of night-speed.sh that fly them. tc.Speed.BladesNear (0 as it comes) keeps the thin single blades of rice, and
// of wheat and rye, only near the eye: it trades points for draws, so speed-bladesnear-cha prices the rice standing and
// riding, speed-cornnear-pro the wheat standing (it adds no draw), and speed-bladeslook-cha and speed-cornlook-pro take the
// stills at 1 and at 2. Falling rain and snow hold only the drops that show, with no switch: speed-drops-rain and
// speed-drops-snow fly without and with -TheaterLandFallWhole, the whole fall hidden in turns inside each launch.
// Held here: every piece flies by name only, and only in a game that has what it prices; the eyes keep the game's own rules;
// the readers find a saving put into made-up launches with its error, and say NO READING where the two settings were one
// picture. The game's own lines are held to the readers' once the game has them.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the readers)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const names: string[] = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
const between = (from: string, to: string): string => night.slice(night.indexOf(from), night.indexOf(to, night.indexOf(from)));
const blades = between('bladesnear() {', '\n# falling rain and snow that hold only the drops that show');
const falls = between('fallturns() {', "\n# what a look costs that the ground's own paint draws");
const rice = between('  speed-bladesnear-cha|speed-bladeslook-cha) if', '  speed-cornnear-pro|speed-cornlook-pro) if');
const corn = between('  speed-cornnear-pro|speed-cornlook-pro) if', '  speed-drops-rain|speed-drops-snow) if');
const drops = between('  speed-drops-rain|speed-drops-snow) if', '  speed-snowmud-orel|');
const eyesOf = (name: string): string => night.match(new RegExp(`${name}="([^"]+)"`))![1];

/** A made-up log: its lines carry the game's own stamp, and time goes on by `wait`. */
function log(command: string) {
  const lines: string[] = [`LogInit: Command Line: -windowed ${command}`];
  let at = Date.UTC(2026, 11, 28, 4, 30, 0);
  let n = 0;
  const two = (v: number, w = 2): string => String(v).padStart(w, '0');
  const say = (text: string): void => {
    const d = new Date(at);
    lines.push(`[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${two(d.getUTCMilliseconds(), 3)}][123]LogTheater: Display: ${text}`);
  };
  return {
    say,
    wait: (s: number): void => { at += 1000 * s; },
    window: (name: string, chip: number, game: number, draw: number): void => {
      n += 1;
      say(`Whole look timing: window ${n}, ${name}: ${(1000 / Math.max(chip, 16.67)).toFixed(1)} frames a second (game ${game.toFixed(2)} ms, draw ${draw.toFixed(2)} ms, graphics chip ${chip.toFixed(2)} ms), 200 frames timed, 0 longer than 0.1 s left out`);
    },
    text: (): string => `${lines.join('\n')}\n`,
  };
}

/** The Mac warming, and a swing of its own that falls on both settings alike. */
const own = (w: number): number => 0.01 * w + [0.04, 0.03, -0.03, -0.04, 0.01, 0.02, -0.02, -0.01][w % 8];

interface Field {
  plant: 'rice' | 'corn' | 'none';
  /** What the lean ones save the chip, and what the game thread pays under a riding eye, ms. */
  saves: number;
  pays?: number;
  /** The switch: 'silent' says nothing, 'stuck' never turns, 'refused' the engine keeps the corn's meshes, 'whole' lays nothing lean. */
  fault?: 'silent' | 'stuck' | 'refused' | 'whole';
}

function field(how: Field): string {
  const eyes = eyesOf(how.plant === 'corn' ? 'CORNNEAREYES' : 'BLADESEYES');
  const l = log(`-TheaterLandEyes=${eyes} -TheaterLandEyesEvery=24 -TheaterSet=tc.Speed.BladesNear=2 -TheaterLookTime=base|lean:tc.Speed.BladesNear=1 -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=3.5`);
  const head = 'Land battle: single blades only near the eye';
  l.say("Whole look timing: 2 settings read; they take turns once a ground battle's field is laid");
  if (how.fault !== 'silent') {
    l.say(`${head} (tc.Speed.BladesNear 2): ${how.plant === 'rice' ? 1 : 0} kinds of clutter are cards and many thin blades; a patch is ${how.plant === 'rice' ? '384 triangles whole and 74 lean; every patch held whole' : '0 triangles whole and 0 lean; nothing made here'}`);
    l.say(`${head} (tc.Speed.BladesNear 2), the corn: ${how.plant === 'corn' ? '9 unshadowed meshes; a bundle is 74 triangles whole and 34 lean; every bundle held whole' : '0 unshadowed meshes; a bundle is 0 triangles whole and 0 lean; nothing made here (no corn in this field, or its shadowed twin is off)'}`);
  }
  eyes.split(',').map((e) => e.split('/')).forEach((e, k) => {
    const riding = e.length > 9;
    l.wait(7);
    l.say(`Land battle: placed eye 0${k} from ${e[0]}.0 s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${Number(e[4]).toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    if (riding) l.say(`Land battle: placed eye 0${k} rides to ${e[9]}, ${e[10]}, ${Number(e[11]).toFixed(1)} m up`);
    for (let w = 0; w < 16; w += 1) {
      const lean = w % 2 === 1;
      const value = lean ? 1 : 2;
      if (how.fault !== 'silent' && how.fault !== 'stuck' && how.plant !== 'none' && w > 0) {
        l.say(`${head} turned from ${3 - value} to ${value} (tc.Speed.BladesNear): ${lean ? 'whole within 25 m of the eye, lean past it' : 'every patch held whole'}; the corn's unshadowed meshes given their ${lean ? 'lean' : 'whole'} mesh: ${how.plant === 'rice' ? '0 of 0' : how.fault === 'refused' ? '0 of 9' : '9 of 9'}`);
      }
      l.wait(2);
      const thin = lean && how.fault !== 'whole';
      if (how.plant === 'rice' && how.fault !== 'silent') l.say(`${head} (tc.Speed.BladesNear ${value}): ${thin ? 1700 : 5440} patches laid whole and ${thin ? 3740 : 0} lean, ${thin ? 929560 : 2088960} triangles for the 2088960 they were`);
      else if (how.plant === 'corn') l.say(`${head} (tc.Speed.BladesNear ${value}), the corn: 1900 bundles in the shadowed meshes and 9800 in the unshadowed (${lean ? 'lean' : 'whole'}), ${lean ? 473800 : 865800} triangles for the 865800 they were`);
      l.wait(4);
      l.window(lean ? 'lean' : 'base', 15 + own(w) - (lean ? how.saves : 0), 6.1 + own(w + 3) / 4 + (lean && riding ? how.pays ?? 0 : 0), 9.5 + own(w + 5) / 4);
    }
    l.say(`Land battle: placed eye 0${k} done at ${Number(e[0]) + Number(e[1])}.0 s: 4 stills`);
  });
  return l.text();
}

/** One launch under falling drops: `costs` what the fall costs the chip, `held` how many drops its meshes hold. */
function fall(whole: boolean, costs: number, held: number, parts = 3): string {
  const l = log(`-TheaterLandEyes=${eyesOf('FALLRAINEYE')} -TheaterLandFall=rain,0.45 -TheaterLookTime=base|hidden:tc.Speed.ProbeHide=WeatherFall_ -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=2${whole ? ' -TheaterLandFallWhole' : ''}`);
  l.say("Whole look timing: 2 settings read; they take turns once a ground battle's field is laid");
  l.say(`Land battle: rain at 0.45, wind 2.6, 1.2 m/s, the drops wrapped round the eye on the graphics chip (M_LandFall): near 8 m box, 4147 of 9216 drops; 29804 showing in all; the meshes hold ${held} of 66231 drops (made for a strength up to ${held < 66231 ? '0.45' : '1.00'}${whole ? ', whole' : ''})`);
  l.wait(7);
  l.say('Land battle: placed eye 00 from 20.0 s for 76 s: at 1375, 1487, 2.2 m up, looking at 1375, 1467');
  for (let w = 0; w < 48; w += 1) {
    const hidden = w % 2 === 1;
    if (hidden) l.say(`Speed probe: tc.Speed.ProbeHide "WeatherFall_" hid ${parts} parts (${parts} copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    l.wait(3);
    l.window(hidden ? 'hidden' : 'base', (whole ? 17 : 15) + own(w) - (hidden ? costs : 0), 6.1, 9.5);
  }
  l.say('Land battle: placed eye 00 done at 96.0 s: 10 stills');
  return l.text();
}

function reads(reader: string, ...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'blades-drops-'));
  const paths = logs.map((text, i) => {
    writeFileSync(join(dir, `${'ab'[i]}.log`), text);
    return join(dir, `${'ab'[i]}.log`);
  });
  const run = spawnSync('python3', ['-I', `${tools}/${reader}`, ...paths], { encoding: 'utf8' });
  expect(run.status, String(run.stderr)).toBe(0);
  return String(run.stdout);
}

describe('single blades only near the eye, and only the drops that show: what the Mac is asked', () => {
  it('flies every piece by name only, and only in a game that has what it prices', () => {
    for (const each of ['speed-bladesnear-cha', 'speed-bladeslook-cha', 'speed-cornnear-pro', 'speed-cornlook-pro', 'speed-drops-rain', 'speed-drops-snow']) {
      expect(names).not.toContain(each);
      expect(night).toMatch(new RegExp(`^# {3}${each} +\\d min +BY NAME ONLY`, 'm'));
    }
    // (every question comes before the first launch)
    for (const [piece, first, asks] of [
      [rice, 'once "$NOW$n" bladesnear', ['has "tc.Speed.BladesNear" Battle/LandBladesNear.cpp', 'has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp', 'has "placed eye %02d rides to" Battle/LandBattle.cpp', `has '"rice"' Release2Ship.cpp`, '[ ! -e "$S/$BLADESTICKET" ]']],
      [corn, 'once "$NOW$n" bladesnear', ['has "tc.Speed.BladesNear" Battle/LandBladesNear.cpp', 'grep -rqs "unshadowed meshes given their"', `has '"thickgrass"' Release2Ship.cpp`]],
      [drops, 'once "$NOW$n" fallturns', ['has "TheaterLandFallWhole" Battle/LandBattleWeather.cpp', 'has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp']],
    ] as Array<[string, string, string[]]>) {
      for (const ask of asks) {
        expect(piece).toContain(ask);
        expect(piece.indexOf(ask)).toBeLessThan(piece.indexOf(first));
      }
    }
    // (the wheat's battle is the corn pair's own: the same field, so the same standing wheat)
    expect(corn.match(/-TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17/g)).toHaveLength(2);
    expect(rice.match(/"-TheaterLandTicket=\$S\/\$BLADESTICKET" "\$BLADESROWS"/g)).toHaveLength(2);
  });

  it("places its eyes by the game's own rules", () => {
    for (const name of ['BLADESEYES', 'BLADESLOOK', 'CORNNEAREYES', 'CORNLOOK', 'FALLRAINEYE', 'FALLSNOWEYE']) {
      const eyes = eyesOf(name).split(',').map((e) => e.split('/').map(Number));
      eyes.forEach((e, k) => {
        expect(e.length === 9 || e.length === 12, name).toBe(true);
        expect(e[1]).toBeLessThanOrEqual(180);
        if (k) expect(e[0]).toBeGreaterThanOrEqual(eyes[k - 1][0] + eyes[k - 1][1] + 4);
      });
    }
    // (the rice is priced standing and riding, from the same place; the cloud's fight of that ticket ends at second 263)
    const [stand, ride] = eyesOf('BLADESEYES').split(',').map((e) => e.split('/').map(Number));
    expect([stand.length, ride.length]).toEqual([9, 12]);
    expect(ride.slice(2, 4)).toEqual(stand.slice(2, 4));
    expect(ride[0] + ride[1]).toBeLessThan(263);
    // (432 m at a tank's 16 km an hour are 96 real seconds, and a battle second lasts two of them)
    expect(ride[1]).toBe(48);
    // (the corn pair's own two eyes, held longer)
    const pair = eyesOf('CORNEYES').split(',').map((e) => e.split('/').slice(2).join('/'));
    expect(eyesOf('CORNNEAREYES').split(',').map((e) => e.split('/').slice(2).join('/'))).toEqual(pair);
  });

  it('begins at 2, turns to 1 and back in one launch; the stills are two launches of the same battle', () => {
    expect(blades).toContain('-TheaterSet=tc.Speed.BladesNear=2 "-TheaterLookTime=base|lean:tc.Speed.BladesNear=1" -TheaterLookTimeSettle=2.5');
    expect(blades).toContain('for way in lean=1 whole=2; do');
    expect(blades).toContain('"-TheaterSet=tc.Speed.BladesNear=${way#*=}"');
    expect(blades).toContain('case "$r" in *"NO READING"*) c=1;; esac');
    expect(falls).toContain('[ "$way" = whole ] && word=-TheaterLandFallWhole');
    expect(falls).toContain('"-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=WeatherFall_"');
    expect(falls).toContain('case "$r" in *"== SO the cut saves"*) ;; *)');
  });

  it("tells the rice's saving and what the game thread pays riding, each view by itself", () => {
    const told = reads('bladesnear.py', field({ plant: 'rice', saves: 0.6, pays: 0.2 }));
    const so = [...told.matchAll(/== SO, (standing|riding) \(eye 0\d\): the lean ones save ([+-][\d.]+) ms of the chip a frame, give or take ([\d.]+); the game thread ([+-][\d.]+) \([\d.]+\).*: (A [A-Z]+)/g)];
    expect(so.map((s) => [s[1], s[5]])).toEqual([['standing', 'A GAIN'], ['riding', 'A GAIN']]);
    for (const s of so) {
      expect(Math.abs(Number(s[2]) - 0.6)).toBeLessThan(0.06);
      expect(Number(s[3])).toBeLessThan(0.06);
    }
    expect(Math.abs(Number(so[1][4]) + 0.2)).toBeLessThan(0.03);
    expect(told).toContain('riding 432 m in 96 s, 4.5 m a second (16 km an hour)');
    // (the ride alone decides: a thread that pays more than the chip saves is a trade, one that pays for nothing a loss)
    expect(reads('bladesnear.py', field({ plant: 'rice', saves: 0.3, pays: 0.5 }))).toMatch(/== SO, riding .*: A TRADE: the game thread pays 0\.5\d ms/);
    expect(reads('bladesnear.py', field({ plant: 'rice', saves: 0, pays: 0.5 }))).toMatch(/== SO, riding .*: A LOSS: the game thread pays 0\.5\d ms and the chip saves nothing to be seen/);
    expect(reads('bladesnear.py', field({ plant: 'rice', saves: 0 }))).toMatch(/== SO, standing .*: A WASH/);
  });

  it("tells the wheat's saving standing, asks for no ride, and knows a mesh the engine kept", () => {
    const told = reads('bladesnear.py', field({ plant: 'corn', saves: 0.4 }));
    const so = told.match(/== SO, standing \(eyes 00 and 01 together\): the lean ones save ([+-][\d.]+) ms of the chip a frame, give or take ([\d.]+);.*: A GAIN/)!;
    expect(Math.abs(Number(so[1]) - 0.4)).toBeLessThan(0.05);
    expect(told).toContain("the corn's 9 meshes past the shadowed squares, a bundle 74 triangles whole and 34 lean");
    expect(told).toContain('9,800 past them, 0.45 of the corn\'s triangles left out with 1 (8 counts)');
    expect(told).not.toContain('riding');
    expect(told).not.toContain('NOT TOLD');
    expect(reads('bladesnear.py', field({ plant: 'corn', saves: 0.4, fault: 'refused' }))).toContain('NO READING: THE ENGINE REFUSED THE CORN\'S CHANGE OF MESH ("0 of 9"');
  });

  it('says NO READING where both settings were one picture', () => {
    for (const [how, why] of [
      [{ plant: 'none', saves: 0 }, 'NO RICE WITH SINGLE BLADES IN THIS FIELD'],
      [{ plant: 'rice', saves: 0, fault: 'silent' }, 'the game has no line "single blades only near the eye"'],
      [{ plant: 'rice', saves: 0, fault: 'stuck' }, 'THE SWITCH NEVER TURNED IN THE GAME'],
      [{ plant: 'corn', saves: 0, fault: 'stuck' }, 'THE SWITCH NEVER TURNED IN THE GAME'],
      [{ plant: 'rice', saves: 0, fault: 'whole' }, 'NO PATCH WAS EVER LAID LEAN'],
    ] as Array<[Field, string]>) {
      const told = reads('bladesnear.py', field(how));
      expect(told).toContain('NO READING');
      expect(told).toContain(why);
      expect(told).not.toContain('== SO,');
    }
  });

  it("takes the cut fall's cost from the whole fall's, never one launch's level from the other's", () => {
    // (the second launch runs 2 ms slower by the Mac's heat: none of it is in the saving)
    const told = reads('fallpair.py', fall(false, 0.15, 29871), fall(true, 0.4, 66231));
    const so = told.match(/== SO the cut saves ([+-][\d.]+) ms of the chip a frame, give or take ([\d.]+) .*: A SAVING TO BE SEEN, of the arithmetic of 145,440 points/)!;
    expect(Math.abs(Number(so[1]) - 0.25)).toBeLessThan(0.03);
    expect(Number(so[2])).toBeLessThan(0.03);
    expect(reads('fallpair.py', fall(false, 0.2, 29871), fall(true, 0.2, 66231))).toMatch(/== SO the cut saves [+-]0\.0\d .*: nothing to be seen over twice its error/);
    expect(reads('fallpair.py', fall(false, 0.2, 66231), fall(true, 0.2, 66231))).toContain('NO READING: THE CUT IS NOT AT WORK');
    expect(reads('fallpair.py', fall(false, 0.2, 29871), fall(false, 0.2, 29871))).toContain('NO READING: THE LAUNCH WITH -TheaterLandFallWhole IS NOT WHOLE');
    expect(reads('fallpair.py', fall(false, 0.2, 29871, 0), fall(true, 0.2, 66231))).toContain('NOTHING WAS HIDDEN');
    expect(reads('fallpair.py', fall(false, 0.2, 29871))).toContain('== ONE LAUNCH ALONE');
  });

  it("reads the lines the game writes, once it has them", () => {
    if (!existsSync(`${battle}/LandBladesNear.cpp`)) return; // (the graphics thread's switch, the rice and the corn, is not joined here yet)
    const game: string = ['LandBattle.cpp', 'LandBladesNear.cpp', 'LandCarpet.cpp'].map((f) => (existsSync(`${battle}/${f}`) ? readFileSync(`${battle}/${f}`, 'utf8') : '')).join('\n');
    expect(game).toContain('single blades only near the eye (tc.Speed.BladesNear %d): %d kinds of clutter are cards and many thin blades; a patch is %d triangles whole and %d lean; %s');
    expect(game).toContain('single blades only near the eye turned from %d to %d (tc.Speed.BladesNear): %s; the corn\'s unshadowed meshes given their %s mesh: %d of %d');
    expect(game).toContain('single blades only near the eye (tc.Speed.BladesNear %d): %d patches laid whole and %d lean, %d triangles for the %d they were');
    expect(game).toMatch(/\(tc\.Speed\.BladesNear %d\), the corn: %d unshadowed meshes; a bundle is %d triangles whole and %d lean; %s/);
    expect(game).toMatch(/the corn: %d bundles in the shadowed meshes and %d in the unshadowed \(%s\), %d triangles for the %d they were/);
  });
});
