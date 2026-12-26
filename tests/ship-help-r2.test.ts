// Help that only ships can bring (the newcomer's night of 26 December 2026). March 1941: Singapore empty but for its coast
// guns, four Japanese corps next door in Johore, and a row that said "your ships can bring 4 corps more this month, from
// Mombasa or Tobruk among others" while no button anywhere brought one. MOVE THE ARMY has the button now, the row names it and
// stands red and first, and one press puts the troops ashore the same month.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import { addCorps, computeSupply, createGame, setWar } from '../src/campaign/game';
import { NIGHT } from '../src/campaign/nightpresses';
import { liftLeft } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
interface Row { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SHIP: string[] = [];
const cpp: string = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8');
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const clear = (g: Game, r: Region): void => { const gone = new Set<Corps>([...r.units, ...(r.garr ?? [])].filter((c) => c.kind !== 'fort')); for (const c of gone) c.dead = true; g.corps = g.corps.filter((c) => !gone.has(c)); r.units = r.units.filter((c) => !gone.has(c)); r.garr = []; };

/** Britain at war with Japan: nobody in Singapore but its coast guns, so many Japanese corps of three divisions in Johore, two British ones at Rangoon. */
function malaya(japanese: number): Game {
  const g = startOpen(createGame(7, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  setWar(g, 'UK', 'JAP');
  for (const name of ['Singapore', 'Johore', 'Kuala Lumpur', 'Ipoh', 'Penang', 'Kota Bharu']) clear(g, g.byName[name]);
  g.byName.Johore.ctrl = 'JAP'; g.byName.Johore.since = g.turn;
  for (let i = 1; i <= japanese; i++) addCorps(g, 'JAP', `Test army ${i}`, 'inf', 3, 'Johore', {});
  for (const i of [1, 2]) addCorps(g, 'UK', `Burma corps ${i}`, 'inf', 3, 'Rangoon', {});
  computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return war();
}
const war = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const todo = (): { t: string; tip: string; tone?: number }[] => (TC().view() as { todo: { t: string; tip: string; tone?: number }[] }).todo;
const help = (): Row | undefined => (TC().page('moves') as { sections: { heading: string; rows: Row[] }[] }).sections.filter((s) => /^HELP FOR A TOWN/.test(s.heading)).flatMap((s) => s.rows).find((r) => r.title.startsWith('Singapore'));
const ashore = (g: Game): Corps[] => g.byName.Singapore.units.filter((c) => !c.dead && c.nat === 'UK' && c.kind !== 'fort');

afterEach(() => { NIGHT.shiphelp = true; });

describe('help by sea for a threatened town', () => {
  it('has a row with its chance and a button, and the press puts the troops ashore this month', () => {
    const g = malaya(4), r = g.byName.Singapore, row = help();
    expect(row?.title).toMatch(/help by sea$/);
    expect(row!.lines.join(' ')).toMatch(/can be there this month\. With (it|them) there the enemy's chance to take it is about \d+%, against \d+% now\./);
    const press = row!.buttons[0], n = press.label === 'SHIP THIS ONE' ? 1 : Number(/^SHIP THESE (\d)$/.exec(press.label)![1]);
    expect(press).toMatchObject({ act: `moves:shiphelp:${r.id}`, ok: true });
    const lift = liftLeft(g, 'UK');
    expect(ashore(g)).toHaveLength(0);
    expect(TC().act(press.act)).toMatchObject({ ok: true, note: expect.stringMatching(/sailed to Singapore and (is|are) ashore there\.$/) });
    const after = war();
    expect(ashore(after)).toHaveLength(n);
    expect(liftLeft(after, 'UK')).toBe(lift - n);
  }, 90000);

  it('stands red and first on the list, which names the button', () => {
    malaya(4);
    const rows = todo(), row = rows.find((x) => x.t === 'SINGAPORE IS THREATENED');
    expect(row?.tone).toBe(2);
    expect(rows.indexOf(row!)).toBe(0);
    expect(row!.tip).toMatch(/your ships can bring .+ this month.+on MOVE THE ARMY, has the button that ships them\./);
  }, 90000);

  it('can be left out by its switch', () => {
    NIGHT.shiphelp = false;
    malaya(4);
    expect(help()?.title ?? '').not.toMatch(/help by sea/);
    expect(todo().find((x) => x.t === 'SINGAPORE IS THREATENED')?.tip).not.toMatch(/button that ships them/);
  }, 90000);
});
