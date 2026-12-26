// The small wrong words of the campaign playtest of 24 December 2026, each through the game's own doorway (display only:
// no war plays out differently).
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { AAn, aAn } from '../src/campaign/articles';
import { homeAlarms } from '../src/campaign/danger';
import { addCorps, atWar, capture, createGame, declareWar, placeName, setWar } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { startOpen } from '../src/campaign/staff';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Step { nat: string; note: string }

// The switches the 3D game ships ON (Release2Ship.cpp).
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const start = (human: string, more: object = {}): void => { TC().start({ human, view: 'grand', seed: 7, world: true, ship: SHIP, ...more }); TC().r2Ship(SHIP); };
/** The open campaign's save, changed by hand, and opened again. */
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const change = (how: (g: any) => void): void => { const g = JSON.parse((TC().save() as { text: string }).text); how(g); TC().load(JSON.stringify(g)); TC().r2Ship(SHIP); };

describe('the watch of the month names who did it', () => {
  it('ground that changes hands at the month\'s end is told of its new holder, not of the last country to move', () => {
    start('HUN');
    // May 1940 with Poland fallen: as June opens the Soviet Union takes the Baltic states under the pact.
    change((g) => { g.turn = 9; g.nations.POL.alive = false; });
    const { steps } = TC().endMonth() as { steps: Step[] };
    const told = steps.filter((x) => /Estonia|Latvia/.test(x.note));
    expect(told).toHaveLength(1);
    expect(told[0].nat).toBe('SOV');
    expect(told[0].note).toMatch(/^Soviet forces moved into /);
  });
});

describe('"a" and "an" go by the sound of the word', () => {
  it('for countries and for chances in figures', () => {
    expect(['Italian', 'American', 'Irish', 'Estonian', 'Uruguayan', 'German', 'exchange', '8%', '11%', '18%', '80%', '1%', '10%', '110%', '58%'].map((w) => `${aAn(w)} ${w}`))
      .toEqual(['an Italian', 'an American', 'an Irish', 'an Estonian', 'a Uruguayan', 'a German', 'an exchange', 'an 8%', 'an 11%', 'an 18%', 'an 80%', 'a 1%', 'a 10%', 'a 110%', 'a 58%']);
    expect(AAn('Italian')).toBe('An');
  });

  it('the red alarm: an Italian corps, a German one', () => {
    for (const [nat, word] of [['ITA', 'An Italian corps'], ['GER', 'A German corps']]) {
      const g = startOpen(createGame(7, 'GRE'));
      if (!atWar(g, nat, 'GRE')) setWar(g, nat, 'GRE');
      const r = g.byName.Ioannina ?? g.byName.Epirus;
      for (const c of [...r.units]) { c.dead = true; r.units.splice(r.units.indexOf(c), 1); }
      r.ctrl = nat;
      addCorps(g, nat, 'Test Corps', 'inf', 2, r.name, {});
      const lines = homeAlarms(g, 'GRE').filter((a) => a.region === r.id).flatMap((a) => a.lines);
      expect(lines[0]).toMatch(new RegExp(`^${word}`));
    }
  });
});

describe('the goods a neutral sells take their own verb, and one possessive', () => {
  it('a year of the war: exports go, ore goes, and nobody sells "its Brazil\'s airfields"', () => {
    start('GER');
    const said: string[] = [];
    // (every seller's patience stands just over half, and just over nothing: the month's news then tells of each one)
    for (const at of [51, 1]) {
      change((g) => {
        for (const x of ['SWE', 'BRA', 'POR', 'ARG', 'CUB']) (g.bargains.patience ??= {})[`GER:${x}`] = at;
        for (const [id, h] of Object.entries(g.bargains.rows) as [string, { buyer: string | null; share: number; until: number; round?: unknown; half?: unknown }][]) {
          if (!/brazil|azores|argentin|beef|gen-CUB|ore|swed/i.test(id)) continue;
          h.buyer = 'UK'; h.share = 1; h.until = 99; delete h.round; delete h.half;
        }
      });
      TC().endMonth();
      // (The war's own list of news, as a save keeps it: on the way to the screen three or more of a kind are one line,
      // newsfold.ts, and the sentence of each country is what is checked here.)
      said.push(...(JSON.parse((TC().save() as { text: string }).text) as { headlines: { text: string }[] }).headlines.map((h) => h.text).filter((t) => /patience/i.test(t)));
    }
    expect(said).toContain('Your patience with Sweden is half gone: its Swedish iron ore goes to your enemies.');
    for (const x of ['Argentina: its Argentine beef and grain go', 'Brazil: its airfields go', 'Cuba: its Cuban exports go', 'Portugal: the Azores go', 'Sweden: its Swedish iron ore goes']) {
      expect(said).toContain(`Germany has lost patience with ${x} to its enemies.`);
    }
  });
});

describe('an idle research team is named for whose it is', () => {
  const row = (): { t: string; tip: string } | undefined => (TC().view() as { todo: { k: string; t: string; tip: string }[] }).todo.find((x) => x.k === 'research');
  const begin = (intel: boolean): void => {
    const { nodes } = TC().tech() as { nodes: { id: string; branch: string; can?: boolean; state: string }[] };
    const node = nodes.find((n) => (n.branch === 'intel') === intel && (TC().techStart(n.id) as { ok: boolean }).ok);
    expect(node).toBeTruthy();
  };
  it('both, then the spies\' own, then nobody', () => {
    start('SWE');
    expect(row()).toMatchObject({ t: '2 RESEARCH TEAMS ARE IDLE', tip: expect.stringMatching(/^One of them is the secret service's own, for the Intelligence branch alone\./) });
    begin(false);
    expect(row()).toMatchObject({ t: 'THE SPIES\' RESEARCH TEAM IS IDLE', tip: expect.stringMatching(/It works only on the Intelligence branch\. Open RESEARCH/) });
    begin(true);
    expect(row()).toBeUndefined();
  });
  it('a great power\'s teams are research teams too, one word for all (the words\' reading of 26 December 2026, find 27)', () => {
    start('GER');
    expect(row()?.t).toMatch(/RESEARCH TEAMS? (IS|ARE) IDLE$/);
  });
});

describe('the trade page: a button only where a country would sign', () => {
  interface Row { nat: string; title: string; lines: string[]; buttons: { label: string; ok: boolean }[] }
  const sections = (): { heading: string; text: string; rows: Row[] }[] => (TC().page('trade') as { sections: { heading: string; text: string; rows: Row[] }[] }).sections;
  it('no dead SIGN, and the others counted with their reason', () => {
    start('GRE');
    const book = (): Row[] => sections().find((x) => x.heading === 'COUNTRIES YOU COULD SIGN WITH')!.rows;
    expect(sections().flatMap((x) => x.rows).flatMap((r) => r.buttons).filter((b) => b.label === 'SIGN' && !b.ok)).toEqual([]);
    for (let i = 0; i < 9 && book().length; i++) expect((TC().act(`trade:sign:${book()[0].nat}`) as { ok: boolean }).ok).toBe(true);
    // Every house is in use now (or the political capital is spent): nothing to press, and the page says what is wanting.
    expect(book()).toEqual([]);
    const wait = sections().find((x) => x.heading.startsWith('THEY WOULD SIGN IF YOU HAD'))!;
    expect(wait.rows.length).toBeGreaterThan(0);
    expect(wait.rows.length).toBeLessThanOrEqual(5);
    expect(wait.rows.every((r) => r.buttons.length === 0)).toBe(true);
    const rest = sections().find((x) => x.heading === 'NOT TODAY');
    if (rest) expect(rest.text).toMatch(/^(One more country has|\d+ more countries have) nothing to sign:\n/);
    expect(rest?.rows ?? []).toEqual([]);
  });
});

describe('ground freed for an ally is told', () => {
  it('Greek troops retake a Yugoslav province: one line, on the month\'s news, and the ground is Yugoslavia\'s', () => {
    const g = startOpen(createGame(7, 'GRE'));
    for (const nat of ['GRE', 'YUG']) if (!atWar(g, 'GER', nat)) setWar(g, 'GER', nat);
    for (const nat of ['GRE', 'YUG']) g.nations[nat].league = true;
    const r = g.regions.find((x) => x.owner === 'YUG' && !x.cap)!;
    r.ctrl = 'GER';
    capture(g, r, 'GRE');
    expect(r.ctrl).toBe('YUG');
    const told = g.headlines.filter((h) => h.text.includes('Your troops freed'));
    expect(told.map((h) => [h.text, h.nat, h.region, h.kind])).toEqual([[`Your troops freed ${placeName(r.name)}; it returns to Yugoslavia.`, 'GRE', r.id, 'info']]);
    // The enemy's own ground, and an ally's troops: no such line.
    const own = g.regions.find((x) => x.owner === 'GER' && !x.cap)!;
    capture(g, own, 'GRE');
    r.ctrl = 'GER';
    capture(g, r, 'YUG');
    expect(g.headlines.filter((h) => h.text.includes('Your troops freed'))).toHaveLength(1);
  });
});

describe('a league member drawn into its partner\'s war is told so', () => {
  it('a war of its own on the news, the first band of the month\'s card and the newsreel', () => {
    const h = startOpen(createGame(7, 'GRE'));
    for (const x of ['GRE', 'NOR', 'DEN', 'EST', 'LIT', 'ROM', 'YUG']) h.nations[x].league = true;
    const mark = monthMark(h);
    declareWar(h, 'GER', 'DEN');
    expect(atWar(h, 'GER', 'GRE')).toBe(true);
    const told = h.headlines.filter((x) => x.head === 'You are at war with Germany');
    expect(told).toHaveLength(1);
    expect(told[0]).toMatchObject({ kind: 'war', nat: 'GRE', text: "Germany's war on Denmark is war on Greece too. Under the League you stand by every member, and war on one is war on all." });
    const card = monthCard(h, mark);
    expect(card.bands[0]).toMatchObject({ word: 'WAR', head: 'You are at war with Germany' });
    expect(card.bands[0].nats).toContain('GER');
  });
  it('says nothing of the sort to a player outside the League', () => {
    const h = startOpen(createGame(7, 'SWE'));
    for (const x of ['GRE', 'DEN']) h.nations[x].league = true;
    declareWar(h, 'GER', 'DEN');
    expect(h.headlines.some((x) => /^You are at war/.test(x.head ?? ''))).toBe(false);
  });
});

describe('a landing on a country at peace can be looked at (finding 13)', () => {
  it('gives the card the day after would give, marks it as a look, and writes nothing', () => {
    start('GER', { seed: 1, world: false });
    // eslint-disable-next-line @typescript-eslint/no-explicit-any
    const T = TC() as Record<string, (...a: unknown[]) => any>;
    for (let i = 0; i < 6; i++) T.endMonth();
    const v = T.view();
    const by = new Map<number, number[]>();
    for (const c of v.corps) if (c.nat === 'GER' && c.kind === 'inf' && !c.town) by.set(c.reg, [...(by.get(c.reg) ?? []), c.id]);
    const coast = v.regions.filter((r: { ctrl: string }) => r.ctrl === 'NOR').map((r: { id: number }) => r.id);
    const before = T.save().text;
    const asked: { ids: number[]; to: number; l: any }[] = [];
    for (const ids of by.values()) for (const to of coast) asked.push({ ids: ids.slice(0, 2), to, l: T.landingPlan(ids.slice(0, 2), to) });
    expect(T.save().text).toBe(before);
    expect(asked.every((a) => a.l.look && !a.l.ok && a.l.why.startsWith('You are not at war with Norway.'))).toBe(true);
    const looks = asked.filter((a) => a.l.lines.length > 0), shut = asked.filter((a) => a.l.lines.length === 0);
    expect(looks.length).toBeGreaterThan(0);
    expect(shut.length).toBeGreaterThan(0);
    expect(shut[0].l.why).toContain(' If you were: ');
    expect(looks[0].l.lines[0]).toBe('You are not at war with Norway. If you were, and landed in the month you declared it:');
    // The war declared in earnest: the same card for every one, but for the look's own words.
    T.declare('NOR');
    for (const a of asked) {
      const real = T.landingPlan(a.ids, a.to);
      expect(real.look).toBe(false);
      expect(real.ok).toBe(a.l.lines.length > 0);
      if (!real.ok) { expect(a.l.why.toLowerCase()).toBe(`You are not at war with Norway. If you were: ${real.why}`.toLowerCase()); continue; }
      expect([a.l.verdict, a.l.tone]).toEqual([real.verdict, real.tone]);
      const own = (l: string): boolean => !/caught unready/.test(l);
      expect(a.l.lines.slice(2).filter(own)).toEqual(real.lines.filter(own));
    }
  });
});
