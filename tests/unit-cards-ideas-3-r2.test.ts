// The unit cards' third three ideas (release 2; Brian, 10 December 2026 13:26Z, "yes to all"), each behind its own
// switch (src/campaign/unitcards.ts, data/campaign/unitcards.json): old habits, hand-me-down guns, battle groups. The
// gate: off, nothing can be ordered and the war is the war; on and unused, the war is the same war; each does what its
// card says, is paid for, and survives a save.
import { describe, expect, it } from 'vitest';
import {
  GROUPS, HABITS, HAND_DOWN, battleGroupsOn, depotAt, endGroup, groupLine, habitMonth, habitMul, handDownOn, lendTargets, oldHabitsOn, orderCallBack,
  orderLend, orderSizedCorps, retrainMonth, setBattleGroups, setHandDown, setOldHabits, setOwnCorps, setRetrain, sizeTerms, whyNoCallBack, whyNoLend,
} from '../src/campaign/unitcards';
import { offers } from '../src/campaign/arsenal';
import { cancelBuild, corpsCost, corpsUpkeep, orderCorps, upkeep } from '../src/campaign/economy';
import { assess, createGame, relocate, removeCorps } from '../src/campaign/game';
import { appoint, newGeneral } from '../src/campaign/commanders';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import { divisionsOf } from '../src/campaign/armies';
import { landTicket, lentForce } from '../src/battle/land/ticket';
import type { Corps, Game, Kind, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const FLAGS = ['oldHabits', 'handDown', 'battleGroups'];

/** A grand campaign with the player's first month open: 'on' the switches to set on (all three, and retraining, by default). */
function opened(human = 'GER', seed = 3, on: string[] = [...FLAGS, 'retrain']): Game {
  const g = startOpen(createGame(seed, human));
  if (on.includes('oldHabits')) setOldHabits(g, true);
  if (on.includes('handDown')) setHandDown(g, true);
  if (on.includes('battleGroups')) setBattleGroups(g, true);
  if (on.includes('retrain')) setRetrain(g, true);
  if (on.includes('ownCorps')) setOwnCorps(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
}
const hash = (s: string): number => { let h = 7; for (let i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) % 2147483647; return h; };
const war = (g: Game): string => {
  const d = JSON.parse(saveGame(g)) as { flags: Record<string, number> };
  for (const k of [...FLAGS, 'retrain']) delete d.flags[k];
  return JSON.stringify(d);
};
const capital = (g: Game, nat = 'GER'): number => g.nations[nat].capital;
/** One of the player's corps of this arm, whole, standing in that province, free for orders. */
function corpsAt(g: Game, kind: Kind, at: number, not: number[] = []): Corps {
  const c = g.corps.find((x) => x.nat === 'GER' && !x.dead && x.kind === kind && !x.town && !x.elite && !x.vol && !x.raised && x.joint === undefined && !not.includes(x.id));
  expect(c, `a ${kind} corps`).toBeDefined();
  relocate(g, c!, g.regions[at]);
  c!.ap = c!.apMax; c!.fought = false; c!.supplied = true; c!.str = 0.9; c!.divs = Math.max(2, c!.divs);
  if (c!.general !== null) appoint(g, g.generals[c!.general], null);
  return c!;
}
/** An enemy province on the border, and the player's province beside it. */
function front(g: Game, terrain?: string): { target: Region; from: Region } {
  const target = g.regions.find((r) => g.nations.GER.atWar.includes(r.ctrl) && (!terrain || r.terrain === terrain) && r.nb.some((j) => g.regions[j].ctrl === 'GER'));
  expect(target, 'an enemy province on the border').toBeDefined();
  return { target: target!, from: g.regions[target!.nb.find((j) => g.regions[j].ctrl === 'GER')!] };
}
/** Finishes a retraining at once: the corps is the new arm as the month opens. */
function retrained(g: Game, c: Corps, to: Kind): void {
  c.retrain = { to, eta: g.turn, paid: 0, from: g.turn - 1 };
  retrainMonth(g, c);
}

describe('the switches', () => {
  it('a new war carries none of them; off, a retrained corps keeps no habit, leaves no guns, and no division is lent', () => {
    const g = opened('GER', 3, ['retrain']);
    for (const k of FLAGS) expect(g.flags[k]).toBeUndefined();
    const cap = capital(g);
    const c = corpsAt(g, 'inf', cap);
    retrained(g, c, 'arm');
    expect(c.kind).toBe('arm');
    expect(c.habit).toBeUndefined();
    expect(Object.keys(g.flags).some((k) => k.startsWith('hd:'))).toBe(false);
    expect(depotAt(g, 'GER', 'inf', cap)).toBeNull();
    const foot = corpsAt(g, 'inf', cap, [c.id]);
    expect(whyNoLend(g, c, foot)).toMatch(/switched off/);
    expect(orderLend(g, c.id, foot.id)).toMatch(/switched off/);
    expect(foot.lent).toBeUndefined();
    expect(lendTargets(g, c)).toEqual([]);
  });

  it('on and unused: the war is the same war, month by month', () => {
    const a = opened('GER', 3, []), b = opened('GER', 3, [...FLAGS]);
    expect(oldHabitsOn(b) && handDownOn(b) && battleGroupsOn(b)).toBe(true);
    expect(war(a)).toBe(war(b));
    for (let m = 0; m < 5; m++) {
      month(a); month(b);
      expect(hash(war(a)), `month ${m + 1}`).toBe(hash(war(b)));
    }
  });
});

describe('old habits', () => {
  it('a corps just retrained fights its first battle the old way, said on the ticket; a general who knows the arm puts it right', () => {
    const g = opened();
    const { target, from } = front(g);
    const c = corpsAt(g, 'inf', from.id);
    retrained(g, c, 'arm');
    expect(c.habit).toEqual({ was: 'inf', turn: g.turn });
    expect(habitMul(g, c)).toBe(HABITS.mul);
    const fresh = assess(g, [c], target);
    const line = fresh.lines.find((l) => l.label === 'Old habits');
    expect(line?.value).toMatch(/infantrymen new to tanks/);
    expect(line?.effect).toMatch(new RegExp(`Attack down ${Math.round((1 - HABITS.mul) * 100)}%`));
    setOldHabits(g, false);
    const plain = assess(g, [c], target);
    expect(plain.lines.some((l) => l.label === 'Old habits')).toBe(false);
    expect(fresh.A / plain.A).toBeCloseTo(HABITS.mul, 3);
    setOldHabits(g, true);
    // A leader of fast troops knows tanks: no old habits under him. (Men on foot need only a general.)
    const gen = newGeneral(g, 'GER', 'Test Tankman', { traits: ['panzer_leader'] });
    appoint(g, gen, c);
    expect(habitMul(g, c)).toBe(1);
    appoint(g, gen, null);
    const foot = corpsAt(g, 'arm', from.id, [c.id]);
    retrained(g, foot, 'inf');
    expect(habitMul(g, foot)).toBe(HABITS.mul);
    appoint(g, newGeneral(g, 'GER', 'Test Footman', {}), foot);
    expect(habitMul(g, foot)).toBe(1);
  });

  it('one battle and it has learned; unfought, it learns in its months; a save keeps it', () => {
    const g = opened();
    const c = corpsAt(g, 'inf', capital(g));
    retrained(g, c, 'mot');
    expect(loadGame(saveGame(g))!.corps.find((x) => x.id === c.id)!.habit?.was).toBe('inf');
    c.fought = true;
    g.turn += 1;
    habitMonth(g, c);
    expect(c.habit).toBeUndefined();
    const d = corpsAt(g, 'inf', capital(g), [c.id]);
    retrained(g, d, 'arm');
    g.turn += HABITS.months - 1;
    habitMonth(g, d);
    expect(d.habit).toBeDefined();
    g.turn += 1;
    habitMonth(g, d);
    expect(d.habit).toBeUndefined();
  });
});

describe('hand-me-down guns', () => {
  it('a retrained corps leaves its old guns in the depot: the next corps of that arm raised there costs less, once', () => {
    const g = opened();
    const cap = capital(g);
    const c = corpsAt(g, 'inf', cap);
    retrained(g, c, 'arm');
    expect(depotAt(g, 'GER', 'inf', cap)).toBe(g.turn);
    expect(depotAt(g, 'GER', 'arm', cap)).toBeNull();
    const full = corpsCost(g, 'GER', 'inf');
    const offer = offers(g, 'GER', cap).find((o) => o.key === 'corps:inf')!;
    expect(offer.at).toBe(cap);
    expect(offer.cost).toBeCloseTo(Math.round(full * (1 - HAND_DOWN.off) * 10) / 10, 5);
    expect(offer.note).toMatch(/Old guns wait in its depot/);
    g.nations.GER.pp = 5000;
    const pp = g.nations.GER.pp;
    const b = orderCorps(g, 'GER', 'inf', cap)!;
    expect(b).not.toBeNull();
    expect(b.cost).toBeCloseTo(Math.round(full * (1 - HAND_DOWN.off) * 10) / 10, 5);
    expect(g.nations.GER.pp).toBeCloseTo(pp - b.cost, 5);
    expect(b.handDown).toBe(g.turn);
    expect(depotAt(g, 'GER', 'inf', cap)).toBeNull();
    // Taken back in the month: the guns go back to the depot. The next is at the old guns' price again; then full.
    expect(cancelBuild(g, 'GER', b.id)).toBe(true);
    expect(depotAt(g, 'GER', 'inf', cap)).toBe(g.turn);
    expect(orderCorps(g, 'GER', 'inf', cap)!.cost).toBeLessThan(full);
    expect(orderCorps(g, 'GER', 'inf', cap)!.cost).toBeCloseTo(full, 5);
    // A save keeps them; switched off, the guns stay but no corps is cheaper; they are gone after the months.
    const d = corpsAt(g, 'inf', cap, [c.id]);
    retrained(g, d, 'mtn');
    expect(loadGame(saveGame(g))!.flags[`hd:GER:${cap}:inf`]).toBe(g.turn);
    setHandDown(g, false);
    expect(depotAt(g, 'GER', 'inf', cap)).toBeNull();
    setHandDown(g, true);
    g.turn += HAND_DOWN.months;
    expect(depotAt(g, 'GER', 'inf', cap)).toBeNull();
  });

  it('a corps of the size picked is cheaper by the same share', () => {
    const g = opened('GER', 3, [...FLAGS, 'retrain', 'ownCorps']);
    const cap = capital(g);
    retrained(g, corpsAt(g, 'inf', cap), 'arm');
    g.nations.GER.pp = 5000;
    const t = sizeTerms(g, 'GER', 'inf', 4)!;
    const b = orderSizedCorps(g, 'GER', 'inf', cap, 4)!;
    expect(b.cost).toBeCloseTo(Math.round(t.cost * (1 - HAND_DOWN.off) * 10) / 10, 5);
  });
});

describe('battle groups', () => {
  it('a corps lends one division to a corps of the other arm beside it; only tanks with men on foot, side by side', () => {
    const g = opened();
    const cap = capital(g);
    const tanks = corpsAt(g, 'arm', cap), foot = corpsAt(g, 'inf', cap);
    const other = corpsAt(g, 'inf', cap, [foot.id]);
    expect(whyNoLend(g, foot, other)).toMatch(/tanks with men on foot/);
    const away = g.regions[cap].nb.find((j) => g.regions[j].ctrl === 'GER')!;
    relocate(g, other, g.regions[away]);
    expect(whyNoLend(g, tanks, other)).toMatch(/same province/);
    expect(lendTargets(g, tanks).map((x) => x.id)).toContain(foot.id);
    const divs = tanks.divs, last = divisionsOf(g, tanks)[divs - 1].name;
    expect(orderLend(g, tanks.id, foot.id)).toBeNull();
    expect(tanks.divs).toBe(divs - 1);
    expect(tanks.lending).toBe(foot.id);
    expect(foot.lent).toMatchObject({ from: tanks.id, kind: 'arm', name: last });
    expect(groupLine(g, foot)).toBe(`Battle group: the ${last} of ${tanks.name} fights with it.`);
    expect(groupLine(g, tanks)).toBe(`Lent the ${last} to ${foot.name}, as a battle group.`);
    expect(whyNoLend(g, tanks)).toMatch(/lent a division/);
    expect(whyNoLend(g, foot)).toMatch(/with it already/);
    // A corps of one division has none to spare.
    const one = corpsAt(g, 'arm', cap, [tanks.id]);
    one.divs = GROUPS.keep;
    expect(whyNoLend(g, one, other)).toMatch(/only one division/);
    // A save keeps the battle group.
    const back = loadGame(saveGame(g))!;
    expect(back.corps.find((x) => x.id === foot.id)!.lent?.from).toBe(tanks.id);
    expect(back.corps.find((x) => x.id === tanks.id)!.lending).toBe(foot.id);
  });

  it('infantry with lent tanks attacks stronger: combined arms, said on the ticket; tanks lent the other way hold with infantry', () => {
    const g = opened();
    const { target, from } = front(g, 'plains');
    const tanks = corpsAt(g, 'arm', from.id), foot = corpsAt(g, 'inf', from.id);
    const alone = assess(g, [foot], target);
    expect(alone.lines.some((l) => l.label === 'Combined arms')).toBe(false);
    expect(orderLend(g, tanks.id, foot.id)).toBeNull();
    const grouped = assess(g, [foot], target);
    expect(grouped.A).toBeGreaterThan(alone.A * 1.3);
    expect(grouped.lines.find((l) => l.label === 'Combined arms')?.value).toMatch(/Tanks and infantry attack together/);
    expect(grouped.lines.find((l) => l.label === 'Battle groups')?.value).toContain(`${foot.name} with a tank division of ${tanks.name}`);
    // On the 3D field the lent division is a block of tanks of its own, beside its battle group: what the card counted.
    const t = landTicket(g, [foot], target);
    expect(t, 'a field ticket').not.toBeNull();
    const block = t!.att.forces.find((f) => f.corps === lentForce(foot))!;
    expect(block).toMatchObject({ kind: 'arm', divs: 1, name: foot.lent!.name });
    expect(t!.att.forces.findIndex((f) => f.corps === lentForce(foot))).toBe(t!.att.forces.findIndex((f) => f.corps === foot.id) + 1);
    expect(t!.att.forces.reduce((a, f) => a + f.share, 0)).toBeCloseTo(1, 6);
    // Switched off, every lent division goes home at once.
    const divs = tanks.divs;
    setBattleGroups(g, false);
    expect(tanks.divs).toBe(divs + 1);
    expect(foot.lent).toBeUndefined();
    expect(tanks.lending).toBeUndefined();
    expect(assess(g, [foot], target).A).toBeCloseTo(alone.A, 6);
  });

  it('called back where both stand; lost with its battle group, or kept by it when its own corps is lost', () => {
    const g = opened();
    const cap = capital(g);
    const tanks = corpsAt(g, 'arm', cap), foot = corpsAt(g, 'inf', cap);
    const divs = tanks.divs;
    expect(orderLend(g, tanks.id, foot.id)).toBeNull();
    const away = g.regions[cap].nb.find((j) => g.regions[j].ctrl === 'GER')!;
    relocate(g, foot, g.regions[away]);
    expect(whyNoCallBack(g, tanks)).toMatch(/comes back where both stand/);
    expect(orderCallBack(g, foot.id)).toMatch(/comes back where both stand/);
    relocate(g, foot, g.regions[cap]);
    expect(orderCallBack(g, foot.id)).toBeNull();
    expect(tanks.divs).toBe(divs);
    expect(foot.lent).toBeUndefined();
    // The lender lost: the battle group keeps the division as its own.
    expect(orderLend(g, tanks.id, foot.id)).toBeNull();
    const footDivs = foot.divs;
    removeCorps(g, tanks);
    expect(foot.divs).toBe(footDivs + 1);
    expect(foot.lent).toBeUndefined();
    // The battle group lost: the division goes home to its own corps beside it.
    const more = corpsAt(g, 'arm', cap, [tanks.id]), foot2 = corpsAt(g, 'inf', cap, [foot.id]);
    const moreDivs = more.divs;
    expect(orderLend(g, more.id, foot2.id)).toBeNull();
    removeCorps(g, foot2);
    expect(more.divs).toBe(moreDivs);
    expect(more.lending).toBeUndefined();
  });

  it('the lent division is paid for as its own arm', () => {
    const g = opened();
    const cap = capital(g);
    const tanks = corpsAt(g, 'arm', cap), foot = corpsAt(g, 'inf', cap);
    const before = upkeep(g, 'GER').reduce((n, l) => n + l.amount, 0);
    expect(orderLend(g, tanks.id, foot.id)).toBeNull();
    const after = upkeep(g, 'GER').reduce((n, l) => n + l.amount, 0);
    // The tank division's upkeep moves from its own corps to the battle group's line: about the same in all.
    const one = corpsUpkeep('arm', 1, tanks.str) * (g.nations.GER.atWar.length ? 1 : 0.5);
    expect(Math.abs(after - before)).toBeLessThan(one * 0.25 + 1e-6);
    endGroup(g, foot, false);
    expect(tanks.lending).toBeUndefined();
  });
});

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
function edit(f: (g: Game) => void): void {
  const g = loadGame(TC().save().text)!;
  f(g);
  expect(TC().load(saveGame(g))).not.toBeNull();
}

describe('the 3D game: the ship list, Options, the cards\' fields and their orders', () => {
  it('ships each on once; Options turns each off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const v = TC().r2Ship(['habitsrule', 'handdownrule', 'groupsrule']);
    expect([v.oldHabits, v.handDownGuns, v.battleGroups]).toEqual([true, true, true]);
    for (const [id, field] of [['habitsrule', 'oldHabits'], ['handdownrule', 'handDownGuns'], ['groupsrule', 'battleGroups']]) {
      const off = TC().act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.view[field]).toBe(false);
      expect(TC().r2Ship([id])).toBeNull();
      expect(TC().act(`${id}:on`).view[field]).toBe(true);
    }
  });

  it('LEND A DIVISION and CALL BACK on the cards, the old habits line, OLD GUNS on the raise card', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    TC().r2Ship(['habitsrule', 'handdownrule', 'groupsrule', 'retrainrule']);
    let tankId = -1, footId = -1, cap = -1;
    edit((g) => {
      cap = capital(g);
      const t = corpsAt(g, 'arm', cap), f = corpsAt(g, 'inf', cap);
      tankId = t.id; footId = f.id;
      const r = corpsAt(g, 'inf', cap, [f.id]);
      retrained(g, r, 'arm');
      g.nations.GER.pp = 5000;
    });
    type Card = { id: number; reg: number; divs: number; men: number; dv?: { name: string; kind: string; men: number }[]; lendTo?: { id: number; name: string; word: string }[]; group?: string; groupBack?: boolean; groupBackWhy?: string; habit?: string };
    const cards = (): Card[] => TC().view().corps as Card[];
    // (the Mac's pictures of 11 December 2026) the army in the capital: its divisions and men, lent or not
    const army = (cs: Card[]): [number, number] => cs.filter((c) => c.reg === cap).reduce(([d, m], c) => [d + c.divs, m + c.men], [0, 0]);
    const whole = army(cards());
    const tank = cards().find((c) => c.id === tankId)!;
    expect(tank.lendTo!.map((x) => x.id)).toContain(footId);
    expect(tank.lendTo![0].word).toBe('tank');
    expect(cards().some((c) => (c.habit ?? '').startsWith('Old habits: its first battle as tanks'))).toBe(true);
    const lent = TC().act(`lend:${tankId}:${footId}`);
    expect(lent.ok, lent.note).toBe(true);
    expect(lent.note.length).toBeLessThan(80);
    const foot = (lent.view.corps as Card[]).find((c) => c.id === footId)!;
    expect(foot.group).toMatch(/^Battle group: the .* fights with it\.$/);
    expect(foot.groupBack).toBe(true);
    expect((lent.view.corps as Card[]).find((c) => c.id === tankId)!.lendTo).toEqual([]);
    // The lent division has not left the capital: the army counts it, and it stands last in its battle group's row.
    const [d1, m1] = army(lent.view.corps as Card[]);
    expect(d1).toBe(whole[0]);
    expect(Math.abs(m1 - whole[1])).toBeLessThan(200);
    expect(foot.divs).toBe(foot.dv!.length);
    expect(foot.dv![foot.dv!.length - 1]).toMatchObject({ kind: 'arm' });
    expect(foot.group).toContain(foot.dv![foot.dv!.length - 1].name);
    const back = TC().act(`lend:back:${tankId}`);
    expect(back.ok, back.note).toBe(true);
    expect(back.note).toMatch(/is back with /);
    expect((back.view.corps as Card[]).find((c) => c.id === footId)!.group).toBe('');
    const p = TC().province(cap);
    const inf = p.raise.find((x: { kind: string }) => x.kind === 'inf');
    expect(inf.oldGuns).toMatch(/Old guns wait in the depot here/);
    expect(p.raise.find((x: { kind: string }) => x.kind === 'arm').oldGuns).toBeUndefined();
  });

  it('the Options rows, the view fields, the ship list and the cards name the same switches and orders', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, id, field, flag] of [['oldhabits', 'habitsrule', 'oldHabits', 'bOldHabits'], ['handdown', 'handdownrule', 'handDownGuns', 'bHandDownGuns'], ['battlegroups', 'groupsrule', 'battleGroups', 'bBattleGroups']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}") ? Now.${flag}`);
      expect(pc).toContain(`|| Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    for (const f of ['habit', 'group', 'groupBack', 'groupBackWhy', 'lendTo', 'oldGuns']) expect(cs).toContain(`TEXT("${f}")`);
    for (const a of ['lend:%d:%s', 'lend:back:%d']) expect(hud + pc).toContain(`TEXT("${a}")`);
    expect(hud).toContain('TEXT("LEND A DIVISION TO")');
    expect(hud).toContain('TEXT("OLD GUNS")');
  });
});
