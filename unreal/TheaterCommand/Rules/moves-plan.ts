// MOVE THE ARMY, the landings of the southern army of a player's Japan (release 2; the newcomer's night playtest of 26 December
// 2026). Its landing forces are gathered on his order, one for each beach of the plan (roads.ts), and the page THE SOUTHERN ARMY says
// where each could land. In the month he declared war no page had a button for any of them: the list of shores named one beach,
// Aparri, with the two divisions meant for Malaya, and "51 more shores" nobody had seen. So while the war is on and a force waits on
// its quay its landing stands here as a row, by the order a landing on the map gives. Each is his own call: no button orders them all.

import { ashoreSays } from '../../../src/campaign/ashore';
import { menOf } from '../../../src/campaign/breakup';
import { allied, atWar } from '../../../src/campaign/game';
import { hopeless, shoreBy, type GoodShore } from '../../../src/campaign/goodshores';
import { sightOf } from '../../../src/campaign/intel';
import { seatHook } from '../../../src/campaign/musterhooks';
import { closedLine, fleetName, laneBar, liftLeft, seaReading, whyNotLand, whyNotShip, whyNotShipAll } from '../../../src/campaign/navy';
import { NIGHT } from '../../../src/campaign/nightpresses';
import { ROADS, seatGoals, seatNext, seatTo } from '../../../src/campaign/roads';
import { barredBy, baseFirst, fleetThere, type BaseFirst } from '../../../src/campaign/seafirst';
import { ghostsOf } from '../../../src/campaign/spyreport';
import { farRoad, marchMonths, marchOf, orderMarch, whyNotMarch } from '../../../src/campaign/marches';
import type { Corps, Fleet, Game, Region } from '../../../src/campaign/types';
import { after, fleetRow, shoreRow } from './moves-shores';
import { cap, listed, see, type PageButton, type PageRow, type RoomPage } from './page-words';

/** Under this share of its men a force is not offered for a landing. */
const SPENT = 0.4;
/** The forces of one quay whose first beach within reach is the same, and what their landing would come to. */
interface Force { from: number; to: number; corps: Corps[]; next?: boolean; aim?: string }
export interface PlanLanding extends Force { x: GoodShore }

/** The forces of his plan on their quays at war with whoever holds one of their beaches, by quay and beach: the first within reach, else, where none is, the first the enemy closes the sea to. */
function forces(s: Game): Record<'can' | 'ship' | 'shut' | 'after' | 'stage' | 'road', Force[]> & { weak: Corps[] } {
  const me = s.human, can = new Map<string, Force>(), ship = new Map<string, Force>(), shut = new Map<string, Force>(), stage = new Map<string, Force>(), weak: Corps[] = [];
  if (!me || !NIGHT.planned || !s.nations[me]?.atWar.length || liftLeft(s, me) <= 0) return { can: [], ship: [], shut: [], after: [], stage: [], road: [], weak };
  return seaReading(s, () => {
    const next = seatNext(s);
    for (const { c, along, to, from, hop } of [...(seatGoals(s)?.goals ?? []).map((x) => ({ c: x.corps, along: [] as Corps[], to: x.to, from: [] as string[], hop: false })), ...next.hops.map((x) => ({ c: x.corps, along: x.along, to: x.to, from: x.from, hop: true }))]) {
      if (!c || c.ap <= 0 || c.town !== undefined || (!hop && !seatHook.waits?.(s, c))) continue;
      // (Thrown back from Wake with 200 men left of 1,500, one force was offered for it again month after month.)
      if (c.str < SPENT * (c.full ?? 1)) { weak.push(c); continue; }
      const all = to.map((nm) => s.byName[nm]).filter((x) => x && x.ctrl !== me);
      let r = all.find((x) => welcome(s, c, x) || whyNotLand(s, [c], x) === null), into = can;
      if (r && allied(s, me, r.ctrl)) into = ship;
      // (Too far for a landing from where it stands: first to a harbour of his nearer to it, as the plan has it.)
      const near = r ? undefined : from.map((nm) => s.byName[nm]).find((x) => x && x.id !== c.reg && whyNotShip(s, c, x) === null);
      if (!r && near && all[0] && atWar(s, me, all[0].ctrl)) { put(stage, c, near.id, { next: true, aim: all[0]?.name }, along, (cs) => whyNotShipAll(s, cs, near) === null); continue; }
      if (!r) { r = all.find((x) => atWar(s, me, x.ctrl) && seaShut(s, c, x)); into = shut; }
      if (!r) continue;
      put(into, c, r.id, { next: hop }, into === can ? along : [], (cs) => whyNotLand(s, cs, r!) === null);
    }
    return { can: [...can.values()], ship: [...ship.values()].map((w) => together(s, w)), shut: [...shut.values()], after: followers(s, me, next.behind), stage: [...stage.values()], road: byRoad(s, next.road), weak };
  });
}
/** One force more for a place, with those that sail along as far as they fit. */
function put(into: Map<string, Force>, c: Corps, to: number, as: Partial<Force>, along: Corps[], fits: (cs: Corps[]) => boolean): void {
  const k = `${c.reg}.${to}`, w = into.get(k) ?? { from: c.reg, to, corps: [], ...as };
  w.corps.push(c);
  for (const o of along) if (!w.corps.includes(o) && fits([...w.corps, o])) w.corps.push(o);
  into.set(k, w);
}
/** Months of road from which a force is not called back for a town of the plan. */
const FAR = 4;
/** Those the plan sends by road to the ground beside a town, not there yet nor on their way: the three regiments for Hong Kong stood in the rear in March 1942, and nobody went to Tungkun. */
function byRoad(s: Game, road: { rows: Corps[]; to: string; place: string }[]): Force[] {
  return road.flatMap((x) => {
    if (!atWar(s, s.human!, s.byName[x.place].ctrl)) return [];
    const to = s.byName[x.to], go = x.rows.filter((c) => c.reg !== to.id && marchOf(s, c) !== to.id && c.ap > 0 && c.town === undefined && c.joint === undefined && c.str >= SPENT * (c.full ?? 1) && whyNotMarch(s, c, to.id) === '' && roadMonths(s, c, to.id) <= FAR);
    return go.length ? [{ from: to.id, to: to.id, corps: go, aim: x.place }] : [];
  });
}
const roadMonths = (s: Game, c: Corps, to: number): number => { const way = farRoad(s, c, to); return way ? marchMonths(c, way.cost) : Infinity; };
/** True where one of its places is an ally's harbour beside the enemy that takes its ship: no beach to fight for (Singora, once Thailand is in the war with him). */
const welcome = (s: Game, c: Corps, to: Region): boolean => to.port && allied(s, c.nat, to.ctrl) && to.nb.some((j) => atWar(s, c.nat, s.regions[j].ctrl)) && whyNotShip(s, c, to) === null;
/** With them those that were gathered to sail behind them, as many as find room. */
function together(s: Game, w: Force): Force {
  const to = s.regions[w.to], go = w.corps.slice();
  for (const c of s.regions[w.from].units) if (!c.dead && !go.includes(c) && c.ap > 0 && seatHook.waits?.(s, c) && seatTo(s, c).includes(to.name) && whyNotShipAll(s, [...go, c], to) === null) go.push(c);
  return { ...w, corps: whyNotShipAll(s, go, to) === null ? go : go.slice(0, 1) };
}
/**
 * Those gathered to sail behind a landing force, still on their quay once its beach is his and the enemy stands beside it: the tanks,
 * the guns and the regiments meant for Luzon stood in Formosa from August to December 1941 as "small garrisons", with one corps ashore.
 */
function followers(s: Game, me: string, behind: { rows: Corps[]; at: string[] }[]): Force[] {
  const hot = (r: Region): boolean => r.nb.some((j) => atWar(s, me, s.regions[j].ctrl)), out = new Map<string, Force>();
  for (const { rows, at } of behind) {
    const ashore = at.map((nm) => s.byName[nm]).filter((r) => r && r.port && allied(s, me, r.ctrl) && hot(r));
    for (const c of ashore.length ? rows : []) {
      const here = s.regions[c.reg];
      if (c.ap < Math.min(4, c.apMax) || c.joint !== undefined || c.town !== undefined || c.str < SPENT * (c.full ?? 1) || !here.port || hot(here) || ashore.includes(here)) continue;
      const fits = (r: Region): boolean => whyNotShipAll(s, [...(out.get(`${c.reg}.${r.id}`)?.corps ?? []), c], r) === null, r = ashore.find(fits);
      if (!r) continue;
      const k = `${c.reg}.${r.id}`, had = out.get(k);
      if (had) had.corps.push(c); else out.set(k, { from: c.reg, to: r.id, corps: [c] });
    }
  }
  return [...out.values()];
}
/** True where a sea the enemy closes to his troopships is what bars a corps that could sail from a shore. */
const seaShut = (s: Game, c: Corps, to: Region): boolean => c.ap >= Math.min(4, c.apMax) && laneBar(s, c.nat, s.regions[c.reg], to).kind === 'sea';
/** How many of his forces an ally's harbour takes in, or can follow a landing ashore. */
export const planShips = (s: Game): number => { const f = forces(s); return f.ship.length + f.after.length + f.stage.length + f.road.length; };
/** How many landings of his plan wait for a fleet to open the sea on their way. */
export const planShut = (s: Game): number => forces(s).shut.length;

/** The landings of his plan that could be ordered this month: his forces on their quays, at war with whoever holds the beach. */
export function planLandings(s: Game): PlanLanding[] {
  const me = s.human, by = forces(s).can;
  if (!me || !by.length) return [];
  return seaReading(s, () => {
    const told = ghostsOf(s, me), sight = sightOf(s, me);
    return by.flatMap((w) => {
      const to = s.regions[w.to], go = whyNotLand(s, w.corps, to) === null ? w.corps : w.corps.slice(0, 1), x = shoreBy(s, go, to, told);
      if (!x) return [];
      // (Not in his sight: what the staff would expect of the ground behind a beach it knows nothing about, and nothing that gives away who stands on it.)
      // (One his staff would not land on with what it sees there is no row of its own: the other shores name it, and why.)
      if (sight[w.to]) return x.sea !== 'shut' && hopeless(x.chance, x.sea) ? [] : [{ ...w, corps: go, x }];
      const said = ashoreSays(s, go, to, me, told);
      return [{ ...w, corps: go, x: { ...x, foes: 0, won: null, lost: null, after: said?.tone === 'lost' ? 'lost' : said?.tone === 'even' ? 'even' : 'holds', mine: said?.divs.ours ?? 0, theirs: said?.divs.theirs ?? 0 } }];
    });
  });
}

/** The landings a row of the chief's list counts: not those he was thrown back from a short while ago, which stay on the page and say so. */
export const planReady = (s: Game): number => planLandings(s).filter((w) => backAt(s, w.to) < 0).length;
/** Months a beach he was thrown back from is remembered, and how many ago that was; -1 for any other. */
const MEMORY = 4;
const backKey = (to: number): string => `planBack:${to}`;
const backAt = (s: Game, to: number): number => { const at = s.flags[backKey(to)], n = at === undefined ? -1 : s.turn - at; return n > MEMORY ? -1 : n; };

const fill = (line: string, words: Record<string, string>): string => line.replace(/\{(\w+)\}/g, (m, k: string) => words[k] ?? m);

/** One of them as a row: the landing's own, or, where the enemy could close the sea behind his men, the fleet to send there first with the landing beside it. */
function planRow(s: Game, up: boolean, w: PlanLanding, seen: boolean): PageRow {
  const { from, to, corps, x } = w, P = ROADS.seat.says, gain = gathered(w), named = s.regions[to].name;
  const plain = shoreRow(s, up, x, gain, ''), land = { ...plain.buttons[0], act: `strike:p${from}.${to}` };
  const told = ghostsOf(s, s.human), barred = x.sea === 'shut' && !hopeless(x.chance, 'open'), fleet = barred ? fleetThere(s, x, told) : null, base = barred && !fleet ? baseFirst(s, x, told) : null;
  const row = fleet ? fleetRow(s, up, { ...fleet, shore: { ...fleet.shore, foes: x.foes, won: x.won, lost: x.lost } }, gain) : plain;
  if (row === plain) {
    row.buttons[0] = base ? { ...land, tip: `${P.planEarly} ${land.tip}` } : land;
    // (A beach his staff would not land on today, with no fleet of his that would do or a poor chance he can see: the row says so in the place of what comes after.)
    if (x.sea === 'shut' || (seen && hopeless(x.chance, x.sea))) { const i = row.lines.indexOf(after(x).text); row.lines[i] = base ? fill(base.coming ? P.planComing : P.planBase, { fleet: cap(fleetName(base.fleet)), worth: String(Math.round(base.worth)), port: base.fleet.port, place: base.at.name }) : x.sea === 'shut' ? P.planShut : P.planPoor; if (row.tones) row.tones[i] = 'amber'; }
    // (The fleet's new harbour in the place of PICK UP THE ARMY.)
    if (base && !base.coming) row.buttons.splice(0, 2, baseButton(up, base), { ...land, tip: `${P.planEarly} ${land.tip}` });
  } else row.buttons.splice(1, 0, { ...land, tip: `${P.planEarly} ${land.tip}` });
  const back = backAt(s, to), held = [back < 0 ? '' : fill(P.planBack, { when: back === 0 ? 'this month' : back === 1 ? 'last month' : `${back} months ago` }), seen ? '' : back < 0 ? P.landHeldBlind : P.planBlind].filter(Boolean).join(' ');
  if (!seen || back >= 0) { row.lines.splice(1, 0, held); row.tones?.splice(1, 0, 'amber'); }
  if (row !== plain || (base && !base.coming)) row.title = `${named}  \u00B7  ${P.planFleet}`; else if (!seen) row.title = `${named}  \u00B7  not in your sight`;
  return row;
}

/** One that waits for a fleet: which sea bars it, and the fleet that would open it, or the one that would from a nearer harbour. */
function shutRow(s: Game, up: boolean, w: Force, seen: boolean): PageRow {
  const P = ROADS.seat.says, to = s.regions[w.to], bar = barredBy(s, w.corps, to) ?? barredBy(s, w.corps.slice(0, 1), to), words = (f: Fleet, p: number, at = ''): Record<string, string> => ({ fleet: cap(fleetName(f)), worth: String(Math.round(p)), port: f.port, place: at });
  const help = !bar ? '' : bar.fleet ? fill(P.shutFleet, words(bar.fleet.f, bar.fleet.p)) : bar.base ? fill(bar.base.coming ? P.shutComing : P.shutBase, words(bar.base.fleet, bar.base.worth, bar.base.at.name)) : bar.then ? fill(P.shutThen, { why: bar.then }) : P.shutNone;
  const shut = laneBar(s, s.human!, s.regions[w.from], to), sea = shut.kind === 'sea' ? closedLine(s, shut.sea, s.human!).replace(/ Put a fleet to sea there, or .*$/, '') : '';
  const lines = [gathered(w), ...(seen ? [] : [P.landHeldBlind]), ...(sea ? [sea] : []), ...(help ? [help] : [])];
  return {
    nat: to.ctrl, title: `${to.name}  \u00B7  ${P.planFleet}`, lines, tones: lines.map((x) => (x === sea || x === P.landHeldBlind ? 'amber' : '')),
    buttons: [
      ...(bar?.fleet ? [{ label: 'SEND THE FLEET FIRST', act: `moves:fleet:${bar.sea}:${w.to}:${bar.fleet.f.id}`, ok: up, tip: fill(P.shutFleetTip, words(bar.fleet.f, bar.fleet.p)) }] : []),
      ...(bar?.base && !bar.base.coming ? [baseButton(up, bar.base)] : []),
      see(w.to),
    ],
  };
}
/** One an ally's harbour takes in: the ground of the enemy beside it is attacked by land from there. */
function shipRow(s: Game, up: boolean, w: Force): PageRow {
  const P = ROADS.seat.says, to = s.regions[w.to], who = s.nations[to.ctrl], beside = to.nb.map((j) => s.regions[j]).filter((r) => atWar(s, s.human!, r.ctrl)).map((r) => r.name), n = w.corps.length;
  return {
    nat: to.ctrl, title: `${to.name}  \u00B7  ${fill(P.shipTitle, { ally: who.name })}`, lines: [gathered(w), fill(P.shipText, { ally: who.name, place: to.name, beside: listed(beside.slice(0, 3)) })], tones: [],
    buttons: [{ label: `SEND ${n} CORPS`, act: `strike:p${w.from}.${w.to}`, ok: up, tip: fill(P.shipTip, { place: to.name }) }, see(w.to)],
  };
}
/** Those that follow a landing force ashore. */
function afterRow(s: Game, up: boolean, w: Force): PageRow {
  const P = ROADS.seat.says, to = s.regions[w.to], from = s.regions[w.from], n = w.corps.length, bare = !from.units.some((u) => !u.dead && allied(s, u.nat, s.human!) && !w.corps.includes(u));
  return {
    nat: to.ctrl, title: `${to.name}  \u00B7  ${P.afterTitle}`, lines: [gathered(w, P.gatheredAfter), fill(P.afterText, { place: to.name, from: from.name }), ...(bare ? [`Nobody stays behind at ${from.name}.`] : [])], tones: ['', '', 'amber'],
    buttons: [{ label: `SEND ${n} CORPS`, act: `strike:p${w.from}.${w.to}`, ok: up, tip: fill(P.shipTip, { place: to.name }) }, see(w.to)],
  };
}
/** One that sails from harbour to harbour first, or marches to the ground beside a town. */
function wayRow(s: Game, up: boolean, w: Force): PageRow {
  const P = ROADS.seat.says, to = s.regions[w.to], n = w.corps.length, road = w.from === w.to, months = road ? Math.max(...w.corps.map((c) => roadMonths(s, c, w.to))) : 0, words = { place: to.name, aim: w.aim ?? '', from: s.regions[w.from].name, months: months === 1 ? 'a month' : `${months} months` };
  return {
    nat: s.byName[w.aim ?? '']?.ctrl ?? to.ctrl, title: `${w.aim}  \u00B7  ${fill(road ? P.roadTitle : P.stageTitle, words)}`, lines: [gathered(w, road ? 'meant for this town' : 'their next landing in the plan'), fill(road ? P.roadText : P.stageText, words)], tones: [],
    buttons: [{ label: `SEND ${n} CORPS`, act: `strike:p${w.from}.${w.to}`, ok: up, tip: fill(road ? P.roadTip : P.shipTip, words) }, see(w.to)],
  };
}
/** Who they are and how many men: a force the last landing has cut down says so. */
function gathered(w: Force, why = w.next ? 'their next landing in the plan' : 'gathered for this landing'): string {
  const n = w.corps.reduce((k, c) => k + menOf(c), 0);
  return `${listed(w.corps.map((c) => c.name))}, ${n >= 1500 ? `about ${(Math.round(n / 1000) * 1000).toLocaleString('en-US')} men` : `only about ${Math.max(10, Math.round(n / 10) * 10).toLocaleString('en-US')} men`}: ${why}.`;
}
const baseButton = (up: boolean, b: BaseFirst): PageButton => ({ label: `BASE A FLEET AT ${b.at.name.toUpperCase()}`, act: `moves:base:${b.fleet.id}:${b.at.id}`, ok: up, tip: fill(ROADS.seat.says.planBaseTip, { fleet: cap(fleetName(b.fleet)), port: b.fleet.port, place: b.at.name }) });

/** What they put on MOVE THE ARMY: a section of their own, before the other shores; nothing where none can sail. */
export function planHalf(s: Game, up: boolean): { top: PageButton[]; sections: RoomPage['sections']; head: string; beaches: number[] } {
  const all = up ? planLandings(s) : [], n = all.length, f = up ? forces(s) : null, waits = f?.shut ?? [], ships = f?.ship ?? [], later = f?.after ?? [], ways = [...(f?.stage ?? []), ...(f?.road ?? [])], m = waits.length, k = ships.length + later.length + ways.length;
  if (!n && !m && !k) return { top: [], sections: [], head: '', beaches: [] };
  const P = ROADS.seat.says, sight = sightOf(s, s.human), shut = (w: PlanLanding): number => (w.x.sea === 'shut' ? 1 : 0);
  const can = !n ? (k ? (k === 1 ? 'One force of your plan for the south can sail' : `${k} forces of your plan for the south can sail`) : '') : n === 1 ? 'One landing of your plan for the south can sail' : `${n} landings of your plan for the south can sail`;
  return {
    top: [], beaches: [...all, ...ships, ...waits].map((x) => x.to), head: can || (m === 1 ? 'One landing of your plan for the south waits for a fleet' : `${m} landings of your plan for the south wait for a fleet`),
    sections: [{
      heading: `${P.title}  \u00B7  ${n + m + k === 1 ? '1 LANDING' : `${n + m + k} LANDINGS`}`, text: [P.planText, f?.weak.length ? fill(f.weak.length === 1 ? P.planWeak : P.planWeakMany, { names: listed(f.weak.map((c) => c.name)) }) : ''].filter(Boolean).join(' '),
      rows: [...ships.map((w) => shipRow(s, up, w)), ...[...all].sort((a, b) => shut(a) - shut(b)).map((w) => planRow(s, up, w, !!sight[w.to])), ...ways.map((w) => wayRow(s, up, w)), ...later.map((w) => afterRow(s, up, w)), ...waits.map((w) => shutRow(s, up, w, !!sight[w.to]))],
    }],
  };
}

/** `strike:p<from>.<to>`: that landing read again, and ordered as one on the map is; into an ally's harbour, as an order to go by sea is (`by`). */
export function planNow(s: Game, which: string, land: (ids: number[], to: number) => { ok: boolean; note: string }, by: (ids: number[], to: number) => { moved: unknown[]; said: string }): { ok: boolean; note: string } {
  const [from, to] = which.slice(1).split('.').map(Number), here = (x: Force): boolean => x.from === from && x.to === to, f = forces(s), went = f.ship.find(here) ?? f.after.find(here) ?? f.stage.find(here), road = f.road.find(here);
  if (road) { const n = road.corps.filter((c) => orderMarch(s, c, to).why === '').length, on = s.regions[to].name; return { ok: n > 0, note: n ? `${n === 1 ? 'One corps goes' : `${n} corps go`} to ${on} by road. Any other order ends the march.` : 'No road leads there today.' }; }
  if (went) { const did = by(went.corps.map((c) => c.id), to); return { ok: did.moved.length > 0, note: did.said }; }
  const w = planLandings(s).find(here);
  if (w) {
    const did = land(w.corps.map((c) => c.id), to);
    if (did.ok && atWar(s, s.human!, s.regions[to].ctrl)) s.flags[backKey(to)] = s.turn; else delete s.flags[backKey(to)];
    return did;
  }
  return { ok: false, note: 'That landing cannot sail now: the troops, the ships or the sea have changed since.' };
}
