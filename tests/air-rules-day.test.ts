// The day of an air battle (switch 'day', src/battle/air/day.ts; Brian, 11 December 2026: "I don't want every outcome
// of every air battle to be exactly the same ... sometimes the bombers to do better and the fighters to do better, but
// in a realistic manner"). Off, nothing of it: no line, no change. On, the cloud over the target counts and is told,
// each defending group's controller and each escort's rendezvous are drawn and told, and the after card says what the
// day did; each is mean one over the days a place sees, so the raid card stays the average day and the forces decide.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { AirSim } from '../src/battle/air/sim';
import { airRules, airRulesOff } from '../src/battle/air/rules';
import { cloudDay, cloudMean, cloudWords, DAY, dayLines, drawRow, drawRows, placedAndLed, type DayCloud } from '../src/battle/air/day';
import { cloudOf } from '../src/battle/air/sky';
import { told } from '../src/battle/air/names';
import { groupOf, namesInOne } from '../src/battle/air/squadrons';
import { airHandBack, foughtAir } from '../src/battle/air/ticket';
import { afterCard } from '../src/campaign/airfought';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';
import type { Game } from '../src/campaign/types';

type Ticket = FieldTicket<AirPlace>;
interface Flown { bmrLost: number; escLost: number; defLost: number; dropped: number; aimed: number; won: boolean }
interface Spread { bremen: (escorted: boolean, defence?: number) => { g: Game; t: Ticket; at: { x: number; y: number } }; flyOnce: (t: Ticket, seed: number, show?: boolean, at?: { x: number; y: number }) => Flown }
const spread = (): Promise<Spread> => import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as Promise<Spread>;

const fly = (t: Ticket, seed: number, at: { x: number; y: number }): AirSim => {
  const place = { ...t.place, cloud: cloudOf(at.x, at.y, t.place.when!, seed) };
  const s = new AirSim({ ...t, seed, place }, { show: true });
  s.ai.att = true; s.ai.def = true;
  let g = 0;
  while (!s.over && g++ < 200_000) s.step();
  return s;
};
const mean = (xs: number[]): number => xs.reduce((a, b) => a + b, 0) / xs.length;
const sd = (xs: number[]): number => { const m = mean(xs); return Math.sqrt(mean(xs.map((x) => (x - m) ** 2))); };

afterEach(() => airRulesOff());

describe("the day's draws are the average day on average", () => {
  it("each table's share of the fight is one over its rows' chances", () => {
    for (const table of [DAY.control, DAY.meet]) {
      const all = table.reduce((s, r) => s + r.p, 0);
      expect(all).toBeCloseTo(1, 6);
      const m = table.reduce((s, r, i) => s + r.p * drawRow(table, (table.slice(0, i).reduce((a, x) => a + x.p, 0) + r.p / 2) / all, 0.5).kit, 0);
      expect(m).toBeCloseTo(1, 2);
    }
  });

  it("a block of four Gruppen is held back only when most of them were (one sent after a feint keeps none on the ground)", () => {
    const astray = 0.97, fair = 0.5; // (u: the last row, astray; the middle, fair)
    expect(drawRow(DAY.control, astray, 0.5).how).toBe('astray');
    const one = drawRows(DAY.control, [[astray, 0.5], [fair, 0], [fair, 0], [fair, 0]]);
    expect(one.hold).toBe(0);
    expect(one.how).toBe('fair');
    const most = drawRows(DAY.control, [[astray, 0.5], [astray, 0.5], [astray, 0.5], [fair, 0]]);
    expect(most.hold).toBeGreaterThan(0.5);
    expect(most.how).toBe('astray');
  });

  it("over a place's days that month the cloud's counts average one (Bremen in December, and in July)", () => {
    for (const month of [11, 6]) {
      const days = Array.from({ length: 400 }, (_, k) => cloudDay(cloudOf(2000, 600, { year: 1943, month }, 1000 + k * 7919)));
      expect(mean(days.map((d) => d.find))).toBeGreaterThan(0.95);
      expect(mean(days.map((d) => d.find))).toBeLessThan(1.05);
      expect(mean(days.map((d) => d.aim))).toBeGreaterThan(0.95);
      expect(mean(days.map((d) => d.aim))).toBeLessThan(1.05);
      // A clear day finds more than an overcast one.
      const c = cloudOf(2000, 600, { year: 1943, month }, 1);
      expect(cloudDay({ ...c, cover: 0.05 }).find).toBeGreaterThan(cloudDay({ ...c, cover: 0.95 }).find);
      expect(cloudMean({ ...c, weather: undefined }, 0)).toBe(1);
    }
  });

  it("the after card's account: at most four lines, the day first", () => {
    const lines = dayLines({ place: 'Bremen', month: 11, raid: true, adj: 'German', cloud: { cover: 1, eighths: 8, find: 0.6, aim: 0.5, usual: 0.7 },
      control: [['I./JG 1', 'well'], ['II./JG 1', 'late'], ['III./JG 1', 'astray'], ['IV./JG 1', 'fair']], meet: [['the 354th Fighter Group', 'missed']], well: ['I./JG 1'], ragged: ['the 303rd Bomb Group'] });
    expect(lines).toEqual([
      'The day: solid cloud over Bremen, cloudier than usual for December. The fighters found each other far less easily than usual, and the bombs fell much wider of the target.',
      'The German controllers brought I./JG 1 in well, held II./JG 1 back too long and sent III./JG 1 after a feint.',
      'The escort: the 354th Fighter Group missed the rendezvous.',
      'On the day, well led: I./JG 1; ragged: the 303rd Bomb Group.',
    ]);
  });

  it("the battle's screen knows the day's lines by their words, to tell the same of several squadrons once (AirHudWords.h DayKind)", () => {
    const at = (p: string): string => readFileSync(new URL(p, import.meta.url), 'utf8');
    const kinds = /Says\[\]\[2\] = \{([\s\S]*?)\};/.exec(at('../unreal/TheaterCommand/Source/TheaterCommand/Battle/AirHudWords.h'))![1];
    const says = [...kinds.matchAll(/\{ "([^"]+)", "\w+" \}/g)].map((m) => m[1]);
    expect(says.length).toBeGreaterThan(12);
    const words = at('../src/battle/air/day.ts');
    for (const w of says) expect(words, w).toContain(w);
  });

  it('a great raid counts its squadrons instead of naming a dozen', () => {
    const w = (k: number): string => `No. 11 Group, ${k}th Wing`;
    const o = { place: 'Ruhr', month: 1, raid: true, adj: 'German', cloud: null, control: [[w(4), 'well'], [w(5), 'well'], [w(6), 'late'], [w(7), 'late'], [w(8), 'astray']] as [string, string][],
      meet: [[w(4), 'late'], [w(5), 'late'], [w(6), 'late'], [w(7), 'missed']] as [string, string][], well: [w(4)], ragged: [w(5), w(6), w(7)] };
    expect(dayLines(o)).toEqual([
      'The German controllers brought 2 squadrons in well, held 2 back too long and sent one after a feint.',
      'The escort: 3 squadrons came late to the rendezvous and one missed it.',
      'On the day, well led: one squadron; ragged: 3.',
    ]);
  });

  it("the parts of one group stand under one name, and a group's day is told in one breath", () => {
    const g = (k: number): string => `the Groupement de Chasse 3 (${k} of 7)`;
    // (an ace stands under his group's own name, as the card's rows have it)
    expect([g(1), 'the III. Gruppe, 8. Jagddivision', 'No. 11 Group, 3rd Wing', 'II./JG 1', 'the 1st Air Division'].map(groupOf))
      .toEqual(['Groupement de Chasse 3', '8. Jagddivision', 'No. 11 Group', 'II./JG 1', '1st Air Division']);
    expect(namesInOne([g(1), g(2), g(7)])).toBe('the Groupement de Chasse 3 (1, 2 and 7 of 7)');
    expect(namesInOne(['II./JG 1', 'III./JG 1', 'I./JG 26'])).toBe('II. and III./JG 1 and I./JG 26');
    expect(namesInOne(['No. 11 Group, 1st Wing', 'No. 11 Group, 3rd Wing'])).toBe('No. 11 Group, 1st and 3rd Wing');
    expect(namesInOne(['II. Gruppe, Jagdfliegerführer 2', 'III. Gruppe, Jagdfliegerführer 2'])).toBe('II. and III. Gruppe, Jagdfliegerführer 2');
    expect(namesInOne(['the II. Gruppe, 8. Jagddivision', 'the VI. Gruppe, 2. Jagddivision', 'the IV. Gruppe, 8. Jagddivision'])).toBe('the II. and IV. Gruppe, 8. Jagddivision and the VI. Gruppe, 2. Jagddivision');
    expect(namesInOne(['the 56th Fighter Group', 'the 4th Fighter Group'])).toBe('the 56th Fighter Group and the 4th Fighter Group');
    expect(namesInOne([])).toBe('');
    // (One wing of a group is one, comma or not.)
    expect(told('No. 12 Group, 1st Wing', '{N} [has|have] broken away.')).toBe('No. 12 Group, 1st Wing has broken away.');
    expect(told('II. Gruppe, 8. Jagddivision', '{N} [has|have] broken away.')).toBe('The II. Gruppe, 8. Jagddivision has broken away.');
    expect(told('Torpedo Three, Six and Eight', '{N} [has|have] broken away.')).toBe('Torpedo Three, Six and Eight have broken away.');
    expect(told('Groupement de Chasse 3 (5 of 7)', placedAndLed(0.6))).toBe('The Groupement de Chasse 3 (5 of 7) is well placed by its controller but goes in piecemeal: its leader cannot hold it together.');
    expect(told('No. 1 Wing', placedAndLed(1.4))).toBe('No. 1 Wing, well placed by its controller and well led, comes in hard and together.');
  });

  it('a raid by night is told as the night it was', () => {
    const o = { place: 'Istanbul', month: 8, raid: true, adj: 'Turkish', control: [] as [string, string][], meet: [] as [string, string][], well: ['No. 1 Group'], ragged: [], night: true };
    expect(dayLines({ ...o, cloud: { cover: 0, eighths: 0, find: 1.11, aim: 1.12, usual: 0.25 } })).toEqual([
      'The night: a clear sky over Istanbul, clearer than usual for September. The fighters found each other more easily than usual, and the bombs fell closer to the target.',
      'On the night, well led: No. 1 Group.',
    ]);
    expect(dayLines({ ...o, well: [], cloud: { cover: 0.3, eighths: 2, find: 1, aim: 1, usual: 0.3 } })).toEqual(['The night: a few clouds over Istanbul, about usual for September.']);
  });

  it('the height most of them bombed from is told beside the day, and two groups of one name once', () => {
    const o = { place: 'Bremen', month: 8, raid: true, adj: 'German', cloud: { cover: 0.3, eighths: 2, find: 1, aim: 1, usual: 0.3 }, control: [] as [string, string][], meet: [] as [string, string][], well: [] as string[], ragged: ['the strike wing', 'the strike wing'] };
    expect(dayLines({ ...o, bombed: [{ n: 20, from: 2 }, { n: 10, from: 1 }] })).toEqual([
      'The day: a few clouds over Bremen, about usual for September. From high up, the bombs fell wider.',
      'On the day, ragged: the strike wing.',
    ]);
    expect(dayLines({ ...o, bombed: [{ n: 20, from: 0 }] })[0]).toContain('From low down, the bombs fell closer together.');
    expect(dayLines({ ...o, bombed: [{ n: 20, from: 1 }, { n: 10, from: 2 }] })[0]).not.toContain('From');
  });
});

describe('the Bremen raid with the switch', () => {
  it('off: no line of the day, nothing handed back for it', async () => {
    const { bremen } = await spread();
    const { t, at } = bremen(true);
    const s = fly(t, t.seed, at);
    expect(s.history().some((e) => e.what === 'air:day')).toBe(false);
    expect(s.outcome().day).toBeUndefined();
  });

  it("on: the cloud is told as the battle opens; the day's aim and its account go back to the campaign and onto the after card", async () => {
    const { bremen } = await spread();
    const { g, t, at } = bremen(true);
    airRules({ day: true });
    const s = fly(t, t.seed, at);
    const first = s.history().find((e) => e.what === 'air:day')!;
    expect(first.t).toBe(0);
    expect(first.text).toMatch(/(cloud|clear sky) over Bremen/);
    const o = s.outcome();
    const cloud = cloudDay(cloudOf(at.x, at.y, t.place.when!, t.seed));
    expect(o.day!.aim).toBe(cloud.aim);
    expect(o.day!.told[0]).toMatch(/^The day: /);
    expect(o.day!.told.length).toBeLessThanOrEqual(4);
    const f = foughtAir(o);
    expect(f.day).toEqual(o.day);
    // The campaign books the bombs at the day's aim: the same battle with a worse aim does less.
    const won = { winner: s.over!.winner, how: s.over!.how };
    const mine = (): Game => { const x = structuredClone(g); x.phase = x.order.indexOf('UK'); return x; };
    const rep = (aim: number) => { const x = mine(); return { x, r: airHandBack(x, 'bomb', t.place.target, t.att.forces.map((f) => f.corps), { ...won, seconds: 1, lost: s.over!.lost, extra: { air: { ...o, day: { aim, told: o.day!.told } } } } as never)! }; };
    const { x: gGood, r: good } = rep(1.5), { x: gBad } = rep(0.4), { x: gSame } = rep(1.5);
    // (What the bombs stopped is booked in the month's raids: other at another aim, the same at the same.)
    expect(JSON.stringify(gGood.raids)).not.toEqual(JSON.stringify(gBad.raids));
    expect(JSON.stringify(gGood.raids)).toEqual(JSON.stringify(gSame.raids));
    const card = afterCard(mine(), good, foughtAir({ ...o, day: { aim: 1.5, told: o.day!.told } }));
    expect(card.lines.slice(-o.day!.told.length)).toEqual(o.day!.told);
  });

  it("on: the height is a choice: high up the bombs fall wider and fewer bombers are lost, low down the other way round", async () => {
    const { bremen } = await spread();
    const { t, at } = bremen(true);
    airRules({ day: true });
    const at24 = (band: 0 | 1 | 2 | null): { aim: number; lost: number } => {
      const rs = Array.from({ length: 24 }, (_, k) => {
        const seed = (t.seed + k * 7919) >>> 0;
        const s = new AirSim({ ...t, seed, place: { ...t.place, cloud: cloudOf(at.x, at.y, t.place.when!, seed) } }, { show: false });
        s.ai.att = true; s.ai.def = true;
        if (band !== null) s.command({ do: 'air:band', units: s.units.filter((u) => u.side === 'att' && u.air === 'bmr').map((u) => u.id), band }, 'att');
        for (let n = 0; !s.over && n < 200_000; n++) s.step();
        return { aim: s.outcome().day!.aim / cloudDay(cloudOf(at.x, at.y, t.place.when!, seed)).aim, lost: s.units.filter((u) => u.side === 'att' && u.air === 'bmr').reduce((n, u) => n + u.n0 - u.n, 0) };
      });
      return { aim: mean(rs.map((r) => r.aim)), lost: mean(rs.map((r) => r.lost)) };
    };
    const [low, middle, high, none] = ([0, 1, 2, null] as const).map(at24);
    expect(DAY.height.aim[1]).toBe(1); // (the raid card reckons on the middle height, and a raid without orders flies there)
    expect(none.aim).toBeCloseTo(1, 6);
    expect(middle.aim).toBeCloseTo(1, 6);
    expect(high.aim).toBeCloseTo(DAY.height.aim[2], 1);
    expect(low.aim).toBeCloseTo(DAY.height.aim[0], 1);
    expect(high.lost).toBeLessThan(middle.lost);
    expect(low.lost).toBeGreaterThan(middle.lost);
  });

  it("on: a late escort is told late, goes after the bombers, and is told when it catches them up", async () => {
    const { bremen } = await spread();
    const { t, at } = bremen(true);
    airRules({ day: true });
    let seen = false;
    for (let k = 0; k < 60 && !seen; k++) {
      const s = fly(t, (t.seed + k * 7919) >>> 0, at);
      const h = s.history().filter((e) => e.what === 'air:day' && (e.extra as { day?: string })?.day === 'meet');
      if (!h.length) continue;
      seen = true;
      expect(h[0].t).toBe(0);
      expect(h[0].text).toMatch(/(late at|missed) the rendezvous/);
      expect(h.some((e) => /sets out after the bombers|found the bomber stream/.test(e.text))).toBe(true);
    }
    expect(seen).toBe(true);
  });

  it("on: a late escort's bombers fly alone about the row's share of their way in (held, then closing at the fighters' speed less the bombers'), and it is with them before they bomb", async () => {
    const { bremen } = await spread();
    const { t, at } = bremen(true);
    airRules({ day: true });
    let late = 0;
    for (let k = 0; k < 120 && late < 3; k++) {
      const s = fly(t, (t.seed + k * 7919) >>> 0, at);
      const h = s.history();
      const held = h.find((e) => e.what === 'air:day' && (e.extra as { day?: string; how?: string }).day === 'meet' && (e.extra as { how?: string }).how === 'late' && e.t === 0);
      if (!held) continue;
      late++;
      const caught = h.find((e) => e.what === 'air:day' && /has caught up with/.test(e.text));
      const bombs = h.find((e) => e.what === 'air:bombs');
      expect(caught).toBeDefined();
      if (bombs) expect(caught!.t).toBeLessThan(bombs.t);
    }
    expect(late).toBeGreaterThan(0);
  }, 300_000);

  it("on, with the units: the same raid on many days spreads far wider, about the card, and the escort still decides", async () => {
    const { bremen, flyOnce } = await spread();
    const N = 30;
    const seeds = (t: Ticket) => Array.from({ length: N }, (_, k) => (t.seed + k * 7919) >>> 0);
    // A lighter defence than the stock film's (the cap on a box's losses binds the stock film's unescorted raid every day).
    const esc = bremen(true, 0.4), alone = bremen(false, 0.4);
    const off = seeds(esc.t).map((x) => flyOnce(esc.t, x, false, esc.at));
    airRules({ units: true, day: true });
    const on = seeds(esc.t).map((x) => flyOnce(esc.t, x, false, esc.at));
    const bare = seeds(alone.t).map((x) => flyOnce(alone.t, x, false, alone.at));
    const card = esc.t.place.forecast.bmr;
    expect(sd(on.map((r) => r.bmrLost))).toBeGreaterThan(1.4 * sd(off.map((r) => r.bmrLost)));
    expect(mean(on.map((r) => r.bmrLost))).toBeGreaterThan(card * 0.8);
    expect(mean(on.map((r) => r.bmrLost))).toBeLessThan(card * 1.25);
    // Some days go the bombers' way and some the fighters'.
    expect(on.some((r) => r.bmrLost < card / 2)).toBe(true);
    expect(on.some((r) => r.bmrLost > card * 1.5)).toBe(true);
    // On the same days, the escorted raid loses fewer bombers than the one without an escort nearly always.
    expect(on.filter((r, k) => r.bmrLost < bare[k].bmrLost).length).toBeGreaterThanOrEqual(N * 0.8);
  }, 300_000);
});

// The air tester's find 14 (26 December 2026): "6/8 cloud over the Riviera, about usual for July: the defence will find the
// bombers easily". An easy day for a cloudy place is still more cloud than sky.
describe("the sky's words fit the sky", () => {
  const day = (cover: number, usual: number, find: number): DayCloud => ({ cover, eighths: Math.round(cover * 8), find, aim: find, usual });

  it('no easy finding under more cloud than sky, no struggle under more sky than cloud', () => {
    for (const raid of [true, false]) {
      for (let k = 0; k <= 8; k++) {
        const easy = cloudWords('the Riviera', 6, day(k / 8, k / 8, 1.2), raid), hard = cloudWords('the Riviera', 6, day(k / 8, k / 8, 0.8), raid);
        expect(/easily/.test(easy)).toBe(k < 5);
        expect(/struggle/.test(hard)).toBe(k > 3);
        for (const w of [easy, hard]) expect(w).toMatch(/^[^:]+ over the Riviera, about usual for July(: [^:]+)?\.$/);
      }
    }
    expect(cloudWords('the Riviera', 6, day(0.75, 0.85, 1.15), true)).toBe(
      'A mostly cloudy sky over the Riviera, about usual for July: gaps enough to find the bombers, and for the bombers to see the target.');
  });
});
