// Your own carriers wait for you (deckswait.ts): what waits, the chief's row for it, and the strike the admirals fly
// when the player ends his month with none planned.
import { decksWould, fleetFound, seaStaff } from './carriers';
import { DECKSWAIT, decksWait, decksWaitOn } from './deckswait';
import { byHand, deskDef } from './depth';
import { fleetName, fleetsOf } from './navy';
import { seaWhat, seaWhere } from './sea-words';
import type { AirMission, AirReport, Fleet, Game } from './types';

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

/** What a waiting strike would go for, as a sentence of the row's tip: only what his side has found is named. */
function whatSaid(g: Game, w: DeckWait): string {
  const fleet = fleetName(w.fleet);
  if (w.m === 'harbour') return fill(DECKSWAIT.says.whatHarbour, { place: g.regions[w.t]?.name ?? 'an enemy port', fleet });
  if (w.m === 'fleet') {
    const x = g.fleets.find((f) => f.id === w.t);
    const sea = x ? g.seas[x.zone] : undefined, known = !!x && fleetFound(g, x, w.fleet.nat) === 'exact';
    return fill(DECKSWAIT.says.whatFleet, { Target: upFirst(known ? fleetName(x!) : DECKSWAIT.says.reported), is: known ? 'is' : 'are', where: sea ? seaWhere(sea.name) : 'at sea', fleet });
  }
  return fill(DECKSWAIT.says.whatTrade, { sea: g.seas[w.t] ? seaWhat(g.seas[w.t].name) : 'a sea', fleet });
}

/**
 * The chief's row while a carrier fleet he keeps under his own orders has ships in reach that his admirals would
 * strike, and a press opens that fleet's aircraft: amber for a fleet or a harbour, which is a chance that passes, and a
 * plain standing job for shipping, which is there every month. Gone once he has planned the strike, or the month has ended.
 */
export function decksRow(g: Game, nat: string): { k: string; t: string; tip: string; tone?: number } | null {
  const ws = decksWaiting(g, nat);
  if (!ws.length) return null;
  const w = ws[0], one = ws.length === 1;
  const t = !one ? fill(DECKSWAIT.says.rowMany, { n: ws.length }) : w.m === 'fleet' ? DECKSWAIT.says.rowFleet : w.m === 'harbour' ? DECKSWAIT.says.rowHarbour : DECKSWAIT.says.rowTrade;
  const tip = fill(DECKSWAIT.says.rowTip, { what: ws.map((x) => whatSaid(g, x)).join(' '), that: one ? 'that fleet' : 'those fleets', its: one ? 'its' : 'their' });
  return { k: `page:wings:${w.fleet.id}`, t, tip, ...(ws.some((x) => x.m !== 'strike') ? { tone: 1 } : {}) };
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
