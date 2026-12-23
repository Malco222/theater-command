// Weather stations (release 2; Brian, 22 December 2026 02:54Z, "go" to the idea: "You build weather posts in the far
// north or put a weather ship at sea. A good forecast lets your raids and landings pick a clear day, so fewer raids turn
// back and landings get calmer seas. The enemy can attack your stations, and if they fall you're back to guessing.").
// The numbers and the rule's words are in data/campaign/wxstations.json.
//
// Weather travels, mostly from west to east, so a country that can see the sky over the Atlantic today knows what
// comes to the Channel next. Each weather zone (weather.ts) has the zones its weather comes from. A country's forecast
// for a zone is a guess with no station there, fair with one and good with two, its allies' stations counted with its
// own. What a forecast is worth, at a good one (a fair one half):
//
//   raids      bombers go on the clearest days of a cloudy month: most of the bombs cloud would waste find the target
//              (air.ts assessAir);
//   battles    the attacker picks his day: with the stronger air force he picks a clear one, with the weaker a grey one
//              (game.ts assess), as the attack in the Ardennes was timed;
//   landings   go in on the calmest days, and fight a little stronger ashore (game.ts assess);
//   the month ahead   next month's sky is told outright (forecastTold), and a fleet times its passage through a gale
//              (navy.ts fleetReach).
//
// A closed sky stays closed: nothing flies under it for anybody. A post falls with its province, a weather ship can be
// sunk by an enemy fleet or a gale, and a station heard on the radio can be raided. The same for every country; the
// computer's staffs know only the stations they have heard. The draws are the campaign's seed's own, never the game's
// dice. The whole of it is behind the flag 'wxStations' (the Options row 'Weather stations') and works only with the
// monthly weather on. Off, no station is read, none is paid for, and every war is the war without it.

import data from '../../data/campaign/wxstations.json';
import skies from '../../data/campaign/weather.json';
import { Rng, hashString } from '../core/rng';
import { allied, atWar, headline, placeName } from './game';
import { inGale } from './heavyseas';
import { seaWhat, seaWhere } from './sea-words';
import { forecastLine, oddsOf, skyOf, weatherOn, zoneOfRegion, zoneOfSea, zonesOf, type Sky } from './weather';
import type { Game, WxStation } from './types';

export const WXS = data as unknown as {
  from: Record<string, string[]>; good: number; raids: number; battle: number; landing: number;
  post: { cost: number; keep: number; months: number }; ship: { cost: number; keep: number; months: number; reach: number }; most: number;
  fleet: number; mostFleet: number; gale: number; heard: number;
  raid: { cost: number; reach: number; base: number; fleet: number; guard: number; least: number; top: number };
  ai: { times: number; chance: number; most: number; raids: number; odds: number };
};
export type StationKind = WxStation['kind'];

/** The switch 'Weather stations' as set, whether or not the weather itself is on. */
export const stationsSet = (g: Game): boolean => g.flags.open === 1 && g.flags.wxStations === 1;
/** True where weather stations count: the grand campaign, with their switch and the monthly weather on. */
export const stationsOn = (g: Game): boolean => stationsSet(g) && weatherOn(g);

/** The Options switch. Off, every station is packed up unread and unpaid; on again, none stands until it is set up anew. */
export function setStations(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.wxStations = 1;
  else {
    delete g.flags.wxStations;
    delete g.wx;
    for (const k of Object.keys(g.flags)) if (k.startsWith('wxraid:')) delete g.flags[k];
  }
  return stationsSet(g) === on;
}

const draw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`wxstations:${g.seed}:${key.join(':')}`)).next();
const listOf = (g: Game): readonly WxStation[] => (stationsOn(g) ? g.wx ?? [] : []);
const same = (g: Game, a: string, b: string): boolean => a === b || allied(g, a, b);

// ---- The forecast ------------------------------------------------------------------------------------------

const KEYS = (skies as unknown as { zones: { key: string }[] }).zones.map((z) => z.key);
/** The weather zones each zone's weather comes from, by their place in weather.json. */
const FROM: number[][] = KEYS.map((key) => (WXS.from[key] ?? []).map((k) => KEYS.indexOf(k)).filter((i) => i >= 0));

/** The weather zones a zone's weather comes from. */
export const comesFrom = (zone: number): readonly number[] => FROM[zone] ?? [];
/** The weather zone a station reports from. */
export const zoneOfStation = (g: Game, s: Pick<WxStation, 'kind' | 'at'>): number => (s.kind === 'ship' ? zoneOfSea(g, s.at) : zoneOfRegion(g, s.at));
/** True once a station reports (it takes a while to set up). */
export const reports = (g: Game, s: WxStation): boolean => s.since <= g.turn;

/** The stations that tell this country the weather coming to a zone: its own and its allies'. */
export const stationsFor = (g: Game, nat: string, zone: number): WxStation[] =>
  zone < 0 ? [] : listOf(g).filter((s) => reports(g, s) && FROM[zone].includes(zoneOfStation(g, s)) && same(g, s.nat, nat));

/** How good this country's forecast for a zone is: 0 a guess, a half fair, 1 good. 0 with the switch off. */
export function forecastOf(g: Game, nat: string, zone: number): number {
  if (!g.wx?.length || !nat || zone < 0 || !stationsOn(g)) return 0;
  return Math.min(1, stationsFor(g, nat, zone).length / WXS.good);
}

/** What cloud leaves of a raid's aim for a country that picks its days by its forecast. `aim`: what it leaves of anybody's (weather.ts cloudAim). */
export function pickedAim(g: Game, nat: string, zone: number, aim: number): number {
  if (aim >= 1) return aim;
  const q = forecastOf(g, nat, zone);
  return q > 0 ? 1 - (1 - aim) * (1 - WXS.raids * q) : aim;
}

/**
 * What cloud leaves of the air's edge in a land battle, where the attacker picks the day by his forecast. `left`: what it
 * leaves with no forecast (weather.ts skySupport); `edge`: the attacker's edge in the air, below nothing where the
 * defender is the stronger. Under a closed sky (left 0) and a clear one (1) there is no day to pick.
 */
export function pickedDay(g: Game, nat: string, zone: number, left: number, edge: number): number {
  if (left <= 0 || left >= 1 || edge === 0) return left;
  const q = forecastOf(g, nat, zone);
  if (q <= 0) return left;
  return edge > 0 ? left + (1 - left) * WXS.battle * q : left * (1 - WXS.battle * q);
}

/** What the calmest days of the month add to a landing's strength ashore, as a multiple: 1 with no forecast. */
export const calmLanding = (g: Game, nat: string, region: number): number => 1 + WXS.landing * forecastOf(g, nat, zoneOfRegion(g, region));

/** True where a good forecast lets this country's fleets time their passage through the gale over a sea. */
export const timesGale = (g: Game, nat: string, sea: number): boolean => !!g.wx?.length && forecastOf(g, nat, zoneOfSea(g, sea)) >= 1;

const MONTH_AHEAD: Record<Sky, string> = { clear: 'a clear sky', cloud: 'cloud', closed: 'a closed sky' };

/** Next month's sky over a zone where this country's forecast is good, or null where it can only go by the odds. */
export const skyTold = (g: Game, nat: string, zone: number): Sky | null => (forecastOf(g, nat, zone) >= 1 ? skyOf(g, zone, g.turn + 1) : null);

/**
 * Next month's weather over a zone as this country knows it: told outright by a good forecast; by a fair one, whether
 * the sky will close; and the usual odds of the month with none.
 */
export function forecastTold(g: Game, nat: string, zone: number): string {
  const q = forecastOf(g, nat, zone);
  const odds = forecastLine(g, zone);
  if (q <= 0) return odds;
  const month = odds.slice(0, odds.indexOf(':'));
  const sky = skyOf(g, zone, g.turn + 1);
  if (q >= 1) return `${month}: ${MONTH_AHEAD[sky]}, by your stations' reports.`;
  if (sky === 'closed') return `${month}: a closed sky, by your station's reports.`;
  return oddsOf(zone, g.turn + 1)[2] > 0 ? `${month}: the sky will not close, by your station's reports. Clear or cloud.` : odds;
}

export const FORECAST_WORDS = ['A GUESS', 'FAIR', 'GOOD'] as const;
/** A forecast in a word: 'A GUESS', 'FAIR' or 'GOOD'. */
export const forecastWord = (q: number): (typeof FORECAST_WORDS)[number] => (q >= 1 ? 'GOOD' : q > 0 ? 'FAIR' : 'A GUESS');

/** The attack card's and the raid card's line where the forecast tells, or null. */
export function pickedLine(g: Game, nat: string, zone: number, kind: 'raid' | 'landing'): string | null {
  const q = forecastOf(g, nat, zone);
  if (q <= 0) return null;
  if (kind === 'landing') return `Your ${q >= 1 ? 'good' : 'fair'} forecast picks the calmest days: the landing fights ${Math.round(WXS.landing * q * 100)}% stronger ashore.`;
  if (skyOf(g, zone) !== 'cloud') return null;
  return `Your ${q >= 1 ? 'good' : 'fair'} forecast picks the clearest days: ${Math.round(WXS.raids * q * 100)}% of the bombs cloud would waste find the target.`;
}

// ---- Where a station can stand, and what it costs --------------------------------------------------------------

/** Where a station stands, in words: "on the coast of Iceland", "in the Norwegian Sea". */
export const stationWhere = (g: Game, s: Pick<WxStation, 'kind' | 'at'>): string => (s.kind === 'ship' ? seaWhere(g.seas[s.at].name) : `at ${placeName(g.regions[s.at].name)}`);
export const stationsOf = (g: Game, nat: string): WxStation[] => listOf(g).filter((s) => s.nat === nat);
/** What a country's stations cost it a month (economy.ts, its books' line 'Weather stations'). */
export const wxBill = (g: Game, nat: string): number => (g.wx?.length ? stationsOf(g, nat).reduce((t, s) => t + WXS[s.kind].keep, 0) : 0);

/** The seas within `reach` of the harbours a country and its allies hold: the harbour's own seas are 1 away. */
function seasNear(g: Game, nat: string, reach: number): Int16Array {
  const d = new Int16Array(g.seas.length).fill(-1);
  const q: number[] = [];
  for (const r of g.regions) if (r.port && same(g, r.ctrl, nat)) for (const z of r.seas) if (d[z] < 0) { d[z] = 1; q.push(z); }
  for (let i = 0; i < q.length; i++) {
    if (d[q[i]] >= reach) continue;
    for (const j of g.seas[q[i]].adj) if (d[j] < 0) { d[j] = d[q[i]] + 1; q.push(j); }
  }
  return d;
}

/** The weather zones a station can usefully report from: those some zone's weather comes from. */
const USEFUL = new Set(FROM.flat());

/** Why this country cannot set up a station here now, or null. */
export function whyNoStation(g: Game, nat: string, kind: StationKind, at: number, near?: Int16Array): string | null {
  if (!stationsSet(g)) return 'Weather stations are switched off in Options.';
  if (!weatherOn(g)) return 'The weather is switched off in Options: there is nothing to forecast.';
  const n = g.nations[nat];
  if (!n?.alive) return 'There is no country to set it up.';
  if (kind === 'ship') {
    if (!g.seas[at] || !USEFUL.has(zoneOfSea(g, at))) return 'No weather that matters to anyone comes from that sea.';
    if ((near ?? seasNear(g, nat, WXS.ship.reach))[at] < 0) return `${seaWhat(g.seas[at].name)} is too far from any harbour of your side for a weather ship to keep its station.`.replace(/^./, (c) => c.toUpperCase());
  } else {
    const r = g.regions[at];
    if (!r || !USEFUL.has(zoneOfRegion(g, at))) return 'No weather that matters to anyone comes from there.';
    if (!r.seas.length) return `${placeName(r.name, true)} has no coast: a weather post stands on one, where the weather comes in.`;
    if (!same(g, r.ctrl, nat)) return `${placeName(r.name, true)} is not held by your side.`;
  }
  const mine = stationsOf(g, nat);
  if (listOf(g).some((s) => s.kind === kind && s.at === at && same(g, s.nat, nat))) return kind === 'ship' ? 'A weather ship of your side is there already.' : 'A weather post of your side is there already.';
  if (mine.length >= WXS.most) return `You keep ${WXS.most} stations already: there are no more trained observers.`;
  if (n.pp < WXS[kind].cost) return 'The treasury does not have the money for it.';
  return null;
}

/** Sets up a station. Returns why not, or null. */
export function orderStation(g: Game, nat: string, kind: StationKind, at: number): string | null {
  const why = whyNoStation(g, nat, kind, at);
  if (why) return why;
  g.nations[nat].pp -= WXS[kind].cost;
  (g.wx ??= []).push({ nat, kind, at, since: g.turn + WXS[kind].months });
  return null;
}

/** Packs a station up. Returns why not, or null. */
export function closeStation(g: Game, nat: string, kind: StationKind, at: number): string | null {
  const i = (g.wx ?? []).findIndex((s) => s.nat === nat && s.kind === kind && s.at === at);
  if (i < 0) return 'You have no station there.';
  drop(g, g.wx![i]);
  return null;
}

function drop(g: Game, s: WxStation): void {
  g.wx!.splice(g.wx!.indexOf(s), 1);
  if (!g.wx!.length) delete g.wx;
}

export interface StationSite {
  kind: StationKind; at: number; zone: number;
  /** The zones he flies or fights under whose forecast it would better. */
  helps: number[];
  /** Enemy fleets known to be at sea there (a ship), or enemy ground next door (a post). */
  risk: number;
  /** How many seas out from a harbour of its side a ship would lie: 1 is off its own coast. 0 for a post. */
  out: number;
}

/** The zones, of those this country flies or fights under, whose forecast is not yet good. */
const wanting = (g: Game, nat: string): number[] => [...zonesOf(g, nat)].filter((z) => FROM[z].length && forecastOf(g, nat, z) < 1).sort((a, b) => a - b);

const fleetsAt = (g: Game, sea: number, test: (nat: string) => boolean): number =>
  g.fleets.filter((f) => f.stance !== 'port' && f.zone === sea && test(f.nat) && Object.values(f.ships).some((n) => n > 0)).length;

/**
 * Where a station would tell this country most: every coast its side holds and every sea its ships can keep a station
 * in, in the zones the weather over its fronts and airfields comes from. The one that helps most skies first, then the
 * safest, a post before a ship, then the furthest north and west. `perZone`: at most so many of a kind from one zone.
 */
export function stationSites(g: Game, nat: string, perZone = 2): StationSite[] {
  if (!stationsOn(g)) return [];
  const want = wanting(g, nat);
  if (!want.length) return [];
  const helps = new Map<number, number[]>();
  for (const z of want) for (const u of FROM[z]) helps.set(u, [...(helps.get(u) ?? []), z]);
  const taken = new Set(listOf(g).filter((s) => same(g, s.nat, nat)).map((s) => `${s.kind}:${s.at}`));
  const near = seasNear(g, nat, WXS.ship.reach);
  const out: (StationSite & { far: number })[] = [];
  for (const r of g.regions) {
    const h = r.seas.length && same(g, r.ctrl, nat) ? helps.get(zoneOfRegion(g, r.id)) : undefined;
    if (!h || taken.has(`post:${r.id}`)) continue;
    out.push({ kind: 'post', at: r.id, zone: zoneOfRegion(g, r.id), helps: h, risk: r.nb.filter((j) => atWar(g, nat, g.regions[j].ctrl)).length, out: 0, far: r.x + r.y });
  }
  for (const s of g.seas) {
    const h = near[s.id] > 0 ? helps.get(zoneOfSea(g, s.id)) : undefined;
    if (!h || taken.has(`ship:${s.id}`)) continue;
    // (Only what his own ships would meet there: an enemy fleet he has no ship near is not told him here.)
    const seen = fleetsAt(g, s.id, (x) => same(g, x, nat)) > 0;
    out.push({ kind: 'ship', at: s.id, zone: zoneOfSea(g, s.id), helps: h, risk: seen ? fleetsAt(g, s.id, (x) => atWar(g, x, nat)) : 0, out: near[s.id], far: s.x + s.y });
  }
  out.sort((a, b) => b.helps.length - a.helps.length || Math.min(1, a.risk) - Math.min(1, b.risk) || (a.kind === b.kind ? 0 : a.kind === 'post' ? -1 : 1) || a.risk - b.risk || a.far - b.far || a.at - b.at);
  const count = new Map<string, number>();
  return out.filter((s) => { const k = `${s.kind}:${s.zone}`, n = count.get(k) ?? 0; count.set(k, n + 1); return n < perZone; }).map(({ far: _far, ...s }) => s);
}

// ---- Raids on the enemy's stations -----------------------------------------------------------------------------

/** The enemy's stations this country knows of: heard on the radio since they began to report. */
export const heardStations = (g: Game, nat: string): WxStation[] => listOf(g).filter((s) => atWar(g, nat, s.nat) && s.since + WXS.heard <= g.turn);

const seasOfStation = (g: Game, s: WxStation): number[] => (s.kind === 'ship' ? [s.at] : g.regions[s.at].seas);

/**
 * What a raiding party's own staff gives it before it sails: its own fleet beside the station counts, and the troops
 * guarding a post do not, since nobody has seen them. The same for the player's page and the computer's staffs.
 */
export const stationRaidOdds = (g: Game, nat: string, s: WxStation): number =>
  WXS.raid.base + (seasOfStation(g, s).some((z) => fleetsAt(g, z, (x) => x === nat) > 0) ? WXS.raid.fleet : 0);

/** The chance that a raiding party finds and destroys a station: its staff's odds, less for each corps guarding a post. */
export function stationRaidChance(g: Game, nat: string, s: WxStation): number {
  const R = WXS.raid;
  const guard = s.kind === 'post' ? g.regions[s.at].units.filter((c) => !c.dead && same(g, c.nat, s.nat)).length * R.guard : 0;
  return Math.max(R.least, Math.min(R.top, stationRaidOdds(g, nat, s) - guard));
}

/** Why this country cannot raid a station now, or null. */
export function whyNoStationRaid(g: Game, nat: string, s: WxStation | undefined, near?: Int16Array): string | null {
  if (!stationsOn(g)) return 'Weather stations are switched off in Options.';
  if (!s || !heardStations(g, nat).includes(s)) return 'You know of no enemy station there.';
  if (g.flags[`wxraid:${nat}`] === g.turn) return 'Your raiding party is out already this month.';
  const d = near ?? seasNear(g, nat, WXS.raid.reach);
  if (!seasOfStation(g, s).some((z) => d[z] > 0)) return 'It is too far from any harbour of your side for a raiding party.';
  if (g.nations[nat].pp < WXS.raid.cost) return 'The treasury does not have the money for it.';
  return null;
}

/** A raiding party goes in by sea by night. Returns whether the station is gone; news for both countries. */
export function raidStation(g: Game, nat: string, s: WxStation): boolean {
  if (whyNoStationRaid(g, nat, s)) return false;
  const chance = stationRaidChance(g, nat, s);
  g.nations[nat].pp -= WXS.raid.cost;
  g.flags[`wxraid:${nat}`] = g.turn;
  const won = draw(g, g.turn, 'raid', nat, s.kind, s.at) < chance;
  const where = stationWhere(g, s), what = s.kind === 'ship' ? 'weather ship' : 'weather post';
  const foe = g.nations[s.nat], me = g.nations[nat];
  const at = s.kind === 'post' ? s.at : undefined;
  if (won) drop(g, s);
  if (g.human === nat) headline(g, won ? 'event' : 'info', won ? `Your raiding party destroys the ${foe.adj} ${what} ${where}. Its reports have stopped.` : `Your raiding party does not get through to the ${foe.adj} ${what} ${where}. It still reports.`, nat, at);
  else if (g.human && same(g, g.human, s.nat)) headline(g, won ? 'event' : 'info', won ? `${me.adj} raiders destroy ${s.nat === g.human ? 'your' : `the ${foe.adj}`} ${what} ${where}. Its reports have stopped.` : `${me.adj} raiders are driven off from ${s.nat === g.human ? 'your' : `the ${foe.adj}`} ${what} ${where}.`, s.nat, at);
  return won;
}

// ---- The month ---------------------------------------------------------------------------------------------------

/** As the month turns (turn.ts): posts fall with their ground, and weather ships meet the enemy's fleets and the gales. */
export function stationsMonth(g: Game): void {
  if (!g.wx?.length || !stationsOn(g)) return;
  for (const s of [...g.wx]) {
    const n = g.nations[s.nat];
    const tell = (text: string): void => { if (s.nat === g.human) headline(g, 'event', text, s.nat, s.kind === 'post' ? s.at : undefined); };
    if (!n?.alive) { drop(g, s); continue; }
    if (s.kind === 'post') {
      if (!same(g, g.regions[s.at].ctrl, s.nat)) { drop(g, s); tell(`Your weather post ${stationWhere(g, s)} is lost with the province.`); }
      continue;
    }
    const hunters = fleetsAt(g, s.at, (x) => atWar(g, x, s.nat));
    const roll = draw(g, g.turn, 'ship', s.nat, s.at);
    const sunk = Math.min(WXS.mostFleet, hunters * WXS.fleet);
    if (roll < sunk) { drop(g, s); tell(`Your weather ship ${stationWhere(g, s)} is caught and sunk by the enemy.`); }
    else if (inGale(g, s.at) && roll < sunk + WXS.gale) { drop(g, s); tell(`Your weather ship ${stationWhere(g, s)} is lost in a gale.`); }
  }
}

/** A computer staff's month (turn.ts stepAI): one station set up where it tells most, and a raid on one it has heard. */
export function aiStations(g: Game, nat: string): void {
  if (nat === g.human || !stationsOn(g)) return;
  const n = g.nations[nat];
  if (!n?.alive || !n.atWar.length || !g.airFleets.some((f) => f.nat === nat && f.ftr + f.bmr > 0)) return;
  const A = WXS.ai;
  if (n.pp >= A.times * WXS.post.cost && stationsOf(g, nat).length < A.most && draw(g, g.turn, 'build', nat) < A.chance) {
    // (A lone ship far out is a ship lost: the staff sends one beyond its own coasts only where it has a fleet at sea.)
    const safe = (s: StationSite): boolean => s.risk === 0 && (s.out <= 1 || fleetsAt(g, s.at, (x) => same(g, x, nat)) > 0);
    const site = stationSites(g, nat, Infinity).find((s) => safe(s) && n.pp >= A.times * WXS[s.kind].cost);
    if (site) orderStation(g, nat, site.kind, site.at);
  }
  if (n.pp >= A.times * WXS.raid.cost && draw(g, g.turn, 'hunt', nat) < A.raids) {
    const heard = heardStations(g, nat);
    if (!heard.length) return;
    const near = seasNear(g, nat, WXS.raid.reach);
    const best = heard.filter((s) => whyNoStationRaid(g, nat, s, near) === null).map((s) => ({ s, w: stationRaidOdds(g, nat, s) }))
      .filter((x) => x.w >= A.odds).sort((a, b) => b.w - a.w || a.s.at - b.s.at)[0];
    if (best) raidStation(g, nat, best.s);
  }
}
