// Japan's war plans in a war (release 2, src/campaign/roads.ts; built switched off on 16 December 2026 for Brian to
// choose). One war nobody plays, on the whole-world map at History's shape, started as the bridge starts it with the
// ship list of far-roads-same-save-r2 and the switch put on in its first month: seed 17, thirty-five months.
//
// With the switch off this seed's Japan strikes south on America, Britain and the Dutch together in month 30
// (tests/roads-base-fdfde960.json, `struck`). With it on its staff favours the road south, and leave America alone,
// begins to prepare in month 27 as its oil runs down (the muster: its landing forces and shipping are gathered by
// cause, no longer given in month 27), is ready in month 29, and draws badly three months running: it
// strikes in month 32, pressed for oil, on Britain alone. America had joined Britain's alliance in month 28, so it
// declares on Japan that same month (pacific.ts, the tie of the two), and Japan's second blow falls on it in month
// 33: Guam, Davao and Jolo that month.
// Held here: the road and its months (the same seed, the same war), who declared on whom and that nobody declared
// twice, the news line a player who is not Japan reads, that the landings sailed and the fronts stand, and that the
// ties of Germany and Italy to America's war fired no second time. (A tuning pass of data/campaign/roads.json may
// move this seed's road or month: then the figures here move with it, and the rest must still hold. 22 December 2026: how
// far an army is fed inside China, cutoff.json, brought the blow forward from month 33 to 32, and nothing else.)
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atWar } from '../src/campaign/game';
import { frontsState, planFronts } from '../src/campaign/planfronts';
import { ROADS, roadAt, roadTaken, roadsOn, secondAt } from '../src/campaign/roads';
import { loadGame } from '../src/campaign/save';
import { runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SEED = 17, MONTHS = 35;
/** The month of the blow. */
const BLOW = 32;
/** The rules that ship ON in Release2Ship.cpp on fdfde960 (its CampaignRule rows with bShips true, in the file's order), copied. */
const SHIP = ['spydroprule', 'spycoverrule', 'spyradiorule', 'dummyrule', 'armsrule', 'swaprule', 'liesrule', 'nicknames', 'marked', 'taskforcerule',
  'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule',
  'secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule', 'railtownsrule', 'evacworksrule',
  'builderssoldiersrule', 'crewrollrule', 'diaryrule', 'interceptsrule', 'bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule', 'vetcadresrule',
  'rushrule', 'refillrule', 'retrainrule', 'owncorpsrule', 'traitsrule', 'habitsrule', 'handdownrule', 'groupsrule', 'columns', 'logistics:lorryShift',
  'logistics:wagons', 'logistics:dumps', 'seekoncerule', 'rousedrule'];

let g: Game;
/** Who held each place after each month (index: the month just played). */
const held: Record<string, string>[] = [];
const PLACES = ['Hong Kong', 'Brunei', 'Kota Bharu', 'Guam', 'Wake', 'Davao', 'Jolo', 'Manila', 'Pearl Harbor'];
beforeAll(() => {
  TC().start({ view: 'grand', human: null, seed: SEED, world: true, ship: SHIP.slice() });
  TC().r2Ship(SHIP);
  expect((TC().act('roadsrule:on') as { ok: boolean }).ok).toBe(true);
  g = loadGame((TC().save() as { text: string }).text)!;
  held.push({});
  for (let m = 1; m <= MONTHS; m++) { runTurnAI(g); held[m] = Object.fromEntries(PLACES.map((nm) => [nm, g.byName[nm].ctrl])); }
}, 900000);

const said = (re: RegExp) => g.headlines.filter((h) => re.test(h.text));

describe('a war with Japan\'s war plans on: seed 17 takes the road south and leaves America alone', () => {
  it('the rule reads, and the road is taken once: south, in month 32, the strike south\'s own month', () => {
    expect(roadsOn(g)).toBe(true);
    expect(roadTaken(g)?.id).toBe('south');
    expect(roadAt(g)).toBe(BLOW);
    expect(g.flags['st:done:JAP:south']).toBe(BLOW);
    expect(g.flags['pac:strike']).toBe(BLOW);
    // (The muster, 22 December 2026: its staff began to prepare in month 27, its oil running down after the freeze,
    // and its forces and shipping stood ready from month 29: it waited three months on its draw, not on a date.)
    expect(g.flags['muster:at']).toBe(27);
    expect(g.flags['roads:ready']).toBe(29);
  });

  it('Japan declared on Britain alone; America, already in Britain\'s alliance, declared on Japan; nobody declared twice', () => {
    expect(g.flags['war:JAP:UK']).toBe(BLOW);
    expect(g.flags['war:JAP:USA']).toBeUndefined();
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    expect(said(/^Japan declares war on the United Kingdom\./)).toHaveLength(1);
    expect(said(/^Japan declares war on the United States/)).toHaveLength(0);
    expect(said(/^The United States declares war on Japan\./)).toHaveLength(1);
    expect(said(/^The United Kingdom declares war on Japan\./)).toHaveLength(0);
    for (const e of ['USA', 'UK']) expect(g.nations.JAP.atWar.filter((x) => x === e), e).toHaveLength(1);
    // (The Dutch had fallen to Germany in 1940: their Indies are in British keeping, and the blow on Britain is the blow on them.)
    expect(g.nations.NED.alive).toBe(false);
  });

  it('the news says which road Japan took, in plain words, on its declaration of war', () => {
    const [h] = said(/^Japan declares war on the United Kingdom\./);
    expect(h.turn).toBe(BLOW);
    expect(h.text).toContain(ROADS.says.south as string);
    expect(h.text).toMatch(/Japan has chosen to strike south and leave America alone/);
    // (And the reason that weighed most is one of the data's own lines.)
    expect(Object.values(ROADS.says.why).some((why) => h.text.endsWith(why!))).toBe(true);
    expect(said(/Japan has chosen/)).toHaveLength(1);
  });

  it('the second blow fell on America the month after, once', () => {
    expect(secondAt(g)).toBe(BLOW + 1);
    const lines = g.headlines.filter((h) => h.text.includes(ROADS.says.met.USA));
    expect(lines).toHaveLength(1);
    expect(lines[0].turn).toBe(BLOW + 1);
  });

  it('the landings sailed: British shores the month of the blow, American shores the month of the second, and not before', () => {
    expect(held[BLOW - 1]).toMatchObject({ 'Hong Kong': 'UK', Brunei: 'UK', 'Kota Bharu': 'UK', Guam: 'USA', Davao: 'USA' });
    expect(held[BLOW]).toMatchObject({ 'Hong Kong': 'JAP', Brunei: 'JAP', 'Kota Bharu': 'JAP', Guam: 'USA', Davao: 'USA', Jolo: 'USA' });
    expect(held[BLOW + 1]).toMatchObject({ Guam: 'JAP', Davao: 'JAP', Jolo: 'JAP' });
    expect(held[BLOW + 2]).toMatchObject({ 'Hong Kong': 'JAP', Brunei: 'JAP', 'Kota Bharu': 'JAP', Guam: 'JAP' });
  });

  it('the plan\'s fronts stand, as the road has them', () => {
    const P = planFronts(g, 'JAP')!;
    expect(P.at).toBe(BLOW);
    expect(P.fronts.map((f) => f.id)).toEqual(['malaya', 'luzon', 'burma', 'hongkong', 'indies', 'southseas', 'wake']);
    const S = frontsState(g, 'JAP');
    expect(S.filter((f) => f.live).map((f) => f.id)).toEqual(expect.arrayContaining(['malaya', 'luzon', 'burma', 'indies']));
  });

  it('Germany and Italy were at war with America before Japan was, and their tie to Japan\'s war fired no second declaration', () => {
    for (const e of ['GER', 'ITA']) {
      expect(atWar(g, e, 'USA'), e).toBe(true);
      expect(Math.max(g.flags[`war:${e}:USA`] ?? 0, g.flags[`war:USA:${e}`] ?? 0), e).toBeLessThan(BLOW);
      expect(g.nations[e].atWar.filter((x) => x === 'USA'), e).toHaveLength(1);
    }
    expect(said(/^(Germany|Italy) declares war on the United States/).length).toBeLessThanOrEqual(2);
    expect(new Set(said(/ declares war on /).map((h) => `${h.turn}|${h.text.split('.')[0]}`)).size).toBe(said(/ declares war on /).length);
  });
});
