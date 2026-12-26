// The picture steps of 'Your word follows you' (Tools/war_table/war-name.steps.txt): each press is made here on the saved war
// that lies beside it, by the words it names, and every sentence the file tells the Mac's reader to look for is asked of the rules.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/war_table/war-name.steps.txt');
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#')).map((l) => l.split('\t'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

interface Place { act: string; words: string; ok: boolean }
/** Everything on the table that can be pressed, in the view's order. */
function places(v: any): Place[] {
  const out: Place[] = [];
  const go = (x: any): void => {
    if (Array.isArray(x)) x.forEach(go);
    else if (x && typeof x === 'object') {
      if (typeof x.act === 'string' && x.act) out.push({ act: x.act, words: x.label ?? x.text ?? x.title ?? x.name ?? '', ok: x.ok !== false });
      for (const k of Object.keys(x)) if (k !== 'view') go(x[k]);
    }
  };
  go(v);
  return out;
}
/** The place a step's press finds: by its act, or by its words alone (the page paints a button's words in capitals). */
function find(v: any, words: string): Place {
  const all = places(v), one = all.find((x) => x.act === words) ?? all.find((x) => x.words === words) ?? all.find((x) => x.words.toUpperCase() === words);
  expect([words, !!one, one?.ok]).toEqual([words, true, true]);
  return one!;
}
/** The war table's doors on DIPLOMACY, by their words. */
function diplomacy(): Record<string, string> {
  const out: Record<string, string> = {};
  const go = (x: any): void => { if (Array.isArray(x)) x.forEach(go); else if (x && typeof x === 'object') { if (typeof x.id === 'string' && x.id.startsWith('table:') && x.label) out[x.label] = x.id; Object.values(x).forEach(go); } };
  go(TC().view());
  return out;
}

describe('the picture steps of Your word follows you say what the rules give', () => {
  it('numbers its 34 steps, and the row they show ships on', () => {
    expect(orders).toHaveLength(34);
    for (const i of [1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34]) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
    expect(SHIP).toContain('goodnamerule');
    expect(SHIP).toContain('warmeetingrule');
  });

  it('plays from the switch to the month after, and to the walk out at the end', () => {
    TC().load(read(`../unreal/TheaterCommand/Tools/war_table/${orders[0][1]}`)); TC().r2Ship(SHIP);
    expect(TC().view().date).toBe('January 1942');
    expect(TC().view().goodname).toBe(true);
    expect(TC().view().todo.map((t: { t: string }) => t.t)).toContain('ROMANIA CALLS ON YOU');
    let v: any = null;
    const seen: Record<number, any> = {};
    orders.forEach(([verb, what], k) => {
      const n = k + 1;
      if (verb === 'press' && !v?.open && diplomacy()[what]) v = TC().warTable(diplomacy()[what]);
      else if (verb === 'press' && v?.open) v = TC().warTable(find(v, what).act);
      else if (verb === 'close' && v?.open) v = TC().warTable('table:leave');
      else if (verb === 'end-month') { TC().endMonth(); v = null; }
      if (n === 25) expect(TC().view().date).toBe('February 1942');
      seen[n] = v && JSON.parse(JSON.stringify({ ...v, view: 0 }));
      if (n === 7 || n === 26 || n === 29) expect(Object.keys(diplomacy())).toEqual(['HOST A MEETING', 'SEND WORD TO AN ALLY', 'LETTERS AND PROMISES', 'WHERE YOU STAND']);
    });
    const says = (n: number, ...parts: string[]): void => { const t = plain(JSON.stringify(seen[n]).replace(/\\"/g, '"')); for (const p of parts) { expect([n, p, t.includes(p)]).toEqual([n, p, true]); expect([p, notes.includes(p)]).toEqual([p, true]); } };
    // The page, its three counts and his part of the war.
    says(8, 'How the world sees Italy', 'YOUR PART IN THE WAR OF THE AXIS', 'FADING', 'You field 21% of your alliance\'s army and carry 5% of its fighting in the last three months.',
      'Romania has called on you. The letter lies under LETTERS AND PROMISES. No answer at all is the worst answer.');
    expect(seen[8].open).toBe('name');
    // (the bar's three counts are put into words by the page's own drawing, WarTableLook.cpp)
    expect(seen[8].name.counts).toEqual({ friend: 6, neutral: 42, enemy: 7 });
    for (const p of ['6 COUNTRIES COUNT YOU A FRIEND', '42 ARE NEITHER', '7 SEE AN ENEMY']) expect([p, notes.includes(p)]).toEqual([p, true]);
    const look = read('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/WarTableLook.cpp');
    for (const p of ['"COUNTRIES COUNT YOU A FRIEND"', '"ARE NEITHER"', '"SEE AN ENEMY"']) expect(look).toContain(p);
    // A country picked, and the tabs.
    says(9, 'COUNTS YOU A FRIEND', 'It stands in your alliance.', 'WHAT THAT CHANGES', 'It pays for an attack you promise when it sees it. Keep a promise, and it pays ahead.');
    expect(seen[9].name.pick.nat).toBe('GER');
    says(10, 'THE COUNTRIES OF YOUR ALLIANCE');
    expect(seen[10].name.rows.map((r: { tag: string }) => r.tag)).toEqual(['ALLY', 'ALLY', 'ALLY', 'ALLY', 'ALLY', 'ALLY']);
    says(11, 'THE COUNTRIES YOU ARE AT WAR WITH');
    says(12, 'AT WAR WITH YOU', 'You are at war. Only a country that goes its own way can ask an enemy to let it out.');
    expect(seen[12].name.pick.nat).toBe('SOV');
    // The two ways out: a question each, and nothing has happened.
    says(13, 'Walk out of the Axis tonight?', 'You are gone today. Germany, Romania, Hungary and 3 more wake up to the news.', 'Every ally you leave remembers it for the rest of the war, and the whole world hears that you walk out on your friends.');
    expect(seen[14].name.place.ask ?? null).toBeNull();
    says(15, 'Your allies are told today. You stay until April, and can change your mind until then.', 'Your old allies think a little less of you for about two years. Nobody else holds it against you.');
    expect(seen[16].name.place.buttons.map((b: { label: string }) => b.label)).toEqual(['GIVE NOTICE', 'WALK OUT TONIGHT']);
    expect(seen[17].open).toBe('');
    // The letter, his word, and what the page says of it.
    says(19, 'Letters and promises', 'I have 23 of the Soviet Union\'s divisions in front of me, and your army has not attacked at all. Send me 2 corps at Ploiesti by March.', 'COUNT ON ME', 'NOT NOW');
    says(20, 'You give your word. Romania counts on you.', 'Bring 2 corps to Ploiesti.');
    expect(seen[20].letters).toEqual([]);
    expect(seen[20].promises).toHaveLength(1);
    expect(seen[20].promises[0]).toMatchObject({ head: 'YOU TO ROMANIA', badge: 'BY MARCH', text: 'Bring 2 corps to Ploiesti.' });
    for (const p of ['YOU TO ROMANIA', 'BY MARCH']) expect([p, notes.includes(p)]).toEqual([p, true]);
    says(23, 'Romania counts on your word. Keep it, and the whole alliance hears of it.');
    // The month after.
    expect(seen[27].kicker).toMatch(/^WHERE YOU STAND\s+·\s+FEBRUARY 1942$/);
    expect(notes).toContain('FEBRUARY 1942');
    expect(seen[27].name.part.note).toBe('Romania counts on your word. Keep it, and the whole alliance hears of it.');
    // Walking out, and what the world remembers of it.
    expect(seen[31].name.place.ask).toMatchObject({ title: 'Walk out of the Axis tonight?', yes: { label: 'WALK OUT TONIGHT', act: 'table:name:yes', ok: true } });
    expect(orders[31]).toEqual(['press', 'table:name:yes']);
    says(32, 'You have left the Axis. Your old allies woke up to the news.', 'You have gone your own way since February 1942. Nobody drags you into a war, and you can deal with both sides. Nobody comes when you are in trouble, either.', 'WHAT THE WORLD REMEMBERS OF YOU', 'You walked out on your allies overnight.', 'Fades by February 1946, never quite forgotten.');
    expect(seen[32].name.counts).toEqual({ friend: 0, neutral: 42, enemy: 13 });
    for (const p of ['0 COUNTRIES COUNT YOU A FRIEND', '42 ARE NEITHER', '13 SEE AN ENEMY']) expect([p, notes.includes(p)]).toEqual([p, true]);
    expect(seen[32].name.record.map((d: { good: boolean }) => d.good)).toEqual([false]);
    // The chip "What you did": the list in the ladder's place, the country beside it as it was, and no second list under it.
    says(33, 'ALL THAT THE WORLD STILL REMEMBERS OF YOU, THE NEWEST FIRST');
    expect(seen[33].name.tabs.filter((b: { on?: boolean }) => b.on).map((b: { label: string }) => b.label)).toEqual(['What you did']);
    expect([seen[33].name.rows, seen[33].name.record, seen[33].name.pick.nat]).toEqual([[], [], seen[32].name.pick.nat]);
    expect(seen[33].name.all.map((d: { when: string; text: string; fades: string; good: boolean }) => [d.when, d.text, d.fades, d.good])).toEqual([['February 1942', 'You walked out on your allies overnight.', 'Fades by February 1946, never quite forgotten.', false]]);
    expect(seen[34].open).toBe('');
  }, 120_000);
});
