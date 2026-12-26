// THE NEXT RIVAL (src/campaign/aims.ts `rivalFor`; the playtest of whole campaigns, 26 December 2026, finds 9 and 11, and the
// playtest of late wars of that day, find H). In Anything goes the first war is won in ten to twenty months "and nothing
// follows": Germany, every campaign won, read "Build at home" for ten months of peace; Poland, at war with a Hungary a
// third its size, read "Hold Krakow" for two years; America, with 288 divisions and Japan alone still standing, was
// offered "A new trade agreement"; and Helsinki lay under siege over "Build at home".
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { AIMS, aimView, judgeAims, layAim } from '../src/campaign/aims';
import { signPeace } from '../src/campaign/diplomacy';
import { allied, atWar, removeCorps, setWar } from '../src/campaign/game';
import { fieldDivisions } from '../src/campaign/goals';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';

type Bridge = Record<string, (...args: unknown[]) => unknown>;
interface PageOut { sections: { heading: string; rows: { lines: string[]; buttons: { label: string; act: string }[] }[] }[] }
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const started = (human: string, history: number | string): string => {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human, view: 'grand', seed: 21, world: true, level: door.level, depth: door.depth, history, ship: ['nextaimrule', 'noscriptrule'] });
  TC().r2Ship(['nextaimrule', 'noscriptrule']);
  return (TC().save() as { text: string }).text;
};
/** Nothing stands open, and `row` was the last aim, at `at`. */
function after(g: Game, nat: string, row: string, at = -1): ReturnType<typeof aimView> {
  for (const k of ['aim:open', 'aim:at', 'aim:need', 'aim:peace']) delete g.flags[k];
  Object.assign(g.flags, { 'aim:on': 1, 'aim:row': AIMS.ladder.find((r) => r.id === row)!.n, 'aim:end': 2, 'aim:laid': g.turn - 1, 'aim:by': g.turn, ...(at >= 0 ? { 'aim:at': at } : {}) });
  layAim(g, nat);
  return aimView(g, nat);
}
const seat = (g: Game, id: string): Region => g.regions[g.nations[id].capital];

describe('Anything goes, Germany at peace', () => {
  const opened = started('GER', 5);
  /** Germany at peace with everybody, three times its divisions, its campaigns won. */
  const calm = (): Game => {
    const g = loadGame(opened)!;
    for (const e of [...g.nations.GER.atWar]) signPeace(g, 'GER', e);
    for (const k of Object.keys(g.flags)) if (/truce/.test(k)) delete g.flags[k];
    for (const c of g.corps) if (c.nat === 'GER') c.divs *= 3;
    for (const k of ['short', 'long', 'bold']) g.flags[`goal:${k}`] = 1;
    return g;
  };
  it('names the neighbour he has the better of, says what stands on both sides, and never tells him to begin', () => {
    const g = calm(), a = after(g, 'GER', 'build');
    expect(a).toMatchObject({ id: 'rival', state: 'open', laid: g.turn, by: g.turn + 17 });
    const foe = Object.values(g.nations).find((n) => n.capital === a.place)!;
    expect(a.title).toMatch(/^Beat /);
    expect(a.title).toContain(foe.name);
    expect(a.line).toMatch(new RegExp(`^In the hands of .+, with ${Math.round(fieldDivisions(g, foe.id))} divisions to your ${Math.round(fieldDivisions(g, 'GER'))}\\. You are at peace with `));
    expect(a.line).toMatch(/It lies on your border\.|By land it is \d marches/);
    expect(a.line).toMatch(/ DIPLOMACY says what it would cost before you choose\.$/);
    expect(fieldDivisions(g, 'GER')).toBeGreaterThanOrEqual(AIMS.rival.odds * fieldDivisions(g, foe.id));
    TC().load(saveGame(g));
    const row = (TC().page('goals') as PageOut).sections.find((x) => /^NEXT AIM/.test(x.heading))!;
    expect(row.heading).toContain(a.title.toUpperCase());
    expect(row.rows[0].buttons.map((b) => b.label)).toEqual(['GO THERE', 'OPEN DIPLOMACY', 'MOVE THE ARMY']);
  }, 60000);
  it('goes on into the war he chooses, is won with the capital, and is not named again where he let it pass at peace', () => {
    const g = calm(), a = after(g, 'GER', 'build'), foe = Object.values(g.nations).find((n) => n.capital === a.place)!.id;
    const war = loadGame(saveGame(g))!;
    setWar(war, 'GER', foe);
    expect([judgeAims(war, 'GER'), aimView(war, 'GER').id]).toEqual([null, 'rival']);
    const town = seat(war, foe);
    for (const c of [...town.units, ...(town.garr ?? [])]) removeCorps(war, c);
    town.ctrl = 'GER';
    expect(judgeAims(war, 'GER')).toMatchObject({ won: true, title: a.title });
    g.flags['aim:by'] = g.turn - 1;
    expect(judgeAims(g, 'GER')).toMatchObject({ won: false });
    expect(g.flags[`aim:no:${a.place}`]).toBe(1);
    // (another by name follows, but never the same one, however often he is asked)
    for (let i = 0; i < 4; i++) { const b = after(g, 'GER', 'build'); expect(b.place).not.toBe(a.place); if (b.id === 'rival') { g.flags['aim:by'] = g.turn - 1; judgeAims(g, 'GER'); } }
    // A war with somebody else sets it aside.
    const other = calm(), b = after(other, 'GER', 'build');
    setWar(other, 'GER', Object.keys(other.nations).find((n) => other.nations[n].alive && n !== 'GER' && other.nations[n].capital !== b.place && !allied(other, 'GER', n))!);
    judgeAims(other, 'GER');
    expect([other.flags['aim:open'], other.flags['aim:end']]).toEqual([undefined, 4]);
  }, 60000);
  it('is no aim of a small country at peace where history is kept', () => {
    const swe = loadGame(started('SWE', 'exact'))!;
    for (const k of ['short', 'long', 'bold']) swe.flags[`goal:${k}`] = 1;
    for (const c of swe.corps) if (c.nat === 'SWE') c.divs *= 9;
    for (const last of ['build', 'army', 'research', 'trade']) expect(after(swe, 'SWE', last).id).not.toBe('rival');
  }, 60000);
});

describe('at war', () => {
  it('America with the larger army and one great enemy over the sea is told to beat it, before any trade agreement', () => {
    const g = loadGame(started('USA', 'exact'))!;
    g.nations.USA.align = 'allies'; g.nations.JAP.align = 'axis';
    setWar(g, 'USA', 'JAP');
    for (const c of g.corps) if (c.nat === 'USA') c.divs *= 40;
    for (const k of ['short', 'long', 'bold']) g.flags[`goal:${k}`] = 1;
    g.nations.USA.sealift = 0; // (no shore of Japan's lies in reach)
    const a = after(g, 'USA', 'research');
    expect(a).toMatchObject({ id: 'rival', title: 'Beat Japan', place: g.nations.JAP.capital });
    expect(a.line).toMatch(/^In the hands of Japan, and you are at war\./);
    expect(a.line).toContain(`It has ${Math.round(fieldDivisions(g, 'JAP'))} divisions to your ${Math.round(fieldDivisions(g, 'USA'))}.`);
    expect(a.line).toMatch(/No road or ship of yours reaches it from where you stand: MOVE THE ARMY names the harbours to gather in\.$/);
    // Never twice running.
    expect(after(g, 'USA', 'rival', a.place).id).not.toBe('rival');
    // An enemy with the larger army is no country to be sent against.
    for (const c of g.corps) if (c.nat === 'JAP') c.divs *= 400;
    expect(after(g, 'USA', 'research').id).not.toBe('rival');
  }, 60000);
  it('a country pressed at home holds its capital again, and builds no town hall', () => {
    const g = loadGame(started('POL', 'exact'))!;
    if (!atWar(g, 'POL', 'GER')) setWar(g, 'POL', 'GER');
    const warsaw = seat(g, 'POL');
    for (const r of g.regions) if (r.ctrl === 'POL' && r.id !== warsaw.id) { for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat === 'POL') removeCorps(g, c); r.ctrl = 'GER'; }
    for (const c of [...warsaw.units].filter((x) => x.nat === 'POL').slice(1)) removeCorps(g, c);
    const guns = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind === 'inf');
    for (const j of warsaw.nb) for (const c of guns.splice(0, 2)) { const was = g.regions[c.reg]; was.units = was.units.filter((x) => x !== c); c.reg = j; g.regions[j].units.push(c); }
    expect(after(g, 'POL', 'hold', warsaw.id)).toMatchObject({ id: 'hold', place: warsaw.id });
  }, 60000);
});

describe('Anything goes, a smaller country whose one enemy is out of reach', () => {
  const opened = started('TUR', 5);
  /** Turkey, three times its divisions, at war with `foe` alone. */
  const far = (foe: string): Game => {
    const g = loadGame(opened)!;
    for (const e of [...g.nations.TUR.atWar]) signPeace(g, 'TUR', e);
    for (const k of Object.keys(g.flags)) if (/truce/.test(k)) delete g.flags[k];
    for (const c of g.corps) if (c.nat === 'TUR') c.divs *= 3;
    setWar(g, 'TUR', foe);
    // (its short campaign won: the other two ask for more ground, and for an enemy beaten)
    g.flags['goal:short'] = 1;
    return g;
  };
  it('is offered the neighbour it could beat, and that far war does not set the aim aside', () => {
    // (Late wars, third round: Turkey at war with France alone read "A new trade agreement" and "A bigger army" from 1942 to 1946, three provinces short.)
    const g = far('BRA'), a = after(g, 'TUR', 'trade');
    expect(a).toMatchObject({ id: 'rival', state: 'open', laid: g.turn });
    const foe = Object.values(g.nations).find((n) => n.capital === a.place)!;
    expect(foe.id).not.toBe('BRA');
    expect(a.line).toMatch(/ You are at peace with .+ DIPLOMACY says what it would cost before you choose\.$/);
    expect(g.flags['aim:peace']).toBe(2);
    expect([judgeAims(g, 'TUR'), aimView(g, 'TUR').title]).toEqual([null, a.title]);
    // Let pass, it is not named again; taken up, the war is his and the aim goes on into it.
    const war = loadGame(saveGame(g))!;
    setWar(war, 'TUR', foe.id);
    expect([judgeAims(war, 'TUR'), aimView(war, 'TUR').title]).toEqual([null, a.title]);
    g.flags['aim:by'] = g.turn - 1;
    expect(judgeAims(g, 'TUR')).toMatchObject({ won: false });
    expect(g.flags[`aim:no:${a.place}`]).toBe(1);
  }, 60000);
  it('is offered no second war while an enemy stands on its border', () => {
    const near = far('BUL'), a = after(near, 'TUR', 'trade');
    if (a.id === 'rival') expect(a.place).toBe(near.nations.BUL.capital);
    expect(near.flags['aim:peace']).toBeUndefined();
  }, 60000);
});
