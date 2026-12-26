// Release 2: THE NEXT AIM FOLLOWS HIS CAMPAIGN (the campaign playtest of 24 December 2026, third round, finds 8 and
// 10). "A bigger army is the most common aim in six of eight wars"; Italy with no enemy left had 21 corps with nothing
// to do and read "NEXT AIM: BUILD AT HOME", with Athens and Cairo on its own campaign's page; an aim laid in a lull
// stood on while a great war opened; and "3 DIVISIONS SHORT OF YOUR GOAL ... Open BUILD to raise more" stood on the
// list with fewer months left than a corps takes to raise.
//
// What is pinned here, through the doorway the 3D game uses where a screen is read and on the rules alone where a
// position has to be built: with no enemy the aim is the place his own campaign names, with who holds it, who a war
// there would bring in and the way there; it never tells him to go to war, goes on when he does, and is not made
// again once he let it pass; a new front with a great power sets a quiet aim aside, once, and the next aim lies on
// that front; troops cut off, a bulge in the front and a league are aims, each with an end that is judged; more
// divisions and one more building are laid only where nothing else is; and the row for divisions still short goes
// where no order given today would arrive in time, with the months read from the game.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { AIMS, AIM_LEFT, AIM_NEWS, aimOnlyLeft, aimView, judgeAims, layAim } from '../src/campaign/aims';
import { specOf } from '../src/campaign/economy';
import { allied, atWar, setWar } from '../src/campaign/game';
import { goalChecks, goalOf } from '../src/campaign/goals';
import { guarantorsOf } from '../src/campaign/guarantees';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface View { todo: { k: string; t: string; tip: string }[]; date: string }
interface Section { heading: string; text: string; rows: { title: string; lines: string[] }[] }
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const view = (): View => TC().view() as View;
const page = (): Section[] => (TC().page('goals') as { sections: Section[] }).sections;
const listed = (): string | undefined => view().todo.map((t) => t.t).find((t) => /NEXT AIM/.test(t));
const aimNews = (g: Game): string[] => g.headlines.filter((h) => h.text.includes(AIM_NEWS)).map((h) => h.text);

const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

function start(human: string, seed = 7, ship = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}
/** The war as changed by the test, taken up again through the doorway: the aim is judged and the next one laid there. */
function through(g: Game, ship = SHIP): void { TC().load(saveGame(g)); TC().r2Ship(ship); }
/** A province handed to a country: its defenders gone, that flag over it. */
function hand(g: Game, nat: string, r: Region): void {
  for (const c of g.corps) if (c.reg === r.id && !allied(g, c.nat, nat)) c.dead = true;
  r.units = r.units.filter((c) => !c.dead);
  if (r.garr) r.garr = r.garr.filter((c) => !c.dead);
  r.ctrl = nat;
}
/** The open aim is thrown away without a word and another laid, as if `row` had been the last. */
function after(g: Game, nat: string, row: string): ReturnType<typeof aimView> {
  g.flags['aim:row'] = AIMS.ladder.find((r) => r.id === row)!.n;
  for (const k of ['aim:open', 'aim:at', 'aim:need', 'aim:peace']) delete g.flags[k];
  g.flags['aim:end'] = 2;
  layAim(g, nat);
  return aimView(g, nat);
}
/** The open aim's clock has run out: it is judged, and the next one laid. */
function lapse(g: Game, nat: string): void { g.flags['aim:by'] = g.turn - 1; judgeAims(g, nat); layAim(g, nat); }

describe('the ladder', () => {
  it('has the four new rows under numbers of their own, and only the army and the building are chores', () => {
    const n = (id: string): number => AIMS.ladder.find((r) => r.id === id)!.n;
    expect([n('goal'), n('relief'), n('bulge'), n('friend')]).toEqual([13, 14, 15, 16]);
    expect(new Set(AIMS.ladder.map((r) => r.n)).size).toBe(AIMS.ladder.length);
    expect(AIMS.ladder.filter((r) => r.chore).map((r) => r.id).sort()).toEqual(['army', 'build']);
  });
});

describe('the campaign first', () => {
  it('Italy with no enemy: the aim is Athens, who holds it, who a war there brings in and the way; the war he chooses does not end it, and the town in his hands wins it', () => {
    start('ITA');
    let g = game();
    expect(g.nations.ITA.atWar).toEqual([]);
    expect(listed()).toBe('NEXT AIM: ATHENS');
    let a = aimView(g, 'ITA');
    expect([a.id, a.text, a.label]).toEqual(['goal', "Athens, which your short campaign asks for, is in your hands, or an ally's, by the end of August 1940.", "Athens in your hands or an ally's"]);
    expect(guarantorsOf(g, 'ITA', 'GRE').filter((x) => x.comes).map((x) => x.nat).sort()).toEqual(['FRA', 'UK']);
    expect(a.line).toMatch(/^In the hands of Greece, with \d+ divisions to your 43\. You are at peace with Greece: a war there brings (the United Kingdom and France|France and the United Kingdom) in\. By land it is \d marches, from [A-Z]\w+\.$/);
    // An offer in every place it is read, and never an order to go to war.
    const tip = view().todo.find((t) => /NEXT AIM/.test(t.t))!.tip;
    expect(tip).toContain('An offer, never a duty: nothing is lost by leaving it');
    expect(tip).not.toMatch(/declare|go to war|attack Greece/i);
    // He goes to war for it: the aim is not set aside by the war it is about.
    setWar(g, 'ITA', 'GRE');
    through(g);
    g = game(); a = aimView(g, 'ITA');
    expect([a.state, a.title]).toEqual(['open', 'Take Athens']);
    expect(a.line).toMatch(/^In the hands of Greece, and you are at war\. /);
    expect(aimNews(g)).toEqual(["Italy's next aim is set: Athens."]);
    hand(g, 'ITA', g.byName.Athens);
    through(g);
    expect(aimNews(game()).slice(0, 2)).toEqual(["Italy's next aim is set: Athens.", "Italy's next aim is won: Take Athens."]);
  }, 120000);

  it('a place he let pass is not offered again; the next one of his campaign is, and never one aim twice running', () => {
    start('ITA');
    const g = game(), told: string[] = [aimView(g, 'ITA').title];
    for (let i = 0; i < 12; i++) { lapse(g, 'ITA'); told.push(aimView(g, 'ITA').title); }
    expect(told.filter((t) => t === 'Athens')).toHaveLength(1);
    expect(g.flags[`aim:no:${g.byName.Athens.id}`]).toBe(1);
    expect(told.filter((t) => t === 'Cairo').length).toBeLessThanOrEqual(1);
    for (let i = 1; i < told.length; i++) expect(told[i]).not.toBe(told[i - 1]);
    expect(aimNews(g)).toContain(`Italy's next aim ${AIM_LEFT}: Athens.`);
  }, 120000);

  // (The newcomer's playtest of 26 December 2026: the clock ran out on "Athens" with four Italian corps next door to it.)
  it('but one his army stands beside when its months run out is no offer let pass: it can come round again', () => {
    for (const beside of [true, false]) {
      start('ITA');
      const g = game(), A = g.byName.Athens, next = A.nb.map((j) => g.regions[j]).find((r) => r.owner === 'GRE')!, c = g.corps.find((x) => x.nat === 'ITA' && x.kind === 'inf' && !x.dead)!;
      setWar(g, 'ITA', 'GRE');
      for (const id of g.nations.ITA.atWar) g.flags[`aim:vs:${id}`] = 1;
      if (beside) {
        hand(g, 'ITA', next);
        g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
        c.reg = next.id; next.units.push(c);
      }
      g.turn = g.flags['aim:laid'] + 30;
      judgeAims(g, 'ITA');
      expect(aimNews(g), String(beside)).toContain(`Italy's next aim ${AIM_LEFT}: Take Athens.`);
      expect(g.flags[`aim:no:${A.id}`], String(beside)).toBe(beside ? undefined : 1);
    }
  }, 120000);

  it('neutral America is not told of Paris, and a small country first gets a quiet aim, its bold campaign after', () => {
    start('USA');
    const u = game();
    expect(goalOf(u, 'USA', 'short')!.hold).toContain('Paris');
    for (let i = 0; i < 6; i++) { expect(aimView(u, 'USA').id).not.toBe('goal'); lapse(u, 'USA'); }
    start('ROM');
    const g = game();
    expect(aimView(g, 'ROM').title).toBe('New research');
    lapse(g, 'ROM');
    const a = aimView(g, 'ROM'), bold = goalChecks(g, 'ROM', goalOf(g, 'ROM', 'bold')!).filter((c) => !c.done).map((c) => c.label);
    expect(a.id).toBe('goal');
    expect(bold).toContain(a.title);
    expect(a.text).toMatch(/^[A-Z].*, which your bold campaign asks for, is under your flag by the end of [A-Z]\w+ \d{4}\.$/);
    // The bold campaign is an offer: one of its places let pass, and none of them is offered again.
    const seen: string[] = [];
    for (let i = 0; i < 10; i++) { lapse(g, 'ROM'); seen.push(aimView(g, 'ROM').id); }
    expect(g.flags['aim:no:bold']).toBe(1);
    expect(seen).not.toContain('goal');
    expect(AIMS.goal).toEqual({ marches: 4, most: 2, first: true, last: 12 });
  }, 180000);
});

describe('a great war opens', () => {
  it('Germany: a quiet aim gives way, once, to the war over the new border, and the next aim lies there', () => {
    start('GER');
    const g = game(), sov = g.nations.SOV;
    for (const r of g.regions) if (r.ctrl === 'POL') hand(g, 'GER', r);
    g.nations.POL.alive = false;
    // (his army of the east stands on the new border)
    const edge = g.regions.filter((r) => r.ctrl === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'SOV'));
    expect(edge.length).toBeGreaterThan(0);
    let divs = 0;
    const all = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort').reduce((n, c) => n + c.divs, 0);
    for (const c of g.corps) {
      if (c.nat !== 'GER' || c.dead || c.kind === 'fort' || divs > all / 2) continue;
      g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
      c.reg = edge[c.id % edge.length].id; g.regions[c.reg].units.push(c); divs += c.divs;
    }
    let a = after(g, 'GER', 'theatre');
    expect(g.regions[a.place]?.ctrl).not.toBe('SOV');
    setWar(g, 'GER', 'SOV');
    judgeAims(g, 'GER');
    expect(g.flags['aim:open']).toBeUndefined();
    expect(g.flags['aim:end']).toBe(4);
    const line = aimNews(g)[aimNews(g).length - 1];
    expect(line).toBe(`Germany's next aim "${a.title}" is set aside: the war with the Soviet Union comes first.`);
    // (the war stops a run of quiet months by itself: the aim's line adds no stop of its own)
    expect(aimOnlyLeft([line, "Germany's next aim is set: Take Lwow."])).toBe(true);
    expect(g.flags['aim:won'] ?? 0).toBe(0);
    layAim(g, 'GER');
    a = aimView(g, 'GER');
    expect(a.state).toBe('open');
    expect(['take', 'capital', 'road', 'theatre', 'bulge']).toContain(a.id);
    expect(g.regions[g.flags['aim:at']].ctrl).toBe('SOV');
    // Told once: the same front sets nothing more aside.
    expect(g.flags['aim:vs:SOV']).toBe(1);
    a = after(g, 'GER', 'research');
    judgeAims(g, 'GER');
    expect(g.flags['aim:open']).toBe(1);
    // Peace with it wipes the mark: another war with it is news again.
    g.nations.GER.atWar = g.nations.GER.atWar.filter((x) => x !== 'SOV');
    sov.atWar = sov.atWar.filter((x) => x !== 'GER');
    expect(atWar(g, 'GER', 'SOV')).toBe(false);
    after(g, 'GER', 'research');
    expect(g.flags['aim:vs:SOV']).toBeUndefined();
  }, 120000);
});

describe('aims the map offers', () => {
  it('troops cut off: relieve them, won when they are fed again, gone without a word when none is left', () => {
    start('ITA');
    const g = game();
    setWar(g, 'ITA', 'UK');
    const isle = g.corps.find((c) => c.nat === 'ITA' && !c.dead && c.kind !== 'fort' && g.regions[c.reg].overseas && g.regions[c.reg].seas.length > 0 && g.regions[c.reg].units.filter((x) => x.nat === 'ITA').length <= 2)!;
    expect(isle).toBeDefined();
    const r = g.regions[isle.reg], here = r.units.filter((c) => c.nat === 'ITA');
    for (const j of r.nb) hand(g, 'UK', g.regions[j]);
    g.supply.ITA = new Uint8Array(g.regions.length) as unknown as Game['supply'][string];
    for (const c of here) c.supplied = false;
    if (r.nb.length) { const foe = g.corps.find((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort')!; g.regions[foe.reg].units = g.regions[foe.reg].units.filter((x) => x !== foe); foe.reg = r.id; r.units.push(foe); g.flags.sieges = 1; }
    let a = after(g, 'ITA', 'research');
    expect(a.id).toBe('relief');
    expect(a.title).toMatch(/^Relieve /);
    expect(a.left).toBe(4);
    expect(a.line).toMatch(/cut off there/);
    for (const c of here) c.supplied = true;
    r.units = r.units.filter((c) => c.nat === 'ITA');
    expect(judgeAims(g, 'ITA')).toMatchObject({ won: true });
    for (const c of here) c.supplied = false;
    g.flags['aim:open'] = 1; delete g.flags['aim:end'];
    r.units = [];
    expect(judgeAims(g, 'ITA')).toBeNull();
    a = aimView(g, 'ITA');
    expect(a.state).toBe('none');
  }, 120000);

  it('a league with a neighbour that says yes today, and not one his own goal row asks for already', () => {
    let found: { nat: string; title: string; g: Game; line: string } | null = null;
    for (const nat of ['HUN', 'YUG', 'BUL', 'SWE', 'NOR']) {
      start(nat);
      const g = game();
      g.flags['aim:no:bold'] = 1;
      const a = after(g, nat, 'research');
      if (a.id === 'friend') { found = { nat, title: a.title, g, line: a.line }; break; }
    }
    expect(found).not.toBeNull();
    const { nat, g } = found!;
    expect(found!.title).toMatch(/^A league with /);
    expect(found!.line).toMatch(/^It says yes today: open DIPLOMACY/);
    const other = Object.values(g.nations).find((n) => n.capital === g.flags['aim:at'])!;
    expect(goalOf(g, nat, 'short')?.league ?? []).not.toContain(other.id);
    (g.nations[nat] as { league?: boolean }).league = true; (other as { league?: boolean }).league = true;
    expect(judgeAims(g, nat)).toMatchObject({ won: true });
  }, 240000);

  // (The small countries' playtest of 25 December 2026: Yugoslavia read "A league with Ireland".)
  it('and never with a country far off: its neighbours, theirs, and those on a sea of its own coast', () => {
    const told: string[] = [];
    for (const nat of ['HUN', 'YUG', 'BUL', 'GRE', 'SWE', 'NOR']) {
      start(nat);
      const g = game();
      if (!g.nations[nat]) continue;
      g.flags['aim:no:bold'] = 1;
      if (after(g, nat, 'research').id !== 'friend') continue;
      const other = Object.values(g.nations).find((n) => n.capital === g.flags['aim:at'])!, home = g.regions.filter((r) => r.ctrl === nat);
      const seas = new Set(home.flatMap((r) => r.seas)), round = new Set(home.flatMap((r) => r.nb.flatMap((j) => [j, ...g.regions[j].nb])));
      told.push(`${nat} ${other.id} ${g.regions.some((r) => r.ctrl === other.id && (round.has(r.id) || r.seas.some((z) => seas.has(z))))}`);
    }
    expect(told.length).toBeGreaterThan(1);
    expect(told.filter((x) => !x.endsWith('true'))).toEqual([]);
  }, 240000);

  it('the province that juts into his front: more than half the ground round it is his', () => {
    start('GER');
    const g = game(), nat = 'GER';
    // (a Polish province with its neighbours handed over, one left behind it)
    const juts = g.regions.find((r) => r.ctrl === 'POL' && r.nb.length >= 4 && r.nb.every((j) => ['GER', 'POL'].includes(g.regions[j].ctrl)) && !r.cap)!;
    const back = juts.nb.find((j) => g.regions[j].ctrl === 'POL')!;
    for (const r of g.regions) if (r.ctrl === 'POL' && r.id !== juts.id && r.id !== back) hand(g, nat, r);
    for (const c of g.corps.filter((x) => x.nat === nat && !x.dead && x.kind !== 'fort').slice(0, 8)) {
      g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
      const to = juts.nb.find((j) => j !== back)!;
      c.reg = to; g.regions[to].units.push(c);
    }
    for (const c of juts.units.slice(1)) c.dead = true;
    juts.units = juts.units.slice(0, 1);
    // (With a fair attack to make he is offered the town he can take: here no attack is called fair, and he stands on the defence.)
    const fair = AIMS.take.odds;
    AIMS.take.odds = 1000;
    for (const k of ['short', 'long']) g.flags[`goal:${k}`] = 1; // (nor has his campaign a place left to name)
    const a = after(g, nat, 'theatre');
    AIMS.take.odds = fair;
    expect(a.id).toBe('bulge');
    expect(a.title).toMatch(/^The bulge at /);
    expect(a.line).toMatch(/Your side holds \d of the \d provinces round it: taken, it leaves you a shorter line to hold\.$/);
  }, 120000);

  it('more divisions and one more building are laid only where nothing else is, and for six months or as long as a corps takes', () => {
    start('GRE');
    const g = game(), ids: string[] = [];
    for (let i = 0; i < 12; i++) { lapse(g, 'GRE'); ids.push(aimView(g, 'GRE').id); }
    const chores = ids.filter((id) => id === 'army' || id === 'build').length;
    expect(chores).toBeLessThan(ids.length / 2);
    for (const id of ['army', 'build']) expect(AIMS.ladder.find((r) => r.id === id)!.months).toBe(6);
    const army = after(g, 'GRE', 'trade');
    if (army.id === 'army') expect(army.left).toBe(Math.max(6, specOf(g, 'inf')!.months + 1));
  }, 120000);
});

describe('divisions a goal still lacks, with no time left to raise them', () => {
  it('Sweden: the row stands while a corps begun today arrives in time, and goes when it would not; the page says why', () => {
    // (Without Quick building, by which a corps of infantry takes one month: nothing is ever ordered too late by it.)
    const slow = SHIP.filter((id) => id !== 'quickbuildrule');
    start('SWE', 7, slow);
    const goal = goalOf(game(), 'SWE', 'short')!, months = specOf(game(), 'inf')!.months;
    const at = (left: number): Game => { const g = game(); g.turn = goal.until! + 1 - left; g.flags['goal:trade'] = 0; return g; };
    const row = (): string | undefined => view().todo.map((t) => t.t).find((t) => /SHORT OF YOUR GOAL/.test(t));
    const line = (): string => page()[0].rows.find((r) => /divisions/.test(r.title))!.lines[0];
    through(at(months), slow);
    expect(row()).toBe('3 DIVISIONS SHORT OF YOUR GOAL');
    expect(line()).toMatch(/3 more to raise\. Open .* to raise them\.$/);
    through(at(months - 1), slow);
    // (the short campaign's divisions are past ordering: the list goes on to the long one's, which has years left)
    const now = view().todo.find((t) => /SHORT OF YOUR GOAL/.test(t.t));
    if (now) expect(now.tip).toMatch(/^The long campaign, /);
    expect(line()).toMatch(/ 3 short\. It is too late to raise them: an infantry corps takes .*, and this is decided /);
    // On order and due in time: nothing is left to press either.
    const g = game();
    g.nations.SWE.queue.push({ id: g.nextBuild++, what: 'corps', kind: 'inf', divs: 3, name: 'XI Corps', region: g.nations.SWE.capital, ordered: g.turn - 1, eta: g.turn + 1, cost: 1 } as Game['nations'][string]['queue'][number]);
    through(g, slow);
    expect(line()).toMatch(/ 3 short\. They are on order already, and arrive in time\.$/);
  }, 120000);
});
