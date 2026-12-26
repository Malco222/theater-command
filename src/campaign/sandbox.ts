// The strengths an Anything goes campaign opens with (release 2; Brian, 24 December 2026 13:10Z: "in the sandbox mode
// ... I want it to not mimic historical strengths and give each fact a somewhat level playing field even though it's
// going to be much easier as a superpower than it would one of the smaller groups").
//
// On the first day of a grand campaign that is played at Anything goes, with the switch of noscript.ts on, every country
// is dealt factories, an army, a reserve of men, a treasury, an air force and its small ships by one formula for all, from the size of the
// country as it stands on the map: no list of 1939's armies is read. The corps that stand already stay, under their own
// names; the largest armies give some up, and the small ones raise what they lack. Dealt once, in the first month, and
// never again: a campaign turned to Anything goes later keeps the armies it has, and only the calendar goes.
//
// Every number is in data/campaign/sandbox.json. No dice of the war are drawn.

import type { Corps, Game, Kind, Region, ShipClass } from './types';
import { addCorps, allied, bloc, computeSupply, headline, removeCorps, setWar } from './game';
import { majorsOf } from './diplomacy';
import { corpsName } from './economy';
import { isCity } from './arsenal';
import { foundAirFleet, seedField } from './air';
import { foundFleet, openingStations } from './navy';
import { mendStars } from './stars';
import { roomForDivision } from './islands';
import { openGoals } from './goals';
import { claimOnPlayer, dealClaims } from './sandclaims';
import { pinQuarrel } from './sandgoals';
import { SANDBOX, borders, dealtClaims, homeWorks, levelArmy, mapStrength, noScript, noscriptSet, noteDealt, noteLeader, noteScript, scriptDraw, shoresNear } from './noscript';

const DEALT = 'ns:dealt';

/**
 * Switches the rule on or off in a campaign under way. Switched on at Anything goes on a first day nobody has moved in,
 * it deals the level strengths; `deal` false leaves them as they stand (a saved war read in again is never dealt anew).
 */
export function setNoscript(g: Game, on: boolean, deal = true): boolean {
  const none = noScript(g);
  if (on) { g.flags.noscript = 1; if (deal) dealLevel(g); } else delete g.flags.noscript;
  noteScript(g, none);
  return noscriptSet(g);
}
/** What the switch says when it is turned. */
export const noscriptSays = (g: Game): string => (!noscriptSet(g) ? SANDBOX.says.off : noScript(g) ? SANDBOX.says.on : SANDBOX.says.other);

/** The home provinces a country holds. */
const homeOf = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && r.ctrl === nat && !r.overseas);

/** The factories a country of this many today opens with. */
export function levelWorks(now: number): number {
  const F = SANDBOX.factories, knee = F.least + F.low * F.knee;
  return Math.max(F.floor, Math.round(now <= F.knee ? F.least + F.low * now : knee + F.high * (now - F.knee)));
}

const worth = (g: Game, r: Region): number => (g.nations[r.owner]?.capital === r.id ? 20 : 0) + (r.terrain === 'urban' ? 6 : 0) + r.vp * 2 + (r.port ? 1 : 0) + (r.oil ? 1 : 0);

/**
 * Deals a country its factories. Those too many go from every place in proportion, the greatest keeping the most of theirs, so
 * that an industrial centre stays one. New ones go to its largest towns, and to the first of them most, so that every
 * country has one town that can do more than arm foot soldiers.
 */
function dealWorks(g: Game, home: Region[], want: number): void {
  const F = SANDBOX.factories, was = home.map((r) => r.fac), have = was.reduce((n, x) => n + x, 0);
  const best = [...home].sort((a, b) => worth(g, b) - worth(g, a) || a.id - b.id);
  if (have > want) {
    let left = want;
    for (const r of [...best].sort((a, b) => b.fac - a.fac)) { r.fac = Math.min(left, Math.ceil((r.fac * want) / have)); left -= r.fac; }
  } else {
    const most = (r: Region): number => (r === best[0] || r.terrain === 'urban' ? F.city : isCity(r) ? F.town : 0);
    for (let n = have; n < want; n++) {
      let at = best[0], low = Infinity;
      best.forEach((r, i) => { const s = i * F.next + F.steps[r.fac]; if (r.fac < most(r) && s < low) { low = s; at = r; } });
      at.fac++;
    }
  }
  // (So many of its towns are great centres, able to build whatever can be built: the lesser places give them what they lack.)
  if (want >= F.centreFrom) {
    const rank = [...best].sort((a, b) => b.fac - a.fac), top = rank.slice(0, Math.max(1, Math.round(want / F.centreFor)));
    for (const r of top) while (r.fac < F.city) {
      const from = [...best].reverse().filter((q) => !top.includes(q) && q.fac > 0).sort((a, b) => a.fac - b.fac)[0];
      if (!from) break;
      from.fac--; r.fac++;
    }
  }
  home.forEach((r, i) => noteDealt(g, r, r.fac - was[i]));
}

/** True where a country's province looks on ground that is neither its own nor a friend's. */
const border = (g: Game, nat: string, r: Region): boolean => {
  const side = bloc(g.nations[nat]);
  return r.nb.some((j) => { const c = g.regions[j].ctrl; return c !== nat && (side === null || !g.nations[c] || bloc(g.nations[c]) !== side); });
};

const field = (c: Corps): boolean => !c.dead && c.kind !== 'fort' && !c.town;

/** Deals a country its army: corps too many leave where most stand; those it lacks form in its towns and on its borders. */
function dealArmy(g: Game, nat: string, home: Region[], want: number, works: number): void {
  const A = SANDBOX.army, n = g.nations[nat];
  const mine = (): Corps[] => g.corps.filter((c) => c.nat === nat && field(c));
  let have = mine().reduce((s, c) => s + c.divs, 0);
  const arms = (): number => mine().reduce((s, c) => s + (c.kind === 'arm' ? c.divs : 0), 0);
  while (have > want) {
    const cs = mine();
    if (cs.length <= 1) break;
    const crowd = new Map<number, number>();
    for (const c of cs) crowd.set(c.reg, (crowd.get(c.reg) ?? 0) + 1);
    const tanks = arms() > want * A.arm;
    // (Foot soldiers before tanks while its armour is no more than its share; the greenest first; no lone garrison before a crowd.)
    const go = cs.filter((c) => have - c.divs >= want - 1).sort((a, b) => Number(!tanks && a.kind === 'arm') - Number(!tanks && b.kind === 'arm')
      || (crowd.get(b.reg)! - crowd.get(a.reg)!) || a.xp - b.xp || b.id - a.id)[0];
    if (!go) break;
    have -= go.divs;
    removeCorps(g, go);
  }
  while (have < want) {
    const kind: Kind = works >= A.armFrom && arms() < want * A.arm ? 'arm' : 'inf';
    const divs = Math.min(kind === 'arm' ? 2 : 3, Math.max(1, want - have));
    let at: Region | null = null, low = 1e9;
    for (const r of home) {
      const there = r.units.filter((u) => u.nat === nat && !u.dead).length;
      if (!roomForDivision(g, r, nat)) continue;
      const s = there * 10 - (r.id === n.capital ? 6 : 0) - (border(g, nat, r) ? 4 : 0) - Math.min(3, r.fac) - (r.port ? 1 : 0);
      if (s < low) { low = s; at = r; }
    }
    if (!at) break;
    addCorps(g, nat, corpsName(nat, kind, n.corpsNo++), kind, divs, at.id, { xp: A.xp });
    have += divs;
  }
  for (const c of mine()) c.str = Math.max(c.str, Math.min(A.fit, c.full ?? 1));
}

/** Deals a country its aircraft: the largest air forces are cut by one share, and a country with next to none gets fighters. */
function dealAir(g: Game, nat: string): void {
  const A = SANDBOX.air, land = g.airFleets.filter((f) => f.nat === nat && f.ship === undefined);
  const all = land.reduce((s, f) => s + f.ftr + f.bmr, 0);
  if (all > A.knee) {
    const share = (A.knee + A.high * (all - A.knee)) / all;
    g.flags[`ns:air:${nat}`] = share;
    for (const f of land) { f.ftr = Math.round(f.ftr * share); f.bmr = Math.round(f.bmr * share); f.est = { ftr: Math.round(f.est.ftr * share), bmr: Math.round(f.est.bmr * share) }; }
  } else if (all < A.least) {
    const base = g.regions[g.nations[nat].capital], lack = Math.round(A.least - all);
    if (!base || base.ctrl !== nat || lack < 1) return;
    seedField(g, base.id, 2);
    const f = foundAirFleet(g, nat, base, `${g.nations[nat].adj} Air Force`, 'ftr', lack);
    f.ftr = lack; f.est = { ftr: lack, bmr: 0 };
    g.flags[`mair:${nat}`] = g.turn;
  }
}

/**
 * A country with a harbour opens with at least the small ships its works could keep: 1939 gave Sweden, Turkey, Greece
 * and Spain none at all. A battleship or a carrier is for each country to build.
 */
function dealFleet(g: Game, nat: string, works: number): void {
  const ports = homeOf(g, nat).filter((r) => r.port && r.seas.length).sort((a, b) => worth(g, b) - worth(g, a) || a.id - b.id);
  if (!ports.length) return;
  const mine = g.fleets.filter((f) => f.nat === nat);
  let to = mine[0];
  for (const [cls, per] of Object.entries(SANDBOX.fleet) as [ShipClass, number][]) {
    const lack = Math.round(per * works) - mine.reduce((n, f) => n + f.ships[cls], 0);
    if (lack <= 0) continue;
    to ??= foundFleet(g, nat, ports[0], `${g.nations[nat].adj} Fleet`);
    mendStars(to, cls);
    to.ships[cls] += lack;
  }
}

/**
 * The great navies are cut toward what their country's works could keep, as its army and its aircraft are: of the ships
 * beyond that a share stays, class by class, spread over its fleets as before. Britain still has the largest navy, but no
 * longer ten times anybody else's. A fleet's aircraft go with the carriers they flew from.
 */
function levelNavy(g: Game, nat: string, works: number): void {
  const mine = g.fleets.filter((f) => f.nat === nat);
  for (const [cls, per] of Object.entries(SANDBOX.navy.own) as [ShipClass, number][]) {
    const have = mine.reduce((n, f) => n + f.ships[cls], 0), could = per * works, keep = Math.round(could + SANDBOX.navy.high * (have - could));
    if (have <= could || keep >= have) continue;
    // (Each fleet's share in whole ships; those left over go where the most was cut off in the rounding.)
    const exact = mine.map((f) => (f.ships[cls] * keep) / have), to = exact.map(Math.floor);
    const next = exact.map((x, i) => i).sort((a, b) => (exact[b] - to[b]) - (exact[a] - to[a]) || mine[a].id - mine[b].id);
    for (let left = keep - to.reduce((a, b) => a + b, 0), i = 0; left > 0; left--, i++) to[next[i]]++;
    mine.forEach((f, i) => {
      const was = f.ships[cls];
      f.ships[cls] = to[i];
      mendStars(f, cls);
      if (cls !== 'cv' || was === to[i]) return;
      for (const w of g.airFleets.filter((x) => x.ship === f.id)) {
        if (!to[i]) { g.airFleets.splice(g.airFleets.indexOf(w), 1); continue; }
        const share = to[i] / was;
        w.ftr = Math.round(w.ftr * share); w.bmr = Math.round(w.bmr * share);
        w.est = { ftr: Math.round(w.est.ftr * share), bmr: Math.round(w.est.bmr * share) };
      }
    });
  }
  // (A fleet left without a ship is struck off the list.)
  for (const f of mine) if (Object.values(f.ships).every((n) => n <= 0)) g.fleets.splice(g.fleets.indexOf(f), 1);
}

/** Puts September 1939's wars and alliances away: every country stands alone, on its own ground, with a leaning drawn from the war's seed. */
function clearSides(g: Game): void {
  const lean = SANDBOX.wars.lean;
  for (const id of Object.keys(g.nations).sort()) {
    const n = g.nations[id];
    n.atWar = []; n.offStart = {}; n.league = undefined; n.align = 'independent';
    n.home = Math.round((2 * scriptDraw(g, 'lean', id) - 1) * lean);
    n.opinion = n.home;
  }
  for (const k of Object.keys(g.flags)) if (/^(war|sneak|shock|st:on|st:gain|tie|tied|duty):/.test(k)) delete g.flags[k];
  // (The leanings are dealt here, so the month that deals them at this stop has nothing left to do: claims.ts dealMonth.)
  g.flags['hist:dealt'] = 1;
  g.headlines.length = 0;
  // (What one country held of another's home on the first day goes back to it.)
  for (const r of g.regions) if (r.ctrl !== r.owner) { r.ctrl = r.owner; r.since = 0; r.prev = null; }
}

/** Troops, aircraft and ships that stand on ground no longer their friends' go home. */
function sendHome(g: Game): void {
  for (const c of [...g.corps]) {
    const r = g.regions[c.reg];
    if (c.dead || allied(g, c.nat, r.ctrl)) continue;
    const home = homeOf(g, c.nat).filter((q) => roomForDivision(g, q, c.nat));
    if (!home.length) { removeCorps(g, c); continue; }
    const to = home.sort((a, b) => a.units.length - b.units.length || worth(g, b) - worth(g, a) || a.id - b.id)[0];
    if (c.town) { r.garr = (r.garr ?? []).filter((x) => x !== c); delete c.town; } else r.units.splice(r.units.indexOf(c), 1);
    c.reg = to.id;
    to.units.push(c);
  }
  for (const f of g.airFleets) if (f.ship === undefined && !allied(g, f.nat, g.regions[f.base].ctrl)) {
    const cap = g.nations[f.nat].capital;
    if (cap >= 0) { f.base = cap; seedField(g, cap, 2); }
  }
  for (const f of g.fleets) if (f.base >= 0 && !allied(g, f.nat, g.regions[f.base].ctrl)) {
    const to = homeOf(g, f.nat).filter((r) => r.port && r.seas.length).sort((a, b) => worth(g, b) - worth(g, a) || a.id - b.id)[0];
    if (to) { f.base = to.id; f.port = to.name; f.zone = to.seas[0]; }
  }
}

/** Deals the wars a campaign opens with: one between a great power and a country in its reach, then one or two more between neighbours. */
function dealWars(g: Game): void {
  const W = SANDBOX.wars, map = borders(g), used = new Set<string>();
  const up = (id: string): boolean => { const n = g.nations[id]; return !!n?.alive && !n.dormant && !used.has(id) && homeOf(g, id).length > 0; };
  const even = (a: string, b: string): boolean => { const x = mapStrength(g, a), y = mapStrength(g, b); return Math.min(x, y) >= W.near * Math.max(x, y); };
  const pick = <T>(list: T[], ...key: string[]): T | undefined => list[Math.floor(scriptDraw(g, 'war', ...key) * list.length)];
  const begin = (a: string, b: string): void => {
    used.add(a); used.add(b);
    setWar(g, a, b);
    g.nations[a].offStart[b] = 1;
    g.flags[`war:${a}:${b}`] = 1;
  };
  const reach = (a: string): string[] => [...shoresNear(g, a, W.sea, W.sea).keys()];
  const near = (a: string): string[] => [...new Set([...(map.get(a)?.keys() ?? []), ...reach(a)])].filter((b) => b !== a && up(b) && even(a, b)).sort();
  const great = majorsOf(g).filter((a) => up(a) && near(a).length > 0).sort();
  const a = pick(great, 'great'), b = a ? pick(near(a), 'foe') : undefined;
  if (a && b) {
    const flip = scriptDraw(g, 'war', 'side') < 0.5;
    for (const [id, side] of [[a, flip ? 'axis' : 'allies'], [b, flip ? 'allies' : 'axis']] as const) { const n = g.nations[id]; n.align = side; n.opinion = n.home = side === 'axis' ? 100 : -100; noteLeader(g, side, id); }
    begin(a, b);
    headline(g, 'war', `${g.nations[a].name} and ${g.nations[b].name} are at war. Every other country is choosing whom to stand by, or whom to go for next.`, a);
  }
  const more = scriptDraw(g, 'war', 'count') < W.two ? 1 : 2;
  for (let k = 0; k < more; k++) {
    // (Each over the claim the country was dealt, where the two are a match for each other.)
    const list = dealtClaims(g).filter((c) => up(c.nat) && up(c.on) && even(c.nat, c.on) && Math.min(mapStrength(g, c.nat), mapStrength(g, c.on)) >= 8);
    const c = pick(list, `next${k}`);
    if (!c) break;
    begin(c.nat, c.on);
    g.flags[`amb:go:${c.id}`] = 1;
    g.flags['hist:live'] = 1;
    headline(g, 'war', `${g.nations[c.nat].name} is at war with ${g.nations[c.on].name} for ${c.name}: ${c.why}.`, c.nat, c.on === g.human ? g.byName[c.ground[0]]?.id : undefined);
  }
}

/**
 * Deals every living country the strengths a level campaign opens with. Once, on the first day of a campaign at Anything
 * goes, and only while nobody has moved: a country that has played its September has fought it by history's book
 * (Germany in Poland, a siege round Warsaw), and a deal laid over that month would leave its losses, its sieges and its
 * news standing in a world where that war never was. With the player in a later seat the bridge therefore begins the
 * campaign again and deals before the first country moves (campaign-bridge.ts, r2Ship).
 */
export function dealLevel(g: Game): boolean {
  if (!noScript(g) || g.turn !== 1 || g.phase !== 0 || g.flags[DEALT] !== undefined) return false;
  g.flags[DEALT] = 1;
  clearSides(g);
  for (const nat of Object.keys(g.nations).sort()) {
    const home = homeOf(g, nat);
    if (!g.nations[nat].alive || !home.length) continue;
    dealWorks(g, home, levelWorks(homeWorks(g, nat)));
  }
  sendHome(g);
  for (const nat of Object.keys(g.nations).sort()) {
    const n = g.nations[nat], home = homeOf(g, nat), works = homeWorks(g, nat);
    if (!n.alive || !home.length) continue;
    const want = levelArmy(works, home.length);
    dealArmy(g, nat, home, want, works);
    const men = SANDBOX.men.base + SANDBOX.men.perDiv * want;
    g.flags[`mps:${nat}`] = men;
    g.flags[`mpl:${nat}`] = 1;
    g.flags[`mp:${nat}`] = men;
    // (The opening treasury is dealt by the seed too, between the two shares of 'spread': the playtester's six wars of 24
    // December 2026 had 309 of 384 countries raise their first new corps in months 6 to 8, for every small one opened
    // with exactly the same money and bought at the same pace.)
    const purse = SANDBOX.money.spread[0] + scriptDraw(g, 'purse', nat) * (SANDBOX.money.spread[1] - SANDBOX.money.spread[0]);
    n.pp = Math.round(Math.max(SANDBOX.money.least, Math.min(SANDBOX.money.most, n.pp)) * purse);
    dealAir(g, nat);
    levelNavy(g, nat, works);
    dealFleet(g, nat, works);
    n.armyPeak = want;
  }
  dealClaims(g);
  dealWars(g);
  // (The navies of the countries at war are at their stations, and the others' in harbour.)
  for (const f of g.fleets) if (!g.nations[f.nat].atWar.length && f.base >= 0) { f.stance = 'port'; f.zone = g.regions[f.base].seas[0] ?? f.zone; }
  openingStations(g);
  // (What the player plays for is counted from the country as it was dealt.)
  // (the player's own quarrel is noted first: a neighbour that turns his way does not change whom his goals name)
  if (g.human) { pinQuarrel(g, g.human); openGoals(g, g.human, g.turn); }
  // (The supply picture is drawn at once: a country that had no army before the deal had none to save.)
  computeSupply(g);
  // (and with the armies placed and supplied, the neighbour that may come for the player is chosen: sandclaims.ts)
  if (g.human) claimOnPlayer(g, g.human);
  return true;
}
