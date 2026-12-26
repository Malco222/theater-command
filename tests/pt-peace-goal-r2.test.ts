// The Pacific playtest of 24 December 2026, from a war as America: Japan's offer of peace was accepted, and only
// afterwards did the objectives page say that "Japan beaten" was out of reach. A peace that would give up an open
// objective of the player's says so where the peace is made (the room PEACE TALKS: a line of the enemy's row and the
// last sentence of the button's own words), and the objectives page says what "beaten" asks for. Words only: the
// page is read twice and the saved game is the same before and after.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { capture, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { CLASSES } from '../src/campaign/navy';
import { parleyMonth, setParley } from '../src/campaign/parley';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { nat: string; title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { sections: { heading: string; rows: Row[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page | null } }).TC;

const COST = 'Mind your objective "Victory on two oceans": it asks for Japan beaten, and a country that signs a peace has not been beaten. That objective cannot be won while the peace holds.';

function america(): Game {
  const g = startOpen(createGame(17, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  setParley(g, true);
  declareWar(g, 'JAP', 'USA');
  parleyMonth(g);
  return g;
}
/** Japan losing the war with the player's America: its fleets gone, its armies worn, islands of its own taken since the war began. */
function japanLosing(g: Game): void {
  for (const f of g.fleets) if (f.nat === 'JAP') for (const k of CLASSES) f.ships[k] = 0;
  for (const c of g.corps) if (c.nat === 'JAP' && !c.dead) c.str = 0.2;
  for (const name of ['Truk', 'Saipan', 'Palau', 'Kwajalein', 'Eniwetok', 'Okinawa', 'Iwo Jima', 'Formosa', 'Taihoku']) {
    const r = g.byName[name];
    if (!r || r.ctrl !== 'JAP') continue;
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== 'USA') removeCorps(g, c);
    capture(g, r, 'USA');
  }
  for (let i = 0; i < 6; i++) { g.turn++; parleyMonth(g); }
}
const japanRow = (): Row => TC.page('peace')!.sections.flatMap((s) => s.rows).find((r) => r.nat === 'JAP')!;

let atWar: string, beaten: string;
beforeAll(() => {
  const g = america();
  atWar = saveGame(g);
  japanLosing(g);
  beaten = saveGame(g);
}, 600000);

describe('a peace that gives an objective up says so before it is made', () => {
  it('while Japan will not talk, the room says nothing of objectives', () => {
    TC.load(atWar);
    const row = japanRow();
    expect(row.buttons[0].label).toBe('ASK FOR PEACE');
    expect(row.buttons[0].tip).toBe('Ask Japan for peace. It answers at once, and asking costs nothing.');
    expect(row.lines.join(' ')).not.toMatch(/objective/);
  });

  it('where Japan would sign, the row and the button name the objective the peace gives up', () => {
    TC.load(beaten);
    const before = TC.save().text;
    const row = japanRow();
    expect(row.lines[row.lines.length - 1]).toBe(COST);
    expect(row.tones![row.lines.length - 1]).toBe('amber');
    expect(row.buttons).toHaveLength(1);
    expect(row.buttons[0].tip.endsWith(` and a truce of 24 months follows. ${COST}`)).toBe(true);
    // Reading the room changes nothing.
    japanRow();
    expect(TC.save().text).toBe(before);
  });

  it('the objectives page says what beaten asks for', () => {
    TC.load(atWar);
    const goals = TC.page('goals') as unknown as { sections: { rows: { lines: string[] }[] }[] } | null;
    const words = JSON.stringify(goals);
    expect(words).toContain('Still in the war: it counts the day it capitulates, and a peace signed with it does not count.');
    // (And what makes it give up: Moscow fell in a war of 26 December 2026, and nothing said how near the end was.)
    expect(words).toMatch(/does not count\. (It gives up once|[^."]+ gives up without a treaty once) its will to fight is spent: about \d+% is left\./);
  });
});
