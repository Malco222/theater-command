// Landings promised at one shore of the Pacific (release 2; Brian, 25 December 2026: "to coordinate moves and attacks?",
// "who will do what", "the ally will always look out for their best interest", "you can't alway trust what they agree to").
// The third piece of the war meetings: src/campaign/meeting.ts (shoreNow, shoresFor, askedShore), pledges.ts (noteShores,
// swornShores) and the lines of ai.ts hop that read them. In the Pacific a computer country's staff has a list of shores and
// lands on the richest it can reach. The gate: with the meetings' switch off nothing is written and nobody lands elsewhere;
// with it on the staff notes what keeps a force from a shore and lands where it would have landed; and a promise moves one
// shore to the head of its list, and does nothing else: force, ships, sky and danger are asked as ever.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { beforeAll, describe, expect, it } from 'vitest';
import { hop, hopWatch } from '../src/campaign/ai';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import * as M from '../src/campaign/meeting';
import * as T from '../src/campaign/meetingtable';
import { landedFor, noteShores, openPledges, swornShores } from '../src/campaign/pledges';
import { hopAims } from '../src/campaign/pacific';
import type { Game, Pledge, Region, ShoreWord } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { tableAct } from '../unreal/TheaterCommand/Rules/war-table';

let first: string;
beforeAll(() => {
  const g = startOpen(createGame(3, 'UK'));
  for (const [a, b] of [['UK', 'JAP'], ['USA', 'JAP'], ['USA', 'GER']]) if (!atWar(g, a, b)) declareWar(g, a, b);
  g.turn = 40;
  for (const c of g.corps) if (c.nat === 'USA') c.hold = false;
  first = saveGame(g);
}, 120_000);

/** Britain's seat, America its ally at war with Japan: one corps each at Pearl Harbor and Guam, and the Philippine Army at Manila. */
function war(meet = true): Game { const g = loadGame(first)!; if (meet) M.setMeeting(g, true); return g; }
/** The same on a sea without the enemy's fleets, with ships for three landings: nothing keeps the forces at Pearl Harbor, Guam and Manila. */
function calm(meet = true): Game { const g = war(meet); g.fleets = g.fleets.filter((f) => f.nat !== 'JAP'); g.nations.USA.sealift = 3; return g; }
const id = (g: Game, name: string): number => g.byName[name].id;
/** What the American staff notes of a shore. */
const note = (g: Game, at: Record<string, Partial<ShoreWord>>): void => noteShores(g, 'USA', Object.fromEntries(Object.entries(at).map(([n, s]) => [id(g, n), { quay: id(g, 'Guam'), n: 1, no: 'risk', risk: 40, ...s } as ShoreWord])));
/** An America that has nothing to fear and is a friend: what it says turns on the shore alone. */
const willing = (g: Game): void => { const R = M.readingOf(g, 'USA'); R.fear = 0; R.loyal = 1; };
function promise(g: Game, name: string): Pledge {
  note(g, { [name]: {} });
  willing(g);
  const x = [M.shoreAsk(g, id(g, name))], a = M.answer(g, 'USA', x);
  expect(M.shake(g, 'USA', x, a.yes ? [] : a.price ?? []), a.words).not.toBeNull();
  return openPledges(g, 'USA').find((v) => v.kind === 'land' && v.at === id(g, name))!;
}
/** The American staff's own landings of a month: where it went, and from where. */
function sails(g: Game): string[] {
  const out: string[] = [];
  hopWatch.tell = (e) => { if (e.kind === 'land') out.push(`${e.from.name} > ${e.to.name}`); };
  try { hop(g, 'USA', null); } finally { hopWatch.tell = null; }
  return out;
}

describe('Promised shores: the switch', () => {
  it('off: the staff notes nothing, nothing can be asked, and the message has no such line', () => {
    const g = war(false);
    expect(sails(g).length).toBeGreaterThan(0);
    expect(g.council).toBeUndefined();
    note(g, { Truk: {} });
    expect(M.shoresFor(g, 'USA')).toEqual([]);
    expect(M.shoreNow(g, 'USA', id(g, 'Truk'))).toBeNull();
    expect(tableAct(war(), 'table:word:USA', true).asks.map((a) => a.act)).not.toContain('table:ask:land');
  });
  it('on, with nothing promised: the staff lands where it lands with it off, and tells what kept it from the rest', () => {
    const off = war(false), on = war();
    expect(sails(on)).toEqual(sails(off));
    expect(hopAims(on, 'USA').map((a) => a.to.id)).toEqual(hopAims(off, 'USA').map((a) => a.to.id));
    expect(on.corps.map((c) => [c.id, c.reg, c.dead])).toEqual(off.corps.map((c) => [c.id, c.reg, c.dead]));
    const S = on.council!.shores!.USA;
    expect(S.turn).toBe(on.turn);
    expect(Object.keys(S.at).length).toBeGreaterThan(0);
    for (const [k, s] of Object.entries(S.at)) {
      expect(on.regions[Number(k)].ctrl).toBe('JAP');
      expect(on.regions[s.quay].port).toBeTruthy();
      expect(['lift', 'sea', 'air', 'risk', 'cut', 'other']).toContain(s.no);
      if (s.no === 'risk') expect(s.risk).toBeGreaterThan(0);
    }
    delete on.council;
    delete on.flags.warmeeting;
    expect(saveGame(on)).toBe(saveGame(off));
  });
  it('the notes and the promise come through a save', () => {
    const g = war();
    const v = promise(g, 'Saipan');
    const h = loadGame(saveGame(g))!;
    expect(h.council!.shores).toEqual(g.council!.shores);
    expect(openPledges(h, 'USA').find((x) => x.id === v.id)).toMatchObject({ kind: 'land', named: 1, at: id(g, 'Saipan') });
    expect([...swornShores(h, 'USA')]).toEqual([id(g, 'Saipan')]);
  });
});

describe('Promised shores: what the staff does', () => {
  it('the shore promised comes first in its list, and nothing else changes', () => {
    const free = sails(calm());
    expect(free.find((x) => x.startsWith('Guam'))).toBeDefined();
    expect(free).not.toContain('Guam > Saipan');
    const g = calm();
    const v = promise(g, 'Saipan');
    const bound = sails(g);
    expect(bound).toContain('Guam > Saipan');
    expect(bound.filter((x) => !x.startsWith('Guam'))).toEqual(free.filter((x) => !x.startsWith('Guam')));
    expect(v.met).toBe(1);
    M.judge(g);
    expect(v.end).toBe('kept');
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/kept its word to you: its troops landed at Saipan/);
  });
  it('a shore set aside for its closed sea keeps its place while it is promised', () => {
    const shut = (g: Game, n: string): void => { g.flags[`st:hopOff:USA:${id(g, n)}`] = g.turn; };
    const named = (g: Game): number[] => { sails(g); return hopAims(g, 'USA').map((a) => a.to.id); };
    const plain = war(), at = named(plain)[0];
    expect(at).toBeDefined();
    const name = plain.regions[at].name;
    const g = war();
    shut(g, name);
    expect(named(g)).not.toContain(at);
    const h = war();
    promise(h, name);
    shut(h, name);
    expect(named(h)).toContain(at);
  });
  it('it sails no sooner for a promise than its tests allow', () => {
    // (The enemy's fleet is about: the crossing from Guam is over the staff's limit, promise or no.)
    const g = war(), v = promise(g, 'Saipan');
    expect(sails(g).filter((x) => x.startsWith('Guam'))).toEqual([]);
    expect(v.met).toBeUndefined();
    expect(M.shoreNow(g, 'USA', v.at!)).toMatchObject({ no: 'risk', quay: id(g, 'Guam') });
    expect(M.landingNow(g, v)).toMatch(/1 corps stands ready at Guam\. It says: "The crossing is too dangerous yet, above all off the Marianas: \d+ in 100/);
    // (And with no troops there at all, it says that.)
    for (const c of g.corps) if (c.nat === 'USA') c.hold = true;
    sails(g);
    expect(M.landingNow(g, v)).toMatch(/no force within reach/);
  });
  it('ships all out: it tells of the shore it would have gone for next, and that the ships are what it lacks', () => {
    const g = calm();
    g.nations.USA.sealift = 2;
    expect(sails(g)).toHaveLength(2);
    expect(Object.values(g.council!.shores!.USA.at).map((s) => s.no)).toEqual(['lift']);
  });
});

describe('Promised shores: what an ally says', () => {
  const said = (g: Game, name: string): M.Answer => { willing(g); return M.answer(g, 'USA', [M.shoreAsk(g, id(g, name))]); };
  it('a shore its staff had no force for, a place without a shore, a holder it has no war with: it says so, and promises nothing', () => {
    const g = war();
    note(g, { Truk: {} });
    expect(said(g, 'Saipan')).toMatchObject({ yes: false, price: null });
    expect(said(g, 'Saipan').words).toMatch(/no force within reach of Saipan/);
    expect(said(g, 'Berlin').words).toMatch(/no shore to land on/);
    expect(said(g, 'Rome').words).toMatch(/not at war/);
    expect(M.shake(g, 'USA', [M.shoreAsk(g, id(g, 'Saipan'))], [])).toBeNull();
  });
  it('it names what stands in the way, and the player reads what has to change', () => {
    const words: Record<string, [RegExp, RegExp]> = { lift: [/ships are out/, /ships are out with other troops/], risk: [/above all in the Philippine Sea: 37 in 100/, /above all in the Philippine Sea\. It sails once it is safer/], cut: [/close the sea behind my men/, /cut its men off/] };
    for (const [no, [its, his]] of Object.entries(words)) {
      const g = war();
      note(g, { Truk: { no: no as ShoreWord['no'], risk: undefined, ...(no === 'risk' ? { risk: 37, zone: g.seas.findIndex((s) => s.name === 'Philippine Sea') } : {}) } });
      expect(M.keepsFrom(g, M.shoreNow(g, 'USA', id(g, 'Truk'))!), no).toMatch(its);
      const a = said(g, 'Truk');
      expect(a.weighed.stop, no).toBeNull();
      expect(a.trust.why, no).toMatch(his);
    }
  });
  it('a shore the enemy shuts it out of: not yet, and it says what has to go first; the others come before it', () => {
    const g = war(), zone = g.seas.findIndex((s) => s.name === 'Philippine Sea');
    g.byName['Davao'].ctrl = 'JAP';
    note(g, { Davao: { no: 'sea', zone, n: 2 }, Truk: { no: 'air' }, Saipan: {} });
    expect(said(g, 'Davao')).toMatchObject({ yes: false, price: null, words: 'Not yet. Their fleet shuts the Philippine Sea. Drive it off, and ask me again: 2 corps of mine lie ready at Guam.' });
    expect(said(g, 'Truk')).toMatchObject({ yes: false, price: null, words: 'Not yet. Their fighters hold the sky over Truk. Win it, and ask me again: 1 corps of mine lies ready at Guam.' });
    expect(M.shake(g, 'USA', [M.shoreAsk(g, id(g, 'Davao'))], [])).toBeNull();
    expect(M.shoresFor(g, 'USA', 1)).toEqual([id(g, 'Saipan')]);
    expect(T.couldDo(g, 'USA').shores).toEqual([id(g, 'Saipan')]);
    // (Promised while the way was open, it stands when the way is shut later: it is weighed again without that.)
    note(g, { Davao: {} });
    const x = [M.shoreAsk(g, id(g, 'Davao'))], a = said(g, 'Davao');
    expect(M.shake(g, 'USA', x, a.yes ? [] : a.price ?? [])).not.toBeNull();
    note(g, { Davao: { no: 'sea', zone } });
    const v = openPledges(g, 'USA')[0];
    expect(M.secondThoughts(g, v)).toBeNull();
    expect(M.landingNow(g, v)).toMatch(/It says: "Their fleet shuts the Philippine Sea\."/);
  });
  it('one it would not do with the way open either: the plain no', () => {
    const g = war();
    note(g, { Truk: { no: 'sea' } });
    const R = M.readingOf(g, 'USA');
    R.fear = 1; R.loyal = 0;
    expect(M.answer(g, 'USA', [M.shoreAsk(g, id(g, 'Truk'))])).toMatchObject({ yes: false, price: null, words: expect.stringMatching(/^No\. /) });
  });
  it('it looks after itself: land of its own is worth more to it, and it says where it would sooner go', () => {
    const g = war();
    g.byName['Davao'].ctrl = 'JAP';
    note(g, { Davao: {}, Saipan: {} });
    const home = said(g, 'Davao'), far = said(g, 'Saipan');
    expect(home.weighed.sum).toBeGreaterThan(far.weighed.sum);
    expect(home.weighed.gets[0]).toMatchObject({ say: 'Davao is ours. I want it back.' });
    expect(far.weighed.gives.map((x) => x.t)).toContain('Gives up Davao, which it wants more');
    expect(home.weighed.gives.some((x) => x.t.startsWith('Gives up'))).toBe(false);
  });
  it('two shores can be promised, each by its name, and the same one not twice', () => {
    const g = war();
    note(g, { Truk: {}, Saipan: {}, Palau: {} });
    willing(g);
    const deal = (n: string): number | null => { const x = [M.shoreAsk(g, id(g, n))], a = M.answer(g, 'USA', x); return M.shake(g, 'USA', x, a.yes ? [] : a.price ?? []); };
    expect(deal('Truk')).not.toBeNull();
    expect(deal('Truk')).toBeNull();
    expect(said(g, 'Truk').words).toMatch(/already/i);
    expect(deal('Saipan')).not.toBeNull();
    expect(swornShores(g, 'USA').size).toBe(2);
    expect(deal('Palau')).toBeNull();
  });
});

describe('Promised shores: how a promise ends', () => {
  it('only a landing at that shore keeps it, thrown back or not', () => {
    const g = war(), v = promise(g, 'Saipan');
    landedFor(g, ['USA'], ['JAP'], id(g, 'Truk'), true);
    expect(v.met).toBeUndefined();
    landedFor(g, ['AUS'], ['JAP'], id(g, 'Saipan'), true);
    expect(v.met).toBeUndefined();
    landedFor(g, ['USA'], ['JAP'], id(g, 'Saipan'), false);
    expect(v).toMatchObject({ met: 1, lost: 1 });
    M.judge(g);
    expect(v.end).toBe('kept');
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/thrown back into the sea/);
  });
  it('a friend takes it first: nobody broke a word, and the player reads who has it', () => {
    const g = war(), v = promise(g, 'Saipan');
    g.byName['Saipan'].ctrl = 'FRA';
    M.reweigh(g, 'USA');
    M.judge(g);
    expect(v.end).toBe('off');
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/France took Saipan first/);
  });
  it('the last month goes by without a landing: the word is broken, and the player reads what kept the force away', () => {
    const g = war(), v = promise(g, 'Saipan');
    expect(v.last).toBe(g.turn + M.MEETING.land.months);
    g.turn = v.last;
    noteShores(g, 'USA', { [v.at!]: { quay: id(g, 'Guam'), n: 1, no: 'air' } });
    M.judge(g);
    expect(v.end).toBe('broken');
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/Its force lay ready at Guam\. It says: "Their fighters hold the sky/);
  });
});

describe('Promised shores: its men stay to guard an island they took', () => {
  // (Told by ai.ts hop where a taken island keeps a guard, islekeep.ts: tests/war-shore-guard-r2.test.ts once both are in.)
  it('while the word stands: the line of the promise says who could sail, and why they stay', () => {
    const g = war(), v = promise(g, 'Saipan');
    note(g, { Saipan: { no: 'guard', risk: undefined, n: 2 } });
    expect(M.landingNow(g, v)).toBe('2 corps could sail for it from Guam. It says: "My men there guard an island we took. They stay until others relieve them."');
    expect(M.weigh(g, 'USA', [M.shoreAsk(g, v.at!)], [], { running: true }).gives.map((x) => x.t)).not.toContain('A dangerous crossing');
    expect(M.secondThoughts(g, v)).toBeNull();
  });
  it('in the last month it breaks the word, and the player reads the same; asked again at once, it says when to ask', () => {
    const g = war(), v = promise(g, 'Saipan');
    g.turn = v.last;
    note(g, { Saipan: { no: 'guard', risk: undefined } });
    M.judge(g);
    expect(v.end).toBe('broken');
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/Its men stayed at Guam\. It says: "My men there guard an island we took\./);
    willing(g);
    const a = M.answer(g, 'USA', [M.shoreAsk(g, v.at!)]);
    expect(a).toMatchObject({ yes: false, price: null });
    expect(a.words).toBe('Not yet. My men at Guam guard an island we took. Ask me again once others have relieved them.');
    expect(a.trust.p).not.toBeNaN();
  });
});

describe('Promised shores: the table and the message', () => {
  it('the message names the shores, and a click on the map asks for one', () => {
    const g = war();
    note(g, { Truk: {}, Saipan: {} });
    willing(g);
    let v = tableAct(g, 'table:word:USA', true);
    v = tableAct(g, 'table:ask:land', true);
    expect(v.asks).toHaveLength(6);
    expect(v.where.map((b) => b.act).sort()).toEqual([`table:at:${id(g, 'Truk')}`, `table:at:${id(g, 'Saipan')}`].sort());
    v = tableAct(g, `table:at:${id(g, 'Saipan')}`, true);
    expect(v.where.find((b) => b.on)?.label).toBe('Saipan');
    expect(v.plans[0]).toMatchObject({ region: id(g, 'Saipan'), from: id(g, 'Guam') });
    expect(v.wire?.text).toBeTruthy();
    // A place it has no force for stays named, and it says so; a place of nobody the player fights is refused.
    v = tableAct(g, `table:at:${id(g, 'Tokyo')}`, true);
    expect(v.wire?.text).toMatch(/no force within reach of Tokyo/);
    v = tableAct(g, `table:at:${id(g, 'Rome')}`, true);
    expect(v.note).toMatch(/not at war/);
  });
  it('at the table it puts its shore on the map, takes the landing on itself, and says what would help', () => {
    const g = war();
    g.byName['Davao'].ctrl = 'JAP';
    note(g, { Davao: { no: 'cut' }, Truk: {} });
    willing(g);
    expect(T.couldDo(g, 'USA').shores).toContain(id(g, 'Davao'));
    expect(T.shoreOf(g, 'USA')?.name).toBe('Davao');
    expect(T.landingAt(g, 'USA', id(g, 'Davao'))).toMatchObject({ kind: 'land', at: id(g, 'Davao'), enemy: 'JAP' });
    expect(T.landingAt(g, 'USA', id(g, 'Saipan'))).toBeNull();
    g.nations.UK.pc = 60;
    tableAct(g, 'table:meet', true);
    let v = tableAct(g, 'table:call', true);
    const m = T.meetingNow(g)!;
    expect(m.who).toContain('USA');
    T.putPlan(g, id(g, 'Davao'));
    const k = m.plans.findIndex((p) => p.at === id(g, 'Davao'));
    expect(k).toBeGreaterThanOrEqual(0);
    v = tableAct(g, `table:settle:${k}`, true);
    expect(T.askOf(g, 'USA', 'main')).toMatchObject({ kind: 'land', at: id(g, 'Davao') });
    expect(T.askOf(g, 'USA', 'pin')).toMatchObject({ kind: 'land', at: id(g, 'Truk') });
    expect(v.columns.find((c) => c.name === 'United States')?.jobs.length).toBeGreaterThan(1);
  });
});
