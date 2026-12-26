// The picture steps of the war meetings (Tools/war_table/war-table.steps.txt): each press is made here on the saved war that
// lies beside it, by the words it names, and every sentence the file tells the Mac's reader to look for is asked of the rules.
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
const steps = read('../unreal/TheaterCommand/Tools/war_table/war-table.steps.txt');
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
/** The place a step's press finds: by its act, by its words alone, or by words that hold them. */
function find(v: any, words: string): Place {
  const all = places(v), one = all.find((x) => x.act === words) ?? all.find((x) => x.words === words) ?? all.find((x) => x.words.includes(words));
  expect([words, !!one, one?.ok]).toEqual([words, true, true]);
  return one!;
}

describe('the war table\'s picture steps say what the rules give', () => {
  it('numbers its 25 steps', () => {
    expect(orders).toHaveLength(25);
    for (const i of [1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25]) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
  });

  it('plays from the switch to the month after', () => {
    TC().load(read(`../unreal/TheaterCommand/Tools/war_table/${orders[0][1]}`)); TC().r2Ship(SHIP);
    let v: any = null;
    const seen: Record<number, any> = {};
    orders.forEach(([verb, what], k) => {
      const n = k + 1;
      if (verb === 'press' && n === 6) { expect(TC().act('warmeetingrule:on').ok).toBe(true); return; }
      if (verb === 'press' && (what === 'HOST A MEETING' || what === 'LETTERS AND PROMISES')) { expect(diplomacy()[what]).toMatch(/^table:/); v = TC().warTable(diplomacy()[what]); } else if (verb === 'press' && n > 9) v = TC().warTable(find(v, what).act);
      else if (verb === 'close' && n > 9) v = TC().warTable('table:leave');
      else if (verb === 'end-month') TC().endMonth();
      seen[n] = v && JSON.parse(JSON.stringify({ ...v, view: 0 }));
      // (WHERE YOU STAND stands beside them since the row goodname is on, 26 December 2026)
      if (n === 8) expect(Object.keys(diplomacy())).toEqual(['HOST A MEETING', 'SEND WORD TO AN ALLY', 'WHERE YOU STAND']);
      if (n === 22) expect(Object.keys(diplomacy())).toEqual(['HOST A MEETING', 'SEND WORD TO AN ALLY', 'LETTERS AND PROMISES', 'WHERE YOU STAND']);
    });
    const says = (n: number, ...parts: string[]): void => { const t = plain(JSON.stringify(seen[n]).replace(/\\"/g, '"')); for (const p of parts) { expect([n, p, t.includes(p)]).toEqual([n, p, true]); expect([p, notes.includes(p)]).toEqual([p, true]); } };
    says(9, 'Call your allies to the table?', 'It takes 10 political capital, and you have 30. Your allies come again in October at the earliest.');
    says(10, 'Where do we fight next?', 'The enemy stands on my own land, and you talk of Sedan?', 'Strike at Sedan, and I will feel it on my own front.', 'Sedan, May', 'Hold Antwerp', 'My staff is sure of Sedan. We will win there.');
    expect(seen[10].cards.map((c: any) => [c.name, c.stance])).toEqual([['Belgium', 'against'], ['France', 'for']]);
    expect(seen[12].cards.map((c: any) => c.stance)).toEqual(['for', 'for']);
    says(13, 'Sedan: who does what?', 'Attack Sedan in May', 'WILL SHAKE ON IT');
    expect(seen[13].columns.map((c: any) => c.badge)).toEqual(['WORTH IT', 'WILL SHAKE ON IT', 'WILL SHAKE ON IT']);
    says(14, 'SWEETEN FRANCE\'S DEAL');
    says(15, 'Everyone said yes. Do you believe them?');
    says(16, 'Letters and promises', 'You shake hands with Belgium and France.');
    expect(seen[16].promises).toHaveLength(4);
    says(17, 'A message to France', 'No. Germany is too strong for me on that front. I can hold there, but not attack.');
    says(18, '2 corps are a large part of my army. But I will do it if you send 200 in money a month.', 'AGREE: 200 IN MONEY A MONTH');
    says(19, 'You shake hands with France.');
    expect(seen[20].open).toBe('');
    says(23, 'Letters and promises');
    expect(seen[24].look).toBeGreaterThanOrEqual(0);
  }, 120_000);
});

/** The war table's doors on DIPLOMACY, by their words. */
function diplomacy(): Record<string, string> {
  const out: Record<string, string> = {};
  const go = (x: any): void => { if (Array.isArray(x)) x.forEach(go); else if (x && typeof x === 'object') { if (typeof x.id === 'string' && x.id.startsWith('table:') && x.label) out[x.label] = x.id; Object.values(x).forEach(go); } };
  go(TC().view());
  return out;
}
