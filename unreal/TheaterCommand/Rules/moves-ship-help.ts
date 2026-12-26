// (Release 2; the newcomer's night playtest of 26 December 2026. "SINGAPORE IS THREATENED ... No army of yours can come by
// road or rail. By sea, your ships can bring 4 corps more this month, from Mombasa or Tobruk among others", and no button
// anywhere that brings one: a first-time Britain loses Singapore looking for it.) The help only ships can bring to a town the
// chief's list calls threatened, on MOVE THE ARMY beside the help that marches (moves-help.ts): the corps that can be ashore
// there this month, by the ship move's own rules (troubleabroad.ts seaHelpers), what they would change, and one press.
//
// It takes nobody from a harbour with the enemy next door, leaves somebody in his capital and in every other town the list
// warns of, sends nobody over a sea on which many would drown, and is not offered where the town would be lost all the same.
// (Switch: `shiphelp` in data/campaign/nightpresses.json.)

import { allied, atWar, ensureSupply, placeName } from '../../../src/campaign/game';
import { chanceAgainst } from '../../../src/campaign/arrived';
import { helpTo } from '../../../src/campaign/danger';
import { orderSeaMarch, planSeaMarch } from '../../../src/campaign/marches';
import { liftLeft } from '../../../src/campaign/navy';
import { NIGHT } from '../../../src/campaign/nightpresses';
import { inWords } from '../../../src/campaign/rifles';
import { armyOf } from '../../../src/campaign/joint';
import { seaHelpers, seaRoom } from '../../../src/campaign/troubleabroad';
import type { Corps, Game } from '../../../src/campaign/types';
import type { HelpTown } from './moves-help';
import { NOT_UP, cap, listed, type PageRow } from './page-words';

/** The most corps one press ships to one town; the share of the men that may be caught at sea; the enemy's chance from which the town is lost with them too, and the one that needs nobody more. */
const MOST = 4, RISK = 0.25, LOST = 0.85, SAFE = 0.05;

interface ShipHelp { x: HelpTown; go: Corps[]; risk: number; now: number | null; then: number | null }

/** The corps for one town, or null where a road brings somebody within the month, no ship can, or it would change nothing. */
function shipsTo(g: Game, me: string, x: HelpTown, seen: Uint8Array, towns: readonly HelpTown[]): ShipHelp | null {
  const r = g.regions[x.region], room = Math.min(MOST, Math.floor(liftLeft(g, me)));
  if (x.shut || !r.port || room < 1) return null;
  const road = helpTo(g, me, x.region, x.via === undefined ? [x.region] : [x.region, x.via], seen);
  if (road && road.months <= 1) return null;
  const go: Corps[] = [], risks = new Map<Corps, number>();
  let risk = 0;
  for (const h of seaHelpers(g, me, r).from) {
    const p = h.port;
    if (p.nb.some((j) => seen[j] && g.regions[j].units.some((c) => !c.dead && c.kind !== 'fort' && atWar(g, me, armyOf(c))))) continue;
    const here = p.units.filter((c) => !c.dead && c.kind !== 'fort' && allied(g, armyOf(c), me)).length;
    const stays = p.id === g.nations[me].capital || x.leave?.includes(p.id) || towns.some((t) => t.region === p.id) ? 1 : 0;
    let may = here - stays;
    for (const c of h.corps) {
      if (go.length >= room || may < 1) break;
      if (!seaRoom(g, me, r, [...go, c])) continue;
      const plan = planSeaMarch(g, c, x.region);
      if (!plan.ok || !plan.now || !plan.way || plan.way.risk >= RISK) continue;
      go.push(c); may--; risks.set(c, plan.way.risk); risk = Math.max(risk, plan.way.risk);
    }
  }
  if (!go.length) return null;
  // (No more than the town needs: the rest of the month's shipping stays free, and fewer men cross.)
  const now = chanceAgainst(g, r, seen);
  let then = chanceAgainst(g, r, seen, go);
  for (let n = 1; then !== null && then <= SAFE && n < go.length; n++) {
    const fewer = chanceAgainst(g, r, seen, go.slice(0, n));
    if (fewer !== null && fewer <= SAFE) { go.length = n; then = fewer; risk = Math.max(...go.map((c) => risks.get(c)!)); }
  }
  return then !== null && then >= LOST ? null : { x, go, risk, now, then };
}

const pct = (v: number): number => Math.min(99, Math.max(1, Math.round(v * 100)));
/** "two corps from Aden and one from Mombasa": where they sail from. */
function whence(g: Game, go: readonly Corps[]): string {
  const by = new Map<number, number>();
  for (const c of go) by.set(c.reg, (by.get(c.reg) ?? 0) + 1);
  return listed([...by].map(([id, n], i) => `${inWords(n)}${i ? '' : ' corps'} from ${placeName(g.regions[id].name)}`));
}

function shipRow(g: Game, h: ShipHelp, up: boolean): PageRow {
  const n = h.go.length, one = n === 1, them = one ? 'it' : 'them', town = h.x.town;
  ensureSupply(g);
  const odds = h.now === null || h.then === null ? '' : ` With ${them} there the enemy's chance to take it is about ${pct(h.then)}%${h.now - h.then >= 0.05 ? `, against ${pct(h.now)}% now` : ''}.`;
  const alone = new Set(h.go.map((c) => c.reg)).size === 1;
  const sea = h.risk >= 0.05 ? `${alone ? 'About' : 'Up to'} ${pct(h.risk)}% of the men ${alone ? '' : 'on one of the crossings '}would be caught at sea by enemy ships and aircraft.` : '';
  const hungry = g.human && !g.supply[g.human]?.[h.x.region] ? `No supplies would reach ${them} at ${town}.` : '';
  return {
    nat: g.regions[h.x.region].ctrl, title: `${town}  \u00B7  threatened  \u00B7  help by sea`,
    lines: [h.x.words, `${cap(whence(g, h.go))} can be there this month.${odds}`, sea, hungry].filter(Boolean), tones: ['', '', ...(sea ? ['amber'] : []), ...(hungry ? ['amber'] : [])],
    buttons: [
      { label: one ? 'SHIP THIS ONE' : `SHIP THESE ${n}`, act: `moves:shiphelp:${h.x.region}`, ok: up, tip: up ? `Ships ${whence(g, h.go)} to ${town} this month. Your ships carry ${n === 1 ? 'one corps' : `${inWords(n)} corps`} fewer for anything else until the month ends.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${h.x.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

/** The rows for these towns, no corps in two of them. `towns`: all that his list warns of, which keep their last troops. */
export function shipHelpRows(g: Game, up: boolean, asked: HelpTown[], seen: Uint8Array, towns: HelpTown[]): { town: string; row: PageRow }[] {
  const me = g.human, out: { town: string; row: PageRow }[] = [], gone = new Set<Corps>();
  if (!NIGHT.shiphelp || !me || !up) return out;
  for (const x of asked) {
    const h = shipsTo(g, me, x, seen, towns);
    if (!h || h.go.some((c) => gone.has(c))) continue;
    for (const c of h.go) gone.add(c);
    out.push({ town: x.town, row: shipRow(g, h, up) });
  }
  return out;
}

/** A press on its button (`moves:shiphelp:<province>`): what it did, in one sentence. */
export function shipHelp(g: Game, towns: HelpTown[], region: number, seen: Uint8Array): { ok: boolean; note: string } {
  const x = towns.find((t) => t.region === region), h = x && g.human && NIGHT.shiphelp ? shipsTo(g, g.human, x, seen, towns) : null;
  const from = h ? new Map(h.go.map((c) => [c, c.reg])) : null, went = h?.go.filter((c) => !orderSeaMarch(g, c, region).why) ?? [];
  if (!h || !from || !went.length) return { ok: false, note: 'No ship can bring anybody there now.' };
  const there = went.filter((c) => c.reg === region).length, n = went.length;
  return { ok: true, note: `${cap(inWords(n))} corps ${there === n ? `${n === 1 ? 'has' : 'have'} sailed to ${h.x.town} and ${n === 1 ? 'is' : 'are'} ashore there` : `${n === 1 ? 'is' : 'are'} on the way to ${h.x.town} by sea`}.` };
}
