// Release 2: the Armistice Army (the campaign playtest's find of 22 December 2026).
//
// From its birth Vichy France stood without a soldier at home. The armistice (game.ts capitulate) kept the French
// corps standing overseas and struck off every corps in France, the six divisions standing in the south the new
// government keeps among them. A player's Spain declared war in April 1941, marched to the Auvergne without a battle
// and went from 17 provinces to 43 in two months.
//
// Behind its switch (armistice.ts, the flag 'armArmy', the act 'armisticearmyrule'): a French corps standing, at the
// fall, on ground the new government keeps goes over to it and holds, at home as overseas. At home the terms cap it
// (data/campaign/armistice.json), one corps stands at the seat of government, and nothing is raised from nowhere.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { ARMISTICE, armisticeArmy, armisticeArmyOn, setArmisticeArmy } from '../src/campaign/armistice';
import { addCorps, capitulate, createGame, relocate } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Game, Kind, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
const OLD_NEWS = 'France signs an armistice. The north and the Atlantic coast are occupied; a new government at Vichy keeps the south.';

/** The grand campaign's first month of 1939, France whole; the rule on or off. */
const war = (on: boolean): Game => { const g = startOpen(createGame(7, 'SWE')); setArmisticeArmy(g, on); return g; };
const at = (g: Game, name: string): Region => g.byName[name];
const vichy = (g: Game): Corps[] => g.corps.filter((c) => c.nat === 'VIC' && !c.dead);
const zone = (g: Game): Set<number> => new Set(ARMISTICE.army.zone.map((nm) => at(g, nm).id));
const atHome = (g: Game): Corps[] => vichy(g).filter((c) => zone(g).has(c.reg));
const names = (cs: Corps[]): string[] => cs.map((c) => c.name).sort();
const news = (g: Game): string => g.headlines.find((h) => h.text.startsWith('France signs an armistice'))!.text;
const put = (g: Game, name: string, kind: Kind, divs: number, where: string): Corps => addCorps(g, 'FRA', name, kind, divs, where, {});
const clear = (g: Game, where: string): void => { const r = at(g, where); for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat === 'FRA') { c.dead = true; g.corps.splice(g.corps.indexOf(c), 1); } r.units = r.units.filter((c) => !c.dead); if (r.garr) r.garr = r.garr.filter((c) => !c.dead); };

describe('the Armistice Army', () => {
  it('off, the armistice strikes off every French corps in France, as before', () => {
    const g = war(false);
    expect(armisticeArmyOn(g)).toBe(false);
    capitulate(g, 'FRA', 'GER');
    expect(g.nations.VIC.alive).toBe(true);
    expect(atHome(g)).toEqual([]);
    expect(names(vichy(g))).toEqual(['Army of Africa', 'Morocco Command', 'Tunisia Command']);
    expect(news(g)).toBe(OLD_NEWS);
  });

  it('on, the French corps standing in the south stay under arms for the new government', () => {
    const g = war(true);
    const before = g.corps.filter((c) => c.nat === 'FRA' && zone(g).has(c.reg) && ARMISTICE.army.kinds.includes(c.kind));
    expect(names(before)).toEqual(['Army of the Alps', 'Marseille garrison', 'XV Corps']);
    const ids = before.map((c) => c.id).sort();
    capitulate(g, 'FRA', 'GER');
    const home = atHome(g);
    // The same corps, not new ones: their ids, their divisions and what they have been through go with them.
    expect(home.map((c) => c.id).sort()).toEqual(ids);
    expect(home.reduce((s, c) => s + c.divs, 0)).toBe(6);
    expect(home.every((c) => c.hold)).toBe(true);
    expect(news(g)).toBe(`${OLD_NEWS} It keeps 6 divisions under arms at home.`);
    // Nobody else of France's army is left anywhere, and the Army of Africa stays as it always did.
    expect(g.corps.some((c) => c.nat === 'FRA')).toBe(false);
    expect(names(vichy(g))).toEqual(['Army of Africa', 'Army of the Alps', 'Army of the Levant', 'Marseille garrison', 'Morocco Command', 'Tunisia Command', 'XV Corps']);
  });

  it('one of them stands at the seat of government: the nearest is called to it', () => {
    const g = war(true);
    expect(at(g, 'Auvergne').units.filter((c) => c.nat === 'FRA')).toEqual([]);
    capitulate(g, 'FRA', 'GER');
    const seat = g.regions[g.nations.VIC.capital];
    expect(seat.name).toBe('Auvergne');
    // Savoy is two provinces from the Auvergne and the Riviera three: the Army of the Alps comes.
    expect(seat.units.filter((c) => c.nat === 'VIC').map((c) => c.name)).toEqual(['Army of the Alps']);
    expect(at(g, 'Savoy').units.some((c) => c.nat === 'VIC')).toBe(false);
    expect(at(g, 'Marseille').units.concat(at(g, 'Marseille').garr ?? []).some((c) => c.name === 'Marseille garrison' && c.nat === 'VIC')).toBe(true);
  });

  it('a corps already at the seat stays, and nobody is called', () => {
    const g = war(true);
    const guard = put(g, 'XIII Corps', 'inf', 1, 'Auvergne');
    clear(g, 'Marseille');
    capitulate(g, 'FRA', 'GER');
    expect(g.regions[guard.reg].name).toBe('Auvergne');
    expect(guard.nat).toBe('VIC');
    expect(at(g, 'Savoy').units.filter((c) => c.nat === 'VIC').map((c) => c.name)).toEqual(['Army of the Alps']);
  });

  it('the terms cap the army at home: nearest the seat first, whole corps only', () => {
    const g = war(true);
    // Eleven divisions stand in the south: 2 at the seat, 4 beside it, then the 3, 2 and 1 of the first day.
    const a = put(g, 'XIII Corps', 'inf', 2, 'Auvergne');
    const b = put(g, 'XVII Corps', 'inf', 4, 'Toulouse');
    const most = ARMISTICE.army.most;
    expect(most).toBe(6);
    const army = armisticeArmy(g, 'FRA');
    // 2 and 4 make the six; the Army of the Alps (3) no longer fits, nor XV Corps (2), nor the garrison (1).
    expect(army.home).toEqual([a, b]);
    capitulate(g, 'FRA', 'GER');
    expect(names(atHome(g))).toEqual(['XIII Corps', 'XVII Corps']);
    expect(news(g)).toBe(`${OLD_NEWS} It keeps 6 divisions under arms at home.`);
    expect(g.corps.some((c) => c.name === 'Army of the Alps')).toBe(false);
  });

  it('a corps too big to fit is passed over for a smaller one further off', () => {
    const g = war(true);
    put(g, 'XIII Corps', 'inf', 4, 'Auvergne');
    // Four at the seat: the Army of the Alps (3) would make seven, so it is passed over. The garrison of Marseille (1),
    // as near as it, is kept; XV Corps (2), further off on the Riviera, would then make seven as well.
    capitulate(g, 'FRA', 'GER');
    expect(names(atHome(g))).toEqual(['Marseille garrison', 'XIII Corps']);
    expect(news(g)).toBe(`${OLD_NEWS} It keeps 5 divisions under arms at home.`);
  });

  it('no tanks, motorised troops, guns or fortress crews: they are disbanded as before', () => {
    const g = war(true);
    for (const kind of ['arm', 'mot', 'art', 'fort'] as Kind[]) put(g, `Test ${kind}`, kind, 1, 'Toulouse');
    const horse = put(g, 'Spahi Brigade', 'cav', 1, 'Toulouse');
    clear(g, 'Marseille');
    capitulate(g, 'FRA', 'GER');
    expect(g.corps.some((c) => c.name.startsWith('Test '))).toBe(false);
    expect(horse.nat).toBe('VIC');
    expect(atHome(g).every((c) => ARMISTICE.army.kinds.includes(c.kind))).toBe(true);
    // (Toulouse lies beside the Auvergne, so the horsemen are the guard that is called.)
    expect(g.regions[horse.reg].name).toBe('Auvergne');
  });

  it('nothing is raised: a France with no corps left in the south leaves Vichy none at home', () => {
    const g = war(true);
    for (const nm of ARMISTICE.army.zone) clear(g, nm);
    capitulate(g, 'FRA', 'GER');
    expect(atHome(g)).toEqual([]);
    expect(news(g)).toBe(OLD_NEWS);
    expect(g.regions[g.nations.VIC.capital].units).toEqual([]);
  });

  it('ground the enemy holds at the fall is not Vichy\'s, and a corps on it does not go over', () => {
    const g = war(true);
    // Germany has taken Lyon and stands in Savoy: the Army of the Alps there is on ground the new government does not keep.
    at(g, 'Savoy').ctrl = 'GER';
    capitulate(g, 'FRA', 'GER');
    expect(g.corps.some((c) => c.name === 'Army of the Alps')).toBe(false);
    // The garrison of Marseille, two provinces off, is the nearest left (XV Corps on the Riviera is three), and it is called.
    expect(g.regions[g.nations.VIC.capital].units.map((c) => c.name)).toEqual(['Marseille garrison']);
    expect(news(g)).toBe(`${OLD_NEWS} It keeps 3 divisions under arms at home.`);
  });

  it('with the Auvergne lost the government sits elsewhere, and its guard goes there', () => {
    const g = war(true);
    at(g, 'Auvergne').ctrl = 'GER';
    capitulate(g, 'FRA', 'GER');
    const seat = g.regions[g.nations.VIC.capital];
    expect(seat.name).not.toBe('Auvergne');
    expect(seat.ctrl).toBe('VIC');
    expect(seat.units.some((c) => c.nat === 'VIC')).toBe(true);
  });

  it('Syria is treated as the colonies are: its corps stays, outside the cap', () => {
    const g = war(true);
    capitulate(g, 'FRA', 'GER');
    const levant = vichy(g).find((c) => c.name === 'Army of the Levant')!;
    expect(g.regions[levant.reg].name).toBe('Syria');
    expect(levant.hold).toBe(true);
    expect(atHome(g).includes(levant)).toBe(false);
  });

  it('a corps on an island is kept but never called to the seat', () => {
    const g = war(true);
    for (const nm of ARMISTICE.army.zone) clear(g, nm);
    const isle = put(g, 'Corsica garrison', 'inf', 1, 'Corsica');
    capitulate(g, 'FRA', 'GER');
    expect(isle.nat).toBe('VIC');
    expect(g.regions[isle.reg].name).toBe('Corsica');
  });

  it('a France liberated and beaten again signs no armistice, so the rule does nothing', () => {
    const g = war(true);
    g.nations.FRA.freedOn = { turn: 1, week: 0, by: 'UK' } as never;
    capitulate(g, 'FRA', 'GER');
    expect(vichy(g)).toEqual([]);
  });

  it('the switch is kept in the save, and the war is the same war without it until France signs', () => {
    const on = war(true), off = war(false);
    expect(loadGame(saveGame(on))!.flags.armArmy).toBe(1);
    expect(loadGame(saveGame(off))!.flags.armArmy).toBeUndefined();
    delete on.flags.armArmy;
    expect(saveGame(on)).toBe(saveGame(off));
  });

  it('moving a kept corps is the rules\' own move: it stands in the field of the seat', () => {
    const g = war(true);
    capitulate(g, 'FRA', 'GER');
    const alps = vichy(g).find((c) => c.name === 'Army of the Alps')!;
    const seat = g.regions[g.nations.VIC.capital];
    expect(alps.reg).toBe(seat.id);
    expect(seat.units.includes(alps)).toBe(true);
    // (and it can be moved on like any corps)
    relocate(g, alps, at(g, 'Lyon'));
    expect(at(g, 'Lyon').units.includes(alps)).toBe(true);
  });
});

describe('the Armistice Army through the doorway of the 3D game', () => {
  const start = (): void => { const door = TC.starts() as { level: number; depth: number }; TC.start({ human: 'SWE', view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: [] }); };

  it('the options row switches it, and the view says which way it stands', () => {
    start();
    expect((TC.view() as { armisticeArmy: boolean }).armisticeArmy).toBe(false);
    const on = TC.act('armisticearmyrule:on') as { ok: boolean; note: string; view: { armisticeArmy: boolean } };
    expect(on.ok).toBe(true);
    expect(on.note).toBe('The Armistice Army is on: if France signs an armistice, the French troops standing in the south stay under arms for the new government at Vichy, up to 6 divisions without tanks or heavy guns, and one corps guards its capital.');
    expect(on.view.armisticeArmy).toBe(true);
    const off = TC.act('armisticearmyrule:off') as { ok: boolean; note: string; view: { armisticeArmy: boolean } };
    expect(off.note).toBe('The Armistice Army is off: an armistice disbands every French corps in France, and Vichy France is left with its troops overseas only.');
    expect(off.view.armisticeArmy).toBe(false);
  });

  it('the ship list turns it on for a war that starts, and for an older war as it is opened', () => {
    start();
    TC.r2Ship(['armisticearmyrule']);
    expect((TC.view() as { armisticeArmy: boolean }).armisticeArmy).toBe(true);
    // Switched off by the player, it stays off: the list is taken once.
    TC.act('armisticearmyrule:off');
    TC.r2Ship(['armisticearmyrule']);
    expect((TC.view() as { armisticeArmy: boolean }).armisticeArmy).toBe(false);
  });

  it('in a war where France has fallen the note says that nothing changes', () => {
    start();
    const g = loadGame((TC.save() as { text: string }).text)!;
    capitulate(g, 'FRA', 'GER');
    TC.load(saveGame(g));
    const on = TC.act('armisticearmyrule:on') as { note: string };
    expect(on.note.endsWith(' In this war France has already fallen, so nothing changes.')).toBe(true);
    expect(loadGame((TC.save() as { text: string }).text)!.corps.filter((c) => c.nat === 'VIC').every((c) => !ARMISTICE.army.zone.includes(g.regions[c.reg].name))).toBe(true);
  });

  it('the 3D game ships it on, with its row on the options page', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("armisticearmy"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("armisticearmyrule"\), true,/);
    expect(src('Campaign/CampaignView.h')).toContain('bool bArmisticeArmy = false;');
    expect(src('Campaign/CampaignSession.cpp')).toContain('Object->TryGetBoolField(TEXT("armisticeArmy"), Out.bArmisticeArmy);');
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('Add(TEXT("armisticearmyrule"), TEXT("The Armistice Army"),');
    expect(pc).toContain('Id == TEXT("armisticearmyrule") ||');
    expect(pc).toContain('Id == TEXT("armisticearmyrule") ? Now.bArmisticeArmy :');
  });
});
