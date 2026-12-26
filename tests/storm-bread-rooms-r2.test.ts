// The screens of two ideas Brian said "keep going" to on 23 December 2026 in the 3D game's bridge
// (Rules/storm-bread-pages.ts): UNDER THE STORM on the attack card, the chief's list, THE WEATHER and in the month's
// film; BREAD TRAINS as a room, in THE OCCUPIED LAND and on a province's own card; their two Options rows.
import { describe, expect, it } from 'vitest';
import { whyNotFeedLand } from '../src/campaign/bread';
import { hostileUnits } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { stores, storesOf } from '../src/campaign/resources';
import { STORM as STORM_RULE, monthsHid, waitsOf } from '../src/campaign/stormwait';
import { attackOutlook, outlookUnderStorm } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { skyAt } from '../src/campaign/weather';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const RULES = ['weatherrule', 'wxstationsrule', 'squeezerule', 'stormwaitrule', 'breadrule'];
const now = (): Game => { const s = TC.save(); return loadGame(typeof s === 'string' ? s : s.text ?? JSON.stringify(s))!; };
const source = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
const section = (page: any, word: RegExp): any => page.sections.find((s: any) => word.test(s.heading));
const STORM = /ARMIES WAITING/;

/** France in the west, a strong army of its own beside a thinly held German province. Returns the two places and the army. */
function front(weak = 0.05): { from: number; to: number; ids: number[] } {
  TC.start({ human: 'FRA', view: 'grand', world: true, from: 1 });
  TC.r2Ship(RULES);
  const g = now();
  for (const r of g.regions) for (const j of r.nb) {
    const t = g.regions[j], army = r.units.filter((c) => c.nat === 'FRA' && c.kind !== 'fort' && !c.town);
    if (r.ctrl !== 'FRA' || t.ctrl !== 'GER' || !army.some((c) => c.kind === 'inf') || !hostileUnits(g, t, 'FRA').length) continue;
    t.fort = null;
    for (const c of t.units) c.str = weak;
    TC.load(saveGame(g));
    return { from: r.id, to: t.id, ids: army.map((c) => c.id) };
  }
  throw new Error('no front');
}
/** Turns the calendar of the war at the table to the next month with this sky over a province. */
function sky(reg: number, want: string, more = 0): void {
  const g = now();
  for (let k = more; k < 90; k++) { g.turn += k ? 1 : 0; if (skyAt(g, reg) === want) { TC.load(saveGame(g)); return; } }
  throw new Error(`no ${want} sky`);
}

describe('the switches', () => {
  it('ship on, each has its row in Options and in the ship list, and off nothing is shown', () => {
    TC.start({ human: 'FRA', view: 'grand', world: true, from: 1 });
    const v = TC.r2Ship(RULES), ship = source('Release2Ship.cpp'), options = source('Campaign/CampaignPlayerController.cpp');
    expect([v.stormWait, v.breadTrains]).toEqual([true, true]);
    for (const id of ['stormwaitrule', 'breadrule']) {
      expect(ship).toContain(`TEXT("${id}"), true,`);
      expect(options).toContain(`Add(TEXT("${id}")`);
      expect(options).toContain(`|| Id == TEXT("${id}")`);
      expect(options).toContain(`Id == TEXT("${id}") ? Now.`);
      const off = TC.act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.note).toMatch(/ (is|are) off/);
    }
    // The storm needs the weather, so its row comes after it in the list.
    expect(ship.indexOf('TEXT("weatherrule")')).toBeLessThan(ship.indexOf('TEXT("stormwaitrule")'));
    expect(TC.act('weatherrule:on').view.pages.map((p: any) => p.id)).not.toContain('bread');
    expect(TC.page('bread').ok).toBe(false);
    expect(TC.act('stormwait:order:1:1').ok).toBe(false);
    expect(TC.act('bread:folk:SUI').ok).toBe(false);
  });
  it('the 3D game reads the names the rules send', () => {
    const session = source('Campaign/CampaignSession.cpp');
    for (const name of ['stormWait', 'breadTrains', 'wait', 'label', 'text', 'act', 'ok']) expect(session).toContain(`TEXT("${name}")`);
    expect(source('Campaign/CampaignHUD.cpp')).toContain('Controller->WaitForStorm()');
    expect(source('Campaign/CampaignPlayerController.cpp')).toContain('TEXT("stormwait:stop:")');
  });
});

describe('UNDER THE STORM', () => {
  it('is offered on the attack card with the chance under it, and taken back there', () => {
    const { from, to, ids } = front();
    sky(to, 'clear');
    const card = TC.previewAttack(ids, to, true);
    expect(card.wait).toMatchObject({ label: 'WAIT FOR A STORM', ok: true });
    expect(card.wait.text).toMatch(/hides and waits\. .*storm over .* within 3 months\..* Under it nothing flies, for either side\. Hidden for a month.* to win; hidden for 3 months, .*%\. Today's attack has .*%\./);
    const r = TC.act(card.wait.act, to);
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/^Your army (?:at|in|on) .* hides and waits for a storm over .* When it comes, the army attacks that month\.$/);
    expect(waitsOf(now(), 'FRA')).toHaveLength(1);
    const again = TC.previewAttack(ids, to, true).wait;
    expect(again).toMatchObject({ label: 'STOP WAITING', ok: true, act: `stormwait:stop:${from}` });
    // The army is named in THE WEATHER, on its province's card and on its target's, and in the list of his forces.
    const s = section(TC.page('weather'), STORM);
    expect(s.rows).toHaveLength(1);
    expect(s.rows[0].title).toMatch(/WAITS TO ATTACK/);
    expect(s.rows[0].buttons[0].act).toBe(again.act);
    expect(TC.province(from).country.join(' ')).toMatch(/Your army here waits for a storm over/);
    expect(TC.province(to).country.join(' ')).toMatch(/waits for a storm over this place/);
    expect(TC.province(from).jobs.find((j: any) => j.key === 'nowait').ok).toBe(true);
    expect(JSON.stringify(TC.page('forces'))).toMatch(/waits for a storm over/);
    expect(TC.act(again.act, from).ok).toBe(true);
    expect(waitsOf(now(), 'FRA')).toHaveLength(0);
    expect(section(TC.page('weather'), STORM)).toBeUndefined();
  });
  it('says so where the storm would cost him more than it gives, and where the attack needs none', () => {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    TC.r2Ship(RULES);
    sky(now().regions.find((r) => r.name === 'Warsaw')!.id, 'clear');
    const g = now(), said = { sure: 0, worse: 0 };
    for (const r of g.regions) for (const j of r.nb) {
      const t = g.regions[j], army = r.units.filter((c) => c.nat === 'GER' && c.kind !== 'fort' && !c.town);
      if (r.ctrl !== 'GER' || t.ctrl !== 'POL' || !army.length || !hostileUnits(g, t, 'GER').length) continue;
      const wait = TC.previewAttack(army.map((c) => c.id), j, true)?.wait;
      if (!wait?.ok || !/Under it nothing flies/.test(wait.text)) continue;
      const today = attackOutlook(g, army, t)!.guess, best = outlookUnderStorm(g, army, t, STORM_RULE.ready.length - 1)!.guess;
      const want = today >= 0.95 ? 'sure' : best <= today ? 'worse' : 'better';
      const got = / This attack needs no storm\.$/.test(wait.text) ? 'sure' : / Here the storm costs you more than it gives: it grounds your own planes too\.$/.test(wait.text) ? 'worse' : 'better';
      expect([r.name, t.name, got]).toEqual([r.name, t.name, want]);
      if (got !== 'better') said[got]++;
    }
    // (Germany rules the sky over Poland in the autumn of 1939.)
    expect(said.sure).toBeGreaterThan(0);
    expect(said.worse).toBeGreaterThan(0);
  });
  it('says so where even the storm would not carry the attack, or where it is there already', () => {
    const { to, ids } = front(1);
    sky(to, 'clear');
    const g = now(); for (const c of g.corps) if (ids.includes(c.id)) c.str = 0.1; TC.load(saveGame(g));
    expect(TC.previewAttack(ids, to, true).wait.text).toMatch(/would most likely fail even under it \(.*\), and your staff would hold it back/);
    sky(to, 'closed');
    expect(TC.previewAttack(ids, to, true).wait).toMatchObject({ ok: false, text: expect.stringMatching(/The storm is over .* now: attack this month/) });
  });
  it('heads the chief\'s list in the month of the storm, and the attack is shown in the month\'s film', () => {
    const { from, to, ids } = front();
    sky(to, 'clear');
    TC.act(TC.previewAttack(ids, to, true).wait.act, to);
    const g = now(); g.turn += 1; g.waits![0].since = g.turn - 1;
    for (let k = 0; k < 90 && skyAt(g, to) !== 'closed'; k++) g.turn++;
    expect(monthsHid(g, g.waits![0])).toBeGreaterThan(0);
    TC.load(saveGame(g));
    const row = TC.act('weatherrule:on').view.todo[0];
    expect(row.k).toBe(`siege:${from}`);
    expect(row.t).toMatch(/STORM/);
    expect(row.t.length).toBeLessThanOrEqual(34);
    const out = TC.endMonth(), step = out.steps[0];
    expect(step).toMatchObject({ nat: 'FRA', mine: true, battles: [to] });
    expect(step.note).toMatch(/^Under the storm (you take|your army is thrown back)/);
    expect(step.view.regions[to].ctrl === 'FRA').toBe(step.taken.includes(to));
  });
});

describe('BREAD TRAINS', () => {
  /** Germany with Poland in its hands, angry, and full depots. */
  function occupier(anger = 60): number {
    TC.start({ human: 'GER', view: 'grand', world: true, from: 1 });
    TC.r2Ship(RULES);
    const g = now();
    for (const r of g.regions) if (r.owner === 'POL') { for (const c of r.units) c.dead = true; r.units = []; r.ctrl = 'GER'; r.since = 0; (g.occ ??= {})[r.id] = { by: 'GER', anger }; }
    g.corps = g.corps.filter((c) => !c.dead);
    storesOf(g, 'GER')!.sup = stores(g, 'GER')!.sup.cap;
    TC.load(saveGame(g));
    return g.regions.find((r) => r.owner === 'POL' && r.fac > 0)!.id;
  }
  it('lists the hungry neutrals with what bread costs and wins, and sends and stops it', () => {
    occupier();
    expect(TC.act('breadrule:on').view.pages.map((p: any) => p.id)).toContain('bread');
    const page = TC.page('bread'), hungry = section(page, /HUNGRY NEUTRALS/), row = hungry.rows.find((r: any) => r.buttons[0].label === 'SEND BREAD' && r.buttons[0].ok);
    expect(row.lines[0]).toMatch(/^Without the food it buys abroad it goes \d+% short\. Its people lean to /);
    expect(row.lines[1]).toMatch(/^Bread costs [\d.]+ suppl(y|ies) a month, by (sea|land), and wins its people over by about [\d.]+ points a month\./);
    // (Those that can be fed stand before those that can't.)
    const can = hungry.rows.map((x: any) => x.buttons[0].ok);
    expect(can).toEqual([...can].sort((a, b) => Number(b) - Number(a)));
    const r = TC.act(row.buttons[0].act);
    expect(r).toMatchObject({ ok: true, note: expect.stringMatching(/^Bread (ships|trains) go to .* every month, for .*\. The first arrives as this month ends\.$/) });
    const fed = section(TC.page('bread'), /HUNGRY NEUTRALS/).rows.find((x: any) => x.title === row.title);
    expect(fed.buttons[0].label).toBe('STOP THE BREAD');
    expect(fed.lines[1]).toMatch(/^You feed it for/);
    expect(TC.page('bread').headline).toMatch(/^You send bread to /);
    expect(TC.act(fed.buttons[0].act).note).toMatch(/^Your bread for .* stops\.$/);
    expect(now().bread).toBeUndefined();
  });
  it('feeds an angry province from the room, THE OCCUPIED LAND and the province\'s own card alike', () => {
    const reg = occupier();
    const doors: (() => string)[] = [
      () => section(TC.page('bread'), /OCCUPY/).rows.flatMap((r: any) => r.buttons).find((b: any) => b.act === `bread:land:${reg}`)?.act,
      () => TC.page('occupied').sections.flatMap((s: any) => s.rows.flatMap((r: any) => r.buttons)).find((b: any) => b.act === `bread:land:${reg}`)?.act,
    ];
    for (const door of doors) {
      const act = door();
      expect(TC.act(act).ok).toBe(true);
      expect(JSON.stringify(TC.page('occupied'))).toMatch(/Your bread feeds it, for/);
      expect(TC.act(`bread:stop:land:${reg}`).ok).toBe(true);
    }
    const job = TC.province(reg).jobs.find((j: any) => j.key === 'bread');
    expect(job).toMatchObject({ ok: true, label: expect.stringMatching(/^Send bread · [\d.]+ suppl(y|ies) a month$/) });
    expect(TC.act('land:take:' + reg).ok).toBe(true);
    expect(TC.act(`bread:land:${reg}`).ok).toBe(true);
    const g = now();
    expect(g.occ![reg].since).toBeUndefined();
    expect(TC.province(reg).jobs.find((j: any) => j.key === 'nobread').ok).toBe(true);
  });
  it('is offered only where the rule would let it go: not where the people are quiet and no band is on the roads', () => {
    occupier(0);
    const g = now(), land = g.regions.filter((r) => r.ctrl === 'GER');
    const offered = (r: number): boolean => TC.province(r).jobs.some((j: any) => j.key === 'bread');
    expect(land.some((r) => offered(r.id))).toBe(true);
    expect(land.some((r) => r.owner === 'POL' && !offered(r.id)) || land.some((r) => r.owner === 'GER' && !offered(r.id))).toBe(true);
    for (const r of land) expect([r.name, offered(r.id)]).toEqual([r.name, whyNotFeedLand(g, 'GER', r.id) === null]);
  });
});
