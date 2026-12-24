// The next aim (release 2; the campaign playtest of 24 December 2026, findings 1 and 8). Greece's short goal was won in
// October 1939 and its bold one in June 1940, "then only 13 divisions by 1946"; Germany after France read "That war is
// yours to start" at the head of its list for years. Beside his campaigns (goals.ts) the player now always has one near
// thing to play for: an aim with a clock, twelve months unless the data says otherwise, laid to fit his position on the
// day. It is an offer and nothing more. One that is won is told as a campaign won is told; one that runs out "was not
// taken up", in one quiet line and no card; and another, a different one, follows as his next month opens.
//
// The aims are data (data/campaign/aims.json): a ladder of rows, each a check that only READS the war. Nothing here is
// read by a computer country, nothing is paid or taken, and a war with nobody at the controls has no aim at all: its
// save is the same to the byte with the switch on or off. A war with a player gains the aim's own flags (all 'aim:...')
// and its lines of news, and nothing else. Behind its own switch (the flag 'aim:on', the act 'nextaimrule'): off, no
// flag of it is left in the war.
//
// The sandbox binds it: nothing is decided by the calendar or by what really happened, an aim never tells a country at
// peace to go to war, and one for a country at war names only an enemy it is at war with already.
import data from '../../data/campaign/aims.json';
import { turnToDate } from '../core/ticket';
import { CIVIC, civicLevel, civicOffers } from './buildings';
import { staffRuns } from './depth';
import { majorsOf } from './diplomacy';
import { orderDoor, townsDoor } from './doorwords';
import { BUDGET, corpsCost, income, scheduledDivisions, specOf, upkeepTotal } from './economy';
import { EASTERN, allied, atWar, callUpHeld, theName, theWords, theatreName } from './game';
import { fieldDivisions, landOf } from './goals';
import { directiveOdds, threatOdds } from './government';
import { corpsKnown, sightOf } from './intel';
import { raisable } from './manpower';
import { crossingsOf, type CrossingOutlook } from './navy';
import { besieged, besiegerOf } from './siege';
import { idleTeams, techOf } from './tech';
import { inOrAt, prizesInReach, townName, townSize } from './towns';
import { dealsOf, whyNoTrade } from './trade';
import type { Game, Nation, Region } from './types';

/** Where the player stands on the day an aim is laid: see the data's own words for each. */
export type AimSpot = 'peace' | 'idle' | 'defence' | 'attack' | 'sea' | 'wait';
export type AimId = 'retake' | 'hold' | 'take' | 'capital' | 'foothold' | 'research' | 'build' | 'army' | 'trade' | 'theatre' | 'road' | 'landing';

/** A row of the ladder. `great`: asked only of a great power. `free`: the title where the ground to clear is his own country's or an ally's. `short`: the title for a list's narrow row. */
interface AimRow { n: number; id: AimId; fits: AimSpot[]; title: string; text: string; months?: number; great?: boolean; free?: string; short?: string }

export const AIMS = data as unknown as {
  months: number; take: { odds: number }; retake: { odds: number }; defence: { threat: number }; army: { share: number; most: number };
  theatre: { most: number }; road: { marches: number }; thread: AimId[]; ladder: AimRow[];
};

/** True where the player is given aims: the grand campaign, with the switch on. */
export const nextAimOn = (g: Game): boolean => g.flags.open === 1 && g.flags['aim:on'] === 1;

/**
 * Turns the aims on or off in a campaign under way. Off, every flag of them leaves the war. False outside the grand
 * campaign, and in a war nobody plays: with no seat taken there is nobody to lay an aim for, so nothing is set and the
 * war's save is the same with the switch on or off.
 */
export function setNextAim(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['aim:on'] = 1;
  else for (const k of Object.keys(g.flags)) if (k.startsWith('aim:')) delete g.flags[k];
  return true;
}

/** The newest aim as the war keeps it: its row, the place it names (-1 for none), the count it asks for (0 for none), the month it was laid and its last month (twelve months run from September to the end of August). */
interface AimKept { row: AimRow; at: number; need: number; laid: number; by: number }

function kept(g: Game): AimKept | null {
  const row = AIMS.ladder.find((r) => r.n === g.flags['aim:row']);
  if (!row) return null;
  return { row, at: g.flags['aim:at'] ?? -1, need: g.flags['aim:need'] ?? 0, laid: g.flags['aim:laid'] ?? 0, by: g.flags['aim:by'] ?? 0 };
}

const date = (turn: number): string => turnToDate(turn).label;

/** Money as the player reads it everywhere: a price rounded, what he holds rounded down. */
const price = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const inHand = (pp: number): string => Math.max(0, Math.floor(pp * BUDGET.scale + 1e-6)).toLocaleString('en-US');

/** What is on order and due inside the clock, so that an aim never counts what is already paid for: divisions of corps, or levels of town buildings. */
function onOrder(g: Game, nat: string, what: 'corps' | 'civic', by: number): number {
  let s = 0;
  for (const b of g.nations[nat].queue) if (b.what === what && b.eta <= by && b.kind !== 'fort') s += what === 'corps' ? b.divs ?? 0 : 1;
  return s;
}

/** The buildings standing in the provinces a nation holds, level by level (those still going up are not counted). */
function buildingsOf(g: Game, nat: string): number {
  let s = 0;
  if (g.flags['cv:any']) for (const r of g.regions) if (r.ctrl === nat) for (const l of CIVIC.lines) s += civicLevel(g, l.id, r.id);
  return s;
}

/** The cheapest building the nation could order today, money apart, that a year's building would finish. */
function cheapestBuilding(g: Game, nat: string, months: number): { label: string; town: string; cost: number } | null {
  let best: { label: string; town: string; cost: number } | null = null;
  for (const r of g.regions) {
    if (r.ctrl !== nat || r.owner !== nat) continue;
    for (const o of civicOffers(g, nat, r.id)) if ((o.why === null || o.poor) && o.months < months && (!best || o.cost < best.cost)) best = { label: o.label, town: townName(r), cost: o.cost };
  }
  return best;
}

/** What the treasury can find inside an aim's clock: what it holds, and what each later month leaves after upkeep. */
const purse = (g: Game, nat: string, months: number): number => Math.max(0, g.nations[nat].pp) + Math.max(0, income(g, nat) - upkeepTotal(g, nat)) * Math.max(0, months - 1);

/** A country that would sign a trade agreement with him today, or undefined. */
function partnerToday(g: Game, nat: string): Nation | undefined {
  const ctx = new Map();
  return Object.values(g.nations).find((b) => b.id !== nat && b.alive && whyNoTrade(g, nat, b.id, ctx) === null);
}

const finished = (g: Game, nat: string): number => techOf(g, nat)?.done.length ?? 0;

/** Home ground: a province the nation began with, not overseas. */
const homeOf = (r: Region, nat: string): boolean => (r.first ?? r.owner) === nat && !r.overseas;

/** Enemy-held provinces in reach of his front against which his attack card, with his corps in reach brought up, reads `least` or better: the richest first. One his side already stands round is about to fall, and is left out. */
function fairTargets(g: Game, nat: string, least: number): { r: Region; capitalOf: string | null }[] {
  const out: { r: Region; capitalOf: string | null }[] = [];
  for (const p of prizesInReach(g, nat, 200)) {
    const r = g.regions[p.region];
    if (besieged(g, r)) { const by = besiegerOf(g, r); if (by && (by === nat || allied(g, nat, by))) continue; }
    if (directiveOdds(g, nat, r.id) < least) continue;
    out.push({ r, capitalOf: p.capitalOf && atWar(g, nat, p.capitalOf) ? p.capitalOf : null });
  }
  return out;
}

/** Home provinces of his own in the hands of a country he is at war with. */
const lostHome = (g: Game, nat: string): Region[] => g.regions.filter((r) => homeOf(r, nat) && r.ctrl !== nat && atWar(g, nat, r.ctrl));

/** True where an enemy's attack card would read the data's odds or better against his capital or a home city he holds. */
function threatened(g: Game, nat: string): boolean {
  for (const r of g.regions) {
    if (r.ctrl !== nat || !homeOf(r, nat)) continue;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') continue;
    const t = threatOdds(g, nat, r.id);
    if (t && t.odds >= AIMS.defence.threat) return true;
  }
  return false;
}

/**
 * His capital and the home cities he holds that the war has come near: a province an enemy holds, or an enemy corps,
 * within two provinces. The capital first, then the city worth most.
 */
function toHold(g: Game, nat: string): Region[] {
  const hot = (x: Region): boolean => atWar(g, nat, x.ctrl) || x.units.some((c) => !c.dead && atWar(g, nat, c.nat));
  const out = g.regions.filter((r) => {
    if (r.ctrl !== nat || !homeOf(r, nat)) return false;
    const size = townSize(g, r);
    if (size !== 'capital' && size !== 'city') return false;
    return r.nb.some((j) => hot(g.regions[j]) || g.regions[j].nb.some((k) => hot(g.regions[k])));
  });
  const seat = g.nations[nat].capital;
  return out.sort((a, b) => Number(b.id === seat) - Number(a.id === seat) || b.vp - a.vp || a.id - b.id);
}

// ---- A campaign on the map, for a great power at war ---------------------------------------------------------------
// (The campaign playtest of 24 December 2026, second look, finding 8: "One aim for four years. Britain January 1942 to
// 1945: 'Germany beaten' ... there is enough to do and no one says what for"; and the night the aims were built
// Germany was offered "Take Lillehammer", then "Take Nalut", single towns with no thread between them.) A great power
// at war is offered the next step of a campaign: a stretch of ground to clear, the road to a capital, a landing that
// leads somewhere. Each is read from the map as it stands in this war and from what his own side can see; none names a
// place because history fought there, and the names are the map's own.

/**
 * The map's own name for the stretch of ground a province stands on: its side theatre's where it has one ("North
 * Africa", "the Balkans"), else the country whose ground it was on the first day ("Norway"). Overseas ground that no
 * theatre covers has none. Provinces of one name are one stretch, so Italy's theatre and Italy's own north are "Italy".
 */
const stretchName = (g: Game, r: Region): string | null => theatreName(r) ?? (r.overseas ? null : g.nations[r.first ?? r.owner]?.name ?? null);

/** The stretch's name as a sentence says it: "North Africa", "the Soviet Union". */
function stretchSaid(g: Game, r: Region): string {
  const n = g.nations[r.first ?? r.owner];
  return theatreName(r) ?? (n ? theName(n) : r.name);
}

/** A shore as a sentence begins with it, by the map's own way of saying where: "The Highlands", "Calabria", "Rennes". */
const shoreSaid = (r: Region): string => { const s = inOrAt(r).replace(/^(in|at) /, ''); return s.charAt(0).toUpperCase() + s.slice(1); };

/** True where the stretch a province stands on carries a country's name, and that country is his own or an ally's: its ground is freed, not cleared. */
function toFree(g: Game, nat: string, r: Region): boolean {
  const name = stretchName(g, r);
  for (const id of Object.keys(g.nations)) if (g.nations[id].name === name) return id === nat || allied(g, nat, id);
  return false;
}

/**
 * How one stretch stands for him: the provinces his enemies hold on it; whether he has a front on it (ground of the
 * stretch that he holds, or an ally's with a field corps of his on it, beside theirs); how much of his army stands
 * at that front; and the province to take next. (An ally's front alone is no front of his: on the first day Germany
 * was offered North Africa for Italy's Libya, with Italy at peace and no German there.)
 */
interface Stretch { name: string; left: number; front: boolean; weight: number; step: number; tier: number; beside: number; vp: number }

/**
 * Every stretch on which a country he is at war with holds ground (or the one named, alone). One walk over the map:
 * the view asks it every time the screen is drawn again, so nothing here reckons odds or searches by sea.
 * The province to take next is one beside ground he holds or where his troops stand, the one with most of his
 * divisions beside it; with none, one beside an ally's ground; with none of those, the first on the map.
 */
function stretches(g: Game, nat: string, only: string | null = null): Map<string, Stretch> {
  const out = new Map<string, Stretch>();
  const foes = new Map<string, boolean>(), friends = new Map<string, boolean>();
  const foe = (id: string): boolean => { let v = foes.get(id); if (v === undefined) foes.set(id, (v = atWar(g, nat, id))); return v; };
  const friend = (id: string): boolean => { let v = friends.get(id); if (v === undefined) friends.set(id, (v = id === nat || allied(g, nat, id))); return v; };
  for (const r of g.regions) {
    if (!foe(r.ctrl)) continue;
    const name = stretchName(g, r);
    if (name === null || (only !== null && name !== only)) continue;
    let s = out.get(name);
    if (!s) out.set(name, (s = { name, left: 0, front: false, weight: 0, step: -1, tier: 9, beside: 0, vp: 0 }));
    s.left++;
    let tier = 2, beside = 0;
    for (const j of r.nb) {
      const x = g.regions[j];
      let divs = 0;
      for (const c of x.units) if (c.nat === nat && !c.dead && c.kind !== 'fort') divs += c.divs;
      beside += divs;
      if (x.ctrl === nat || divs > 0) tier = 0;
      else if (tier > 1 && friend(x.ctrl)) tier = 1;
      if (!s.front && (x.ctrl === nat || divs > 0) && stretchName(g, x) === name) s.front = true;
    }
    s.weight += beside;
    if (tier < s.tier || (tier === s.tier && (beside > s.beside || (beside === s.beside && r.vp > s.vp)))) { s.step = r.id; s.tier = tier; s.beside = beside; s.vp = r.vp; }
  }
  return out;
}

/**
 * The stretch to clear, as the province to take first on it, or null. A stretch is an aim where his enemies hold
 * `theatre.most` provinces of it or fewer and he has a front on it already (ground of it that he holds, or an ally's
 * that his troops stand on, beside theirs): so on the first day of a war across a border the first town over it is
 * the aim, and the country behind it follows. Of several, the one where most of his army stands. On the defence only his own country's ground is named. `not` is a province of the
 * stretch his last aim named; `lean`, where the aim before was won on a stretch, allows that stretch alone.
 */
function stretchFor(g: Game, nat: string, spot: AimSpot, not: number, lean: number): number | null {
  const skip = not >= 0 ? stretchName(g, g.regions[not]) : null, want = lean >= 0 ? stretchName(g, g.regions[lean]) : null;
  if (lean >= 0 && want === null) return null;
  let best: Stretch | null = null;
  for (const s of stretches(g, nat, want).values()) {
    if (s.left > AIMS.theatre.most || !s.front || s.name === skip || (spot === 'defence' && s.name !== g.nations[nat].name)) continue;
    if (!best || s.weight > best.weight || (s.weight === best.weight && s.left < best.left)) best = s;
  }
  return best ? best.step : null;
}

/** True for ground at his own front: a province he holds, or one where a field corps of his stands. */
const atFront = (x: Region, nat: string): boolean => x.ctrl === nat || x.units.some((c) => c.nat === nat && !c.dead && c.kind !== 'fort');

/**
 * The road from his front to a place in enemy hands, through ground held by countries he is at war with: how many
 * marches off it lies (1: it is beside his front) and the province to take next on the way, the one of the nearest
 * with most of his divisions beside it. Null where no such road leads there today.
 */
function roadTo(g: Game, nat: string, to: Region): { marches: number; next: Region } | null {
  if (!atWar(g, nat, to.ctrl)) return null;
  const seen = new Uint8Array(g.regions.length);
  let ring = [to.id];
  seen[to.id] = 1;
  for (let d = 1; ring.length; d++) {
    let next: Region | null = null, most = -1;
    for (const id of ring) {
      const r = g.regions[id];
      if (!r.nb.some((j) => atFront(g.regions[j], nat))) continue;
      let beside = 0;
      for (const j of r.nb) for (const c of g.regions[j].units) if (c.nat === nat && !c.dead && c.kind !== 'fort') beside += c.divs;
      if (beside > most) { next = r; most = beside; }
    }
    if (next) return { marches: d, next };
    const out: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) if (!seen[j] && atWar(g, nat, g.regions[j].ctrl)) { seen[j] = 1; out.push(j); }
    ring = out;
  }
  return null;
}

/**
 * The capital to march on: a seat of government in the hands of a country he is at war with, `road.marches` marches
 * from his front or nearer, by a road whose first province lies on a stretch where he has a front already (as for a
 * stretch to clear: across a border not yet crossed, the first town is the aim; from Normandy the road to Brussels
 * begins in France). The nearest; of two as near, a great power's, then the
 * richer. `lean`, where the aim before was won on a stretch, puts a capital of that stretch first.
 */
function capitalFor(g: Game, nat: string, not: number, lean: number): number | null {
  const dist = new Int16Array(g.regions.length).fill(-1);
  let ring: number[] = [];
  for (const r of g.regions) if (atFront(r, nat)) { dist[r.id] = 0; ring.push(r.id); }
  const found: Region[] = [];
  for (let d = 1; d <= AIMS.road.marches && ring.length; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) {
      const x = g.regions[j];
      if (dist[j] >= 0 || !atWar(g, nat, x.ctrl)) continue;
      dist[j] = d;
      next.push(j);
      if (seatOf(g, x) && (x.first ?? x.owner) !== nat && j !== not) found.push(x);
    }
    ring = next;
  }
  if (!found.length) return null;
  const all = stretches(g, nat), want = lean >= 0 ? stretchName(g, g.regions[lean]) : null, great = majorsOf(g);
  const inside = (r: Region): boolean => { const way = roadTo(g, nat, r), name = way ? stretchName(g, way.next) : null; return name !== null && !!all.get(name)?.front; };
  const mine = (r: Region): number => Number(want !== null && stretchName(g, r) === want);
  const fit = found.filter(inside).sort((a, b) => mine(b) - mine(a) || dist[a.id] - dist[b.id] || Number(great.includes(b.owner)) - Number(great.includes(a.owner)) || b.vp - a.vp || a.id - b.id);
  return fit.length ? fit[0].id : null;
}

/** What his own side sees on a shore today, by the sight his map is drawn with: whether anything is known, and the corps and the forts seen (a fort not identified is one more flag among the corps, as on his map). */
function seenAt(g: Game, nat: string, to: Region): { known: boolean; corps: number; forts: number } {
  const sight = sightOf(g, nat)[to.id];
  if (!sight) return { known: false, corps: 0, forts: 0 };
  const there = g.corps.filter((c) => !c.dead && c.reg === to.id && !allied(g, c.nat, nat));
  const forts = there.filter((c) => c.kind === 'fort' && sight === 2 && corpsKnown(g, c, nat).level !== 'none').length;
  return { known: true, corps: there.length - forts, forts };
}

/** The shores looked at for one laying: the crossings are a search by sea, and a laying may ask twice. */
let shoresMemo: { g: Game; turn: number; nat: string; shores: Region[] } | null = null;

/**
 * The enemy shores his ships can reach this month, the best outlook first, by what he can see. They are the beaches
 * his own page reckons crossings to (navy.ts crossingsOf: enemy shore his army cannot march to), each by its safest
 * crossing, without those a closed sea, a lost sky or a want of ships bars today. A shore that leads somewhere comes
 * before one that does not: one with enemy ground behind the beach, before an island that is all there is. Then, as
 * his landing card orders its warnings: a beach whose sea the enemy can close behind the force comes last, a whole
 * island that can be cut off before it; then the shore where he sees no army before one he cannot see, and that
 * before one he sees defended, the fewer corps the better; then the safer crossing.
 */
function shoresFor(g: Game, nat: string): Region[] {
  if (shoresMemo && shoresMemo.g === g && shoresMemo.turn === g.turn && shoresMemo.nat === nat) return shoresMemo.shores;
  const rows: { to: Region; end: number; cut: number; seen: number; risk: number }[] = [];
  const safest = new Map<number, CrossingOutlook>();
  if (g.nations[nat].sealift > 0) for (const x of crossingsOf(g, nat, { every: true })) {
    const had = safest.get(x.to.id);
    if (!had || x.account.risk < had.account.risk) safest.set(x.to.id, x);
  }
  for (const x of safest.values()) {
    const s = seenAt(g, nat, x.to), hold = x.account.hold;
    rows.push({
      to: x.to, end: Number(!x.to.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))), cut: hold.open ? 0 : hold.island ? 1 : 2,
      seen: !s.known ? 1 : s.corps + s.forts ? 1 + s.corps + s.forts : 0, risk: x.account.risk,
    });
  }
  rows.sort((a, b) => a.end - b.end || a.cut - b.cut || a.seen - b.seen || a.risk - b.risk || a.to.id - b.to.id);
  shoresMemo = { g, turn: g.turn, nat, shores: rows.map((x) => x.to) };
  return shoresMemo.shores;
}

/**
 * Where the player stands today, and why a defence is one: `pressed` where home ground of his is in enemy hands or his
 * capital or a home city is under threat, not where he only has no fair attack to make.
 */
function standsAt(g: Game, nat: string): { spot: AimSpot; pressed: boolean } {
  const me = g.nations[nat], great = majorsOf(g).includes(nat);
  if (!me.atWar.some((id) => g.nations[id]?.alive)) return { spot: great ? 'idle' : 'peace', pressed: false };
  // (No enemy ground beside his own, and none of his beside the enemy's: the sea, or other countries, lie between.)
  if (!prizesInReach(g, nat, 1).length && !lostHome(g, nat).length) return { spot: great ? 'sea' : 'wait', pressed: false };
  if (lostHome(g, nat).length || threatened(g, nat)) return { spot: 'defence', pressed: true };
  return { spot: fairTargets(g, nat, AIMS.take.odds).length ? 'attack' : 'defence', pressed: false };
}

/** Where the player stands today, for the aim that would be laid (the data says each position in words). */
export const aimSpot = (g: Game, nat: string): AimSpot => standsAt(g, nat).spot;

/**
 * The aim a row would give him today, or null where it cannot be done, is already true, or has nothing to name. `not`
 * is the place his last aim named when it came from this row: the next place is offered, never the same one again.
 * `spot` is where he stands today, and `lean` the place of an aim just won that the next one is to carry on from (-1
 * for none): the rows of a campaign read them.
 */
function fromRow(g: Game, nat: string, row: AimRow, not: number, spot: AimSpot, lean = -1): { at: number; need: number } | null {
  const me = g.nations[nat], months = row.months ?? AIMS.months;
  if (row.great && !majorsOf(g).includes(nat)) return null;
  switch (row.id) {
    case 'retake': {
      // Beside ground he holds, the capital first, then the province worth most.
      const back = lostHome(g, nat).filter((r) => r.id !== not && r.nb.some((j) => g.regions[j].ctrl === nat) && directiveOdds(g, nat, r.id) >= AIMS.retake.odds)
        .sort((a, b) => Number(b.cap) - Number(a.cap) || b.vp - a.vp || a.id - b.id);
      return back.length ? { at: back[0].id, need: 0 } : null;
    }
    case 'hold': { const r = toHold(g, nat).find((x) => x.id !== not); return r ? { at: r.id, need: 0 } : null; }
    case 'take': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'capital': { const t = fairTargets(g, nat, AIMS.take.odds).find((x) => !!x.capitalOf && x.r.id !== not); return t ? { at: t.r.id, need: 0 } : null; }
    case 'theatre': { const at = stretchFor(g, nat, spot, not, lean); return at === null ? null : { at, need: 0 }; }
    case 'road': { const at = capitalFor(g, nat, not, lean); return at === null ? null : { at, need: 0 }; }
    case 'landing': { const r = shoresFor(g, nat).find((x) => x.id !== not); return r ? { at: r.id, need: 0 } : null; }
    // (The playtest of 24 December 2026, second look: "one province more, anywhere" led nowhere.) A great power is
    // now offered a shore by name (the row 'landing'), and this one only while no shore can be named for it: every
    // crossing barred today, or out of his ships' reach.
    case 'foothold': return me.sealift > 0 && !(majorsOf(g).includes(nat) && shoresFor(g, nat).length) ? { at: -1, need: landOf(g, nat) + 1 } : null;
    case 'research': return techOf(g, nat) && !staffRuns(g, nat, 'research') && idleTeams(g, nat) > 0 ? { at: -1, need: finished(g, nat) + 1 } : null;
    case 'build': {
      if (staffRuns(g, nat, 'towns')) return null;
      const site = cheapestBuilding(g, nat, months);
      return site && site.cost <= purse(g, nat, months) ? { at: -1, need: buildingsOf(g, nat) + onOrder(g, nat, 'civic', g.turn + months - 1) + 1 } : null;
    }
    case 'army': {
      // A share of the army he has, and never more than his men and his money can raise inside the clock.
      const spec = specOf(g, 'inf'), cost = corpsCost(g, nat, 'inf');
      if (staffRuns(g, nat, 'build') || !spec) return null;
      // (The review of the night it was built: France's dated mobilisation won this aim in two months with no order
      // given.) An aim he wins by waiting is no aim. So the corps that history's mobilisation still brings inside the
      // clock are counted as had, like those on order; and while a standing call-up raises a wave every month (a
      // country with a plan for one, at war with a great power, the call-up not held), the aim is not offered at all.
      if (EASTERN.mobilisation[nat] && !callUpHeld(g, nat) && me.atWar.some((e) => majorsOf(g).includes(e))) return null;
      const corps = Math.min(raisable(g, nat, spec.divs), cost > 0 ? Math.floor(purse(g, nat, months) / cost) : Infinity);
      const room = Math.floor(Math.min(1000, corps) * spec.divs + 1e-9);
      if (room < 1) return null;
      const have = Math.floor(fieldDivisions(g, nat) + onOrder(g, nat, 'corps', g.turn + months - 1) + scheduledDivisions(g, nat, g.turn + months - 1) + 1e-9);
      return { at: -1, need: have + Math.min(room, AIMS.army.most, Math.max(1, Math.round(have * AIMS.army.share))) };
    }
    case 'trade': return !staffRuns(g, nat, 'towns') && partnerToday(g, nat) ? { at: -1, need: dealsOf(g, nat).length + 1 } : null;
    default: return null;
  }
}

/** How much of what a counting aim asks for he has today. */
function haveOf(g: Game, nat: string, id: AimId): number {
  return id === 'foothold' ? landOf(g, nat) : id === 'research' ? finished(g, nat) : id === 'build' ? buildingsOf(g, nat) : id === 'army' ? fieldDivisions(g, nat) : id === 'trade' ? dealsOf(g, nat).length : 0;
}

/**
 * How an aim stands: done, still open, or void, because the place it names is now held by a country he is not at war
 * with (a peace, an armistice, an ally who keeps a province of his): there is nothing left to do for it.
 */
function standing(g: Game, nat: string, a: AimKept): 'done' | 'open' | 'void' {
  // (A place to hold is won by the clock alone, and only while it is his: once lost, there is nothing left to hold.)
  if (a.row.id === 'hold') return g.regions[a.at]?.ctrl !== nat ? 'void' : g.turn > a.by ? 'done' : 'open';
  if (a.row.id === 'theatre') {
    // (A stretch is clear when no country he is at war with holds a province of it, however that came about.)
    const r = g.regions[a.at], name = r ? stretchName(g, r) : null;
    if (!r || name === null) return 'void';
    return stretches(g, nat, name).size ? 'open' : 'done';
  }
  if (a.row.id === 'retake' || a.row.id === 'take' || a.row.id === 'capital' || a.row.id === 'road' || a.row.id === 'landing') {
    const r = g.regions[a.at];
    if (!r) return 'void';
    if (a.row.id === 'retake' ? r.ctrl === nat : allied(g, nat, r.ctrl)) return 'done';
    return atWar(g, nat, r.ctrl) ? 'open' : 'void';
  }
  return haveOf(g, nat, a.row.id) >= a.need - 1e-9 ? 'done' : 'open';
}

/** The nation whose seat of government a province is, or null. */
const seatOf = (g: Game, r: Region): Nation | null => { const n = g.nations[r.owner]; return r.cap && n && n.capital === r.id ? n : null; };

/** An aim's title and sentence, with its place, its count and its day filled in. */
function wordsOf(g: Game, nat: string, a: AimKept): { title: string; text: string; short: string } {
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const place = !r ? '' : a.row.id === 'landing' ? shoreSaid(r) : a.row.id === 'retake' ? r.name : townName(r);
  const owner = r ? seatOf(g, r) ?? g.nations[r.owner] : undefined;
  // ({Area}: the stretch a province stands on, by the map's own name. {In}: "in Sicily", "at Hamburg".)
  const area = r && a.row.id === 'theatre' ? stretchSaid(g, r) : '';
  const fill = (t: string): string => t.replace(/\{Place\}/g, place).replace(/\{Area\}/g, area).replace(/\{In\}/g, r ? inOrAt(r) : '').replace(/\{Owner\}/g, owner ? theName(owner) : '').replace(/\{Need\}/g, String(a.need)).replace(/\{When\}/g, date(a.by));
  const title = fill(r && a.row.free && a.row.id === 'theatre' && toFree(g, nat, r) ? a.row.free : a.row.title);
  return { title, text: fill(a.row.text), short: a.row.short ? fill(a.row.short) : title };
}

/**
 * The week a line of news is dated, as game.ts newsWeek reads it but without its note: an aim's line must leave
 * nothing behind in the war except itself.
 */
function weekOf(g: Game): number {
  const me = g.human, at = me ? g.order.indexOf(me) : -1, reached = g.flags.newsweek ?? 0, month = (g.turn - 1) * 4;
  if (at < 0 || g.phase <= at) return g.week;
  let floor = reached > month ? reached - month : 0;
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn === g.turn; i--) if (g.reports[i].attNat === me) floor = Math.max(floor, g.reports[i].week);
  return Math.max(g.week, floor);
}

/** The words every line of news about an aim carries: the quiet-months run and the tests know the lines by them. */
export const AIM_NEWS = "'s next aim ";
const SET_ASIDE = 'is set aside: the war has come';
/** What the news says of an aim whose month went by with nothing done for it: an offer he let pass, which asks nothing of him. */
export const AIM_LEFT = 'was not taken up';
/**
 * Whether the aim's news of a month is only an offer let pass and the next one laid in its place: nothing was won,
 * and no war set an aim aside. (The campaign playtest of 24 December 2026, second look: a run of quiet months stopped
 * once a year for a country that never took an aim up, 4 of Greece's 14 stops. Such a month is told, and no more.)
 */
export const aimOnlyLeft = (lines: string[]): boolean => lines.some((t) => t.indexOf(`${AIM_NEWS}${AIM_LEFT}: `) >= 0) && !lines.some((t) => t.indexOf(`${AIM_NEWS}is won: `) >= 0 || t.indexOf(SET_ASIDE) >= 0);
/** How the line of an aim set aside for the war ends. */

function tell(g: Game, nat: string, said: string, title: string, place: number): void {
  // (An aim set aside for the war is told in a sentence of its own shape: 'Greece's next aim "New research" is set aside: the war has come.')
  const words = said === SET_ASIDE ? `"${title}" ${said}.` : `${said}: ${title}.`;
  g.headlines.push({ turn: g.turn, week: weekOf(g), text: theWords(`${g.nations[nat].name}${AIM_NEWS}${words}`), kind: 'goal', nat, ...(place >= 0 ? { region: place } : {}) });
}

/** The rows of a campaign: one of them won, and the next aim carries it on (layAim). */
const THREADED: AimId[] = ['theatre', 'road', 'landing', 'foothold'];

/** An aim that has just been decided, for the card that tells of one won. */
export interface AimEnd { won: boolean; title: string; text: string; place: number }

/**
 * Looks at the open aim and returns it if it is decided just now: won the moment what it asks for holds (what stands
 * as the month after its last one opens still counts, as for a campaign), not taken up once that month has gone by.
 * A place to hold is won when its clock has run with the place still his. One that has become void (the place to
 * hold is lost, the place to take is now a friend's or a neutral's), or whose country has fallen, goes without a word. Safe to call as often as an interface likes.
 *
 * (The campaign playtest of 24 December 2026, second look: an aim laid at peace, "New research", stood on through an
 * attack on his country.) An aim laid at peace and not yet won is set aside once he is at war with a living country:
 * closed without blame in one line of news of its own, counted neither as won nor as left ('aim:end' 4), and the aim
 * that fits the war is laid as his month opens, the ladder tried from its head.
 */
export function judgeAims(g: Game, nat: string): AimEnd | null {
  if (!nextAimOn(g) || g.flags['aim:open'] !== 1) return null;
  const me = g.nations[nat], a = kept(g);
  const close = (end: number): void => { delete g.flags['aim:open']; g.flags['aim:end'] = end; };
  if (!me || !me.alive || !a) { close(3); return null; }
  const st = standing(g, nat, a);
  if (st === 'void') { close(3); return null; }
  if (st !== 'done' && g.flags['aim:peace'] === 1 && me.atWar.some((id) => g.nations[id]?.alive)) {
    close(4);
    tell(g, nat, SET_ASIDE, wordsOf(g, nat, a).title, a.at);
    return null;
  }
  if (st !== 'done' && g.turn <= a.by) return null;
  const won = st === 'done';
  close(won ? 1 : 2);
  if (won) g.flags['aim:won'] = (g.flags['aim:won'] ?? 0) + 1;
  const w = wordsOf(g, nat, a);
  tell(g, nat, won ? 'is won' : AIM_LEFT, w.title, a.at);
  return { won, title: w.title, text: w.text, place: a.at };
}

/**
 * Lays an aim if the player has none open: the first row of the ladder, tried from the one after the last aim laid and
 * going round, that fits his position today, can be done, is not already true and is not the last aim over again (a
 * row that counts is never laid twice running; one that names a place names another). Returns its title, or null
 * where one stands already or none fits: then the next call tries again. A country beside the enemy that has no row
 * of its own left to offer takes one from the quiet rows, as a country waiting on the war does.
 *
 * (The playtest of 24 December 2026, second look, finding 8: a thread.) Where the aim before was a stretch to clear,
 * a road to a capital or a foothold, and it was WON, the next aim carries the campaign on before the ladder takes its
 * turn: the rows of `thread` are tried in their order, each where it fits his position today, a stretch to clear only
 * on the ground just fought for, a capital of that ground before any other (and a power with no fair attack to make
 * that month, but not pressed at home, is still on the attack for them). One not taken up leaves the turn to the
 * ladder. After an aim set aside for the war the ladder is tried from its head, as for a first aim. An aim laid at
 * peace is marked ('aim:peace'), so that the outbreak of war can set it aside.
 */
export function layAim(g: Game, nat: string): string | null {
  const me = g.nations[nat];
  if (!nextAimOn(g) || g.flags['aim:open'] === 1 || !me || !me.alive) return null;
  shoresMemo = null;
  const { spot, pressed } = standsAt(g, nat), L = AIMS.ladder;
  const last = kept(g), end = g.flags['aim:end'], from = last && end !== 4 ? L.indexOf(last.row) + 1 : 0;
  const make = (row: AimRow, lean: number, as: AimSpot = spot): AimKept | null => {
    const made = fromRow(g, nat, row, last && row === last.row ? last.at : -1, as, lean);
    if (!made || (last && row === last.row && made.at < 0)) return null;
    return { row, at: made.at, need: made.need, laid: g.turn, by: g.turn + Math.max(1, row.months ?? AIMS.months) - 1 };
  };
  const pick = (fit: AimSpot): AimKept | null => {
    for (let i = 0; i < L.length; i++) {
      const row = L[(from + i) % L.length];
      const made = row.fits.includes(fit) ? make(row, -1) : null;
      if (made) return made;
    }
    return null;
  };
  let a: AimKept | null = null;
  if (last && end === 1 && THREADED.includes(last.row.id)) {
    // (A force just ashore, or at the end of a road, often has no fair attack to make that month, and reads as on
    // the defence: where he is not pressed at home, the campaign still goes on.)
    const on: AimSpot = spot === 'defence' && !pressed ? 'attack' : spot;
    for (const id of AIMS.thread) {
      const row = L.find((x) => x.id === id);
      if (row && row.fits.includes(on) && (a = make(row, last.at, on))) break;
    }
  }
  a = a ?? pick(spot) ?? (spot === 'attack' || spot === 'defence' ? pick('wait') : null);
  shoresMemo = null;
  if (!a) return null;
  for (const k of ['aim:at', 'aim:need', 'aim:end', 'aim:peace']) delete g.flags[k];
  if (spot === 'peace' || spot === 'idle') g.flags['aim:peace'] = 1;
  g.flags['aim:row'] = a.row.n;
  if (a.at >= 0) g.flags['aim:at'] = a.at;
  if (a.need > 0) g.flags['aim:need'] = a.need;
  g.flags['aim:laid'] = a.laid;
  g.flags['aim:by'] = a.by;
  g.flags['aim:open'] = 1;
  const w = wordsOf(g, nat, a);
  tell(g, nat, 'is set', w.title, a.at);
  return w.title;
}

/** The player's aim as a screen shows it. */
export interface AimView {
  /** 'open': it stands. 'won' and 'left': the last one ended so and the next is not laid yet. 'none': there is none to show. */
  state: 'open' | 'won' | 'left' | 'none';
  id: AimId | '';
  title: string;
  text: string;
  /** The one thing it asks for, as a line with a tick; whether it holds today; and how it stands, in figures. */
  label: string;
  done: boolean;
  line: string;
  /** The province it names, or -1. */
  place: number;
  laid: number;
  by: number;
  /** Months left, this one counted: 1 in its last month. */
  left: number;
  /** Aims won so far in this war. */
  won: number;
  /** What tells one aim from another: the quiet-months run stops when it changes. */
  key: string;
  /** The title for a list's narrow row where the row of the ladder has a shorter one ("To Copenhagen"), else the title. */
  short: string;
}

const NONE: AimView = { state: 'none', id: '', title: '', text: '', label: '', done: false, line: '', place: -1, laid: 0, by: 0, left: 0, won: 0, key: '', short: '' };

/** The aim as it stands today, for the objectives page, the briefing and the chief's list. Reads only. */
export function aimView(g: Game, nat: string): AimView {
  const a = nextAimOn(g) ? kept(g) : null;
  if (!a || !g.nations[nat]) return NONE;
  const open = g.flags['aim:open'] === 1, end = g.flags['aim:end'];
  if (!open && end !== 1 && end !== 2) return { ...NONE, won: g.flags['aim:won'] ?? 0 };
  const w = wordsOf(g, nat, a), id = a.row.id;
  const r = a.at >= 0 ? g.regions[a.at] : undefined;
  const done = open ? standing(g, nat, a) === 'done' : end === 1;
  const n = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
  const have = haveOf(g, nat, id), more = Math.max(0, a.need - have);
  let label = w.title, line = '', place = a.at;
  // (The rows of a campaign, the playtest of 24 December 2026, second look: each says how far it has come and names
  // the province to take next, which is also the place the screen goes to.)
  if (r && id === 'theatre') {
    const name = stretchName(g, r), s = done || name === null ? undefined : stretches(g, nat, name).get(name);
    const next = s && s.step >= 0 ? g.regions[s.step] : undefined;
    label = `No enemy province left in ${stretchSaid(g, r)}`;
    line = !s || !next ? 'No enemy holds a province there.'
      : s.left === 1 ? `One province there is still in enemy hands: ${townName(next)}.`
      : `${s.left} provinces there are still in enemy hands. ${s.tier < 2 ? `The nearest to take is ${townName(next)}` : `None of them lies beside your front today: one is ${townName(next)}`}.`;
    if (next) place = next.id;
  } else if (r && id === 'road') {
    const way = done ? null : roadTo(g, nat, r), holder = theName(g.nations[r.ctrl]);
    label = `${townName(r)} in your hands or an ally's`;
    line = done ? `Held by ${holder}.`
      : !way ? `In the hands of ${holder}. No road leads there from your front today.`
      : way.marches === 1 ? `In the hands of ${holder}, and beside your front: it is the next to take.`
      : `In the hands of ${holder}, ${way.marches} marches from your front. Next on the road: ${townName(way.next)}.`;
    if (way) place = way.next.id;
  } else if (r && id === 'landing') {
    const holder = theName(g.nations[r.ctrl]);
    label = `${shoreSaid(r)} in your hands or an ally's`;
    if (done) line = `Held by ${holder}.`;
    else {
      const s = seenAt(g, nat, r);
      const what = [s.corps ? `${s.corps} corps` : '', s.forts ? (s.forts === 1 ? 'a fort' : `${s.forts} forts`) : ''].filter(Boolean).join(' and ');
      line = `In the hands of ${holder}. When this aim was set, a landing here had the best outlook of the shores your ships could reach. ${!s.known ? 'Today you cannot see what stands there' : what ? `Today you can see ${what} there` : 'Today you can see no army there'}. Your ships carry ${g.nations[nat].sealift} corps a month.`;
    }
  } else if (r && id === 'retake') { label = `${r.name} under your flag`; line = done ? 'Under your flag.' : `In the hands of ${theName(g.nations[r.ctrl])}: it must be under your own flag.`; }
  else if (r && id === 'hold') {
    const left = Math.max(1, a.by - g.turn + 1);
    label = `${townName(r)} still under your flag when ${date(a.by)} ends`;
    line = done ? 'Held.' : `Under your flag today: ${left === 1 ? 'this month' : `${left} months`} to hold it.`;
  } else if (r) { label = `${townName(r)} in your hands or an ally's`; line = done ? `Held by ${theName(g.nations[r.ctrl])}.` : `In the hands of ${theName(g.nations[r.ctrl])}.`; }
  else if (id === 'foothold') { label = `${a.need} provinces under your flag`; line = done ? `${n(have)} today.` : `${n(have)} today: ${n(more)} more to take. Your ships carry ${g.nations[nat].sealift} corps a month.`; }
  else if (id === 'research') {
    const idle = open && !done ? idleTeams(g, nat) : 0;
    label = `${a.need} research project${a.need === 1 ? '' : 's'} finished`;
    line = done ? `${n(have)} finished.` : `${n(have)} finished today: one more to come.${idle > 0 ? ` ${idle === 1 ? 'A research team of yours stands' : `${idle} of your research teams stand`} idle: open RESEARCH and give ${idle === 1 ? 'it' : 'them'} work.` : ''}`;
  } else if (id === 'build') {
    const site = open && !done ? cheapestBuilding(g, nat, AIMS.months) : null;
    label = `${a.need} building${a.need === 1 ? '' : 's'} standing in your towns`;
    line = done ? `${n(have)} standing today.` : `${n(have)} standing today: ${n(more)} more to finish.${site ? ` The cheapest to order is the ${site.label.toLowerCase()} at ${site.town}, for ${price(site.cost)}: open ${townsDoor()}.` : ''}`;
  } else if (id === 'army') {
    label = `${a.need} divisions under arms`;
    const cost = open && !done ? corpsCost(g, nat, 'inf') : 0;
    // (What is on its way already, by his own order or by history's mobilisation, is said apart: what is left is his to raise.)
    const coming = open && !done ? Math.min(more, Math.floor(onOrder(g, nat, 'corps', a.by) + scheduledDivisions(g, nat, a.by) + 1e-9)) : 0;
    const arsenal = `${cost > 0 ? ` An infantry corps costs ${price(cost)}, and your treasury holds ${inHand(g.nations[nat].pp)}:` : ''} ${cost > 0 ? 'open' : 'Open'} ${orderDoor()}.`;
    line = done ? `${n(have)} today, forts not counted.`
      : coming <= 0 ? `${n(have)} today, forts not counted: ${n(more)} more to raise.${arsenal}`
      : coming >= more ? `${n(have)} today, forts not counted: ${n(more)} more to come, all on ${more === 1 ? 'its' : 'their'} way already.`
      : `${n(have)} today, forts not counted: ${n(more)} more to come, ${n(coming)} of them on ${coming === 1 ? 'its' : 'their'} way already and ${n(more - coming)} still to raise.${arsenal}`;
  } else if (id === 'trade') {
    const partner = open && !done ? partnerToday(g, nat) : undefined;
    label = `${a.need} trade agreement${a.need === 1 ? '' : 's'} signed`;
    line = done ? `${n(have)} signed.` : `${n(have)} signed today: one more to sign.${partner ? ` ${theName(partner, true)} would sign one today: open TRADE AGREEMENTS.` : ''}`;
  }
  return {
    state: open ? 'open' : end === 1 ? 'won' : 'left', id, title: w.title, text: w.text, label, done, line, place, laid: a.laid, by: a.by,
    left: Math.max(0, a.by - g.turn + 1), won: g.flags['aim:won'] ?? 0, key: open ? `${a.row.n}:${a.at}:${a.need}:${a.laid}` : '', short: w.short,
  };
}
