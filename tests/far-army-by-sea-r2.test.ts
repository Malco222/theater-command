// AN ARMY FAR FROM THE WAR, AND A FRONT NO SUPPLIES REACH (release 2; the newcomer's playtest of 26 December 2026, America by hand).
// SEND THEM UP marched two American corps through Siberia to China's front, where nothing from America came: both starved. And when
// Germany gave in, 28 corps in Europe had a road to a front on the Amur, more than six months away, so no ship was ever offered them.
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, atWar, computeSupply, removeCorps } from '../src/campaign/game';
import { SEA_SPARES, advanceMarches, farGround, marchMonths, marchOf, orderSeaMarch, planSeaMarch } from '../src/campaign/marches';
import { CAMP_WAITS, settleStands } from '../src/campaign/round';
import { RESERVE_FAR, planReserves, reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { seaMarchTo } from '../src/campaign/seamarch';
import { planSea, sendSea } from '../src/campaign/seareserves';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel7-far-uk-apr1942.save.json', import.meta.url), 'utf8') as string;
/** Britain on the whole world, April 1942: at war with Germany, Italy, Japan and Thailand, China and the Soviet Union beside it. */
const britain = (): Game => loadGame(SAVE)!;
const put = (g: Game, at: string, n: number): Corps[] => Array.from({ length: n }, (_, i) => addCorps(g, 'UK', `${at} ${i + 1}`, 'inf', 3, g.byName[at].id, {}));

describe('an ally\'s front no supplies of his reach', () => {
  it('is no front of his: nobody is sent to it, and his own ground stays one', () => {
    const g = britain(), cs = put(g, 'Lanchow', 2);
    computeSupply(g);
    const fed = g.supply.UK, now = reservesOf(g)!, plan = planReserves(g)!;
    // (China fights along a front of its own, with Japan beside it, and nothing of Britain's comes there.)
    const theirs = g.regions.filter((r) => r.ctrl === 'CHN' && !fed[r.id] && r.nb.some((j) => atWar(g, 'UK', g.regions[j].ctrl)));
    expect(theirs.length).toBeGreaterThan(5);
    const near = (id: number): boolean => fed[id] > 0 || g.regions[id].nb.some((j) => fed[j] > 0 && allied(g, 'UK', g.regions[j].ctrl));
    for (const f of now.fronts) expect(g.regions[f.region].ctrl === 'UK' || near(f.region), g.regions[f.region].name).toBe(true);
    for (const x of [...plan.goals, ...plan.close]) for (const w of x.send) if (cs.includes(w.c)) expect(near(x.front.region)).toBe(true);
    // His own ground is his to hold, fed or not.
    const own = now.fronts.find((f) => g.regions[f.region].ctrl === 'UK')!.region, kept = g.supply.UK;
    g.supply.UK = new Uint8Array(kept.length);
    g.reports.length ? g.reports.push(g.reports[0]) : (g.turn += 0);
    for (const c of g.corps) if (c.nat === 'UK' && !c.dead) c.str = Math.min(1, c.str + 0.05);
    expect(reservesOf(g)!.fronts.some((f) => f.region === own)).toBe(true);
    expect(reservesOf(g)!.fronts.every((f) => g.regions[f.region].ctrl === 'UK')).toBe(true);
  }, 60000);
});

describe('an army with a road to the front that is too long', () => {
  /** Germany and Italy beaten, the sea clear, and eight British corps in Paris; the nearest front a road leads to is on the Amur or in Bengal. */
  const beaten = (): { g: Game; cs: number[] } => {
    const g = britain();
    g.fleets = g.fleets.filter((f) => !atWar(g, 'UK', f.nat)); g.airFleets = g.airFleets.filter((f) => !atWar(g, 'UK', f.nat));
    for (const n of Object.values(g.nations)) if (atWar(g, 'UK', n.id)) n.air = 0;
    for (const c of [...g.corps]) if (c.nat === 'GER' || c.nat === 'ITA') removeCorps(g, c);
    for (const r of g.regions) if (r.ctrl === 'GER' || r.ctrl === 'ITA') r.ctrl = 'UK';
    g.nations.UK.sealift = 8;
    computeSupply(g);
    for (const x of reservesOf(g)!.stays) if (x.why === 'sea' || x.why === 'cut') for (const c of [...x.corps]) removeCorps(g, c);
    const cs = put(g, 'Paris', 8).map((c) => c.id);
    computeSupply(g);
    return { g: loadGame(saveGame(g))!, cs };
  };
  let at: ReturnType<typeof beaten>;
  beforeEach(() => { at = beaten(); });

  it('is offered ships to a harbour within reach of the enemy, and the page says how far the road is', () => {
    const { g, cs } = at, plan = planReserves(g)!, sea = planSea(g, plan)!;
    expect(plan.far.map((c) => c.id).filter((id) => cs.includes(id))).toHaveLength(8);
    const sails = sea.goals.flatMap((x) => x.send.map((w) => w.c.id)).filter((id) => cs.includes(id));
    expect(sails.length).toBeGreaterThanOrEqual(4);
    TC().load(saveGame(g));
    const page = TC().page('moves') as Page, all = page.sections.flatMap((x) => [x.text, ...x.rows.flatMap((r) => [r.title, ...r.lines])]).join('\n');
    expect(page.headline).toMatch(/\d+ corps at Paris could go by sea/);
    expect(page.headline).not.toContain('no place at the front has room');
    // Those that sail are not told that they stay.
    const stay = /(\d+) corps (?:is|are) more than (\d+) months' march from a place that wants (?:it|them)/.exec(all);
    expect(stay ? [Number(stay[1]), Number(stay[2])] : [plan.far.length - sails.length, RESERVE_FAR]).toEqual([plan.far.length - sails.length, RESERVE_FAR]);
  }, 60000);

  it('one press sends them, and they are gone from those that wait', () => {
    TC().load(saveGame(at.g));
    const did = TC().act('moves:sea', -1) as { ok: boolean; note: string };
    expect(did.ok, did.note).toBe(true);
    const g = loadGame((TC().save() as { text: string }).text)!, went = at.cs.filter((id) => { const c = g.corps.find((x) => x.id === id)!; return marchOf(g, c) >= 0 || g.regions[c.reg].name !== 'Paris'; });
    expect(went.length).toBeGreaterThanOrEqual(4);
  }, 60000);

  it('goes aboard near where it stands, not at the far end of a road that is one month\'s sailing nearer', () => {
    // (A corps in Paris bound for Honolulu was to march twelve months to Nikolayevsk on the Pacific.)
    const { g, cs } = at, c = g.corps.find((x) => x.id === cs[0])!, ground = farGround(g, c);
    c.ap = c.apMax;
    for (const [to, most] of [['Honolulu', 3], ['Kuskokwim', 3], ['Darwin', 3]] as const) {
      const m = seaMarchTo(g, c, g.byName[to].id, ground)!;
      expect(m.arrives, `${to} by ${g.regions[m.quay].name}`).toBeLessThanOrEqual(most);
      expect(m.there, to).toBeLessThanOrEqual(1);
      expect(m.risk).toBeLessThan(0.1);
    }
    expect(ground.has(g.byName.Nikolayevsk.id)).toBe(true);
  }, 60000);

  it('sails on from a harbour on the way, though a road leads to the goal from there', () => {
    // (Shipped from Philadelphia for Alaska, an American corps put in at Guatemala City and walked the rest: eight months.)
    const { g } = at, [c] = put(g, 'Philadelphia', 1), to = g.byName.Kuskokwim.id;
    computeSupply(g);
    const walk = marchMonths(c, farGround(g, c).get(to)!.cost), p = planSeaMarch(g, c, to);
    expect(walk).toBeGreaterThan(5);
    expect(p.ok).toBe(true);
    expect(p.months + SEA_SPARES).toBeLessThanOrEqual(walk);
    // A place a road leads to in good time is still marched to.
    expect(planSeaMarch(g, c, g.byName['New York'].id).ok).toBe(false);
    expect(orderSeaMarch(g, c, to).why).toBe('');
    let months = 0;
    for (; marchOf(g, c) >= 0 && months < 6; months++) { g.turn++; c.ap = c.apMax; g.nations.UK.liftUsed = 0; advanceMarches(g); }
    expect(g.regions[c.reg].name).toBe('Kuskokwim');
    expect(months).toBeLessThanOrEqual(p.months);
  }, 60000);

  it('gathered at a harbour it waits there for the landing, and is not sent up to a front; for half a year', () => {
    const { g } = at, camp = g.byName.Petropavlovsk;
    // (With Vladivostok's front on the same coast: the road from the harbour leads to it.)
    const four = put(g, 'Petropavlovsk', 4);
    computeSupply(g);
    const first = planReserves(g)!, waits = (): number[] => reservesOf(g)!.waiting.map((x) => x.id), [c, other] = four.filter((x) => first.now.waiting.includes(x));
    expect(other, first.now.stays.filter((x) => x.region === camp.id).map((x) => x.why).join()).toBeDefined();
    // What the press for a camp leaves behind it, for one of the two.
    const sea = planSea(g, first)!, x = sea.goals.find((y) => y.gather)!;
    const did = sendSea(g, { ...sea, goals: [x] });
    expect(did.went.length).toBeGreaterThan(0);
    for (const w of did.went) expect(g.flags[`camp:${w.c.id}`] % 100000).toBe(x.front.region + 1);
    g.flags[`camp:${c.id}`] = g.turn * 100000 + camp.id + 1;
    c.str -= 0.01;
    expect(waits()).not.toContain(c.id);
    expect(waits()).toContain(other.id);
    expect(reservesOf(g)!.stays.find((y) => y.why === 'camp')!.corps.map((y) => y.id)).toEqual([c.id]);
    g.turn += CAMP_WAITS + 1;
    settleStands(g);
    expect(g.flags[`camp:${c.id}`]).toBeUndefined();
    expect(reservesOf(g)!.stays.some((y) => y.why === 'camp')).toBe(false);
  }, 60000);
});
