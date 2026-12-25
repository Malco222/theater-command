// What a city costs on the Mac (the Mac's speed list, pieces speed-city1-kha, speed-city0-kha, speed-city2-kha and
// speed-cityparts-kha). The land thread's row "cityfar" (ON as a repair, 25 December 2026) lets a city's buildings keep
// their windows past 240 m, where they were blank boxes, and gives them a plainest level from 700 m: by its own count a
// capital of 13,000 buildings draws 1.8 million triangles all round the eye where it drew 1.1. No city had been timed
// on the Mac. The row is laid with the field and has no live switch, so it is priced as the far crowns were where they
// had none: three launches under one placed eye, the row on, off and on again (eyetrio.py). And one launch more says
// what the city's buildings cost there at all and what their shadows cost alone, by the probe (tc.Speed.ProbeNoShade,
// tc.Speed.ProbeHide), since a building throws its shadow with whichever level the eye draws.
// Held here: the pieces' place in the list and what they need of the game; their launch words; the names they lean on
// are the game's own; the reader tells a shadows-only setting as the price of shadows and an older launch as before.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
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
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const reader = `${root}/Tools/speed_night/eyeturns.py`;
const readerText: string = readFileSync(reader, 'utf8');
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const trio = `${root}/Tools/speed_night/eyetrio.py`;
const trioText: string = readFileSync(trio, 'utf8');
const names: string[] = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
// (the capital's four fly through the same branch since 25 December: the last word of a piece's name says which city)
const piece = night.slice(night.indexOf('  speed-city1-kha|speed-city0-kha|speed-city2-kha|speed-cityparts-kha|speed-city1-war|speed-city0-war|speed-city2-war|speed-cityparts-war)'), night.indexOf('  speed-shells-nor|speed-spikes-nor|speed-shells-pro|speed-spikes-pro)'));

/** A made-up log of speed-cityparts-kha: one eye of two minutes, the three settings in turns as the game takes them
 * (the base drifting up as the Mac warms; the shadows `shade` ms and the whole city `all` ms under the base beside). */
function madeUp(shade: number, all: number, parts = 61): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 27, 5, 20, 0);
  let n = 0;
  const stamp = () => {
    const d = new Date(at);
    const two = (v: number) => String(v).padStart(2, '0');
    return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const line = (text: string) => lines.push(stamp() + text);
  const window = (name: string, chip: number, calls: number) => {
    n += 1;
    at += 4500;
    line(`Whole look timing: window ${n}, ${name}: ${(1000 / Math.max(chip, 16.67)).toFixed(1)} frames a second (game 9.10 ms, draw ${(chip - 1).toFixed(2)} ms, graphics chip ${chip.toFixed(2)} ms), 90 frames timed, 0 longer than 0.1 s left out`);
    line(`Whole look timing: sent in window ${n}, ${name}: RHI thread 5.00 ms a frame, ${calls} draw calls`);
  };
  lines.push('LogInit: Command Line: -windowed -TheaterLandTicket=/x/kharkov-city-july.json -TheaterLandSide=none -TheaterLandEyes=2/120/1500/500/80/1500/1300/2/55 -TheaterLandEyesEvery=24 -TheaterR2With=cityfar -TheaterLookTime=base|noshade:tc.Speed.ProbeNoShade=LandThing_City|hidden:tc.Speed.ProbeHide=LandThing_City -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2');
  line("Whole look timing: 3 settings read; they take turns once a ground battle's field is laid");
  line('Speed: the machine: heat moderate (2 of 4)');
  at += 1000;
  line('Land battle: placed eye 00 from 2.0 s for 120 s: at 1500, 500, 80.0 m up, looking at 1500, 1300');
  at -= 1000;
  for (let k = 0; k < 24; k += 1) {
    const name = ['noshade', 'hidden', 'base'][k % 3];
    const base = 24 + 0.04 * k;
    if (name === 'noshade') line(`Speed probe: tc.Speed.ProbeHide "" hid 0 parts (0 copies); tc.Speed.ProbeNoShade "LandThing_City" took the shadow of ${parts} parts (${4100 + k} copies)`);
    if (name === 'hidden') line(`Speed probe: tc.Speed.ProbeHide "LandThing_City" hid ${parts + 3} parts (${4300 + k} copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    window(name, name === 'noshade' ? base - shade : name === 'hidden' ? base - all : base, name === 'hidden' ? 900 : 2600);
  }
  line('Land battle: placed eye 00 done at 122.0 s: 5 stills');
  window('base', 10, 100);
  return `${lines.join('\n')}\n`;
}

function read(...logs: string[]): string {
  return readBy(reader, ...logs);
}

function readBy(which: string, ...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'cityfar-'));
  const paths = logs.map((text: string, i: number) => {
    const p = join(dir, `run-${i}.log`);
    writeFileSync(p, text);
    return p;
  });
  const run = spawnSync('python3', ['-I', which, ...paths], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout as string;
}

/** A made-up log of one launch of the trio: the hill held 75 s, "base" and "same" in turns in windows of 2.5 s, each
 * drawing `fps` frames a second; `held`: the ship list's own lines of what the launch held back. */
function launch(word: string, fps: number, held: string[]): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 27, 5, 40, 0);
  let n = 0;
  const stamp = () => {
    const d = new Date(at);
    const two = (v: number) => String(v).padStart(2, '0');
    return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const line = (text: string) => lines.push(stamp() + text);
  const window = (name: string, rate: number) => {
    n += 1;
    at += 2500;
    line(`Whole look timing: window ${n}, ${name}: ${rate.toFixed(1)} frames a second (game 7.00 ms, draw 11.00 ms, graphics chip ${(1000 / rate - 2).toFixed(2)} ms), 100 frames timed, 0 longer than 0.1 s left out`);
  };
  lines.push(`LogInit: Command Line: -windowed -TheaterLandTicket=/x/kharkov-city-july.json -TheaterLandSide=none -TheaterLandEyes=2/75/1500/500/80/1500/1300/2/55 -TheaterLandEyesEvery=24 ${word} -TheaterLookTime=base|same -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=2 -game`);
  for (const label of held) line(`Release 2 ship list: ${label} is held back for this run (-TheaterR2Off or -TheaterR2Without): nothing saved`);
  line("Whole look timing: 2 settings read; they take turns once a ground battle's field is laid");
  line('Speed: the machine: heat moderate (2 of 4)');
  at += 1000;
  line('Land battle: placed eye 00 from 2.0 s for 75 s: at 1500, 500, 80.0 m up, looking at 1500, 1300');
  at -= 1000;
  for (let k = 0; k < 28; k += 1) window(k % 2 === 0 ? 'base' : 'same', fps + (k % 4 === 0 ? 0.2 : 0));
  line('Land battle: placed eye 00 done at 77.0 s: 4 stills');
  return `${lines.join('\n')}\n`;
}

describe('what a city\'s far blocks cost with their windows (speed-city1-kha, speed-city0-kha, speed-city2-kha)', () => {
  it('stand after the far crowns of Prokhorovka, the row on, off and on again, then the city\'s parts', () => {
    const at = names.indexOf('speed-crowns-pro');
    expect(names.slice(at + 1, at + 5)).toEqual(['speed-city1-kha', 'speed-city0-kha', 'speed-city2-kha', 'speed-cityparts-kha']);
    expect(names).toHaveLength(46);
    expect(new Set(names).size).toBe(46);
    expect(night).toContain('forty-six pieces');
    expect(night).toContain('about 225 minutes in all');
    expect(night).toMatch(/^#   speed-city1-kha, speed-city0-kha, speed-city2-kha +3 min each +WHAT A CITY'S FAR BLOCKS COST WITH THEIR WINDOWS/m);
    expect(night).toMatch(/^#   speed-cityparts-kha 4 min +WHAT THE CITY'S BUILDINGS COST THERE AT ALL, AND THEIR SHADOWS ALONE/m);
    // (a measurement: it says of itself that it judges no row)
    expect(night).toContain('at most 2 frames\n#                            a second lost (this script judges no row)');
  });

  it('leave themselves out, unmarked, of a game without the row, without the ticket or without what they read', () => {
    expect(piece).toContain(`if ! has '"cityfar"' Release2Ship.cpp; then out "$n" "this game has no row cityfar yet`);
    expect(piece).toContain('elif [ ! -e "$CITYTICKET" ]; then out "$n" "no ticket at $CITYTICKET');
    expect(piece).toContain('elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n"');
    expect(piece).toContain(`if has "tc.Speed.ProbeNoShade" Campaign/TheaterSpeed.cpp && has '"CityRow2Holed"' Battle/LandCity.cpp; then once "$NOW$n" cityparts "$n"`);
    expect(piece).toContain('elif [ "$n" = "speed-city0-$cty" ]; then once "$NOW$n" citytrio "$n" -TheaterR2Without=cityfar "speed-city1-$cty" "speed-city0-$cty" "speed-city2-$cty"');
    expect(piece).toContain('else once "$NOW$n" citytrio "$n" -TheaterR2With=cityfar "speed-city1-$cty" "speed-city0-$cty" "speed-city2-$cty"; fi;;');
    // (a piece left out says so with the list's own word, and is not marked as done)
    expect(night).toContain('out() { echo "[$(date +%T)] $1: $2: left out, not marked"; }');
  });

  it('fly the land thread\'s ticket of Kharkov from its hill, three launches that differ by the row\'s word alone', () => {
    expect(night).toContain('CITYTICKET="$S/kharkov-city-july.json"; CITYEYE="2/75/1500/500/80/1500/1300/2/55"; CITYPARTSEYE="2/120/1500/500/80/1500/1300/2/55"; CITYKINDS="LandThing_City"');
    expect(night).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYEYE" -TheaterLandEyesEvery=24 "$word" "-TheaterLookTime=base|same" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=2; c=$?');
    for (const eye of ['2/75/1500/500/80/1500/1300/2/55', '2/120/1500/500/80/1500/1300/2/55']) {
      const n = eye.split('/').map(Number);
      // (<battle s>/<seconds>/<x>/<y>/<up>/<look x>/<look y>/<look up>/<lens>, as the game reads a placed eye)
      expect(n).toHaveLength(9);
      expect(n[1]).toBeGreaterThanOrEqual(60);
      expect(n[1]).toBeLessThanOrEqual(180);
      // (from a hill over the town: high, and looking some 800 m into it, past where the plain level begins and where the plainest does)
      expect(n[4]).toBeGreaterThanOrEqual(50);
      expect(Math.hypot(n[5] - n[2], n[6] - n[3])).toBeGreaterThan(700);
    }
    expect(battle.includes('placed eye %02d from %.1f s for %.0f s: at %.0f, %.0f, %.1f m up, looking at %.0f, %.0f')).toBe(true);
    // (the same reader as the far crowns' trio, once the three have flown)
    expect(night).toContain('python3 -I "$b" "$O/eyes/$one.log" "$O/eyes/$two.log" "$O/eyes/$three.log" | cut -c1-260 | head -16\n    echo "    $n: the row\'s bar is at most 2 frames a second lost');
  });

  it('say so when a launch did not have the row as asked, in the ship list\'s own words', () => {
    expect(ship).toContain('Release 2 ship list: %s is held back for this run (-TheaterR2Off or -TheaterR2Without): nothing saved');
    const held = night.match(/^CITYHELD="(.+)"$/m);
    expect(held).not.toBeNull();
    expect(held![1].endsWith(' is held back for this run')).toBe(true);
    expect(night).toContain('THE ROW cityfar WAS HELD BACK in a launch that should have it');
    expect(night).toContain('THE ROW cityfar WAS NOT HELD BACK in the launch that should be without it');
    // (what the field laid, said under each launch: the game's own line)
    expect(battle).toContain("Land battle: the ground's things: %d meshes, %d instances, made in %.2f s");
    expect(night).toContain("the ground's things: )");
  });
});

describe('the three launches read together (eyetrio.py, for a row that is not the far crowns)', () => {
  const label = 'Battle looks: city blocks with windows from the hill';

  it('gives the row\'s price against the mean of the two launches with it, and names what the middle launch held back alone', () => {
    const out = readBy(trio, launch('-TheaterR2With=cityfar', 46, []), launch('-TheaterR2Without=cityfar', 49, [label]), launch('-TheaterR2With=cityfar', 45, []));
    expect(out).toContain(`run-1.log: held back in this launch alone: ${label}`);
    expect(out).not.toContain('FAR CROWNS');
    expect(out).toMatch(/run-0\.log \(with cityfar\): 2[67] windows, +46\.\d frames a second/);
    expect(out).toMatch(/run-1\.log \(without cityfar\): 2[67] windows, +49\.\d frames a second/);
    expect(out).toMatch(/the two launches WITH the row differ by -1\.0 frames a second/);
    expect(out).toMatch(/SO WITHOUT THE ROW the Mac draws \+3\.5 frames a second/);
  });

  it('says so when the middle launch held nothing back that the others had, or was not asked to', () => {
    // (a row held back in all three, by a word every launch carries, is not the row's own)
    const all = readBy(trio, launch('-TheaterR2With=cityfar', 46, ['Battle screens: the field map']), launch('-TheaterR2Without=cityfar', 46, ['Battle screens: the field map']), launch('-TheaterR2With=cityfar', 46, ['Battle screens: the field map']));
    expect(all).toContain('run-1.log: THE SHIP LIST HELD NOTHING BACK in the launch that should be without cityfar');
    const none = readBy(trio, launch('-TheaterR2With=cityfar', 46, []), launch('-TheaterR2With=cityfar', 46, []), launch('-TheaterR2With=cityfar', 46, []));
    expect(none).toContain("run-1.log: NO -TheaterR2Without= IN THE MIDDLE LAUNCH'S WORDS");
    // (the reader's pattern is the ship list's own line)
    const found = trioText.match(/^HELD = re\.compile\(r"(.+)"\)$/m);
    expect(found).not.toBeNull();
    expect(new RegExp(found![1]).exec(`Release 2 ship list: ${label} is held back for this run (-TheaterR2Off or -TheaterR2Without): nothing saved`)?.[1]).toBe(label);
    expect(ship).toContain('Release 2 ship list: %s is held back for this run');
  });
});

describe('the same for a capital, by name only (speed-city1-war, speed-city0-war, speed-city2-war, speed-cityparts-war)', () => {
  // The land thread's counts of 25 December: Kharkov has 4,262 buildings and 189,000 triangles in its farthest ring, its
  // largest city (warsaw-capital-august.json, 13,059 buildings) over a million there, and the row cityfar is what put
  // windows and holed roofs on them. So Kharkov's trio prices the row for a middling city only.
  it('are not in the night\'s own list, and are told of in the head', () => {
    for (const name of ['speed-city1-war', 'speed-city0-war', 'speed-city2-war', 'speed-cityparts-war']) {
      expect(names).not.toContain(name);
    }
    expect(names).toHaveLength(46);
    expect(night).toMatch(/^#   speed-city1-war, speed-city0-war, speed-city2-war +3 min each +BY NAME ONLY, not in the night's own list +THE SAME TRIO FOR A CAPITAL/m);
    expect(night).toMatch(/^#   speed-cityparts-war 4 min +BY NAME ONLY +THE CAPITAL'S BUILDINGS AT ALL, AND THEIR SHADOWS ALONE/m);
  });

  it('fly the capital\'s ticket from its south-west corner, and Kharkov\'s pieces keep Kharkov\'s', () => {
    expect(piece).toContain('cty="${n##*-}"; cityset "$cty"');
    const set = night.slice(night.indexOf('cityset() { case "$1" in'), night.indexOf('CITYHELD='));
    expect(set).toContain('war) CITYTICKET="$S/warsaw-capital-august.json"; CITYEYE="2/75/100/100/80/1203/962/2/55"; CITYPARTSEYE="2/120/100/100/80/1203/962/2/55";;');
    // (every other word is Kharkov, in the very words the script begins with: one city's ticket never stays for the next)
    expect(set).toContain('*) CITYTICKET="$S/kharkov-city-july.json"; CITYEYE="2/75/1500/500/80/1500/1300/2/55"; CITYPARTSEYE="2/120/1500/500/80/1500/1300/2/55";;');
    for (const eye of ['2/75/100/100/80/1203/962/2/55', '2/120/100/100/80/1203/962/2/55']) {
      const n = eye.split('/').map(Number);
      // (<battle s>/<seconds>/<x>/<y>/<up>/<look x>/<look y>/<look up>/<lens>: the land thread's eye, 80 m up, a 55 degree lens as Kharkov's)
      expect(n).toHaveLength(9);
      expect(n.slice(2, 7)).toEqual([100, 100, 80, 1203, 962]);
      expect(n[8]).toBe(55);
    }
    // (a ticket that is not there is named in the line that leaves the piece out)
    expect(piece).toContain('land-fix/mac/tickets/$(basename "$CITYTICKET")');
  });

  it('runs: a capital\'s piece asks for the capital\'s ticket, and Kharkov\'s after it for Kharkov\'s again', () => {
    // (only the branch that chooses the city, with the script's own cityset; nothing is flown)
    const set = night.slice(night.indexOf('cityset() { case "$1" in'), night.indexOf('CITYHELD='));
    const script = `S=/kit\n${set}\nfor n in speed-city1-war speed-cityparts-war speed-city0-kha speed-cityparts-kha; do cty="\${n##*-}"; cityset "$cty"; echo "$n $CITYTICKET $CITYEYE $CITYPARTSEYE"; done\n`;
    const run = spawnSync('bash', ['-c', script], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    expect(run.stdout.trim().split('\n')).toEqual([
      'speed-city1-war /kit/warsaw-capital-august.json 2/75/100/100/80/1203/962/2/55 2/120/100/100/80/1203/962/2/55',
      'speed-cityparts-war /kit/warsaw-capital-august.json 2/75/100/100/80/1203/962/2/55 2/120/100/100/80/1203/962/2/55',
      'speed-city0-kha /kit/kharkov-city-july.json 2/75/1500/500/80/1500/1300/2/55 2/120/1500/500/80/1500/1300/2/55',
      'speed-cityparts-kha /kit/kharkov-city-july.json 2/75/1500/500/80/1500/1300/2/55 2/120/1500/500/80/1500/1300/2/55',
    ]);
  });
});

describe('what the city\'s buildings and their shadows cost inside one launch (speed-cityparts-kha)', () => {
  it('lets the city\'s parts throw no shadow, then hides them, in turns under one eye', () => {
    expect(night).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYPARTSEYE" -TheaterLandEyesEvery=24 -TheaterR2With=cityfar "-TheaterLookTime=base|noshade:tc.Speed.ProbeNoShade=$CITYKINDS|hidden:tc.Speed.ProbeHide=$CITYKINDS" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2; c=$?');
    // (the probe is the game's own, and takes a part by the start of its name)
    expect(speed).toContain('TEXT("tc.Speed.ProbeHide")');
    expect(speed).toContain('TEXT("tc.Speed.ProbeNoShade")');
    expect(speed).toContain('PartKind.StartsWith(Start, ESearchCase::CaseSensitive)');
    expect(speed).toContain('Speed probe: tc.Speed.ProbeHide \\"%s\\" hid %d parts (%d copies); tc.Speed.ProbeNoShade \\"%s\\" took the shadow of %d parts (%d copies)');
    // (a field's thing is named by its shape, which the city's kit begins with "City")
    expect(battle).toContain('FString::Printf(TEXT("LandThing_%s_%d_%d"), *LandParts::Wide(Shape.Name), Kind, Shade)');
    expect(night).toContain('THE PROBE HID NOTHING (no part\'s name begins with $CITYKINDS');
  });

  it('is read as the price of the shadows and the price of the buildings, each against the base beside it', () => {
    const out = read(madeUp(1.5, 6));
    expect(out).toContain('1 placed eyes, 25 timed windows in the whole run (settled 2.5 s, measured 2 s)');
    expect(out).toMatch(/eye 00, from 2 s of battle for 120 s \(at 1500, 500, 80\.0 m up, looking at 1500, 1300\): 23 windows whole inside it/);
    expect(out).toMatch(/SO the shadows of what tc\.Speed\.ProbeNoShade "LandThing_City" names \(61 parts at the most\) cost \+1\.[45]\d ms of the chip a frame in this view, give or take 0\.0\d \([78] pairs; \+\d\.\d frames a second without them/);
    expect(out).toMatch(/SO what tc\.Speed\.ProbeHide "LandThing_City" hides \(64 parts at the most\) costs \+6\.0\d ms of the chip a frame in this view, give or take 0\.0\d \(8 pairs; \+\d+\.\d frames a second without it/);
    // (the base warms by 0.04 ms a window in this made-up run: each setting is set against the base window beside it alone)
    // (shadows that cost nothing are told as that, not as a saving)
    const none = read(madeUp(0, 4));
    expect(none).toMatch(/SO the shadows of what tc\.Speed\.ProbeNoShade "LandThing_City" names \(61 parts at the most\) cost [+-]0\.0\d ms/);
  });

  it('reads the probe\'s own line for how many parts lost their shadow, and tells an older launch as before', () => {
    const made = "tc.Speed.ProbeNoShade \"LandThing_City\" took the shadow of 61 parts (4100 copies)";
    const found = readerText.match(/^SHADED = re\.compile\(r'(.+)'\)$/m);
    expect(found).not.toBeNull();
    expect(new RegExp(found![1]).exec(made)?.slice(1)).toEqual(['LandThing_City', '61', '4100']);
    // (a launch of two settings, base and hidden: the line it always had)
    const two = madeUp(1.5, 6).replace(/\|noshade:tc\.Speed\.ProbeNoShade=LandThing_City/, '').split('\n').filter((l: string) => !l.includes(', noshade:') && !l.includes('ProbeNoShade "LandThing_City"')).join('\n');
    const out = read(two);
    expect(out).not.toContain('the shadows of what');
    expect(out).toMatch(/SO what tc\.Speed\.ProbeHide "LandThing_City" hides \(64 parts at the most\) costs \+(5\.9|6\.0)\d ms/);
  });
});
