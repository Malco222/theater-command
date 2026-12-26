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
import { atSea, baseTargets, beachheads, cutOff, fleetPower, fleetReach, inPassage, laneBar, opensAt, planLanding, surfaceShips, surpriseOn, whyNotLand } from './navy';
import type { Told } from './ashore';
import type { Corps, Fleet, Game, Region } from './types';

/** The shores read again at most, and those named at most. */
const LOOKED = 5, NAMED = 2;
/** A fleet this many times what just keeps the sea open is taken before a smaller one: the enemy comes out against it. */
const SPARE = 1.5;
/** The share of the men more that the crossing may cost once the fleet has left it. */
const LEFT = 0.02;

export interface OnceHeld {
  /** The landing as it would stand with the fleets there. */
  shore: GoodShore;
  sea: number;
  /** The fleets that would do, and what they are worth together. */
  fleets: number[]; worth: number;
  /** The enemy strength that could come, as far as his side knows. */
  foe: number;
}

/** A fleet with ships for the task and no convoy or battle this month. */
const free = (g: Game, f: Fleet): boolean => f.stance !== 'escort' && surfaceShips(f) > 0 && f.attacked !== g.turn;
/** The seas behind his men who are ashore beside the enemy on a small piece of ground: the fleet on patrol there keeps their supplies coming. */
const seasBehind = (g: Game, me: string): Set<number> => new Set(beachheads(g, me, true).filter((b) => b.front).flatMap((b) => b.ground.flatMap((id) => (g.regions[id].port ? g.regions[id].seas : []))));
const keepsOpen = (behind: ReadonlySet<number>, f: Fleet): boolean => atSea(f) && f.stance === 'patrol' && behind.has(f.zone);
/**
 * His own fleets that do not hold that sea yet and could be there this month, the strongest first. Not one that lies on the
 * crossing itself: the Pacific Carrier Fleet off Wake Island was what kept those waters open to the troopships, and sent on
 * to the Marshalls it left the landing with no way over. Nor one that keeps the sea open behind men already ashore: Japan's 4th
 * Fleet was sent off Legaspi, the men landed, and the next row sent it on to Borneo.
 */
export function fleetsFor(g: Game, me: string, sea: number, path: readonly number[] = []): { f: Fleet; p: number }[] {
  const near = g.fleets.filter((f) => f.nat === me && !inPassage(f) && !(atSea(f) && (f.zone === sea || path.includes(f.zone))) && !cutOff(g, f) && fleetReach(g, f).includes(sea));
  const behind = near.some(atSea) ? seasBehind(g, me) : new Set<number>();
  return near.filter((f) => !keepsOpen(behind, f)).map((f) => ({ f, p: fleetPower(g, f) })).filter((x) => x.p >= 0.5).sort((a, b) => b.p - a.p);
}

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

/** A shore the enemy could cut off, read again with the fleet that would hold the sea behind it; null where no fleet of his in reach would, or the beach is lost all the same. */
export function fleetThere(g: Game, x: GoodShore, told: Told[] = []): OnceHeld | null {
  const cs = x.corps.map((id) => g.corps.find((c) => c.id === id)!), to = g.regions[x.to], plan = planLanding(g, cs, to, false), h = plan.hold;
  if (plan.why || !h) return null;
  const need = h.known?.need ?? h.need;
  // (The same night's Japan: the Southern Expeditionary Fleet lay in the South China Sea, which the troopships for Kota Bharu cross, and
  // was the only one that could hold the sea behind that beach. So where no other fleet will do, those on the crossing are asked too, and
  // one is named where the crossing stays as safe without it.)
  for (const path of [plan.path, []]) {
    const go = choose(fleetsFor(g, g.human!, h.sea, path).filter((f) => free(g, f.f)), need - h.own.total);
    if (!go.length) continue;
    const then = onPatrol(go.map((f) => f.f), h.sea, () => shoreBy(g, cs, to, told));
    if (then && !hopeless(then.chance, then.sea) && then.risk <= x.risk + LEFT) return { shore: { ...then, guard: x.guard }, sea: h.sea, fleets: go.map((f) => f.f.id), worth: go.reduce((n, f) => n + f.p, 0), foe: h.known?.foe ?? h.foe };
  }
  return null;
}

/** A fleet that would hold the sea behind a shore if it had its base where the troops sail from, and lies too far away today. */
export interface BaseFirst { fleet: Fleet; at: Region; worth: number; /** It is on its way there already. */ coming?: true }
/** His fleets that are not in reach of a sea and would be from a harbour of his, with what each is worth; those that can be in that harbour within the month first, the smallest first in each part. */
function fromThere(g: Game, at: Region, sea: number): { f: Fleet; p: number }[] {
  const behind = seasBehind(g, g.human!), near = (f: Fleet): boolean => {
    const was = { base: f.base, home: f.home, zone: f.zone };
    f.base = at.id; f.home = f.zone = at.seas[0];
    try { return fleetReach(g, f).includes(sea); } finally { Object.assign(f, was); }
  };
  if (!at.port) return [];
  return g.fleets.filter((f) => f.nat === g.human && !keepsOpen(behind, f) && !inPassage(f) && !cutOff(g, f) && free(g, f) && !fleetReach(g, f).includes(sea) && baseTargets(g, f).includes(at) && near(f))
    .map((f) => ({ f, p: fleetPower(g, f), soon: fleetReach(g, f).some((z) => at.seas.includes(z)) })).sort((a, b) => Number(b.soon) - Number(a.soon) || a.p - b.p);
}
/** One already on its way to that harbour and strong enough. */
const onItsWay = (g: Game, at: Region, need: number): BaseFirst | null => {
  const f = g.fleets.find((x) => x.nat === g.human && inPassage(x) && x.base === at.id && fleetPower(g, x) > need);
  return f ? { fleet: f, at, worth: fleetPower(g, f), coming: true } : null;
};
/** That fleet, the smallest that would do; null where there is none, or one in reach already does. (Japan's battleships and carriers lay at Kure while the sea off Kota Bharu was Britain's to close.) */
export function baseFirst(g: Game, x: GoodShore, told: Told[] = []): BaseFirst | null {
  const cs = x.corps.map((id) => g.corps.find((c) => c.id === id)!), to = g.regions[x.to], at = g.regions[x.from], plan = planLanding(g, cs, to, false), h = plan.hold;
  if (plan.why || !h) return null;
  const need = (h.known?.need ?? h.need) - h.own.total, coming = onItsWay(g, at, need);
  if (coming) return coming;
  for (const { f, p } of fromThere(g, at, h.sea)) {
    if (p <= need) continue;
    const then = onPatrol([f], h.sea, () => shoreBy(g, cs, to, told));
    if (then && !hopeless(then.chance, then.sea)) return { fleet: f, at, worth: p };
  }
  return null;
}

/** A sea on the way to a shore that the enemy closes to his troopships, and his fleet that would open it: one that can be there this month, or else one that could from the harbour his men sail from. */
export interface Barred { sea: number; fleet: { f: Fleet; p: number } | null; base: BaseFirst | null; /** What would still hold them once a fleet had opened it, in the landing's own words. */ then?: string }
/**
 * What bars these corps from a shore where nothing but such a sea does; null where they could sail, or something else holds them.
 * (Japan, September 1941: the month after its declaration of war the sea off Kota Bharu was shut, and the two divisions meant for
 * Malaya stood on their quay with no word on the page.)
 */
export function barredBy(g: Game, cs: Corps[], to: Region): Barred | null {
  const me = g.human;
  if (!me || !cs.length || surpriseOn(g, me, to) || whyNotLand(g, cs, to) === null) return null;
  const at = g.regions[cs[0].reg], bar = laneBar(g, me, at, to);
  if (bar.kind !== 'sea') return null;
  // (Its own fleet put there for the moment of asking: only then is every other reason read, the sky and the ships among them.)
  let then = '';
  const opens = (f: Fleet): boolean => {
    const why = onPatrol([f], bar.sea, () => whyNotLand(g, cs, to));
    if (why && !then && onPatrol([f], bar.sea, () => laneBar(g, me, at, to)).kind !== 'sea') then = why;
    return why === null;
  };
  const near = fleetsFor(g, me, bar.sea).filter((x) => free(g, x.f));
  if (near.length && opens(near[0].f)) return { sea: bar.sea, fleet: near.reduceRight<{ f: Fleet; p: number } | null>((had, x) => had ?? (opens(x.f) ? x : null), null), base: null };
  const coming = onItsWay(g, at, opensAt(g, bar.sea, me));
  if (coming) return { sea: bar.sea, fleet: null, base: coming };
  const far = fromThere(g, at, bar.sea).find((x) => opens(x.f));
  return { sea: bar.sea, fleet: null, base: far ? { fleet: far.f, at, worth: far.p } : null, ...(!far && then ? { then } : {}) };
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
    const o = fleetThere(g, x, told);
    if (!o) continue;
    p.poor.splice(p.poor.indexOf(x), 1);
    if (o.shore.after === 'lost') p.strong.push({ ...o.shore, guard: 0 }); else out.push(o);
  }
  return out;
}
