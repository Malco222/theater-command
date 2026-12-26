// "Join my war" (release 2, behind g.flags.joinwar beside war meetings, off as shipped): the player asks an ally to
// declare war on an enemy of his that it is at peace with.
//
// Brian, 25 December 2026, of war meetings: "to coordinate moves and attacks?", "the ally will always look out for their
// best interest", "so it has to be mutually benificial", "you can't alway trust what they agree to". Up to here an ally
// that stands aside could not be asked for anything: Italy while Germany fights France, the Soviet Union while Britain
// and America fight Japan.
//
// The ally's staff weighs a new war as its staffs weigh any (ownwars.ts numbersOn, opening.ts readOn, by its own reading
// and no more): what it could take on the frontier and how likely, the army that stands on that frontier anyway, what it
// has on its hands already, the enemy on its own land, how far it stands by its friends. It goes for no hopeless war at
// any price. Agreed, it declares war in the month it named, before its army moves, and opens an offensive there as a
// staff does that enters a war by notice (finish.ts). Until then it weighs the promise again each month like every
// other (meeting.ts reweigh), and may go back on it.
//
// A country in a truce with that enemy keeps it, one that has given notice of that war already needs no asking, and a
// computer Japan goes to war with Britain and America by its own plan alone (roads.ts), which is only read here.

import data from '../../data/campaign/meeting.json';
import type { Game, Pledge, PledgeTerm, Region } from './types';
import { allied, atWar, collapseScore, declareWar, fieldArmy } from './game';
import { holds } from './diplomacy';
import { beachesOf, friendCalls, inMarch, numbersOn, shoresOf } from './ownwars';
import { friendNeed, readOn } from './opening';
import { launch, opsOf } from './staff';
import { truceBars, truceLeft } from './parley';
import { warNotices } from './finish';
import { ROADS, preparing, roadsWeighed } from './roads';
import { PACIFIC } from './pacific';
import { patronOfClient, tiedPair } from './far';
import { meetingOn } from './pledges';
import { nameBook, nameOn } from './goodname';
import { The, at, monthName, odds1, readingOf, soonest, warsRead, worthTo, type Weighed } from './meeting';

const M = data, W = data.war;

export const joinOn = (g: Game): boolean => meetingOn(g) && g.flags.joinwar === 1;
export function setJoin(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.joinwar = 1;
  else delete g.flags.joinwar;
  return (g.flags.joinwar === 1) === on;
}
export const joinHelp = (g: Game): string => (!joinOn(g)
  ? g.flags.joinwar === 1 ? 'Asking an ally to join a war is on, but works only with war meetings and messages to allies.' : 'Asking an ally to join a war is off: an ally that stands aside cannot be asked in.'
  : 'Asking an ally to join a war is on: press SEND WORD under DIPLOMACY, pick the ally, and press Join my war.');

// ---- Whom it could join a war against ---------------------------------------------------------------------------------

/** A war an ally stands aside from: the player's enemies on one side that it could come at, the one with the largest army first. */
export interface NewWar { chief: string; foes: string[] }
export function newWars(g: Game, nat: string): NewWar[] {
  const me = g.human;
  if (!joinOn(g) || me === null || nat === me || !g.nations[nat]?.alive || g.nations[nat].dormant || !allied(g, me, nat)) return [];
  // (A client state follows its patron into war, and nobody else.)
  const patron = patronOfClient(nat);
  if (patron && tiedPair(g, nat, patron)) return [];
  const read = warsRead(g), had = read.get(nat);
  if (had) return had;
  const out: NewWar[] = [];
  let shores: Map<string, Region[]> | null = null;
  const foes = g.nations[me].atWar
    .filter((e) => g.nations[e]?.alive && !g.nations[e].dormant && !atWar(g, nat, e) && !allied(g, nat, e) && (inMarch(g, nat, e) || !!(shores ??= shoresOf(g, nat)).get(e)?.length))
    .map((e) => ({ e, army: readOn(g, nat, e).army })).filter((x) => x.army >= W.least).sort((a, b) => b.army - a.army || (a.e < b.e ? -1 : 1));
  for (const { e } of foes) {
    const w = out.find((x) => allied(g, x.chief, e));
    if (w) w.foes.push(e); else out.push({ chief: e, foes: [e] });
  }
  // (Whoever is tied to one of them comes in with him: Manchukuo, that Britain has no quarrel with, beside Japan.)
  for (const w of out) for (const x of Object.values(g.nations)) {
    const p = patronOfClient(x.id);
    if (p && w.foes.includes(p) && !w.foes.includes(x.id) && x.alive && !x.dormant && tiedPair(g, x.id, p) && !atWar(g, nat, x.id) && inMarch(g, nat, x.id)) w.foes.push(x.id);
  }
  read.set(nat, out);
  return out;
}
/** Everybody it would be at war with by going to war on one of them. */
export const warOn = (g: Game, nat: string, foe: string): string[] => newWars(g, nat).find((w) => w.foes.includes(foe))?.foes ?? [foe];
export function names(g: Game, foes: string[], start = false): string {
  const all = foes.map((e, i) => The(g, e, start && i === 0));
  return all.length > 1 ? `${all.slice(0, -1).join(', ')} and ${all[all.length - 1]}` : all[0];
}
/** The allies that stand aside from a war of the player's which they could come into; the largest army first. */
export function joinersOf(g: Game): string[] {
  if (!joinOn(g) || g.human === null || !g.nations[g.human]?.alive) return [];
  return Object.keys(g.nations).filter((x) => x !== g.human && g.nations[x].alive && !g.nations[x].dormant && allied(g, g.human!, x) && fieldArmy(g, x) >= M.divisions && newWars(g, x).length > 0)
    .sort((a, b) => fieldArmy(g, b) - fieldArmy(g, a) || (a < b ? -1 : 1));
}
/** The months the player can name for it: one later than for an attack, for an army that has to come up to a quiet frontier first. */
export const warMonths = (g: Game, nat: string): number[] => Array.from({ length: M.ahead }, (_, i) => soonest(g, nat) + W.ready + i);

// ---- The ally's reckoning ----------------------------------------------------------------------------------------------

/**
 * The ground it could go for in a new war, what it wants most first: over the frontier and a few provinces on, each
 * further one counting for less, or a beach that would hold. (The first province over a frontier is seldom what an army
 * goes to war for: Italy looks at Marseille and not at the mountains before it.)
 */
export function prizes(g: Game, nat: string, foes: string[]): { r: Region; v: number }[] {
  const near = new Map<number, number>();
  let edge: number[] = [];
  for (const r of g.regions) {
    if (!foes.includes(r.ctrl)) continue;
    const from = r.nb.map((j) => g.regions[j]).filter((q) => q.ctrl === nat || q.units.some((c) => c.nat === nat && !c.dead && c.kind !== 'fort'));
    // (Beside a colony of its own it counts for less than beside its home.)
    if (from.length) { near.set(r.id, from.some((q) => !q.overseas) ? 1 : W.colony); edge.push(r.id); }
  }
  for (let d = 0; d < W.deep && edge.length; d++) {
    const next: number[] = [];
    for (const id of edge) for (const j of g.regions[id].nb) {
      const v = near.get(id)! * W.step;
      if (!foes.includes(g.regions[j].ctrl) || (near.get(j) ?? 0) >= v) continue;
      near.set(j, v); next.push(j);
    }
    edge = next;
  }
  const out = new Map([...near].map(([id, k]) => [id, worthTo(g, nat, g.regions[id]) * k]));
  if (!out.size) { const shores = shoresOf(g, nat); for (const e of foes) for (const r of beachesOf(g, nat, e, shores.get(e) ?? [])) out.set(r.id, worthTo(g, nat, r) * W.beach); }
  return [...out].map(([id, v]) => ({ r: g.regions[id], v })).sort((a, b) => b.v - a.v || a.r.id - b.r.id);
}
/** The place its staff would go for first, or -1. */
export const eyeOn = (g: Game, nat: string, foe: string): number => prizes(g, nat, warOn(g, nat, foe))[0]?.r.id ?? -1;
/** Japan's staff goes to war with America, Britain and the Dutch by its own plan, and never on a friend's word. */
function byItsPlan(g: Game, nat: string, foes: string[]): string | null {
  if (nat !== PACIFIC?.power) return null;
  const roads = roadsWeighed(g, nat)?.roads ?? [];
  if (foes.some((e) => e === ROADS.america || e === ROADS.britain)) return preparing(g) || roads.some((x) => x.test.ready) ? 'My staff is preparing that war. It goes when the fleet and the army are ready, and no friend names the day.' : 'My fleet decides that war, and it is not ready for it.';
  return preparing(g) && ![ROADS.america, ROADS.britain].some((e) => atWar(g, nat, e)) ? 'My army is spoken for. It gathers for a war of its own in the south.' : null;
}

/**
 * How near its own staff is to this war without anybody asking: 1 where the staff would go this month or has its army
 * coming up for it, less while it waits for an enemy to break (Italy for France: open.json, 'collapsing'), 0 where no
 * choice of its own names these countries. `waits`: whose fall it waits for.
 */
function ripe(g: Game, nat: string, foes: string[]): { near: number; waits: string | null } {
  let near = 0, waits: string | null = null;
  opsOf(g, nat).forEach((op, i) => {
    if (!(op.declare ?? []).some((e) => foes.includes(e)) || g.flags[`st:done:${nat}:${op.id}`] || g.turn < (op.from ?? 1) || g.turn > (op.to ?? 999)) return;
    if (g.flags[`st:op:${nat}`] === i + 1) { near = 1; waits = null; return; }
    const asks = op.if ?? [], fall = asks.find((c) => c.startsWith('collapsing:'));
    if (!fall || !asks.every((c) => c === fall || (!/^(quiet|month|opening|own|friend)\b/.test(c) && !c.includes('|') && holds(g, c)))) return;
    const [who, at0] = fall.slice('collapsing:'.length).split(','), n = g.nations[who];
    const v = !n ? 0 : n.alive ? Math.min(1, Math.max(0, collapseScore(g, who)) / Number(at0)) : n.fellOn ? 1 : 0;
    if (v > near) { near = v; waits = who; }
  });
  return { near, waits };
}

/** The staff's count, as it would say it. */
const counted = (k: number): string => (k >= 1 ? `I would have ${odds1(k)} ${k >= 1.05 ? 'men' : 'man'} for each of theirs` : k < 0.05 ? 'I would meet more than twenty of theirs for each man I can spare' : `I would meet ${1 / k >= 3 ? Math.round(1 / k) : odds1(1 / k)} of theirs for each man I can spare`);

/** What an ally's staff makes of a new war. */
export function askedWar(g: Game, nat: string, x: PledgeTerm, out: Weighed, running: boolean): void {
  const R = readingOf(g, nat), foe = x.enemy ?? '';
  if (!g.nations[foe]?.alive) { out.stop = 'That country is beaten already.'; return; }
  if (atWar(g, nat, foe)) { out.stop = `We are at war with ${The(g, foe)} already.`; return; }
  const foes = warOn(g, nat, foe);
  if (allied(g, nat, foe)) { out.stop = `${The(g, foe, true)} is my friend.`; return; }
  if (truceBars(g, nat, foe)) { out.stop = `I signed a truce with ${The(g, foe)}, and it runs until ${monthName(g.turn + truceLeft(g, nat, foe))}.`; return; }
  const told = warNotices(g).find((n) => n.who === nat && foes.includes(n.on));
  if (told && !running) { out.stop = `You need not ask. I go to war with ${The(g, told.on)} in ${monthName(told.due)} in any case.`; return; }
  const own = byItsPlan(g, nat, foes);
  if (own) { out.stop = own; return; }
  const march = foes.some((e) => inMarch(g, nat, e)), ground = prizes(g, nat, foes);
  if (!march && !ground.length) {
    const some = foes.some((e) => shoresOf(g, nat).get(e)?.length);
    out.stop = some ? `I would have to land, and no beach of ${The(g, foe)} is weak enough for me.` : `My army has no way to come at ${The(g, foe)}.`;
    return;
  }
  const army = fieldArmy(g, nat), line = g.nations[nat].atWar.filter((e) => g.nations[e]?.alive).map((e) => ({ e, here: readOn(g, nat, e).here })).sort((a, b) => b.here - a.here);
  const held = Math.min(1, line.reduce((s, v) => s + v.here, 0) / Math.max(1, army)), k = numbersOn(g, nat, foe), slack = running ? W.slack : 1, mind = ripe(g, nat, foes);
  out.odds = k; out.need = W.need;
  if (mind.near >= 1) out.soon = true;
  const intruder = line.find((v) => v.here > 0)?.e;
  // (What it would do once its own front is safe: it says so, and what has to change first.)
  if (R.fear >= W.home / slack && intruder) { out.later = 1; out.stop = `${The(g, intruder, true)} stands on my own land. Help me drive it out, and ask me again.`; }
  else if (held >= W.held / slack && intruder) { out.later = 1; out.stop = `${The(g, intruder, true)} holds nearly all of my army on my own front. Take some of that weight off me, and ask me again.`; }
  else if (k < W.hopeless * slack && mind.near < 1) { out.stop = `${names(g, foes, true)} ${foes.length > 1 ? 'are' : 'is'} too strong for me: ${counted(k)}.`; return; }
  const ch = Math.max(0, Math.min(1, (k - W.from) / (W.sure - W.from))), take = ground.slice(0, 3).reduce((s, p, i) => s + p.v * W.more ** i, 0), top = ground[0]?.r;
  if (top) out.gets.push({ t: `${at(g, top.id).replace(/^./, (c) => c.toUpperCase())}${ground.length > 1 ? ' and the land beside it' : ''} for itself`, v: take * W.prize * ch, say: top.owner === nat ? `${at(g, top.id).replace(/^./, (c) => c.toUpperCase())} is ours, and I want it back.` : `I have wanted ${at(g, top.id)} for a long time.` });
  const beside = Math.min(1, foes.reduce((s, e) => s + readOn(g, nat, e).here, 0) / Math.max(1, army));
  if (beside > 0.1) out.gets.push({ t: `Rids it of an army on its frontier`, v: beside * W.frontier * ch, say: `His army stands on my frontier. Better now than in a month he picks.` });
  if (mind.near > 0.2) out.gets.push({ t: mind.near >= 1 ? 'Its own staff is ready for this war' : `Its staff waits for ${The(g, mind.waits!)} to break`, v: W.plan + W.ripe * mind.near ** 2, say: mind.near >= 1 ? mind.waits ? `${The(g, mind.waits, true)} is breaking, and I want my share.` : 'My army is coming up for it already.' : `My staff thinks ${The(g, mind.waits!)} will break soon.` });
  else if (opsOf(g, nat).some((o) => (o.declare ?? []).some((e) => foes.includes(e)) && !g.flags[`st:done:${nat}:${o.id}`]) || foes.some((e) => friendCalls(g, nat, e))) out.gets.push({ t: 'Its staff has thought of this war itself', v: W.plan, say: 'My staff has been thinking of it.' });
  const need = friendNeed(g, g.human!);
  if (need > 0.1) out.gets.push({ t: 'It is next if you fall', v: need * W.next, say: 'If you fall, I am next.' });
  // (The part of its army that would have to go: what it meets there, as its staff counts it, against what it has.)
  const goes = Math.min(1, (1 - held) / Math.max(0.2, k));
  out.gives.push({ t: 'A new war', v: W.blood, say: 'A new war will cost me many men.' });
  out.gives.push({ t: goes >= 0.75 ? 'Nearly all of its army must go' : goes >= 0.4 ? 'Half of its army must go' : 'A part of its army must go', v: W.share * goes, say: goes >= 0.4 ? 'It would take most of the army I have free.' : 'It would take a good part of my army.' });
  if (!line.length) out.gives.push({ t: 'Its people are at peace', v: W.peace, say: 'My people are at peace, and glad of it.' });
  if (held > 0.05 && intruder) out.gives.push({ t: `Two wars at once: it fights ${The(g, intruder)} already`, v: W.second + held * W.busy, say: `I have ${The(g, intruder)} on my hands already.` });
  if (R.fear > 0.05) out.gives.push({ t: 'Fewer troops to guard its own land', v: R.fear * M.cost.fear, say: 'The enemy stands on my own land. I need my men there.' });
  if (k < W.need) out.gives.push({ t: `Thin numbers: ${odds1(k)} to 1`, v: ((W.need - k) / W.need) * W.thin, say: `My staff has counted: ${counted(k)}.` });
}

/** The month a promised war comes: declared before its army moves, on everybody it was promised against, and its staff opens an offensive there. */
export function goesToWar(g: Game, v: Pledge): boolean {
  const foes = warOn(g, v.by, v.enemy!);
  for (const e of foes) declareWar(g, v.by, e);
  const now = foes.filter((e) => atWar(g, v.by, e));
  if (now.length) launch(g, v.by, now, W.push);
  // (Your word follows you, ownroad.ts: it went to war because he asked, and remembers it if he then makes his own peace.)
  if (nameOn(g)) for (const e of now) (nameBook(g).brought ??= {})[`${v.by}:${e}`] = g.turn;
  return now.length > 0;
}
