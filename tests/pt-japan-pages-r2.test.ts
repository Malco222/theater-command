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
import { SURE } from '../src/campaign/goodattacks';
import { islandOf } from '../src/campaign/islands';
import { parleyCard, setParley } from '../src/campaign/parley';
import { ROADS, seatGoals, seatNews, seatView } from '../src/campaign/roads';
import { loadGame, saveGame } from '../src/campaign/save';
import { placesSaid } from '../src/campaign/towns';
import { siegeView } from '../src/campaign/siege';
import { stormOutlook, whyNotStormTown } from '../src/campaign/turn';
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
    const page = TC().page('south') as { headline: string; note: string };
    const before = words(page);
    const all = before.join('\n');
    // (The Mac, 24 December 2026: the headline is one line of about 55 letters, and this one was cut at the ships.)
    expect(page.headline).toBe('The southern army waits for your order.');
    expect(page.note.split('\n')).toContain('Your landing forces for the south, and the ships to carry them, are gathered when you give the order.');
    for (const s of [ROADS.seat.says.idleHead, ROADS.seat.says.gathering, ROADS.seat.says.gathered]) expect(s.length).toBeLessThanOrEqual(52);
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
    // (Asked once: a war read from its save for every line of the page took this test a minute.)
    const g = game();
    for (const r of open) expect(after.some((l) => l.startsWith(placesSaid(g, `${r.name}: waiting its turn. It gathers at ${r.place}.`).slice(0, -1)))).toBe(true);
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
      const line = land.lines.find((l) => l.startsWith(`${x.name}, `));
      if (!x.corps) { expect(line).toBeUndefined(); continue; }
      expect(line).toBeDefined();
      expect(line!.startsWith(placesSaid(g, `${x.name}, at ${g.regions[x.corps.reg].name}: `))).toBe(true);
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

  it('5. the peace talks name what would close the gap for this player: what he has lost first, then the enemy ground nearest his own', () => {
    const g = game();
    setParley(g, true);
    expect(atWar(g, J, 'USA')).toBe(true);
    // (Two places of Japan's own that count are put in America's hands: a copy, the war in hand is untouched.)
    const mine = g.regions.filter((r) => r.owner === J && r.ctrl === J && r.vp > 0 && !r.cap).sort((a, b) => a.vp - b.vp || a.id - b.id).slice(0, 2);
    expect(mine.length).toBe(2);
    for (const r of mine) r.ctrl = 'USA';
    const card = parleyCard(g, 'USA')!;
    expect(card.rows[2].met).toBe(false);
    const now = card.rows[2].now;
    // eslint-disable-next-line no-console
    console.log(now);
    expect(now).toMatch(/^You are \d+ short; each place counts for the number beside it\. Taking back what you have lost would count: /);
    for (const r of mine) expect(now).toContain(`${r.name} (${r.vp})`);
    // (His own losses stand before the enemy's ground, and the enemy's ground named is what lies beside his or nearest his ports.)
    const [body, most] = now.split(' The place of its own that counts most is ');
    expect(body.indexOf('Taking back what you have lost')).toBeLessThan(body.indexOf('Of its own ground'));
    const named = [...body.slice(body.indexOf('Of its own ground')).matchAll(/([A-Z][^:,.(]*?) \((\d+)\)/g)].map((m) => m[1].trim());
    expect(named.length).toBeGreaterThan(0);
    const side = (id: string): boolean => id === J || (allied(g, id, J) && atWar(g, id, 'USA'));
    for (const nm of named) {
      const r = g.byName[nm];
      expect(r.owner).toBe('USA');
      expect(side(r.ctrl)).toBe(false);
      expect(r.nb.some((j) => side(g.regions[j].ctrl)) || r.seas.length > 0).toBe(true);
    }
    // (New York, Chicago and Detroit are no help to Japan: at most the one place that counts most is named, as such.)
    for (const far of ['New York', 'Chicago', 'Detroit']) expect(body).not.toContain(far);
    if (most) expect(most).toMatch(/^[^,]+ \(\d+\)\.$/);
  });

  it('6. the row YOU BESIEGE says where a storm can be ordered this month, and the odds the town\'s own card gives', () => {
    // (A siege set up by hand on a copy and read back in: one army of his stands in the field of an enemy town beside
    // it, a town with a garrison inside where there is one. Thirteen won attacks of this opening made no siege.)
    const g = game();
    const enemy = (id: string): boolean => atWar(g, J, id);
    let laid = -1;
    for (const want of ['garrison', 'any'] as const) {
      for (const c of g.corps) {
        if (laid >= 0 || c.dead || c.nat !== J || c.ap <= 0 || !g.regions[c.reg].units.includes(c)) continue;
        const to = g.regions[c.reg].nb.map((j) => g.regions[j]).find((r) => enemy(r.ctrl) && !r.units.length && (want === 'any' || (r.garr ?? []).some((k) => !k.dead)));
        if (!to) continue;
        g.regions[c.reg].units.splice(g.regions[c.reg].units.indexOf(c), 1);
        c.reg = to.id; to.units.push(c);
        laid = to.id;
      }
    }
    expect(laid).toBeGreaterThanOrEqual(0);
    TC().load(saveGame(g));
    TC().r2Ship(SHIP);
    const w = game(), tip = todo(`siege:${laid}`)?.tip ?? '';
    // (Germany, December 1941, read on the night of 26 December 2026: one town in two rows. A storm his staff calls safe is told
    // by the row of the ground he could take, and there alone.)
    if (!tip) {
      const o = stormOutlook(w, laid)!, ground = (TC().view().todo as { t: string; tip: string }[]).find((r) => r.t === 'GROUND YOU COULD TAKE THIS MONTH');
      expect(whyNotStormTown(w, laid)).toBeNull();
      expect(o.chance).toBeGreaterThanOrEqual(SURE);
      expect(ground?.tip).toMatch(new RegExp(` at [^.]*\\b${w.regions[laid].name}\\b| and \\d+ more places`));
      return;
    }
    expect(todo(`siege:${laid}`)?.t).toMatch(/^YOU BESIEGE /);
    // (A town that ships still feed is not told to be starved: 26 December 2026.)
    const fed = siegeView(w, laid)!;
    expect(tip).toContain(fed.bySea || fed.byBook ? 'To storm it, click to select your army there' : 'Starve it out, or storm it');
    const offer = / A storm can be ordered this month at (.+)\.$/.exec(tip);
    if (whyNotStormTown(w, laid) === null) {
      // (The odds are the town's own card's: stormOutlook.)
      const o = stormOutlook(w, laid)!;
      expect(offer).not.toBeNull();
      expect(offer![1]).toContain(`${w.regions[laid].name}, with a chance of about ${Math.round(o.chance * 100)}%`);
    } else expect(offer).toBeNull();
    // eslint-disable-next-line no-console
    console.log(tip, '|', whyNotStormTown(w, laid));
  });

  it('7. a march into empty ground says what stands beside it and the road back, and the probe offer says what it costs the attack', () => {
    const g = game();
    const mine = (TC().view().corps as { id: number; nat: string; canOrder: boolean }[]).filter((c) => c.nat === J && c.canOrder);
    let seen = 0, probes = 0;
    for (const c of mine) {
      for (const r of ((TC().reach([c.id]) as { regions?: { id: number; take?: boolean; attack?: boolean }[] } | null)?.regions ?? [])) {
        if (r.take && seen < 3) {
          const look = TC().takeOutlook([c.id], r.id) as { prize: string; going: number[] } | null;
          if (!look) continue;
          seen++;
          // (What his reports show beside it: every corps counted is one he knows, in an enemy province beside the place.)
          const beside = /Your reports show (\d+|no) enemy corps beside it/.exec(look.prize);
          expect(beside).not.toBeNull();
          const there = g.regions[r.id].nb.filter((j) => atWar(g, J, g.regions[j].ctrl)).reduce((n, j) => n + g.corps.filter((k) => !k.dead && k.reg === j && atWar(g, J, k.nat)).length, 0);
          expect(beside![1] === 'no' ? 0 : Number(beside![1])).toBeLessThanOrEqual(there);
          // (The road back: the ground of his side beside it, by name, and whether supplies reach it today.)
          const back = g.regions[r.id].nb.map((j) => g.regions[j]).filter((q) => q.ctrl === J || allied(g, q.ctrl, J));
          expect(back.length).toBeGreaterThan(0);
          expect(look.prize).toMatch(back.length === 1 ? /The only road back from it runs through / : /The road back from it runs through /);
          expect(look.prize).toContain(back[0].name);
          expect(look.prize).toMatch(/(Supplies reach .+ today|No supplies reach that ground today)\./);
          // eslint-disable-next-line no-console
          if (seen === 1) console.log(look.prize);
        }
        if (r.attack && probes < 1) {
          const card = TC().previewAttack([c.id], r.id, true) as { soften?: { probe?: { text: string; ok: boolean } } | null } | null;
          const probe = card?.soften?.probe;
          if (!probe?.ok) continue;
          probes++;
          expect(probe.text).toContain('A corps that probes may not have the moves left to attack this month');
          expect(probe.text).toContain('probe with a corps you will not send in, in the month you attack.');
          // eslint-disable-next-line no-console
          console.log(probe.text);
        }
      }
    }
    expect(seen).toBeGreaterThan(0);
    expect(probes).toBe(1);
    // (The row for open ground says the same of what stands beside it, and where the road back is read.)
    const open = (TC().view().todo as { t: string; tip: string }[]).find((x) => /^THE ROAD TO .+ IS OPEN$|^ENEMY GROUND LIES OPEN$/.test(x.t));
    if (open) {
      expect(open.tip).toMatch(/Your reports show (\d+|no) enemy corps beside it/);
      expect(open.tip).toMatch(/(No supplies would reach an army at .+: one that stays there goes hungry and loses men|Supplies would follow it to .+)\. The march's own card names the road back\./);
    }
  });
});
