// Landings promised by allies (release 2; Brian, 25 December 2026: "to coordinate moves and attacks?", "who will do what",
// "the ally will always look out for their best interest", "you can't alway trust what they agree to"). A second piece of the
// war meetings: src/campaign/meeting.ts (landingOf, askedLanding), pledges.ts (noteSea, keepsPlan, landedFor), the notes of
// ai.ts crossSea and the landing's entry in navy.ts landCorps. The gate: it is there only with both switches on, the war
// meetings' and the second front's; with either off no landing can be asked for and nothing is written. On, an ally promises
// one only while its landing force stands at a quay, weighs it as it weighs every bargain, and is held to it for half a year.
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame, removeCorps } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { fieldCtrl } from '../src/campaign/siege';
import { landCorps, whyNotLand } from '../src/campaign/navy';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import * as M from '../src/campaign/meeting';
import * as T from '../src/campaign/meetingtable';
import { landedFor, landingsOn, noteSea, openPledges } from '../src/campaign/pledges';
import { planFor, planOn, setSecondFront } from '../src/campaign/secondfront';
import type { AllyLetter, Corps, Game, Pledge, PledgeTerm, Region, SeaWord } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { tableAct } from '../unreal/TheaterCommand/Rules/war-table';

const up = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); };
const month = (g: Game): void => { endHuman(g); up(g); };
let quiet: Game;
beforeAll(() => { quiet = startOpen(createGame(3, 'UK')); up(quiet); month(quiet); month(quiet); }, 120_000);

/** Britain's seat, the third month of the war, France beside it, with the two switches as asked. */
function war(meet = true, front = true): Game {
  const g = loadGame(saveGame(quiet))!;
  if (meet) M.setMeeting(g, true);
  if (front) expect(setSecondFront(g, true)).toBe(true);
  return g;
}
const shoreOf = (g: Game): Region => g.regions.find((r) => fieldCtrl(g, r) === 'GER' && r.port && r.seas.length > 0 && r.nb.length > 0)!;
const quayOf = (g: Game): Region => g.regions.find((r) => r.ctrl === 'FRA' && r.owner === 'FRA' && !r.overseas && r.port && r.seas.length > 0)!;
/** France's landing force as its staff would have noted it: three corps on a quay, its eye on a shore, and what stood in the way. */
function force(g: Game, x: Partial<SeaWord> = {}): Region {
  const to = shoreOf(g);
  noteSea(g, 'FRA', 0, { foe: 'GER', quay: quayOf(g).id, have: 3, need: 3, ...x });
  g.flags['st:aim:FRA'] = to.id + 1;
  return to;
}
const ask = (g: Game): PledgeTerm[] => [M.landAsk(g, 'GER')];
/** A France that has nothing to fear and is a friend: what it says turns on the landing alone. */
const willing = (g: Game): void => { const R = M.readingOf(g, 'FRA'); R.fear = 0; R.loyal = 1; };
const promise = (g: Game): Pledge => { willing(g); const w = M.answer(g, 'FRA', ask(g)); expect(w.yes, w.words).toBe(true); expect(M.shake(g, 'FRA', ask(g), [])).not.toBeNull(); return openPledges(g, 'FRA').find((v) => v.kind === 'land')!; };

describe('Promised landings: the two switches', () => {
  it('either one off: nothing is noted, nothing can be asked, and the message has its five asks', () => {
    for (const [meet, front] of [[true, false], [false, true]] as const) {
      const g = war(meet, front);
      force(g);
      expect(landingsOn(g)).toBe(false);
      expect(g.council?.sea).toBeUndefined();
      expect(M.landFoes(g, 'FRA')).toEqual([]);
      if (meet) expect(tableAct(g, 'table:word:FRA', true).asks).toHaveLength(5);
      month(g);
      expect(g.council?.sea).toBeUndefined();
    }
  });
  it('the second front switched off later: a promise that stands is not worked for, and no more can be made', () => {
    const g = war();
    force(g);
    promise(g);
    setSecondFront(g, false);
    expect(M.landFoes(g, 'FRA')).toEqual([]);
    M.reweigh(g, 'FRA');
    expect(Object.keys(g.flags).filter((k) => k.startsWith('st:plan'))).toEqual([]);
  });
});

describe('Promised landings: what an ally says', () => {
  it('no force, half a force, men ashore already: it says which, and promises nothing', () => {
    const g = war();
    expect(M.answer(g, 'FRA', ask(g)).words).toMatch(/no landing force/);
    force(g, { have: 2 });
    expect(M.answer(g, 'FRA', ask(g)).words).toMatch(/2 of the 3 corps it takes stand at/);
    expect(M.aimOf(g, 'FRA', 'GER')).toBeNull();
    force(g, { ashore: 0 });
    expect(M.answer(g, 'FRA', ask(g)).words).toMatch(/ashore at .* already/);
    force(g, { no: 'ships' });
    const a = M.answer(g, 'FRA', ask(g));
    expect(a.words).toMatch(/not the ships/);
    expect([a.yes, a.price]).toEqual([false, null]);
    expect(M.shake(g, 'FRA', ask(g), [])).toBeNull();
  });
  it('a note is good for the month after it, no longer', () => {
    const g = war();
    force(g);
    expect(M.landFoes(g, 'FRA')).toEqual(['GER']);
    g.turn += 2;
    expect(M.landFoes(g, 'FRA')).toEqual([]);
  });
  it('its force ready, it weighs the shore against the men; troops behind the beach make it dearer and less sure', () => {
    const free = war(), held = war();
    const to = force(free);
    force(held, { no: 'army near' });
    willing(free); willing(held);
    const a = M.answer(free, 'FRA', ask(free)), b = M.answer(held, 'FRA', ask(held));
    expect(M.aimOf(free, 'FRA', 'GER')?.id).toBe(to.id);
    expect(a.weighed.gets.some((w) => w.v > 0)).toBe(true);
    expect(a.weighed.gives.some((w) => /beaches/.test(w.t))).toBe(true);
    expect(b.weighed.sum).toBeLessThan(a.weighed.sum - 0.5);
    expect(b.trust.p).toBeLessThan(a.trust.p);
    expect(b.trust.why).toMatch(/behind the beaches/);
    if (a.yes) expect(a.words).toMatch(/Look for my ships by/);
  });
  it('an attack of the player\'s on the same enemy is worth more to it for a landing than for anything else', () => {
    const g = war();
    force(g);
    const mine: PledgeTerm = { kind: 'busy', enemy: 'GER', by: g.turn + 1 };
    expect(M.offerWorth(g, 'FRA', mine, ask(g))).toBeGreaterThan(M.offerWorth(g, 'FRA', mine) + 0.5);
  });
  it('one landing at a time, and it says so', () => {
    const g = war();
    force(g);
    promise(g);
    expect(M.answer(g, 'FRA', ask(g)).words).toBe('You have my word on that already.');
    expect(M.answer(g, 'FRA', [{ kind: 'land', enemy: 'ITA', by: g.turn + 6 }]).words).toMatch(/One landing at a time/);
  });
});

describe('Promised landings: what comes of them', () => {
  it('its own letter with the same offer is settled by the handshake; another offer of its stays', () => {
    const g = war();
    force(g);
    const B = M.council(g), goods: PledgeTerm = { kind: 'goods', good: 'pp', amt: 5, months: 3 };
    B.letters = [{ id: 70, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [goods], gives: ask(g) }, { id: 71, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [goods], gives: [{ kind: 'goods', good: 'sup', amt: 5, months: 3 }] }];
    promise(g);
    expect(B.letters!.map((l) => l.id)).toEqual([71]);
  });
  it('while the promise stands its staff keeps the plan for it, and not a month longer than a plan stands by itself', () => {
    const g = war();
    force(g);
    const v = promise(g);
    expect(v.last - v.made).toBe(M.MEETING.land.months);
    expect(planOn(g, 'FRA', 'GER')).toBe(false);
    g.turn++;
    force(g);
    willing(g);
    M.reweigh(g, 'FRA');
    expect(v.end).toBeUndefined();
    expect(planOn(g, 'FRA', 'GER')).toBe(true);
    const from = g.flags['st:plan:FRA:GER'];
    v.end = 'broken';
    g.turn++;
    M.reweigh(g, 'FRA');
    expect(g.flags['st:plan:FRA:GER']).toBe(from);
  });
  it('troops come ashore on that enemy\'s ground: the word is kept, thrown back or not, and the news says so once', () => {
    for (const taken of [true, false]) {
      const g = war();
      const to = force(g), v = promise(g);
      landedFor(g, ['FRA'], ['ITA'], to.id, true);
      landedFor(g, ['BEL'], ['GER'], to.id, true);
      expect(v.met).toBeUndefined();
      landedFor(g, ['FRA'], ['GER'], to.id, taken);
      expect(M.landingNow(g, v)).toMatch(taken ? /^It landed at .*\.$/ : /thrown back/);
      M.judge(g);
      expect(v.end).toBe('kept');
      expect(M.wordOf(g, 'FRA')).toEqual([1, 0]);
      expect(g.headlines.filter((h) => h.head === 'France kept its word to you')).toHaveLength(1);
    }
  });
  it('its force turned on another enemy: the book says on whom', () => {
    const g = war();
    force(g);
    const v = promise(g);
    noteSea(g, 'FRA', 0, null);
    expect(M.landingNow(g, v)).toMatch(/gone from the coast/);
    noteSea(g, 'FRA', 1, { foe: 'ITA', quay: quayOf(g).id, have: 3, need: 3 });
    expect(M.landingNow(g, v)).toMatch(/turned on Italy/);
  });
  it('peace with that enemy: the promise falls away, and nobody has broken a word', () => {
    const g = war();
    force(g);
    const v = promise(g), n = g.nations;
    n.FRA.atWar = n.FRA.atWar.filter((e) => e !== 'GER');
    n.GER.atWar = n.GER.atWar.filter((e) => e !== 'FRA');
    M.reweigh(g, 'FRA');
    expect(v.end).toBeUndefined();
    M.judge(g);
    expect(v.end).toBe('off');
    expect(M.wordOf(g, 'FRA')).toEqual([0, 0]);
  });
  it('a disloyal ally may never have meant it, unless its staff was planning that landing anyway', () => {
    const g = war();
    force(g);
    const v = promise(g), id = v.id;
    expect(v.own).toBeUndefined();
    M.readingOf(g, 'FRA').loyal = 0;
    const never = (own: boolean): number => {
      let n = 0;
      if (own) v.own = 1; else delete v.own;
      for (let k = 1; k <= 60; k++) { v.id = k; if (/never stood to gain much/.test(M.secondThoughts(g, v) ?? '')) n++; }
      v.id = id;
      return n;
    };
    expect(never(false)).toBeGreaterThan(5);
    expect(never(true)).toBe(0);
    const h = war();
    force(h);
    planFor(h, 'FRA', 'GER');
    expect(promise(h).own).toBe(1);
  });
  it('nobody comes in half a year: the word is broken, and its staff says what kept it', () => {
    const g = war();
    force(g);
    const v = promise(g);
    g.turn = v.last - 1;
    force(g, { no: 'army near' });
    M.judge(g);
    expect(v.end).toBeUndefined();
    g.turn = v.last;
    M.judge(g);
    expect(v.end).toBe('broken');
    expect(v.why).toMatch(/army close behind the beaches/);
    expect(g.headlines.some((h) => /promised a landing by sea against Germany, and none came/.test(h.text))).toBe(true);
    expect(M.wordOf(g, 'FRA')).toEqual([0, 1]);
  });
  it('a real landing goes through the same book: an ally\'s, and the player\'s own promise to keep an enemy busy', () => {
    const g = war();
    const v = promise(((): Game => { force(g); return g; })());
    // (An empty shore of Germany's within reach of a quay, for France and for Britain.)
    const own: Pledge = { id: 900, by: 'UK', to: 'FRA', kind: 'busy', deal: 900, made: g.turn, first: g.turn + 1, last: g.turn + 2, enemy: 'GER' };
    g.council!.pledges.push(own);
    const tryAt = (nat: string): Region | null => {
      g.nations[nat].sealift = Math.max(g.nations[nat].sealift, 4);
      const quays = g.regions.filter((r) => r.ctrl === nat && r.port && r.seas.length > 0);
      const men = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind === 'inf').slice(0, 1);
      for (const q of quays) for (const to of g.regions) {
        if (to.ctrl !== nat || to.id === q.id || !to.port || !to.seas.length || to.cap || to.units.some((u) => u.kind === 'fort')) continue;
        const was = to.units, ctrl = to.ctrl, back = men.map((c) => c.reg);
        to.units = []; to.ctrl = 'GER';
        const set = men.map((c): Corps => { g.regions[c.reg].units = g.regions[c.reg].units.filter((u) => u !== c); c.reg = q.id; q.units.push(c); c.ap = c.apMax; c.supplied = true; c.str = c.org = 1; return c; });
        if (whyNotLand(g, set, to) === null && landCorps(g, set, to).ok) return to;
        for (const [k, c] of set.entries()) { q.units = q.units.filter((u) => u !== c); c.reg = back[k]; g.regions[back[k]].units.push(c); }
        to.units = was; to.ctrl = ctrl;
      }
      return null;
    };
    const a = tryAt('FRA'), b = tryAt('UK');
    expect(a, 'France finds a shore').not.toBeNull();
    expect(b, 'Britain finds a shore').not.toBeNull();
    expect([v.met, v.at]).toEqual([1, a!.id]);
    expect([own.met, own.at]).toEqual([1, b!.id]);
    M.judge(g);
    expect([v.end, own.end]).toEqual(['kept', 'kept']);
  });
});

describe('Promised landings: on the screens', () => {
  it('a sixth ask with a country to pick, a telegram, the shore its staff looks at, and a line in the book', () => {
    const g = war();
    const to = force(g);
    willing(g);
    let v = tableAct(g, 'table:word:FRA', true);
    expect(v.asks).toHaveLength(6);
    const b = v.asks.find((x) => x.act === 'table:ask:land')!;
    expect(b.ok).toBe(true);
    v = tableAct(g, b.act, true);
    expect(v.whereHead).toBe('WHOM');
    expect(v.where.map((x) => x.act)).toEqual(['table:foe:GER']);
    expect(v.when).toEqual([]);
    expect(v.plans[0].region).toBe(to.id);
    expect(v.wire!.text.length).toBeGreaterThan(10);
    if (!v.main) v = tableAct(g, 'table:lay:favor,-1,,0,0', true);
    expect(v.main).not.toBeNull();
    v = tableAct(g, 'table:agree', true);
    expect(v.open).toBe('book');
    const p = v.promises.find((x) => /Lands by sea against Germany/.test(x.text))!;
    expect(p.text).toMatch(/Its force stands ready at/);
    expect(p.badge).toMatch(/^BY /);
    expect(JSON.stringify(v)).not.toMatch(/undefined|NaN/);
  });
  it('an ally without a force has the button, shut, with the reason', () => {
    const g = war();
    const b = tableAct(g, 'table:word:FRA', true).asks.find((x) => x.act === 'table:ask:land')!;
    expect(b.ok).toBe(false);
    expect(b.tip).toMatch(/no landing force/);
  });
  it('at the meeting: an ally whose force stands ready can keep the enemy busy by a landing, or put its shore on the map', () => {
    const g = war();
    const to = force(g);
    willing(g);
    g.nations.UK.pc = 50;
    expect(T.couldDo(g, 'FRA').land).toEqual(['GER']);
    expect(T.shoreOf(g, 'FRA')?.id).toBe(to.id);
    expect(T.openMeeting(g, ['FRA'])).toBeNull();
    const m = T.meetingNow(g)!;
    m.plans = [{ by: 'FRA', at: to.id, enemy: 'GER', month: g.turn + 2 }]; m.on = 0;
    if (M.blowAt(g, 'FRA', to.id)) return;
    expect(T.settle(g, 0)).toBeNull();
    expect(T.askOf(g, 'FRA', 'main')).toMatchObject({ kind: 'land', enemy: 'GER' });
    expect(T.askOf(g, 'FRA', 'pin')?.kind).not.toBe('land');
  });
});

// (The newcomer's playtest, 26 December 2026: America by hand, December 1941. Britain wrote "Open a second front: land on
// the Riviera in February, and I will attack Asmara the same month." The landing card for the Riviera that month: "This
// landing will fail", odds of 0.3 to 1, and "within three months the enemy can bring about 37 divisions ... you would have
// about 4". The letter had AGREE and TURN DOWN and no word of it: a yes cost three corps, or his word.)
describe('A landing asked of the player: nothing his own staff calls hopeless', () => {
  const asks = (g: Game): string[] => M.wantsOfYou(g, 'FRA').filter((x) => x.kind === 'strike').map((x) => g.regions[x.at!].name);
  const letter = (g: Game, at: number): AllyLetter => ({ id: 1, nat: 'FRA', turn: g.turn, until: g.turn + 1, asks: [{ kind: 'strike', at, enemy: 'GER', by: g.turn + 3 }], gives: [{ kind: 'busy', enemy: 'GER', by: g.turn + 3 }] });
  /** Germany with its army gone but for the corps in front of France, and (`held`) the two that hold the shore. */
  function thin(held: boolean): { g: Game; shore: Region } {
    const g = war(), shore = g.byName['Schleswig-Holstein'];
    const front = new Set(g.regions.filter((r) => r.ctrl === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'FRA')).map((r) => r.id));
    for (const c of [...g.corps]) if (c.nat === 'GER' && !c.dead && c.kind !== 'fort' && !front.has(c.reg) && (!held || c.reg !== shore.id)) removeCorps(g, c);
    return { g, shore };
  }
  it('his staff reads the landing as his landing card does: the force on the quay, the beach, and three months on', () => {
    const g = war(), shore = g.byName['Schleswig-Holstein'];
    // (Britain's three corps in London could sail for it; Germany's whole army is within reach of it.)
    expect(M.placesOfMine(g)).toContain(shore.id);
    expect(M.landingRead(g, shore.id)).toEqual({ take: 0, after: 'lost', corps: 3 });
    expect(M.fairLanding(g, shore.id)).toBe(false);
    expect(M.landingRead(g, g.byName['Paris'].id)).toBeNull();
    const before = saveGame(g);
    M.landingRead(g, shore.id); M.staffOn(g, letter(g, shore.id));
    expect(saveGame(g)).toBe(before);
  });
  it('a shore two corps hold, where he sees no large army: it was asked for, and is not', () => {
    const { g, shore } = thin(true);
    expect(shore.units.filter((c) => c.nat === 'GER' && !c.dead)).toHaveLength(2);
    expect(M.landingRead(g, shore.id)).toEqual({ take: 0, after: 'even', corps: 3 });
    expect(asks(g)).toEqual([]);
    expect(M.staffOn(g, letter(g, shore.id))).toBe('Your staff gives the three corps on your quay no chance to take Schleswig-Holstein today.');
  });
  it('the same shore empty, and nobody near who could throw him out: it is asked for, and AGREE says what his staff makes of it', () => {
    const { g, shore } = thin(false);
    expect(M.landingRead(g, shore.id)).toEqual({ take: 1, after: 'holds', corps: 3 });
    expect(asks(g)).toEqual(['Schleswig-Holstein']);
    const l = letter(g, shore.id);
    expect(M.letterWords(g, l)).toMatch(/^Open a second front: land at Schleswig-Holstein in /);
    expect(M.staffOn(g, l)).toBe('Your staff is sure the three corps on your quay could take Schleswig-Holstein today, and would expect to hold it.');
    // (On the letter's own button, after what a yes means.)
    M.council(g).letters = [l];
    const row = tableAct(g, 'table:book', true).letters.find((x) => x.id === 1)!;
    expect(row.buttons[0]).toMatchObject({ label: 'AGREE', tip: 'You shake hands on it. Your staff is sure the three corps on your quay could take Schleswig-Holstein today, and would expect to hold it.' });
    expect(row.buttons[1].tip).toBe('It bears no grudge.');
    // (Goods it asks for are no matter for his staff.)
    expect(M.staffOn(g, { ...l, asks: [{ kind: 'goods', good: 'oil', amt: 2, months: 6 }] })).toBe('');
  });
  it('a landing asked for that his staff gives no fair chance any more is taken back, and the letter says which test the shore fails', () => {
    // (A pretend Britain read "Open a second front: land at Narvik in March" in the news and, in the letter itself the same
    // day, "The war has moved on, and your army can no longer come at it." Germany had moved before Britain's turn: the
    // beach was as empty as before, and Britain's staff no longer expected a force landed there to last three months.)
    const fair = thin(false);
    expect(M.askGone(fair.g, letter(fair.g, fair.shore.id))).toBeNull();
    // The beach is held now.
    const held = thin(true);
    expect(M.askGone(held.g, letter(held.g, held.shore.id))).toBe('I asked for your landing at Schleswig-Holstein. Your own staff no longer gives a landing there a fair chance. Forget what I asked.');
    // The beach is empty, and Germany's army stands within reach of it.
    const g = war(), shore = g.byName['Schleswig-Holstein'];
    for (const c of [...shore.units]) if (c.nat === 'GER' && c.kind !== 'fort') removeCorps(g, c);
    expect(M.landingRead(g, shore.id)).toEqual({ take: 1, after: 'lost', corps: 3 });
    const l = { ...letter(g, shore.id), due: 1 as const };
    const words = 'I asked for your landing at Schleswig-Holstein. Your own staff would no longer expect a force landed there to be still ashore three months on. Forget what I asked. You still owe me the favor.';
    expect(M.askGone(g, l)).toBe(words);
    expect(M.letterWords(g, l)).toBe(words);
    // (No force of his on a quay that could sail for it: the old words.)
    for (const c of [...g.corps]) if (c.nat === 'UK' && !c.dead && c.kind !== 'fort') removeCorps(g, c);
    expect(M.askGone(loadGame(saveGame(g))!, l)).toBe('I asked for your attack on Schleswig-Holstein. The war has moved on, and your army can no longer come at it. Forget what I asked. You still owe me the favor.');
  });
});
