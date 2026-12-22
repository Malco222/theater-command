// The field a fleet-action recording opens with (record.ts): TC.seaStart's field, and what it leaves to the ticket.
// Its own file, with nothing of Node's in it, so the tests can read the recorder's field without running the recorder.

import type { Side } from '../../src/battle/core/types';
import { SEA } from '../../src/battle/sea/numbers';
import type { SeaSim } from '../../src/battle/sea/sim';
import type { SeaTicket } from '../../src/battle/sea/types';

/** Where and when a set piece is dressed for (record.ts SetPiece): its month, and its latitude and longitude. */
export interface FieldLook { when: { year: number; month: number }; latLon: [number, number] }

/** The recording's field for an action fought on ticket 't' by sim 's'. */
export function recordField(t: SeaTicket, s: Pick<SeaSim, 'wind' | 'windSpeed'>, P: FieldLook) {
  const sideOut = (side: Side) => ({ nat: t[side].nat, adj: t[side].adj, human: t[side].human, fleets: t.place.fleets.filter((f) => f.side === side).map((f) => ({ id: f.id, name: f.name, ships: f.ships })) });
  return {
    size: SEA.field.size, edge: SEA.field.edge, zoneName: t.place.zoneName,
    // (what TC.seaStart's field leaves to the ticket: the scene's title, date and navies; and the look's own inputs)
    title: t.title, date: t.date, when: P.when, lat: P.latLon[0], lon: P.latLon[1], att: sideOut('att'), def: sideOut('def'),
    classes: Object.fromEntries(Object.entries(SEA.classes).map(([c, k]) => [c, { len: k.len, beam: k.beam, speed: k.speed, turn: k.turn, reach: k.reach }])),
    torp: { travel: SEA.torp.travel, radius: SEA.torp.radius }, strike: { windup: SEA.strike.windup, radius: SEA.strike.radius },
    // The look's wind (L6): the battle's own bearing it blows from and its speed (SeaSim.wind, windSpeed: hashes of the seed).
    wind: { from: s.wind, speed: s.windSpeed },
    // Release 2's own water (captains mind their own side's torpedoes): on only where the battle's ticket has it on
    // (place.ownWater, which the sim itself reads), so the scene's "Friendly torpedoes" words come on for this battle
    // (SeaFeed.cpp reads field.ownWater). Off, there is no key and the field is as before. Look only.
    ...(t.place.ownWater ? { ownWater: true as const } : {}),
  };
}
