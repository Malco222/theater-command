// "Join my war" (release 2; Brian, 25 December 2026, of his allies: "to coordinate moves and attacks?", "the ally will
// always look out for their best interest", "so it has to be mutually benificial", "you can't alway trust what they agree
// to"). src/campaign/joinwar.ts behind g.flags.joinwar, beside war meetings. The gate: off, nobody can be asked and
// nothing is written. On, an ally at peace with an enemy of his weighs a new war by its own staff's count, refuses a
// hopeless one with its reason, and once it has given its word it declares war in the month it named, or goes back on it.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { atWar, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { opsOf, startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import * as M from '../src/campaign/meeting';
import * as J from '../src/campaign/joinwar';
import { openPledges } from '../src/campaign/pledges';
import type { Game, PledgeTerm } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { tableAct, type TableView } from '../unreal/TheaterCommand/Rules/war-table';

const up = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); };
const month = (g: Game): void => { endHuman(g); up(g); };
const clone = (g: Game): Game => loadGame(saveGame(g))!;

let quiet: Game;
/**
 * Germany's seat in the grand campaign, the third month of the war: Italy, its ally, is at peace with Britain and France.
 * `weak`: the armies of those two are worn down to a remnant, and Italy's staff finds the numbers on its side. Its own
 * plan to go in when France breaks is taken out of its book then, so that it goes for the promise and for nothing else.
 */
function war(on = true, weak = false): Game {
  const g = clone(quiet);
  M.setMeeting(g, true);
  if (on) J.setJoin(g, true);
  if (weak) { wear(g, 0.12); for (const op of ['jackal', 'late']) g.flags[`st:done:ITA:${op}`] = -1; }
  return g;
}
function wear(g: Game, to: number): void { for (const c of g.corps) if (c.nat === 'FRA' || c.nat === 'UK') c.str = Math.min(1, to); }
const ask = (g: Game): PledgeTerm => ({ kind: 'war', enemy: J.newWars(g, 'ITA')[0].chief, by: J.warMonths(g, 'ITA')[0] });
beforeAll(() => { quiet = startOpen(createGame(3, 'GER')); up(quiet); month(quiet); month(quiet); }, 120_000);

describe('Join my war: switched off', () => {
  it('nobody can be asked, nothing is written, and the war goes as it went', () => {
    const g = war(false), h = war(false);
    expect(atWar(g, 'ITA', 'FRA')).toBe(false);
    expect(J.joinersOf(g)).toEqual([]);
    expect(J.newWars(g, 'ITA')).toEqual([]);
    expect(tableAct(g, 'table:word:ITA', true).asks.map((a) => a.act)).not.toContain('table:ask:war');
    month(g); month(h);
    expect(saveGame(g)).toBe(saveGame(h));
    expect(saveGame(g)).not.toContain('joinwar');
  }, 60_000);
  it('works only beside war meetings, and says so', () => {
    const g = clone(quiet);
    J.setJoin(g, true);
    expect(J.joinOn(g)).toBe(false);
    expect(J.joinHelp(g)).toMatch(/works only with war meetings/);
    M.setMeeting(g, true);
    expect(J.joinOn(g)).toBe(true);
  });
});

describe('Join my war: an ally that stands aside', () => {
  it('Italy can be asked in, against Britain and France together', () => {
    const g = war();
    expect(M.alliesOf(g)).not.toContain('ITA');
    expect(J.joinersOf(g)).toContain('ITA');
    const w = J.newWars(g, 'ITA');
    expect(w).toHaveLength(1);
    expect([...w[0].foes].sort()).toEqual(['FRA', 'UK']);
  });
  it('it goes into no war it could not win, and gives its staff\'s count for it', () => {
    const g = war(), a = M.answer(g, 'ITA', [ask(g)]);
    expect(a.yes).toBe(false);
    expect(a.words).toMatch(/^No\. .*of theirs for each man I can spare\.$/);
    expect(M.shake(g, 'ITA', [ask(g)], [])).toBeNull();
    expect(openPledges(g, 'ITA')).toEqual([]);
  });
  it('weighs more once the enemy is worn down, and what he adds counts', () => {
    const g = war(), h = war(true, true), before = M.weigh(g, 'ITA', [ask(g)], []), after = M.weigh(h, 'ITA', [ask(h)], []);
    expect(after.stop).toBeNull();
    expect(after.odds!).toBeGreaterThan(before.odds!);
    expect(after.sum).toBeGreaterThan(before.sum + 2);
    const more = M.weigh(h, 'ITA', [ask(h)], [{ kind: 'favor' }, { kind: 'goods', good: 'pp', amt: 10, months: 3 }]);
    expect(more.sum).toBeGreaterThan(after.sum + 0.5);
  });
  it('an attack he promises on the same enemy is worth something to it, though it is at peace with him today', () => {
    const g = war(true, true), at = g.regions.find((r) => r.ctrl === 'FRA' && r.nb.some((j) => g.regions[j].ctrl === 'GER'))!.id;
    const next: PledgeTerm = { kind: 'strike', at, enemy: g.regions[at].ctrl, next: 1, by: g.turn + 8 };
    expect(M.offerWorth(g, 'ITA', next, [ask(g)])).toBeGreaterThan(1);
    expect(M.offerWorth(g, 'ITA', next, [])).toBe(0);
  });
});

describe('Join my war: what its own staff has in mind', () => {
  it('an ally that waits for the enemy to break says so, and comes cheaper the nearer that is', () => {
    const sum = (to: number): number => { const g = war(); wear(g, to); return M.weigh(g, 'ITA', [ask(g)], []).sum; };
    const s = [1, 0.7, 0.4].map(sum);
    expect(s[1]).toBeGreaterThan(s[0]);
    expect(s[2]).toBeGreaterThan(s[1]);
    const g = war();
    wear(g, 0.4);
    expect(M.answer(g, 'ITA', [ask(g)]).words).toMatch(/^Agreed\. France is breaking, and I want my share\. I go to war with /);
  });
  it('an ally whose army is coming up for that war already still names a price, and is good for its word', () => {
    const g = war(), i = opsOf(g, 'ITA').findIndex((o) => o.id === 'jackal');
    const far = M.answer(g, 'ITA', [ask(g)]);
    g.flags['st:op:ITA'] = i + 1;
    const near = M.answer(clone(g), 'ITA', [ask(g)]);
    expect(near.words).toMatch(/^(Agreed\. )?My army is coming up for it already\. I (go to war with|will do it if) /);
    expect(near.weighed.sum).toBeGreaterThan(far.weighed.sum + 5);
    expect(near.trust.p).toBeGreaterThan(far.trust.p + 0.3);
    expect(near.trust.why).toBe('Its own staff is ready for this war.');
  });
  it('a yes on thin numbers can be bought, and the player is told not to count on it', () => {
    const g = war();
    wear(g, 0.7);
    const a = M.answer(g, 'ITA', [ask(g)]);
    expect(a.price, a.words).not.toBeNull();
    expect(a.weighed.odds!).toBeLessThan(a.weighed.need!);
    expect(a.trust.word).toBe('doubt');
    expect(a.trust.why).toMatch(/^The numbers are thin\./);
    // (The word he reads is that of the bargain as it would stand, its price paid.)
    expect(a.trust.p).toBeCloseTo(M.trustIn(g, 'ITA', M.weigh(g, 'ITA', [ask(g)], a.price!)).p, 6);
  });
});

/** Italy's yes, at its own price where it names one, and a favor on top: a promise that holds unless the war itself changes. */
function agreed(g: Game): void {
  const x = ask(g);
  let a = M.answer(g, 'ITA', [x]), offers: PledgeTerm[] = [];
  if (!a.yes) { expect(a.price, a.words).not.toBeNull(); offers = [...a.price!.filter((t) => t.kind !== 'favor'), { kind: 'favor' }]; a = M.answer(g, 'ITA', [x], offers); }
  expect(a.yes, a.words).toBe(true);
  expect(a.words).toMatch(/ I go to war with (France and Britain|Britain and France) in \w+\.$/);
  expect(M.shake(g, 'ITA', [x], offers)).not.toBeNull();
}

describe('Join my war: what comes of it', () => {
  it('goes into the book, survives a save, and cannot be asked twice', () => {
    const g = war(true, true);
    agreed(g);
    const h = clone(g), v = openPledges(h, 'ITA')[0];
    expect(v).toMatchObject({ by: 'ITA', to: 'GER', kind: 'war', first: g.turn + 2 + (g.order.indexOf('ITA') > g.order.indexOf('GER') ? 0 : 1) });
    expect(M.pledgeWords(h, v)).toMatch(/^Declares war on .*France.* in \w+$/);
    expect(M.answer(h, 'ITA', [ask(h)]).words).toBe('You have my word on that already.');
  });
  it('declares war in the month it named and not before, on both of them, and attacks', () => {
    const g = war(true, true);
    agreed(g);
    const due = openPledges(g, 'ITA')[0].first;
    while (g.turn < due) { expect(atWar(g, 'ITA', 'FRA')).toBe(false); wear(g, 0.12); month(g); }
    if (!atWar(g, 'ITA', 'FRA')) { wear(g, 0.12); month(g); }
    expect(atWar(g, 'ITA', 'FRA')).toBe(true);
    expect(atWar(g, 'ITA', 'UK')).toBe(true);
    expect(g.council!.pledges.find((v) => v.kind === 'war')!.end).toBe('kept');
    expect(g.headlines.some((h) => h.head === 'Italy kept its word to you')).toBe(true);
    expect(M.alliesOf(g)).toContain('ITA');
    expect(J.joinersOf(g)).not.toContain('ITA');
  }, 120_000);
  it('goes back on it when the numbers turn, and says why', () => {
    const g = war(true, true);
    agreed(g);
    const v = openPledges(g, 'ITA')[0];
    wear(g, 1);
    for (const c of g.corps) if (c.nat === 'FRA') { c.divs *= 2; c.str = 1; }
    while (!g.council!.pledges.find((x) => x.id === v.id)!.end) month(g);
    const end = g.council!.pledges.find((x) => x.id === v.id)!;
    expect(end.end).toBe('broken');
    expect(end.why).toMatch(/^(The numbers have turned against it|It says: ")/);
    expect(atWar(g, 'ITA', 'FRA')).toBe(false);
    expect(g.headlines.some((h) => h.head === 'Italy broke its word to you' && /it promised war on (France|Britain), and nothing will come of it/.test(h.text))).toBe(true);
  }, 120_000);
  it('falls away, with nobody to blame, when he makes his own peace first', () => {
    const g = war(true, true);
    agreed(g);
    const v = openPledges(g, 'ITA')[0], me = g.nations.GER;
    for (const e of ['FRA', 'UK']) { me.atWar = me.atWar.filter((x) => x !== e); g.nations[e].atWar = g.nations[e].atWar.filter((x) => x !== 'GER'); }
    // (What he promised for it falls away with it: the break-it playtest of 26 December 2026 found the favor he owed for a war
    // that never came still open, called in months later, and counted as his broken word.)
    expect(g.council!.pledges.filter((x) => x.by === 'GER').map((x) => x.kind).sort()).toEqual(['favor', 'goods']);
    const news = g.headlines.length;
    M.judge(g);
    expect(v.end).toBe('off');
    expect(M.wordOf(g, 'ITA')).toEqual([0, 0]);
    expect(g.council!.pledges.map((x) => x.end)).toEqual(['off', 'off', 'off']);
    expect(M.mineTo(g, 'ITA')).toEqual([0, 0]);
    expect(g.headlines.slice(news).map((h) => [h.head, h.text])).toEqual([['Your deal with Italy is off', "Italy's promise to you fell away, and what you promised it in return falls away with it."]]);
  });
  it('has kept its word once it is at war, whatever he does afterwards, and he still owes what he promised', () => {
    // (The same playtest: Britain asked the Soviet Union into its war with Japan and bought its own peace the month Moscow
    // declared. Moscow's promise ended as "off".)
    const g = war(true, true);
    agreed(g);
    const v = openPledges(g, 'ITA')[0], me = g.nations.GER;
    expect(J.goesToWar(g, v)).toBe(true);
    for (const e of ['FRA', 'UK']) { me.atWar = me.atWar.filter((x) => x !== e); g.nations[e].atWar = g.nations[e].atWar.filter((x) => x !== 'GER'); }
    M.judge(g);
    expect(v.end).toBe('kept');
    expect(M.wordOf(g, 'ITA')).toEqual([1, 0]);
    expect(g.headlines.some((h) => h.head === 'Italy kept its word to you')).toBe(true);
    expect(g.council!.pledges.filter((x) => x.by === 'GER' && !x.end).map((x) => x.kind).sort()).toEqual(['favor', 'goods']);
    // (Without "Your word follows you" nothing is noted of whom he brought in.)
    expect(saveGame(g)).not.toContain('goodname');
  });
});

describe('Join my war: the message', () => {
  const words = (v: TableView): string => [v.title, v.wire?.text ?? '', v.badgeWhy, v.whereNote, ...v.allies.map((b) => b.label), ...v.asks.flatMap((b) => [b.label, b.tip]), ...v.where.flatMap((b) => [b.label, b.tip]), ...v.when.map((b) => b.label), ...v.side.flatMap((b) => [b.label, b.tip]), ...v.sweet.flatMap((b) => [b.label, b.tip]), v.main?.label ?? ''].join('\n');
  it('asks it, offers more, shakes hands, and the book has it', () => {
    const g = war(true, true);
    let v = tableAct(g, 'table:word:ITA', true);
    expect(v.open).toBe('word');
    expect(v.asks.find((a) => a.on)?.act).toBe('table:ask:war');
    expect(v.asks.find((a) => a.act === 'table:ask:strike')).toMatchObject({ ok: false, tip: 'Italy is at war with none of your enemies. Ask it into the war first.' });
    expect(v.whereHead).toBe('AGAINST');
    expect(v.where[0].label).toMatch(/^(France and Britain|Britain and France)$/);
    expect(v.when).toHaveLength(3);
    expect(v.plans[0]?.head).toBe("ITALY'S STAFF LOOKS AT");
    expect(words(v)).not.toMatch(/undefined|NaN|null|\bITA\b.*\bITA\b/);
    v = tableAct(g, 'table:more', true);
    expect(v.sweet.length).toBeGreaterThan(0);
    v = tableAct(g, 'table:more', true);
    expect(v.main?.act).toBe('table:agree');
    v = tableAct(g, 'table:agree', true);
    expect(v.open).toBe('book');
    expect(v.promises[0]).toMatchObject({ head: 'ITALY', mine: false });
    expect(v.promises[0].text).toMatch(/^Declares war on /);
  });
  it('a plain no still lets him lay something on the scale', () => {
    const g = war();
    const v = tableAct(g, 'table:word:ITA', true);
    expect(v.main).toBeNull();
    expect(v.wire!.text).toMatch(/^No\. /);
    expect(v.side.map((b) => b.label)).toContain('OFFER SOMETHING ELSE');
  });
});

describe('Join my war: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
  const TC = (globalThis as unknown as { TC: { start(o: object): void; act(a: string): { ok: boolean; note: string }; view(): { joinwar?: boolean; pages?: { id: string }[] }; warTable(a: string): TableView } }).TC;
  it('the act switches it, the view says so, and DIPLOMACY has the door for a friend at peace', () => {
    TC.start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC.view().joinwar).toBe(false);
    TC.act('warmeetingrule:on');
    const on = TC.act('joinwarrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Asking an ally to join a war is on/);
    expect(TC.view().joinwar).toBe(true);
    expect(JSON.stringify(TC.view())).toContain('"label":"SEND WORD TO AN ALLY"');
    expect(TC.warTable('table:word:ITA').asks.map((a) => a.act)).toContain('table:ask:war');
    expect(TC.act('joinwarrule:off').ok).toBe(true);
    expect(TC.view().joinwar).toBe(false);
  }, 60_000);
  it('the ship row is there and off, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("joinwar"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("joinwarrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("joinwarrule"), TEXT("Ask an ally to join your war")');
    expect(pc).toMatch(/else if \(Id == TEXT\("warmeetingrule"\) \|\| Id == TEXT\("joinwarrule"\)( \|\| Id == TEXT\("goodnamerule"\))?\)/);
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bJoinWar = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("joinwar"), Out.bJoinWar)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("joinwarrule"), TEXT("war") }');
  });
});
