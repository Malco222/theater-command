// Small wrong words, second look (release 2; the campaign playtest of 24 December 2026, "Small wrong words").
//
// 1. The diary told ground as won that was the Soviet Union's when the war began.
// 2. The diary joined two bad things by "Against that".
// 3. A corps named after two divisions "has halted".
// 4. "X, Y and Z and 1 more wait behind".
// 5. WAIT FOR A STORM: "You are not at war with whoever holds Brussels", a friend's town with the enemy round it.
import { describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, ensureSupply, hostileUnits, manyName, relocate, setWar } from '../src/campaign/game';
import { DIARY, diaryEntry, setDiary } from '../src/campaign/diary';
import { advanceMarches, orderMarch, settleMarches } from '../src/campaign/marches';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { setStormWait, whyNotWait } from '../src/campaign/stormwait';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import { setWeather, skyAt } from '../src/campaign/weather';
import type { BattleReport, Corps, Game, ReportUnit } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const at = (g: Game, name: string): number => g.byName[name].id;
const others = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g); };

describe('the diary', () => {
  it("the Soviet Union's first month claims no ground that was its own from the first day", () => {
    const door = TC.starts() as { level: string; depth: string; history?: string };
    TC.start({ human: 'SOV', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: ['diaryrule'] });
    const state = (): { turn: number; regions: unknown[][]; stories?: { diary?: { t: number; text: string }[] } } => JSON.parse((TC.save() as { text: string }).text);
    const first = state();
    // (the scene is as the playtest found it: Polish ground in Soviet hands with the first month's mark on it)
    const ours = first.regions.filter((r) => r[1] === 'SOV' && r[4] === 1 && r[5] === 'POL');
    expect(ours.length).toBeGreaterThan(0);
    setDiaryOn();
    TC.endMonth();
    const entry = (state().stories?.diary ?? []).find((e) => e.t === 1);
    expect(entry).toBeDefined();
    expect(entry!.text).toMatch(/^September 1939\. /);
    expect(entry!.text).not.toMatch(/Brest|Bialystok|our flag/);
  }, 120_000);

  it('ground taken in a later turn of the first month is still told', () => {
    const g = startOpen(createGame(3, 'SOV'));
    setDiary(g, true);
    g.turn = 2;
    const r = g.regions.find((x) => x.owner === 'POL' && x.ctrl === 'POL')!;
    r.prev = 'POL'; r.ctrl = 'SOV'; r.since = 1; g.flags[`fellP:${r.id}`] = g.order.indexOf('SOV');
    if (!atWar(g, 'SOV', 'POL')) setWar(g, 'SOV', 'POL');
    expect(g.order.indexOf('SOV')).toBeGreaterThan(0);
    expect(diaryEntry(g)).toContain(r.name);
  });

  it('a loss with no win before it never opens by turning against one; after a win it may', () => {
    const unit = (name: string, nat: string, men: number, lost: number): ReportUnit => ({ name, nat, kind: 'inf', divs: 2, men, lost, fate: '' });
    const fight = (id: number, place: string, won: boolean, name: string): BattleReport => ({
      id, turn: 5, week: 1, region: 5, regionName: place, attNat: 'ITA', defNat: 'UK', attackers: [unit('Some Corps', 'ITA', 30000, 4000)], defenders: [unit(name, 'UK', 20000, 6000)],
      lines: [], aPower: 1, dPower: 1, odds: 1, level: won ? 'Defeat' : 'Decisive victory', taken: !won, attLost: 4000, defLost: 6000, prisoners: 0,
    }) as unknown as BattleReport;
    const alone = new Set<string>(), after = new Set<string>();
    for (let seed = 1; seed <= 40; seed++) {
      const g = startOpen(createGame(seed, 'UK'));
      g.turn = 6;
      g.reports.push(fight(1, 'El Agheila', false, '7th Armoured Division'));
      const text = diaryEntry(g)!;
      expect(text).toContain('El Agheila');
      expect(DIARY.noWin.some((t) => text.includes(t))).toBe(true);
      expect(text).not.toMatch(/Against that|But El Agheila/);
      alone.add(text);
      g.reports.push(fight(2, 'Bardia', true, 'XIII Corps'));
      after.add(diaryEntry(g)!);
      // (two formations under one name were driven back)
      g.reports.splice(0, 2, fight(1, 'El Agheila', false, '1st South African and 50th Divisions'));
      expect(diaryEntry(g)).not.toContain('Divisions was');
    }
    expect(alone.size).toBeGreaterThan(1);
    expect([...after].some((t) => /Against that|But El Agheila/.test(t))).toBe(true);
  }, 120_000);
});

/** The diary's switch as the ship list sets it, through the doorway. */
function setDiaryOn(): void { TC.r2Ship(['diaryrule']); }

describe('a corps named after two divisions', () => {
  it('is said in the plural', () => {
    for (const n of ['1st South African and 50th Divisions', '44th and 51st Divisions', 'Transbaikal tank brigades', 'Mobile Fleet carrier fighters', 'Bologna and Savona Divisions (in the line)']) expect(manyName(n), n).toBe(true);
    for (const n of ['2nd Division', 'I Corps', 'Afrika Korps', 'Kwantung Army (with the 1st and 2nd Divisions)', 'Paris garrison']) expect(manyName(n), n).toBe(false);
  });

  it('arrives and halts on its march in the plural, and one named in the singular as before', () => {
    const g = startOpen(createGame(25, 'FRA'));
    others(g); beginHuman(g);
    const pair = addCorps(g, 'FRA', '44th and 51st Divisions', 'inf', 2, at(g, 'Paris'), {});
    const one = addCorps(g, 'FRA', 'Test Corps', 'inf', 2, at(g, 'Paris'), {});
    const month = (before?: () => void): string[] => {
      settleMarches(g); endHuman(g); others(g); beginHuman(g);
      before?.();
      const out = advanceMarches(g);
      return [...out.told.map((x) => x.note), ...out.ended.map((x) => x.note)];
    };
    const go = (c: Corps, to: string): void => { expect(orderMarch(g, c, at(g, to)).kept).toBe(true); };
    go(pair, 'Gascony');
    const said: string[] = [];
    for (let k = 0; k < 6 && !said.length; k++) said.push(...month());
    expect(said).toContain('44th and 51st Divisions have arrived at Gascony.');
    // Back in Paris with no moves left, each ordered there again; Gascony is lost in the month between: both halt.
    for (const c of [pair, one]) { relocate(g, c, g.byName.Paris); c.ap = 0; }
    relocate(g, one, g.byName.Maine);
    go(pair, 'Gascony'); go(one, 'Gascony');
    const halt = month(() => { g.byName.Gascony.ctrl = 'GER'; });
    expect(halt).toContain('44th and 51st Divisions have halted at Paris on their march to Gascony: the way is closed. They wait for orders.');
    expect(halt.some((t) => /^Test Corps has halted at .+ on its march to Gascony: the way is closed\. It waits for orders\.$/.test(t))).toBe(true);
    expect(halt.join(' ')).not.toMatch(/Divisions (has|waits)/);
  }, 120_000);
});

describe('the front is too narrow for everybody', () => {
  /** Romania's month at war with Yugoslavia, both armies struck off, one enemy corps at Oltenia and so many of his in Bucharest (the scene of tests/seat-kept-r2). */
  const behind = (n: number): string => {
    const g = startOpen(createGame(7, 'ROM'));
    others(g); beginHuman(g);
    if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
    for (const c of [...g.corps]) if (c.nat === 'ROM' || c.nat === 'YUG') { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); }
    g.byName.Oltenia.ctrl = 'YUG';
    addCorps(g, 'YUG', 'Test Army', 'inf', 3, 'Oltenia', {});
    const ids = ['Ash', 'Birch', 'Cedar', 'Elm', 'Fir', 'Hazel', 'Larch', 'Maple', 'Oak', 'Pine', 'Rowan', 'Yew'].slice(0, n).map((x) => addCorps(g, 'ROM', `${x} Corps`, 'inf', 1, 'Bucharest', {}).id);
    ensureSupply(g);
    TC.load(saveGame(g));
    const card = TC.previewAttack(ids, at(g, 'Oltenia'), false) as { lines: { label: string; value?: string; effect?: string }[] };
    return card.lines.find((l) => l.label === 'The front')?.effect ?? '';
  };
  it('names up to four that wait, and from five on three and a count, with one "and"', () => {
    const seen: string[] = [];
    for (let n = 7; n <= 11; n++) { const said = / the strongest first\.(?: Against works [^.]*\.)? (.+) waits? behind\.$/.exec(behind(n)); if (said) seen.push(said[1]); }
    const w = '[A-Z][a-z]+ Corps';
    expect(seen).toContainEqual(expect.stringMatching(new RegExp(`^${w}, ${w} and ${w}$`)));
    expect(seen).toContainEqual(expect.stringMatching(new RegExp(`^${w}, ${w}, ${w} and ${w}$`)));
    expect(seen).toContainEqual(expect.stringMatching(new RegExp(`^${w}, ${w}, ${w} and \\d more$`)));
    for (const t of seen) expect(t).not.toMatch(/ and .* and /);
  }, 120_000);
});

describe('WAIT FOR A STORM at a friend\'s town under siege', () => {
  it('says whose the town is and what can be done; over a neutral it names him', () => {
    const g = startOpen(createGame(5, 'FRA'));
    setWeather(g, true); setStormWait(g, true);
    others(g); beginHuman(g);
    const paris = g.byName.Paris;
    // A friend's town beside his army, with a German army round it.
    const friend = g.regions.find((r) => r.ctrl === 'FRA' && !r.overseas && r.nb.some((j) => g.regions[j].ctrl === 'FRA' && g.regions[j].units.some((c) => c.nat === 'FRA' && c.kind !== 'fort' && c.town === undefined)) && r.id !== paris.id && !hostileUnits(g, r, 'FRA').length)!;
    const from = friend.nb.map((j) => g.regions[j]).find((r) => r.units.some((c) => c.nat === 'FRA' && c.kind !== 'fort' && c.town === undefined))!;
    const army = from.units.filter((c) => c.nat === 'FRA' && c.kind !== 'fort' && c.town === undefined);
    friend.ctrl = 'UK';
    expect(whyNotWait(g, 'FRA', army, friend.id)).toBe(`You are not at war with the United Kingdom, which holds ${friend.name}.`);
    const foe = addCorps(g, 'GER', 'Besiegers', 'inf', 4, g.byName.Berlin.id, {});
    g.regions[foe.reg].units = g.regions[foe.reg].units.filter((c) => c !== foe); foe.reg = friend.id; friend.units.push(foe);
    const why = whyNotWait(g, 'FRA', army, friend.id)!;
    expect(why).toBe(`The enemy besieges ${friend.name}, and the town is still your ally's. An army waits for a storm only against ground the enemy holds: to raise the siege, attack without waiting.`);
    friend.ctrl = 'FRA';
    expect(whyNotWait(g, 'FRA', army, friend.id)).toContain('the town is still yours');
    expect(skyAt(g, friend.id)).toBeTruthy();
  });
});
