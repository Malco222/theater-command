// Japan's pages as the playtest of 24 December 2026 read them (release 2): the room THE SOUTHERN ARMY, the war cards,
// the peace talks, the siege row and the empty-ground tips. Words, news and figures shown only: nothing here may
// change what happens in a war (the same-war line of that night holds that; these tests hold the words).
//
// One whole-world war a player's Japan opens, started as the bridge starts it with the ship list of far-muster-r2 and
// Japan's war plans put on by their act.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { allied, atWar } from '../src/campaign/game';
import { islandOf } from '../src/campaign/islands';
import { ROADS, seatGoals, seatNews, seatView } from '../src/campaign/roads';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

type Call = (...a: any[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SHIP = ['spydroprule', 'spycoverrule', 'spyradiorule', 'dummyrule', 'armsrule', 'swaprule', 'liesrule', 'nicknames', 'marked', 'taskforcerule',
  'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule',
  'secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule', 'railtownsrule', 'evacworksrule',
  'builderssoldiersrule', 'crewrollrule', 'diaryrule', 'interceptsrule', 'bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule', 'vetcadresrule',
  'rushrule', 'refillrule', 'retrainrule', 'owncorpsrule', 'traitsrule', 'habitsrule', 'handdownrule', 'groupsrule', 'columns', 'logistics:lorryShift',
  'logistics:wagons', 'logistics:dumps', 'seekoncerule', 'rousedrule'];
const J = 'JAP';
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
/** Every string a page or a card shows, in order. */
const words = (x: unknown, out: string[] = []): string[] => {
  if (typeof x === 'string') out.push(x);
  else if (Array.isArray(x)) x.forEach((y) => words(y, out));
  else if (x && typeof x === 'object') Object.values(x as object).forEach((y) => words(y, out));
  return out;
};
const todo = (k: string): { k: string; t: string; tip: string } | undefined => (TC().view().todo as { k: string; t: string; tip: string }[]).find((x) => x.k === k);

function start(seed: number): void {
  const o: Record<string, unknown> = { view: 'grand', human: J, seed, world: true, ship: SHIP.slice() };
  const door = TC().starts() as { level?: string; depth?: string };
  if (door.level) o.level = door.level;
  if (door.depth) o.depth = door.depth;
  TC().start(o);
  TC().r2Ship(SHIP);
  expect((TC().act('roadsrule:on') as { ok: boolean }).ok).toBe(true);
}

describe("Japan's pages, the playtest of 24 December 2026", () => {
  beforeAll(() => start(1), 600000);

  it('1. THE SOUTHERN ARMY says what its figures are of, and a force not yet called waits its turn once the order is given', () => {
    const before = words(TC().page('south'));
    const all = before.join('\n');
    // (The price is the treasury's, the men are the reserve's, and the ships' two figures are sentences.)
    expect(all).toMatch(/Together they take [\d,]+ men from your reserve of men and [\d,]+ from the treasury\./);
    expect(all).toMatch(/It takes at most [\d,]+ a month from the treasury\./);
    expect(all).toMatch(/Your ships can put \d+ forces to sea in a month today\. Once every ship of the southern army is gathered they can put \d+ to sea in a month\./);
    expect(all).not.toMatch(/in all\.|Gathered, \d+\./);
    expect(before.some((l) => /: not called\. It would gather at /.test(l))).toBe(true);
    expect((TC().act('south:go') as { ok: boolean }).ok).toBe(true);
    const after = words(TC().page('south'));
    // (The order given, nothing reads 'not called': each force that has ground waits its turn, and says where.)
    expect(after.some((l) => /not called/.test(l))).toBe(false);
    const open = seatView(game())!.groups.flatMap((x) => x.rows).filter((r) => r.state === 'open');
    expect(open.length).toBeGreaterThan(10);
    for (const r of open) expect(after.some((l) => l.startsWith(`${r.name}: waiting its turn. It gathers at ${r.place}`))).toBe(true);
    // (A force whose ground is not his still says what it waits for.)
    expect(after.some((l) => / waits until .+ is yours\./.test(l))).toBe(true);
  });

  it("2. a month's calls are his own news, a division taken from the front is said to have left, and the idle-arsenal tip says the southern army is taking the money", () => {
    // (While it gathers, the row that says nothing is on order says where the month's money goes.)
    const tip = todo('arsenal')?.tip ?? '';
    expect(tip).toMatch(/The southern army is gathering and takes up to [\d,]+ of it a month, and \d+ are still to gather\./);
    const was = seatView(game())!;
    const stood = new Map(game().corps.filter((c) => c.nat === J && !c.dead).map((c) => [c.name, game().regions[c.reg].name]));
    const e = TC().endMonth() as { headlines: { text: string; nat?: string; kind: string }[]; month?: { home?: { text: string }[] } };
    const now = seatView(game())!;
    const called = was.groups.flatMap((x) => x.rows).filter((r) => r.state === 'open' && now.groups.flatMap((x) => x.rows).find((q) => q.name === r.name)!.state !== 'open');
    expect(called.length).toBeGreaterThan(1);
    const line = e.headlines.find((h) => h.nat === J && h.text.startsWith('The southern army called '));
    expect(line).toBeDefined();
    // (His own news of the kind his month card shows: 'info'.)
    expect(line!.kind).toBe('info');
    // (The month card shows a line's first sentence: the count, the corps that left and what is left stand in it.)
    const moved = called.flatMap((r) => r.from.filter((f) => stood.get(f) && stood.get(f) !== r.place).map((f) => `Your ${f} left ${stood.get(f)} for ${r.place}.`));
    expect(moved.length).toBeGreaterThan(1);
    const first = `The southern army called ${called.length} forces this month, ${called.filter((r) => r.from.some((f) => stood.get(f) && stood.get(f) !== r.place)).length} of them made from corps that left their ground, and ${now.left.rows} are still to gather.`;
    expect(line!.text.startsWith(first)).toBe(true);
    expect((e.month?.home ?? []).some((h) => h.text === first)).toBe(true);
    expect(line!.text).toContain(`They are ${called.map((r) => r.name).join('; ')}.`);
    // (Each corps on the map a called force was made of, where it stood elsewhere, is said to have left.)
    for (const m of moved) expect(line!.text).toContain(m);
    // (The sentence itself, one force and none left.)
    const V = { ...now, left: { ...now.left, rows: 0 } };
    expect(seatNews(V, [called[0].name], new Map())).toBe(`The southern army called one force this month, and none is left to gather. It is ${called[0].name}.`);
    // (And the tip, a month on, counts what is left as the page does.)
    expect(todo('arsenal')?.tip ?? '').toContain(`a month, and ${now.left.rows} are still to gather.`);
  });

  /** The page's row of that title, or undefined. */
  const row = (title: string): { title: string; lines: string[] } | undefined => (TC().page('south') as { sections: { rows: { title: string; lines: string[] }[] }[] }).sections[0].rows.find((r) => r.title === title);
  const P = ROADS.seat.says as Record<string, string>;
  /** What the page promised each formed landing force before the war: the goal's name, by the corps' id. */
  const promised = new Map<number, string>();

  it('3. before any war is declared the page says where each formed landing force could land, and the war cards say who follows and whom he then stands beside', () => {
    const g = game();
    const G = seatGoals(g)!;
    expect(G.declare.every((x) => !atWar(g, J, x))).toBe(true);
    const formed = G.goals.filter((x) => x.corps);
    expect(formed.length).toBeGreaterThan(1);
    const land = row(P.landTitle)!;
    expect(land).toBeDefined();
    // (The first line says what the rest is: nothing sails before the war, and whose war is meant.)
    expect(land.lines[0]).toContain('No force sails before war is declared');
    expect(land.lines[0]).toContain('the United States, the United Kingdom and the Netherlands');
    // (One line for each formed landing force that has enemy ground to go for, and no line for a force not formed.)
    for (const x of G.goals) {
      const line = land.lines.find((l) => l.startsWith(`${x.name}, at `));
      if (!x.corps) { expect(line).toBeUndefined(); continue; }
      expect(line).toBeDefined();
      expect(line!.startsWith(`${x.name}, at ${g.regions[x.corps.reg].name}: `)).toBe(true);
      const reach = /: (.+) is in reach by sea\. /.exec(line!);
      if (reach) { expect(x.to).toContain(reach[1]); promised.set(x.corps.id, reach[1]); } else expect(line).toMatch(/ is not in reach\. \S/);
      // (His fog: a place out of his sight is not counted for him.)
      expect(line).toMatch(/(Your reports do not say what holds it|No enemy corps is known there|enemy corps (is|are) known there)\.$/);
    }
    expect(promised.size).toBeGreaterThan(0);
    // (The page asked a copy: the game in hand is at peace still, and the same save.)
    expect(game().nations[J].atWar.slice().sort()).toEqual(g.nations[J].atWar.slice().sort());
    // The war card for Britain: who stands with it already and follows, and whom he then stands beside.
    const before = new Set(g.nations[J].atWar), friends = new Set(Object.keys(g.nations).filter((n) => n !== J && allied(g, n, J)));
    const card = TC().warPlan('UK') as { ok: boolean; lines: string[] };
    const follows = card.lines.find((l) => / with the United Kingdom already and go(es)? to war with you the same day/.test(l)) ?? '';
    const beside = card.lines.find((l) => l.startsWith('It puts you beside ')) ?? '';
    const said = TC().declare('UK') as { ok: boolean; note: string };
    expect(said.ok).toBe(true);
    const w = game();
    const joined = w.nations[J].atWar.filter((n) => n !== 'UK' && !before.has(n) && w.nations[n].alive);
    const allies = Object.keys(w.nations).filter((n) => n !== J && w.nations[n].alive && allied(w, n, J) && !friends.has(n));
    // (Every country the card named went to war that day, and it named every one bound to Britain that did.)
    for (const n of joined) if (allied(g, n, 'UK')) expect(follows).toContain(w.nations[n].name.replace(/^United/, 'the United'));
    expect(joined.filter((n) => allied(g, n, 'UK')).length).toBeGreaterThan(0);
    expect(follows.split(/, | and /).length).toBeGreaterThanOrEqual(joined.filter((n) => allied(g, n, 'UK')).length);
    // (And the allies it named are the allies he has: the card and the answer to the press say the same names.)
    if (allies.length) {
      for (const n of allies) { expect(beside).toContain(w.nations[n].name); expect(said.note).toContain(w.nations[n].name); }
      expect(said.note).toMatch(/You now stand beside .+: (it is your ally|they are your allies) from today\./);
    } else expect(beside).toBe('');
    // America's answer is never an empty note.
    const usa = TC().declare('USA') as { ok: boolean; note: string };
    expect(usa.ok).toBe(true);
    expect(usa.note).toContain('You are at war with the United States from today.');
    expect((TC().declare('NED') as { ok: boolean }).ok).toBe(true);
    // What the page promised before the war, the landing rules give now: each promised goal is a beach the force is offered.
    const now = game();
    for (const [id, goal] of promised) expect((TC().seaReach([id]) as { beaches: number[] }).beaches).toContain(now.byName[goal].id);
  });

  it('4. the page names the islands the formed forces leave with no garrison, and those where nothing stands', () => {
    const g = game();
    const bare = row(P.bareTitle)!;
    expect(bare).toBeDefined();
    const formed = new Set(seatView(g)!.groups.flatMap((x) => x.rows).filter((r) => r.state === 'formed').map((r) => r.name));
    const leave: string[] = [], empty: string[] = [];
    for (const r of g.regions) {
      if (r.ctrl !== J || !islandOf(g, r)) continue;
      const there = g.corps.filter((c) => c.reg === r.id && !c.dead && (c.nat === J || allied(g, c.nat, J)));
      if (!there.length) empty.push(r.name); else if (there.every((c) => c.nat === J && formed.has(c.name))) leave.push(r.name);
    }
    expect(leave.length + empty.length).toBeGreaterThan(0);
    const all = bare.lines.join(' ');
    for (const nm of leave) expect(bare.lines.find((l) => l.startsWith('When these forces sail they leave '))).toContain(nm);
    for (const nm of empty) expect(bare.lines.find((l) => l.startsWith('Nothing of yours stands at '))).toContain(nm);
    // (No island with a garrison of its own is named.)
    for (const r of g.regions) if (r.ctrl === J && islandOf(g, r) && !leave.includes(r.name) && !empty.includes(r.name)) expect(all).not.toMatch(new RegExp(`(leave|at|,|and) ${r.name}( |,|\\.)`));
    expect(bare.lines[bare.lines.length - 1]).toBe(P.bareTail);
  });
});
