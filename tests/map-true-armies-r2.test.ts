// The campaign map's armies in the field (release 2, tc.Map.TrueArmies; Brian, 24 December 2026, of all the game's
// graphics: "Make it look great"). An army is what it is made of, tanks, lorries, guns, horsemen and men on trodden ground
// round their flag, and no longer five bronze giants on a painted disc. Where each of them stands, that nobody stands in
// the sea, a river or a town, that they march, and that nothing at all changes with the switch off is proved with the
// game's own code by Tools/true_armies/run.sh. Here: that it waits for his pick, that what was there is only passed over
// and not taken out, and that the Mac's steps and notes ask for things that are there.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8') as string;
const campaign = (name: string): string => at('Source', 'TheaterCommand', 'Campaign', name);
const piece = campaign('ArmyPiece.cpp');
const field = campaign('CampaignTrueArmies.cpp');
/** A function's text, from its first line to the brace that ends it. */
const body = (source: string, heading: string): string => {
  const from = source.indexOf(heading);
  expect(from, heading).toBeGreaterThan(0);
  return source.slice(from, source.indexOf('\n}\n', from));
};

describe('the switch', () => {
  it('is off in the game by itself and on by his pick on the ship list, which names it', () => {
    expect(field).toMatch(/TEXT\("tc\.Map\.TrueArmies"\), 0,/);
    expect(at('Source', 'TheaterCommand', 'Release2Ship.cpp')).toMatch(/\{ TEXT\("truearmies"\), EKind::Variable, TEXT\("Map: armies in the field"\), TEXT\("(?:[^"\\]|\\.)+"\), TEXT\("tc\.Map\.TrueArmies"\), true, /);
  });

  it('can be tried for one launch without either', () => {
    const asked = body(field, 'bool AArmyPiece::InTheField()');
    expect(asked).toContain('TEXT("TheaterTrueArmies=")');
    expect(asked).toContain('TEXT("TheaterTrueArmies")');
  });

  it('leaves an army he only glimpses the flag it always was', () => {
    expect(campaign('ArmyPiece.h')).toContain('return What == 0 && !bGlimpsed && InTheField();');
  });
});

describe('the piece', () => {
  it('still has its ring, its disc and its stack with the switch off', () => {
    const rebuild = body(piece, 'void AArmyPiece::Rebuild(');
    expect(rebuild).toMatch(/const bool bField = StandsInField\(\);\s*if \(!bField\)\s*\{\s*SelectionRing = AddPart\(/);
  });

  it('is taken hold of by any of its troops, and with the switch off by its disc as before', () => {
    expect(body(piece, 'bool AArmyPiece::HitByRay(')).toContain('StandsInField() ? TroopsRoom() : BaseRadius)');
    expect(body(field, 'double AArmyPiece::TroopsRoom()')).toContain('FMath::Max(BaseRadius,');
  });
});

describe('what the Mac is asked to do', () => {
  const steps = at('Tools', 'map_feel', 'truearmies.steps.txt');
  const notes = at('Tools', 'map_feel', 'NOTES-truearmies.md');
  const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
  const regions = (JSON.parse(readFileSync('src/generated/campaign-map.json', 'utf8') as string) as { regions: { name: string; nb: number[] }[] }).regions;
  const place = (name: string): { name: string; nb: number[] } => regions.find((r) => r.name === name)!;

  it('numbers every step above it', () => {
    expect(orders).toHaveLength(18);
    for (let i = 4; i <= 18; i++) if (i !== 13 && i !== 14) expect(steps).toMatch(new RegExp(`^# 0*${i}(-\\d+)?: `, 'm'));
  });

  it('looks only at places on the map, and presses twice to end a month in which armies wait', () => {
    for (const order of orders.filter((l) => /^(look-at|pan-zoom)\t/.test(l))) {
      const [, name, height] = order.match(/^[\w-]+\t(.+) (near|middle|far)$/)!;
      expect([name, !!place(name), height !== '']).toEqual([name, true, true]);
    }
    const first = orders.indexOf('end-month');
    expect(orders[first + 1]).toBe('end-month');
  });

  it('picks a corps that stands where the notes say Germany\'s strongest army is', () => {
    const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
    const door = TC.starts() as { level: string; depth: string };
    TC.start({ human: 'GER', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth });
    const view = TC.view() as { regions: { id: number; name: string }[]; corps: { nat: string; name: string; kind: string; reg: number; men: number }[] };
    const named = orders.find((l) => l.startsWith('select-unit'))!.split('\t')[1];
    const men = new Map<number, number>();
    for (const c of view.corps) if (c.nat === 'GER') men.set(c.reg, (men.get(c.reg) ?? 0) + c.men);
    const most = [...men].sort((a, b) => b[1] - a[1])[0];
    const corps = view.corps.find((c) => c.nat === 'GER' && c.name === named)!;
    expect(corps.kind).toBe('arm');
    expect(corps.reg).toBe(most[0]);
    expect(Math.round(most[1] / 1000)).toBe(150);
    expect(view.corps.filter((c) => c.nat === 'GER' && c.reg === corps.reg)).toHaveLength(4);
  });

  it('films a march between two provinces that touch', () => {
    const [, from, to] = notes.match(/-TheaterLook=@[\d.,]+:[\d.]+:0:0:0:([^:]+):-:([^"]+)"/)!;
    expect(place(from).nb.map((i) => regions[i].name)).toContain(to);
  });

  it('names its own steps, the words it is flown with and the proof', () => {
    for (const said of ['`truearmies.steps.txt`', '`-TheaterTrueArmies`', '`-TheaterTrueArmies=0`', 'Tools/true_armies/run.sh']) expect(notes).toContain(said);
    expect(notes).toContain('standing in the field, and marching down its roads');
    expect(field).toContain('standing in the field, and marching down its roads');
  });
});
