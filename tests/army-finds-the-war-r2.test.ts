// AN ARMY THAT FINDS THE WAR (release 2; the playtests of 26 December 2026: whole campaigns, find 1, and late wars, finds A
// and H). Germany's ATTACK ALL left Warsaw for safer ground and Poland stood into 1940; a Soviet front stood still for 30
// months at five to one, and the list never named the good attack that was the player's to call; America's army sat at home
// for 23 months with Japan the only enemy left, and the list had no word for it.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { atWar, computeSupply, placeName, removeCorps } from '../src/campaign/game';
import { RING, attacksNow, readAgain } from '../src/campaign/goodattacks';
import { SHORE_RISK } from '../src/campaign/goodshores';
import { quietRowClass } from '../src/campaign/quiet';
import { advanceMarches, farGround, marchOf, orderMarch } from '../src/campaign/marches';
import { planReserves } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { AIM_NEAR, SEA_CAMPS, SEA_CAMP_FAR, SEA_IDLE, aimFar, planSea } from '../src/campaign/seareserves';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { STILL, boldest } from '../unreal/TheaterCommand/Rules/moves-around';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const text = (): string => (TC().save() as { text: string }).text;
const war = (): Game => loadGame(text())!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): { ok: boolean; note: string } => { const d = TC().act(what, -1) as { ok: boolean; note: string }; return { ok: d.ok, note: d.note }; };
const row = (t: RegExp): Todo | undefined => (TC().view() as { todo: Todo[] }).todo.find((r) => t.test(r.t));
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

function open(name: string, change: (g: Game) => void = () => {}): Game {
  TC().load(read(`Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP);
  const g = war(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return war();
}

describe('the enemy\'s capital on the list of attacks', () => {
  /** Germany's war with Poland by the button alone, to the month that opens after `months` of it. */
  const poland = (seed: number, months: number): Game => {
    TC().start({ human: 'GER', seed, view: 'grand' });
    for (let m = 0; m < months; m++) { for (let n = 0; n < 8; n++) if (!act('strike:all').ok) break; act('moves:send'); TC().endMonth(); }
    return war();
  };

  it('stands first with everyone beside it, says what that leaves open for a month, and goes out with the button', () => {
    const g = poland(1, 1), w = g.byName.Warsaw, list = attacksNow(g), x = list[0];
    expect([w.ctrl, x.at, x.what, x.sure, x.prize]).toEqual(['POL', w.id, 'attack', true, true]);
    expect(list.some((y) => y !== x && y.sure)).toBe(true);
    // Everyone beside the capital, as far as there is room; and nobody of them in a second attack.
    expect(x.corps.length).toBeGreaterThanOrEqual(5);
    expect(new Set(list.flatMap((y) => y.corps)).size).toBe(list.flatMap((y) => y.corps).length);
    expect(x.bare.length).toBeGreaterThan(0);
    expect(x.bare.some((j) => g.regions[j].nb.includes(g.nations.GER.capital))).toBe(false);
    expect(readAgain(g, x)).toMatchObject({ at: w.id, sure: true, prize: true });
    const said = page().sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!.rows.find((r) => r.title.startsWith('Warsaw'))!;
    expect(said.lines).toContain(`It leaves ${x.bare.map((j) => g.regions[j].name).join(' and ')} open to the enemy for a month. Your staff takes that risk for Poland's capital.`);
    expect(act('strike:all').note).toMatch(/Warsaw/);
    expect(war().byName.Warsaw.units.some((c) => c.nat === 'GER' && !c.dead)).toBe(true);
  }, 60000);

  it('keeps the army round it while its storm stands well: no other attack takes a corps of the ring', () => {
    const g = poland(4, 1), w = g.byName.Warsaw, ring = new Set(w.units.filter((c) => c.nat === 'GER' && !c.dead).map((c) => c.id)), list = attacksNow(g);
    const storm = list.find((x) => x.what === 'storm' && x.at === w.id)!;
    expect(ring.size).toBeGreaterThan(0);
    expect(storm.chance).toBeGreaterThanOrEqual(RING);
    expect(list.filter((x) => x !== storm).flatMap((x) => x.corps).filter((id) => ring.has(id))).toEqual([]);
    expect(list.length).toBeGreaterThan(1);
  }, 60000);
});

describe('a front that stands still while a good attack of his own waits', () => {
  /** The Soviet Union of December 1941, its sure attacks made, the open ground taken and the front counted as still for `months`. */
  const still = (months: number): Game => {
    open('feel3-sov-dec1941');
    for (let n = 0; n < 8; n++) if (!act('strike:all').ok) break;
    act('walkin:all');
    const s = JSON.parse(text()) as { flags: { todoStood?: Record<string, number> } };
    s.flags.todoStood = { ...s.flags.todoStood, still: months };
    TC().load(JSON.stringify(s)); TC().r2Ship(SHIP);
    return war();
  };

  it('names it on the list each month from the third on, with a button of its own at the head of the page', () => {
    const g = still(STILL.from + 1), x = boldest(g)!;
    expect(x.sure).toBe(false);
    expect(Math.round(x.chance * 100)).toBeGreaterThanOrEqual(STILL.bold * 100);
    const name = g.regions[x.at].name, pct = Math.round(x.chance * 100), r = row(/^YOUR FRONT STANDS STILL$/)!;
    expect(r.k).toBe('page:moves');
    expect(r.tip).toContain(`Your front has stood still for four months, and your best attack waits for your word: ${x.what === 'storm' ? 'a storm on ' : ''}${name}, about ${pct}%, with ${x.corps.length} corps against `);
    expect(quietRowClass(r).id).toBe('still');
    const press = page().top[0];
    expect([press.label, press.act, press.ok]).toEqual([`${x.what === 'storm' ? 'STORM' : 'ATTACK'} ${name.toUpperCase()}, ${pct}%`, `strike:${x.what === 'storm' ? 's' : 'a'}${x.at}`, true]);
    const before = war().corps.filter((c) => x.corps.includes(c.id)).map((c) => c.ap);
    expect(act(press.act).ok).toBe(true);
    expect(war().corps.filter((c) => x.corps.includes(c.id)).map((c) => c.ap)).not.toEqual(before);
  }, 60000);

  it('has neither before the third month', () => {
    still(STILL.from - 1);
    expect(row(/^YOUR FRONT STANDS STILL$/)).toBeUndefined();
    expect(page().top.some((b) => /^strike:[as]\d/.test(b.act))).toBe(false);
  }, 60000);
});

describe('an army with no enemy near it and no front that wants it', () => {
  /** America, September 1943, with nobody left to fight on any front and the sea its own. */
  const alone = (change: (g: Game) => void = () => {}): Game => open('feel7-usa-sep1943', (g) => {
    for (const n of Object.values(g.nations)) if (atWar(g, 'USA', n.id)) {
      n.air = 0;
      g.fleets = g.fleets.filter((f) => f.nat !== n.id); g.airFleets = g.airFleets.filter((f) => f.nat !== n.id);
      for (const c of g.corps.filter((x) => x.nat === n.id && !g.regions[x.reg].cap)) removeCorps(g, c);
    }
    change(g);
  });
  const FAR = /^YOUR ARMY IS FAR FROM THE WAR$/;

  it('has a row that names a harbour and the shores in reach from it, and one press sends it there', () => {
    const g = alone(), p = planSea(g, planReserves(g))!, camps = p.goals.filter((x) => x.gather);
    expect(p.idle.length).toBeGreaterThanOrEqual(SEA_IDLE);
    expect(camps.length).toBeGreaterThan(0);
    expect(camps.length).toBeLessThanOrEqual(SEA_CAMPS);
    for (const x of camps) {
      expect(x.gather!.length).toBeGreaterThan(0);
      expect(x.gather!.every((j) => atWar(g, 'USA', g.regions[j].ctrl))).toBe(true);
      expect(x.last).toBeLessThanOrEqual(SEA_CAMP_FAR);
      expect(x.risk).toBeLessThan(SHORE_RISK);
    }
    const n = camps.reduce((q, x) => q + x.send.length, 0), r = row(FAR)!, at = camps.map((x) => g.regions[x.front.region].name);
    expect(r.k).toBe('page:moves');
    // (With the way to an enemy overseas switched on, row wayover, it names the crossing that leads to the enemy himself.)
    expect(r.tip).toMatch(/^\d+ of your \d+ divisions stand where no enemy is, .+, and no front is short of them\. Your staff sees a way to Germany itself: from .+ to .+ marches from Berlin\.(?: You cannot see yet who holds .+\.)? Open MOVE THE ARMY: MAKE THIS THE PLAN gathers five corps there at one press\.$/);
    act('wayoverrule:off');
    expect(row(FAR)!.tip).toMatch(/^\d+ of your \d+ divisions stand where no enemy is, most of them at Washington, .+, and no front is short of them\. Your ships could bring \d+ corps to .+\. From there a landing can reach \d+ shores held by Germany, .+ among them\. Open MOVE THE ARMY and send them at one press\.$/);
    expect(quietRowClass(r).id).toBe('faraway');
    const s = page().sections.find((x) => x.heading === 'GATHER FOR A LANDING')!;
    expect(s.rows.map((x) => x.title)).toEqual(camps.map((x, i) => `${at[i]}  \u00B7  ${x.send.length} corps`));
    expect(page().top.find((b) => b.act === 'moves:sea')!.label).toBe(`SHIP ${n} CORPS OUT`);
    expect(act('moves:sea').note).toMatch(new RegExp(`^${n} corps go by sea to `));
    // Those that wait on the quay have the places of the month to come: a second press at most, and the ships are full.
    const more = act('moves:sea'), sent = war();
    expect(more.ok ? Number(/^(\d+) corps go /.exec(more.note)![1]) : 0).toBeLessThan(n);
    expect(planSea(sent, planReserves(sent))?.goals.some((x) => x.gather) ?? false).toBe(false);
    expect(row(FAR)).toBeUndefined();
  }, 60000);

  // (The night playtest of 26 December 2026: America at war with Germany alone, January 1941. The only ground worth a guard was
  // Hong Kong, beside a Japan that might be next, so its ten corps were told that they need ships and never where to go.)
  it('has it too where the only border to look at is one at peace; and in peace nobody is shipped anywhere', () => {
    const g = alone(), plan = planReserves(g)!, eve = { ...plan, goals: [], now: { ...plan.now, eve: true, fronts: plan.now.fronts.map((f) => ({ ...f, war: false })) } };
    const p = planSea(g, eve)!;
    expect(p.goals.length).toBeGreaterThan(0);
    expect(p.goals.every((x) => !!x.gather)).toBe(true);
    for (const n of [...g.nations.USA.atWar]) { g.nations[n].atWar = g.nations[n].atWar.filter((x) => x !== 'USA'); }
    g.nations.USA.atWar = [];
    expect(planSea(g, { ...eve, now: { ...eve.now } })).toBeNull();
  }, 60000);

  it('names the shore nearest to his next aim first, and says so', () => {
    const g = alone((x) => { const paris = x.byName.Paris; Object.assign(x.flags, { 'aim:open': 1, 'aim:at': paris.id }); if (!atWar(x, 'USA', paris.ctrl)) paris.ctrl = 'GER'; });
    const camp = planSea(g, planReserves(g))!.goals.find((x) => x.gather && x.gather.length > 3)!, paris = g.byName.Paris;
    const far = (id: number): number => Math.hypot(g.regions[id].x - paris.x, g.regions[id].y - paris.y), near = [...camp.gather!].sort((a, b) => far(a) - far(b))[0];
    const lines = page().sections.find((x) => /^GATHER FOR (?:A|ANOTHER) LANDING$/.test(x.heading))!.rows.find((x) => x.title.startsWith(g.regions[camp.front.region].name))!.lines.join(' ');
    expect(lines).toContain(`, ${placeName(g.regions[near].name)}, `);
    expect(lines).toContain(` among them, and ${placeName(g.regions[near].name)} is the nearest to Paris.`);
  }, 60000);

  // (The night playtest of 26 December 2026: America's aim was Rome, and with Sardinia in its hands the page gathered four corps on an
  // island off Sumatra, three months away, since most shores of all were in reach of it. "Medan is the nearest to Rome.")
  it('gathers where a landing brings it nearer to his next aim, and calls no far shore the nearest to it', () => {
    const aimed = (at: number) => alone((x) => { Object.assign(x.flags, { 'aim:open': 1, 'aim:at': at }); });
    const camps = (g: Game) => planSea(g, planReserves(g))!.goals.filter((x) => x.gather), said = (): string => page().sections.find((x) => /^GATHER FOR (?:A|ANOTHER) LANDING$/.test(x.heading))!.rows.map((x) => x.lines.join(' ')).join(' ');
    const free = alone(), aim = free.byName.Rome.id, rome = aimed(aim);
    expect(atWar(rome, 'USA', rome.regions[aim].ctrl)).toBe(true);
    expect(camps(rome).length).toBeGreaterThan(0);
    for (const x of camps(rome)) expect(x.gather!.some((id) => aimFar(rome, aim, id) <= AIM_NEAR)).toBe(true);
    expect(said()).toContain('Rome, ');
    // Without that aim it gathers elsewhere, where more of the enemy's shores are in reach; and so it does for an aim no landing comes near.
    expect(camps(free).map((x) => x.front.region)).not.toEqual(camps(rome).map((x) => x.front.region));
    // An aim no landing comes near (here a harbour of America's own, given to the enemy) changes nothing, and no shore is called the nearest to it.
    const lone = free.regions.map((r) => r.id).filter((id) => free.regions[id].seas.length && !free.regions[id].cap && camps(free).concat(camps(rome)).every((x) => x.gather!.every((s) => aimFar(free, id, s) > 3 * AIM_NEAR)))[0];
    const far = alone((x) => { x.regions[lone].ctrl = rome.regions[aim].ctrl; Object.assign(x.flags, { 'aim:open': 1, 'aim:at': lone }); });
    expect(atWar(far, 'USA', far.regions[lone].ctrl)).toBe(true);
    expect(camps(far).map((x) => x.front.region)).toEqual(camps(free).map((x) => x.front.region));
    expect(said()).not.toContain('is the nearest to');
  }, 60000);

  it('is no such army where the enemy stands across the water: Britain, November 1940', () => {
    const g = open('feel3-uk-nov1940'), p = planSea(g, planReserves(g));
    expect(p?.goals.some((x) => x.gather) ?? false).toBe(false);
    expect(row(FAR)).toBeUndefined();
    expect(page().sections.some((x) => x.heading === 'GATHER FOR A LANDING')).toBe(false);
  }, 60000);

  it('without a ship it reads what would carry it', () => {
    alone((g) => { g.nations.USA.sealift = 0; });
    expect(row(FAR)).toBeUndefined();
    expect(row(/^YOUR ARMY HAS NO SHIPS$/)!.tip).toMatch(/^\d+ of your \d+ divisions stand where no road leads to the front, most of them at Washington, .+, and you have no troopships\. Troopships built at .+ would take them over the sea: order them under BUILD\.$/);
  }, 60000);
});

describe('corps on their way to a front that is gone', () => {
  // (The newcomer's night of 26 December 2026: Germany gave in in November 1944, and ten American corps marched on for up to eight months
  // to Oslo, Stettin and Liege, with Japan the only enemy left.)
  it('halt and wait for orders, told in one line; a march of his own goes on', () => {
    const g = open('feel4-ger-dec1941');
    // (Three far from a place at the front, with no moves left this month, so that each keeps the order.)
    const far = (to: number): Corps[] => g.corps.filter((c) => !c.dead && c.nat === 'GER' && c.kind === 'inf' && c.town === undefined && !c.job && c.joint === undefined && (farGround(g, c).get(to)?.cost ?? 0) > 8).slice(0, 3);
    const to = planReserves(g)!.now.fronts.filter((f) => f.war).map((f) => f.region).find((r) => far(r).length === 3)!, three = far(to);
    expect(three).toHaveLength(3);
    const [own, ...sent] = three;
    for (const c of three) { c.ap = 0; expect(orderMarch(g, c, to, c !== own)).toMatchObject({ kept: true, why: '' }); }
    const text = saveGame(g), go = (gone: boolean): { told: string[]; marching: number[] } => {
      const h = loadGame(text)!;
      if (gone) for (const r of h.regions) if (atWar(h, 'GER', r.ctrl)) r.ctrl = 'GER';
      for (const c of h.corps) c.ap = c.apMax;
      const told = advanceMarches(h).told.map((x) => x.note);
      return { told, marching: [...sent, own].map((c) => h.corps.find((x) => x.id === c.id)!).filter((c) => marchOf(h, c) >= 0 || c.reg === to).map((c) => c.id) };
    };
    expect(go(false).told.join(' ')).not.toContain('no enemy is left near there');
    expect(go(false).marching).toHaveLength(3);
    const over = go(true), line = over.told.filter((x) => x.includes('no enemy is left near there'));
    expect(line).toHaveLength(1);
    expect(line[0]).toBe(`2 of your corps have halted on their marches to ${g.regions[to].name}: no enemy is left near there. They wait for orders.`);
    expect(over.marching).toEqual([own.id]);
  }, 60000);
});
