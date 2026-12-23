// Radio silence and Escape lines (release 2; Brian, 23 December 2026 03:45Z "keep going"), as the 3D game reads and
// orders them through the campaign bridge: the switches, the button on an army's own card, the secret service's page.
import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { ESCAPE } from '../src/campaign/escapelines';
import { SILENCE } from '../src/campaign/radiosilence';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

type Call = (...a: unknown[]) => any;
type Row = { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip: string }[] };
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const RULES = ['silencerule', 'escaperule'];
const open = (rules: string[] = ['stafffogrule', ...RULES]): Record<string, Call> => {
  const tc = TC();
  tc.start({ human: 'FRA', view: 'grand', world: true, from: 1, seed: 7 });
  tc.r2Ship(rules);
  return tc;
};
const section = (tc: Record<string, Call>, heading: string, at = -1): { text: string; rows: Row[] } | undefined => tc.page('spies', at).sections.find((x: { heading: string }) => x.heading === heading);
const id = (name: string): number => startOpen(createGame(7, 'FRA')).byName[name].id;

describe('the switches', () => {
  it('are on by the release 2 ship list, and each goes off and on in Options', () => {
    const tc = open();
    expect([tc.view().radioSilence, tc.view().escapeLines]).toEqual([true, true]);
    for (const [rule, field] of [['silencerule', 'radioSilence'], ['escaperule', 'escapeLines']]) {
      const off = tc.act(`${rule}:off`);
      expect(off.ok).toBe(true);
      expect(off.view[field]).toBe(false);
      expect(off.note).toMatch(/off/);
      expect(tc.act(`${rule}:on`).view[field]).toBe(true);
    }
    tc.act('silencerule:off'); tc.act('escaperule:off');
    expect(tc.view().quietAt).toEqual([]);
    expect(section(tc, 'RADIO SILENCE')).toBeUndefined();
    expect(section(tc, 'ESCAPE LINES')).toBeUndefined();
  });
});

describe('radio silence', () => {
  it('is offered on the card of an army near the enemy only, silences it and takes the order back', () => {
    const tc = open(), at = tc.view().quietAt as { region: number; ok: boolean; quiet: boolean; label: string; act: string; tip: string }[];
    const lorraine = id('Lorraine');
    expect(at.find((x) => x.region === lorraine)).toMatchObject({ ok: true, quiet: false, label: 'RADIO SILENCE', act: `silence:hush:${lorraine}` });
    // The army of Africa, far from any enemy, is not offered it.
    expect(at.some((x) => x.region === id('Algiers'))).toBe(false);
    const done = tc.act(`silence:hush:${lorraine}`);
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/^Your army in Lorraine is off the air: .* corps, until November 1939 or its first attack\.$/);
    const now = done.view.quietAt.find((x: { region: number }) => x.region === lorraine);
    expect(now).toMatchObject({ ok: true, quiet: true, label: 'BACK ON THE AIR' });
    expect(now.act).toMatch(/^silence:speak:\d+$/);
    const sec = section(tc, 'RADIO SILENCE')!;
    expect(sec.rows[0].title).toBe('Quiet army in Lorraine');
    expect(sec.rows[0].lines[0]).toMatch(/off the air for three months, this one counted\.$/);
    expect(tc.act(now.act).ok).toBe(true);
    expect(tc.view().quietAt.find((x: { region: number }) => x.region === lorraine).label).toBe('RADIO SILENCE');
    expect(tc.act(now.act).ok).toBe(false);
  });

  it('stands on the secret service\'s page for the province picked, and says why where it cannot', () => {
    const tc = open(), lorraine = id('Lorraine');
    const top = (): Row['buttons'][0] | undefined => tc.page('spies', lorraine).top.find((b: { act: string }) => b.act.startsWith('silence:'));
    expect(top()).toMatchObject({ label: 'RADIO SILENCE IN LORRAINE', ok: true });
    expect(tc.act(top()!.act).ok).toBe(true);
    expect(top()).toBeUndefined();
    // With the enemy's fog off there is nothing to hide: no army's card offers it, and the page says why.
    tc.act('stafffogrule:off');
    tc.act('silencerule:off'); tc.act('silencerule:on');
    expect(tc.view().quietAt).toEqual([]);
    expect(top()).toMatchObject({ ok: false });
    expect(top()!.tip).toMatch(/turn on The enemy under your fog/);
  });
});

describe('escape lines', () => {
  /** A war of France's with an agent at work in Warsaw, in German hands. */
  const withAgent = (): { tc: Record<string, Call>; agent: number } => {
    const tc = open(), g = loadGame((tc.save() as { text: string }).text)!;
    const r = g.byName['Warsaw'];
    r.ctrl = 'GER';
    const agent = g.intel.next++;
    g.intel.agents.push({ id: agent, nat: 'FRA', name: 'Heron', xp: 0, reg: r.id, ready: g.turn, mission: 'watch', born: g.turn - 3 });
    g.nations.FRA.pp = 60;
    tc.load(saveGame(g));
    return { tc, agent };
  };
  const buttons = (tc: Record<string, Call>): Row['buttons'] => section(tc, 'YOUR AGENTS')!.rows.find((r) => /Heron/.test(r.title))!.buttons;

  it('are opened and closed from the agent\'s row, and the page shows the line', () => {
    const { tc, agent } = withAgent();
    expect(section(tc, 'ESCAPE LINES')!.text).toMatch(/An agent at work in occupied ground can open one/);
    const opens = buttons(tc).find((b) => /ESCAPE LINE/.test(b.label))!;
    expect(opens).toMatchObject({ label: 'OPEN AN ESCAPE LINE  \u00B7  60 A MONTH', act: `spy:line:${agent}`, ok: true });
    expect(opens.tip).toMatch(/about one crew or pilot in 7/);
    const done = tc.act(opens.act);
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/^Agent Heron has opened an escape line (in|at) Warsaw/);
    expect(buttons(tc).filter((b) => /ESCAPE LINE/.test(b.label)).map((b) => b.label)).toEqual(['CLOSE THE ESCAPE LINE']);
    const sec = section(tc, 'ESCAPE LINES')!;
    expect(sec.rows[0].title).toMatch(/^Agent Heron's escape line (in|at) Warsaw$/);
    expect(sec.rows[0].lines).toEqual([`60 a month. It adds ${Math.round(ESCAPE.risk * 100)}% to the chance that the agent is caught this month.`, 'Nobody is hidden there now.']);
    // A section with rows stands above the agents.
    const heads = tc.page('spies', -1).sections.map((x: { heading: string }) => x.heading);
    expect(heads.indexOf('ESCAPE LINES')).toBeLessThan(heads.indexOf('YOUR AGENTS'));
    expect(tc.act(`spy:line:${agent}`).note).toMatch(/is closed/);
    expect(section(tc, 'ESCAPE LINES')!.rows).toEqual([]);
  });

  it('are not offered to an agent at home, or in the enemy\'s own country', () => {
    const tc = open(), g = loadGame((tc.save() as { text: string }).text)!;
    for (const [name, at] of [['Homebody', 'Lorraine'], ['Wanderer', 'Ruhr']]) g.intel.agents.push({ id: g.intel.next++, nat: 'FRA', name, xp: 0, reg: g.byName[at].id, ready: g.turn, mission: name === 'Homebody' ? 'guard' : 'watch', born: g.turn - 3 });
    tc.load(saveGame(g));
    const rows = section(tc, 'YOUR AGENTS')!.rows.filter((r) => /Homebody|Wanderer/.test(r.title));
    expect(rows).toHaveLength(2);
    expect(rows.flatMap((r) => r.buttons).some((b) => /ESCAPE LINE/.test(b.label))).toBe(false);
  });
});

describe('the 3D game is wired', () => {
  it('ships both ON in release 2, each with its Options row, handler and view field, and the army card carries the order', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, rule, field, flag] of [['radiosilence', 'silencerule', 'radioSilence', 'bRadioSilence'], ['escapelines', 'escaperule', 'escapeLines', 'bEscapeLines']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${rule}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${rule}")`);
      expect(pc).toContain(`|| Id == TEXT("${rule}")`);
      expect(pc).toContain(`Id == TEXT("${rule}") ? Was.${flag}`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    expect(cs).toContain('TryGetArrayField(TEXT("quietAt"), QuietRows)');
    expect(pc).toContain('View.QuietAt.Find(ArmyRegion)');
    expect(hud).toContain('Controller->UnitCardOrder(QuietAct)');
  });
  it('the Options text gives the rules\' own figures', () => {
    const pc = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', import.meta.url), 'utf8');
    expect([SILENCE.months, SILENCE.most, ESCAPE.months]).toEqual([3, 2, 2]);
    expect(pc).toMatch(/Radio silence"\), TEXT\("[^"]*for up to three months[^"]*Two armies at a time/);
    expect(pc).toMatch(/Escape lines"\), TEXT\("[^"]*two months later they are home/);
  });
});
