// War meetings and messages to allies (release 2; Brian, 25 December 2026: "host a meeting with your allies", "debate how
// you want to attack and fight and who will do what", "you can't alway trust what they agree to", "the ally will always
// look out for their best interest", "so it has to be mutually benificial"). src/campaign/meeting.ts, meetingtable.ts,
// pledges.ts, data/campaign/meeting.json, behind g.flags.warmeeting. The gate: off, nothing is written and no staff reads
// anything. On, an ally agrees only to what is worth it to itself by what its own staff can see, names a price where the
// player has one, weighs its promise again every month, and the book keeps who stood by his word, the player too.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it, vi } from 'vitest';
import { allied, createGame, atWar, placeName } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { fieldCtrl } from '../src/campaign/siege';
import * as Navy from '../src/campaign/navy';
import * as Trade from '../src/campaign/trade';
import * as Res from '../src/campaign/resources';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import * as M from '../src/campaign/meeting';
import * as T from '../src/campaign/meetingtable';
import { attacksOwed, openPledges, pledgesDue, troopsOwed } from '../src/campaign/pledges';
import { quietRowMark, quietRowSigns } from '../src/campaign/quiet';
import type { Corps, Game, Pledge, PledgeTerm } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { brokenWords, promises, tableAct, tableRow, tableRows, tableView, type TableButton, type TableView } from '../unreal/TheaterCommand/Rules/war-table';

const up = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); };
const month = (g: Game): void => { endHuman(g); up(g); };
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const id = (g: Game, name: string): number => g.byName[name].id;

const told = (g: Game, head: string): number => g.headlines.filter((h) => h.head === head).length;

let quiet: Game;
/**
 * Britain's seat in the grand campaign, the third month of the war, with France beside it. `open` takes the German army
 * away from the country behind the French frontier, and gives France a large army, so that its staff finds the door open.
 */
function war(on = true, open = false): Game {
  const g = clone(quiet);
  if (on) M.setMeeting(g, true);
  if (open) {
    const near = new Set(g.regions.filter((r) => r.ctrl === 'FRA' && !r.overseas).map((r) => r.id));
    for (let k = 0; k < 4; k++) for (const r of g.regions) if (near.has(r.id)) for (const j of r.nb) if (g.regions[j].ctrl === 'GER') near.add(j);
    for (const r of g.regions) if (near.has(r.id)) {
      // (One worn corps stays in each: a front with an enemy on it, and none to be afraid of.)
      r.units.filter((x) => x.nat === 'GER').forEach((u, k) => { if (k) u.dead = true; else u.str = Math.min(u.str, 0.3); });
      r.units = r.units.filter((u) => !u.dead);
    }
    g.corps = g.corps.filter((c) => !c.dead);
    for (const c of g.corps) if (c.nat === 'FRA' && c.kind !== 'fort') { c.divs *= 3; c.str = c.org = 1; }
  }
  return g;
}
beforeAll(() => { quiet = startOpen(createGame(3, 'UK')); up(quiet); month(quiet); month(quiet); }, 120_000);

const strike = (g: Game, nat = 'FRA'): PledgeTerm[] => M.placesFor(g, nat, 'strike').map((at) => ({ kind: 'strike', at, enemy: fieldCtrl(g, g.regions[at]), by: M.soonest(g, nat) }));
const yes = (g: Game, offers: PledgeTerm[] = []): PledgeTerm => { const x = strike(g).find((t) => M.answer(g, 'FRA', [t], offers).yes); expect(x, 'France agrees to some attack').toBeDefined(); return x!; };

describe('War meetings: switched off', () => {
  it('writes nothing, asks nothing, and leaves every staff as it was', () => {
    const g = war(false);
    expect(M.meetingOn(g)).toBe(false);
    expect(M.alliesOf(g)).toEqual([]);
    expect(pledgesDue(g, 'FRA')).toBeNull();
    expect(T.whyNoMeeting(g)).toMatch(/switched off/);
    month(g);
    expect(g.council).toBeUndefined();
    expect(saveGame(g)).not.toContain('"council"');
  });
  it('a book left in a save does nothing once the switch is off, and is not saved again', () => {
    const g = war(true, true);
    M.shake(g, 'FRA', [yes(g)], []);
    expect(saveGame(g)).toContain('"council"');
    M.setMeeting(g, false);
    expect(pledgesDue(g, 'FRA')).toBeNull();
    expect(openPledges(g, 'FRA')).toEqual([]);
    expect(saveGame(g)).not.toContain('"council"');
  });
});

describe('War meetings: an ally looks after itself', () => {
  it('refuses an attack its own staff calls hopeless, and says so in its own words', () => {
    const g = war();
    expect(M.alliesOf(g)).toContain('FRA');
    for (const x of strike(g)) {
      const a = M.answer(g, 'FRA', [x]);
      expect(a.yes).toBe(false);
      expect(a.words).toMatch(/^No\. .*(too strong|My staff gives)/);
    }
  });
  it('agrees where the door is open, and the same question has the same answer', () => {
    const g = war(true, true), x = yes(g), a = M.answer(g, 'FRA', [x]);
    expect(a.words).toMatch(/^Agreed\./);
    expect(M.answer(g, 'FRA', [x])).toEqual(a);
    expect(a.weighed.sum).toBeGreaterThanOrEqual(0);
  });
  it('weighs both sides: what it gets and what it gives make the sum', () => {
    const g = war(true, true);
    for (const x of strike(g)) {
      const w = M.weigh(g, 'FRA', [x], []);
      if (w.stop) continue;
      const sum = w.gets.reduce((s, y) => s + y.v, 0) - w.gives.reduce((s, y) => s + y.v, 0);
      expect(w.sum).toBeCloseTo(sum, 6);
      expect(w.gives.length).toBeGreaterThan(0);
    }
  });
  it('names a price the player can pay, and takes it', () => {
    const g = war(true, true);
    g.nations.UK.pp = Math.max(g.nations.UK.pp, 200);
    // (Troops for the player's own line are worth little to France: what it will not do for nothing it does for a price.)
    const asks = M.placesFor(g, 'FRA', 'lend').map((at): PledgeTerm => ({ kind: 'lend', at, n: 1, by: g.turn + 1 }));
    const goods: PledgeTerm[] = [5, 10].map((amt) => ({ kind: 'goods', good: 'pp', amt, months: 3 }));
    const priced = [...asks, ...strike(g), ...goods].map((x) => ({ x, a: M.answer(g, 'FRA', [x]) })).find((o) => o.a.price);
    expect(priced, 'something France does for a price').toBeDefined();
    expect(priced!.a.words).toMatch(/But I will do it if /);
    expect(priced!.a.yes).toBe(false);
    expect(M.answer(g, 'FRA', [priced!.x], priced!.a.price!).yes).toBe(true);
    // Nobody pays money to be sent money.
    if (priced!.x.kind === 'goods') expect(priced!.a.price!.some((p) => p.good === priced!.x.good)).toBe(false);
  });
  it('asks for more of a player who broke his word, and less of one who kept it', () => {
    const g = war(true, true), x = yes(g), was = M.answer(g, 'FRA', [x], [{ kind: 'favor' }]).weighed.sum;
    M.council(g).mine.FRA = [0, 3];
    const after = M.answer(g, 'FRA', [x], [{ kind: 'favor' }]).weighed.sum;
    expect(after).toBeLessThan(was);
    M.council(g).mine.FRA = [3, 0];
    expect(M.answer(g, 'FRA', [x], [{ kind: 'favor' }]).weighed.sum).toBeGreaterThan(after);
  });
});

describe('War meetings: a promise and what comes of it', () => {
  const deal = (g: Game, offers: PledgeTerm[] = []): Pledge => {
    const x = yes(g, offers);
    expect(M.shake(g, 'FRA', [x], offers)).not.toBeNull();
    return openPledges(g, 'FRA')[0];
  };
  it('goes into the book on both sides, survives a save, and cannot be asked twice', () => {
    const g = war(true, true), v = deal(g, [{ kind: 'favor' }]);
    expect(v.kind).toBe('strike');
    expect(M.pledgeWords(g, v)).toMatch(/^Attacks /);
    expect(openPledges(g, 'UK').map((x) => x.kind)).toEqual(['favor']);
    expect(clone(g).council).toEqual(g.council);
    expect(M.answer(g, 'FRA', [{ kind: 'strike', at: v.at, enemy: v.enemy, by: v.first }]).words).toMatch(/word on that already/);
  });
  it('France marches where it said it would, and the book says it kept its word', () => {
    const g = war(true, true), v = deal(g);
    for (let k = 0; k < 4 && !g.council!.pledges.find((x) => x.id === v.id)!.end; k++) month(g);
    const end = g.council!.pledges.find((x) => x.id === v.id)!;
    expect(end.end).toBe('kept');
    expect(M.wordOf(g, 'FRA')).toEqual([1, 0]);
    expect(told(g, 'France kept its word to you')).toBe(1);
  }, 60_000);
  it('France goes back on it when he has not done his own part, and names the place as the map does', () => {
    const g = war(true, true), v = deal(g, [{ kind: 'favor' }]), mine = openPledges(g, 'UK')[0], place = g.regions[v.at!].name;
    Object.assign(mine, { kind: 'strike', at: v.at, enemy: 'GER', first: g.turn, last: g.turn, end: 'broken', ended: g.turn });
    expect(M.secondThoughts(g, v)).toMatch(new RegExp(`^You did not do your own part: attack (the )?${place} in [A-Z]`));
  });
  it('France goes back on it when the enemy sends his army there, and tells why', () => {
    const g = war(true, true), v = deal(g), at = g.regions[v.at!];
    const spare = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort').slice(0, 14);
    for (const c of spare) { const r = g.regions[c.reg]; r.units = r.units.filter((u) => u !== c); c.reg = at.id; at.units.push(c); }
    for (let k = 0; k < 4 && !g.council!.pledges.find((x) => x.id === v.id)!.end; k++) month(g);
    const end = g.council!.pledges.find((x) => x.id === v.id)!;
    expect(end.end).toBe('broken');
    expect(end.why).toBeTruthy();
    expect(told(g, 'France broke its word to you')).toBe(1);
    expect(brokenWords(g, 0)).toEqual([expect.stringMatching(/^France broke its word to you: it promised an attack on /)]);
    expect(M.wordOf(g, 'FRA')[1]).toBe(1);
    // (What the player owed for it falls away.)
    expect(openPledges(g, 'UK')).toEqual([]);
  }, 60_000);
  it("the player's own word is judged too: an attack he never makes is broken, and France remembers", () => {
    const g = war(true, true), B = M.council(g), to = 'FRA';
    B.pledges.push({ id: B.next++, by: 'UK', to, kind: 'strike', deal: B.next++, made: g.turn, first: g.turn, last: g.turn, enemy: 'GER', at: id(g, 'Schleswig-Holstein') });
    month(g);
    expect(M.mineTo(g, to)).toEqual([0, 1]);
    expect(told(g, 'You broke your word to France')).toBe(1);
  }, 60_000);
  it('an attack by land he promised falls away without blame once the whole line has been driven from the place', () => {
    // (The promise's side of the letter the war overtakes: a pretend Hungary that had said yes to "Attack Bessarabia in
    // August" would have read "You broke your word to Germany" with the Soviet army two provinces inside its own border.
    // tests/good-name-r2 has the mark his word gets where a front of his stands: `reach`.)
    const g = war(true), B = M.council(g), far = g.regions[id(g, 'Schleswig-Holstein')];
    // No ground beside Schleswig-Holstein is his or an ally's: the line is gone from it. Beside the other the French still stand.
    const near = g.regions.find((r) => fieldCtrl(g, r) === 'GER' && r.nb.some((n) => fieldCtrl(g, g.regions[n]) === 'FRA'))!;
    expect(far.nb.some((n) => allied(g, 'UK', fieldCtrl(g, g.regions[n])))).toBe(false);
    for (const r of [far, near, far]) B.pledges.push({ id: B.next++, by: 'UK', to: 'FRA', kind: 'strike', deal: B.next++, made: g.turn, first: g.turn, last: g.turn, enemy: 'GER', at: r.id, reach: 1 });
    // (The third is a landing he promised there, which has no such mark: never made, it is his word broken as before.)
    delete B.pledges.at(-1)!.reach;
    month(g);
    const ends = B.pledges.filter((v) => v.by === 'UK').map((v) => v.end);
    expect([ends[0], ends[2]]).toEqual(['off', 'broken']);
    expect(g.headlines.map((h) => [h.text, h.head])).toContainEqual(["The war has moved on, and Schleswig-Holstein is out of your army's reach. France does not hold your promise against you, and it falls away.", 'Your promise to France falls away']);
    if (fieldCtrl(g, near) === 'GER') { expect(ends[1]).toBe('broken'); expect(M.mineTo(g, 'FRA')).toEqual([0, 2]); }
  }, 60_000);
  it('the amounts on offer fit what a country can send, a small one too', () => {
    const g = war(true);
    for (const nat of ['UK', ...M.alliesOf(g)]) for (const good of ['pp', 'oil', 'sup'] as M.Good[]) {
      const A = M.amounts(g, nat, good), most = M.canSend(g, nat, good);
      expect(A.length, `${nat} ${good}`).toBeLessThanOrEqual(3);
      expect([...A].sort((a, b) => a - b)).toEqual(A);
      if (most >= 1) expect(A.length, `${nat} ${good}`).toBeGreaterThan(0);
      for (const a of A) expect(a).toBeLessThanOrEqual(most + 1e-6);
    }
    // (The first amount the message shows is one it can spare.)
    for (const nat of M.alliesOf(g)) { const v = (tableAct(g, `table:word:${nat}`, true), tableAct(g, 'table:ask:goods', true)); if (v.much.length) expect(v.much.filter((b) => b.on)).toHaveLength(1); expect(v.wire?.text ?? '').not.toMatch(/I can spare/); }
  });
  it('a country that keeps no stocks of oil and supplies is offered none: money is all it can use', () => {
    const g = war(true);
    g.nations.FRA.pp = 60;
    const keeps = Res.keepsStores, sup = (): PledgeTerm => ({ kind: 'goods', good: 'sup', amt: M.amounts(g, 'FRA', 'sup')[0], months: M.MEETING.goods.months });
    expect(M.amounts(g, 'FRA', 'sup').length, 'France has supplies to spare').toBeGreaterThan(0);
    // (Britain keeps stocks: France is asked for supplies like any ally, and the button is live.)
    expect(M.usesGood(g, 'UK', 'sup')).toBe(true);
    expect(M.answer(g, 'FRA', [sup()]).words).not.toMatch(/keeps no stocks/);
    let v = (tableAct(g, 'table:word:FRA', true), tableAct(g, 'table:ask:goods', true));
    expect(v.where.find((b) => b.label === 'Supplies')).toMatchObject({ ok: true });
    expect(v.asks.find((b) => b.act === 'table:ask:goods')).toMatchObject({ label: 'Send money or stores', tip: 'It sends you money, oil or supplies for three months.' });
    // (And an ally that will not part with a good names that good: it said "my own stores" of its money too.)
    for (const [good, word] of [['pp', 'money'], ['oil', 'oil'], ['sup', 'supplies']] as const) expect(M.weigh(g, 'FRA', [{ kind: 'goods', good, amt: 1, months: 3 }], []).gives.map((w) => w.say)).toContain(`I need my own ${word} for my own war.`);
    // (A country that keeps none, as every small one: what an ally sent went nowhere. A pretend Greece asked the Soviet
    // Union for 40 supplies a month against a favor, had nothing from them, and paid the favor back in money.)
    const spy = vi.spyOn(Res, 'keepsStores').mockImplementation((game, nat) => nat !== 'UK' && keeps(game, nat));
    try {
      const h = war(true);
      h.nations.FRA.pp = 60;
      expect(M.usesGood(h, 'UK', 'pp')).toBe(true);
      expect(M.usesGood(h, 'UK', 'oil')).toBe(false);
      expect(M.usesGood(h, 'FRA', 'sup')).toBe(true);
      const a = M.answer(h, 'FRA', [sup()]);
      expect(a.yes).toBe(false);
      expect(a.words).toBe('No. Your country keeps no stocks of supplies, so mine would be of no use to you. Ask me for money.');
      expect(M.answer(h, 'FRA', [{ ...sup(), good: 'oil', amt: 1 }]).words).toMatch(/keeps no stocks of oil/);
      expect(M.answer(h, 'FRA', [{ kind: 'goods', good: 'pp', amt: M.amounts(h, 'FRA', 'pp')[0], months: M.MEETING.goods.months }]).words).not.toMatch(/keeps no stocks/);
      // (At the table: money is the good picked, and the other two buttons say why they are dead.)
      v = (tableAct(h, 'table:word:FRA', true), tableAct(h, 'table:ask:goods', true));
      expect(v.asks.find((b) => b.on)).toMatchObject({ act: 'table:ask:goods', ok: true, label: 'Send money', tip: 'It sends you money for three months.' });
      expect(v.where.map((b) => [b.label, b.ok, !!b.on])).toEqual([['Money', true, true], ['Oil', false, false], ['Supplies', false, false]]);
      expect(v.where[1].tip).toBe('Your country keeps no stocks of oil: it would be of no use to you.');
      expect(v.where[2].tip).toBe('Your country keeps no stocks of supplies: it would be of no use to you.');
      expect(v.much.every((b) => / in money$/.test(b.label))).toBe(true);
      expect(T.couldDo(h, 'FRA').goods).toBe(true);
      // (An ally with only stores to spare: the door to goods is shut, and says which side the fault lies on.)
      h.nations.FRA.pp = 0;
      v = tableAct(h, 'table:word:FRA', true);
      expect(v.asks.find((b) => b.act === 'table:ask:goods')).toMatchObject({ ok: false, tip: 'France has only oil or supplies to spare, and your country keeps no stocks of them.' });
      expect(T.couldDo(h, 'FRA').goods).toBe(false);
    } finally { spy.mockRestore(); }
  });
  it('goods promised are sent each month, and paid later means once the attack is made', () => {
    const g = war(true, true), B = M.council(g);
    g.nations.UK.pp = 100;
    const base = { by: 'UK', to: 'FRA', kind: 'goods' as const, good: 'pp' as const, amt: 5, months: 2, sent: 0, made: g.turn, first: g.turn, last: g.turn + 3 };
    B.pledges.push({ id: 90, deal: 80, ...base }, { id: 91, deal: 81, ...base, then: 1 }, { id: 92, by: 'FRA', to: 'UK', kind: 'strike', deal: 81, made: g.turn, first: g.turn + 5, last: g.turn + 6, enemy: 'GER' });
    M.judge(g);
    expect(B.pledges.find((x) => x.id === 90)!.sent).toBe(1);
    expect(B.pledges.find((x) => x.id === 91)!.sent).toBe(0);
    M.judge(g);
    expect(B.pledges.find((x) => x.id === 90)!.end).toBe('kept');
  });
  it('an ally does not go back on promised money for a treasury that stands a little lower: a month missed is said, a second is its broken word', () => {
    // (A pretend Soviet Union promised Greece 200 in money a month and broke its word before the first payment: "I can
    // spare 173 in money a month at the most.")
    const g = war(true), B = M.council(g), x: PledgeTerm = { kind: 'goods', good: 'pp', amt: 4, months: 3 };
    g.nations.FRA.pp = 3.5;
    expect(M.canSend(g, 'FRA', 'pp')).toBeCloseTo(3.5);
    // Asked anew it can spare no more than it has; of a promise that stands it says nothing yet.
    expect(M.weigh(g, 'FRA', [x], []).stop).toBe('I can spare 350 in money a month at the most.');
    expect(M.weigh(g, 'FRA', [x], [], { running: true }).stop).toBeNull();
    // Less than half of it, and it goes back on its word as before.
    g.nations.FRA.pp = 1.9;
    expect(M.weigh(g, 'FRA', [x], [], { running: true }).stop).toBe('I can spare 190 in money a month at the most.');
    // The month's end sends what is there: one month missed is said, and it pays the next.
    g.nations.FRA.pp = 3.5;
    const v: Pledge = { ...x, id: 95, deal: 85, by: 'FRA', to: 'UK', kind: 'goods', sent: 0, made: g.turn - 1, first: g.turn - 1, last: g.turn + 4 };
    B.pledges.push(v);
    const news = g.headlines.length, had = g.nations.UK.pp;
    M.judge(g);
    expect([v.sent, v.late, v.end]).toEqual([0, 1, undefined]);
    expect(g.headlines.slice(news).map((h) => h.text)).toContain('France sent you nothing this month: the treasury did not have it.');
    g.nations.FRA.pp = 9;
    M.judge(g);
    expect([v.sent, v.end, g.nations.UK.pp - had]).toEqual([1, undefined, 4]);
  });
  it('an ally sets promised money aside as its month opens, before it spends on anything else, and has it back when the promise ends', () => {
    // (A pretend China had the Soviet Union's word on 2,000 in money a month for three months. The Soviet Union took in
    // 15,000 a month and spent all but 1,300 of it on its army, every month: it paid once, out of what it held at the
    // handshake, twice "did not have it", and that was its broken word.)
    const g = war(true), B = M.council(g), fra = g.nations.FRA, x: PledgeTerm = { kind: 'goods', good: 'pp', amt: 4, months: 3 };
    const v: Pledge = { ...x, id: 96, deal: 86, by: 'FRA', to: 'UK', kind: 'goods', sent: 0, made: g.turn - 1, first: g.turn - 1, last: g.turn + 4 };
    B.pledges.push(v);
    // (A treasury that has not got the month's payment sets nothing aside, and the month's end says so as before.)
    const poor = clone(g), w = poor.council!.pledges.find((p) => p.id === 96)!;
    poor.nations.FRA.pp = 3;
    M.reweigh(poor, 'FRA');
    expect([w.aside, w.end, poor.nations.FRA.pp]).toEqual([undefined, undefined, 3]);
    fra.pp = 30;
    M.reweigh(g, 'FRA');
    expect([v.aside, v.end, fra.pp]).toEqual([4, undefined, 26]);
    // (Saved and loaded with the promise.)
    expect(clone(g).council!.pledges.find((p) => p.id === 96)!.aside).toBe(4);
    // It spends the rest on its army: the month's payment goes all the same.
    fra.pp = 0.5;
    const had = g.nations.UK.pp, news = g.headlines.length;
    M.judge(g);
    expect([v.sent, v.late, v.aside, v.end, fra.pp, g.nations.UK.pp - had]).toEqual([1, undefined, undefined, undefined, 0.5, 4]);
    expect(g.headlines.slice(news).map((h) => h.text).join(' ')).not.toMatch(/sent you nothing/);
    // Its next month: what it set aside is weighed with its treasury, and set aside once.
    fra.pp = 30;
    M.reweigh(g, 'FRA');
    M.reweigh(g, 'FRA');
    expect([v.aside, fra.pp]).toEqual([4, 26]);
    // The promise ends (he leaves the alliance; the switch goes off): the money is France's own again.
    const left = clone(g), gone = clone(g);
    M.dropPromises(left, 'off');
    expect([left.council!.pledges.find((p) => p.id === 96)!.end, left.council!.pledges.find((p) => p.id === 96)!.aside, left.nations.FRA.pp]).toEqual(['off', undefined, 30]);
    expect(M.setMeeting(gone, false)).toBe(true);
    expect([gone.council, gone.nations.FRA.pp]).toEqual([undefined, 30]);
    // And its last payment closes the promise with nothing left aside.
    v.sent = 2;
    M.judge(g);
    expect([v.sent, v.end, v.aside, fra.pp]).toEqual([3, 'kept', undefined, 26]);
  });
  it('goods no road or sea lane can carry are nobody\'s broken word: the promise falls away, and what was promised for it', () => {
    // (The pretend wars of 26 December 2026: America gave China its word on money a month, Japan stood across every way to
    // it, and the second month it counted as America's broken word, one of two that turned China cool.)
    const g = war(true, true), B = M.council(g), news = (): string[] => g.headlines.slice(-3).map((h) => h.text);
    g.nations.UK.pp = 100;
    // (Every way from Britain to Canada shut, as an enemy across the sea lanes shuts it: the trade's own route everywhere else.)
    const real = Trade.tradeRoute, shut = { on: true };
    const spy = vi.spyOn(Trade, 'tradeRoute').mockImplementation((h, a, b, ctx) => (shut.on && a === 'UK' && b === 'CAN' ? { way: 'none', seas: [], lost: 0, keeps: 0 } : real(h, a, b, ctx)));
    const base = { by: 'UK', to: 'CAN', kind: 'goods' as const, good: 'pp' as const, amt: 5, months: 3, sent: 0, made: g.turn, first: g.turn, last: g.turn + 4 };
    const its = { by: 'CAN', to: 'UK', kind: 'strike' as const, made: g.turn, first: g.turn + 5, last: g.turn + 6, enemy: 'GER' };
    B.pledges.push({ id: 90, deal: 80, ...base }, { id: 92, deal: 80, ...its }, { id: 93, deal: 81, ...base }, { id: 94, deal: 81, ...its }, { id: 95, deal: 82, ...base, to: 'FRA' });
    const of = (id: number): Pledge => B.pledges.find((x) => x.id === id)!;
    M.judge(g);
    expect(of(90)).toMatchObject({ sent: 0, shut: 1 });
    expect(of(90).late).toBeUndefined();
    expect(of(95).sent).toBe(1);
    expect(g.headlines.map((h) => h.text)).toContain('Nothing went to Canada this month: no road or sea lane is open. If the way is still shut next month, your promise falls away.');
    // (A way that opens again: the month it was shut is not held against him.)
    const half = clone(g);
    shut.on = false;
    M.judge(half);
    expect(half.council!.pledges.find((x) => x.id === 90)).toMatchObject({ sent: 1 });
    expect(half.council!.pledges.find((x) => x.id === 90)!.shut).toBeUndefined();
    shut.on = true;
    // Shut a second month: it falls away, and so does Canada's half of each bargain. Nobody's word is broken.
    M.judge(g);
    expect([90, 92, 93, 94].map((id) => of(id).end)).toEqual(['off', 'off', 'off', 'off']);
    expect(news()).toContain('The money you promised Canada cannot reach it: for a second month no road or sea lane is open. Your promise falls away, and nobody is blamed.');
    expect(news()).toContain('Your promise to Canada fell away, and what it promised you in return falls away with it.');
    expect(g.headlines.filter((h) => h.head === 'Your deal with Canada is off')).toHaveLength(1);
    expect([M.mineTo(g, 'CAN'), M.wordOf(g, 'CAN')]).toEqual([[0, 0], [0, 0]]);
    expect(of(95).end).toBeUndefined();
    spy.mockRestore();
    // (A treasury that does not have it is his own doing, as it was: the second month breaks his word.)
    g.nations.UK.pp = 0;
    M.judge(g);
    expect(of(95)).toMatchObject({ late: 1 });
    expect(g.headlines.at(-1)!.text).toBe('Nothing went to France this month: the treasury did not have it. Miss it twice and your word is broken.');
    M.judge(g);
    expect(of(95).end).toBe('broken');
    expect(M.mineTo(g, 'FRA')).toEqual([0, 1]);
  });
  it('troops promised stand at the place in time', () => {
    const g = war(true, true), at = M.placesFor(g, 'FRA', 'hold')[0], x: PledgeTerm = { kind: 'hold', at, n: 1, by: g.turn + 1 };
    expect(M.shake(g, 'FRA', [x], [])).not.toBeNull();
    month(g); month(g);
    const v = g.council!.pledges.find((y) => y.kind === 'hold')!;
    expect(v.met === 1 || v.end === 'kept').toBe(true);
  }, 60_000);
  it('an alliance that ends takes its promises with it, and nobody broke his word', () => {
    const g = war(true, true), v = deal(g);
    g.nations.FRA.alive = false;
    M.judge(g);
    expect(g.council!.pledges.find((x) => x.id === v.id)!.end).toBe('off');
    expect(M.wordOf(g, 'FRA')).toEqual([0, 0]);
  });
});

describe('War meetings: at the table', () => {
  const sit = (open = true): Game => { const g = war(true, open); g.nations.UK.pc = 30; expect(T.openMeeting(g)).toBeNull(); return g; };
  it('costs political capital, and comes about twice a year', () => {
    const g = war(true, true);
    g.nations.UK.pc = 3;
    expect(T.openMeeting(g)).toMatch(/political capital/);
    g.nations.UK.pc = 30;
    expect(T.openMeeting(g)).toBeNull();
    expect(g.nations.UK.pc).toBe(30 - M.MEETING.meeting.pc);
    T.leaveMeeting(g);
    expect(T.whyNoMeeting(g)).toMatch(/Your allies come again in/);
    g.turn += M.MEETING.meeting.every;
    expect(T.whyNoMeeting(g)).toBeNull();
  });
  it('everybody puts a place on the map, and each ally is for its own', () => {
    const g = sit(), m = T.meetingNow(g)!;
    expect(m.who).toContain('FRA');
    const own = m.plans.find((p) => p.by === 'FRA')!;
    expect(T.stanceOn(g, 'FRA', own)).toBeGreaterThan(0);
    for (const p of m.plans) expect(atWar(g, p.by, p.enemy)).toBe(true);
  });
  it('an argument that counts moves an ally, one that does not leaves it cold, and it hears only so many', () => {
    const g = sit(), m = T.meetingNow(g)!;
    m.plans = m.plans.filter((p) => p.by === 'FRA');
    expect(T.putPlan(g, id(g, 'Schleswig-Holstein'))).toBeNull();
    const plan = m.plans[m.on], A = T.argumentsFor(g, 'FRA', plan);
    expect(A.length).toBe(M.MEETING.table.cards);
    expect(A.some((x) => x.force === 0)).toBe(true);
    const before = T.stanceOn(g, 'FRA', plan), cold = A.find((x) => x.force === 0)!;
    expect(T.argue(g, 'FRA', cold.id)).toBeNull();
    expect(T.stanceOn(g, 'FRA', plan)).toBeCloseTo(before, 6);
    const warm = T.argumentsFor(g, 'FRA', plan).find((x) => x.force > 0);
    if (warm) { expect(T.argue(g, 'FRA', warm.id)).toBeNull(); expect(T.stanceOn(g, 'FRA', plan)).toBeGreaterThan(before); }
    while (T.pressLeft(g, 'FRA') > 0) T.argue(g, 'FRA', T.argumentsFor(g, 'FRA', plan)[0].id);
    expect(T.argue(g, 'FRA', T.argumentsFor(g, 'FRA', plan)[0].id)).toMatch(/dug in/);
  });
  it('goes from the plan to the parts to the handshake, and the promises are in the book', () => {
    const g = sit(), m = T.meetingNow(g)!;
    expect(T.settle(g, m.plans.findIndex((p) => p.by === 'FRA'))).toBeNull();
    expect(m.step).toBe(2);
    expect(T.giveJob(g, 'FRA', 'main')).toBeNull();
    const a = T.standsAt(g, 'FRA')!;
    for (const x of a.yes ? [] : a.price ?? []) T.addOffer(g, 'FRA', x);
    expect(T.ready(g)).toContain('FRA');
    expect(T.toHandshake(g)).toBeNull();
    expect(T.shakeAll(g)).toContain('FRA');
    expect(T.meetingNow(g)).toBeNull();
    expect(openPledges(g, 'FRA').some((v) => v.kind === 'strike')).toBe(true);
  });
  it('nobody shakes hands on a plan that is hopeless for him, and a meeting left open ends with the month', () => {
    const g = sit(false), m = T.meetingNow(g)!;
    T.settle(g, 0);
    m.jobs.FRA = 'main'; m.offers.FRA = [];
    expect(T.ready(g)).not.toContain('FRA');
    expect(clone(g).council!.meet).toEqual(g.council!.meet);
    month(g);
    expect(g.council!.meet).toBeUndefined();
  }, 60_000);
});

describe('War meetings: allies write too', () => {
  it('a letter asks for something, offers something, and a yes puts both in the book', () => {
    const g = war(true, true), B = M.council(g);
    B.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    g.nations.UK.pp = 100;
    expect(M.letterWords(g, B.letters[0])).toMatch(/^Send me .* a month for 3 months, and I will attack /);
    expect(M.answerLetter(g, 70, true)).toMatch(/shake hands with France/);
    expect(openPledges(g, 'FRA').length).toBe(1);
    expect(openPledges(g, 'UK').length).toBe(1);
  });
  it('an ally offers a blow somewhere else before one on the very place it asks him to attack, and says so where it has no other', () => {
    // (A pretend Germany, 26 December 2026, read Romania's "Attack Moldavia in September, and I will attack Moldavia in
    // October": a blow that is worth something to him only where his own fails.)
    const g = war(true, true), saar = id(g, 'Saar'), baden = id(g, 'Baden');
    expect(M.placesFor(g, 'FRA', 'strike', 3)).toEqual([saar, baden]);
    const ask: PledgeTerm = { kind: 'strike', at: saar, enemy: 'GER', by: g.turn + 2 };
    // (France would shake on a blow at the Saar itself for his attack there, the first place on its list. It offers another.)
    const w = M.weigh(g, 'FRA', [{ ...ask, by: g.turn + 3 }], [ask]);
    expect([w.stop, !!w.going, w.sum >= 0]).toEqual([null, false, true]);
    const give = M.wouldGive(g, 'FRA', ask);
    expect(give).not.toBeNull();
    expect(give!.at).not.toBe(saar);
    // (The words, read from France's seat, whose army stands before the Saar.)
    const f = clone(g);
    f.human = 'FRA';
    const words = (gives: PledgeTerm): string => M.letterWords(f, { id: 70, nat: 'UK', turn: f.turn, until: f.turn + 1, asks: [ask], gives: [gives] });
    const month = M.monthName(g.turn + 2), next = M.monthName(g.turn + 3);
    expect(words({ kind: 'strike', at: baden, enemy: 'GER', by: g.turn + 3 })).toBe(`Attack the Saar in ${month}, and I will attack Baden in ${next}.`);
    expect(words({ kind: 'strike', at: saar, enemy: 'GER', by: g.turn + 3 })).toBe(`Attack the Saar in ${month}, and I will attack there too in ${next}.`);
    expect(words({ kind: 'strike', at: saar, enemy: 'GER', by: g.turn + 2 })).toBe(`Attack the Saar in ${month}, and I will attack there too the same month.`);
    expect(words({ kind: 'busy', enemy: 'GER', by: g.turn + 3 })).toBe(`Attack the Saar in ${month}, and I will attack Germany in ${next}.`);
  });
  it('a no costs nothing, but turning down a favor owed is a broken word', () => {
    const g = war(true, true), B = M.council(g);
    B.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    expect(M.answerLetter(g, 70, false)).toMatch(/no grudge/);
    expect(M.mineTo(g, 'FRA')).toEqual([0, 0]);
    B.pledges.push({ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9 });
    B.letters = [{ id: 73, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 }];
    expect(M.answerLetter(g, 73, false)).toMatch(/broken word/);
    expect(M.mineTo(g, 'FRA')).toEqual([0, 1]);
  });
  it('a letter that asks for goods no road or sea lane can carry any more says so and is taken back, on the day it comes where the way shut before he could read it', () => {
    // (A pretend Thailand, 26 December 2026.) Italy called: "If your army cannot come, send me 500 in money a month for 3
    // months." Germany had fallen between the month's close, when Italy wrote, and Thailand's turn, and the lanes to Italy
    // with it. Thailand gave its word, "Nothing went to Italy this month: no road or sea lane is open", and a month later
    // the promise fell away: a letter that no answer could have met.
    const g = war(true, true), B = M.council(g);
    g.nations.UK.pp = 100;
    B.pledges.push({ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9 });
    M.put(g, { id: 73, nat: 'FRA', turn: g.turn + 1, until: g.turn + 2, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 });
    M.put(g, { id: 74, nat: 'FRA', turn: g.turn + 1, until: g.turn + 2, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] });
    const [owed, offer] = B.letters!;
    expect([M.askGone(g, owed), M.askGone(g, offer)]).toEqual([null, null]);
    g.turn++;
    const real = Trade.tradeRoute;
    const spy = vi.spyOn(Trade, 'tradeRoute').mockImplementation((h, a, b, ctx) => (a === 'UK' && b === 'FRA' ? { way: 'none', seas: [], lost: 0, keeps: 0 } : real(h, a, b, ctx)));
    try {
      const words = 'I asked for your money. No road and no sea lane is open between us now. Forget what I asked.';
      expect([M.askGone(g, owed), M.askGone(g, offer)]).toEqual([`${words} You still owe me the favor.`, words]);
      expect(M.askGone(g, { ...offer, asks: [{ kind: 'goods', good: 'oil', amt: 5, months: 3 }] })).toMatch(/^I asked for your oil\./);
      // (A letter that has lain a month, and the way shut since: it says so, and can only be put away.)
      const late = clone(g);
      for (const l of late.council!.letters!) l.turn--;
      M.lettersArrive(late);
      expect(tableAct(late, 'table:book', true).letters.map((x) => [x.text, x.buttons.map((b) => b.label)])).toEqual([[`${words} You still owe me the favor.`, ['PUT IT AWAY']], [words, ['PUT IT AWAY']]]);
      expect(M.answerLetter(late, 74, true)).toBe('France takes its letter back. Nothing is held against you.');
      expect(M.answerLetter(late, 73, true)).toBe('France takes its letter back. Nothing is held against you.');
      expect([late.council!.letters, openPledges(late, 'UK').map((v) => [v.kind, v.back])]).toEqual([undefined, [['favor', 1]]]);
      // (Shut before he could read it: France takes both back on the day they come, and the news says so in their place.)
      M.lettersArrive(g);
      expect(B.letters).toBeUndefined();
      // (Two letters of one month from one writer, as only a test has them: each line is one of the two, in either order.)
      expect(g.headlines.filter((h) => h.nat === 'FRA').slice(-2).map((h) => [h.head, h.text, h.region]).sort((a, b) => String(b[1]).length - String(a[1]).length)).toEqual([
        ['France takes back its letter', `France wrote to you, and the war overtook its letter before it reached you: "${words} You still owe me the favor."`, undefined],
        ['France takes back its letter', `France wrote to you, and the war overtook its letter before it reached you: "${words}"`, undefined],
      ]);
      expect(g.headlines.some((h) => h.head === 'A letter from France')).toBe(false);
      expect([openPledges(g, 'UK').map((v) => [v.kind, v.back]), openPledges(g, 'FRA').length, tableRow(g)]).toEqual([[['favor', 1]], 0, null]);
    } finally { spy.mockRestore(); }
  });
  it('a favor called in for an attack the war overtook before he could read the letter is called in at once for goods, and the news says so', () => {
    // (A pretend Britain, 26 December 2026: "You owe me a favor. Open a second front: land at Narvik in March. Answer it
    // under DIPLOMACY" in the month's news, "Forget what I asked. You still owe me the favor" in the letter the same day,
    // and a month later "Send me 1,000 in money a month for 3 months". The enemy moves between a month's close, when the
    // letter is written, and his turn.)
    const g = war(true, true), B = M.council(g), berlin = id(g, 'Berlin');
    g.nations.UK.pp = 30;
    B.pledges.push({ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9 });
    M.put(g, { id: 73, nat: 'FRA', turn: g.turn + 1, until: g.turn + 2, asks: [{ kind: 'strike', at: berlin, enemy: 'GER', by: g.turn + 3 }], gives: [], due: 1 });
    const news = g.headlines.at(-1)!, l = B.letters![0];
    expect(news).toMatchObject({ head: 'A letter from France', nat: 'FRA', region: berlin });
    // (Not yet his month: nothing is touched.)
    const closed = saveGame(g);
    M.lettersArrive(g);
    expect(saveGame(g)).toBe(closed);
    g.turn++;
    expect(M.askGone(g, l)).toMatch(/^I asked for your attack on Berlin\./);
    // (With the war meetings off there is no letter to look at.)
    const off = clone(g);
    off.flags.warmeeting = 0;
    const was = saveGame(off);
    M.lettersArrive(off);
    expect(saveGame(off)).toBe(was);
    M.lettersArrive(g);
    expect(l).toMatchObject({ id: 73, due: 1, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', months: 3 }] });
    expect(M.askGone(g, l)).toBeNull();
    const words = M.letterWords(g, l);
    expect(words).toMatch(/^You owe me a favor\. Send me [\d,]+ in money a month for 3 months\.$/);
    expect(news.text).toBe(`France writes to you: "${words}" Answer it under DIPLOMACY.`);
    expect(news.region).toBeUndefined();
    expect(openPledges(g, 'UK')[0].back).toBe(1);
    // (Once is enough: a second look changes nothing.)
    const now = saveGame(g);
    M.lettersArrive(g);
    expect(saveGame(g)).toBe(now);
    expect(tableAct(g, 'table:book', true).letters[0]).toMatchObject({ text: words, buttons: [{ label: 'AGREE' }, { label: 'TURN DOWN' }] });
    expect(M.answerLetter(g, 73, true)).toBe('You agree. France counts on you.');
    expect(openPledges(g, 'UK').map((v) => v.kind)).toEqual(['goods']);
  });
  it('a letter the war has overtaken says so and is taken back: no word is broken, and a favor is still owed', () => {
    // (tests/good-name-r2 has the call it was found with: a pretend Hungary's "Attack Bessarabia in August", which read "Land
    // at Bessarabia" a month on. Here the same of a favor called in, with nothing but the war meetings switched on.)
    const g = war(true, true), B = M.council(g), berlin = id(g, 'Berlin');
    B.pledges.push({ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9 });
    B.letters = [{ id: 73, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'strike', at: berlin, enemy: 'GER', by: g.turn + 2 }], gives: [], due: 1 }];
    expect(M.blowAt(g, 'UK', berlin)).toBeNull();
    const words = 'I asked for your attack on Berlin. The war has moved on, and your army can no longer come at it. Forget what I asked. You still owe me the favor.';
    expect(M.askGone(g, B.letters[0])).toBe(words);
    expect(M.letterWords(g, B.letters[0])).toBe(words);
    expect(tableAct(g, 'table:book', true).letters[0]).toMatchObject({ text: words, buttons: [{ label: 'PUT IT AWAY', act: 'table:letter:73:0' }] });
    // (Asked for as a landing, and a sea on the way has closed since: it says which. A pretend Britain read "the war has
    // moved on" of a landing in Gascony the day the letter came: the enemy's fleet had sailed into the English Channel.)
    {
      const sea = clone(g), london = sea.regions[id(sea, 'London')];
      sea.flags.secondfront = 1;
      sea.nations.UK.sealift = Math.max(1, sea.nations.UK.sealift);
      expect(london.units.filter((c) => c.nat === 'UK' && c.kind !== 'fort').length).toBeGreaterThanOrEqual(2);
      const lane = vi.spyOn(Navy, 'laneBar').mockReturnValue({ kind: 'sea', sea: london.seas[0] });
      try { expect(M.askGone(sea, M.council(sea).letters![0])).toBe('I asked for your landing at Berlin. The English Channel is closed to your troopships now. Forget what I asked. You still owe me the favor.'); }
      finally { lane.mockRestore(); }
      // (No sea shut on the way, the old words stand.)
      expect(M.askGone(sea, M.council(sea).letters![0])).toBe(words);
    }
    const left = clone(g), owed = (x: Game): string[] => openPledges(x, 'UK').map((v) => v.kind);
    expect(tableAct(g, 'table:letter:73:0', true).note).toBe('France takes its letter back. Nothing is held against you.');
    expect([M.mineTo(g, 'FRA'), owed(g), B.letters]).toEqual([[0, 0], ['favor'], undefined]);
    expect(openPledges(g, 'UK')[0].back).toBe(1);
    // Left lying, it is taken back as the month closes, where turning it down or leaving it was a broken word.
    month(left);
    expect(left.headlines.map((h) => [h.text, h.head])).toContainEqual([`France takes back its letter to you: "${words}"`, 'France takes back its letter']);
    expect([M.mineTo(left, 'FRA'), owed(left)]).toEqual([[0, 0], ['favor']]);
    // (The favor is called in next for what no month's fighting can overtake, where he has any to send. A pretend America of
    // 1943 owed the Soviet Union a favor while Italy fell apart, and four months running it read "You owe me a favor. Open a
    // second front: land at ..." in a letter that said "Forget what I asked" on the day it came.)
    expect(openPledges(left, 'UK')[0].back).toBe(1);
    const sure = war(true, true), S = M.council(sure);
    sure.nations.UK.pp = 100;
    S.pledges.push({ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: sure.turn - 3, first: sure.turn - 3, last: sure.turn + 9 });
    S.letters = [{ id: 73, nat: 'FRA', turn: sure.turn, until: sure.turn + 1, asks: [{ kind: 'strike', at: id(sure, 'Berlin'), enemy: 'GER', by: sure.turn + 2 }], gives: [], due: 1 }];
    // (Nine months before it runs out France would have waited: nothing it wants of Britain is worth a letter.)
    expect(M.wantsOfYou(sure, 'FRA')).toEqual([]);
    M.judge(sure);
    expect(S.pledges.find((v) => v.kind === 'favor')).toMatchObject({ back: 1 });
    expect(S.letters?.find((l) => l.due)).toMatchObject({ nat: 'FRA', asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], due: 1 });
    expect(M.letterWords(sure, S.letters!.find((l) => l.due)!)).toBe('You owe me a favor. Send me 500 in money a month for 3 months.');
    // (While the ask stands nothing changes: goods, and a place a front of his touches.)
    expect(M.askGone(g, { id: 74, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 })).toBeNull();
    const near = M.wantsOfYou(g, 'FRA').find((x) => x.kind === 'strike');
    if (near) expect(M.askGone(g, { id: 75, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [near], gives: [] })).toBeNull();
  }, 60_000);
  it('a favor he owes is called in for the best he can do as it runs out, and is said to rest where it never was', () => {
    const g = war(true, true), B = M.council(g), due = () => B.letters?.find((l) => l.due);
    g.nations.UK.pp = 100;
    // France has nothing to ask of Britain that is worth a letter; the least it would settle for is money.
    expect(M.wantsOfYou(g, 'FRA')).toEqual([]);
    expect(M.wantsOfYou(g, 'FRA', true)[0]).toEqual({ kind: 'goods', good: 'pp', amt: 5, months: 3 });
    const owes = (left: number): void => { B.pledges = [{ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 12 + left, first: g.turn - 12 + left, last: g.turn + left }]; B.letters = []; };
    // Nine months to go: it has found no use for the favor, and waits.
    owes(9);
    M.judge(g);
    expect(due()).toBeUndefined();
    expect(B.pledges[0].end).toBeUndefined();
    // Three to go: it settles for the best he can do.
    owes(3);
    M.judge(g);
    expect(due()).toMatchObject({ nat: 'FRA', asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 });
    expect(M.letterWords(g, due()!)).toBe('You owe me a favor. Send me 500 in money a month for 3 months.');
    // One that nobody called in: the year runs out, and he is told that the matter rests. Nobody's word is broken.
    owes(0);
    M.judge(g);
    expect(B.pledges[0]).toMatchObject({ kind: 'favor', end: 'off' });
    expect(told(g, 'France lets your favor rest')).toBe(1);
    expect(g.headlines[g.headlines.length - 1].text).toBe('France never called in the favor you owed it, and lets the matter rest. You owe it nothing.');
    expect(M.mineTo(g, 'FRA')).toEqual([0, 0]);
  });
  it('a favor called in asks for no more of a good than a favor is worth to the ally', () => {
    const g = war(true, true), B = M.council(g), due = () => B.letters?.find((l) => l.due), fair = M.MEETING.letters.fair;
    g.nations.UK.pp = 100;
    g.nations.FRA.pp = 0;
    const worth = (amt: number): number => M.goodsWorth(g, 'FRA', 'pp', amt, 3);
    const money = (fair?: number, amt?: number): number | undefined => M.wantsOfYou(g, 'FRA', true, fair === undefined ? undefined : { fair, amt }).find((x) => x.good === 'pp')?.amt;
    // A France with an empty treasury. 500 a month is the most Britain could send, and unbounded that is what it asks for.
    expect(worth(5)).toBeGreaterThan(worth(3));
    expect(money()).toBe(5);
    // Bounded, it asks for the largest amount that is worth no more to it, and for the smallest where even that is worth more.
    expect(money(worth(5))).toBe(5);
    expect(money((worth(5) + worth(3)) / 2)).toBe(3);
    expect(money((worth(3) + worth(2)) / 2)).toBe(2);
    expect(money(worth(1) / 2)).toBe(1);
    // And no more a month than it sent him for the favor, where it sent goods: 300 a month for 300 a month.
    expect(money(99, 3)).toBe(3);
    expect(money(99, 4)).toBe(3);
    expect(money(99, 40)).toBe(5);
    expect(money((worth(3) + worth(2)) / 2, 3)).toBe(2);
    // (The rules' own bound: an amount one step smaller than one worth more than 2 is still worth 1, a letter's worth.)
    expect(fair).toBe(2);
    // The letter that calls a favor in keeps to the bound.
    B.pledges = [{ id: 71, by: 'UK', to: 'FRA', kind: 'favor', deal: 72, made: g.turn - 9, first: g.turn - 9, last: g.turn + 3 }];
    B.letters = [];
    try {
      M.MEETING.letters.fair = (worth(3) + worth(2)) / 2;
      M.judge(g);
    } finally { M.MEETING.letters.fair = fair; }
    expect(due()).toMatchObject({ nat: 'FRA', asks: [{ kind: 'goods', good: 'pp', amt: 2, months: 3 }], gives: [], due: 1 });
    expect(M.letterWords(g, due()!)).toBe('You owe me a favor. Send me 200 in money a month for 3 months.');
    // A favor it was owed for 300 in money a month, all sent: it asks for 300 a month, where it could have had 500.
    B.pledges = [
      { id: 73, by: 'FRA', to: 'UK', kind: 'goods', good: 'pp', amt: 3, months: 3, deal: 75, made: g.turn - 9, first: g.turn - 8, last: g.turn - 6, end: 'kept', ended: g.turn - 6 },
      { id: 74, by: 'UK', to: 'FRA', kind: 'favor', deal: 75, made: g.turn - 9, first: g.turn - 9, last: g.turn + 3 },
    ];
    B.letters = [];
    M.judge(g);
    expect(due()).toMatchObject({ nat: 'FRA', asks: [{ kind: 'goods', good: 'pp', amt: 3, months: 3 }], gives: [], due: 1 });
    expect(M.letterWords(g, due()!)).toBe('You owe me a favor. Send me 300 in money a month for 3 months.');
  });
  it('a favor is called in only once the ally has done what it promised for it', () => {
    const g = war(true, true), B = M.council(g), due = () => B.letters?.find((l) => l.due), at = M.placesFor(g, 'FRA', 'strike')[0];
    g.nations.UK.pp = 100;
    const owes = (its: Partial<Pledge>): void => {
      B.pledges = [
        { id: 90, by: 'FRA', to: 'UK', kind: 'strike', deal: 92, made: g.turn - 10, first: g.turn, last: g.turn + 1, at, enemy: 'GER', ...its },
        { id: 91, by: 'UK', to: 'FRA', kind: 'favor', deal: 92, made: g.turn - 10, first: g.turn - 10, last: g.turn + 2 },
      ];
      B.letters = [];
    };
    // Its own attack is still to come: the favor waits, though it is in its last months.
    owes({});
    M.judge(g);
    expect(due()).toBeUndefined();
    expect(B.pledges.find((v) => v.kind === 'favor')!.end).toBeUndefined();
    // Its attack was made: now it asks.
    owes({ end: 'kept', ended: g.turn - 1 });
    M.judge(g);
    expect(due()).toMatchObject({ nat: 'FRA', due: 1 });
    // (What it promised and kept long ago, and the book has forgotten since, is done too.)
    owes({ end: 'kept', ended: g.turn - 1 });
    B.pledges = B.pledges.filter((v) => v.kind === 'favor');
    M.judge(g);
    expect(due()).toMatchObject({ nat: 'FRA', due: 1 });
  });
  it('an ally asked to attack a place it is not at war over says who holds it now', () => {
    const g = war(true, true), by = M.soonest(g, 'FRA');
    const no = (id: number): string => M.answer(g, 'FRA', [{ kind: 'strike', at: id, enemy: fieldCtrl(g, g.regions[id]), by }]).words;
    const held = (ok: (c: string) => boolean): number => g.regions.find((r) => !r.overseas && ok(fieldCtrl(g, r)))!.id;
    const mine = held((c) => c === 'UK'), its = held((c) => c === 'FRA');
    expect(no(mine)).toBe(`No. You hold ${M.at(g, mine)} yourself.`);
    expect(no(its)).toBe(`No. I hold ${M.at(g, its)} already.`);
    const friend = g.regions.find((r) => { const c = fieldCtrl(g, r); return c !== 'UK' && c !== 'FRA' && !!g.nations[c]?.alive && allied(g, 'FRA', c); });
    expect(friend, 'France has an ally besides Britain').toBeDefined();
    expect(no(friend!.id)).toBe(`No. ${M.The(g, fieldCtrl(g, friend!), true)} holds ${M.at(g, friend!.id)} now, and it is my ally.`);
    const other = g.regions.find((r) => { const c = fieldCtrl(g, r); return !!g.nations[c]?.alive && !allied(g, 'FRA', c) && !atWar(g, 'FRA', c) && c !== 'FRA'; })!;
    expect(no(other.id)).toBe(`No. I am not at war with whoever holds ${M.at(g, other.id)}.`);
  });
  it('an ally that breaks its word frees him of what he owed for it, and says so', () => {
    const g = war(true, true), B = M.council(g), at = M.placesFor(g, 'FRA', 'strike')[0];
    const last = (): string => [...g.headlines].reverse().find((h) => h.head === 'France broke its word to you')!.text;
    const its: Pledge = { id: 86, by: 'FRA', to: 'UK', kind: 'strike', deal: 88, made: g.turn - 3, first: g.turn - 1, last: g.turn, at, enemy: 'GER' };
    B.pledges = [{ ...its }, { id: 87, by: 'UK', to: 'FRA', kind: 'favor', deal: 88, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9 }];
    M.judge(g);
    expect(B.pledges.map((v) => v.end)).toEqual(['broken', 'off']);
    expect(last()).toMatch(/^France broke its word to you: it promised an attack on .*\. What you promised it in return falls away\.$/);
    expect(told(g, 'Your deal with France is off')).toBe(0);
    // (Where he owed nothing for it, nothing is said of that.)
    B.pledges = [{ ...its }];
    M.judge(g);
    expect(last()).not.toMatch(/in return/);
  });
  it('the book says when a favor he owes may be called in', () => {
    const g = war(true, true), B = M.council(g), at = M.placesFor(g, 'FRA', 'strike')[0];
    B.pledges = [
      { id: 93, by: 'FRA', to: 'UK', kind: 'strike', deal: 95, made: g.turn, first: g.turn + 1, last: g.turn + 2, at, enemy: 'GER' },
      { id: 94, by: 'UK', to: 'FRA', kind: 'favor', deal: 95, made: g.turn, first: g.turn, last: g.turn + 12 },
    ];
    const row = (): string => promises(g).find((p) => p.mine)!.text;
    expect(row()).toMatch(/^You owe it a favor\. It may call it in once it has done its own part, until [A-Z][a-z]+ 19\d\d\.$/);
    Object.assign(B.pledges[0], { end: 'kept', ended: g.turn });
    expect(row()).toMatch(/^You owe it a favor\. It may call it in until [A-Z][a-z]+ 19\d\d\.$/);
  });
  it('saying yes to a favor that is called in is not yet his word kept: the promise he gives for it is', () => {
    const g = war(true, true), B = M.council(g);
    g.nations.UK.pp = 100;
    B.pledges = [{ id: 96, by: 'UK', to: 'FRA', kind: 'favor', deal: 97, made: g.turn - 5, first: g.turn - 5, last: g.turn + 7 }];
    B.letters = [{ id: 98, nat: 'FRA', turn: g.turn, until: g.turn + 2, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 }];
    // (The two buttons say what each press means before it is made.)
    expect(tableAct(g, 'table:book', true).letters[0].buttons.map((b) => [b.label, b.tip])).toEqual([
      ['AGREE', 'You give your word for it. The favor is paid when you have done it.'], ['TURN DOWN', 'You owe it this. Turning it down breaks your word.']]);
    expect(M.answerLetter(g, 98, true)).toMatch(/^You agree\./);
    // The favor is settled and a promise of money stands in its place; nothing is counted as kept yet.
    expect(B.pledges.map((v) => [v.kind, v.end])).toEqual([['favor', 'kept'], ['goods', undefined]]);
    expect(M.mineTo(g, 'FRA')).toEqual([0, 0]);
    expect(promises(g).filter((p) => p.mine).map((p) => [p.badge, p.tone, p.text])).toEqual([
      ['0 OF 3', 'dim', 'Send 500 in money a month for 3 months.'],
      ['CALLED IN', 'dim', 'A favor you owed it. It asked, and you agreed.'],
    ]);
    // The money sent, month by month: then his word to France is kept, once.
    for (let k = 0; k < 4 && !B.pledges.find((v) => v.kind === 'goods')?.end; k++) month(g);
    expect(B.pledges.find((v) => v.kind === 'goods')?.end).toBe('kept');
    expect(M.mineTo(g, 'FRA')).toEqual([1, 0]);
    // And one he turns down is his word broken, as before, and reads so.
    B.pledges = [{ id: 96, by: 'UK', to: 'FRA', kind: 'favor', deal: 97, made: g.turn - 5, first: g.turn - 5, last: g.turn + 7 }];
    B.letters = [{ id: 99, nat: 'FRA', turn: g.turn, until: g.turn + 2, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 }];
    M.answerLetter(g, 99, false);
    expect(M.mineTo(g, 'FRA')).toEqual([1, 1]);
    expect(promises(g).find((p) => p.mine && p.badge === 'BROKEN')?.text).toBe('A favor you owed it. It asked, and you turned it down.');
  }, 60_000);
  it('a price of two kinds of goods is one phrase', () => {
    const g = war(true, true), oil: PledgeTerm = { kind: 'goods', good: 'oil', amt: 2, months: 3 }, sup: PledgeTerm = { kind: 'goods', good: 'sup', amt: 8, months: 3 };
    expect(M.priceWords(g, [oil])).toBe('you send 2 oil a month');
    expect(M.priceWords(g, [oil, sup])).toBe('you send 2 oil and 8 supplies a month');
    expect(M.priceWords(g, [oil, { kind: 'favor' }, sup])).toBe('you send 2 oil and 8 supplies a month, and you owe me a favor');
    expect(M.priceWords(g, [{ kind: 'favor' }])).toBe('you owe me a favor');
  });
  it('what he owes for a promise that fell away by nobody\'s fault falls away with it, and the letter that calls it in', () => {
    const g = war(true, true), B = M.council(g), at = M.placesFor(g, 'FRA', 'strike')[0];
    const owes = (deal: number, end?: 'off' | 'kept'): void => {
      B.pledges = [
        { id: 80, by: 'FRA', to: 'UK', kind: 'strike', deal, made: g.turn - 2, first: g.turn - 1, last: g.turn + 2, at, enemy: 'GER', ...(end ? { end, ended: g.turn - 1 } : {}) },
        { id: 81, by: 'UK', to: 'FRA', kind: 'favor', deal, made: g.turn - 2, first: g.turn - 2, last: g.turn + 10 },
      ];
      B.letters = [{ id: 82, nat: 'FRA', turn: g.turn, until: g.turn + 2, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [], due: 1 }];
    };
    // France's attack was called off (a friend took the place first): the favor is not owed, and nobody asks for it.
    owes(90, 'off');
    M.judge(g);
    expect(B.pledges.map((v) => v.end)).toEqual(['off', 'off']);
    expect(B.letters?.some((l) => l.id === 82) ?? false).toBe(false);
    expect(told(g, 'Your deal with France is off')).toBe(1);
    expect(M.mineTo(g, 'FRA')).toEqual([0, 0]);
    // An attack France made is another matter: he owes the favor, and the letter stands.
    owes(91, 'kept');
    M.judge(g);
    expect(B.pledges.find((v) => v.id === 81)!.end).toBeUndefined();
    expect(B.letters!.some((l) => l.id === 82)).toBe(true);
    // And so is one it has not made yet.
    owes(92);
    M.judge(g);
    expect(B.pledges.find((v) => v.id === 81)!.end).toBeUndefined();
    expect(told(g, 'Your deal with France is off')).toBe(1);
  });
  it('an attack on a place a friend took first falls away, and he is told who took it', () => {
    // (A pretend Germany read "Your deal with Japan is off: Japan's promise to you fell away" twice in half a year, and
    // never why: Thailand, and then Germany's own ally Italy, had taken the place Japan was to attack.)
    const g = war(true, true), B = M.council(g), at = M.placesFor(g, 'FRA', 'strike')[0], name = 'the Saar';
    expect(g.regions[at].name).toBe('Saar');
    const empty = (x: Game): void => { for (const c of x.regions[at].units) c.dead = true; x.regions[at].units = []; };
    // France's attack, on a place Britain takes first.
    const its = clone(g), I = M.council(its);
    I.pledges = [{ id: 80, by: 'FRA', to: 'UK', kind: 'strike', deal: 90, made: its.turn - 1, first: its.turn, last: its.turn + 2, at, enemy: 'GER' }];
    empty(its); its.regions[at].ctrl = 'UK';
    M.judge(its);
    expect(I.pledges[0]).toMatchObject({ end: 'off', why: `You took ${name} first.` });
    expect(its.headlines[its.headlines.length - 1].text).toBe(`You took ${name} first. France need not attack there any more, and its promise falls away.`);
    expect(M.wordOf(its, 'FRA')).toEqual(M.wordOf(g, 'FRA'));
    // His own attack, on a place France takes first: nothing is held against him, and nothing counts for him.
    const his = clone(g), H = M.council(his);
    H.pledges = [{ id: 80, by: 'UK', to: 'FRA', kind: 'strike', deal: 90, made: his.turn - 1, first: his.turn, last: his.turn + 2, at, enemy: 'GER' }];
    empty(his); his.regions[at].ctrl = 'FRA';
    M.judge(his);
    expect(H.pledges[0]).toMatchObject({ end: 'off', why: `France took ${name} first.` });
    expect(his.headlines[his.headlines.length - 1]).toMatchObject({ head: 'Your promise to France falls away', text: `France took ${name} first. France does not hold your promise of an attack there against you, and it falls away.` });
    expect(M.mineTo(his, 'FRA')).toEqual([0, 0]);
    // (Where he took it himself, that is the attack he promised: his word is kept.)
    const kept = clone(g), K = M.council(kept);
    K.pledges = [{ id: 80, by: 'UK', to: 'FRA', kind: 'strike', deal: 90, made: kept.turn - 1, first: kept.turn, last: kept.turn + 2, at, enemy: 'GER' }];
    empty(kept); kept.regions[at].ctrl = 'UK';
    M.judge(kept);
    expect(K.pledges[0].end).toBe('kept');
  });
  it('money paid ahead for a promise that fell away by nobody\'s fault is sent back, both ways', () => {
    // (The pretend wars of 26 December 2026: Italy sent Germany 1,000 in money a month for an attack on Arkhangelsk, the
    // front moved out of Germany's reach, nobody was blamed, and Germany kept the 3,000. Three times running.)
    const g = war(true, true), at = M.placesFor(g, 'FRA', 'strike')[0];
    const empty = (x: Game): void => { for (const c of x.regions[at].units) c.dead = true; x.regions[at].units = []; };
    const goods = { kind: 'goods' as const, good: 'pp' as const, amt: 5, months: 3, deal: 90, made: g.turn - 2, first: g.turn - 2, last: g.turn + 2 };
    const blow = { kind: 'strike' as const, deal: 90, made: g.turn - 2, first: g.turn, last: g.turn + 2, at, enemy: 'GER' };
    const paid = (sent: number, who = 'FRA'): Game => {
      const x = clone(g);
      M.council(x).pledges = [{ id: 80, by: who, to: 'UK', ...blow }, { id: 81, by: 'UK', to: who, ...goods, sent }];
      x.nations.UK.pp = 100; x.nations.FRA.pp = 100;
      // (Britain takes the place first: France's attack falls away, and nobody is blamed.)
      empty(x); x.regions[at].ctrl = 'UK';
      return x;
    };
    const backOf = (x: Game): Pledge | undefined => x.council!.pledges.find((v) => v.refund);
    const done = (x: Game, sent = 3): Game => { Object.assign(x.council!.pledges[1], { sent, end: 'kept', ended: x.turn - 1 }); return x; };
    // He had paid all three months: France sends three months back, from next month on.
    const all = done(paid(3));
    M.judge(all);
    expect(all.council!.pledges.slice(0, 2).map((v) => [v.end, v.sent ?? 0])).toEqual([['off', 0], ['kept', 3]]);
    expect(backOf(all)).toMatchObject({ by: 'FRA', to: 'UK', kind: 'goods', good: 'pp', amt: 5, months: 3, sent: 0, refund: 1 });
    expect(backOf(all)!.deal).not.toBe(90);
    expect(all.headlines[all.headlines.length - 1]).toMatchObject({ head: 'France sends your money back', text: 'France\'s promise to you fell away, and you had paid for it. France sends you back 500 in money a month for 3 months, from next month on.' });
    expect(M.pledgeWords(all, backOf(all)!)).toBe('Sends back 500 in money a month for 3 months');
    // (The book of promises says so, and a saved war keeps it.)
    expect(promises(all).find((r) => r.id === backOf(all)!.id)).toMatchObject({ head: 'FRANCE', badge: '0 OF 3', text: 'Sends back 500 in money a month for 3 months.' });
    expect(clone(all).council!.pledges.find((v) => v.refund)).toEqual(backOf(all));
    // (Reminded of it, France has no second thoughts to voice: there is no bargain left to weigh it against.)
    expect(M.remind(clone(all), backOf(all)!.id)).toBe('France answers: "You have my word. It is on its way."');
    // Month by month it comes back. France sets each payment aside before it spends on its army, and never weighs it again.
    const was = all.nations.UK.pp, word = M.wordOf(all, 'FRA');
    for (let k = 0; k < 3; k++) {
      all.turn++;
      all.nations.FRA.pp = 100;
      M.reweigh(all, 'FRA');
      expect(backOf(all)!.aside).toBe(5);
      all.nations.FRA.pp = 0;
      M.judge(all);
    }
    expect([all.nations.UK.pp - was, backOf(all)!.end, backOf(all)!.sent]).toEqual([15, 'kept', 3]);
    // (A debt paid is nobody's word kept: France's record with him is what it was, and nothing is said of it.)
    expect(M.wordOf(all, 'FRA')).toEqual(word);
    expect(promises(all).find((r) => r.id === backOf(all)!.id)).toMatchObject({ badge: 'SENT BACK', tone: 'dim' });
    expect(all.council!.pledges.filter((v) => v.refund)).toHaveLength(1);
    // He had paid twice: no third payment goes for an attack that has fallen away, what he still owed falls away with it,
    // and the two months come back.
    const two = paid(2);
    M.judge(two);
    expect(two.council!.pledges.slice(0, 2).map((v) => [v.end, v.sent ?? 0])).toEqual([['off', 0], ['off', 2]]);
    expect(two.nations.UK.pp).toBe(100);
    expect(backOf(two)).toMatchObject({ by: 'FRA', to: 'UK', months: 2, refund: 1 });
    expect(two.headlines.slice(-2).map((h) => h.text)).toEqual(['France\'s promise to you fell away, and what you promised it in return falls away with it.', 'You had paid for that. France sends you back 500 in money a month for 2 months, from next month on.']);
    // He had paid once only: the one payment comes back.
    const one = paid(1);
    M.judge(one);
    expect(backOf(one)).toMatchObject({ by: 'FRA', to: 'UK', months: 1, refund: 1 });
    expect(one.headlines[one.headlines.length - 1].text).toBe('You had paid for that. France sends you back 500 in money next month.');
    expect(M.pledgeWords(one, backOf(one)!)).toBe('Sends back 500 in money for one month');
    // He had paid nothing yet, or his money waited for France's part: nothing went, and nothing comes back.
    const none = paid(0), later = paid(0);
    later.council!.pledges[1].then = 1;
    M.judge(none); M.judge(later);
    expect([backOf(none), backOf(later), none.nations.UK.pp, none.council!.pledges[1].end]).toEqual([undefined, undefined, 100, 'off']);
    // A word France broke sends nothing back: it is blamed, and that is the risk of paying ahead.
    const broken = done(paid(3));
    Object.assign(broken.council!.pledges[0], { end: 'broken', ended: broken.turn });
    M.judge(broken);
    expect(backOf(broken)).toBeUndefined();
    // Nor does a France that has fallen, nor one no road and no sea lane reaches.
    const fallen = done(paid(3));
    fallen.nations.FRA.alive = false;
    M.judge(fallen);
    expect(backOf(fallen)).toBeUndefined();
    const shut = done(paid(3)), real = Trade.tradeRoute;
    const spy = vi.spyOn(Trade, 'tradeRoute').mockImplementation((h, a, b, ctx) => (a === 'FRA' && b === 'UK' ? { way: 'none', seas: [], lost: 0, keeps: 0 } : real(h, a, b, ctx)));
    try { M.judge(shut); } finally { spy.mockRestore(); }
    expect(shut.council!.pledges[0].end).toBe('off');
    expect(backOf(shut)).toBeUndefined();

    // The other way round: France paid him ahead for an attack, and France took the place first. He owes the money back.
    const his = clone(g);
    M.council(his).pledges = [{ id: 80, by: 'FRA', to: 'UK', ...goods, sent: 2, months: 2, end: 'kept', ended: his.turn - 1 }, { id: 81, by: 'UK', to: 'FRA', ...blow }];
    his.nations.UK.pp = 100;
    empty(his); his.regions[at].ctrl = 'FRA';
    M.judge(his);
    const owed = backOf(his)!;
    expect(owed).toMatchObject({ by: 'UK', to: 'FRA', kind: 'goods', good: 'pp', amt: 5, months: 2, sent: 0, refund: 1 });
    expect(his.headlines[his.headlines.length - 1]).toMatchObject({ head: 'You owe France its money back', kind: 'event', text: 'Your promise to France fell away, and it had paid you for it. You send back 500 in money a month for 2 months, from next month on. Keep it, and your word is broken.' });
    his.turn++;
    const row = promises(his).find((r) => r.id === owed.id)!;
    expect(row).toMatchObject({ head: 'YOU TO FRANCE', badge: '0 OF 2', text: 'Send back 500 in money a month for 2 months.' });
    expect(row.buttons.find((b) => b.act === `table:stop:${owed.id}`)).toMatchObject({ label: 'Stop the money', tip: 'It paid you this for a promise that fell away: keeping it breaks your word.' });
    // (His to-do list warns him before the month ends when his treasury is short of it.)
    his.nations.UK.pp = 3;
    expect(tableRow(his)).toEqual({ k: 'page:table:book', t: 'YOU CANNOT PAY FRANCE THIS MONTH', tip: 'You owe it back 500 in money a month, and your treasury holds 300. Nothing goes if it is still short when the month ends. Miss it twice and your word is broken.' });
    his.nations.UK.pp = 100;
    expect(tableRow(his)).toBeNull();
    // Kept back, it is his broken word.
    const keeps = clone(his);
    expect(M.stopGoods(keeps, owed.id)).toBeNull();
    expect([keeps.council!.pledges.find((v) => v.refund)!.end, M.mineTo(keeps, 'FRA')]).toEqual(['broken', [0, 1]]);
    // Sent back, it earns him nothing: a debt paid is not a word kept.
    const fra = his.nations.FRA.pp;
    M.judge(his); his.turn++; M.judge(his);
    expect([owed.end, owed.sent, his.nations.FRA.pp - fra, M.mineTo(his, 'FRA')]).toEqual(['kept', 2, 10, [0, 0]]);
    expect(his.council!.pledges.filter((v) => v.refund)).toHaveLength(1);
    // (France still paying as his promise falls away: its promise falls away too, and what it sent goes back, this month's
    // payment with it, which had gone before his promise was judged.)
    const mid = clone(g);
    M.council(mid).pledges = [{ id: 80, by: 'FRA', to: 'UK', ...goods, sent: 1 }, { id: 81, by: 'UK', to: 'FRA', ...blow }];
    mid.nations.UK.pp = 100; mid.nations.FRA.pp = 100;
    empty(mid); mid.regions[at].ctrl = 'FRA';
    M.judge(mid);
    expect(mid.council!.pledges.slice(0, 2).map((v) => [v.end, v.sent])).toEqual([['off', 2], ['off', undefined]]);
    expect(backOf(mid)).toMatchObject({ by: 'UK', to: 'FRA', months: 2, refund: 1 });
    expect(mid.headlines.slice(-2).map((h) => h.text)).toEqual(['Your promise to France fell away, and what it promised you in return falls away with it.', 'France had paid you for that. You send back 500 in money a month for 2 months, from next month on. Keep it, and your word is broken.']);
  });
});

describe('War meetings: a promise can be called to mind', () => {
  it('once each: the ally says how it stands, and thinks twice before it goes back on it', () => {
    const g = war(true, true);
    M.shake(g, 'FRA', [yes(g)], []);
    const v = openPledges(g, 'FRA')[0];
    expect(M.remind(g, v.id).length).toBeGreaterThan(10);
    expect(v.nudge).toBe(1);
    expect(clone(g).council!.pledges.find((x) => x.id === v.id)!.nudge).toBe(1);
  });
});

// (Whole wars played with it, 25 December 2026: while an alliance is losing, no ally's staff would attack anything, and four
// meetings of five ended with nothing. So a meeting can also be about a place to hold together.)
describe('War meetings: a place to hold', () => {
  const pressed = (): Game => {
    const g = war(true);
    // The German army comes up before Alsace and Lorraine, and is stronger there than what France has in them.
    const at = g.regions[M.placesFor(g, 'FRA', 'hold', 1)[0]], from = at.nb.map((j) => g.regions[j]).find((r) => fieldCtrl(g, r) === 'GER')!;
    for (const c of g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort' && x.reg !== from.id).slice(0, 12)) { const r = g.regions[c.reg]; r.units = r.units.filter((u) => u !== c); c.reg = from.id; from.units.push(c); }
    return g;
  };
  it('an ally that would attack nothing puts the place it could lose on the map', () => {
    const g = pressed(), T1 = M.threatsTo(g, 'FRA');
    expect(T1.length).toBeGreaterThan(0);
    for (const x of T1) { expect(g.regions[x.at].ctrl).toBe('FRA'); expect(x.enemy).toBe('GER'); expect(x.ratio).toBeGreaterThan(1); }
    expect(M.wouldStrike(g, 'FRA')).toEqual([]);
    expect(T.openMeeting(g, ['FRA'])).toBeNull();
    const plan = T.meetingNow(g)!.plans.find((p) => p.by === 'FRA')!;
    expect(plan).toMatchObject({ hold: 1, at: T1[0].at, enemy: 'GER' });
    expect(T.stanceOn(g, 'FRA', plan)).toBeGreaterThan(0);
  });
  it('a town of its own the enemy has closed in on is no place to ask it to hold, and it says why', () => {
    // (A pretend Australia's table offered Smolensk first, and the Soviet Union answered "No. The enemy holds Smolensk."
    // with its own flag over the town.)
    const g = war(true), first = M.placesFor(g, 'FRA', 'hold', 1)[0], r = g.regions[first], foe = g.corps.find((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort')!;
    expect(M.answer(g, 'FRA', [{ kind: 'hold', at: first, n: 1 }]).words).not.toMatch(/closed in|The enemy holds/);
    g.flags.sieges = 1;
    const was = g.regions[foe.reg]; was.units = was.units.filter((u) => u !== foe); foe.reg = first; r.units.push(foe);
    expect([r.ctrl, fieldCtrl(g, r)]).toEqual(['FRA', 'GER']);
    expect(M.placesFor(g, 'FRA', 'hold', 99)).not.toContain(first);
    expect(M.answer(g, 'FRA', [{ kind: 'hold', at: first, n: 1 }]).words).toBe(`No. The enemy has closed in on ${placeName(r.name)}. No more troops can get in.`);
    // (Ground the enemy has taken reads as before.)
    r.ctrl = 'GER'; r.units = r.units.filter((u) => u.nat === 'GER');
    expect(M.answer(g, 'FRA', [{ kind: 'hold', at: first, n: 1 }]).words).toBe(`No. The enemy holds ${placeName(r.name)}.`);
  });
  it('it stands there with him, he brings troops, and both are held to it', () => {
    const g = pressed();
    expect(T.openMeeting(g, ['FRA'])).toBeNull();
    const m = T.meetingNow(g)!, k = m.plans.findIndex((p) => p.by === 'FRA');
    expect(T.settle(g, k)).toBeNull();
    expect(T.jobsFor(g, 'FRA').map((j) => j.job)).toEqual(['main', 'pin', 'none']);
    expect(T.giveJob(g, 'FRA', 'main')).toBeNull();
    expect(T.giveJob(g, 'UK', 'help')).toBeNull();
    const n = M.canBring(g, m.plans[k].at);
    expect(n).toBeGreaterThan(0);
    expect(T.partOfMine(g)).toMatchObject({ kind: 'lend', at: m.plans[k].at });
    for (const x of T.standsAt(g, 'FRA')!.price ?? []) T.addOffer(g, 'FRA', x);
    expect(T.standsAt(g, 'FRA')!.yes).toBe(true);
    // (A friend's place is held with that friend or not at all.)
    expect(T.whyNoHands(g)).toBeNull();
    expect(T.giveJob(g, 'FRA', 'none')).toBeNull();
    expect(T.toHandshake(g)).not.toBeNull();
    expect(T.giveJob(g, 'FRA', 'main')).toBeNull();
    for (const x of T.standsAt(g, 'FRA')!.price ?? []) T.addOffer(g, 'FRA', x);
    expect(T.toHandshake(g)).toBeNull();
    expect(T.shakeAll(g)).toEqual(['FRA']);
    expect(openPledges(g, 'FRA')[0]).toMatchObject({ kind: 'hold', at: m.plans[k].at });
    const mine = openPledges(g, 'UK').find((v) => v.kind === 'lend')!;
    // He never sends them: France waits, says so, and holds it against him.
    for (let i = 0; i < 6 && !g.council!.pledges.find((x) => x.id === mine.id)?.end; i++) month(g);
    const end = g.council!.pledges.find((x) => x.id === mine.id)!;
    if (fieldCtrl(g, g.regions[mine.at!]) === 'FRA') { expect(end.end).toBe('broken'); expect(told(g, 'You broke your word to France')).toBe(1); } else expect(['off', 'kept']).toContain(end.end);
  }, 60_000);
  it('an ally that marches off from the place it promised to keep has not kept its word', () => {
    const g = pressed(), B = M.council(g), at = M.threatsTo(g, 'FRA')[0].at;
    B.pledges.push({ id: B.next++, by: 'FRA', to: 'UK', kind: 'hold', deal: B.next++, made: g.turn, first: g.turn, last: g.turn + 2, at, n: 2, met: 1 });
    const v = B.pledges.at(-1)!, r = g.regions[at], off = g.regions[g.nations.FRA.capital!];
    for (const c of r.units.filter((u) => u.nat === 'FRA' && u.kind !== 'fort')) { r.units = r.units.filter((u) => u !== c); c.reg = off.id; off.units.push(c); }
    g.turn++; M.judge(g);
    expect(told(g, `France is leaving ${placeName(r.name)}`)).toBe(1);
    g.turn++; M.judge(g);
    expect(v.end).toBe('broken');
    expect(v.why).toMatch(/^It keeps none there, not 2\.$/);
  });
  it('troops he does send keep his word', () => {
    const g = pressed(), B = M.council(g), at = M.threatsTo(g, 'FRA')[0].at;
    B.pledges.push({ id: B.next++, by: 'UK', to: 'FRA', kind: 'lend', deal: B.next++, made: g.turn, first: g.turn + 1, last: g.turn + 1, at, n: 1 });
    const c = g.corps.find((x) => x.nat === 'UK' && !x.dead && x.kind !== 'fort')!, r = g.regions[c.reg];
    r.units = r.units.filter((u) => u !== c); c.reg = at; g.regions[at].units.push(c);
    month(g);
    expect(B.pledges.at(-1)!.met ?? 0).toBe(1);
    if (!B.pledges.at(-1)!.end) month(g);
    expect(M.mineTo(g, 'FRA')[1]).toBe(0);
  }, 60_000);
  it('corps he joins into bigger ones still count, and his pages can read what he owes where', () => {
    const g = pressed(), B = M.council(g), at = M.threatsTo(g, 'FRA')[0].at, r = g.regions[at];
    const four = g.corps.filter((x) => x.nat === 'UK' && !x.dead && x.kind !== 'fort').slice(0, 4);
    expect(four.length).toBe(4);
    for (const c of four) { const from = g.regions[c.reg]; if (from) from.units = from.units.filter((u) => u !== c); c.reg = at; c.divs = 1; r.units.push(c); }
    const join = (into: Corps, gone: Corps): void => { into.divs += gone.divs; gone.dead = true; r.units = r.units.filter((u) => u !== gone); };
    const v: Pledge = { id: B.next++, by: 'UK', to: 'FRA', kind: 'hold', deal: B.next++, made: g.turn, first: g.turn, last: g.turn + 3, at, n: 4, size: 300 };
    B.pledges.push(v);
    expect(troopsOwed(g).get(at)).toEqual({ at, n: 4, to: ['FRA'], first: v.first, last: v.last, met: false });
    M.judge(g);
    expect(v).toMatchObject({ met: 1, base: 4 });
    // Four small corps become one: the same men stand there, and that is his word.
    join(four[0], four[1]); join(four[0], four[2]); join(four[0], four[3]);
    expect(M.standing(g, v)).toBe(4);
    expect(troopsOwed(g).get(at)!.met).toBe(true);
    // One division of the four is not.
    four[0].divs = 1;
    expect(M.standing(g, v)).toBe(1);
    four[0].divs = 4; g.turn = v.last; M.judge(g);
    expect(v.end).toBe('kept');
    expect(troopsOwed(g).size).toBe(0);
    // Troops brought to a friend's side are free to march once they have stood there at a month's end.
    const w: Pledge = { id: B.next++, by: 'UK', to: 'FRA', kind: 'lend', deal: B.next++, made: g.turn, first: g.turn + 1, last: g.turn + 2, at, n: 2, size: 200 };
    B.pledges.push(w);
    expect(troopsOwed(g).get(at)).toMatchObject({ n: 2, met: false });
    // (Two corps' worth of divisions in one, by the size his corps had at the handshake.)
    M.judge(g);
    expect(w).toMatchObject({ met: 1, base: 4 });
    expect(troopsOwed(g).size).toBe(0);
    // An ally's corps are counted as before: it joins none.
    const x: Pledge = { ...w, id: B.next++, by: 'FRA', to: 'UK' };
    expect(M.standing(g, { ...x, size: undefined })).toBe(r.units.filter((u) => u.nat === 'FRA' && u.kind !== 'fort').length);
  });
  it('the handshake writes down how big his corps are, for his own promises alone', () => {
    const g = pressed(), at = M.threatsTo(g, 'FRA')[0].at;
    const deal = M.shake(g, 'FRA', [], [{ kind: 'lend', at, n: 1 }]);
    expect(deal).not.toBeNull();
    const own = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort');
    expect(openPledges(g, 'UK').at(-1)!.size).toBe(Math.max(100, Math.round((own.reduce((s, c) => s + c.divs, 0) * 100) / own.length)));
    expect(openPledges(g, 'FRA').every((v) => v.size === undefined)).toBe(true);
  });
  it('an attack of his that comes too soon does not count, and he is told so once', () => {
    const g = pressed(), B = M.council(g), at = M.placesFor(g, 'FRA', 'strike')[0], r = g.regions[at], enemy = fieldCtrl(g, r);
    const v: Pledge = { id: B.next++, by: 'UK', to: 'FRA', kind: 'strike', deal: B.next++, made: g.turn, first: g.turn + 3, last: g.turn + 5, at, enemy };
    B.pledges.push(v);
    expect(attacksOwed(g).get(at)).toEqual({ at, to: ['FRA'], from: g.turn + 2, first: v.first, last: v.last });
    const strikeNow = (): void => { g.reports.push({ ...(g.reports.at(-1) ?? {}), turn: g.turn, attNat: 'UK', defNat: enemy, region: at } as Game['reports'][number]); };
    for (let k = 0; k < 2; k++) { strikeNow(); M.judge(g); expect(v.end).toBeUndefined(); expect(told(g, 'France still waits for your attack')).toBe(1); g.turn++; }
    // The month before the one named counts, as it does for an ally.
    expect(g.turn).toBe(attacksOwed(g).get(at)!.from);
    strikeNow(); M.judge(g);
    expect(v.end).toBe('kept');
    expect(attacksOwed(g).size).toBe(0);
    // Two friends who wait for the same place: the month that serves both.
    B.pledges.push({ ...v, id: B.next++, end: undefined, first: g.turn + 2, last: g.turn + 4, made: g.turn }, { ...v, id: B.next++, end: undefined, to: 'BEL', first: g.turn + 4, last: g.turn + 6, made: g.turn });
    expect(attacksOwed(g).get(at)).toEqual({ at, to: ['FRA', 'BEL'], from: g.turn + 3, first: g.turn + 4, last: g.turn + 4 });
    M.setMeeting(g, false);
    expect(attacksOwed(g).size + troopsOwed(g).size).toBe(0);
  });
  it('he can put a place of either side on the map: the enemy\'s to take it, their own to hold it, and no quiet one', () => {
    const g = pressed();
    T.openMeeting(g, ['FRA']);
    const hold = M.threatsTo(g, 'FRA').at(-1)!.at;
    expect(T.putPlan(g, hold)).toBeNull();
    expect(T.meetingNow(g)!.plans[T.meetingNow(g)!.on]).toMatchObject({ at: hold, hold: 1 });
    expect(T.putPlan(g, g.nations.UK.capital!)).toMatch(/^No enemy stands beside /);
    const foe = g.regions.find((r) => fieldCtrl(g, r) === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'FRA'))!.id;
    expect(T.putPlan(g, foe)).toBeNull();
    expect(T.meetingNow(g)!.plans[T.meetingNow(g)!.on].hold).toBeUndefined();
    for (const p of T.meetingNow(g)!.plans) expect(T.argumentsFor(g, 'FRA', p).length).toBeGreaterThan(1);
  });
});

describe('War meetings: the table as the 3D game draws it', () => {
  const press = (g: Game, act: string): TableView => tableAct(g, act, true);
  const buttons = (v: TableView): TableButton[] => [...v.steps, v.leave, ...v.when, ...v.sweet, ...v.pay, ...(v.main ? [v.main] : []), ...v.side, ...v.allies, ...v.asks, ...v.where, ...v.much, ...v.columns.flatMap((c) => c.jobs), ...v.trust.flatMap((t) => t.chips), ...v.letters.flatMap((l) => l.buttons), ...v.promises.flatMap((x) => x.buttons)];
  /** Every word on it, for a look at what a player reads. */
  const words = (v: TableView): string => JSON.stringify(v, (k, x) => (k === 'act' || k === 'nat' || k === 'id' || k === 'foe' ? undefined : x));
  const sound = (v: TableView): void => {
    expect(words(v)).not.toMatch(/undefined|NaN|null null|\[object|[a-z.]  \w/);
    for (const b of buttons(v)) expect(b.act, b.label).toMatch(/^table:/);
    expect(words(v)).not.toMatch(/[\u2013\u2014]/);
  };

  it('off, no press opens it, and nothing is written', () => {
    const g = war(false);
    for (const a of ['table:meet', 'table:word', 'table:book', 'table:agree', 'table:shake']) expect(press(g, a).open).toBe('');
    expect(tableRow(g)).toBeNull();
    expect(g.council).toBeUndefined();
  });

  it('says before the call when nobody has a place to put on the map', () => {
    // (No ships for a landing, nobody with the strength to attack, and no strong German army before a line of theirs.)
    const g = war(); g.nations.UK.sealift = 0;
    for (const c of g.corps) if (c.nat !== 'GER' && c.kind !== 'fort') c.str = c.org = 0.05;
    for (const r of g.regions) if (r.ctrl === 'GER' && r.nb.some((j) => ['FRA', 'UK'].includes(g.regions[j].ctrl))) for (const u of r.units) if (u.nat === 'GER') u.str = 0.3;
    expect(T.plansWith(g, T.guests(g))).toEqual([]);
    const pc = g.nations.UK.pc = 30, v = press(g, 'table:meet');
    sound(v);
    expect(v.main!.ok).toBe(false);
    expect(v.foot).toMatch(/^Nobody at this table sees an attack worth making this month/);
    expect(T.openMeeting(g)).toBe(T.NO_PLAN);
    expect(g.nations.UK.pc).toBe(pc);
    expect(g.council?.met).toBeUndefined();
  });

  it('a meeting from the first word to the handshake, and the promises in the book', () => {
    const g = war(true, true);
    let v = press(g, 'table:meet');
    expect(v.open).toBe('call');
    expect(v.main!.ok).toBe(true);
    sound(v);
    // (Who comes, and what each could do for him now. Another may be asked in its place, and at least one stays.)
    expect(v.cards.map((c) => c.nat)).toContain('FRA');
    for (const c of v.cards) expect(c.wants).toMatch(/^It /);
    for (const b of v.allies) sound(press(g, b.act));
    for (const c of press(g, 'table:meet').cards.map((x) => x.nat)) press(g, `table:seat:${c}`);
    v = press(g, 'table:meet');
    expect(v.cards.length).toBeGreaterThan(0);
    if (!v.cards.some((c) => c.nat === 'FRA')) press(g, 'table:seat:FRA');
    const pc = g.nations.UK.pc;
    v = press(g, 'table:call');
    expect(g.nations.UK.pc).toBe(pc - M.MEETING.meeting.pc);
    expect(v.open).toBe('meeting');
    // (Left and come back to: the same meeting, and nothing is paid twice.)
    expect(press(g, 'table:leave').open).toBe('');
    expect(tableRow(g)).toMatchObject({ k: 'page:table:meet' });
    v = press(g, 'table:meet');
    expect(g.nations.UK.pc).toBe(pc - M.MEETING.meeting.pc);
    expect(v.open).toBe('meeting');
    expect(v.step).toBe(1);
    expect(v.cards.map((c) => c.nat)).toContain('FRA');
    expect(v.plans.length).toBeGreaterThan(0);
    sound(v);
    // (The argument with the most weight is pressed on France; it may be pressed twice.)
    for (let k = 0; k < 3; k++) { const c = v.cases[0]; if (c) v = press(g, c.act); sound(v); }
    expect(v.cases).toEqual([]);
    const his = v.plans.findIndex((p) => p.nat === 'FRA');
    v = press(g, `table:settle:${Math.max(0, his)}`);
    expect(v.step).toBe(2);
    expect(v.columns[0].me).toBe(true);
    sound(v);
    if (!v.main!.ok) v = press(g, 'table:price:FRA');
    sound(v);
    expect(v.main!.ok).toBe(true);
    v = press(g, 'table:hand');
    expect(v.step).toBe(3);
    expect(v.trust.length).toBeGreaterThan(0);
    sound(v);
    v = press(g, 'table:shake');
    expect(v.open).toBe('book');
    expect(v.promises.some((x) => !x.mine)).toBe(true);
    sound(v);
    expect(g.council!.meet).toBeUndefined();
    // Half a year goes by before the next one.
    expect(press(g, 'table:meet').foot).toMatch(/^You met in November\. Your allies come again in May/);
  }, 60_000);

  it('a message: every ask of every ally can be written, answered and agreed without a word out of place', () => {
    const g = war(true, true);
    let v = press(g, 'table:word:FRA');
    expect(v.open).toBe('word');
    for (const ask of ['strike', 'hold', 'busy', 'lend', 'goods']) {
      v = press(g, `table:ask:${ask}`); sound(v);
      for (const b of [...v.where, ...v.when, ...v.much]) if (b.ok) sound(press(g, b.act));
      v = press(g, 'table:more'); sound(v);
      if (v.sweet.length) sound(press(g, v.sweet[0].act));
      press(g, 'table:more');
    }
    v = press(g, 'table:ask:strike');
    const n = openPledges(g, 'FRA').length;
    if (v.main) { v = press(g, 'table:agree'); expect(v.open).toBe('book'); expect(openPledges(g, 'FRA').length).toBe(n + 1); }
  }, 60_000);

  it('a letter stands on the to-do list, is answered in the book, and a wrong press breaks nothing', () => {
    const g = war(true, true), B = M.council(g);
    B.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    expect(tableRow(g)).toMatchObject({ k: 'page:table:book', t: 'FRANCE WRITES TO YOU' });
    const v = press(g, 'table:book');
    expect(v.letters.length).toBe(1);
    sound(v);
    for (const a of ['table', 'table:', 'table:ask:war', 'table:at:-5', 'table:lay', 'table:letter:9:1', 'table:with:XX:1', 'table:settle:9', 'table:job:FRA:main', 'table:add:FRA', 'table:stop:9', 'table:give:9', 'table:remind:9', 'table:by:x']) expect(() => press(g, a), a).not.toThrow();
    press(g, 'table:book');
    expect(press(g, 'table:letter:70:0').letters).toEqual([]);
    expect(tableRow(g)).toBeNull();
  });

  it('a row of the war table fits the to-do list\'s width, and names a country with its article', () => {
    // (A pretend Britain, 26 December 2026: "YOU CANNOT PAY SOVIET UNION THIS MONTH". The list's rows are 34 letters wide.)
    // The tests' war is Europe's, so France borrows the long names.
    const g = war(true, true), B = M.council(g), wide = (t: string): string => { expect(t.length, t).toBeLessThanOrEqual(34); return t; };
    const called = (name: string): Game => { const h = clone(g); h.nations.FRA.name = name; return h; };
    g.council!.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    expect(['France', 'Soviet Union', 'United States', 'Netherlands', 'Dominican Republic'].map((n) => wide(tableRow(called(n))!.t))).toEqual(['FRANCE WRITES TO YOU', 'THE SOVIET UNION WRITES TO YOU', 'THE UNITED STATES WRITES TO YOU', 'THE NETHERLANDS WRITES TO YOU', 'DOMINICAN REPUBLIC WRITES TO YOU']);
    g.council!.letters[0].call = g.turn;
    expect(['France', 'United States', 'Dominican Republic'].map((n) => wide(tableRow(called(n))!.t))).toEqual(['FRANCE CALLS ON YOU', 'THE UNITED STATES CALLS ON YOU', 'DOMINICAN REPUBLIC CALLS ON YOU']);
    delete g.council!.letters;
    // (Money: the month is left out before the article is, and the article before the name.)
    B.pledges.push({ id: 95, deal: 96, by: 'UK', to: 'FRA', kind: 'goods', good: 'pp', amt: 5, months: 3, sent: 0, made: g.turn, first: g.turn, last: g.turn + 4 });
    g.nations.UK.pp = 3;
    expect(['France', 'Slovakia', 'Australia', 'Soviet Union', 'United States', 'Dominican Republic'].map((n) => wide(tableRow(called(n))!.t))).toEqual(['YOU CANNOT PAY FRANCE THIS MONTH', 'YOU CANNOT PAY SLOVAKIA THIS MONTH', 'YOU CANNOT PAY AUSTRALIA', 'YOU CANNOT PAY THE SOVIET UNION', 'YOU CANNOT PAY THE UNITED STATES', 'YOU CANNOT PAY DOMINICAN REPUBLIC']);
    expect(quietRowSigns([tableRow(called('Soviet Union'))!], [], (w) => w === 'soviet' || w === 'union').map((x) => x.why)).toEqual(['You cannot pay the Soviet Union.']);
    g.nations.UK.pp = 50;
    // (Ground he promised and holds: where the place does not fit beside the ally the row says "ground", and its tip names the place.)
    const kent = id(g, 'Kent'), isles = g.regions.find((r) => placeName(r.name) === 'the Falkland Islands')!.id, by = M.monthName(g.turn + 2);
    expect([g.regions[kent].ctrl, g.regions[isles].ctrl]).toEqual(['UK', 'UK']);
    const owed = (at: number, name: string): { t: string; tip: string } => { const h = called(name); h.council!.pledges.push({ id: 91, deal: 92, by: 'UK', to: 'FRA', kind: 'ground', at, made: h.turn, first: h.turn, last: h.turn + 2 }); const row = tableRow(h)!; wide(row.t); return { t: row.t, tip: row.tip }; };
    expect(owed(kent, 'France')).toEqual({ t: 'YOU OWE FRANCE KENT', tip: `You promised it. Hand it over by ${by}, or your word is broken.` });
    expect(owed(kent, 'Soviet Union')).toEqual({ t: 'YOU OWE THE SOVIET UNION KENT', tip: `You promised it. Hand it over by ${by}, or your word is broken.` });
    expect(owed(isles, 'France')).toEqual({ t: 'YOU OWE FRANCE GROUND', tip: `You promised it the Falkland Islands. Hand it over by ${by}, or your word is broken.` });
    expect(owed(isles, 'Soviet Union')).toEqual({ t: 'YOU OWE THE SOVIET UNION GROUND', tip: `You promised it the Falkland Islands. Hand it over by ${by}, or your word is broken.` });
    expect(owed(isles, 'Dominican Republic').t).toBe('YOU OWE DOMINICAN REPUBLIC GROUND');
  });

  it('money he promised an ally and cannot pay this month stands on the to-do list before the month ends', () => {
    // (Until now the first he heard of it was the news a month on: "Nothing went to France this month: the treasury did
    // not have it. Miss it twice and your word is broken.")
    const g = war(true, true), B = M.council(g), name = (w: string): boolean => w === 'france';
    const base = { by: 'UK', kind: 'goods' as const, good: 'pp' as const, months: 3, sent: 0, made: g.turn, first: g.turn, last: g.turn + 4 };
    B.pledges.push({ ...base, id: 95, deal: 96, to: 'FRA', amt: 5 });
    g.nations.UK.pp = 5;
    expect(tableRow(g)).toBeNull();
    g.nations.UK.pp = 3;
    const row = tableRow(g)!;
    expect(row).toEqual({ k: 'page:table:book', t: 'YOU CANNOT PAY FRANCE THIS MONTH', tip: 'You promised it 500 in money a month, and your treasury holds 300. Nothing goes if it is still short when the month ends. Miss it twice and your word is broken.' });
    // (A run of quiet months stops for it, the month it comes.)
    expect(quietRowSigns([row], [], name).map((x) => `${x.key}: ${x.why}`)).toEqual(['offer: You cannot pay France this month.']);
    expect(quietRowSigns([row], [quietRowMark(row)], name)).toEqual([]);
    // (As the month closes it is as the row said, and the row says what a second month costs.)
    const closed = clone(g);
    M.judge(closed);
    expect(closed.headlines.map((h) => h.text)).toContain('Nothing went to France this month: the treasury did not have it. Miss it twice and your word is broken.');
    const missed = clone(g);
    missed.council!.pledges.find((x) => x.id === 95)!.late = 1;
    expect(tableRow(missed)!.tip).toBe('You promised it 500 in money a month, and your treasury holds 300. Nothing goes if it is still short when the month ends. You missed a month already: a second breaks your word.');
    // (Then the row is amber, and the list draws it above its plain rows; before a first miss it is plain.)
    expect([tableRow(missed)!.tone, tableRow(g)!.tone]).toEqual([1, undefined]);
    // (His promises are paid in the order he gave them: the one that goes short is named, with what the others leave it.)
    B.pledges.push({ ...base, id: 97, deal: 98, to: 'CAN', amt: 2 });
    g.nations.UK.pp = 6;
    expect(tableRow(g)).toEqual({ k: 'page:table:book', t: 'YOU CANNOT PAY CANADA THIS MONTH', tip: 'You promised it 200 in money a month, and your treasury holds 100 after your other promises. Nothing goes if it is still short when the month ends. Miss it twice and your word is broken.' });
    g.nations.UK.pp = 7;
    expect(tableRow(g)).toBeNull();
    g.nations.UK.pp = 6;
    // (Money that waits for the ally's part takes nothing this month, nor money no road or sea lane can carry.)
    const waits = clone(g);
    waits.council!.pledges.find((x) => x.id === 97)!.then = 1;
    expect(tableRow(waits)).toBeNull();
    const shut = clone(g), real = Trade.tradeRoute;
    const spy = vi.spyOn(Trade, 'tradeRoute').mockImplementation((h, a, b, ctx) => (a === 'UK' && b === 'CAN' ? { way: 'none', seas: [], lost: 0, keeps: 0 } : real(h, a, b, ctx)));
    try { expect(tableRow(shut)).toBeNull(); } finally { spy.mockRestore(); }
    // (A letter comes before it on the list, and with the war meetings off there is no row.)
    const letter = clone(g);
    letter.council!.letters = [{ id: 70, nat: 'FRA', turn: letter.turn, until: letter.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(letter)] }];
    expect(tableRow(letter)!.t).toBe('FRANCE WRITES TO YOU');
    // (A pretend Germany, 26 December 2026: Romania's letter lay on its table in the month its treasury was short for
    // Italy, the list said "ROMANIA WRITES TO YOU" and nothing of the money, and the month closed on "Nothing went to
    // Italy this month".) The list carries both: the letter, and under it the money. Alone, the money is said once.
    expect(tableRows(letter).map((r) => r.t)).toEqual(['FRANCE WRITES TO YOU', 'YOU CANNOT PAY CANADA THIS MONTH']);
    expect(tableRows(letter)[1]).toEqual(tableRow(g));
    expect(tableRows(g)).toEqual([tableRow(g)]);
    // (So does a run of quiet months: each line stops it the month it comes, and neither a second time.)
    expect(quietRowSigns(tableRows(letter), [], (w) => w === 'france' || w === 'canada').map((x) => x.why)).toEqual(['France writes to you.', 'You cannot pay Canada this month.']);
    expect(quietRowSigns(tableRows(letter), tableRows(letter).map(quietRowMark), name)).toEqual([]);
    // (With the money there the letter stands alone, and with nothing to say the list has no row of the table's.)
    letter.nations.UK.pp = 7;
    expect(tableRows(letter).map((r) => r.t)).toEqual(['FRANCE WRITES TO YOU']);
    g.nations.UK.pp = 7;
    expect(tableRows(g)).toEqual([]);
    g.nations.UK.pp = 6;
    const off = clone(g);
    off.flags.warmeeting = 0;
    expect(tableRow(off)).toBeNull();
    expect(tableRows(off)).toEqual([]);
  });

  it('what is said at the table reads as the news does, with a country\'s article', () => {
    // (A pretend America that gave Moscow its word read "Soviet Union counts on you.")
    const g = war(true, true);
    expect(tableView(g, 'You give your word. Soviet Union counts on you.').note).toBe('You give your word. The Soviet Union counts on you.');
    expect(tableView(g, 'You turn the United States down. It bears no grudge.').note).toBe('You turn the United States down. It bears no grudge.');
    expect(tableView(g, 'You shake hands with France.').note).toBe('You shake hands with France.');
  });
  it('a run of quiet months stops for a letter and for a broken word, once each, and for nothing else of the table', () => {
    const g = war(true, true), B = M.council(g), name = (w: string): boolean => w === 'france', from = g.headlines.length;
    const signs = (had: ReturnType<typeof tableRow>): string[] => { const now = tableRow(g); return now ? quietRowSigns([now], had ? [quietRowMark(had)] : [], name).map((x) => `${x.key}: ${x.why}`) : []; };
    B.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    expect(signs(null)).toEqual(['offer: France writes to you.']);
    expect(signs(tableRow(g))).toEqual([]);
    M.answerLetter(g, 70, false);
    // A meeting he left ends with the month he hands over.
    press(g, 'table:meet'); press(g, 'table:call'); press(g, 'table:leave');
    expect(tableRow(g)).toMatchObject({ k: 'page:table:meet' });
    expect(signs(null)).toEqual([]);
    expect(brokenWords(g, from)).toEqual([]);
    // The attack he promised France and never makes.
    B.pledges.push({ id: B.next++, by: 'UK', to: 'FRA', kind: 'strike', deal: B.next++, made: g.turn, first: g.turn, last: g.turn, enemy: 'GER', at: id(g, 'Schleswig-Holstein') });
    month(g);
    expect(brokenWords(g, from)).toHaveLength(1);
    expect(brokenWords(g, from)[0]).toMatch(/^France waited for your attack on Schleswig-Holstein/);
    expect(brokenWords(g, g.headlines.length)).toEqual([]);
  }, 60_000);

  it('out of his month the table is closed', () => {
    const g = war(true, true);
    press(g, 'table:word');
    expect(tableAct(g, 'table:word', false).open).toBe('');
  });
});

describe('War meetings: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
  const TC = (globalThis as unknown as { TC: { start(o: object): void; act(a: string): { ok: boolean; note: string }; view(): { warmeeting?: boolean; pages?: { id: string }[] }; warTable(a: string): TableView } }).TC;

  it('the act switches it, the view says so, and DIPLOMACY has its doors', () => {
    TC.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(TC.view().warmeeting).toBe(false);
    expect(TC.warTable('table:word').open).toBe('');
    const on = TC.act('warmeetingrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^War meetings and messages are on/);
    expect(TC.view().warmeeting).toBe(true);
    const off = TC.act('warmeetingrule:off');
    expect(off.ok).toBe(true);
    expect(TC.view().warmeeting).toBe(false);
  }, 60_000);

  it('the chief\'s list carries an ally\'s letter and the money he cannot pay in the same month', () => {
    const g = war(true, true);
    M.council(g).pledges.push({ id: 95, deal: 96, by: 'UK', to: 'CAN', kind: 'goods', good: 'pp', amt: 5, months: 3, sent: 0, made: g.turn, first: g.turn, last: g.turn + 4 });
    g.council!.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'goods', good: 'pp', amt: 5, months: 3 }], gives: [yes(g)] }];
    g.nations.UK.pp = 3;
    const B = globalThis as unknown as { TC: { load(text: string): unknown; view(): { warmeeting?: boolean; todo: { k: string; t: string }[] } } };
    B.TC.load(saveGame(g));
    expect(B.TC.view().warmeeting).toBe(true);
    const rows = B.TC.view().todo.filter((r) => r.k.startsWith('page:table:')).map((r) => r.t);
    expect(rows).toEqual(['FRANCE WRITES TO YOU', 'YOU CANNOT PAY CANADA THIS MONTH']);
  }, 60_000);

  it('the bridge has an overtaken letter rewritten as his month opens, before it reads the month\'s news', () => {
    // (The rule itself: "a favor called in for an attack the war overtook before he could read the letter", above.)
    const bridge = readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8');
    const opens = bridge.indexOf('function arrive(s: Game)'), body = bridge.slice(opens, bridge.indexOf('\n}\n', opens));
    expect(body).toMatch(/if \(humanUp\(s\)\) beginHuman\(s\);\s+if \(humanUp\(s\)\) lettersArrive\(s\);/);
    // END MONTH marks where the month's news begins, opens his next month, and only then reads the news it hands on.
    const end = bridge.indexOf('    fallen = arrive(s);');
    expect(end).toBeGreaterThan(opens);
    expect(bridge.lastIndexOf('  const h0 = s.headlines.length;', end)).toBeGreaterThan(opens);
    expect(bridge.indexOf('s.headlines.slice(h0)', end)).toBeGreaterThan(end);
  });

  it('the ship row is there and off, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("warmeeting"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("warmeetingrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("warmeetingrule"), TEXT("War meetings and messages to allies")');
    expect(pc).toMatch(/else if \(Id == TEXT\("warmeetingrule"\)( \|\| Id == TEXT\("joinwarrule"\))?( \|\| Id == TEXT\("goodnamerule"\))?\)/);
    expect(pc).toContain('Now.bWarMeeting ? TEXT("ON") : TEXT("OFF"), Now.bWarMeeting');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bWarMeeting = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("warmeeting"), Out.bWarMeeting)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("warmeetingrule"), TEXT("war") }');
  });

  it('the 3D game opens the table at its doors, and gives it the whole screen, Esc and Enter', () => {
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    const body = (head: string): string => { const at = pc.indexOf(`ACampaignPlayerController::${head}`); expect(at, head).toBeGreaterThan(0); return pc.slice(at, pc.indexOf('\n}\n', at)); };
    // The doors: DIPLOMACY and the to-do list open a page by its id, a row of MOVE THE ARMY presses a button of one.
    const open = body('OpenPage(const FString& Id)');
    expect(open.indexOf('WarTable::Press(this, Id);')).toBeGreaterThan(0);
    expect(open.indexOf('WarTable::Press(this, Id);')).toBeLessThan(open.indexOf('Page = Session->Page(Id'));
    expect(body('PressPage(const FString& Action)')).toMatch(/if \(Action\.StartsWith\(TEXT\("table:"\)\)\)\s*\{\s*OpenPage\(Action\);/);
    // Open, it is busy as a paper is; it hides under one, so it never asks itself.
    expect(body('IsTableBusy() const')).toContain('return IsPaperUp() || WarTable::IsOpen(this);');
    expect(body('IsPaperUp() const')).not.toContain('WarTable');
    expect(body('Escape()')).toContain('else if (WarTable::StepBack(this))');
    expect(body('EndMonth()')).toContain('bLessonGuideOpen || WarTable::IsOpen(this)) && bEnterByKey && !bScripted');
    expect(pc).toContain('WarTable::EnterWar();');
    const hud = readFileSync(`${root}Campaign/CampaignHUD.cpp`, 'utf8');
    expect(hud).toContain('WarTable::MakeTable(Controller)');
    expect(hud.match(/Controller->IsFrameHidden\(\) \|\| WarTable::IsOpen\(Controller\.Get\(\)\)/g)).toHaveLength(2);
    // One reader for the answer, plain C++ that the cloud draws and checks: the engine's file lays nothing out itself.
    const table = readFileSync(`${root}Campaign/WarTable.cpp`, 'utf8');
    for (const each of ['ReadView', 'LayPanels', 'LayMarks', 'LayTip', 'LayNote', 'LayersOf', 'UnitsOf']) expect(table).toContain(`WarTableLook::${each}(`);
    expect(readFileSync(`${root}Campaign/WarTableCalls.cpp`, 'utf8')).toContain('Host->Call(TEXT("warTable")');
  });
});
