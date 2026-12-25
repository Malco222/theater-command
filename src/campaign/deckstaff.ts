// Your own carriers wait for you (deckswait.ts): what waits, the chief's row for it, and the strike the admirals fly
// when the player ends his month with none planned.
import { decksWould, fleetFound, seaStaff } from './carriers';
import { DECKSWAIT, decksWait, decksWaitOn } from './deckswait';
import { byHand, deskDef } from './depth';
import { fleetName, fleetsOf } from './navy';
import { seaWhere } from './sea-words';
import type { AirFleet, AirMission, AirReport, Fleet, Game } from './types';

const fill = (text: string, v: Record<string, string | number>): string => text.replace(/\{([^}]+)\}/g, (_, k: string) => String(v[k] ?? ''));
const upFirst = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);

/** A carrier fleet of the player's whose aircraft wait for him, and the strike his admirals would fly for it as things stand. */
export interface DeckWait { fleet: Fleet; m: AirMission; t: number }

/** The player's carrier fleets whose aircraft wait for him and have something his admirals would strike. Changes nothing. */
export function decksWaiting(g: Game, nat: string): DeckWait[] {
  if (!decksWaitOn(g) || nat !== g.human || !g.nations[nat]?.alive) return [];
  const out: DeckWait[] = [];
  for (const c of fleetsOf(g, nat)) {
    if (!decksWait(g, c)) continue;
    const b = decksWould(g, c);
    if (b) out.push({ fleet: c, m: b.m, t: b.t });
  }
  return out;
}

/** The carriers of the fleet a waiting strike would go for, where his side has identified that fleet: 0 for one only reported, a harbour or shipping. */
function carriersThere(g: Game, w: DeckWait): number {
  const x = w.m === 'fleet' ? g.fleets.find((f) => f.id === w.t) : undefined;
  return x && fleetFound(g, x, w.fleet.nat) === 'exact' ? x.ships.cv : 0;
}

/** What a waiting strike on a fleet or a harbour would go for, as a sentence of the row's tip: only what his side has found is named. */
function whatSaid(g: Game, w: DeckWait): string {
  const fleet = fleetName(w.fleet);
  if (w.m === 'harbour') return fill(DECKSWAIT.says.whatHarbour, { place: g.regions[w.t]?.name ?? 'an enemy port', fleet });
  const x = g.fleets.find((f) => f.id === w.t);
  const sea = x ? g.seas[x.zone] : undefined, known = !!x && fleetFound(g, x, w.fleet.nat) === 'exact';
  const where = sea ? seaWhere(sea.name) : 'at sea', cv = carriersThere(g, w);
  if (cv > 0) return fill(DECKSWAIT.says.whatCarriers, { Target: upFirst(fleetName(x!)), carriers: `${cv} carrier${cv === 1 ? '' : 's'}`, where, fleet });
  return fill(DECKSWAIT.says.whatFleet, { Target: upFirst(known ? fleetName(x!) : DECKSWAIT.says.reported), is: known ? 'is' : 'are', where, fleet });
}

/** A carrier fleet's strike wing. */
const strikeWing = (g: Game, c: Fleet): AirFleet | undefined => g.airFleets.find((f) => f.ship === c.id && f.kind === 'bmr');

/**
 * The chief's row while a carrier fleet he keeps under his own orders has a fleet or a harbour in reach that his
 * admirals would strike: amber, a chance that passes, and a press opens that strike's own card, with the chance and
 * the losses (the strike wing's plan for that target, as PLAN A STRIKE and PLAN THIS RAID reach it). Where the fleet
 * in reach is one his side has identified and it has carriers, the row says so. Gone once he has planned the strike,
 * has stood the wing down, or the month has ended.
 * (Played on 25 December 2026: there was a plain row for shipping too, which stood in five or six months of nine.
 * Each of fourteen such strikes cost the enemy a tenth or a fifth of a percent of a month's production, and the
 * admirals fly it anyway as he ends the month: "a chore". It has no row now.)
 */
export function decksRow(g: Game, nat: string): { k: string; t: string; tip: string; tone?: number } | null {
  const ws = decksWaiting(g, nat).filter((x) => x.m !== 'strike');
  if (!ws.length) return null;
  // (The enemy's carriers first: that is the strike he should not miss.)
  ws.sort((a, b) => carriersThere(g, b) - carriersThere(g, a));
  const w = ws[0], one = ws.length === 1, wing = strikeWing(g, w.fleet);
  const t = !one ? fill(DECKSWAIT.says.rowMany, { n: ws.length }) : carriersThere(g, w) > 0 ? DECKSWAIT.says.rowCarriers : w.m === 'fleet' ? DECKSWAIT.says.rowFleet : DECKSWAIT.says.rowHarbour;
  const tip = fill(DECKSWAIT.says.rowTip, { what: ws.map((x) => whatSaid(g, x)).join(' '), that: one ? 'that fleet' : 'those fleets', its: one ? 'its' : 'their' });
  return { k: wing ? `page:plan:${w.m}:${w.t}:${wing.id}` : `page:wings:${w.fleet.id}`, t, tip, tone: 1 };
}

/**
 * He holds them back (played on 25 December 2026: "the only 'no' is REST AND REFIT, and the air staff takes that order
 * away every month"). His air staff orders every group afresh as his month opens, the carriers' wings with them while
 * his admirals run the navy (air.ts airAI), so a wing he had stood down on a fleet whose aircraft wait for him was
 * ranged on deck again a month later, and his admirals flew it. These two stand either side of his staff's month
 * (turn.ts beginHuman): the wings of such fleets that rest by his order as his month opens, and the same order put
 * back on those his staff has ranged again. A wing in a campaign of his, one that has flown, and one whose fleet no
 * longer waits for him are left as the staff left them. Nothing where the rule does not read.
 */
export function decksAtRest(g: Game): number[] {
  const nat = g.human;
  if (nat === null || !decksWaitOn(g) || !g.nations[nat]?.alive) return [];
  const waits = new Set(fleetsOf(g, nat).filter((c) => decksWait(g, c)).map((c) => c.id));
  return g.airFleets.filter((f) => f.nat === nat && f.ship !== undefined && waits.has(f.ship) && f.mission === 'rest').map((f) => f.id);
}
export function decksStayAtRest(g: Game, rested: readonly number[]): void {
  if (!rested.length || !decksWaitOn(g)) return;
  for (const id of rested) {
    const f = g.airFleets.find((x) => x.id === id), c = f && g.fleets.find((x) => x.id === f.ship);
    if (!f || !c || !decksWait(g, c) || f.mission !== 'support' || f.flew === g.turn) continue;
    f.mission = 'rest'; f.target = -1;
  }
}

/** What a strike that was flown went for, in the words of the navy desk's line. */
function atSaid(g: Game, r: AirReport): string {
  if (r.region >= 0) return fill(DECKSWAIT.says.atHarbour, { place: g.regions[r.region]?.name ?? r.place });
  const where = g.seas[r.zone] ? seaWhere(g.seas[r.zone].name) : `in ${r.place}`;
  return fill(r.mission === 'strike' ? DECKSWAIT.says.atTrade : DECKSWAIT.says.atFleet, { where });
}

/**
 * As the player ends his month (turn.ts endHuman): the aircraft of each carrier fleet that waited for him and was given
 * no strike are flown by his admirals, as they would have flown them when the month opened, from where the fleet now
 * is. One line of news from the navy's desk says so. Nothing where the rule does not read.
 */
export function decksFlyLate(g: Game): void {
  const nat = g.human;
  if (nat === null || !decksWaitOn(g) || byHand(g, nat, 'navy') || !g.nations[nat]?.alive) return;
  const waits = fleetsOf(g, nat).filter((c) => decksWait(g, c)).map((c) => ({ c, lead: g.airFleets.find((f) => f.ship === c.id && f.kind === 'bmr') })).filter((x) => !!x.lead && x.lead.flew !== g.turn);
  if (!waits.length) return;
  const reports = g.airReports.length;
  seaStaff(g, nat, 'decks', undefined, true);
  // (Each strike flown files one report, in the order the admirals flew them: the order of the fleets.)
  const flown = waits.filter((x) => x.lead!.flew === g.turn), reps = g.airReports.slice(reports).filter((r) => r.attNat === nat);
  if (!flown.length || reps.length !== flown.length) return;
  const said = flown.map((x, i) => fill(DECKSWAIT.says.late, { "fleet's": `${fleetName(x.c)}'s`, what: atSaid(g, reps[i]) }));
  g.headlines.push({ turn: g.turn, week: g.week, kind: 'info', text: `${deskDef('navy')!.lead} ${said.join('; and ')}.`, nat, desk: 'navy' });
}
