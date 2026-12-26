// The shores he could land on once a fleet of his holds the sea behind them (release 2, the night playtest of 26 December
// 2026). America beat Germany in November 1944 and stood before Japan for a year with eight corps on its quays and fleets
// worth six hundred, while MOVE THE ARMY said of Kushiro, Sendai and Nagoya that a landing there "would most likely be thrown
// back or cut off". The beach was his at 71 to 94%. What stood against it was the sea: the enemy could bring ships enough to
// close it, and none of his own lay there. The landing's card says so, in its third line, and which fleet to send first; but
// the card opens only for a shore he holds an army over, and the page never named one.
//
//   fleetsFor    his fleets that could be in a sea this month and do not hold it yet, the strongest first (the landing's
//                card reads it too);
//   onceHeld     the best of the shores the enemy could cut off, each read again with the fleet that would do there.
//
// The figures are the landing's own, asked with the fleet put in that sea for the moment of asking. It orders nothing, and no
// rule of the war and no computer country asks it.
import { hopeless, shoreBy, type GoodShore, type Shores } from './goodshores';
import { whatIf } from './look';
import { atSea, cutOff, fleetPower, fleetReach, inPassage, planLanding, surfaceShips } from './navy';
import type { Told } from './ashore';
import type { Fleet, Game } from './types';

/** The shores read again at most, and those named at most. */
const LOOKED = 5, NAMED = 2;
/** A fleet this many times what just keeps the sea open is taken before a smaller one: the enemy comes out against it. */
const SPARE = 1.5;

export interface OnceHeld {
  /** The landing as it would stand with the fleets there. */
  shore: GoodShore;
  sea: number;
  /** The fleets that would do, and what they are worth together. */
  fleets: number[]; worth: number;
  /** The enemy strength that could come, as far as his side knows. */
  foe: number;
}

/**
 * His own fleets that do not hold that sea yet and could be there this month, the strongest first. Not one that lies on the
 * crossing itself: the Pacific Carrier Fleet off Wake Island was what kept those waters open to the troopships, and sent on
 * to the Marshalls it left the landing with no way over.
 */
export const fleetsFor = (g: Game, me: string, sea: number, path: readonly number[] = []): { f: Fleet; p: number }[] => g.fleets
  .filter((f) => f.nat === me && !inPassage(f) && !(atSea(f) && (f.zone === sea || path.includes(f.zone))) && !cutOff(g, f) && fleetReach(g, f).includes(sea))
  .map((f) => ({ f, p: fleetPower(g, f) })).filter((x) => x.p >= 0.5).sort((a, b) => b.p - a.p);

/** Asks `f` with these fleets on patrol in a sea, for the moment of asking. */
function onPatrol<T>(fs: readonly Fleet[], sea: number, f: () => T): T {
  const was = fs.map((x) => ({ zone: x.zone, stance: x.stance }));
  for (const x of fs) { x.zone = sea; x.stance = 'patrol'; }
  try { return whatIf(f); } finally { fs.forEach((x, i) => { x.zone = was[i].zone; x.stance = was[i].stance; }); }
}

/** The fleets he would send there: the smallest that is well enough alone, else the strongest that is enough, else as many as it takes, the strongest first; none where all together are too little. */
function choose(near: { f: Fleet; p: number }[], short: number): { f: Fleet; p: number }[] {
  const alone = near.filter((x) => x.p > short), well = alone.filter((x) => x.p > SPARE * short);
  if (alone.length) return [well.length ? well[well.length - 1] : alone[0]];
  const go: { f: Fleet; p: number }[] = [];
  let sum = 0;
  for (const x of near) { if (sum > short) break; go.push(x); sum += x.p; }
  return sum > short ? go : [];
}

/**
 * Of the shores whose beach he could take and where the enemy could close the sea behind his men (`p.poor`), those he could
 * land on and hold with a fleet of his there first. They leave `p.poor`; one the enemy would throw him back from all the same,
 * by land, goes where such shores stand (`p.strong`).
 */
export function onceHeld(g: Game, p: Shores, told: Told[] = []): OnceHeld[] {
  const me = g.human, out: OnceHeld[] = [];
  if (!me) return out;
  for (const x of p.poor.filter((s) => s.sea === 'shut' && !hopeless(s.chance, 'open')).slice(0, LOOKED)) {
    if (out.length >= NAMED) break;
    const cs = x.corps.map((id) => g.corps.find((c) => c.id === id)!), to = g.regions[x.to], plan = planLanding(g, cs, to, false), h = plan.hold;
    if (plan.why || !h) continue;
    const need = h.known?.need ?? h.need, near = fleetsFor(g, me, h.sea, plan.path).filter((f) => f.f.stance !== 'escort' && surfaceShips(f.f) > 0 && f.f.attacked !== g.turn);
    const go = choose(near, need - h.own.total);
    if (!go.length) continue;
    const then = onPatrol(go.map((f) => f.f), h.sea, () => shoreBy(g, cs, to, told));
    if (!then || hopeless(then.chance, then.sea)) continue;
    p.poor.splice(p.poor.indexOf(x), 1);
    if (then.after === 'lost') p.strong.push(then);
    else out.push({ shore: { ...then, guard: x.guard }, sea: h.sea, fleets: go.map((f) => f.f.id), worth: go.reduce((n, f) => n + f.p, 0), foe: h.known?.foe ?? h.foe });
  }
  return out;
}
