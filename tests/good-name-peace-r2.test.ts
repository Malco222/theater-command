// "Your word follows you" (release 2, row goodname), a peace of his own inside an alliance: the room PEACE TALKS says
// what it does to his name before he signs. The break-it playtest of 26 December 2026: Britain, still in the Allies,
// bought its peace with Japan while America, Australia, New Zealand and China fought on, nothing was written, and all
// of them went on counting it a friend. A war of his that ends while allies of his fight that enemy on is counted by
// each of them as the month closes (ownroad.ts ownPeaces, tests/good-name-r2), and the row where the peace can be
// signed today says so: its last line in amber, and the last sentence of the button that signs. Switched off, the
// room is the room it was. Words only: the page is read twice and the saved game is the same before and after.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { capture, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { setGoodName } from '../src/campaign/goodname';
import { CLASSES } from '../src/campaign/navy';
import { leftFighting, peaceName } from '../src/campaign/ownroad';
import { parleyMonth, setParley } from '../src/campaign/parley';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string; danger?: boolean }
interface Row { nat: string; title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { sections: { heading: string; rows: Row[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page | null } }).TC;

const NAME = 'Your name: Britain, Australia, Canada and 3 more fight on against Japan, and will remember that you made your own peace.';
const japanRow = (): Row => TC.page('peace')!.sections.flatMap((s) => s.rows).find((r) => r.nat === 'JAP')!;

let game: Game, on: string, off: string, weak: string;
beforeAll(() => {
  // America in the Allies, at war with Japan beside Britain and its dominions; Japan has offered America a peace
  // (the fixture of tests/pt-peace-goal-r2: its fleets gone, islands of its own taken, six months counted).
  const g = startOpen(createGame(17, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  setParley(g, true);
  declareWar(g, 'JAP', 'USA');
  g.nations.USA.align = 'allies';
  declareWar(g, 'JAP', 'UK');
  parleyMonth(g);
  for (const f of g.fleets) if (f.nat === 'JAP') for (const k of CLASSES) f.ships[k] = 0;
  for (const c of g.corps) if (c.nat === 'JAP' && !c.dead) c.str = 0.2;
  for (const name of ['Truk', 'Saipan', 'Palau', 'Kwajalein', 'Eniwetok', 'Okinawa', 'Iwo Jima', 'Formosa', 'Taihoku']) {
    const r = g.byName[name];
    if (!r || r.ctrl !== 'JAP') continue;
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== 'USA') removeCorps(g, c);
    capture(g, r, 'USA');
  }
  for (let i = 0; i < 6; i++) { g.turn++; parleyMonth(g); }
  off = saveGame(g);
  setGoodName(g, true);
  // (An enemy whose army is broken is nobody's grievance; Japan's is whole again below.)
  weak = saveGame(g);
  for (const c of g.corps) if (c.nat === 'JAP' && !c.dead) c.str = 1;
  on = saveGame(g);
  game = g;
}, 600000);

describe('a peace of his own says what it does to his name before it is signed', () => {
  it('the row and the button that signs name the allies it leaves fighting', () => {
    expect(leftFighting(game, 'JAP')).toEqual(['UK', 'CAN', 'SAF', 'NEP', 'AUS', 'NZL']);
    expect(peaceName(game, 'JAP')).toBe(NAME);
    TC.load(on);
    const before = TC.save().text;
    const row = japanRow();
    expect(row.lines.at(-1)).toBe(NAME);
    expect(row.tones!.at(-1)).toBe('amber');
    expect(row.tones).toHaveLength(row.lines.length);
    expect(row.buttons.map((b) => [b.label, b.danger])).toEqual([['ACCEPT', true]]);
    expect(row.buttons[0].tip.endsWith(` ${NAME}`)).toBe(true);
    // (It comes after what the peace costs in objectives, and reading the room changes nothing.)
    expect(row.lines.at(-2)).toMatch(/^Mind your objective /);
    japanRow();
    expect(TC.save().text).toBe(before);
  });

  it('switched off, and against an enemy whose army is broken, the room says nothing of his name', () => {
    TC.load(off);
    const plain = japanRow();
    expect(plain.lines.join(' ')).not.toMatch(/Your name/);
    expect(plain.buttons[0].tip).not.toMatch(/Your name/);
    TC.load(on);
    expect(japanRow().lines.slice(0, -1)).toEqual(plain.lines);
    TC.load(weak);
    expect(japanRow().lines).toEqual(plain.lines);
  });
});
