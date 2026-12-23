// Snow deadens the field (release 2, on by the ship list; Brian, 28 November 2026: "in winter, gunfire and engines carry half as far, so
// ambushes get closer before they're heard"; the design director's ruling DD-0236, form 2: one fact, the snow lying on this
// field, reckoned once on the rules' side and sent). Where snow lies deep a tank moving in cover is heard at half the
// distance, by both sides alike; the header carries the snow and the share, and the 3D game's own sounds take theirs from
// the same figure. Off, every battle is as before and no word of snow is sent.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, sampleTicket, withTeams } from '../src/battle/land';
import { liveTicket, ticketSky } from '../src/battle/land/live';
import type { LandUnit } from '../src/battle/land/units';
import { CLIMATES, climateAt, monthNamed, snowLying, type SnowField } from '../src/battle/land/snow';
import type { Side } from '../src/battle/core/types';

const H = LAND.hide;
const game = (f: string): string => readFileSync(`unreal/TheaterCommand/${f}`, 'utf8');
/** The looks his game has on that its winters are reckoned by. */
const LOOKS = 'plain,america,city,climate';

/** A tank block of `side` creeping along a hedge line, an enemy foot block `gap` metres off its edge and nobody else about. */
function creep(side: Side, gap: number, lying: number | null, hiding = true): { b: LandBattle; tank: LandUnit; foe: LandUnit } {
  const ticket = withTeams(sampleTicket('plains', 1.3, { seed: 5, humanAtt: side === 'def' }));
  ticket.def.human = side === 'att';
  // (the practice ground's defence has no tanks: one of its corps is given them)
  if (!ticket[side].forces.some((f) => f.kind === 'arm')) ticket[side].forces[0].kind = 'arm';
  const b = new LandBattle(ticket);
  b.ai.att = b.ai.def = false;
  const tank = b.units.find((u) => u.side === side && u.kind === 'arm')!, foe = b.units.find((u) => u.side !== side && u.kind === 'inf' && !u.team)!;
  const x = b.field.w / 2, y = b.field.h / 2;
  expect(b.hedgesOn([{ kind: 'hedgerow', points: [[x - 400, y], [x + 400, y]] }])).toBe(true);
  tank.x = x; tank.y = y;
  foe.x = x; foe.y = y + (side === 'def' ? -1 : 1);
  for (const u of b.units) if (u !== tank && u !== foe) u.state = 'gone';
  (b as unknown as { judge: () => void }).judge = () => {};
  // (set the enemy block off by the rules' own measure of the gap between two blocks)
  for (let k = 0; k < 4000 && b.gap(foe, tank) < gap; k++) foe.y += (side === 'def' ? -1 : 1) * 0.25;
  if (hiding) b.hideOn();
  if (lying !== null) b.snowOn(lying);
  return { b, tank, foe };
}
/** Whether the tank block, on the move this moment, is found in its cover. */
function found(side: Side, gap: number, lying: number | null, speed = 3): boolean {
  const { b, tank } = creep(side, gap, lying);
  expect(tank.hid).toBe(true);
  tank.speed = speed;
  (b as unknown as { spotHidden: () => void }).spotHidden();
  return tank.hid === undefined;
}

describe('a tank moving in cover', () => {
  const far = H.heard.tracks, half = far * H.snow.heard;
  for (const side of ['att', 'def'] as Side[]) {
    it(`is heard at half the distance over deep snow, the same for either side (${side})`, () => {
      // (bare ground, thin snow, and the rule off: as today)
      for (const lying of [null, 0, H.snow.from - 0.01]) {
        expect(found(side, far - 5, lying)).toBe(true);
        expect(found(side, far + 5, lying)).toBe(false);
      }
      for (const lying of [H.snow.from, 1]) {
        expect(found(side, far - 5, lying)).toBe(false);
        expect(found(side, half + 5, lying)).toBe(false);
        expect(found(side, half - 5, lying)).toBe(true);
      }
    });
  }

  it('standing still it is heard by nobody, and seen from as near as ever, snow or none', () => {
    for (const lying of [null, 1]) {
      expect(found('def', H.sight.tracks + 5, lying, 0)).toBe(false);
      expect(found('def', H.sight.tracks - 5, lying, 0)).toBe(true);
    }
    // (half the hearing distance is still the longer of the two, so the row never makes a moving tank safer than a still one)
    expect(half).toBeGreaterThan(H.sight.tracks);
  });

  it('works only with hiding on', () => {
    const { b } = creep('def', 200, 1, false);
    expect(b.hush).toBe(1);
    b.hideOn(); b.snowOn(1);
    expect(b.hush).toBe(H.snow.heard);
    b.snowOn(0);
    expect(b.hush).toBe(1);
  });
});

describe('the snow is reckoned once and sent', () => {
  /** A battle of his own at a place, a month: the header it opens with. */
  const open = (at: [number, number], date: string, opts: Record<string, unknown>) => {
    const t = withTeams(sampleTicket('plains', 1.3, { seed: 5 }));
    t.date = date;
    return liveTicket(t, { me: 'att', setup: false, sky: { ...ticketSky(t), latLon: at }, looksOn: LOOKS, ...opts });
  };
  const Orel: [number, number] = [52.97, 36.07], Naples: [number, number] = [40.85, 14.27];

  it('off, no word of snow is sent and nothing is quieter', () => {
    const l = open(Orel, 'January 1943', {}), field = l.header().field as Record<string, unknown>;
    expect('snow' in field).toBe(false);
    expect('quiet' in field).toBe(false);
    expect(l.sim.hush).toBe(1);
  });
  it('on, a deep winter field sends its snow and the share; a summer one and a southern one send none lying and no share', () => {
    const deep = open(Orel, 'January 1943', { snowquiet: true }), field = deep.header().field as Record<string, unknown>;
    expect(field.snow).toBeGreaterThanOrEqual(H.snow.from);
    expect(field.quiet).toBe(H.snow.heard);
    expect(deep.sim.hush).toBe(H.snow.heard);
    // (told the snow it was sent, the reckoning gives it back: a recording read again is the same field)
    expect(snowLying(deep.header() as unknown as SnowField, LOOKS)).toBe(field.snow);
    for (const l of [open(Orel, 'July 1943', { snowquiet: true }), open(Naples, 'January 1944', { snowquiet: true })]) {
      const f = l.header().field as Record<string, unknown>;
      expect(f.snow).toBe(0);
      expect('quiet' in f).toBe(false);
      expect(l.sim.hush).toBe(1);
    }
  });
  it('it is the field, never the calendar: the same January has deep snow in Russia and none in the south', () => {
    const at = (latLon: [number, number], date: string): number => (open(latLon, date, { snowquiet: true }).header().field as { snow: number }).snow;
    expect(at(Orel, 'January 1943')).toBeGreaterThan(0.5);
    expect(at(Orel, 'January 1939')).toBe(at(Orel, 'January 1943'));
    expect(at(Naples, 'January 1943')).toBe(0);
  });
  it('a month is read as the 3D game reads it', () => {
    expect(monthNamed('January 1943')).toBe(1);
    expect(monthNamed('6 December 1941')).toBe(12);
    expect(monthNamed('')).toBe(7);
  });
});

describe('one copy with the 3D game', () => {
  it('the climates are Battle/WorldClimate.h row for row', () => {
    const src = game('Source/TheaterCommand/Battle/WorldClimate.h'), table = src.slice(src.indexOf('Boxes[] = {'), src.indexOf('};', src.indexOf('Boxes[] = {')));
    const rows = [...table.replace(/\/\/.*$/gm, '').matchAll(/\{\s*"(\w+)",\s*(-?[\d.]+),\s*(-?[\d.]+),\s*(-?[\d.]+),\s*(-?[\d.]+)\s*\}/g)].map((m) => [m[1], ...m.slice(2, 6).map(Number)]);
    expect(rows.length).toBeGreaterThan(100);
    expect(CLIMATES.map((r) => [...r])).toEqual(rows);
    expect(climateAt(-17, -170)).toBe('jungle');
  });
  it('the sound\'s snow is the rules\' own pair, and the engines wait for the rule', () => {
    const snow = (JSON.parse(game('Content/Data/Sound/mix.json')) as { land: { acoustics: { snow: { families: string[]; withTheRule: string[]; lyingFrom: number; carry: number } } } }).land.acoustics.snow;
    expect(snow.lyingFrom).toBe(H.snow.from);
    expect(snow.carry).toBe(H.snow.heard);
    expect(snow.withTheRule).toEqual(['engines', 'lorries']);
    for (const f of snow.withTheRule) expect(snow.families).not.toContain(f);
    expect(game('Source/TheaterCommand/Battle/LandFeed.cpp')).toContain('F.Quiet = J["quiet"].Num(1.0);');
    expect(game('Source/TheaterCommand/Battle/LandBattle.cpp')).toContain('S.Mix.LieUnderSnow(FieldPtr->SnowLying(), S.Rec.Ground.Quiet);');
  });
  it('is off unless asked, in the bridge, on the Battle rules card and in the ship list', () => {
    expect(game('Source/TheaterCommand/Battle/LandLive.cpp')).toMatch(/\{ TEXT\("snowquiet"\), TEXT\("[^"]+"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoSnowQuiet"\), false, TEXT\("TheaterLandRuleSnowQuiet"\)/);
    expect(game('Source/TheaterCommand/Battle/LandLive.cpp')).toContain('if (RuleNow(TEXT("snowquiet")))');
    expect(game('Source/TheaterCommand/Release2Ship.cpp')).toMatch(/\{ TEXT\("snowquiet"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("snowquiet"\), true, /);
    const bridge = game('Rules/land-bridge.ts');
    expect(bridge).toContain('snowquiet: opts?.snowquiet === true, looksOn: opts?.looksOn');
    expect(bridge).toContain('snowquiet: o.snowquiet === true, looksOn: o.looksOn');
  });
});
