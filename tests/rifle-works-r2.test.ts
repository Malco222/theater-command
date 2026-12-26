// Build your own rifle works (release 2, src/campaign/rifleworks.ts, behind its switch; row rifleworks, act
// rifleworksrule). The find of the campaign tester's Saturday playtest (its find 5): China's player of September 1942
// held 35,519 in the treasury and could buy no infantry, because a corps costs rifles and only 4,500 came in a month.
// Here: the switch, who is offered the works and where, what a level adds and for how long, what an order does with the
// switch turned off under it, the refusal's pointer, the computer staff's line that data keeps off, and the rows of the
// 3D game. On the tester's own save, as it lies beside the picture steps.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeAll, beforeEach, describe, expect, it } from 'vitest';
import { aiArsenal, deliverArsenal, offers, orderOffer, rifleSite, rifleSitesOpen } from '../src/campaign/arsenal';
import { BUDGET, PRODUCTION } from '../src/campaign/economy';
import { RIFLEWORKS, rifleWorksHelp, rifleWorksMark, rifleWorksOn, setRifleWorks } from '../src/campaign/rifleworks';
import { noRifles, riflesStand, riflesView } from '../src/campaign/rifles';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; RIFLEWORKS.ai.on = false; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;

let saved = '';
beforeAll(() => { saved = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/chn-1942-09-rich-without-rifles.json.gz', import.meta.url))).toString(); });
/** The tester's China of September 1942, with the rule on (as its save has it) or off. */
const china = (on = true): Game => { const g = loadGame(saved)!; if (!on) setRifleWorks(g, false); return g; };
const at = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
const offer = (g: Game, nat: string, town: string) => offers(g, nat, at(g, town).id).find((o) => o.key === 'work:rifles');
const month = (g: Game, nat = 'CHN'): number => Math.round(riflesStand(g, nat, PRODUCTION.builds.inf.divs)!.inflow);
const inf = (g: Game): string => noRifles(g, 'CHN', PRODUCTION.builds.inf.divs, 'inf') ?? '';
/** Sets this many levels of rifle works standing at a place. */
const stand = (g: Game, town: string, levels: number): void => { g.flags[`wk:rifles:${at(g, town).id}`] = levels; };

describe('the switch', () => {
  it('is on in the ship list (the coordinator\'s choice of 26 December 2026, not the owner\'s pick), on in the save beside the picture steps, and belongs to the grand campaign', () => {
    const row = read(`${SRC}Release2Ship.cpp`).match(/\{ TEXT\("rifleworks"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("rifleworksrule"\), (true|false)/);
    expect(row?.[1]).toBe('true');
    const g = china();
    expect(rifleWorksOn(g)).toBe(true);
    expect(rifleWorksHelp(g)).toBe(RIFLEWORKS.says.on);
    expect(setRifleWorks(g, false)).toBe(true);
    expect([rifleWorksOn(g), rifleWorksHelp(g)]).toEqual([false, RIFLEWORKS.says.off]);
    delete g.flags.open;
    expect(setRifleWorks(g, true)).toBe(false);
    expect(rifleWorksHelp(g)).toBe(RIFLEWORKS.says.no);
  });

  it('the Options act turns it, the view carries it, and the ship list can turn it on', () => {
    TC().load(saveGame(china(false)));
    expect(TC().view().rifleworks).toBe(false);
    expect(TC().act('rifleworksrule:on')).toMatchObject({ ok: true, note: RIFLEWORKS.says.on });
    expect(TC().view().rifleworks).toBe(true);
    expect(TC().act('rifleworksrule:off')).toMatchObject({ ok: true, note: RIFLEWORKS.says.off });
    expect(TC().view().rifleworks).toBe(false);
    TC().r2Ship(['rifleworksrule']);
    expect(TC().view().rifleworks).toBe(true);
  });

  it('the 3D game has its row on the Options shelf TOWNS AND TRADE, its flag and its words', () => {
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("rifleworksrule"), TEXT("towns") }');
    const pc = read(`${SRC}Campaign/CampaignPlayerController.cpp`);
    expect(pc).toContain('Add(TEXT("rifleworksrule"), TEXT("Build your own rifle works")');
    expect(pc).toContain('Now.bRifleWorks ? TEXT("ON") : TEXT("OFF"), Now.bRifleWorks);');
    expect(pc).toContain('Id == TEXT("rifleworksrule") ? Now.bRifleWorks : ');
    expect(pc).toContain('|| Id == TEXT("rifleworksrule") ||');
    expect(read(`${SRC}Campaign/CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("rifleworks"), Out.bRifleWorks);');
    expect(read(`${SRC}Campaign/CampaignView.h`)).toContain('bool bRifleWorks = false;');
  });

  it('every word of rifleworks.json is read by the rules', () => {
    const src = ['rifleworks', 'arsenal', 'rifles'].map((f) => read(`../src/campaign/${f}.ts`)).join('\n');
    for (const k of Object.keys(RIFLEWORKS.says)) expect(src, k).toMatch(new RegExp(`says\\.${k}\\b|S\\.${k}\\b`));
  });
});

describe('with the switch off nothing of it is there', () => {
  it('no offer, no pointer in the refusal, no site, and a level that stands makes nothing', () => {
    const g = china(false);
    expect(offer(g, 'CHN', 'Chungking')).toBeUndefined();
    expect(rifleSitesOpen(g, 'CHN')).toEqual([]);
    expect(inf(g)).toBe('Not enough rifles: this corps takes 63,900 and 200 are in store. 4,500 come in each turn, so it can be ordered in 15 turns.');
    expect(month(g)).toBe(4500);
    stand(g, 'Chungking', 3);
    expect(month(g)).toBe(4500);
    expect(orderOffer(g, 'CHN', 'work:rifles', at(g, 'Chungking').id)).toBeNull();
  });

  it('switching it on and off again leaves the saved war as it was', () => {
    const g = china(false), was = saveGame(g);
    setRifleWorks(g, true); setRifleWorks(g, false);
    expect(saveGame(g)).toBe(was);
  });
});

describe('who is offered the works, and where', () => {
  it('a country whose rifles bind, in a home city or beside an arsenal of its record', () => {
    const g = china();
    expect(rifleSitesOpen(g, 'CHN').map((r) => r.name)).toEqual(['Chungking', 'Hankow', 'Kweiyang', 'Changteh']);
    for (const town of ['Chungking', 'Hankow', 'Kweiyang', 'Changteh']) expect(rifleSite(g, 'CHN', at(g, town)), town).toBe(true);
    expect(rifleSite(g, 'CHN', at(g, 'Chengtu'))).toBe(false);
    expect(offer(g, 'CHN', 'Chungking')).toMatchObject({ label: 'Rifle works', group: 'works', size: 'level 1', why: null, upkeep: 0 });
    expect(Math.round(offer(g, 'CHN', 'Chungking')!.cost * BUDGET.scale)).toBe(3000);
    expect(offer(g, 'CHN', 'Chengtu')!.why).toBe('Rifle works are built in a city or beside an arsenal: at Chungking, Hankow, Kweiyang and Changteh.');
    // ground of another country that China holds is not home
    const taken = g.regions.find((r) => r.ctrl === 'CHN' && r.owner !== 'CHN');
    if (taken) expect(offers(g, 'CHN', taken.id).find((o) => o.key === 'work:rifles')!.why).toBe(RIFLEWORKS.says.home);
  });

  it('a country whose rifles do not bind is offered none', () => {
    const g = china();
    const cap = g.regions.find((r) => r.cap && r.ctrl === 'USA')!;
    expect(offers(g, 'USA', cap.id).some((o) => o.key === 'work:rifles')).toBe(false);
    expect(rifleSitesOpen(g, 'USA')).toEqual([]);
  });

  it('three levels a place, dearer each time, with those on order counted', () => {
    const g = china(), id = at(g, 'Hankow').id;
    const costs: number[] = [];
    for (let k = 0; k < 3; k++) {
      costs.push(Math.round(offer(g, 'CHN', 'Hankow')!.cost * BUDGET.scale));
      expect(orderOffer(g, 'CHN', 'work:rifles', id), `level ${k + 1}`).not.toBeNull();
    }
    expect(costs).toEqual([3000, 4000, 5000]);
    expect(offer(g, 'CHN', 'Hankow')!.why).toBe('The rifle works at Hankow are as large as they can be.');
    expect(orderOffer(g, 'CHN', 'work:rifles', id)).toBeNull();
    expect(rifleSitesOpen(g, 'CHN').map((r) => r.name)).toEqual(['Chungking', 'Kweiyang', 'Changteh']);
    expect(offer(g, 'CHN', 'Hankow')!.note).toBe('Hankow has no rifle works of your own, level 3 building. A level makes 1,500 rifles a month while you hold the place.');
  });
});

describe('what a level makes', () => {
  it('1,500 rifles a month a level, beside the place\'s own arsenal or as a new source', () => {
    const g = china();
    expect(month(g)).toBe(4500);
    stand(g, 'Chungking', 2);
    expect(month(g)).toBe(7500);
    stand(g, 'Hankow', 1);
    expect(month(g)).toBe(9000);
    const parts = riflesView(g, 'CHN')!.picture.parts.map((p) => `${p.label} ${p.rifles}`);
    expect(parts).toContain("Chungking's arsenals 6000");
    expect(parts).toContain("Hankow's arsenals 1500");
    expect(inf(g)).toContain('9,000 come in each turn');
  });

  it('only while the country holds the place', () => {
    const g = china();
    stand(g, 'Hankow', 3);
    expect(month(g)).toBe(9000);
    at(g, 'Hankow').ctrl = 'JAP';
    expect(month(g)).toBe(4500);
    at(g, 'Hankow').ctrl = 'CHN';
    expect(month(g)).toBe(9000);
  });

  it('a level delivered raises the mark, and three in one month are one line of news that says where the place stands', () => {
    const g = china(), r = at(g, 'Chungking'), n = g.nations.CHN;
    for (let k = 0; k < 3; k++) orderOffer(g, 'CHN', 'work:rifles', r.id);
    const mine = n.queue.filter((b) => b.what === 'work' && b.item === 'rifles');
    expect(mine).toHaveLength(3);
    n.queue = n.queue.filter((b) => !mine.includes(b));
    const before = g.headlines.length;
    for (const b of mine) deliverArsenal(g, 'CHN', b);
    expect(rifleWorksMark(g, r.id)).toBe(3);
    expect(g.headlines.slice(before - 3).filter((h) => /rifle works/.test(h.text)).map((h) => h.text)).toEqual(['The rifle works at Chungking are at work at level 3: the place now makes 7,500 rifles a month.']);
    expect(month(g)).toBe(9000);
  });

  it('an order the switch was turned off under waits in the book, and is built once it is on again', () => {
    const g = china(), r = at(g, 'Kweiyang'), n = g.nations.CHN;
    const b = orderOffer(g, 'CHN', 'work:rifles', r.id)!;
    n.queue = n.queue.filter((x) => x !== b);
    setRifleWorks(g, false);
    deliverArsenal(g, 'CHN', b);
    expect(rifleWorksMark(g, r.id)).toBe(0);
    expect(n.queue).toContain(b);
    n.queue = n.queue.filter((x) => x !== b);
    setRifleWorks(g, true);
    deliverArsenal(g, 'CHN', b);
    expect(rifleWorksMark(g, r.id)).toBe(1);
  });
});

describe('the refusal points at BUILD while a level can be ordered', () => {
  it('and no longer once every place is as large as it can be', () => {
    const g = china();
    expect(inf(g).endsWith(RIFLEWORKS.says.hint)).toBe(true);
    for (const town of ['Chungking', 'Hankow', 'Kweiyang', 'Changteh']) stand(g, town, 3);
    expect(rifleSitesOpen(g, 'CHN')).toEqual([]);
    expect(inf(g)).not.toContain('Rifle works make more');
    expect(inf(g)).toContain('22,500 come in each turn');
  });
});

describe("the computer's staff", () => {
  /** The same China in the computer's hands, with this much in its treasury (as the player sees money). */
  const led = (money: number): Game => { const g = china(); g.human = 'USA'; g.nations.CHN.pp = money / BUDGET.scale; return g; };
  const ordered = (g: Game): string[] => g.nations.CHN.queue.filter((b) => b.what === 'work' && b.item === 'rifles').map((b) => g.regions[b.region].name);

  it('builds none as the data stands (rifleworks.json ai.on false), however rich', () => {
    expect(RIFLEWORKS.ai.on).toBe(false);
    const g = led(40000);
    aiArsenal(g, 'CHN');
    expect(ordered(g)).toEqual([]);
  });

  it('with the line on it orders one level at a time at its capital when it can pay beside its reserve, and never for the player', () => {
    RIFLEWORKS.ai.on = true;
    const g = led(40000);
    aiArsenal(g, 'CHN');
    expect(ordered(g)).toEqual(['Chungking']);
    aiArsenal(g, 'CHN');
    expect(ordered(g)).toEqual(['Chungking']);
    const poor = led(4000);
    aiArsenal(poor, 'CHN');
    expect(ordered(poor)).toEqual([]);
    const his = china(); his.nations.CHN.pp = 40000 / BUDGET.scale;
    aiArsenal(his, 'CHN');
    expect(ordered(his)).toEqual([]);
  });
});
