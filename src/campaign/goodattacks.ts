// Every attack worth making this month, at one look (release 2, the campaign's sixth round of 24 December 2026).
//
// Brian, 24 December 2026: "a very smooth and easy and engaging
// experience so it doesn't feel slow and repetitive". With the
// marches at one press (reserves.ts, openground.ts) what is left of a month at war is the attacks, and nothing listed them:
// the pill said "9 armies wait", and which of them had an attack worth ordering was found by holding the pointer over one
// enemy province after another. So this reads the front once and gives the list, for the page MOVE THE ARMY
// (moves-attacks.ts):
//
//   attacksNow   each enemy province or besieged town he could take at FAIR or better: which corps go, which stay behind as
//                a guard, the chance, and what it is likely to cost;
//   strike       one of them ordered, by the game's own order (handed in by the bridge), after its forecast is read again.
//
// A corps is counted in one attack only: a sure attack on an enemy's capital chooses first, then the attack with the best
// chance, and one that shares corps with it is forecast again with those left. Where a big one has more than do for it
// (ENOUGH) and those it can spare make another sure attack beside it, they go there (shared). An army round a town that
// can be stormed at RING or better stays there. So every row can be ordered as it stands, whatever else he orders.
//
// `sure` is what the press for all of them takes: SURE or better, on odds that are not half a guess, with nobody left
// open behind it, no front left no stronger than the enemy beside it that was the stronger before (the beaten counted where
// they can fall back beside it), no far stronger enemy next door to the place it takes with nobody left behind it to cover a
// town he cannot afford to lose, and at no dear price. What is not stays on the list with its own press, since it is his to call.
//
// A corps he has given an order of his own is on nobody's list: told to hold its line or to stand, to dig in, to wait for a
// storm, at work, on a march he sent it on himself, or off the air: an attack ends an army's radio silence, and with it the
// surprise he keeps it for. (The playtest of the same evening: armies told to hold at Warsaw
// and Lublin were sent into Brest, and corps bound for Hamburg turned round for it.) An army that holds because the page
// found it nothing to do (openground.ts) is free as soon as there is something, and so is a corps the staff marches up.
//
// It reads the map as his side sees it (the attack card's own forecast) and orders nothing itself. No rule of the war reads
// this file and no computer country asks it: only the bridge does, when the page opens.
import { armyOf } from './joint';
import { allied, atWar, ensureSupply, fights, gunsRule, hostileUnits, limitAttackers, storesEnd } from './game';
import { armyBand, sightOf } from './intel';
import { followers, guardFor, leftEmpty } from './leftempty';
import { marchOf, staffMarch } from './marches';
import { FAIR, OUTWEIGHED, weight } from './openground';
import { boundBy, vowOf } from './promised';
import { quietArmyOf } from './radiosilence';
import { covered } from './reserves';
import { blocked } from './rivers';
import { postedByHim, standsThisMonth, waitsToSail } from './round';
import { inExile } from './exile';
import { seatLeftOpen } from './seat';
import { ghostAt } from './spyreport';
import { waitsForStorm } from './stormwait';
import { heldNow, mustHold, takenOn } from './takenheld';
import { attackOutlook, candidates, jointForce, stormCandidates, stormOutlook, townSiege, turnsOnReport, whyNotAttack, type Outlook } from './turn';
import type { Corps, Game, Region } from './types';

/** The chance from which the press for all of them orders an attack. */
export const SURE = 0.7;
/** ...and the least the low end of a guessed chance may be. */
export const SURE_LOW = 0.5;
/** A win likely to cost so many men, or so many for each corps that goes, is dear: his to call, however good its chance. */
export const DEAR = 40000, DEAR_CORPS = 5000;

/** The chance of its storm from which an army round a town stays there. */
export const RING = 0.6;

export interface GoodAttack {
  what: 'attack' | 'storm';
  /** The enemy province, or the province of the town he stands round. */
  at: number;
  /** The corps that fight, and the provinces they come from, the one with the most of them first. */
  corps: number[];
  from: number[];
  /** Corps beside it that stay where they stand, so that no enemy walks in behind the attack. */
  guard: number;
  chance: number;
  /** The ends of the chance where the defence is partly a guess; both are `chance` where it is known. */
  lo: number;
  hi: number;
  /** Enemy corps he can see there. */
  foes: number;
  /** His men lost if it is won and if it is thrown back, as the attack's card has them (null where that cannot happen). */
  won: number | null;
  lost: number | null;
  /** Provinces it would leave open to an enemy beside them, with no guard to be had. */
  bare: number[];
  /** Towns of his a win would leave empty with nobody beside them but the army just beaten, which can come round into them the same month. (The attack card's own warning.) */
  round: number[];
  /** Without a guard his staff would keep there is no attack worth making, and with those corps it is a sure one: the provinces that guard would stand in (pinnedBy). */
  post?: number[];
  /** It takes troops from the seat of his government in exile that a landing there asks for, and without them there is no attack worth making (lastseat.ts seatShort). */
  seat?: true;
  /** Provinces where his army is the stronger today and would be no stronger than the enemy beside it with these corps gone. */
  thin: number[];
  /** The enemy next door to the place weighs more than OUTWEIGHED times what would stand in it after a win, and may take it back. `behind`: the provinces they come from where nobody of his side would be left, in front of a town he can least afford to lose; only then is it no sure attack. */
  trap?: { behind: number[] };
  /** The enemy's capital, taken with everyone beside it: a sure attack all the same, though it leaves what `bare` names open for a month (capitalBy). */
  prize?: true;
  /** His supplies would not follow them there (game.ts storesEnd): they would win the place and starve in it (hungryAt). */
  hungry?: true;
  /** A win is likely to cost DEAR men or more. */
  dear: boolean;
  /** The odds turn on a report nobody has checked. */
  report: boolean;
  sure: boolean;
  /** His word to an ally: he promised this very attack. `early`: before the month from which it counts, and then no press for all takes it. */
  vow?: NonNullable<ReturnType<typeof vowOf>>;
}

/** True for a corps he has given no order of his own: only these are put into an attack for him. */
export const unbidden = (g: Game, c: Corps): boolean => (marchOf(g, c) < 0 || staffMarch(g, c)) && atEase(g, c);
/** The same, his marches left aside. */
const atEase = (g: Game, c: Corps): boolean => !c.job && !c.digs && !standsThisMonth(g, c) && !waitsForStorm(g, c) && !quietArmyOf(g, c) && !postedByHim(g, c);
/**
 * A corps he sent on a march of its own that stands at the gate: the place it marches to is held or besieged by the enemy,
 * and beside it. The attack there is what he sent it for. (Find 38 of the playtest of 25 December 2026: two corps sent to
 * Calcutta over the sea stood still beside it, "has no room", and only once their march was ended did the list offer the
 * town at 90 to 94%.)
 */
const atTheGate = (g: Game, c: Corps, to: number): boolean => marchOf(g, c) === to && g.regions[c.reg].nb.includes(to) && atEase(g, c);

/** The enemy's field army in a province as his map gives it, in divisions at full strength: the middle of the staff's band where it is not all identified, and what his agents report there. */
function shownAt(g: Game, me: string, j: number): number {
  const flags = new Map<string, Corps[]>();
  for (const c of hostileUnits(g, g.regions[j], me)) {
    if (c.kind === 'fort' || (gunsRule(g) && !fights(c))) continue;
    const flag = c.joint ?? c.nat;
    flags.set(flag, [...(flags.get(flag) ?? []), c]);
  }
  let sum = 0;
  for (const [nat, cs] of flags) { const b = armyBand(g, j, nat, cs, me, true)!; sum += (b.lo + b.hi) / 2; }
  for (const x of ghostAt(g, j, me)?.list ?? []) if (atWar(g, x.nat, me)) sum += x.divs;
  return sum;
}

/**
 * Where an attack by `go` turns a front that is stronger than the enemy beside it into one that is not, and what is missing
 * there. Asked twice: of the enemy in the other provinces beside it, and of those with the army under attack added, where it
 * can fall back onto ground beside that front. (The Soviet Union, July 1942: Yaroslavl gave half its army to a safe attack on
 * Vologda, kept 8.7 divisions against 7.8 at Kalinin, and fell when Vologda's beaten corps made that 10.0.)
 */
function thinned(g: Game, me: string, go: Corps[], r: Region, seen: Uint8Array): { region: number; movers: Corps[]; want: number }[] {
  const gone = new Set(followers(g, go, r)), out: { region: number; movers: Corps[]; want: number }[] = [];
  const beaten = shownAt(g, me, r.id), back = beaten > 0 ? r.nb.filter((j) => atWar(g, me, g.regions[j].ctrl) && !g.regions[j].units.some((u) => !u.dead && allied(g, u.nat, me))) : [];
  for (const id of new Set([...gone].map((c) => c.reg))) {
    const from = g.regions[id], ours = from.units.filter((u) => !u.dead && allied(g, u.nat, me)), movers = ours.filter((c) => gone.has(c));
    const all = weight(g, ours), stay = weight(g, ours.filter((c) => !gone.has(c)));
    const others = from.nb.reduce((sum, j) => sum + (j !== r.id && seen[j] ? shownAt(g, me, j) : 0), 0), most = others + (back.some((j) => from.nb.includes(j)) ? beaten : 0);
    const want = Math.max(...[others, most].map((foe) => (foe > 0 && all > foe && stay <= foe ? foe - stay + 0.01 : 0)));
    if (want > 0) out.push({ region: id, movers, want });
  }
  return out;
}
/**
 * Whether a win would only put this force in front of a far stronger enemy: what openground.ts asks of ground nobody holds,
 * asked of ground he fights for. (Find 36 of the playtest of 25 December 2026: September 1940, "ATTACK MERSA MATRUH, about
 * 90%", 1.1 divisions from El Alamein with 6.1 Italian ones at Sidi Barrani beside it. The month after, Matruh and El Alamein
 * were both Italian, 4 wars of 4, and nobody stood before Cairo.) On a long front it is a word of warning and no more: of 33
 * such attacks in 30 wars of eight months, the place was held three months later about as often as after any other win. What
 * loses more than the place is a town behind it that nobody was left to cover. (Germany in Libya, late 1942, with such attacks
 * from any empty ground left to the player: 312 and 310 provinces after eight months, against 331 and 320.)
 */
function trapAt(g: Game, me: string, go: Corps[], r: Region, seen: Uint8Array): GoodAttack['trap'] {
  const inside = new Set([...followers(g, go, r), ...r.units.filter((u) => !u.dead && allied(g, u.nat, me))]);
  const near = r.nb.reduce((sum, j) => sum + (seen[j] ? shownAt(g, me, j) : 0), 0);
  if (near <= OUTWEIGHED * weight(g, [...inside])) return undefined;
  const front = covered(g, me);
  return { behind: fromOf(go).filter((id) => front.has(id) && !g.regions[id].units.some((u) => !u.dead && u.kind !== 'fort' && allied(g, u.nat, me) && !inside.has(u))) };
}
/** The fewest of these corps that together weigh `want`, and of those the lightest: one that will do, or the heaviest and then again. */
function leastOf(g: Game, cs: Corps[], want: number): Corps[] {
  const left = [...cs].sort((a, b) => weight(g, [a]) - weight(g, [b]) || a.id - b.id), out: Corps[] = [];
  while (want > 0 && left.length) {
    const i = left.findIndex((c) => weight(g, [c]) >= want), c = left.splice(i < 0 ? left.length - 1 : i, 1)[0];
    out.push(c);
    want -= weight(g, [c]);
  }
  return out;
}

/**
 * Who may go and who stays, for an attack by these corps: the staff's guard kept back, the capital never left open, and
 * taken ground never left to its own people. Nobody where no such force is left. `beaten`: a guard also against the army
 * under attack, where it could come round into a town the attack empties. `strip`: also with those whom the seat of a
 * government in exile asks for.
 */
function sparing(g: Game, me: string, all: Corps[], r: Region, seen: Uint8Array, beaten: boolean, strip = false): { go: Corps[]; bare: number[]; round: number[] } {
  // (Asked until it settles, as the order itself asks once more: a force trimmed to fewer sides finds less room on the roads.)
  const force = (cs: Corps[]): Corps[] => { const cut = limitAttackers(g, jointForce(g, cs, r), r); return cut.length < cs.length ? force(cut) : cut; };
  const cap = g.nations[me].capital;
  let can = all;
  const inSeat = can.filter((c) => c.reg === cap), shut = inSeat.length ? seatLeftOpen(g, me, inSeat, r, seen) : null;
  // (Nobody leaves a capital that would lie open; at the seat of a government in exile as many stay as a landing there asks for.)
  if (shut && !(strip && shut.stay)) { const stay = shut.stay ?? inSeat; can = can.filter((c) => !stay.includes(c)); }
  let go = force(can);
  if (!go.some(fights)) return { go: [], bare: [], round: [] };
  const plan = guardFor(g, me, go, r, undefined, (stay) => force(can.filter((c) => !stay.has(c))), seen, beaten);
  if (plan?.posts.some((p) => p.stay.length)) {
    if (!plan.go.some(fights)) return { go: [], bare: [], round: [] };
    go = plan.go;
  }
  if (takenOn(g)) {
    // (Ground he took and must keep troops near: the last of them there stays, where the attack would take it along.)
    for (const from of new Set(go.map((c) => c.reg))) {
      const near = [g.regions[from], ...g.regions[from].nb.map((j) => g.regions[j])].filter((x) => mustHold(g, x));
      const moving = followers(g, go, r).filter((c) => c.reg === from);
      if (!near.length || !moving.length || g.regions[from].units.some((u) => !u.dead && allied(g, u.nat, me) && !moving.includes(u))) continue;
      if (near.some((x) => !heldNow(g, x, { id: moving[0].id, to: r.id }))) go = force(go.filter((c) => c.reg !== from));
    }
  }
  if (!go.some(fights)) return { go: [], bare: [], round: [] };
  // What it leaves open all the same: ground nobody stays on beside an enemy, or whose loss would cut an army off. (Ground
  // the enemy outweighs with the whole army there is no better guarded by keeping the attack at home: Polesie, October 1941.)
  const open = leftEmpty(g, me, go, r, seen, true).places.filter((p) => !p.stay.length || p.cut || p.strands);
  return { go, bare: open.filter((p) => !p.beaten).map((p) => p.region), round: open.filter((p) => p.beaten).map((p) => p.region) };
}

const fromOf = (cs: Corps[]): number[] => {
  const n = new Map<number, number>();
  for (const c of cs) n.set(c.reg, (n.get(c.reg) ?? 0) + 1);
  return [...n.keys()].sort((a, b) => n.get(b)! - n.get(a)! || a - b);
};

function rowOf(what: GoodAttack['what'], at: number, go: Corps[], look: Outlook, guard: number, foes: number, bare: number[], round: number[], thin: number[], trap?: GoodAttack['trap']): GoodAttack {
  const report = turnsOnReport(look), lo = look.exact ? look.chance : look.chanceLo, hi = look.exact ? look.chance : look.chanceHi;
  const price = look.cost.won?.ours ?? 0, dear = price >= Math.min(DEAR, DEAR_CORPS * go.length);
  return {
    what, at, corps: go.map((c) => c.id), from: fromOf(go), guard, chance: look.chance, lo, hi, foes,
    won: look.cost.won?.ours ?? null, lost: look.cost.lost?.ours ?? null, bare, round, thin, ...(trap ? { trap } : {}), dear, report,
    // (Read in whole percents, as the page prints it: "about 70%" never stands over "under 70%".)
    sure: Math.round(look.chance * 100) >= SURE * 100 && lo >= SURE_LOW && !report && !bare.length && !round.length && !thin.length && !trap?.behind.length && !dear,
  };
}

/**
 * An attack that his staff's guard takes every corps from, or all but too few, and that stands at SURE or better with them.
 * (The newcomer's playtest of 26 December 2026, night round: Italy at Salonika, its aim Athens two marches on, 79% on the
 * province between with three corps against one. All three were the guard of Salonika, so the page of "every place your
 * armies could take this month" did not name it, and whoever goes by the page stood there.) As few of that guard go as leave
 * it a sure one. The row says what it leaves behind, and it is his to call: no press for all takes it. Null where it would
 * lay his capital open, or ground beside it.
 */
function pinnedBy(g: Game, me: string, all: Corps[], spared: Corps[], r: Region, seen: Uint8Array): GoodAttack | null {
  const cap = g.nations[me].capital, force = (cs: Corps[]): Corps[] => { const cut = limitAttackers(g, jointForce(g, cs, r), r); return cut.length < cs.length ? force(cut) : cut; };
  let go = force(all.filter((c) => c.reg !== cap));
  if (!go.some(fights) || go.every((c) => spared.includes(c))) return null;
  const good = (x: Outlook | null): x is Outlook => !!x && Math.round(x.chance * 100) >= SURE * 100;
  let look = attackOutlook(g, go, r);
  if (!good(look)) return null;
  for (const c of go.filter((x) => !spared.includes(x)).sort((a, b) => weight(g, [a]) - weight(g, [b]) || a.id - b.id)) {
    const few = go.filter((x) => x !== c), then = few.some(fights) ? attackOutlook(g, few, r) : null;
    if (good(then)) { go = few; look = then; }
  }
  const open = leftEmpty(g, me, go, r, seen, true).places.filter((p) => !p.stay.length || p.cut || p.strands);
  if (open.some((p) => p.region === cap || g.regions[p.region].nb.includes(cap))) return null;
  const row = rowOf('attack', r.id, go, look, all.length - go.length, hostileUnits(g, r, me).length, open.filter((p) => !p.beaten).map((p) => p.region), open.filter((p) => p.beaten).map((p) => p.region), thinned(g, me, go, r, seen).map((x) => x.region), trapAt(g, me, go, r, seen));
  return { ...row, post: fromOf(go.filter((c) => !spared.includes(c))), sure: false };
}

/** One attack on a province by such of these corps as can be spared for it; null under FAIR. Where it would thin a front too much, the same with enough of them kept at home, if that is a sure one (`spare` false: these corps as they are). */
function attackBy(g: Game, me: string, all: Corps[], r: Region, seen: Uint8Array, spare = true): GoodAttack | null {
  let spared: Corps[] = [];
  const ask = (cs: Corps[], beaten: boolean, strip = false): { row: GoodAttack; go: Corps[]; thin: ReturnType<typeof thinned> } | null => {
    const { go, bare, round } = sparing(g, me, cs, r, seen, beaten, strip);
    if (!strip) spared = go;
    if (!go.length) return null;
    const look = attackOutlook(g, go, r);
    if (!look || look.chance < FAIR) return null;
    const thin = thinned(g, me, go, r, seen);
    return { row: rowOf('attack', r.id, go, look, all.length - go.length, hostileUnits(g, r, me).length, bare, round, thin.map((x) => x.region), trapAt(g, me, go, r, seen)), go, thin };
  };
  const whole = ask(all, false);
  if (!whole) {
    // (The Netherlands led from Batavia, April 1943, find 22 of the small countries' playtest: Bandoeng, a town of its own
    // under siege next door, 88% with Batavia's corps and nothing without them, and the page of "every place your armies
    // could take" did not name it.) The row stands, says what the attack takes from the seat, and is his to call.
    const inSeat = (c: Corps): boolean => c.reg === g.nations[me].capital;
    const over = inExile(g, me) && all.some(inSeat) ? ask(all, false, true) : null;
    if (!over) return spare ? pinnedBy(g, me, all, spared, r, seen) : null;
    // (Find 24, the same town: that row took all three corps, and with Bandoeng won the campaign was over the month after. With
    // one of the three it was 75%, and Batavia stood.) So the strongest of the seat's go alone, as few as leave it a good attack.
    const from = over.go.filter(inSeat).sort((a, b) => weight(g, [b]) - weight(g, [a]) || a.id - b.id);
    for (let n = 1; spare && n < from.length; n++) {
      const few = ask(all.filter((c) => !inSeat(c) || from.indexOf(c) >= 0 && from.indexOf(c) < n), false, true);
      if (few && Math.round(few.row.chance * 100) >= SURE * 100) return { ...few.row, guard: all.length - few.go.length, seat: true, sure: false };
    }
    return { ...over.row, seat: true, sure: false };
  }
  if (!spare) return whole.row;
  // (Yugoslavia, October 1942: 68% on Vojvodina with both corps of Zagreb, and the Italians beaten there walked into Zagreb the
  // same month. Where a guard leaves a sure attack, it stays; where it would cost him the attack, the row says what a win
  // leaves open, and the attack is his to call.)
  const round = whole.row.round.length > 0, kept = round ? ask(all, true) : null;
  if (kept?.row.sure) return kept.row;
  const first = kept?.thin.length ? kept : whole;
  if (!first.thin.length || Math.round(first.row.chance * 100) < SURE * 100) return whole.row;
  // (Others step in for those kept at home, and may thin their own front in turn: then some of those stay too, and it is asked
  // once more. Kharkov, May 1942: 21 divisions with one corps beside them, while the attack on Sumy emptied Kursk.) Asked of
  // everyone in reach first, and then of the first force alone.
  for (const from of [all, first.go]) {
    const home = new Set<Corps>();
    for (let now: ReturnType<typeof ask> = first, i = 0; i < 4 && now?.thin.length; i++) {
      for (const x of now.thin) for (const c of leastOf(g, x.movers, x.want)) home.add(c);
      now = ask(from.filter((c) => !home.has(c)), round);
      if (now?.row.sure) return { ...now.row, guard: all.length - now.go.length };
    }
  }
  return whole.row;
}

/**
 * The enemy's capital with everyone beside it, where no attack on it is a sure one that also leaves a guard on every road:
 * what decides a country is worth a road left open for a month. (The playtest of whole campaigns, 26 December 2026: Poland
 * stood until December 1939 to May 1940 and longer against this list's button, and fell by November or December against the
 * computer's own staff. Warsaw was "yours to call" for what it left open at Lodz, or its corps had gone to a safer attack.
 * With this and RING, below, the same six wars: November, December, November, March, November and November.) Null where it
 * would cut troops of his off, or lay ground beside his own capital open.
 */
function capitalBy(g: Game, me: string, all: Corps[], r: Region, seen: Uint8Array): GoodAttack | null {
  const cap = g.nations[me].capital, force = (cs: Corps[]): Corps[] => { const cut = limitAttackers(g, jointForce(g, cs, r), r); return cut.length < cs.length ? force(cut) : cut; };
  const go = force(all.filter((c) => c.reg !== cap));
  if (!go.some(fights)) return null;
  const look = attackOutlook(g, go, r), row = look && rowOf('attack', r.id, go, look, all.length - go.length, hostileUnits(g, r, me).length, [], [], []);
  if (!row?.sure) return null;
  const open = leftEmpty(g, me, go, r, seen, true).places;
  if (open.some((p) => p.cut || p.strands || g.regions[p.region].nb.includes(cap))) return null;
  return { ...row, bare: open.filter((p) => !p.beaten).map((p) => p.region), prize: true };
}

/** The capital of the country that holds it. */
const seatOf = (g: Game, r: Region): boolean => g.nations[r.ctrl]?.capital === r.id;
/** The assault on a town he stands round, by every corps there that is not in an attack already; null under FAIR. */
function stormBy(g: Game, me: string, all: Corps[], r: Region): GoodAttack | null {
  if (!all.some(fights)) return null;
  const look = stormOutlook(g, r.id, all);
  if (!look || look.chance < FAIR) return null;
  return rowOf('storm', r.id, all, look, 0, townSiege(g, r.id)?.inside ?? (r.garr ?? []).filter((u) => !u.dead && atWar(g, u.nat, me)).length, [], [], []);
}

/**
 * The attack on a province his supplies would not reach once it is taken, beyond the last railway or port: said on its row,
 * and no sure attack, so the press for all of them leaves it to him, as it leaves out open ground of that kind (openground.ts
 * `supplies`) and as a computer's staff does (game.ts pastStores). An enemy capital is worth the hunger. (The second night of
 * whole campaigns, 26 December 2026, two wars each as Japan and Italy, 24 months: of 84 corps that went hungry 37 had been sent
 * by this list to such ground, 18 of them by the press for all, and no word on it said so. The Sudan and Szechwan took whole
 * armies, 43,758 men in one month.) Call ensureSupply first.
 */
function hungryAt(g: Game, me: string, r: Region, x: GoodAttack | null): GoodAttack | null {
  return x && storesEnd(g, me, r) ? { ...x, hungry: true, sure: x.sure && seatOf(g, r) } : x;
}

const keyOf = (x: GoodAttack): string => `${x.what === 'storm' ? 's' : 'a'}${x.at}`;
interface Goal { key: string; r: Region; with: Corps[]; by: (cs: Corps[]) => GoodAttack | null }
/** The order of the list: the sure ones first, of them an enemy capital, then the best chance. */
const better = (g: Game, p: GoodAttack, q: GoodAttack): number => Number(q.sure) - Number(p.sure) || Number(seatOf(g, g.regions[q.at])) - Number(seatOf(g, g.regions[p.at])) || q.chance - p.chance || (g.regions[q.at].fac ?? 0) - (g.regions[p.at].fac ?? 0) || p.at - q.at || (p.what < q.what ? -1 : 1);
/** Each by itself first; then the best chooses its corps, and the next is asked again wherever it has lost some. `used`: corps that are in an attack already. */
function chosen(g: Game, goals: readonly Goal[], used: Set<number>): GoodAttack[] {
  const waits = goals.map((x) => ({ x, now: x.by(x.with) })).filter((w): w is { x: Goal; now: GoodAttack } => !!w.now), out: GoodAttack[] = [];
  while (waits.length) {
    waits.sort((p, q) => better(g, p.now, q.now));
    const { x, now } = waits[0];
    if (now.corps.some((id) => used.has(id))) {
      const again = x.by(x.with.filter((c) => !used.has(c.id)));
      if (again) waits[0].now = again; else waits.shift();
      continue;
    }
    for (const id of now.corps) used.add(id);
    out.push(now);
    waits.shift();
  }
  return out;
}

/** The chance a big attack keeps when it gives corps to another one beside it. */
export const ENOUGH = 0.85;
/**
 * The sure attacks of this list, a big one cut down to what does for it where the corps it gives up make one more sure
 * attack beside it; null where none does. (The campaign's seventh batch, 26 December 2026: Germany against the Soviet
 * Union, October 1941. Eighteen corps went to Volhynia at 94%, and nobody was left for Vinnitsa; with fifteen it is 92%,
 * and the other nine take Vinnitsa at 83%. The best chance chose its corps first and took every one that added a little.)
 */
function shared(g: Game, out: readonly GoodAttack[], goals: readonly Goal[]): GoodAttack[] | null {
  const sure = out.filter((x) => x.sure), used = new Set(sure.flatMap((x) => x.corps));
  const enough = (x: GoodAttack | null): x is GoodAttack => !!x?.sure && Math.round(x.chance * 100) >= ENOUGH * 100;
  let more = 0;
  for (let k = 0; k < sure.length; k++) {
    const big = sure[k], mine = goals.find((y) => y.key === keyOf(big))!;
    if (big.what !== 'attack' || big.prize || big.corps.length < 3 || !enough(big)) continue;
    const his = new Set(big.corps), free = (c: Corps): boolean => his.has(c.id) || !used.has(c.id);
    for (const y of goals) {
      if (sure.some((z) => keyOf(z) === y.key) || !y.with.some((c) => his.has(c.id))) continue;
      // (Every corps that can go there and is in no other attack; then those both could use go back one by one, the heaviest first, until the big one has enough.)
      const back = new Set<Corps>();
      let next = y.by(y.with.filter(free)), left: GoodAttack | null = null;
      for (const both = y.with.filter((c) => his.has(c.id)).sort((a, b) => weight(g, [b]) - weight(g, [a]) || a.id - b.id); next?.sure; ) {
        const goes = new Set(next.corps);
        left = mine.by(mine.with.filter((c) => free(c) && !goes.has(c.id)));
        const c = enough(left) ? undefined : both.find((d) => goes.has(d.id) && !back.has(d));
        if (!c) break;
        back.add(c);
        next = y.by(y.with.filter((d) => free(d) && !back.has(d)));
      }
      if (!next?.sure || !enough(left)) continue;
      sure[k--] = left;
      sure.push(next);
      for (const id of his) used.delete(id);
      for (const id of [...left.corps, ...next.corps]) used.add(id);
      more++;
      break;
    }
  }
  return more ? sure : null;
}

/**
 * The attacks worth making as the front stands, the sure ones first and the best chance first; nothing when it is not his
 * month, and outside the grand campaign. An enemy province stands here once, a town he besieges once.
 *
 * `on`: only what the list says of this ground is wanted, one neighbour's (moves-around.ts asks it of each in turn) or the one
 * place whose button was pressed. Its rows are the ones the whole list has; attacks elsewhere are read only where they would
 * take a corps from one of them.
 */
export function attacksNow(g: Game, seen: Uint8Array = sightOf(g, g.human), on: ((r: Region) => boolean) | null = null): GoodAttack[] {
  const me = g.human;
  if (g.flags.open !== 1 || !me || !g.nations[me]?.atWar.length) return [];
  ensureSupply(g);
  // (Troops he promised an ally at a place attack no other from there: promised.ts. A town they stand round themselves they may storm.)
  const sworn = boundBy(g), army = g.corps.filter((c) => !c.dead && c.kind !== 'fort' && armyOf(c) === me), own = army.filter((c) => unbidden(g, c) && !waitsToSail(g, c));
  const beside = new Set<number>(), rings = new Set<number>();
  for (const c of own) {
    if (c.ap > 0 && !sworn.has(c.id)) for (const j of g.regions[c.reg].nb) beside.add(j);
    if (!c.town && atWar(g, me, g.regions[c.reg].ctrl)) rings.add(c.reg);
  }
  // (RING: an army round a town whose storm stands so well is in no other attack. The same playtest: Warsaw could be stormed at
  // 85%, the button sent the army round it to Lublin at 99%, and a month later the storm stood at 3%.)
  const ringed = new Set<number>();
  for (const j of rings) { const cs = stormCandidates(g, j).filter((c) => unbidden(g, c)), look = stormBy(g, me, cs, g.regions[j]); if (look && Math.round(look.chance * 100) >= RING * 100) for (const c of cs) ringed.add(c.id); }
  for (const c of army) { const to = c.ap > 0 && !sworn.has(c.id) ? marchOf(g, c) : -1; if (to >= 0 && atTheGate(g, c, to)) beside.add(to); }
  const goals: Goal[] = [];
  for (const j of beside) {
    const r = g.regions[j];
    if (!hostileUnits(g, r, me).length || whyNotAttack(g, r)) continue;
    const can = candidates(g, r).filter((c) => ((unbidden(g, c) && !waitsToSail(g, c)) || atTheGate(g, c, j)) && !sworn.has(c.id) && !ringed.has(c.id) && !blocked(g, c, r));
    if (can.some(fights)) goals.push({ key: `a${j}`, r, with: can, by: (cs) => { const safe = attackBy(g, me, cs, r, seen); return hungryAt(g, me, r, seatOf(g, r) && !safe?.sure ? capitalBy(g, me, cs, r, seen) ?? safe : safe); } });
  }
  for (const j of rings) goals.push({ key: `s${j}`, r: g.regions[j], with: stormCandidates(g, j).filter((c) => unbidden(g, c)), by: (cs) => stormBy(g, me, cs, g.regions[j]) });
  const near = on === null ? goals : sharing(goals, on);
  let out = chosen(g, near, new Set());
  const few = shared(g, out, near);
  if (few) {
    const has = new Set(few.map(keyOf));
    out = [...few, ...chosen(g, near.filter((x) => !has.has(x.key)), new Set(few.flatMap((x) => x.corps)))].sort((p, q) => better(g, p, q));
  }
  // What he promised an ally says so; one thrown back before its month would leave him owing it still, so it is his to call.
  for (const x of out) { const vow = vowOf(g, x.at); if (vow) { x.vow = vow; if (vow.early) x.sure = false; } }
  const rank = (x: GoodAttack): number => (x.sure ? 0 : 2) + (x.vow && !x.vow.early ? 0 : 1);
  return out.some((x) => x.vow) ? out.sort((p, q) => rank(p) - rank(q)) : out;
}

/** Of these places to attack, those on the ground `on` names and those that could take a corps from one of them, however long the chain of armies between. */
function sharing<T extends { r: Region; with: Corps[] }>(goals: T[], on: (r: Region) => boolean): T[] {
  const kin = new Set(goals.filter((x) => on(x.r))), corps = new Set<Corps>();
  for (const x of kin) {
    for (const c of x.with) corps.add(c);
    for (const y of goals) if (!kin.has(y) && y.with.some((c) => corps.has(c))) kin.add(y);
  }
  return goals.filter((x) => kin.has(x));
}

/**
 * This attack read again just before it is ordered, after others of the same press have changed the front: the corps that
 * are still where they were and may still go, and all of them where the attack is his own call. `sure` as attacksNow has it. Null where it is no longer worth making.
 */
export function readAgain(g: Game, x: GoodAttack, seen: Uint8Array = sightOf(g, g.human)): GoodAttack | null {
  const me = g.human, r = g.regions[x.at];
  if (!me || !r) return null;
  const was = new Set(x.corps);
  if (x.what === 'storm') return stormBy(g, me, stormCandidates(g, x.at).filter((c) => was.has(c.id)), r);
  if (!hostileUnits(g, r, me).length || whyNotAttack(g, r)) return null;
  const cs = candidates(g, r).filter((c) => was.has(c.id) && !blocked(g, c, r)), now = attackBy(g, me, cs, r, seen, x.sure);
  ensureSupply(g);
  return hungryAt(g, me, r, x.prize && !now?.sure ? capitalBy(g, me, cs, r, seen) ?? now : now);
}
