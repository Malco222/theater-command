// The enemy shores he could land on this month, at one look (release 2, the campaign's seventh round). MOVE THE ARMY lists
// the attacks by land (goodattacks.ts) and the reserves; a country behind the sea has no front to march to, and its page
// said "13 corps need ships" and stopped there (America, September 1943, played on the whole world). The page of sea
// crossings gives the danger of the way over and nothing of the fight, and a landing's chance was found by picking up an
// army and holding the pointer over one beach after another.
//
//   shoresNow    each shore in reach of an army that stands on a quay ready to sail: who would go, the chance once the
//                crossing has taken its share, what it costs, whether the sea stays open behind them, and whether his
//                staff expects them to be still ashore three months on; the best first;
//   landReady    one of them read again, just before the bridge gives the game's own order.
//
// Every figure is the landing card's own (navy.ts planLanding, afterCrossing; ashore.ts), and the enemy is what his map
// shows: a shore he cannot see is counted and never judged. A landing is always his own call: no press takes them all.
// It orders nothing. No rule of the war reads this file and no computer country asks it.
import { turnToDate } from '../core/ticket';
import { skyKept, skyReadingKept } from './air';
import { ashoreSays, type Told } from './ashore';
import { seasUnbarred } from './forgotten';
import { YIELD_ODDS, allied, assess, atWar, fights, hostileUnits, monthsUnfed } from './game';
import { unbidden } from './goodattacks';
import { sightOf } from './intel';
import { harbourShut } from './neutralports';
import { seatHook } from './musterhooks';
import { NAVY, afterCrossing, foeShores, landingOpts, landingRisk, liftLeft, planLanding, seaKept, seaPathTo, seaReadingKept, seaSearch, whyNotLand, type SeaHold } from './navy';
import { FAIR } from './openground';
import { NIGHT } from './nightpresses';
import { PRIZES, burnsThere, hasPrize } from './prizes';
import { boundBy } from './promised';
import { prizeOf } from './towns';
import { outlookOf } from './turn';
import type { Corps, Game, Region } from './types';

/** The most shores looked at closely: those that lead somewhere and are worth most, by the look at the map alone. */
export const SHORES_LOOKED = 24;
/** A crossing on which more than this share of the force would be caught at sea is not offered here (navy.ts, the landing card's "costly crossing"). */
export const SHORE_RISK = 0.25;

export interface GoodShore {
  from: number; to: number;
  corps: number[];
  /** The chance of taking it, once the crossing has taken its share, and the ends of it where the defence is partly a guess. 1 where nobody is seen there. */
  chance: number; lo: number; hi: number;
  /** Enemy corps he can see there. */
  foes: number;
  /** The share of the men caught at sea. */
  risk: number;
  /** His men lost on the beach if it is won and if it is thrown back (null where that cannot happen). */
  won: number | null; lost: number | null;
  /** The sea behind them: his to keep, his today and fought for, or one the enemy can close (on an island they last a while on what they carry). */
  sea: 'open' | 'contested' | 'island' | 'shut';
  /** Three months on, as the landing card has it: his staff expects to hold it, calls it even, or does not expect the force to be still ashore. */
  after: 'holds' | 'even' | 'lost';
  /** Divisions within those months, his and the enemy's, as his staff reckons them. */
  mine: number; theirs: number;
  /** Nobody of his would stay behind in the harbour. */
  bare: boolean;
  /** Corps that stand ready there and stay as its guard, because an enemy he can see stands beside it by land. */
  guard: number;
  /** What the landing leaves there would be weaker than the enemy he can see beside it by land: where most of that enemy stands. -1: no such danger. */
  thin: number;
  /** Corps of his side that stand ashore there already, round a town the enemy still holds. */
  joins?: number;
  /** No supply ship can come in there, for the shore has no harbour and none of his side's stands beside it: the enemy's harbours beside it, one of which they need before what they carry is gone. */
  dockless?: number[];
}
export interface Shores {
  shores: GoodShore[];
  /** Shores in reach he cannot see at all. */
  dark: number[];
  /** Those no supply ship of his could follow to, for a strait on the way is shut to it. */
  dry: number[];
  /** Those he could take and his staff would not expect to hold: the enemy can bring too much against them. And those with a chance under FAIR, or a sea the enemy can close behind them. */
  strong: GoodShore[]; poor: GoodShore[];
  /** Those he could take and hold, where the crossing itself is too dangerous today (SHORE_RISK): the share caught at sea, what of his own would help most, and the share it would leave. */
  wild: { to: number; risk: number; help: string; then: number }[];
  /** Corps his ships can still carry this month, and in a whole one. */
  ships: number; lift: number;
  /** Corps that stand ready to sail, by harbour, the most first. */
  quays: { region: number; corps: Corps[] }[];
}

const strength = (c: Corps): number => c.divs * c.str;
/** The sea behind a beach as his side knows it (what the landing card says). */
const seaOf = (h: SeaHold | undefined): GoodShore['sea'] => {
  if (!h) return 'open';
  const k = (h as SeaHold & { known?: { open: boolean; contested: boolean } }).known ?? h;
  return !k.open ? (h.island ? 'island' : 'shut') : k.contested ? 'contested' : 'open';
};

/** The corps on a quay that could sail, the strongest first. (Not the landing forces of the southern army of a player's Japan: each has a beach of its own, Rules/moves-plan.ts.) */
const ready = (g: Game, me: string, r: Region, sworn = boundBy(g)): Corps[] => r.units.filter((c) => !c.dead && !sworn.has(c.id) && c.nat === me && c.joint === undefined && c.town === undefined && fights(c) && !c.airborne && c.ap >= Math.min(4, c.apMax) && unbidden(g, c) && !(NIGHT.planned && seatHook.waits?.(g, c)))
  .sort((a, b) => strength(b) - strength(a) || a.id - b.id);

/** As many of them as one landing there takes. */
function wave(g: Game, cs: Corps[], to: Region): Corps[] {
  const go: Corps[] = [];
  for (const c of cs) if (whyNotLand(g, [...go, c], to) === null) go.push(c);
  // (Engineers sail with them where the enemy wrecks his harbours and a berth is left; first in the row, so that none of them stays as the guard.)
  const me = g.human!, crew = NIGHT.sappersalong && go.length && quaysAtRisk(g, me, to) ? sappers(g, me, g.regions[go[0].reg]).find((e) => whyNotLand(g, [e, ...go], to) === null) : undefined;
  return crew ? [crew, ...go] : go;
}

/** What a place is worth to him, for the order of the list: a capital, a fallen country brought back, factories, a harbour to supply from, and whether it leads anywhere. */
export function pull(g: Game, to: Region, wanted: ReadonlySet<number>): number {
  const p = prizeOf(g, to.id), inland = to.nb.some((j) => atWar(g, g.human!, g.regions[j].ctrl));
  return 1 + (wanted.has(to.id) ? 6 : 0) + (inland ? 2 : 0) + (p ? (p.capitalOf ? 5 : 0) + (p.frees ? 5 : 0) + 2 * p.factories + (p.harbour ? 2 : 0) + (p.yard > 0 ? 1 : 0) + (p.airfield > 0 ? 0.5 : 0) + p.vp / 2 : 0);
}

/** The beach lost most likely, or the sea behind it the enemy's to close. */
export const hopeless = (chance: number, sea: GoodShore['sea']): boolean => chance < FAIR || sea === 'shut';

/**
 * The enemy's harbours beside a shore where no supply ship could come in, for it has none itself and none of his side's stands
 * beside it; null where the ships can come. (The newcomer's night of 26 December 2026: four American corps landed in Gascony,
 * where nobody stood, and laid down their arms. Bordeaux beside it was the nearest harbour, and only the twentieth line of the
 * landing's card said that they need one.)
 */
function docksBeside(g: Game, me: string, to: Region): Region[] | null {
  const by = to.nb.map((j) => g.regions[j]).filter((r) => r.port);
  return to.port || by.some((r) => allied(g, me, r.ctrl)) ? null : by.filter((r) => atWar(g, me, r.ctrl));
}
/** The same in words, for these corps: how long they last on what they carry, this month counted, and the harbour they need before that. '' where the shore has one. */
export function dockWords(g: Game, me: string, to: Region, cs: Corps[]): string {
  const near = docksBeside(g, me, to)?.slice(0, 3).map((r) => r.name);
  if (!near) return '';
  const till = turnToDate(g.turn + monthsUnfed(Math.min(...cs.map((c) => c.org))) - 1).label.split(' ')[0];
  return `There is no harbour there for your supply ships. What the men carry lasts until about the end of ${till}${near.length ? `: before that they must take ${near.length > 1 ? `one of ${near.slice(0, -1).join(', ')} and ${near[near.length - 1]}` : near[0]} beside it` : ', and no harbour of the enemy\'s stands beside it'}.`;
}

/**
 * True where the harbour he would land at is likely to be wrecked as the enemy is driven from it, and no other of his side's
 * stands beside it to feed the force. (America's landing at Bergen, May 1943, five corps on a shore where nobody was seen: the
 * Germans wrecked the quays, the force was thrown out in its second month on six dice of six, and with the harbour whole it
 * still held then on five of six. The staff "expects to hold it", and the card's twenty-second line said "may be wrecked".)
 */
const quaysAtRisk = (g: Game, me: string, to: Region): boolean =>
  atWar(g, me, to.ctrl) && hasPrize(g, to, 'harbour') && burnsThere(g, to.ctrl, to) && !to.nb.some((j) => g.regions[j].port && allied(g, me, g.regions[j].ctrl));
/** His engineers on a quay who could sail with a landing. */
const sappers = (g: Game, me: string, r: Region): Corps[] => r.units.filter((c) => !c.dead && c.kind === 'eng' && c.nat === me && c.joint === undefined && c.ap >= Math.min(4, c.apMax) && unbidden(g, c));
/** What a wrecked harbour would mean for these corps, in words, and who can put it right; '' where the enemy makes no habit of it. */
export function quayWords(g: Game, me: string, to: Region, cs: Corps[]): string {
  if (!cs.length || !quaysAtRisk(g, me, to)) return '';
  const adj = g.nations[to.ctrl].adj, n = PRIZES.burn.months.harbour, wait = n === 1 ? 'a month' : `${['no', 'one', 'two', 'three', 'four', 'five', 'six'][n] ?? n} months`;
  if (cs.some((c) => c.kind === 'eng')) return `${adj} troops wreck the harbours they are driven from. The engineers among your men can put this one right in half the time.`;
  const near = sappers(g, me, g.regions[cs[0].reg])[0];
  return `${adj} troops wreck the harbours they are driven from. If they wreck this one, no ship feeds your men there for about ${wait}, and hungry men fight at half their strength. ${near ? `Take ${near.name} along: engineers put it right in half the time.` : 'An engineer corps among them would put it right in half the time.'}`;
}

/** One landing by these corps, as its card would have it; null where it cannot be made. (`after` and the divisions are left at nothing where the beach or the sea behind it is lost already.) */
export function shoreBy(g: Game, cs: Corps[], to: Region, told: Told[] = []): GoodShore | null {
  const me = g.human;
  if (!me || !cs.length) return null;
  const p = planLanding(g, cs, to, false);
  if (p.why) return null;
  const going = p.defended && !p.surprise ? afterCrossing(cs, p.risk) : cs;
  const a = p.defended ? assess(g, going, to, landingOpts(g, cs, to)) : null, look = a ? outlookOf(g, a, to, going) : null;
  const chance = look?.chance ?? 1, sea = seaOf(p.hold), from = g.regions[cs[0].reg];
  // (What the enemy could bring there is a long reckoning, and nobody lands where the beach or the sea behind it is lost already.)
  const said = hopeless(chance, sea) ? null : ashoreSays(g, cs, to, me, told);
  const near = docksBeside(g, me, to), dockless = near?.map((r) => r.id);
  return {
    from: from.id, to: to.id, corps: cs.map((c) => c.id), foes: hostileUnits(g, to, me).length, risk: p.risk,
    chance, lo: look ? (look.exact ? look.chance : look.chanceLo) : 1, hi: look ? (look.exact ? look.chance : look.chanceHi) : 1,
    won: look?.cost.won?.ours ?? null, lost: look?.cost.lost?.ours ?? null,
    sea, after: said?.tone === 'lost' ? 'lost' : said?.tone === 'even' ? 'even' : 'holds', mine: said?.divs.ours ?? 0, theirs: said?.divs.theirs ?? 0,
    bare: !from.units.some((u) => !u.dead && allied(g, u.nat, me) && !cs.includes(u)), guard: 0, thin: leftThin(g, me, from, cs), ...(dockless ? { dockless } : {}),
  };
}

/**
 * (The campaign playtest of 25 December 2026, find 31: Oosthaven, May 1942. Four of its five corps sailed for
 * Bandjermasin at 97%, a remnant of 0.4 divisions stayed with 1.1 Japanese divisions next door, and the harbour fell the
 * next month, five dice of five.) Where most of the enemy stands whom he can see beside a harbour by land, if what stays
 * there when these sail would be weaker than that enemy, weighed as the attack card weighs a place an attack leaves
 * (leftempty.ts); -1 where it would not.
 */
function leftThin(g: Game, me: string, from: Region, cs: Corps[], sight = sightOf(g, me)): number {
  let foe = 0, most = 0, at = -1;
  for (const j of from.nb) {
    if (!sight[j]) continue;
    const w = g.regions[j].units.reduce((n, u) => n + (!u.dead && fights(u) && atWar(g, u.nat, me) ? strength(u) : 0), 0);
    foe += w;
    if (w > most) { most = w; at = j; }
  }
  return at >= 0 && from.units.reduce((n, u) => n + (!u.dead && (fights(u) || u.kind === 'fort') && allied(g, u.nat, me) && !cs.includes(u) ? strength(u) : 0), 0) * YIELD_ODDS < foe ? at : -1;
}

/** The landing these corps would make, a guard left behind for the harbour where the landing can spare it: the fewest corps that will do, the lightest first. */
function shoreGuarded(g: Game, cs: Corps[], to: Region, told: Told[]): GoodShore | null {
  const all = cs.length ? shoreBy(g, cs, to, told) : null;
  if (!all || all.thin < 0 || cs.length < 2) return all;
  const me = g.human!, from = g.regions[all.from], sight = sightOf(g, me);
  for (let n = 1; n < cs.length; n++) {
    // (`cs` stands strongest first: the lightest single corps that will do, and past one the lightest of them together.)
    const stay = n === 1 ? [...cs].reverse().map((c) => [c]) : [cs.slice(-n)], left = stay.map((s) => cs.filter((c) => !s.includes(c))).find((go) => leftThin(g, me, from, go, sight) < 0);
    if (!left) continue;
    const x = shoreBy(g, left, to, told);
    // (A landing that would fail without them is not made worse unasked: the row says what it leaves instead.)
    return x && (!hopeless(x.chance, x.sea) || hopeless(all.chance, all.sea)) && (x.after !== 'lost' || all.after === 'lost') ? { ...x, guard: n } : all;
  }
  return all;
}

/** How good a landing is all told, for the order of the list: the chance, what is left of it three months on, the sea behind it, whether a supply ship can come in, whether it strips its harbour, and what is won. */
const merit = (x: GoodShore, worth: number): number => (hopeless(x.chance, x.sea) ? 0.1 : 1) * x.chance * (x.after === 'holds' ? 1 : x.after === 'even' ? 0.6 : 0.15) * (x.sea === 'open' ? 1 : x.sea === 'contested' ? 0.8 : x.sea === 'island' ? 0.5 : 0.2) * (1 - x.risk) * (x.thin >= 0 ? 0.6 : 1) * (x.dockless ? (x.dockless.length ? 0.5 : 0.2) : 1) * worth;

/**
 * The shores he could land on as the month stands, the best first, each from the harbour that serves it best; null outside
 * the grand campaign, at peace, and with no ships. `wanted`: provinces his campaigns or his aim ask for.
 */
export const shoresNow = (g: Game, wanted: ReadonlySet<number> = new Set(), told: Told[] = []): Shores | null =>
  // (Nothing moves while it reads: the ways over the sea and the air over each shore are reckoned once.)
  seaReadingKept(g, seaKept(), () => skyReadingKept(g, skyKept(), () => shoresRead(g, wanted, told)));
function shoresRead(g: Game, wanted: ReadonlySet<number>, told: Told[]): Shores | null {
  const me = g.human;
  if (g.flags.open !== 1 || !me || !g.nations[me]?.atWar.length || g.nations[me].sealift <= 0) return null;
  const ships = liftLeft(g, me), lift = g.nations[me].sealift;
  const sworn = boundBy(g), quays = g.regions.filter((r) => r.port && r.seas.length && allied(g, me, r.ctrl)).map((r) => ({ region: r.id, corps: ready(g, me, r, sworn) })).filter((q) => q.corps.length).sort((a, b) => b.corps.length - a.corps.length || a.region - b.region);
  const out: Shores = { shores: [], dark: [], dry: [], strong: [], poor: [], wild: [], ships, lift, quays };
  if (!quays.length || ships <= 0) return out;
  const on = new Map(quays.map((q) => [q.region, q.corps] as const)), sight = sightOf(g, me);
  // The harbours his forces stand in, of those on the same seas the one with the strongest, with the ways out from it.
  const force = (cs: Corps[]): number => cs.slice(0, ships).reduce((n, c) => n + strength(c), 0);
  const by = new Map<string, { from: Region; corps: Corps[] }>();
  for (const q of quays) {
    const from = g.regions[q.region], k = from.seas.join(','), had = by.get(k);
    if (!harbourShut(g, me, from) && (!had || force(q.corps) > force(had.corps))) by.set(k, { from, corps: q.corps });
  }
  const starts = [...by.values()].map((q) => ({ ...q, force: force(q.corps), ways: seaSearch(g, me, q.from, { max: NAVY.landing.range }) }));
  const seen: { to: Region; worth: number; from: typeof starts }[] = [];
  // (The newcomer's playtest of 26 December 2026, Italy in August 1941: with Suez shut and East Africa living off the land,
  // the list offered its last corps at Mogadishu a landing on Sumatra.)
  // (By the rules of supply, game.ts computeSupply: his own ships feed him anywhere, and in a side theatre a friend's do too.)
  const own = seasUnbarred(g, me), mates = Object.values(g.nations).filter((n) => n.id !== me && n.alive && (n.seaSupply || n.sealift > 0) && allied(g, me, n.id)).map((n) => n.id);
  let shared: Uint8Array[] | null = null;
  const feeds = (to: Region): boolean => to.seas.some((z) => own[z]) || to.nb.some((j) => !!g.supply[me]?.[j] && allied(g, me, g.regions[j].ctrl)) || (to.theatre >= 0 && (shared ??= mates.map((n) => seasUnbarred(g, n))).some((k) => to.seas.some((z) => k[z])));
  for (const to of foeShores(g, me)) {
    const from = starts.filter((q) => seaPathTo(q.ways, to));
    if (!from.length) continue;
    if (!feeds(to)) { out.dry.push(to.id); continue; }
    if (!sight[to.id]) out.dark.push(to.id); else seen.push({ to, worth: pull(g, to, wanted), from });
  }
  const rows: { x: GoodShore; m: number }[] = [];
  for (const s of seen.sort((a, b) => b.worth - a.worth || a.to.id - b.to.id).slice(0, SHORES_LOOKED)) {
    // (The two strongest forces whose crossing is safe enough, and the better landing of the two.)
    const all = s.from.map((q) => ({ q, risk: landingRisk(g, me, seaPathTo(q.ways, s.to)!, s.to) }));
    const ways = all.filter((w) => w.risk < SHORE_RISK).sort((a, b) => b.q.force - a.q.force || a.risk - b.risk || a.q.from.id - b.q.from.id).slice(0, 2);
    if (!ways.length) { rough(g, all.reduce((a, b) => (b.risk < a.risk ? b : a)).q.corps, s.to, told, out); continue; }
    let best: { x: GoodShore; m: number } | null = null;
    for (const w of ways) {
      const go = wave(g, w.q.corps, s.to), x = shoreGuarded(g, go, s.to, told);
      if (x && x.risk < SHORE_RISK && (!best || merit(x, s.worth) > best.m)) best = { x, m: merit(x, s.worth) };
    }
    if (!best) continue;
    // (America in November 1942: four corps stood ashore on Sardinia round Cagliari, and the page offered it again, "nobody seen
    // there", for the last three corps in Cornwall.) Where his side is ashore already it is asked first whether those need more.
    const ashore = hostileUnits(g, s.to, me).length ? [] : s.to.units.filter((u) => !u.dead && fights(u) && allied(g, u.nat, me));
    if (ashore.length) {
      if (ashoreSays(g, ashore, s.to, me, told)?.tone === 'holds') continue;
      best.x.joins = ashore.length;
    }
    if (hopeless(best.x.chance, best.x.sea)) out.poor.push(best.x);
    else if (best.x.after === 'lost') out.strong.push(best.x);
    else rows.push(best);
  }
  out.shores = rows.sort((a, b) => b.m - a.m || a.x.to - b.x.to).map((r) => r.x);
  return out;
}

/**
 * (The newcomer's night of 26 December 2026: America, eight corps in Cornwall, sent an agent to Rennes as the page had asked.
 * The next month Rennes was gone from it without a word: 28 of 100 would be caught at sea.) A shore no harbour of his has a
 * safe enough way to, put where it belongs: the beach or the months after it lost anyway, or only the crossing in the way.
 */
function rough(g: Game, cs: Corps[], to: Region, told: Told[], out: Shores): void {
  const go = wave(g, cs, to), x = shoreGuarded(g, go, to, told);
  if (!x) return;
  if (hopeless(x.chance, x.sea)) { out.poor.push(x); return; }
  if (x.after === 'lost') { out.strong.push(x); return; }
  const best = (planLanding(g, go, to).account?.helps ?? []).filter((h) => h.id !== 'all').sort((a, b) => a.risk - b.risk)[0];
  out.wild.push({ to: to.id, risk: x.risk, help: best?.text ?? '', then: best?.risk ?? x.risk });
}

/** One row read again just before it is ordered: the corps of it that still stand there ready; null where nobody can sail now. */
export function landReady(g: Game, from: number, to: number, told: Told[] = []): GoodShore | null {
  const me = g.human, a = g.regions[from], b = g.regions[to];
  if (!me || !a || !b) return null;
  const go = wave(g, ready(g, me, a), b);
  return shoreGuarded(g, go, b, told);
}
