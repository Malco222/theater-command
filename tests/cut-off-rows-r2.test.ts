// Garrisons cut off, a force ashore with no harbour, and a goal town threatened from the sea (release 2; the Pacific
// playtest and the landings' notes of 24 December 2026; src/campaign/forgotten.ts and troubleabroad.ts seaThreat).
//
// Wake's three American corps ran out of stores and no row of the chief of staff's list said so (find A37): the list
// counted the corps that lay down their arms, and an island's garrison withers instead. A force put ashore whose harbour
// was blown up as it fell starved in its second month. And Saipan, one of the four towns of Japan's long campaign, fell
// with no warning, for no road leads to it (find J41). Each has a row now, by what his own side sees.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, atWar, capture, createGame, declareWar, removeCorps } from '../src/campaign/game';
import { setFog } from '../src/campaign/intel';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { goalThreats } from '../src/campaign/troubleabroad';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

const LONG = 240000;
interface Todo { k: string; t: string; tip: string; tone?: number; sort?: string }
const TC = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { todo: Todo[] } };
/** The chief of staff's list as the 3D game is handed it, for the war as it stands. */
const list = (g: Game): Todo[] => { TC.load(saveGame(g)); return TC.view().todo; };

/** The whole world in January 1942, Japan at war with the western powers, in one power's hands and with its month open. */
function war(human: string): Game {
  const g = startOpen(createGame(3, human));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  for (const e of ['USA', 'UK', 'NED', 'AUS']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
  for (const a of ['GER', 'ITA']) if (!atWar(g, a, 'USA')) declareWar(g, a, 'USA');
  g.turn = 28;
  setFog(g, false);
  return g;
}
const empty = (g: Game, r: Region): void => { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); };
/** A place in one nation's hands for a good while, with so many corps of its own on it and nobody else. */
function hold(g: Game, place: string, nat: string, corps: number): Corps[] {
  const r = g.byName[place];
  empty(g, r);
  if (r.ctrl !== nat) capture(g, r, nat);
  r.since = 20;
  return Array.from({ length: corps }, (_, i) => addCorps(g, nat, `${place} No. ${i + 1}`, 'inf', 1, place, {}));
}
describe('a town his campaign asks for, threatened from the sea', () => {
  const saipan = (g: Game): Todo | undefined => list(g).find((r) => /^SAIPAN IS THREATENED$/.test(r.t));
  it('by a fleet seen off it that outnumbers his own there; and not by a few ships, nor where his own stand', () => {
    const g = war('JAP'), r = g.byName['Saipan'];
    hold(g, 'Saipan', 'JAP', 1);
    for (const f of g.fleets) f.stance = 'port';
    expect(saipan(g)).toBeUndefined();
    const f = g.fleets.filter((x) => x.nat === 'USA').sort((a, b) => (b.ships.dd + b.ships.ca) - (a.ships.dd + a.ships.ca))[0];
    f.zone = r.seas[0]; f.stance = 'patrol';
    const x = saipan(g)!;
    expect(x).toMatchObject({ k: `goto:${r.id}`, tone: 1 });
    expect(x.tip).toMatch(/off Saipan, and your side has fewer ships there to meet it\. Troops can come ashore there from the sea\. Saipan is a town your long campaign, .+, asks for\. You have one corps in it\. More can come only by sea: /);
    expect(goalThreats(g, 'JAP').find((y) => y.region === r.id)).toMatchObject({ how: 'sea', by: 'USA', fleet: f.id });
    const few = { ...f.ships };
    f.ships = { bb: 0, cv: 0, ca: 1, dd: 2, ss: 0 };
    expect(saipan(g), 'three ships').toBeUndefined();
    f.ships = few;
    const mine = g.fleets.filter((y) => y.nat === 'JAP');
    for (const y of mine) { y.zone = r.seas[0]; y.stance = 'patrol'; }
    expect(saipan(g), 'his own fleets lie off it').toBeUndefined();
  }, LONG);
  it('by an island one sea off that the enemy has just taken; and no longer once that is months past', () => {
    const g = war('JAP');
    hold(g, 'Saipan', 'JAP', 1);
    for (const f of g.fleets) f.stance = 'port';
    const truk = g.byName['Truk'];
    empty(g, truk); capture(g, truk, 'USA'); truk.since = g.turn - 1;
    const x = saipan(g)!;
    expect(x.tone).toBe(1);
    expect(x.tip).toMatch(/^The United States took Truk in [A-Z][a-z]+ 194\d, (on the same sea as|one sea from) Saipan\. Troops can come ashore there from the sea\. /);
    truk.since = g.turn - 6;
    expect(saipan(g)).toBeUndefined();
  }, LONG);
});
