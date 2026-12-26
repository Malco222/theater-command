// Release 2: a wider call-up (src/campaign/wider.ts). The player of a smaller country may call up more of its people
// than history's army had, for political capital and a share of the month's income.
import { describe, expect, it } from 'vitest';
import { offers } from '../src/campaign/arsenal';
import { income, ledger } from '../src/campaign/economy';
import { createGame } from '../src/campaign/game';
import { MANPOWER, menLeft, poolAtStart } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { humanUp, passMonth } from '../src/campaign/turn';
import { MEN_PER_DIV, type Game } from '../src/campaign/types';
import { WIDER, callWider, keepWider, setWider, widerKept, widerMonth, widerMul, widerSet, widerView, widerWords } from '../src/campaign/wider';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Row { title?: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip: string }[] }
interface Page { id: string; sections: { heading: string; rows: Row[] }[] }
interface Reply { ok: boolean; note: string; view: { widerCall: boolean } }
const mine = (nat: string, seed = 3): Game => { const g = startOpen(createGame(seed, nat)); if (!humanUp(g)) expect(passMonth(g)).toBe(true); return g; };
const spend = (g: Game, nat: string): void => { g.flags[`mps:${nat}`] = poolAtStart(g, nat); g.flags[`mp:${nat}`] = 0; };
const row = (): Row | undefined => (TC().page('men') as Page).sections.flatMap((s) => s.rows).find((r) => r.title === 'A wider call-up');

describe('a wider call-up', () => {
  it('is off until it is switched on: no order, no row, and not a letter of the save', () => {
    const g = mine('SWE'), before = saveGame(g);
    expect(widerSet(g)).toBe(false);
    expect(widerView(g)).toBeNull();
    expect(callWider(g)).toBe(0);
    expect(widerMul(g, 'SWE')).toBe(1);
    expect(saveGame(g)).toBe(before);
    setWider(g, true); setWider(g, false);
    expect(saveGame(g)).toBe(before);
    TC().load(before);
    expect((TC().view() as Reply['view']).widerCall).toBe(false);
    expect(row()).toBeUndefined();
  });

  it('brings one in a hundred of the people, two divisions\' worth at most, for political capital and income', () => {
    const g = mine('DEN'), n = g.nations.DEN;
    setWider(g, true);
    n.pc = 10;
    const was = menLeft(g, 'DEN'), earned = income(g, 'DEN');
    const v = widerView(g)!;
    expect(v.why).toBeNull();
    expect(v.men).toBe(30000); // (3.8 million people: 38,000, over what one call can take in)
    expect(v.cost).toBe(n.atWar.length ? WIDER.capital.war : WIDER.capital.peace);
    expect(callWider(g)).toBe(30000);
    expect(menLeft(g, 'DEN')).toBeCloseTo(was + 30000 / MEN_PER_DIV, 9);
    expect(n.pc).toBe(10 - v.cost);
    // (30,000 of 3.8 million are 0.79 in a hundred, and three times that is lost.)
    expect(income(g, 'DEN') / earned).toBeCloseTo(1 - (3 * 30000) / 3.8e6, 9);
    const L = ledger(g, 'DEN');
    expect(L.gross).toBeCloseTo(income(g, 'DEN'), 9);
    expect(L.changes.find((c) => c.key === 'wider')!.amount).toBeCloseTo(income(g, 'DEN') - earned, 9);
    expect(g.headlines.some((h) => h.text === 'The call-up is widened: 30,000 men leave their work and join the reserve.')).toBe(true);
    // (Not twice in a season, and the loss mends as others take the jobs over.)
    expect(widerView(g)!.why).toMatch(/still being gathered in/);
    expect(callWider(g)).toBe(0);
    const at = widerMul(g, 'DEN');
    g.turn += WIDER.gap;
    expect(widerMul(g, 'DEN')).toBeGreaterThan(at);
    n.pc = 0;
    expect(widerView(g)!.why).toBe('It takes 6 political capital and you hold 0.');
    // (Switched off, nothing more is offered, but the men are still away.)
    setWider(g, false);
    expect(widerView(g)).toBeNull();
    expect(widerMul(g, 'DEN')).toBeLessThan(1);
  });

  it('ends when the country has given what it can, and takes nobody from lost ground', () => {
    const g = mine('EST');
    setWider(g, true);
    let calls = 0;
    for (; calls < 60; calls++) { g.nations.EST.pc = 20; if (!callWider(g)) break; g.turn += WIDER.gap; }
    expect(g.flags['wide:EST']).toBeLessThanOrEqual(1.13e6 * WIDER.all);
    expect(g.flags['wide:EST']).toBeGreaterThan(1.13e6 * WIDER.all - 1000);
    expect(calls).toBe(8);
    expect(widerView(g)!.why).toBe('You have called up as many of your people as the country can spare.');
    expect(widerMul(g, 'EST')).toBeGreaterThan(0.75);
    const h = mine('BEL');
    setWider(h, true);
    h.nations.BEL.pc = 20;
    for (const r of h.regions) if (r.owner === 'BEL') r.ctrl = 'GER';
    expect(widerView(h)!.men).toBe(0);
    expect(widerView(h)!.why).toMatch(/Too little of your homeland/);
    expect(callWider(h)).toBe(0);
  });

  it('is not offered to a great power, nor used by the computer\'s countries', () => {
    for (const nat of ['GER', 'UK', 'SOV', 'USA', 'ITA', 'FRA']) {
      expect(WIDER.people[nat]).toBeUndefined();
      const g = createGame(3, nat);
      g.flags.open = 1;
      setWider(g, true);
      expect(widerView(g)).toBeNull();
    }
    const g = mine('SWE');
    setWider(g, true);
    expect(passMonth(g)).toBe(true);
    expect(Object.keys(g.flags).some((k) => /^wide[tw]?:/.test(k))).toBe(false);
  });

  it('has the people of every smaller country on Europe\'s map', () => {
    const g = createGame(3, 'SWE');
    // (Vichy France is nobody's to lead: it comes of the fall of France.)
    expect(Object.keys(g.nations).filter((nat) => MANPOWER.pool[nat] === undefined && WIDER.people[nat] === undefined)).toEqual(['VIC']);
  });

  it('is a row on the page of the reserve, asked twice, and a refusal for want of men names it', () => {
    const g = mine('DEN');
    spend(g, 'DEN');
    g.nations.DEN.pc = 10;
    g.nations.DEN.pp = 500;
    const plain = offers(g, 'DEN').map((o) => o.why);
    expect(plain.some((w) => /^There are not enough men in the reserve/.test(w ?? ''))).toBe(true);
    setWider(g, true);
    const told = offers(g, 'DEN').map((o) => o.why);
    told.forEach((w, i) => expect(w).toBe(/^There are not enough men in the reserve/.test(plain[i] ?? '') ? `${plain[i]} To call up more of your people, click MEN at the top of the screen.` : plain[i]));
    TC().load(saveGame(g));
    const b = row()!.buttons[0];
    expect(b).toMatchObject({ label: 'CALL UP MORE', act: 'men:wider', ok: true });
    const first = TC().act('men:wider') as Reply;
    expect(first.ok).toBe(false);
    expect(first.note).toBe('Call up more of your people than the yearly classes bring: 30,000 men join the reserve at once. It takes 6 political capital, and their work is missed: about 2% of your income at first, less each month as others take their jobs. It cannot be undone. Press it again to call them up.');
    const second = TC().act('men:wider') as Reply;
    expect(second).toMatchObject({ ok: true, note: '30,000 men leave their work and join the reserve.' });
    const after = row()!;
    expect(after.buttons[0].ok).toBe(false);
    expect(after.lines).toEqual(['Called up this way so far: 30,000 men. The country can spare 300,000 in all.', expect.stringMatching(/^The last call is still being gathered in\. The next can go out in \w+ \d{4}\.$/)]);
    const back = loadGame((TC().save() as { text: string }).text)! as Game;
    expect(back.flags['wide:DEN']).toBe(30000);
    expect((TC().act('widerrule:off') as Reply)).toMatchObject({ ok: true, note: WIDER.says.off, view: { widerCall: false } });
    expect(row()).toBeUndefined();
    expect((TC().act('widerrule:on') as Reply)).toMatchObject({ ok: true, note: WIDER.says.on, view: { widerCall: true } });
  });

  // (The playtest of 25 December 2026: nineteen calls in one war of the Netherlands, two presses each.)
  it('goes on by itself once he has said so: as his month opens, while the reserve is short, and never with his last political capital', () => {
    const g = mine('SWE');
    setWider(g, true);
    spend(g, 'SWE');
    g.nations.SWE.pc = 40;
    TC().load(saveGame(g));
    const now = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
    expect(row()!.buttons.map((b) => b.label)).toEqual(['CALL UP MORE', 'KEEP CALLING THEM UP']);
    const said = TC().act('men:keep:1') as Reply;
    expect(said).toMatchObject({ ok: true });
    expect(said.note).toMatch(/^From next month your ministers call up more of your people by themselves: every 3 months at most,/);
    expect(now().flags['wide:SWE']).toBeUndefined();
    expect(row()!.lines.at(-1)).toBe('Your ministers go on with it by themselves while the reserve is short.');
    expect(row()!.buttons[1]).toMatchObject({ label: 'STOP CALLING THEM UP', act: 'men:keep:0', ok: true });
    const was = now().turn;
    TC().endMonth();
    expect(now().flags['widet:SWE']).toBe(was + 1);
    const once = now().flags['wide:SWE'];
    expect(once).toBeGreaterThan(1000);
    TC().endMonth(); TC().endMonth();
    expect(now().flags['wide:SWE']).toBe(once);
    // (By the rules alone, from here on.) The next call goes out when it can, unless his political capital would be gone.
    const h = now();
    spend(h, 'SWE'); h.turn = was + 1 + WIDER.gap; h.nations.SWE.pc = 2 * widerView(h)!.cost - 1;
    expect(widerMonth(h)).toBe(0);
    h.nations.SWE.pc = 2 * widerView(h)!.cost;
    expect(widerMonth(h)).toBeGreaterThan(1000);
    // With men enough it waits; taken back, it does nothing; with nobody left to call it ends and says so.
    const k = mine('SWE');
    setWider(k, true); keepWider(k, true); k.nations.SWE.pc = 40;
    expect(widerMonth(k)).toBe(0);
    spend(k, 'SWE');
    k.flags['wide:SWE'] = widerView(k)!.all;
    expect(widerMonth(k)).toBe(0);
    expect(widerKept(k)).toBe(false);
    expect(k.headlines.at(-1)!.text).toBe('The country can spare nobody more: your ministers call up no more of your people.');
    delete k.flags['wide:SWE'];
    expect(widerMonth(k)).toBe(0);
    // Off with the switch: an order left behind does nothing.
    keepWider(k, true); setWider(k, false);
    expect(widerMonth(k)).toBe(0);
  }, 60000);

  it('says small parts of an income as small', () => {
    expect(widerWords({ men: 30000, cost: 3, loses: 0.18, called: 0, all: 4e6, why: null, wants: null }).costs).toContain('about 0.2%');
    expect(widerWords({ men: 16300, cost: 3, loses: 3, called: 0, all: 130400, why: null, wants: null }).costs).toContain('about 3%');
  });
});
