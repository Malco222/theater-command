// A convoy's night in the 3D game (Rules/convoy-bridge.ts, src/battle/convoy/desk.ts): opened on the battle bridge's
// shared clock as the wolf pack or as the escorts, told in a recorded night's names on the scene's field, ordered from
// the order desk, run at the night's own pace, and ended with its after card.
import { afterEach, describe, expect, it } from 'vitest';
import { NIGHT_FIELD, NIGHT_HAND, NIGHT_UNFOUGHT, PACE, PIECE_ORDERS, PLAN_ROWS, STAFF_LEAST, STAFF_NIGHTS, staffCount } from '../src/battle/convoy/desk';
import { CONVOY_PRACTICE, convoyPracticeTicket } from '../src/battle/convoy';
import { convoyNightsAhead } from '../src/battle/convoy/handoff';
import { SCREEN_WORDS } from '../src/battle/convoy/sim';
import { createGame } from '../src/campaign/game';
import { convoyField } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { convoyNightTicket, convoyOffer, convoyWhy } from '../unreal/TheaterCommand/Rules/convoy-bridge';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
afterEach(() => { convoyField.fought = undefined; });

/** The open night run to its end at a table's pace: every view's events kept, and each state its end went through. */
function runOut(): { views: number; events: any[]; last: any; ends: string[]; early: unknown[] } {
  TC().convoyPace({ quiet: 3600, tense: 3600, run: 3600, scene: 3600 });
  TC().battleSpeed(4);
  const events: any[] = [], ends: string[] = [], early: unknown[] = [];
  let v = TC().battleView(), views = 0;
  while (!v.over && views++ < 20000) {
    v = TC().battleTick(0.25); events.push(...v.events);
    if (ends[ends.length - 1] !== v.convoy.end) { ends.push(v.convoy.end); if (v.convoy.end !== 'over') early.push(TC().battleEnd()); }
  }
  return { views, events, last: v, ends, early };
}

/** A grand campaign with the convoy battle on, at this seat's first month of orders (tests/convoy-hook-r2.test.ts). */
function seat(nat: string, seed = 1): Game {
  const g = startOpen(createGame(seed, nat));
  g.flags.convoyBattle = 1;
  let guard = 0;
  while (!humanUp(g) && guard++ < 200) stepAI(g);
  beginHuman(g);
  return g;
}

describe('what can be picked', () => {
  it('five set nights, either side, seven navies, the escorts\' three kits', () => {
    const o = convoyOffer();
    expect(o.nights.map((n) => n.key)).toEqual(['first-pack', 'radar', 'winter', 'trained', 'hunted']);
    expect(o.nights.map((n) => [n.boats, n.escorts])).toEqual([[6, 4], [8, 6], [12, 7], [15, 9], [6, 12]]);
    expect(o.roles.map((r) => r.key)).toEqual(['att', 'def']);
    expect(o.navies.map((n) => n.id)).toEqual(['GER', 'UK', 'USA', 'ITA', 'JAP', 'FRA', 'SOV']);
    expect(o.navies.find((n) => n.id === 'JAP')).toMatchObject({ name: 'Japan', adj: 'Japanese' });
    expect(o.kit.map((k) => k.key)).toEqual(['radar', 'hedgehog', 'groups']);
    expect(TC().convoyOffer()).toEqual(o);
  });

  it('a spec makes a smart night of two navies, by what each brings and never by a year', () => {
    const t = convoyNightTicket({ role: 'att', boats: 9, escorts: 5, radar: true, pack: 'JAP', guard: 'USA', month: 6 })!;
    expect(t.place.smart).toBe(true);
    expect(t.att).toMatchObject({ nat: 'JAP', adj: 'Japanese', human: true });
    expect(t.def).toMatchObject({ nat: 'USA', adj: 'American', human: false });
    expect(t.place.fleets.map((f) => [f.side, f.n])).toEqual([['att', 9], ['def', 5]]);
    expect(t.place.kit.USA).toEqual({ asdic: true, radar: true, hedgehog: false, groups: false });
    // (the same boats and escorts in another year are the same night but for the moon and the hours of dark)
    const a = convoyNightTicket({ role: 'def', night: 'radar', seed: 3, year: 1940 })!, b = convoyNightTicket({ role: 'def', night: 'radar', seed: 3, year: 1944 })!;
    expect(a.place.kit).toEqual(b.place.kit);
    expect(a.place.fleets).toEqual(b.place.fleets);
    // (and 'smart: false' is the night as it was)
    expect(convoyNightTicket({ role: 'def', night: 'radar', smart: false })!.place.smart).toBeUndefined();
  });

  it('refuses what cannot be fought, and says why', () => {
    expect(TC().convoyNightStart({ role: 'att', pack: 'UK', guard: 'UK' })).toBeNull();
    expect(TC().convoyWhy()).toBe('The pack and the escorts must be of two navies.');
    expect(convoyNightTicket({ role: 'def', night: 'midsummer' } as never)).toBeNull();
    expect(convoyWhy()).toBe('There is no such night.');
    expect(convoyNightTicket({} as never)).toBeNull();
    expect(convoyWhy()).toBe('Pick a side: the wolf pack or the escorts.');
    expect(convoyNightTicket({ role: 'def', guard: 'SUI' })).toBeNull();
    // (numbers out of the run are brought into it, never refused)
    expect(convoyNightTicket({ role: 'def', boats: 99, escorts: 0, ships: 500 })!.place).toMatchObject({ ships: 60, fleets: [{ n: 20 }, { n: 1 }] });
  });
});

describe('a night opened', () => {
  it('answers a field, a head, a look and a view, in a recorded night\'s names', () => {
    const out = TC().convoyNightStart({ role: 'def', night: 'radar', seed: 7 });
    expect(Object.keys(out)).toEqual(['field', 'head', 'look', 'view']);
    expect(out.field).toEqual({ size: 30000, edge: 5000, zoneName: 'Western Approaches', convoy: true, smart: true });
    expect(out.head).toMatchObject({ title: 'Radar on the escorts', role: 'def', smart: true, att: { nat: 'GER', adj: 'German', human: false, boats: 8 }, def: { nat: 'UK', adj: 'British', human: true, escorts: 6, ships: 44 } });
    expect(out.head.lines[0]).toBe('Eight boats against six escorts and 44 merchant ships.');
    expect(out.head.lines[2]).toBe('The escorts have sonar and radar that finds a boat on the surface in the dark.');
    expect(out.head.lines.at(-1)).toMatch(/^You command the escorts/);
    const L = out.look;
    for (const k of ['size', 'edge', 'zoneName', 'title', 'date', 'when', 'lat', 'lon', 'att', 'def', 'classes', 'torp', 'light', 'night', 'subs', 'dc', 'kit', 'wind', 'window']) expect(L, k).toHaveProperty(k);
    expect(L.window).toMatchObject({ from: 0, live: true, shift: { x: 15000, y: 5000 } });
    expect(L.window.to).toBe(out.view.limit);
    expect(L.desk.pace).toEqual(PACE);
    expect(L.desk.plan).toEqual(JSON.parse(JSON.stringify(PLAN_ROWS.def)));
    expect(L.desk.orders.map((o: any) => o.key)).toEqual(PIECE_ORDERS.dd.map((o) => o.key));
    // The view: the convoy at the field's middle, every piece whole, the desk's own beside them.
    const v = out.view;
    for (const k of ['t', 'limit', 'speed', 'units', 'balance', 'events', 'zones', 'ai', 'over', 'me', 'contact', 'lost', 'broken', 'lastSeen', 'convoy']) expect(v, k).toHaveProperty(k);
    expect(v.me).toBe('def');
    expect(v.speed).toBe(0);
    const mv = v.units.filter((u: any) => u.kind === 'mv');
    expect(mv.length).toBe(44);
    // (the middle of its columns: 44 ships in nine columns of five leave one place empty)
    const mid = (k: 'x' | 'y') => (Math.min(...mv.map((u: any) => u[k])) + Math.max(...mv.map((u: any) => u[k]))) / 2;
    expect(mid('x')).toBe(NIGHT_FIELD.size / 2);
    expect(mid('y')).toBe(NIGHT_FIELD.size / 2);
    expect(v.convoy.at).toMatchObject({ x: 15000, y: 15000, course: 0, speed: 3.6 });
    for (const u of v.units) for (const k of ['id', 'side', 'kind', 'name', 'nat', 'x', 'y', 'face', 'state', 'act', 'speed', 'loop', 'extra']) expect(u, k).toHaveProperty(k);
    expect(v.units.some((u: any) => u.kind === 'ss')).toBe(false); // (no boat is found yet: his side sees none)
    expect(v.convoy).toMatchObject({ smart: true, pace: { tempo: 'quiet', rate: 600, speed: 0 }, score: { sunk: 0, ships: 44, boatsLost: 0, boats: 8, escortsLost: 0, escorts: 6 }, plan: { by: 'staff', picked: { screen: 'balanced' }, go: false, staff: false } });
    expect(v.convoy.plan.note).toBe(`Your staff's plan. ${SCREEN_WORDS.balanced} None is away now.`);
    expect(Object.keys(v.convoy.pieces).length).toBe(6);
    expect(v.convoy.pieces[v.units.find((u: any) => u.kind === 'dd').id]).toEqual({ line: 'On its station.', brief: 'On station', tone: 'calm', no: { free: 'It follows the plan already.' } });
    expect(v.convoy.dark.words).toMatch(/^(\w+ hours?)( and \w+ minutes?)? of dark left\.$/);
  });

  it('takes orders on the scene\'s field and tells what came of them on his page', () => {
    const out = TC().convoyNightStart({ role: 'def', night: 'radar', seed: 7 });
    const e = out.view.units.find((u: any) => u.kind === 'dd');
    // A plan for the whole side.
    expect(TC().convoyOrder({ do: 'convoy:plan', screen: 'hard' })).toEqual({ ok: true });
    let v = TC().battleView();
    expect(v.events.at(-1)).toMatchObject({ what: 'sea:order', text: SCREEN_WORDS.hard });
    expect(v.convoy.plan).toMatchObject({ by: 'player', picked: { screen: 'hard' }, staff: true });
    // A star shell where he points on the field: it bursts there, on the field.
    expect(TC().convoyOrder({ do: 'convoy:starshell', units: [e.id], x: 12000, y: 17500 })).toEqual({ ok: true });
    v = TC().battleView();
    const shell = v.events.find((x: any) => x.what === 'sea:starshell');
    expect(shell).toMatchObject({ x: 12000, y: 17500, extra: { x: 12000, y: 17500 } });
    expect(v.zones.find((z: any) => z.kind === 'starshell')).toMatchObject({ x: 12000, y: 17500 });
    expect(v.convoy.pieces[e.id].no.starshell).toBe('The next star shell is ready in 3 min.');
    // (the shared order call takes the same order the same way)
    expect(TC().battleOrder({ do: 'convoy:screen', units: [e.id] })).toEqual({ ok: true });
    expect(TC().battleView().convoy.pieces[e.id].line).toMatch(/keeps station 15 min more/);
    TC().battleEnd();
  });

  it('runs at the night\'s own pace: hours in seconds while it is quiet, and the speed buttons multiply it', () => {
    TC().convoyNightStart({ role: 'def', night: 'radar', seed: 7 });
    // Paused, nothing moves.
    expect(TC().battleTick(1).t).toBe(0);
    TC().battleSpeed(1);
    // A tenth of a second at the quiet pace is a minute of the night.
    const a = TC().battleTick(0.1);
    expect(a.t).toBeCloseTo(60, 0);
    expect(a.convoy.pace).toEqual({ tempo: 'quiet', rate: 600, speed: 1 });
    TC().battleSpeed(4);
    expect(TC().battleTick(0.025).t).toBeCloseTo(120, 0);
    // The table's own pace, for this night.
    expect(TC().convoyPace({ quiet: 60, scene: -5 })).toEqual({ pace: { ...PACE, quiet: 60 } });
    TC().battleSpeed(1);
    expect(TC().battleTick(0.1).t).toBeCloseTo(126, 0);
    // The convoy steams north on the field as the night runs: its middle is told each view.
    const v = TC().battleView();
    expect(v.convoy.at.x).toBe(15000);
    expect(v.convoy.at.y).toBeCloseTo(15000 + 3.6 * 126, -1);
    TC().battleEnd();
  });

  it('fought to dawn as the escorts: an after card from his side, the counts, and nothing booked', () => {
    TC().convoyNightStart({ role: 'def', night: 'radar', seed: 7 });
    const { last, events, views } = runOut();
    expect(views).toBeLessThan(2000);
    expect(last.over).toBeTruthy();
    expect(last.convoy.dark.words).toBe('The night is over.');
    // (his escorts hunted by themselves, and said so on his page)
    expect(events.some((e) => e.what === 'sea:order' && /leaves the screen to hunt Boat \d+\.$/.test(e.text))).toBe(true);
    const end = TC().battleEnd();
    expect(Object.keys(end)).toEqual(['R', 'level', 'lines', 'counts', 'booked', 'after']);
    expect(end.booked).toBe(false);
    const A = end.after;
    expect(A.title).toBe('Radar on the escorts');
    expect(A.kicker).toMatch(/^Convoy night · \w+ hours( and \w+ minutes?)? of dark/);
    expect(A.won).toBe(last.over.winner === 'def');
    expect(A.level).toMatch(A.won ? /victory$/ : /defeat$/);
    expect(A.headline).toMatch(/ships sunk/);
    expect(A.sunk).toBe(end.counts.mv);
    expect(A.facts.length).toBe(2);
    expect(A.staff).toMatch(/A practice night books nothing\.$/);
    expect(A).toMatchObject({ ships: 44, boats: 8, escorts: 6 });
    // The battle is closed: nothing more to tick.
    expect(() => TC().battleTick(0.1)).toThrow();
  });

  it('fought as the wolf pack: his boats\' own lines, the pack\'s plan and its buttons', () => {
    const out = TC().convoyNightStart({ role: 'att', night: 'first-pack', seed: 11 });
    expect(out.head.lines.at(-1)).toMatch(/^You command the wolf pack/);
    expect(out.look.desk.plan.map((r: any) => r.key)).toEqual(['pack', 'depth']);
    expect(out.look.desk.orders.map((o: any) => o.key)).toEqual(['attack', 'under', 'dive', 'deep', 'surface', 'evade', 'gun', 'leave', 'free']);
    expect(out.view.convoy.plan).toMatchObject({ by: 'staff', picked: { pack: 'will', depth: 'captain' } });
    expect(TC().convoyOrder({ do: 'convoy:plan', pack: 'hold' })).toEqual({ ok: true });
    TC().convoyPace({ quiet: 3600, tense: 3600, run: 3600, scene: 3600 });
    TC().battleSpeed(4);
    let v = TC().battleView(), k = 0;
    while ((v.convoy.plan.picked.pack !== 'hold' || !v.convoy.plan.go) && k++ < 800) v = TC().battleTick(0.25);
    // Boats have come up and wait: each says so, and SEND THEM IN NOW can be pressed.
    expect(v.convoy.plan.go).toBe(true);
    expect(v.convoy.plan.note).toMatch(/^Your plan\. The pack holds off, .* \w+ boats? waits? to go in\./);
    const lines = Object.values(v.convoy.pieces).map((p: any) => p.line);
    expect(lines).toContain('On the surface · five torpedoes ready, nine below · waiting for the pack · her captain\'s own.');
    expect(TC().convoyOrder({ do: 'convoy:plan', go: true })).toEqual({ ok: true });
    const { last } = runOut();
    expect(last.over).toBeTruthy();
    const end = TC().battleEnd();
    expect(end.after.won).toBe(last.over.winner === 'att');
    expect(end.after.level).toBe(last.over.level);
  });

  it('the staff\'s own nights are fought while his runs, a little each picture', () => {
    TC().convoyNightStart({ role: 'def', night: 'first-pack', seed: 3 });
    expect(TC().battleView().convoy.staffShare).toBe(0);
    let v: any;
    for (let k = 0; k < 20; k++) v = TC().battleTick(0.016);
    expect(v.convoy.staffShare).toBeGreaterThan(0);
    expect(v.convoy.staffShare).toBeLessThan(1);
    TC().battleEnd();
  });

  it('TC.convoyCount works the staff\'s nights and moves nothing; a call may stand for up to a second', () => {
    TC().convoyNightStart({ role: 'def', night: 'first-pack', seed: 3 });
    TC().battleSpeed(1);
    const t0 = TC().battleTick(0.1).t;
    const a = TC().convoyCount(3);
    expect(a.done).toBe(false);
    expect(a.share).toBeGreaterThan(0);
    for (let k = 0; k < 5; k++) TC().convoyCount(3);
    const b = TC().convoyCount();
    expect(b.share).toBeGreaterThan(a.share);
    // (the night itself stood still meanwhile, and its view says the same share)
    const v = TC().battleView();
    expect(v.t).toBe(t0);
    expect(v.convoy.staffShare).toBe(b.share);
    expect(TC().convoyCount(-5)).toEqual({ share: b.share, done: false });
    // A scene that calls once a second during the action: the second is taken whole (a quarter of it, before).
    TC().convoyPace({ quiet: 30 });
    expect(TC().battleTick(1).t - t0).toBeCloseTo(30, 0);
    expect(TC().battleTick(5).t - t0).toBeCloseTo(60, 0);
    // (the night handed over and closed: no night is open, and the call says so without a throw)
    TC().convoyOrder({ do: 'dice' });
    let v2 = TC().battleView(), guard = 0;
    while (!v2.over && guard++ < 20000) { TC().convoyCount(12); v2 = TC().battleTick(0.25); }
    expect(TC().convoyCount().done).toBe(true);
    expect(TC().battleEnd()).not.toBeNull();
    expect(TC().convoyCount(2)).toBeNull();
  });

  it('the staff counts thirty nights, fewer of the greatest, by the ticket alone', () => {
    expect(CONVOY_PRACTICE.map((p, i) => staffCount(convoyPracticeTicket(p, 5 + i, null)))).toEqual([30, 30, 30, 30, 30]);
    const great = convoyNightTicket({ role: 'def', boats: 20, escorts: 16, ships: 60 })!;
    expect(staffCount(great)).toBeGreaterThanOrEqual(STAFF_LEAST);
    expect(staffCount(great)).toBeLessThan(STAFF_NIGHTS);
    expect(staffCount(great)).toBe(staffCount({ ...great, seed: 99 }));
  });

  it('at dawn the night is over once the staff has counted: no picture waits for thirty nights', () => {
    TC().convoyNightStart({ role: 'def', night: 'first-pack', seed: 3 });
    const run = runOut();
    // (run to dawn in a dozen pictures, the staff's nights are not counted yet: the view says so, and nothing ends)
    expect(run.ends).toEqual(['run', 'count', 'over']);
    expect(run.early).toEqual([null, null]);
    expect(run.last.convoy.endWords).toBe('');
    expect(run.last.convoy.staffShare).toBe(1);
    expect(TC().battleEnd().after.title).toBe('The first pack');
  });

  it('handed to his staff: taken at once, theirs when their own nights are counted', () => {
    const out = TC().convoyNightStart({ role: 'att', night: 'first-pack', seed: 3 });
    expect(out.look.desk.hand).toEqual(NIGHT_HAND);
    for (let k = 0; k < 10; k++) TC().battleTick(0.016);
    expect(TC().convoyOrder({ do: 'dice' })).toEqual({ ok: true });
    let v = TC().battleView();
    expect(v.convoy.end).toBe('hand');
    expect(v.convoy.endWords).toMatch(/^Your staff takes the night over: counting its own nights first, \d+% done\.$/);
    expect(v.over).toBeNull();
    expect(TC().battleEnd()).toBeNull();
    // (nothing more is taken meanwhile, and the night stands still)
    expect(TC().convoyOrder({ do: 'convoy:plan', pack: 'hold' })).toEqual({ ok: false });
    const t = v.t;
    let k = 0, worst = 0;
    while (!v.over && k++ < 20000) { const t0 = Date.now(); v = TC().battleTick(0.016); worst = Math.max(worst, Date.now() - t0); if (!v.over) expect(v.t).toBe(t); }
    expect(v.convoy.end).toBe('over');
    expect(worst).toBeLessThan(200);
    const end = TC().battleEnd();
    expect(end.lines[end.lines.length - 1]).toMatch(/^The staff fought the night from .* to dawn; these lines count the whole night\.$/);
    expect(end.booked).toBe(false);
  });
});

describe('a campaign\'s nights', () => {
  it('none without the convoy battle\'s flag, and the war is not touched by asking', () => {
    TC().start('grand', 'UK', 1);
    const before = TC().save().text;
    expect(TC().convoyAhead()).toEqual({ nights: [] });
    expect(TC().convoyMeetingStart('1:atlantic')).toBeNull();
    expect(TC().convoyWhy()).toBe('That night is not one this month brings.');
    expect(TC().save().text).toBe(before);
  });

  it('a night fought in a campaign: opened by its key, booked once as the month closes', () => {
    const g = seat('UK');
    const [a] = convoyNightsAhead(g);
    expect(TC().load(saveGame(g))).toBeTruthy();
    const ahead = TC().convoyAhead();
    expect(ahead.nights.map((n: any) => [n.key, n.title, n.fought])).toEqual([[a.key, 'A night on the Atlantic convoys', undefined]]);
    expect(ahead.nights[0].head).toMatchObject({ role: 'def', smart: true, date: 'October 1939', def: { nat: 'UK', human: true }, att: { nat: 'GER', human: false } });
    // (a great night: 20 boats against 45 escorts, and the staff counts fewer of it)
    expect(staffCount(a.ticket)).toBe(STAFF_LEAST);
    const out = TC().convoyMeetingStart(a.key);
    expect(out.field).toMatchObject({ convoy: true, smart: true });
    expect(out.view.convoy.score).toMatchObject({ boats: 20, escorts: 45, ships: 44 });
    const run = runOut();
    expect(run.last.over).toBeTruthy();
    const end = TC().battleEnd();
    expect(end).toMatchObject({ key: a.key, booked: true });
    expect(end.after.staff).toMatch(/the month|The month|set the month/);
    expect(end.after.staff).not.toBe(NIGHT_UNFOUGHT);
    expect(typeof convoyField.fought).toBe('function');
    // (fought: marked in the list, and not to be opened again)
    expect(TC().convoyAhead().nights.map((n: any) => [n.key, n.fought])).toEqual([[a.key, true]]);
    expect(TC().convoyMeetingStart(a.key)).toBeNull();
    expect(TC().convoyWhy()).toBe('You fought that night already: its result is booked when the month closes.');
    TC().endMonth();
    const war = JSON.parse(TC().save().text);
    expect(war.convoys.atlantic.fought).toBe('field');
    expect(war.convoys.atlantic.swing).toBeGreaterThanOrEqual(0.8);
    expect(war.convoys.atlantic.swing).toBeLessThanOrEqual(1.2);
    // (the next month's night is another: not marked)
    expect(TC().convoyAhead().nights.every((n: any) => !n.fought)).toBe(true);
  }, 120000);

  it('handed to his staff before anything was fought, the month stays the dice\'s and the card says so', () => {
    const g = seat('UK');
    TC().load(saveGame(g));
    const [n] = TC().convoyAhead().nights;
    TC().convoyMeetingStart(n.key);
    expect(TC().convoyOrder({ do: 'dice' })).toEqual({ ok: true });
    let v = TC().battleView(), k = 0;
    while (!v.over && k++ < 20000) v = TC().battleTick(0.016);
    const end = TC().battleEnd();
    expect(end.booked).toBe(false);
    expect(end.after.staff).toBe(NIGHT_UNFOUGHT);
    expect(convoyField.fought).toBeUndefined();
    expect(TC().convoyAhead().nights.map((x: any) => [x.key, x.fought])).toEqual([[n.key, undefined]]);
  }, 120000);
});
