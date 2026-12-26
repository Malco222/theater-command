// tc.Speed.NewsCores (the 3D game's land battles): a live battle's news, up to half a battle second of every man and
// vehicle in a piece, read by its three readers at once (the recording and the men on workers, the vehicles on the game
// thread), the vehicles worked out and posed over the cores, and the men's places for the camera likewise. The switch ships OFF until the Mac has timed it; held
// here: off by default, the old way whole behind it, and what must stay on the game thread or in its order. That every man,
// vehicle and event comes out the same to the bit is Tools/land_news's to say, not this test's.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const read = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const land = read('Battle/LandBattle.cpp');
const live = read('Battle/LandBattleLive.cpp');
const kit = read('Battle/LandKit.cpp');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string, close = '\n}\n'): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf(close, a));
};
const pump = body(live, 'void ALandBattle::PumpLive()');
const shared = pump.slice(pump.indexOf('if (bNewsCores)'), pump.indexOf('else if (!LandFeed::AppendDelta('));

describe('a live land battle\'s news shared over the cores', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarNewsCores\(\s*TEXT\("tc\.Speed\.NewsCores"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('tc.Speed.NewsCores');
  });

  it('keeps the old way whole behind it: recording, play, men and vehicles one after another', () => {
    const order = ['else if (!LandFeed::AppendDelta(Delta, S.Rec, G, Error, bLivePlain))', 'S.Play.Extend(G);', 'bMenGrown = S.Men->Extend(Delta, MenWhy);', 'bArmourGrown = S.Armour->Extend(Delta, ArmourWhy);'];
    let at = pump.indexOf(order[0]);
    expect(at).toBeGreaterThan(-1);
    for (const next of order.slice(1)) {
      const found = pump.indexOf(next, at);
      expect(found, next).toBeGreaterThan(at);
      at = found;
    }
    expect(pump.match(/if \(S\.(Men|Armour) && !bNewsCores\)/g)).toHaveLength(2);
  });

  it('leaves the vehicles\' own reader to the game thread, where a new one\'s model and skin are made', () => {
    const tasks = shared.split('UE::Tasks::Launch(').slice(1);
    expect(tasks).toHaveLength(2);
    for (const task of tasks) expect(task.slice(0, task.indexOf('ETaskPriority'))).not.toContain('Armour');
    expect(shared).toContain('bArmourGrown = S.Armour->Extend(Delta, ArmourWhy);');
  });

  it('waits for both workers before anything else of the piece is done, a refused piece too', () => {
    const waits = ['Recording.Wait();', 'Men.Wait();', 'if (!bRead)', 'continue;'].map((s) => shared.indexOf(s));
    expect(waits[0]).toBeGreaterThan(-1);
    expect([...waits].sort((a, b) => a - b)).toEqual(waits);
    // (no way out of the shared part before the waits: the workers hold the piece by reference)
    expect(shared.slice(0, waits[1])).not.toMatch(/\breturn;|\bcontinue;|\bbreak;/);
    expect(shared).toContain('++LiveUnread;');
  });

  it('gives each reader words of its own for what went wrong', () => {
    expect(shared).toContain('LandFeed::AppendDelta(Delta, S.Rec, G, Error, bPlain)');
    expect(shared).toContain('S.Men->Extend(Delta, MenWhy)');
    expect(shared).toContain('S.Armour->Extend(Delta, ArmourWhy)');
  });

  it('reads the men placed again before the clock runs the old way: the vehicles are looked at before they go', () => {
    expect(pump).toMatch(/const bool bNewsCores = TheaterSpeed::NewsCores\(\) && S\.Men && S\.Armour && !PlacedAgain\(Delta\);/);
    // (the game reads "reset" off a piece's head: the rules must go on writing it before the men)
    const rules = readFileSync('src/battle/land/live.ts', 'utf8');
    const delta = rules.slice(rules.indexOf('const d: LiveDelta = {'));
    expect(delta.indexOf('{ reset: true as const }')).toBeGreaterThan(-1);
    expect(delta.indexOf('{ reset: true as const }')).toBeLessThan(delta.indexOf('...this.keeper.drain()'));
  });

  it('may be turned while a battle stands: asked each frame, before the pieces are read', () => {
    const tick = body(land, 'void ALandBattle::Tick(float DeltaSeconds)');
    const run = tick.indexOf('S.Armour->SetRun(TheaterSpeed::NewsCores() ?');
    expect(run).toBeGreaterThan(-1);
    expect(run).toBeLessThan(tick.indexOf('PumpLive();'));
    expect(run).toBeLessThan(tick.indexOf('S.Armour->Update('));
  });

  it('works out where the men stand for the camera over the cores, and lists them in their own order', () => {
    const movers = land.slice(land.indexOf('static void PlaceMovers('), land.indexOf('ALandBattle::ALandBattle()'));
    const cores = movers.slice(movers.indexOf('if (TheaterSpeed::NewsCores()'), movers.indexOf('if (S.Armour)'));
    // (the list of known soldier files may only grow before the workers read it; the camera's list is the game thread's)
    const warm = cores.indexOf('SightBonesOf(S, Sol);');
    const work = cores.indexOf('ParallelFor(');
    const done = cores.indexOf('});', work);
    expect(warm).toBeGreaterThan(-1);
    expect(warm).toBeLessThan(work);
    expect(cores.slice(work, done)).not.toContain('S.Sight.Add');
    expect(cores.indexOf('S.Sight.Add(Him.second);')).toBeGreaterThan(done);
    // (and the old way beside it, by the same working out)
    expect(cores).toMatch(/LandSight::Man M;\s*if \(Placed\(Man, M\)\)\s*\{\s*S\.Sight\.Add\(M\);/);
  });

  it('makes a cut\'s squares of grass over the cores, and lays them on the game thread nearest first', () => {
    const clutter = body(land, 'void ALandBattle::LayClutter(');
    const hands = clutter.slice(clutter.indexOf('Carpet->Share = nullptr;'), clutter.indexOf('Carpet->Update('));
    expect(hands).toMatch(/if \(TheaterSpeed::NewsCores\(\)\)\s*\{\s*Carpet->Share = /);
    expect(hands).toContain('LAND_SCOPE(ClutterMade);');
    // (the workers only fill squares of their own: what the squares hold together changes before them and after them)
    const carpet = read('Battle/LandCarpet.h');
    const make = body(carpet, 'const auto MakeOne = ', '};');
    expect(make).toContain('G.Clutter(');
    expect(make).toContain('Sq.Things);');
    expect(make).not.toMatch(/Held|Lay\(|Out/);
    const update = carpet.slice(carpet.indexOf('const auto MakeOne = '));
    expect(update.indexOf('Share(Makes, MakeOne);')).toBeGreaterThan(-1);
    expect(update.indexOf('Share(Makes, MakeOne);')).toBeLessThan(update.indexOf('for (Square* const Ready : Making)'));
  });

  it('makes new vehicles one at a time and joins the vehicles\' events in their own order', () => {
    const extend = body(kit, 'bool Battle::Extend(', '\n\t}\n');
    expect(extend).toContain('Due');
    expect(body(kit, 'void Battle::Update(', '\n\t}\n')).toContain('RunOut');
  });
});
