// Held up on the way (release 2; the playtest of 26 December 2026, played as a newcomer). Germany, February 1942: 26 corps
// stood idle, and the page MOVE THE ARMY said of twenty of them that they were "more than 6 months' march" from the front.
// They were a month away. The bridges over the Meuse had been down for nine months, no word of the game said so, and the
// country's two engineer corps had sat in Berlin since the war began. Behind the bridge Luxembourg was full, with room in
// Sedan beyond it. What is asked, each through the game's own functions:
//
// 1. Tanks, trucks and guns that a river holds back are told so, with the bridges by name; a corps on foot crosses.
// 2. One press sends the nearest free engineers; they begin as they arrive, and a month later the bridges stand.
// 3. A full province on the only road is named, and one press moves some of its corps on, never all of them.
// 4. The chief's list has one row for it, gone once somebody is on the way; and an order by hand gives the same reason.
import { describe, expect, it } from 'vitest';
import { bankOf, sappersFor, sendSappers } from '../src/campaign/bridgework';
import { addCorps, allied, atWar, capitulate, capture, computeSupply, createGame, removeCorps } from '../src/campaign/game';
import { bridgeInTheWay, marchOf, orderMarch } from '../src/campaign/marches';
import { NIGHT } from '../src/campaign/nightpresses';
import { planReserves, stepOn } from '../src/campaign/reserves';
import { holdArmy } from '../src/campaign/round';
import { bridgeDown, crossingOf, rebuildAt } from '../src/campaign/rivers';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Kind } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface PageLike { sections: { heading: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Bridge { load(text: string): unknown; view(): { todo: { k: string; t: string; tip: string }[] }; page(id: string): PageLike; act(action: string): { ok: boolean; note: string }; endMonth(): { headlines: { text: string }[] }; save(): { text: string } }
const TC = (globalThis as Record<string, unknown>).TC as Bridge;

const ME = 'GER';
const at = (g: Game, name: string): number => g.byName[name].id;
const meuse = (g: Game) => crossingOf(at(g, 'Luxembourg'), at(g, 'Sedan'))!;
/** Germany's first month with Poland beaten: Luxembourg and Sedan taken, the bridges between them down, every other place at the front full. */
const START = ((): string => {
  const g = startOpen(createGame(21, ME));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  capitulate(g, 'POL', ME);
  for (const c of [...g.corps]) if (c.nat === ME && c.kind !== 'fort') removeCorps(g, c);
  for (const name of ['Luxembourg', 'Sedan']) { for (const c of [...g.byName[name].units]) removeCorps(g, c); capture(g, g.byName[name], ME); }
  for (const r of g.regions) if (allied(g, ME, r.ctrl) && r.nb.some((j) => atWar(g, ME, g.regions[j].ctrl))) for (let k = r.name === 'Sedan' ? 4 : 0; k < 5; k++) addCorps(g, ME, `${r.name} ${k}`, 'inf', 3, r.id, {});
  g.flags[`br:${meuse(g).a}:${meuse(g).b}`] = g.turn;
  computeSupply(g);
  return saveGame(g);
})();
/** That month with these corps at Magdeburg, and engineers at Berlin. */
function month(kinds: Kind[], sappers = true): { g: Game; put: Corps[] } {
  const g = loadGame(START)!, put = kinds.map((kind, k) => addCorps(g, ME, `Rear ${kind} ${k}`, kind, 3, at(g, 'Magdeburg'), {}));
  if (sappers) addCorps(g, ME, '1st Engineer Corps', 'eng', 2, at(g, 'Berlin'), {});
  computeSupply(g);
  return { g, put };
}
const now = (): Game => loadGame(TC.save().text)!;
const rows = (): PageLike['sections'][number]['rows'] => TC.page('moves').sections.find((s) => s.heading === 'HELD UP ON THE WAY')?.rows ?? [];
const todo = () => TC.view().todo.find((t) => /NEED A BRIDGE|CANNOT GET THROUGH/.test(t.t));

describe('bridges that are down', () => {
  it('hold back what goes on wheels or tracks, and the plan names them and not the distance', () => {
    const { g, put } = month(['arm', 'mot', 'art', 'inf']), plan = planReserves(g)!, foot = put[3];
    expect(plan.now.room.map((f) => g.regions[f.region].name)).toContain('Sedan');
    expect(plan.cut).toHaveLength(1);
    expect(plan.cut[0].over).toBe(meuse(g));
    expect(g.regions[plan.cut[0].to].name).toBe('Sedan');
    expect(new Set(plan.cut[0].corps)).toEqual(new Set(put.slice(0, 3)));
    expect(plan.far).toEqual([]);
    expect(plan.jam).toEqual([foot]);
    // (By hand: the same reason, and none for the corps on foot.)
    expect(orderMarch(g, put[0], at(g, 'Sedan')).why).toBe('The bridges over the Meuse between Sedan and Luxembourg are down, and no other road takes Rear arm 0 there. Engineers can rebuild them from either bank.');
    expect(bridgeInTheWay(g, foot, at(g, 'Sedan'))).toBeNull();
    // (With the bridges standing nobody is held back by them.)
    rebuildAt(g, at(g, 'Sedan'));
    const mended = loadGame(saveGame(g))!;
    expect(planReserves(mended)!.cut).toEqual([]);
  });

  it('one press sends the engineers, who begin as they arrive, and the bridges stand a month later', () => {
    TC.load(saveGame(month(['arm', 'arm', 'mot', 'art']).g));
    const row = rows().find((r) => r.title.startsWith('Bridges over the Meuse'))!;
    expect(row.title).toMatch(/4 corps held back$/);
    expect(row.lines[1]).toMatch(/^1st Engineer Corps at Berlin can rebuild them: there (this month|in about .+), and done a month later\.$/);
    expect(todo()).toMatchObject({ k: 'page:moves', t: '4 CORPS NEED A BRIDGE' });
    const send = row.buttons.find((b) => b.label === 'SEND THE ENGINEERS')!;
    expect(send.ok).toBe(true);
    const said = TC.act(send.act);
    expect(said.ok, said.note).toBe(true);
    // (Somebody sees to it: the list is quiet, and a second press is refused.)
    expect(todo()).toBeUndefined();
    expect(rows()[0].buttons.map((b) => b.label)).toEqual(['GO THERE']);
    expect(TC.act(send.act)).toMatchObject({ ok: false });
    let months = 0;
    while (bridgeDown(now(), meuse(now())) && months < 5) { TC.endMonth(); months++; }
    expect(months).toBeGreaterThan(0);
    expect(months).toBeLessThan(4);
    const g = now();
    expect(g.headlines.some((h) => /^1st Engineer Corps has rebuilt the bridges over the Meuse at /.test(h.text))).toBe(true);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('bridgeAt:'))).toEqual([]);
  }, 120_000);

  it('any other order ends theirs, and without free engineers the page says what is wanting', () => {
    const { g } = month(['arm', 'arm', 'arm']), sappers = g.corps.find((c) => c.nat === ME && c.kind === 'eng')!;
    sappers.ap = 0;
    expect(sendSappers(g, meuse(g))).toMatchObject({ ok: true });
    expect(g.regions[bankOf(g, sappers)].name).toMatch(/Luxembourg|Sedan/);
    expect(sappersFor(g, meuse(g))).toMatchObject({ how: 'road', c: sappers });
    orderMarch(g, sappers, at(g, 'Hanover'));
    expect(bankOf(g, sappers)).toBe(-1);
    TC.load(saveGame(month(['arm', 'arm', 'arm'], false).g));
    expect(rows()[0].lines[1]).toBe('Engineers can rebuild them in a month from either bank, but none of yours is free to go there. BUILD raises more.');
    expect(todo()).toBeUndefined();
  });
});

describe('each of the two presses can be taken out alone (data/campaign/nightpresses.json)', () => {
  it('without it the row still says what is wrong and who could mend it, and the chief says nothing', () => {
    for (const [key, kinds, label, said] of [['engineers', ['arm', 'arm', 'mot', 'art'], 'SEND THE ENGINEERS', /^1st Engineer Corps at Berlin can rebuild them/], ['moveon', ['inf', 'inf', 'inf', 'inf'], 'MOVE 3 CORPS ON', /^3 corps at Luxembourg can go on to Sedan this month/]] as const) {
      const text = saveGame(month([...kinds]).g), labels = (): string[] => rows()[0].buttons.map((b) => b.label);
      TC.load(text);
      expect([labels(), !!todo()]).toEqual([[label, 'GO THERE'], true]);
      NIGHT[key] = false;
      try {
        TC.load(text);
        expect([labels(), !!todo()]).toEqual([['GO THERE'], false]);
        expect(rows()[0].lines[1]).toMatch(said);
      } finally { NIGHT[key] = true; }
    }
  });
});

describe('a full province on the only road', () => {
  it('is named, and one press moves some of its corps on, so that those behind can go up', () => {
    TC.load(saveGame(month(['inf', 'inf', 'inf', 'inf']).g));
    const row = rows()[0];
    expect(row.title).toBe('Luxembourg is full  \u00B7  4 corps held back');
    expect(row.lines[1]).toBe('3 corps at Luxembourg can go on to Sedan this month, and then 3 of those behind can take their place.');
    expect(todo()?.t).toBe('4 CORPS CANNOT GET THROUGH');
    expect(TC.act('moves:step').ok).toBe(true);
    const g = now(), plan = planReserves(g)!;
    expect(g.byName.Sedan.units.filter((c) => allied(g, c.nat, ME))).toHaveLength(4);
    expect(plan.goals.flatMap((x) => x.send).length).toBeGreaterThanOrEqual(3);
    expect(plan.goals.map((x) => g.regions[x.front.region].name)).toContain('Luxembourg');
    expect(todo()?.t ?? '').not.toMatch(/CANNOT GET THROUGH/);
  });

  it('two corps stay in it, and one told to hold its line is not moved', () => {
    const { g } = month(['inf', 'inf', 'inf', 'inf', 'inf']), lux = g.byName.Luxembourg;
    expect(stepOn(g, planReserves(g)!)!.go).toHaveLength(3);
    holdArmy(g, lux.id, true);
    expect(stepOn(g, planReserves(g)!)).toBeNull();
    expect(lux.units.every((c) => marchOf(g, c) < 0)).toBe(true);
  });
});
