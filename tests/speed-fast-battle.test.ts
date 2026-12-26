// A land battle too big for the speed it is watched at (26 December 2026). The land battle testers reckoned that at x4 the
// biggest campaign battles may stand still again and again; the Mac's logs of 22 December bear it out (Tula, 28 units: the
// rules 250 to 300 ms over each half battle second, where 250 are there). Two cures, both 0 as the game comes:
// tc.Speed.EasePace (the clock slows evenly while what is decided runs short) and tc.Speed.WideStride (the drawn men are
// moved on every other step of the rules while they are short of time). The sums are held in Battle/LandLivePace.h and
// tried by Tools/land_live/pace.sh, with the real rules beside them. Held here: how the game uses them, that neither
// touches x1, that the rules at the plain stride say to the letter what they said and at the wide one fight the same
// fight; and the Mac's flight, speed-fastbattle, with its reader.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';
import { LiveKeeper, livePiece, type LiveDelta } from '../src/battle/land/live';

const game = 'unreal/TheaterCommand';
const read = (file: string): string => readFileSync(`${game}/${file}`, 'utf8');
const night = read('Tools/speed_night/night-speed.sh');

describe('the drawn men moved on every other step (Drill.wide)', () => {
  const SECONDS = 24;
  const fight = (stride: ((t: number) => number) | null) => {
    const L = livePiece('normandy-1944', 1, { me: 'att', setup: false });
    const deltas: LiveDelta[] = [L.tick(0)];
    for (let t = 0; t < SECONDS; t += 0.5) deltas.push(stride ? L.to(t + 0.5, 50, stride(t)) : L.to(t + 0.5, 50));
    const views = deltas.flatMap((d) => d.views as { t: number; units: unknown[] }[]);
    return { all: JSON.stringify(deltas), fight: JSON.stringify([views.map((v) => v.units), deltas.flatMap((d) => (d.events as { what: string }[]).filter((e) => e.what !== 'shell'))]), views, men: LiveKeeper.assemble(deltas) };
  };
  const plain = fight(null), wide = fight(() => 2);

  it('is what it was where nobody asks for it, and the same fight where it is asked for', () => {
    expect(fight(() => 1).all).toBe(plain.all);
    expect(wide.fight).toBe(plain.fight);
    expect(wide.all).not.toBe(plain.all);
    expect(wide.men.length).toBe(plain.men.length);
  });

  it('is the same fight with a quiet stretch fought unseen in the middle of it (row quickpass), and the men stand again', () => {
    const L = livePiece('normandy-1944', 1, { me: 'att', setup: false });
    const deltas: LiveDelta[] = [L.tick(0)];
    for (let t = 0; t < 8; t += 0.5) deltas.push(L.to(t + 0.5, 50, 2));
    deltas.push(L.pass(16.3));
    for (let t = 16.3; t < SECONDS - 0.01; t += 0.5) deltas.push(L.to(Math.min(SECONDS, t + 0.5), 50, 2));
    const views = deltas.flatMap((d) => d.views as { t: number; units: unknown[] }[]);
    const last = (all: { t: number; units: unknown[] }[]): string => JSON.stringify(all.filter((v) => v.t <= SECONDS - 1).at(-1)!.units);
    expect(last(views)).toBe(last(plain.views));
    // (after it the men are looked at again at the wide stride's steps, and none of them stays where he stood before it)
    const late = deltas.slice(-10).flatMap((d) => d.men as unknown[]);
    expect(late.length).toBeGreaterThan(200);
  });

  it('looks at the men at even steps only, and keeps a view for every battle second', () => {
    const times = wide.men.flatMap((m) => m.at.map((p) => Math.round(p[0] * 10)));
    expect(times.length).toBeGreaterThan(1000);
    expect(times.every((t) => t % 2 === 0)).toBe(true);
    expect(wide.views.map((v) => v.t)).toEqual(plain.views.map((v) => v.t));
  });
});

describe('the game on a battle too big for its speed', () => {
  const live = read('Source/TheaterCommand/Battle/LandBattleLive.cpp');
  const thread = read('Source/TheaterCommand/Battle/LandLive.cpp');
  const speed = read('Source/TheaterCommand/Campaign/TheaterSpeed.cpp');

  it('ships both cures off, and neither ever touches x1', () => {
    expect(speed).toContain('TEXT("tc.Speed.EasePace"), 0,');
    expect(speed).toContain('TEXT("tc.Speed.WideStride"), 0,');
    expect(live).toContain('if (TheaterSpeed::EasePace() && S.SpeedNow > 1.0 && S.Rec.After != 1 && !S.Rec.bSetup && !S.Pass.IsOn())');
    expect(live).toContain('Live->Room(Wide != 0 && S.SpeedNow > 1.0 ? 1000.0 * S.Life / S.SpeedNow : 0.0, Wide == 2);');
  });

  it('eases before the hard stop at the end of what is decided, which stays', () => {
    const clock = live.slice(live.indexOf('double ALandBattle::LiveClock('));
    const ease = clock.indexOf('To = From + LiveEase.Give(Cap - From, Asked, Real);'), stop = clock.indexOf('if (To > Cap + 1e-9)');
    expect(ease).toBeGreaterThan(0);
    expect(stop).toBeGreaterThan(ease);
  });

  it('asks the rules for the wide stride only by the thread\'s own reckoning, in the words TC.landTo takes', () => {
    expect(thread).toContain('const int32 Steps = Stride.Next(RoomT.load(), bWideAlways.load());');
    expect(thread).toContain('Steps > 1 ? FString::Printf(TEXT("[%.3f,50,%d]"), To, Steps) : FString::Printf(TEXT("[%.3f,50]"), To)');
    expect(read('Rules/land-bridge.ts')).toContain('landTo(t: number, maxSteps?: number, stride?: number) {');
    // (the bundle the game plays knows it too)
    expect(read('Content/Rules/land-rules.js')).toContain('wide(stride)');
  });
});

type How = { ms: number; rows?: number; ease?: boolean; wide?: boolean; x?: number };

/** A made-up launch in the game's own words: a stretch of the clock every ten seconds, the rules taking ms over a battle second. */
function flown(how: How): string {
  let at = Date.UTC(2026, 11, 29, 4, 30, 0), battle = 0;
  const x = how.x ?? 4, out: string[] = [];
  const say = (text: string) => out.push(`[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][12]LogTheater: Display: ${text}`);
  const game_ = read('Source/TheaterCommand/Battle/LandBattle.cpp').match(/TEXT\("(Land battle \(live\): the clock was asked for [^"]+)"\)/)![1];
  say('Speed: the machine: heat light (1 of 4)');
  for (let i = 0; i < (how.rows ?? 10); i++) {
    at += 10_000;
    const ms = how.ms * (how.wide ? 0.65 : 1), pace = Math.min(x / 2, 1000 / ms), short = pace < x / 2 - 1e-9, stands = short && !how.ease ? 28 : 0;
    battle += pace * 10;
    say(`Land battle (live): a frame's general's view 0.40 ms, his screen 0.50 ms; the rules' last step ${Math.round(ms / 2)} ms, the slowest ${Math.round(ms / 2) + 60} ms, fought to ${(battle + 3).toFixed(1)} s, ${short ? '2.1' : '10.0'} s ahead of the picture`);
    const words = [(5 * x).toFixed(2), (pace * 10).toFixed(2), stands, stands * 90, stands ? 140 : 0, Math.round(ms), how.wide ? 2 : 1, x.toFixed(1), how.ease ? 1 : 0, how.wide ? 1 : 0];
    say(game_.replace(/%[.\d]*[fd]/g, () => String(words.shift())));
    expect(words).toHaveLength(0);
  }
  return out.join('\n') + '\n';
}

function told(...flights: (How | null)[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'fast-'));
  const files = flights.map((how, i) => { const f = join(dir, `speed-fastbattle-${i + 1}.log`); if (how) writeFileSync(f, flown(how)); return f; });
  const r = spawnSync('python3', ['-I', `${game}/Tools/speed_night/fastbattle.py`, ...files], { encoding: 'utf8' });
  expect(r.stderr).toBe('');
  return r.stdout;
}

describe('the Mac flight speed-fastbattle', () => {
  it('flies by name only, in a game that has both switches and the rules that know the stride', () => {
    expect(night.match(/^\[ \$# -gt 0 \] \|\| set -- .*$/m)![0]).not.toContain('speed-fastbattle');
    expect(night).toContain('#   speed-fastbattle 4 to 12 min  BY NAME ONLY');
    const piece = night.slice(night.indexOf('  speed-fastbattle) '), night.indexOf('  *) echo "[$(date +%T)] $n: NO SUCH PIECE"'));
    expect(piece).toContain('has "tc.Speed.EasePace" Campaign/TheaterSpeed.cpp');
    expect(piece).toContain('has "tc.Speed.WideStride" Campaign/TheaterSpeed.cpp');
    expect(piece).toContain('grep -q "wide(stride)" "$P/Content/Rules/land-rules.js"');
  });

  it('fights the biggest field at x4 up to its last seconds: the way to a placed eye', () => {
    const [at, secs, x, y] = night.match(/^FASTEYES="([^"]+)"/m)![1].split('/').map(Number);
    const look = JSON.parse(read('Tools/speed_night/fast_battle/bryansk-1941-10.json'));
    const L = JSON.stringify(look.ticket);
    expect(look.ticket.title).toBe('The Battle of Bryansk');
    expect(L.length).toBeGreaterThan(10_000);
    // (the game quits after the last eye; the fight was over at second 210 in the cloud)
    expect(at + secs).toBeLessThan(205);
    expect(at).toBeGreaterThan(150);
    expect([x, y]).toEqual([1500, 300]);
    expect(read('Source/TheaterCommand/Battle/LandBattle.cpp')).toContain('const double Pace = Next > S.Battle + 6.0 ? 4.0 : 1.0;');
  });

  it('says when the Mac keeps up, and then nothing more is flown', () => {
    expect(told({ ms: 300 })).toContain('THE MAC KEEPS UP');
    expect(night).toContain('*"KEEPS UP"*) echo "$said"; return $c;;');
  });

  it('says what each cure gave where it does not', () => {
    const said = told({ ms: 650 }, { ms: 650, ease: true, wide: true }, { ms: 650, ease: true });
    expect(said).toContain('the battle FALLS BEHIND and jerks');
    expect(said).toContain('it kept x3.08 (77 % of the speed)');
    expect(said).toMatch(/both cures .*x4\.00[^\n]*\n +SMOOTH; THE SPEED IS KEPT, x4\.00 for x3\.08/);
    expect(said).toMatch(/eased alone .*\n +SMOOTH; the same pace, x3\.08 for x3\.08/);
  });

  it('gives no reading of a launch that is missing, too short, at x1 or with the wrong switches', () => {
    expect(told(null)).toContain('NO READING: speed-fastbattle-1 is not there');
    expect(told({ ms: 650, rows: 3 })).toContain('NO READING');
    expect(told({ ms: 650, x: 1 })).toContain('NO READING');
    expect(told({ ms: 650, ease: true })).toContain('NO READING');
    expect(told({ ms: 650 }, { ms: 650 }, null)).toMatch(/NO READING: its switches stood at ease 0, stride 0[^]*eased alone +NO READING: not flown/);
  });
});
