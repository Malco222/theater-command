// Release 2, tc.UI.QuietMonths: RUN QUIET MONTHS.
//
// The campaign playtest of 24 December 2026, finding 1: "Small countries: years with nothing to decide. 196 months of
// GRE, TUR, HUN: no battle, 53 months without any order", and no press ended months until something needed the
// player. (Brian, 16 December 2026: "right now its very choppy, clunky".) A second, smaller button under END THE MONTH
// now ends the month as ENTER does and then every month in which nothing needs him, twelve at most, and stops on the
// card of the month in which something does; that card leads with one line the rules make.
//
// 1. The rules only answer a question (TC.needsYou): they read what the player is shown, change nothing, and asked
//    twice they answer the same. What can stop a run is data (src/campaign/quiet.ts), every reason and every kind of
//    row of the chief's list, so that this file can go through them all.
// 2. The months are ended by endMonth itself: a war pressed by the run is, save for save, the war he would have had by
//    pressing ENTER each time. Nothing of a run is kept in a save.
// 3. No month that needs him is run past: a battle of his, a war on him and a red alarm each stop the run.
// 4. Armies that wait without orders or hold a line do not stop a run; a chore that stands month after month does not
//    either. Only what stands red, or what is new since he handed the month over, does.
// 5. The screen: the switch, the button and its words, the same month-end path, and names that stand nowhere else.
// The C++ is not compiled here: these read the sources, as the Mac's build will compile them.
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources and a step file from the tree)
import { readFileSync } from 'node:fs';
import { QUIET_MOST, QUIET_REASONS, QUIET_ROWS, quietLine, quietOrder, quietRowClass, quietRowCount, quietRowMark, quietRowSigns, quietSentence, quietTask, quietTip, type QuietRow } from '../src/campaign/quiet';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const root = 'unreal/TheaterCommand/';
const src = (p: string): string => readFileSync(root + p, 'utf8') as string;
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const controller = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const controllerH = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
const session = src('Source/TheaterCommand/Campaign/CampaignSession.cpp');
const sessionH = src('Source/TheaterCommand/Campaign/CampaignSession.h');
const viewH = src('Source/TheaterCommand/Campaign/CampaignView.h');
const ship = src('Source/TheaterCommand/Release2Ship.cpp');
const shelvesH = src('Source/TheaterCommand/Campaign/CampaignOptionShelves.h');
const bridge = src('Rules/campaign-bridge.ts');
const steps = src('Tools/map_feel/quietmonths.steps.txt');

const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  const b = text.indexOf(to, a + from.length);
  expect(a, from).toBeGreaterThan(-1);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const count = (text: string, piece: string): number => text.split(piece).length - 1;

interface Need { stop: boolean; why: string; key: string; reasons: { key: string; why: string }[]; months: number; most: number; full: boolean; known: number }
interface End { ok: boolean; line: string; list: string[]; months: number; to: string }
interface Card { date: string; score?: { label: string; figure: string }[]; bands?: { kind: string; flags?: string[]; text: string }[]; quiet?: { line: string; list: string[] } }
interface View { date: string; human: string; alarms?: unknown[]; atWar?: boolean; round: { bright: number; quiet: number } }
interface Ended { view: View; month: Card | null; fallen?: string }
const TC = (globalThis as unknown as { TC: {
  starts: () => { level: string; depth: string; history?: string };
  start: (o: Record<string, unknown>) => unknown;
  r2Ship: (acts: string[]) => unknown;
  view: () => View;
  save: () => { text: string };
  load: (text: string) => unknown;
  endMonth: () => Ended;
  declare: (on: string) => { ok: boolean; note: string };
  page: (id: string) => { month?: Card };
  needsYou: () => Need;
  quietBegin: () => { ok: boolean; most: number };
  quietEnd: (cause?: string) => End;
} }).TC;

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP: string[] = [];
for (const m of ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** A campaign as the 3D game starts it on Brian's map: the door's own settings, then the shipped switches. */
function start(human: string): View {
  const door = TC.starts();
  TC.start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
  TC.r2Ship(SHIP);
  return TC.view();
}

interface Press { from: string; months: number; need: Need; end: End; missed: string[] }
const asked: number[] = [];
/**
 * One press of RUN QUIET MONTHS, as the screen plays it: the run begins, the month is ended, the rules are asked, and
 * the next month is ended while nothing needs him. `missed` names each month a checker would say needs him (a battle
 * of his in the month's score, a declaration of war that names him, a red alarm on the map) that the rules ran past.
 */
function press(): Press {
  const from = TC.view().date;
  expect(TC.quietBegin()).toEqual({ ok: true, most: QUIET_MOST });
  const missed: string[] = [];
  let months = 0;
  let need: Need;
  for (;;) {
    const out = TC.endMonth();
    months++;
    const t0 = performance.now();
    need = TC.needsYou();
    asked.push(performance.now() - t0);
    const box = (out.month?.score ?? []).find((x) => /BATTLE/.test(x.label));
    const fought = !!box && parseInt(String(box.figure).replace(/\D/g, '') || '0', 10) > 0;
    const warOnHim = (out.month?.bands ?? []).some((b) => b.kind === 'WAR' && (b.flags ?? []).includes(out.view.human) && /declares war on|invades/.test(b.text));
    const alarm = (out.view.alarms ?? []).length > 0;
    if ((fought || warOnHim || alarm) && !need.stop) missed.push(out.view.date);
    expect(need.months).toBe(months);
    if (need.stop || need.full || out.fallen) break;
  }
  const end = TC.quietEnd(need.stop ? 'need' : 'most');
  return { from, months, need, end, missed };
}

describe('what can stop a run, as data (src/campaign/quiet.ts)', () => {
  it('eighteen reasons, each with its own key and plain words, the most pressing first', () => {
    expect(QUIET_MOST).toBe(12);
    expect(QUIET_REASONS.map((r) => r.key)).toEqual(['over', 'capital', 'war', 'danger', 'siege', 'ground', 'battle', 'enemy', 'supplies', 'peace', 'warning', 'offer', 'goal', 'ready', 'research', 'afford', 'cabinet', 'list']);
    expect(new Set(QUIET_REASONS.map((r) => r.says)).size).toBe(18);
    for (const r of QUIET_REASONS) {
      expect(r.says.length, r.key).toBeGreaterThan(20);
      expect(r.says, r.key).toMatch(/^[a-z]/); // (a clause for a list: no capital, no full stop)
      expect(r.says, r.key).not.toMatch(/[.{}_]/);
    }
    // What stands red stops every month it stands; everything else stops once, the month it comes.
    expect(QUIET_REASONS.filter((r) => r.mode === 'stands').map((r) => r.key)).toEqual(['over', 'danger', 'siege', 'supplies']);
  });

  it('every row of the chief\'s list has a class, and the classes that never stop a run are the standing chores', () => {
    // (29 since the next aim's own row, release 2: a standing row, which never stops a run by itself)
    // (31 since find 7 of the playtest of 24 December 2026: his army in trouble abroad, and a goal town under threat)
    // (33 since finds 5 and 6 of that playtest's second look: how a decided war ends, and his cabinet's question
    // about land, each stops a run the month it comes)
    // (34 since fix 1 of that second look: the directive that is kept by doing nothing has a row of its own)
    // (36 since finds J34 and J64 of the Pacific playtest of 24 December 2026: a fleet that waits for his order, amber
    // while the enemy is about and a chore else)
    // (39 since its find A37: corps cut off where only a ship can reach them, twice, and garrisons that hold on withered)
    // (40 since the landings' notes of that day: a force ashore with its harbour wrecked)
    // (45 since finds J53 and J63 of the Pacific playtest of the same day: the oil and the supplies each stop a run once
    // when they are nearly out and once when they are, and the row months ahead of that, which stops none, is told)
    // (47 since find 6 of the campaign playtest of the same day: money that lies idle stops a run once, and then stands)
    // (48 since find 1 of the campaign playtest of the same day: two provinces or more that lie open are one row, which
    // opens MOVE THE ARMY)
    // (49 since find 1 of the third playtest of 24 December 2026: N CORPS WAIT IN THE REAR is a class of its own, a
    // chore that stops no run.)
    // (51 since find 4 of the same playtest: bids for his goods that nobody has answered are two classes, one that stops
    // a run again after 4 months, 10 and 22, and one that only stands.)
    // (53 since find 2 of the third look: a reserve without men, once told and then standing, two classes as the bids are.)
    // (54 since the playtester's last look: the money he saves for one unit is there, which stops a run once.)
    // (56 since that was played: left there it stops a run again after three months and a year, and stands between; and what
    // the savings wait for besides, research, a factory or men, is a row that stops a run when it is new.)
    // (57 since the campaign's sixth round: the ground his armies could take this month is an offer, which stops no run.)
    // (60 since the war meetings: an ally's letter and a place owed to an ally each stop a run once, a meeting he left stops none.)
    // (62 since the seventh round: corps that wait for ships are a chore, and a stronger enemy newly beside his ground stops a run once.)
    // (63 since a town away from home beside a stronger enemy: told once, and then it stops no run.)
    // (64 since a front that has stood still for months names a way round it: moves-around.ts.)
    // (67 since MAKE IT HAPPEN was played: a unit he asked for comes later or waits for men, and money is free beside one.)
    // (70: research goals and the money kept back for a corps, and the coast watch's old shores among the standing jobs.)
    // (71: an army far from every war, over the sea. 72: an army on his frontier in peacetime.
    // 73: a town the bombers come back to, a chore that stops no run. 74: a siege that does not shut its town in, once.
    // 75: the landings of the southern army of a player's Japan that can sail. 76: his capital, and the country with it, can
    // fall next month. 77: a lost war is his to end, told once and again a year after he fights on.
    // 78 and 79: the clock of a campaign, as it comes and in its last three months.
    // 80 since the second night of whole campaigns: one march that ends a war stops a run the month it can be made.
    // 81 the same night: a fleet laid up to save oil that can sail again is told, and stops none.)
    expect(QUIET_ROWS.length).toBe(81);
    expect(new Set(QUIET_ROWS.map((c) => c.id)).size).toBe(81);
    for (const c of QUIET_ROWS) {
      expect(() => new RegExp(c.k), c.id).not.toThrow();
      expect(() => new RegExp(c.t), c.id).not.toThrow();
      // a class that stops a run says why, with a full stop; a chore says nothing
      if (c.key) { expect(c.why, c.id).toMatch(/\.$/); expect(QUIET_REASONS.some((r) => r.key === c.key), c.id).toBe(true); }
      else expect(c.why, c.id).toBe('');
    }
    // (the same fix: a small directive newly set and a country ready to trade are told among the skipped months, no more)
    // (the third look of the playtest of 24 December: the empty reserve stops a run once, 'men', and is a chore from then on)
    expect(QUIET_ROWS.filter((c) => !c.key).map((c) => c.id)).toEqual(['bids-wait', 'ally-table', 'withered', 'fleet-idle', 'laid-up', 'stores-year', 'promise-next', 'directive-kept', 'directive-due', 'frontier', 'arrived-old', 'besieging', 'strikes', 'shores-old', 'reserves', 'reserves-sea', 'generals', 'house', 'airfield', 'ruins', 'bombed', 'spies', 'saved-old', 'money-old', 'men-old', 'wish-old', 'queue', 'short', 'aim']);
    // The last class takes every row, so a row a later build adds is told once and never run past.
    const last = QUIET_ROWS[QUIET_ROWS.length - 1];
    expect(last).toEqual({ id: 'other', k: '', t: '', key: 'list', by: 'title', why: 'New on your list: {t}.' });
    expect(quietRowClass({ k: 'something:new', t: 'A ROW NOBODY HAS WRITTEN YET', tip: '' }).id).toBe('other');
    // Only what stands red is weighed with no hand-over to measure against.
    expect(QUIET_ROWS.filter((c) => c.by === 'stands').map((c) => c.id)).toEqual(['besieged', 'supplies', 'seat-falls']);
  });

  it('rows as the doorway words them fall where they should', () => {
    const cls = (k: string, t: string): string => quietRowClass({ k, t, tip: '' }).id;
    expect(cls('goto:12', 'ATHENS IS BESIEGED')).toBe('besieged');
    expect(cls('goto:12', '3 CORPS HAVE NO SUPPLIES')).toBe('supplies');
    // (Where a press on MOVE THE ARMY can bring them back, the row opens that page: a red alarm all the same.)
    expect(cls('page:moves', '3 CORPS HAVE NO SUPPLIES')).toBe('supplies');
    // (find 7 of the playtest of 24 December 2026: trouble abroad)
    expect(cls('siege:12', '3 CORPS WITH BACKS TO THE SEA')).toBe('cornered');
    expect(cls('goto:12', 'CAIRO IS THREATENED')).toBe('goal-town');
    expect(cls('page:cabinet', 'A NEW DIRECTIVE')).toBe('directive');
    expect(cls('page:cabinet', 'THE DIRECTIVE IS DUE NEXT MONTH')).toBe('directive-due');
    expect(cls('page:cabinet', 'YOUR PROMISE IS DUE THIS MONTH')).toBe('promise-due');
    expect(cls('siege:4', 'THE ENEMY IS BESIDE SALONIKA')).toBe('woken');
    expect(cls('siege:4', 'YOU BESIEGE PLOVDIV')).toBe('besieging');
    expect(cls('page:moves', '3 PROVINCES LIE OPEN')).toBe('open-ground');
    expect(cls('generals', '2 GENERALS HAVE NO COMMAND')).toBe('generals');
    expect(cls('research', 'A RESEARCH TEAM IS IDLE')).toBe('idle');
    expect(cls('arsenal', 'NOTHING IS ON ORDER')).toBe('order');
    // (find 5 of the campaign playtest of 24 December 2026: the row counts the buildings he can pay for, in the towns worth one)
    expect(cls('page:home', 'YOU CAN PAY FOR 2 BUILDINGS')).toBe('towns');
    expect(cls('page:home', 'YOU CAN PAY FOR A BUILDING')).toBe('towns');
    expect([quietRowClass({ k: 'arsenal', t: 'MONEY LIES IDLE', tip: '', sort: 'new' }).id, quietRowClass({ k: 'page:home', t: 'MONEY LIES IDLE', tip: '', sort: 'old' }).id]).toEqual(['money', 'money-old']);
    expect(cls('page:home', 'A TOWN HAS NOTHING QUEUED')).toBe('queue');
    expect(cls('page:goals', '2 DIVISIONS SHORT OF YOUR GOAL')).toBe('short');
    // (the playtest of the monthly orders, 25 December 2026: the money for a corps his goal or his border asks for)
    expect(quietRowClass({ k: 'page:goals', t: '2 DIVISIONS SHORT OF YOUR GOAL', tip: '', sort: 'pays' }).id).toBe('short-pays');
    expect(cls('arsenal', 'YOUR ARMY COULD BE LARGER')).toBe('army');
    // (The goal's row of the bids opens YOUR GOODS FOR SALE since the fifth round of the same day, and is counted with them.)
    expect([quietRowClass({ k: 'page:goods', t: 'YOUR GOAL: CHOOSE A BUYER', tip: '', sort: 'waits' }).id, quietRowClass({ k: 'page:goods', t: 'YOUR GOAL: CHOOSE A BUYER', tip: '', sort: 'unsold' }).id]).toEqual(['bids-wait', 'bids']);
    expect(quietRowCount('3 CORPS HAVE NO SUPPLIES')).toBe(3);
    expect(quietRowCount('A CORPS HAS NO SUPPLIES')).toBe(1);
    expect(quietRowMark({ k: 'research', t: '2 RESEARCH TEAMS ARE IDLE', tip: '' })).toEqual({ id: 'idle', t: '2 RESEARCH TEAMS ARE IDLE', n: 2 });
  });

  it('a chore never stops a run, a red row always does, and the rest only when it is new since the hand-over', () => {
    const names = (w: string): boolean => ['athens', 'salonika', 'greece'].includes(w);
    const row = (k: string, t: string, tip = ''): QuietRow => ({ k, t, tip });
    const besieged = row('goto:1', 'ATHENS IS BESIEGED');
    const idle1 = row('research', 'A RESEARCH TEAM IS IDLE');
    const idle2 = row('research', '2 RESEARCH TEAMS ARE IDLE');
    const directive = row('page:cabinet', 'A NEW DIRECTIVE', 'The war cabinet: Recruit an agent. It is due in three months.');
    const due = row('page:cabinet', 'THE DIRECTIVE IS DUE NEXT MONTH');
    const generals = row('generals', '2 GENERALS HAVE NO COMMAND');
    const woken = row('siege:4', 'THE ENEMY IS BESIDE SALONIKA');
    // No hand-over to measure against (a question asked with no run behind it): only what stands red counts.
    expect(quietRowSigns([besieged, idle1, directive, due, generals, woken], null, names)).toEqual([{ key: 'siege', why: 'Athens is besieged.' }]);
    // Measured against a hand-over with an empty list, everything but the chores is new.
    expect(quietRowSigns([besieged, idle1, directive, due, generals, woken], [], names)).toEqual([
      { key: 'siege', why: 'Athens is besieged.' },
      { key: 'research', why: 'A research team is idle.' },
      { key: 'cabinet', why: 'The cabinet has set a new directive: Recruit an agent.' },
      { key: 'enemy', why: 'The enemy is beside Salonika.' },
    ]);
    // What stood at the hand-over he pressed the run knowing: it does not stop the run again...
    const before = [idle1, directive, woken].map(quietRowMark);
    expect(quietRowSigns([idle1, directive, due, generals, woken], before, names)).toEqual([]);
    // ...but one more idle team does (the count has grown), and a town besieged does every month it stands.
    expect(quietRowSigns([idle2], before, names)).toEqual([{ key: 'research', why: '2 research teams are idle.' }]);
    expect(quietRowSigns([besieged], [besieged].map(quietRowMark), names)).toEqual([{ key: 'siege', why: 'Athens is besieged.' }]);
    // A row of a kind nobody has written yet is told once, the month it comes.
    const unknown = row('page:later', 'THE HARBOUR MASTER WAITS');
    expect(quietRowSigns([unknown], [], names)).toEqual([{ key: 'list', why: 'New on your list: The harbour master waits.' }]);
    expect(quietRowSigns([unknown], [unknown].map(quietRowMark), names)).toEqual([]);
  });

  it('the words: a title in capitals as a sentence, a tip\'s first sentence, the first reason first', () => {
    const names = (w: string): boolean => ['athens', 'crete', 'soviet', 'union'].includes(w);
    expect(quietSentence('ATHENS AND CRETE ARE CUT OFF', names)).toBe('Athens and Crete are cut off');
    expect(quietSentence('THE SOVIET UNION OFFERS PEACE  \u00B7  2 MONTHS', names)).toBe('The Soviet Union offers peace');
    expect(quietTip('The war cabinet: Recruit an agent. It is due in three months.')).toBe('The war cabinet: Recruit an agent');
    expect(quietTip('No full stop here')).toBe('No full stop here');
    expect(quietTask('The war cabinet: Recruit an agent. It is due in three months.')).toBe('Recruit an agent');
    expect(quietTask('Recruit an agent.')).toBe('Recruit an agent');
    const ordered = quietOrder([{ key: 'afford', why: 'a' }, { key: 'battle', why: 'b' }, { key: 'war', why: 'c' }, { key: 'battle', why: 'd' }]);
    expect(ordered.map((x) => x.why)).toEqual(['c', 'b', 'd', 'a']);
  });

  it('the one line a card leads with, for every way a run ends', () => {
    expect(quietLine(5, 'March 1941', 'need', 'Italy has declared war on you.')).toBe('Five quiet months passed: it is now March 1941. Stopped because: Italy has declared war on you.');
    expect(quietLine(1, 'October 1939', 'need', 'Your army was attacked at Salonika.')).toBe('One month passed: it is now October 1939. Stopped because: Your army was attacked at Salonika.');
    expect(quietLine(12, 'September 1940', 'most', '')).toBe('Twelve quiet months passed: it is now September 1940. Nothing needed you: press RUN QUIET MONTHS to run on.');
    expect(quietLine(3, 'December 1939', 'asked', '')).toBe('Three quiet months passed: it is now December 1939. You stopped the run.');
    expect(quietLine(1, 'October 1939', 'asked', '')).toBe('One quiet month passed: it is now October 1939. You stopped the run.');
    expect(quietLine(2, 'November 1939', 'held', '')).toBe('Two quiet months passed: it is now November 1939. The run stopped there.');
    // Nothing a player reads is a word of the code.
    for (let n = 1; n <= QUIET_MOST; n++) expect(quietLine(n, 'May 1940', 'most', '')).not.toMatch(/\d+ quiet|undefined|null/);
  });
});

describe('a Greek war pressed only by the run, and the same months ended by hand', () => {
  let opening: Need;
  let openingAgain: Need;
  let openingSave: string;
  let openingSaveAfter: string;
  let first: Press;
  let firstCard: Card | undefined;
  let later: Press[];
  let runSave: string;
  let handSave: string;
  let handCard: Card | undefined;
  let handBright: number[];
  let afterLoad: { need: Need; end: End };
  let ownWar: { quiet: Need; declared: boolean; need: Need; end: End };

  beforeAll(() => {
    const v = start('GRE');
    expect(v.date).toBe('September 1939');
    // The question asked before any run, twice: the same answer, and the war as it was.
    openingSave = TC.save().text;
    opening = TC.needsYou();
    openingAgain = TC.needsYou();
    openingSaveAfter = TC.save().text;
    // Three presses of the run.
    first = press();
    firstCard = TC.page('reports').month;
    later = [press(), press()];
    runSave = TC.save().text;
    const months = first.months + later[0].months + later[1].months;
    // The same war again, the same months ended one by one.
    start('GRE');
    handBright = [];
    for (let i = 0; i < months; i++) { handBright.push(TC.view().round.bright); TC.endMonth(); }
    handSave = TC.save().text;
    handCard = TC.page('reports').month;
    // A run in hand does not outlive a war read in.
    TC.quietBegin();
    TC.load(handSave);
    afterLoad = { need: TC.needsYou(), end: TC.quietEnd('asked') };
    // A war that is newer than the hand-over is told first. (Made here by the player's own declaration, through the
    // doorway, in the month the run has just opened: in play the screen asks before he can do anything.)
    TC.quietBegin();
    TC.endMonth();
    const quiet = TC.needsYou();
    const declared = TC.declare('BUL').ok;
    ownWar = { quiet, declared, need: TC.needsYou(), end: TC.quietEnd('need') };
  }, 600_000);

  it('the question changes nothing and answers the same twice', () => {
    expect(openingAgain).toEqual(opening);
    expect(openingSaveAfter).toBe(openingSave);
    expect(opening).toMatchObject({ months: 0, most: 12, full: false, known: 18 });
    expect(typeof opening.stop).toBe('boolean');
  });

  it('the first press ends September and October and stops on November\'s card, with the reason in plain words', () => {
    // (Tools/map_feel/quietmonths.steps.txt says the Mac's picture 003 must show exactly this.)
    expect(first.from).toBe('September 1939');
    expect(first.months).toBe(2);
    expect(first.need.key).toBe('warning');
    expect(first.end).toMatchObject({ ok: true, months: 2, to: 'November 1939' });
    expect(first.end.line).toBe('Two quiet months passed: it is now November 1939. Stopped because: Bids are waiting: 4 bids stand for your Greek exports.');
    expect(first.end.list).toEqual(['The treasury went from 2,235 to 4,190.', 'Elsewhere one province changed hands: Germany took it.', 'September 1939: Germany invades Poland.']);
    // The card that then opens is the card of the month just closed, as after every month's end: it is headed October
    // 1939, so the line says which month it is now. It carries the line and the list for the screen.
    expect(firstCard?.date).toBe('October 1939');
    expect(firstCard?.quiet).toEqual({ line: first.end.line, list: first.end.list });
  });

  it('every press says how many months passed, to which month, and one reason the data knows', () => {
    for (const p of [first, ...later]) {
      expect(p.months).toBeGreaterThanOrEqual(1);
      expect(p.months).toBeLessThanOrEqual(QUIET_MOST);
      expect(p.end.ok).toBe(true);
      expect(p.end.months).toBe(p.months);
      expect(p.end.line).toMatch(new RegExp(`^(One month|One quiet month|[A-Z][a-z]+ quiet months) passed: it is now ${p.end.to}\\. `));
      if (p.need.stop) {
        expect(QUIET_REASONS.map((r) => r.key)).toContain(p.need.key);
        expect(p.end.line.endsWith(`Stopped because: ${p.need.why}`)).toBe(true);
        expect(p.need.why).toMatch(/^[A-Z0-9].*[.!?]$/);
        expect(p.need.reasons[0]).toEqual({ key: p.need.key, why: p.need.why });
      } else expect(p.end.line).toContain('Nothing needed you: press RUN QUIET MONTHS to run on.');
      // a run of one month has no list: the card is that month
      if (p.months === 1) expect(p.end.list).toEqual([]);
      expect(p.missed).toEqual([]);
    }
    // (the second stop is the one the step file's picture 005 must show)
    expect(later[0].end.line).toBe('One month passed: it is now December 1939. Stopped because: 5,167 lies idle: it would pay for an infantry corps, or a market hall at Salonika.');
  });

  it('the run leaves the war unchanged: the same months ended by hand give the same save, letter for letter', () => {
    expect(runSave.length).toBeGreaterThan(100_000);
    expect(handSave).toBe(runSave);
    // Nothing of a run is written into a save: not its line, not its mark.
    expect(runSave).not.toContain('"quiet":{"line"');
    expect(runSave).not.toContain('quiet months passed');
    expect(runSave).not.toMatch(/quiet(Run|Mark|Book)/);
    // A month ended by hand has no such line on its card.
    expect(handCard?.quiet).toBeUndefined();
  });

  it('Greece at peace has no army that waits, so the run skips no question a press of ENTER would have asked', () => {
    expect(handBright.every((n) => n === 0)).toBe(true);
  });

  it('a war read in begins with no run in hand, and old saves need nothing', () => {
    expect(afterLoad.need.months).toBe(0);
    expect(afterLoad.end).toEqual({ ok: false, line: '', list: [], months: 0, to: '' });
  });

  it('a war newer than the hand-over is the first reason told', () => {
    expect(ownWar.declared).toBe(true);
    expect(ownWar.need.stop).toBe(true);
    expect(ownWar.need.key).toBe('war');
    expect(ownWar.need.why).toBe('You are now at war with Bulgaria.');
    expect(ownWar.end.line).toMatch(/^One month passed: it is now [A-Z][a-z]+ 19\d\d\. Stopped because: You are now at war with Bulgaria\.$/);
    // every reason that holds is listed, the most pressing first
    const rank = (k: string): number => QUIET_REASONS.findIndex((r) => r.key === k);
    for (let i = 1; i < ownWar.need.reasons.length; i++) expect(rank(ownWar.need.reasons[i].key)).toBeGreaterThanOrEqual(rank(ownWar.need.reasons[i - 1].key));
  });

  it('the question is cheap: a few thousandths of a second, beside a month\'s end of most of a second', () => {
    const mean = asked.reduce((a, b) => a + b, 0) / asked.length;
    expect(asked.length).toBeGreaterThanOrEqual(4);
    expect(mean).toBeLessThan(100); // (3 to 6 ms in the cloud's wars of 51 months; the bound is loose for a busy machine)
  });
});

describe('a Finnish war: no month that needs him is run past', () => {
  let presses: Press[];
  let wentToWar: { at: number; key: string; why: string } | null;

  beforeAll(() => {
    start('FIN');
    presses = [];
    wentToWar = null;
    let months = 0;
    while (months < 6) {
      const wasAtWar = !!TC.view().atWar;
      const p = press();
      months += p.months;
      presses.push(p);
      if (!wasAtWar && !!TC.view().atWar && !wentToWar) wentToWar = { at: presses.length, key: p.need.key, why: p.need.why };
    }
  }, 600_000);

  it('a battle of his, a declaration of war on him and a red alarm each stop the run that month', () => {
    for (const p of presses) expect(p.missed, p.end.line).toEqual([]);
  });

  it('where war came to him in these months, the run stopped in that month and said who declared it', () => {
    // (In the cloud's wars of 24 December 2026 the Soviet Union declared in November 1939. The rules of the war are not
    // this file's to pin: if war comes, this is how the run must tell it.)
    if (wentToWar) {
      expect(wentToWar.key).toBe('war');
      expect(wentToWar.why).toMatch(/ has declared war on you\.$|^You are now at war with /);
    }
  });
});

describe('the rules\' side reads only what he is shown, and keeps nothing', () => {
  const block = between(bridge, '// ---- Run the quiet months (release 2) ----', '\nfunction endMonth() {');

  it('the doorway offers the three calls, and no name of the block is another module\'s', () => {
    // (radio silence has a quietList of its own, which the secret service's page reads: the run's list is quietMeanwhile)
    expect(bridge).toContain("import { quietList, quietPlacesAt, quietView,");
    expect(block).not.toMatch(/function (quietList|quietView|quietPlacesAt|quietArmies|quietPlaces)\b/);
    expect(block).toContain('function quietMeanwhile(s: Game, run: QuietRun): string[] {');
    expect(bridge).toMatch(/\n  needsYou, quietBegin, quietEnd,\n/);
    expect(block).toContain('function needsYou() {');
    expect(block).toContain('function quietBegin() {');
    expect(block).toContain('function quietEnd(cause?: string) {');
  });

  it('enemy armies come from the player\'s own sight, and the rest from his lists, alarms and card', () => {
    expect(block).toContain('for (const a of visibleArmies(s)) {');
    expect(block).not.toMatch(/\bs\.corps\b/);
    expect(block).toContain('homeAlarms(s, me.id)');
    expect(block).toContain('quietRowSigns(quietRows(s), mark ? mark.rows : null, quietNames(s))');
    expect(block).toContain('offersLook(s).count');
  });

  it('a reading that fails stops the run: it never runs on blind', () => {
    expect(block).toContain("catch { signs = [{ key: 'list', why: 'The staff could not read this month for you: look at it yourself.' }]; }");
  });

  it('the hand-over is marked only while a run is in hand, in memory, and a war begun or read in drops it', () => {
    const end = between(bridge, '\nfunction endMonth() {', '\n}\n');
    expect(end).toContain('if (quietRun) { try { quietMark = quietMarkOf(s); } catch { quietMark = null; } }');
    expect(end).toContain('quietNote(');
    expect(count(bridge, 'quietRun = null; quietMark = null; quietCard = null;')).toBe(2); // (start, and load)
    // The line is laid on the card for the screen and left out of the save.
    expect(bridge).toContain('if (lastCard) flags.monthCard = lastCard.quiet ? { ...lastCard, quiet: undefined } : lastCard;');
    expect(block).not.toMatch(/s\.flags(\.|\[)[^;\n]*=[^=]/); // (no flag of the war is written here)
  });

  it('a town hit a little stops no run where he has said once that they are repaired every month; one in ruins always does', () => {
    // (Breaking the game on purpose, 26 December 2026: a Germany that had handed everything over was stopped 24 times in six years by
    // "Enemy aircraft have damaged Hamburg: it pays less until it is repaired.", with nothing for him to do about it.)
    expect(block).toMatch(/if \(ruin\) why\.push\(`Enemy aircraft have left \$\{ruin\.town\} in ruins\.`\);/);
    expect(block).toContain("else if (hurt && !townsKept(s, 'repairs')) why.push(");
  });

  it('nothing the bare engine of the 3D game lacks', () => {
    for (const text of [block, readFileSync('src/campaign/quiet.ts', 'utf8') as string]) {
      expect(text).not.toMatch(/structuredClone|setTimeout|performance\.|process\.|crypto\.|\bfetch\(|TextEncoder|new URL|Intl\.|toSorted|findLast|\.at\(|Object\.groupBy|replaceAll|\(\?<[=!]/);
    }
  });
});

describe('the switch', () => {
  it('is a console variable that is off until the ship list sets it, with a launch word', () => {
    expect(controller).toMatch(/TAutoConsoleVariable<int32> CVarQuietMonths\(\s*TEXT\("tc\.UI\.QuietMonths"\), 0,/);
    const style = between(controller, 'bool ACampaignPlayerController::IsQuietMonthsStyle()', '\n}\n');
    expect(style).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterQuietMonths"))');
    expect(style).toContain('return bAsked || CVarQuietMonths.GetValueOnGameThread() != 0;');
    expect(controllerH).toContain('static bool IsQuietMonthsStyle();');
  });

  it('ships on, as a row of its own directly after HOLD THIS LINE, that OPTIONS lists under THE MONTH\'S END', () => {
    const rows = ship.split('\n');
    const at = rows.findIndex((l) => l.includes('TEXT("quietmonths")'));
    const row = rows[at];
    expect(row).toMatch(/\{ TEXT\("quietmonths"\), EKind::Variable, TEXT\("Map: RUN QUIET MONTHS, until something needs you"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.QuietMonths"\), true, TEXT\(".*"\), false \},$/);
    expect(count(ship, 'TEXT("quietmonths")')).toBe(1);
    expect(count(ship, 'TEXT("tc.UI.QuietMonths")')).toBe(1);
    // directly after the hold order's row: one line of comment between them and nothing else
    expect(rows[at - 1].trim().startsWith('// ---- (release 2, tc.UI.QuietMonths;')).toBe(true);
    expect(rows[at - 2]).toContain('{ TEXT("holdorder"), EKind::Variable, ');
    // (its name's subject, "Map:", would put it on the map's shelf; that one was full on 24 December 2026, so the table
    // names the four switches of the month and they stand together under THE MONTH'S END)
    expect(shelvesH).toContain('{ TEXT("r2:quietmonths"), TEXT("month") }');
    expect(shelvesH).toContain('{ TEXT("Map:"), TEXT("map") }');
    // What the row tells him is what the button does, and its first sentence fits a short card (45 letters).
    const words = /TEXT\("Map: RUN QUIET MONTHS, until something needs you"\), TEXT\("([^"]+)"\)/.exec(row)![1];
    expect(words.startsWith('RUN QUIET MONTHS under END THE MONTH. ')).toBe(true);
    expect(words).toContain('twelve at most');
    expect(words).toContain('Any key or click stops it after the month in hand.');
    expect(words.endsWith('Off: END THE MONTH alone, as before.')).toBe(true);
    // Its note says where it comes from and how it is taken out.
    expect(row).toContain('the campaign playtest of 24 Dec 2026, finding 1');
    expect(row).toContain('Tools/map_feel/quietmonths.steps.txt');
  });
});

describe('the button', () => {
  const chip = between(hud, 'TSharedRef<SWidget> QuietMonthsChip()', '\n\t\t}\n');

  it('stands under END THE MONTH and NEXT ARMY in the same stack, and only with the switch on', () => {
    const stack = between(hud, 'Chip(NextArmyPill())', 'THE MONTH AT SEA');
    expect(stack).toContain('Chip(QuietMonthsChip())');
    expect(count(hud, 'QuietMonthsChip()')).toBe(2); // (made once, laid once)
    expect(chip).toContain('if (!Controller.IsValid() || !ACampaignPlayerController::IsQuietMonthsStyle())');
    expect(chip).toContain('return Controller->IsQuietRunOn() || (Controller->GetSession() && !Controller->IsWatching() && Controller->GetSession()->GetView().bHumanUp);');
    expect(chip).toContain('.Visibility_Lambda([QuietRunShown]() { return QuietRunShown() ? EVisibility::Visible : EVisibility::Collapsed; })');
  });

  it('is smaller than END THE MONTH and never lit: the quiet chip\'s size and leather', () => {
    expect(chip).toContain('SNew(SBox).WidthOverride(252.0f).HeightOverride(25.0f)');
    expect(chip).toContain('SNew(SButton).ButtonStyle(&NoButton).ContentPadding(FMargin(0.0f)).IsFocusable(false)');
    expect(chip).toContain('SNew(SBorder).BorderImage(&RearChipBrush)');
    expect(chip).toContain('SNew(STextBlock).Font(Typed(8.5f, true)).ColorAndOpacity(QuietRunInk)');
  });

  it('says what it is, counts the months while it runs, and a press on it stops the run', () => {
    expect(chip).toContain('return FText::FromString(TEXT("RUN QUIET MONTHS"));');
    expect(chip).toContain('TEXT("QUIET MONTH %d  \\u00B7  ANY KEY STOPS"), Controller->QuietRunMonths() + 1)');
    expect(chip).toContain('return FText::FromString(TEXT("THE RUN IS STOPPING"));');
    expect(chip).toContain('.OnClicked_Lambda([this]() { if (Controller.IsValid()) { Controller->RunQuietMonths(); } return FReply::Handled(); })');
    // No words of it are another button's (a picture step presses by words): not END THE MONTH, not THIS MONTH.
    for (const words of ['RUN QUIET MONTHS', 'ANY KEY STOPS', 'THE RUN IS STOPPING']) {
      expect(words.includes('END THE MONTH') || words.includes('THIS MONTH') || words.includes('NEXT'), words).toBe(false);
    }
    expect(count(hud, 'TEXT("RUN QUIET MONTHS")')).toBe(1);
  });

  it('its tip says what it does and what stops it', () => {
    const tip = /\.ToolTipText\(FText::FromString\(TEXT\("([^"]+)"\)\)\)/.exec(chip)![1];
    expect(tip.startsWith('Ends this month, then every quiet month after it, twelve at most.')).toBe(true);
    for (const said of ['war declared on you', 'an enemy on or beside your ground', 'a battle of your army, a raid or sea fight that cost you dear', 'a red alarm', 'a warning or an offer', 'a goal won or lost', 'something built or designed', 'money for something new']) expect(tip, said).toContain(said);
    expect(tip).toContain('Any key or click stops it after the month in hand.');
    expect(tip).toContain('Armies that wait without orders or hold a line do not stop it.');
    // the ship row's words name the same things
    const row = ship.split('\n').find((l) => l.includes('TEXT("quietmonths")')) ?? '';
    for (const said of ['war declared on you', 'an enemy on or beside your ground', 'a battle of your army, a raid or sea fight that cost you dear', 'a red alarm', 'a warning or an offer', 'a goal won or lost', 'something built or designed', 'money for something new']) expect(row, said).toContain(said);
  });
});

describe('the run on the screen', () => {
  const run = between(controller, 'void ACampaignPlayerController::RunQuietMonths()', '\n}\n');
  const goesOn = between(controller, 'bool ACampaignPlayerController::QuietMonthGoesOn()', '\n}\n');
  const ends = between(controller, 'void ACampaignPlayerController::EndQuietRun(const TCHAR* Cause)', '\n}\n');
  const tick = between(controller, 'void ACampaignPlayerController::TickQuietRun()', '\n}\n');
  const endMonth = between(controller, 'void ACampaignPlayerController::EndMonth()', '\n}\n');
  const answered = between(controller, 'void ACampaignPlayerController::MonthAnswered()', '\n}\n');
  const finish = between(controller, 'void ACampaignPlayerController::FinishMonth()', '\n}\n');

  it('every month of a run is ended by EndMonth itself, the path ENTER takes', () => {
    expect(run).toMatch(/QuietRun\.bStepping = true;\s*EndMonth\(\);\s*QuietRun\.bStepping = false;/);
    expect(tick).toMatch(/QuietRun\.bStepping = true;\s*EndMonth\(\);\s*QuietRun\.bStepping = false;/);
    // and by nothing else: the rules' month end is asked for in one place, as before
    expect(count(controller, 'Session->EndMonthAside(')).toBe(1);
    expect(count(controller, 'EndMonth();') - count(controller, '::EndMonth();')).toBeGreaterThanOrEqual(2);
    expect(endMonth).toContain('QuietRun.bSent = QuietRun.bOn && QuietRun.bStepping;');
    expect(endMonth).toContain('bQuietPressTaken = QuietRun.bSent;');
  });

  it('a run begins only on his own free turn, with the rules\' yes', () => {
    expect(run).toMatch(/if \(!IsQuietMonthsStyle\(\) \|\| !CanRunQuietMonths\(\)\)\s*\{\s*return;\s*\}/);
    expect(run).toContain('if (!QuietWarBegun || !QuietWarBegun->QuietBegin())');
    const can = between(controller, 'bool ACampaignPlayerController::CanRunQuietMonths() const', '\n}\n');
    expect(can).toContain('QuietWarNow->GetView().bHumanUp && !QuietWarNow->GetView().Human.IsEmpty()');
    expect(can).toContain('&& !bWatching && !bMonthTurning && !IsTableBusy() && !IsAnswering() && !Scramble.bVisible && !EndAsk.bVisible;');
  });

  it('armies that wait without orders do not hold a run: its own press is not asked about them', () => {
    expect(endMonth).toMatch(/if \(QuietRun\.bOn && QuietRun\.bStepping\)\s*\{[^}]*EndAsk\.bVisible = false;[^}]*EndAskedTurn = Session->GetView\(\)\.Turn;/);
  });

  it('any other press of END THE MONTH, any key and any click ask it to stop after the month in hand', () => {
    expect(endMonth).toMatch(/if \(QuietRun\.bOn && !QuietRun\.bStepping\)\s*\{\s*QuietRun\.bStopAsked = true;\s*return;\s*\}/);
    expect(run).toMatch(/if \(QuietRun\.bOn\)\s*\{[^}]*QuietRun\.bStopAsked = true;\s*return;\s*\}/);
    expect(tick).toContain('EKeys::GetAllKeys(QuietKeys);');
    expect(tick).toMatch(/if \(WasInputKeyJustPressed\(QuietKey\)\)\s*\{\s*QuietRun\.bStopAsked = true;/);
    expect(tick).toMatch(/if \(QuietRun\.bStopAsked\)\s*\{[^}]*EndQuietRun\(TEXT\("asked"\)\);/);
    // a month being played is never cut short
    expect(tick).toContain('if (bMonthTurning || QuietRun.bSent || QuietRun.NextAt <= 0.0)');
  });

  it('after each month the rules are asked, and it stops for their reason, his key, or twelve months', () => {
    expect(answered).toMatch(/if \(QuietRun\.bOn && QuietRun\.bSent && QuietMonthGoesOn\(\)\)\s*\{\s*QuietRun\.bPassing = true;\s*FinishMonth\(\);\s*QuietRun\.bPassing = false;\s*QuietRun\.NextAt = FPlatformTime::Seconds\(\) \+ QuietRunBreath;\s*return;\s*\}/);
    expect(goesOn).toContain('const bool bQuietKnown = QuietWarAsked && QuietWarAsked->NeedsYou(bQuietNeeds, bQuietFull, QuietWhy);');
    expect(goesOn).toContain('if (!Month.Fallen.IsEmpty() || QuietRun.bCardCame || bQuietEnding || (bQuietKnown && bQuietNeeds))');
    expect(goesOn).toMatch(/else if \(!bQuietKnown\)\s*\{\s*QuietCause = TEXT\("held"\);/); // (no answer: it stops, it never runs on blind)
    expect(goesOn).toMatch(/else if \(QuietRun\.bStopAsked\)\s*\{\s*QuietCause = TEXT\("asked"\);/);
    expect(goesOn).toMatch(/else if \(bQuietFull \|\| QuietRun\.Months >= QuietRunMost\)\s*\{\s*QuietCause = TEXT\("most"\);/);
    expect(controller).toContain('constexpr int32 QuietRunMost = 12;');
    // an enemy raid that meets his fighters is a battle of his: its card comes as ever, and the run stops with that month
    expect(answered).toMatch(/if \(QuietRun\.bOn && Month\.Scramble\.bValid\)\s*\{\s*QuietRun\.bCardCame = true;\s*\}/);
  });

  it('a month the run passes has no card, seals, banners or films; the month it stops at opens its card by itself', () => {
    expect(finish).toContain('const bool bShowsNow = !QuietRun.bPassing && (');
    expect(finish).toContain('if (IsMomentBannerStyle() && !bShowsNow && !QuietRun.bPassing)');
    expect(finish).toMatch(/if \(QuietRun\.bPassing\)\s*\{\s*bMonthCardDue = false;\s*\}\s*else if \(bQuietCardOwed && bCard\)\s*\{\s*bMonthCardDue = true;\s*\}\s*else\s*\{\s*bQuietCardOwed = false;/);
    expect(finish).toContain('if (bCard && bScripted && !QuietRun.bPassing)');
    expect(finish).toContain('TEXT("%s. Running the quiet months: %d of %d at most. Any key stops the run."), *View.Date, QuietRun.Months, QuietRunMost)');
    expect(finish).toContain('Notify(QuietStopLine + Warning, 14.0);');
    expect(ends).toContain('if (QuietWarEnded && QuietWarEnded->QuietEnd(Cause, QuietSaid) && QuietEnded > 0)');
    expect(ends).toMatch(/QuietStopLine = QuietSaid;\s*bQuietCardOwed = true;/);
    expect(controller).toMatch(/const bool bQuietOpens = bQuietCardOwed;\s*bQuietCardOwed = false;\s*if \(!bLay \|\| bMonthReportOpens \|\| bQuietOpens\)/);
    // every month it passes is kept as every month is: the save is FinishMonth's own, untouched
    expect(count(finish, 'Mode->SaveCampaign(')).toBe(2);
  });

  it('a card, a question or a film over the table is never answered by the run: it stops there', () => {
    expect(tick).toMatch(/if \(Newsreel\.bOn \|\| Announcements\.Num\(\) > 0 \|\| IsTableBusy\(\) \|\| Scramble\.bVisible \|\| EndAsk\.bVisible\)\s*\{\s*EndQuietRun\(TEXT\("held"\)\);/);
    // the last month's table and its save are finished before the rules are asked anything more, a stop included
    expect(tick.indexOf('if (Afterwards.Num() > 0 || IsAnswering())')).toBeGreaterThan(-1);
    expect(tick.indexOf('if (Afterwards.Num() > 0 || IsAnswering())')).toBeLessThan(tick.indexOf('EndQuietRun(TEXT("asked"));'));
    expect(tick).toContain('if (QuietNow < QuietRun.NextAt)');
  });

  it('a picture step waits for a run, and a war begun or read in drops it', () => {
    const busy = between(controller, 'bool ACampaignPlayerController::IsBusyForSteps() const', '\n}\n');
    expect(busy).toContain('|| QuietRun.bOn || bQuietCardOwed;');
    expect(controller).toMatch(/QuietRun = FQuietRun\(\);\s*bQuietCardOwed = false;\s*QuietStopLine\.Reset\(\);\s*ForgetScramble\(\);/);
    expect(controller).toMatch(/\n\tTickQuietRun\(\);\n/);
  });

  it('the session asks the rules by their three calls, which read beside the war', () => {
    expect(session).toContain('TEXT("needsYou"), TEXT("quietBegin"), TEXT("quietEnd")');
    expect(session).toContain('return CallRules(TEXT("quietBegin"), TEXT("[]"), QuietBegun) && QuietBegun.IsValid() && QuietBegun->TryGetBoolField(TEXT("ok"), bQuietBegun) && bQuietBegun;');
    const needs = between(session, 'bool FCampaignSession::NeedsYou(bool& bOutStop, bool& bOutFull, FString& OutWhy)', '\n}\n');
    expect(needs).toMatch(/bOutStop = true;\s*bOutFull = false;/); // (until the rules have answered, the month is taken to need him)
    expect(needs).toContain('if (!CallRules(TEXT("needsYou"), TEXT("[]"), QuietAnswer) || !QuietAnswer.IsValid() || !QuietAnswer->TryGetBoolField(TEXT("stop"), bQuietStop))');
    expect(session).toContain('CallRules(TEXT("quietEnd"), FString::Printf(TEXT("[%s]"), *JsonQuote(Cause)), QuietEnded)');
    for (const decl of ['bool QuietBegin();', 'bool NeedsYou(bool& bOutStop, bool& bOutFull, FString& OutWhy);', 'bool QuietEnd(const FString& Cause, FString& OutLine);']) expect(sessionH).toContain(decl);
  });
});

describe('the card a run stops on', () => {
  const card = between(hud, 'void LayOutMonthCard(const FMonthCard& Card)', '// 2. The red band');

  it('reads the line and the list from the rules\' card', () => {
    expect(viewH).toMatch(/FString QuietLine;\s*TArray<FString> QuietList;/);
    expect(session).toMatch(/if \(Told->TryGetObjectField\(TEXT\("quiet"\), QuietTold\) && QuietTold && QuietTold->IsValid\(\)\)\s*\{\s*\(\*QuietTold\)->TryGetStringField\(TEXT\("line"\), Month\.QuietLine\);\s*\(\*QuietTold\)->TryGetStringArrayField\(TEXT\("list"\), Month\.QuietList\);/);
  });

  it('leads with the line, under the title and above everything else, and lists what happened meanwhile under it', () => {
    expect(card).toContain('if (!Card.QuietLine.IsEmpty())');
    expect(card).toContain('SNew(STextBlock).Text(FText::FromString(Card.QuietLine)).Font(Serif(TEXT("Bold"), 16)).ColorAndOpacity(Cream).AutoWrapText(true)');
    expect(card).toContain('for (const FString& QuietStopItem : Card.QuietList)');
    expect(card).toContain('SNew(STextBlock).Text(FText::FromString(QuietStopItem)).Font(Font(TEXT("Regular"), 11)).ColorAndOpacity(Muted).AutoWrapText(true)');
    // after the title's row (GIVE ORDERS is its last button) and before the lesson note and the bands
    expect(card.indexOf('TEXT("GIVE ORDERS")')).toBeLessThan(card.indexOf('if (!Card.QuietLine.IsEmpty())'));
    expect(card.indexOf('if (!Card.QuietLine.IsEmpty())')).toBeLessThan(card.indexOf('SNew(SStaffNote)'));
  });
});

describe('names that stand nowhere else in their file (the Mac builds with -Wshadow -Werror)', () => {
  it('every local of the piece is declared once', () => {
    const once: [string, string, string][] = [
      ['controller', controller, 'const FCampaignSession* QuietWarNow = GetSession();'],
      ['controller', controller, 'FCampaignSession* QuietWarBegun = GetSession();'],
      ['controller', controller, 'FCampaignSession* QuietWarAsked = GetSession();'],
      ['controller', controller, 'FCampaignSession* QuietWarEnded = GetSession();'],
      ['controller', controller, 'bool bQuietNeeds = true;'],
      ['controller', controller, 'bool bQuietFull = false;'],
      ['controller', controller, 'FString QuietWhy;'],
      ['controller', controller, 'const bool bQuietKnown = '],
      ['controller', controller, 'bool bQuietEnding = false;'],
      ['controller', controller, 'const FAnnouncement& QuietTold : Month.Announcements'],
      ['controller', controller, 'const TCHAR* QuietCause = nullptr;'],
      ['controller', controller, 'const int32 QuietEnded = QuietRun.Months;'],
      ['controller', controller, 'FString QuietSaid;'],
      ['controller', controller, 'const double QuietNow = FPlatformTime::Seconds();'],
      ['controller', controller, 'static TArray<FKey> QuietKeys;'],
      ['controller', controller, '[](const FKey& QuietEach)'],
      ['controller', controller, 'for (const FKey& QuietKey : QuietKeys)'],
      ['controller', controller, 'const bool bQuietOpens = bQuietCardOwed;'],
      ['session', session, 'TSharedPtr<FJsonObject> QuietBegun;'],
      ['session', session, 'bool bQuietBegun = false;'],
      ['session', session, 'TSharedPtr<FJsonObject> QuietAnswer;'],
      ['session', session, 'bool bQuietStop = true;'],
      ['session', session, 'TSharedPtr<FJsonObject> QuietEnded;'],
      ['session', session, 'bool bQuietEnded = false;'],
      ['session', session, 'const TSharedPtr<FJsonObject>* QuietTold = nullptr;'],
      ['hud', hud, 'const FLinearColor QuietRunInk(FColor::FromHex(TEXT("B9A06A")));'],
      ['hud', hud, 'auto QuietRunShown = [this]()'],
      ['hud', hud, 'TSharedRef<SVerticalBox> QuietStopBlock = SNew(SVerticalBox)'],
      ['hud', hud, 'for (const FString& QuietStopItem : Card.QuietList)'],
    ];
    for (const [file, text, decl] of once) expect(count(text, decl), `${file}: ${decl}`).toBe(1);
    // ...and under no other type: a name follows a type only where it is declared.
    const typed = (name: string): RegExp => new RegExp(`(?:\\bbool|\\bint32|\\bdouble|\\bFString&?|\\bauto|\\bFLinearColor|FCampaignSession\\*|TCHAR\\*|FAnnouncement&|FKey&|TArray<FKey>|TSharedPtr<FJsonObject>\\*?|TSharedRef<SVerticalBox>) ${name}\\b`, 'g');
    const names: [string, string[]][] = [
      [controller, ['QuietWarNow', 'QuietWarBegun', 'QuietWarAsked', 'QuietWarEnded', 'bQuietNeeds', 'bQuietFull', 'QuietWhy', 'bQuietKnown', 'bQuietEnding', 'QuietTold', 'QuietCause', 'QuietEnded', 'QuietSaid', 'QuietNow', 'QuietKeys', 'QuietEach', 'QuietKey', 'bQuietOpens']],
      [session, ['QuietBegun', 'bQuietBegun', 'QuietAnswer', 'bQuietStop', 'QuietEnded', 'bQuietEnded', 'QuietTold']],
      [hud, ['QuietRunInk', 'QuietRunShown', 'QuietStopBlock', 'QuietStopItem']],
    ];
    for (const [text, list] of names) for (const name of list) expect((text.match(typed(name)) ?? []).length, name).toBe(1);
    // No local takes the name of a member of the controller, or of the file's own constants.
    for (const member of ['QuietRun', 'bQuietCardOwed', 'QuietStopLine', 'bQuietPressTaken']) expect((controller.match(typed(member)) ?? []).length, member).toBe(0);
    for (const constant of ['QuietRunMost', 'QuietRunBreath']) expect((controller.match(typed(constant)) ?? []).length, constant).toBe(1);
  });

  it('the members and the file\'s own constants are declared once each', () => {
    for (const member of ['FQuietRun QuietRun;', 'bool bQuietCardOwed = false;', 'FString QuietStopLine;', 'bool bQuietPressTaken = false;', 'bool QuietMonthGoesOn();', 'void EndQuietRun(const TCHAR* Cause);', 'void TickQuietRun();', 'void RunQuietMonths();', 'bool CanRunQuietMonths() const;']) expect(count(controllerH, member), member).toBe(1);
    expect(count(controller, 'constexpr int32 QuietRunMost = 12;')).toBe(1);
    expect(count(controller, 'constexpr double QuietRunBreath = 0.35;')).toBe(1);
  });
});

describe('the picture steps', () => {
  const list = steps.split('\n').filter((l) => l.trim() && !l.startsWith('#'));

  it('Greece from the first day: the button pressed, the card it stops on, and a month ended by hand beside it', () => {
    expect(list).toEqual(['start\tGRE 1939-09 seed 1', 'key\tspace', 'press\tRUN QUIET MONTHS', 'close', 'press\tRUN QUIET MONTHS', 'close', 'end-month', 'key\tr', 'close']);
  });

  it('their notes say how to run them, and what each picture must show, in the rules\' own words', () => {
    expect(steps).toContain('tc.UI.QuietMonths');
    expect(steps).toContain('-TheaterQuietMonths');
    expect(steps).toContain('-TheaterR2Without=quietmonths');
    const flat = steps.replace(/\n# /g, ' ');
    expect(flat).toContain('"Two quiet months passed: it is now November 1939. Stopped because: Bids are waiting: 4 bids stand for your Greek exports."');
    expect(flat).toContain('"The treasury went from 2,235 to 4,190."');
    expect(flat).toContain('"One month passed: it is now December 1939. Stopped because: 5,167 lies idle: it would pay for an infantry corps, or a market hall at Salonika."');
    expect(flat).toContain('"October 1939. Running the quiet months: 1 of 12 at most. Any key stops the run."');
    expect(flat).toContain('NO brass-edged block');
  });
});
