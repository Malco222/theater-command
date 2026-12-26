// The way to ships for a country that has none (release 2; the campaign playtest of 25 December 2026, find 30: Belgium
// fought on from the Congo for two years, and every page said "You have no ships to carry them". A shipyard at Matadi and
// two troopships would have taken three corps to Greece, and the player found that by trying.)
//
//   shipsWay   what a country without shipping would have to build before its troops can cross the sea, with the town and
//              the prices the BUILD screen shows; null where it has ships, or where no harbour of its own can take a yard.
//
// It reads the BUILD screen's own reckoning (raiseboard.ts) and orders nothing.
import { ARSENAL } from './arsenal';
import { BUDGET } from './economy';
import { raiseBoard } from './raiseboard';
import { townName } from './towns';
import type { Game } from './types';

export interface ShipsWay {
  /** The harbour (-1 where every slip is busy), whether a shipyard has to go up there first and what it costs (0: one stands), and a troopship's price, both as the screen shows money. */
  region: number; yard: number; ship: number;
  /** What is on order already: the ships themselves, or the yard they need. */
  begun: 'ship' | 'yard' | null;
}

export function shipsWay(g: Game, nat: string): ShipsWay | null {
  if (!g.nations[nat] || g.nations[nat].sealift > 0) return null;
  const u = raiseBoard(g, nat)?.units.find((x) => x.id === 'tp');
  if (!u) return null;
  const shown = (pp: number): number => Math.round(pp * BUDGET.scale), ship = shown(u.cost);
  const need = u.needs.find((x) => x.k === 'yard'), fix = need?.fix?.do === 'yard' ? need.fix : null, queue = g.nations[nat].queue;
  const laid = queue.find((b) => b.what === 'ship' && b.item === 'tp'), rising = queue.find((b) => b.what === 'work' && b.item === 'yard');
  if (laid) return { region: laid.region, yard: 0, ship, begun: 'ship' };
  if (need?.ok) return { region: u.city, yard: 0, ship, begun: null };
  if (rising) return { region: rising.region, yard: 0, ship, begun: 'yard' };
  return fix && fix.region >= 0 ? { region: fix.region, yard: shown(fix.cost), ship, begun: null } : null;
}

const money = (n: number): string => n.toLocaleString('en-US');
/** The same in a sentence or two; '' where there is nothing to say. */
export function shipsWayWords(g: Game, nat: string): string {
  const w = shipsWay(g, nat);
  if (!w) return '';
  const at = w.region >= 0 ? ` at ${townName(g.regions[w.region])}` : '', n = ARSENAL.ships.tp.count, each = `${money(w.ship)}, to carry ${n === 1 ? 'one corps' : `${n} corps`} a month`;
  return w.begun === 'ship' ? `Your first troopships are being built${at}.`
    : w.begun === 'yard' ? `A shipyard is going up${at}. Then you can order troopships there (${each}).`
    : w.yard ? `A shipyard${at} (${money(w.yard)}) and then troopships (${each}) would take them over the sea: order both under BUILD.`
    : `Troopships built${at} (${each}) would take them over the sea: order them under BUILD.`;
}
