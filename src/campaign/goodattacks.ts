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
// A corps is counted in one attack only: the attack with the best chance chooses first, and one that shares corps with it is
// forecast again with those left. So every row can be ordered as it stands, whatever else he orders.
//
// `sure` is what the press for all of them takes: SURE or better, on odds that are not half a guess, and with nobody left
// open behind it. What is under that stays on the list with its own press, since a toss-up is his to call.
//
// It reads the map as his side sees it (the attack card's own forecast) and orders nothing itself. No rule of the war reads
// this file and no computer country asks it: only the bridge does, when the page opens.
import { armyOf } from './joint';
import { allied, atWar, ensureSupply, fights, hostileUnits, limitAttackers } from './game';
import { sightOf } from './intel';
import { followers, guardFor, leftEmpty } from './leftempty';
import { FAIR } from './openground';
import { blocked } from './rivers';
import { seatLeftOpen } from './seat';
import { heldNow, mustHold, takenOn } from './takenheld';
import { attackOutlook, candidates, jointForce, stormCandidates, stormOutlook, townSiege, turnsOnReport, whyNotAttack, type Outlook } from './turn';
import type { Corps, Game, Region } from './types';

/** The chance from which the press for all of them orders an attack. */
export const SURE = 0.7;
/** ...and the least the low end of a guessed chance may be. */
export const SURE_LOW = 0.5;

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
  /** The odds turn on a report nobody has checked. */
  report: boolean;
  sure: boolean;
}

/** Who may go and who stays, for an attack by these corps: the staff's guard kept back, the capital never left open, and taken ground never left to its own people. Nobody where no such force is left. */
function sparing(g: Game, me: string, all: Corps[], r: Region, seen: Uint8Array): { go: Corps[]; bare: number[] } {
  // (Asked until it settles, as the order itself asks once more: a force trimmed to fewer sides finds less room on the roads.)
  const force = (cs: Corps[]): Corps[] => { const cut = limitAttackers(g, jointForce(g, cs, r), r); return cut.length < cs.length ? force(cut) : cut; };
  const cap = g.nations[me].capital;
  let can = all;
  if (can.some((c) => c.reg === cap) && seatLeftOpen(g, me, can.filter((c) => c.reg === cap), r, seen)) can = can.filter((c) => c.reg !== cap);
  let go = force(can);
  if (!go.some(fights)) return { go: [], bare: [] };
  const plan = guardFor(g, me, go, r, undefined, (stay) => force(can.filter((c) => !stay.has(c))), seen);
  if (plan?.posts.some((p) => p.stay.length)) {
    if (!plan.go.some(fights)) return { go: [], bare: [] };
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
  if (!go.some(fights)) return { go: [], bare: [] };
  // What it leaves open all the same: ground nobody stays on beside an enemy, or whose loss would cut an army off. (Ground
  // the enemy outweighs with the whole army there is no better guarded by keeping the attack at home: Polesie, October 1941.)
  return { go, bare: leftEmpty(g, me, go, r, seen).places.filter((p) => !p.stay.length || p.cut || p.strands).map((p) => p.region) };
}

const fromOf = (cs: Corps[]): number[] => {
  const n = new Map<number, number>();
  for (const c of cs) n.set(c.reg, (n.get(c.reg) ?? 0) + 1);
  return [...n.keys()].sort((a, b) => n.get(b)! - n.get(a)! || a - b);
};

function rowOf(what: GoodAttack['what'], at: number, go: Corps[], look: Outlook, guard: number, foes: number, bare: number[]): GoodAttack {
  const report = turnsOnReport(look), lo = look.exact ? look.chance : look.chanceLo, hi = look.exact ? look.chance : look.chanceHi;
  return {
    what, at, corps: go.map((c) => c.id), from: fromOf(go), guard, chance: look.chance, lo, hi, foes,
    won: look.cost.won?.ours ?? null, lost: look.cost.lost?.ours ?? null, bare, report,
    // (Read in whole percents, as the page prints it: "about 70%" never stands over "under 70%".)
    sure: Math.round(look.chance * 100) >= SURE * 100 && lo >= SURE_LOW && !report && !bare.length,
  };
}

/** One attack on a province by such of these corps as can be spared for it; null under FAIR. */
function attackBy(g: Game, me: string, all: Corps[], r: Region, seen: Uint8Array): GoodAttack | null {
  const { go, bare } = sparing(g, me, all, r, seen);
  if (!go.length) return null;
  const look = attackOutlook(g, go, r);
  if (!look || look.chance < FAIR) return null;
  return rowOf('attack', r.id, go, look, all.length - go.length, hostileUnits(g, r, me).length, bare);
}

/** The assault on a town he stands round, by every corps there that is not in an attack already; null under FAIR. */
function stormBy(g: Game, me: string, all: Corps[], r: Region): GoodAttack | null {
  if (!all.some(fights)) return null;
  const look = stormOutlook(g, r.id, all);
  if (!look || look.chance < FAIR) return null;
  return rowOf('storm', r.id, all, look, 0, townSiege(g, r.id)?.inside ?? (r.garr ?? []).filter((u) => !u.dead && atWar(g, u.nat, me)).length, []);
}

/**
 * The attacks worth making as the front stands, the sure ones first and the best chance first; nothing when it is not his
 * month, and outside the grand campaign. An enemy province stands here once, a town he besieges once.
 */
export function attacksNow(g: Game, seen: Uint8Array = sightOf(g, g.human)): GoodAttack[] {
  const me = g.human;
  if (g.flags.open !== 1 || !me || !g.nations[me]?.atWar.length) return [];
  ensureSupply(g);
  const own = g.corps.filter((c) => !c.dead && c.kind !== 'fort' && armyOf(c) === me);
  const beside = new Set<number>(), rings = new Set<number>();
  for (const c of own) {
    if (c.ap > 0) for (const j of g.regions[c.reg].nb) beside.add(j);
    if (!c.town && atWar(g, me, g.regions[c.reg].ctrl)) rings.add(c.reg);
  }
  type Goal = { key: string; r: Region; with: Corps[]; by: (cs: Corps[]) => GoodAttack | null };
  const goals: Goal[] = [];
  for (const j of beside) {
    const r = g.regions[j];
    if (!hostileUnits(g, r, me).length || whyNotAttack(g, r)) continue;
    const can = candidates(g, r).filter((c) => !blocked(g, c, r));
    if (can.some(fights)) goals.push({ key: `a${j}`, r, with: can, by: (cs) => attackBy(g, me, cs, r, seen) });
  }
  for (const j of rings) goals.push({ key: `s${j}`, r: g.regions[j], with: stormCandidates(g, j), by: (cs) => stormBy(g, me, cs, g.regions[j]) });
  // Each by itself first; then the best chooses its corps, and the next is asked again wherever it has lost some.
  const waits = goals.map((x) => ({ x, now: x.by(x.with) })).filter((w): w is { x: Goal; now: GoodAttack } => !!w.now);
  const used = new Set<number>(), out: GoodAttack[] = [];
  const better = (p: GoodAttack, q: GoodAttack): number => Number(q.sure) - Number(p.sure) || q.chance - p.chance || (g.regions[q.at].fac ?? 0) - (g.regions[p.at].fac ?? 0) || p.at - q.at || (p.what < q.what ? -1 : 1);
  while (waits.length) {
    waits.sort((p, q) => better(p.now, q.now));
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

/**
 * This attack read again just before it is ordered, after others of the same press have changed the front: the corps that
 * are still where they were and may still go. `sure` as attacksNow has it. Null where it is no longer worth making.
 */
export function readAgain(g: Game, x: GoodAttack, seen: Uint8Array = sightOf(g, g.human)): GoodAttack | null {
  const me = g.human, r = g.regions[x.at];
  if (!me || !r) return null;
  const was = new Set(x.corps);
  if (x.what === 'storm') return stormBy(g, me, stormCandidates(g, x.at).filter((c) => was.has(c.id)), r);
  if (!hostileUnits(g, r, me).length || whyNotAttack(g, r)) return null;
  return attackBy(g, me, candidates(g, r).filter((c) => was.has(c.id) && !blocked(g, c, r)), r, seen);
}
