// The sea field says when release 2's own water is on (captains mind their own side's torpedoes). The 3D scene's
// "Friendly torpedoes" words come on only where the field it is handed carries ownWater (SeaFeed.cpp reads
// field.ownWater), so both places that write a sea field for the scene write it: the recorder (tools/sea-record/field.ts
// recordField, each recording's field as record.ts writes it) and TC.seaStart (battle-bridge.ts, the live battle's
// field). Each says ownWater: true only where the battle's ticket has own water on (place.ownWater, which the sim itself
// reads), and with it off has no ownWater key at all, so the field is the field as before. Look only: no rule, number or
// result reads it.
import { describe, expect, it } from 'vitest';
import { SEA } from '../src/battle/sea/numbers';
import { PRACTICE } from '../src/battle/sea/practice';
import { SeaSim } from '../src/battle/sea/sim';
import { plainTicket, setOwnWater } from '../src/battle/sea/ticket';
import { createGame } from '../src/campaign/game';
import { sail, zoneOf } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';
import { recordField } from '../tools/sea-record/field';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

type Field = Record<string, unknown>;

/**
 * A practice card's field as the recorder writes it: its ticket as record.ts ticketOf builds it (own water on by
 * default there, off with SEA_OWN_WATER=0), the sim on that ticket, and the piece's month and place.
 */
function recorded(name: string, ownWater: boolean): Field {
  const p = PRACTICE.find((x) => x.name === name)!;
  const t = plainTicket({ att: p.att, def: p.def, seed: 239, human: null, zoneName: p.sea, title: p.name, ownWater });
  expect(t.place.ownWater === true).toBe(ownWater);
  return recordField(t, new SeaSim(t), { when: { year: 1941, month: 6 }, latLon: [37.0, 15.5] });
}

describe("the recorder's field", () => {
  it.each(['Light ships against battleships', 'Two battle lines'])('%s: ownWater: true with own water on, no ownWater key with it off, the rest the same', (name) => {
    const on = recorded(name, true), off = recorded(name, false);
    expect(on.ownWater).toBe(true);
    expect('ownWater' in off).toBe(false);
    expect(Object.keys(off)).toEqual(['size', 'edge', 'zoneName', 'title', 'date', 'when', 'lat', 'lon', 'att', 'def', 'classes', 'torp', 'strike', 'wind']);
    const { ownWater, ...rest } = on;
    void ownWater;
    expect(JSON.stringify(rest)).toBe(JSON.stringify(off));
  });
});

const fleet = (g: Game, nat: string, name: string): Fleet => g.fleets.find((f) => f.nat === nat && f.name === name)!;

/**
 * A grand campaign as Britain at the player's first month, own water on or off, with the Home Fleet and the German
 * Battle Fleet on patrol in one sea: the British close brings a fleet action there.
 */
function meet(seed: number, sea: string, on: boolean): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  setOwnWater(g, on);
  const z = zoneOf(g, sea);
  expect(sail(g, fleet(g, 'UK', 'Home Fleet'), z, 'patrol')).toBe(true);
  expect(sail(g, fleet(g, 'GER', 'Battle Fleet'), z, 'patrol')).toBe(true);
  return g;
}

/** That action found by TC.seaLook and opened by TC.seaStart, as the 3D game calls them; the campaign is untouched. */
function started(seed: number, sea: string, on: boolean): { field: Field; view: unknown } {
  const g = meet(seed, sea, on);
  const TC = battleCalls({ game: () => g, attack: () => null });
  const before = saveGame(g);
  const look = TC.seaLook();
  expect(look.actions.length).toBe(1);
  expect(look.actions[0].ticket.place.ownWater === true).toBe(on);
  const st = TC.seaStart(look.actions[0].key);
  expect(st).not.toBeNull();
  expect(saveGame(g)).toBe(before);
  return st as { field: Field; view: unknown };
}

describe("TC.seaStart's field", () => {
  it.each([[5, 'norw'], [5, 'nsea']] as const)('seed %i, %s: ownWater: true with own water on, no ownWater key with it off, the rest the same', (seed, sea) => {
    const on = started(seed, sea, true), off = started(seed, sea, false);
    expect(on.field.ownWater).toBe(true);
    expect('ownWater' in off.field).toBe(false);
    expect(Object.keys(off.field)).toEqual(['size', 'edge', 'zoneName']);
    expect(off.field).toEqual({ size: SEA.field.size, edge: SEA.field.edge, zoneName: off.field.zoneName });
    const { ownWater, ...rest } = on.field;
    void ownWater;
    expect(JSON.stringify(rest)).toBe(JSON.stringify(off.field));
  });
});
