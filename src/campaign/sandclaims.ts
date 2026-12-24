// The claims of a war where nothing is scripted (release 2, 24 December 2026, part of noscript.ts).
//
// Each country has one claim at a time: a province along a border of its own, of a country it is a match for. It is dealt
// from the war's seed and the map as it stands that month, first on the opening day. When the war over it has ended, when
// somebody else has taken the ground, or when a year of peace has passed and its moment never came, the country looks round
// and finds another. So the world does not fall quiet once the first claims are settled, and whom a country turns on
// follows from who holds the ground beside it now. claims.ts presses them by its own rules. No more than 'each' countries
// hold a claim on the same country at one time, and which neighbours get along is the campaign's own: in 'calm' of all
// campaigns two countries press no claim on each other from the first day to the last.
//
// Every number is in data/campaign/sandbox.json, 'claims'. No dice of the war are drawn.

import { moment } from './claims';
import { majorsOf } from './diplomacy';
import { allied, atWar } from './game';
import { SANDBOX, claimKeys, dealtClaim, mapStrength, matches, scriptDraw, type DealtClaim } from './noscript';
import { pinQuarrel } from './sandgoals';
import type { Game, Region } from './types';

const up = (g: Game, nat: string): boolean => { const n = g.nations[nat]; return !!n?.alive && !n.dormant; };

/**
 * Two countries that get along in this campaign: neither presses a claim on the other, whatever comes. The draw is the
 * campaign's, not the month's, so the same pairs do not quarrel in every campaign (the playtester's six wars of 24
 * December 2026: 42 claims in 100 were pressed by a pair seen in three or more of the six, Yemen on Saudi Arabia in all).
 */
export const getAlong = (g: Game, a: string, b: string): boolean => scriptDraw(g, 'terms', ...[a, b].sort()) < SANDBOX.claims.calm;

/** The countries whose ground lies along a country's own, as the map stands: their provinces on the line, and how much of a home border it is. */
function besides(g: Game, nat: string): Map<string, { line: Region[]; home: boolean }> {
  const out = new Map<string, { line: Region[]; home: boolean }>();
  for (const r of g.regions) {
    if (r.owner !== nat || r.ctrl !== nat) continue;
    for (const j of r.nb) {
      const q = g.regions[j], on = q.owner;
      if (on === nat || q.ctrl !== on || !up(g, on)) continue;
      const row = out.get(on) ?? out.set(on, { line: [], home: false }).get(on)!;
      if (!row.line.includes(q)) row.line.push(q);
      if (!r.overseas) row.home = true;
    }
  }
  return out;
}

/**
 * Deals a country its next claim, or none where nobody it is a match for lies beside it. The nearer the other is to its
 * own strength the likelier it is chosen, and a border at home counts for more than one between colonies: a great power
 * looks to its rivals, and a small country to another small one.
 */
export function dealClaim(g: Game, nat: string, nth: number, wakes: number): boolean {
  const k = claimKeys(nat), own = mapStrength(g, nat), rows: [string, Region[], number][] = [];
  // (No more than 'each' countries want something of the same country at one time. The playtester's six wars of 24 December
  // 2026: 51 of 366 first claims were on Britain, whose colonies lie beside the most countries, and she was everybody's mark.)
  const ids = Object.keys(g.nations), wanted = new Map<string, number>();
  for (const x of ids) { const i = g.flags[claimKeys(x).on]; if (x !== nat && i && up(g, x)) wanted.set(ids[i - 1], (wanted.get(ids[i - 1]) ?? 0) + 1); }
  for (const [on, b] of [...besides(g, nat)].sort((x, y) => (x[0] < y[0] ? -1 : 1))) {
    if (allied(g, nat, on) || getAlong(g, nat, on) || !matches(g, nat, on) || (wanted.get(on) ?? 0) >= SANDBOX.claims.each) continue;
    const his = mapStrength(g, on);
    // (A capital is claimed only where it is all that lies along the border.)
    const open = b.line.filter((x) => !x.cap);
    rows.push([on, (open.length ? open : b.line).sort((x, y) => x.id - y.id), (Math.min(own, his) / Math.max(own, his, 1)) * (b.home ? SANDBOX.claims.home : 1)]);
  }
  g.flags[k.nth] = nth;
  g.flags[k.wakes] = wakes;
  // (Now and then a country wants nothing of anybody, and looks round again a year or so later.)
  if (scriptDraw(g, 'content', nat, nth) < SANDBOX.claims.content) rows.length = 0;
  let left = scriptDraw(g, 'claim', nat, nth) * rows.reduce((t, r) => t + r[2], 0);
  const row = rows.find((r) => (left -= r[2]) < 0);
  if (!row) { delete g.flags[k.at]; delete g.flags[k.on]; return false; }
  g.flags[k.at] = row[1][Math.floor(scriptDraw(g, 'ground', nat, nth) * row[1].length)].id;
  g.flags[k.on] = Object.keys(g.nations).indexOf(row[0]) + 1;
  return true;
}

/** The first claim of every living country, each waking in a month of its own. */
export function dealClaims(g: Game): void {
  const C = SANDBOX.claims;
  // (In an order of the seed's own: who is dealt first finds a country's 'each' places free, and that is not the alphabet's to say.)
  const turn = new Map(Object.keys(g.nations).map((nat) => [nat, scriptDraw(g, 'turn', nat)]));
  for (const nat of Object.keys(g.nations).sort((x, y) => turn.get(x)! - turn.get(y)! || (x < y ? -1 : 1))) if (up(g, nat)) dealClaim(g, nat, 0, g.turn + C.first + Math.floor(scriptDraw(g, 'wakes', nat, 0) * C.wait));
}

/**
 * A neighbour for the player's own country (sandbox.json claims.player). In 'share' of all campaigns, by the seed, one
 * country beside him that is a match for him, and no more than 1/'even' times his strength, holds its first claim on his
 * ground and wakes between the months 'from' and 'to'. No great power is sent to a country that is not one: by the
 * level deal America's army is no more than twice Canada's on the first day, and Canada was gone in eight months all
 * the same. Chosen first among those whose moment would have come as the armies stand on the first day, a frontier thinly
 * held, and among them one that was dealt a claim on him already before one whose claim has to be turned his way. No
 * capital is asked for (Poland's claim on Lithuania's one province was the whole country, gone in its first month). He is
 * warned before it marches, and what it weighs is the troops he keeps on that border (claims.ts). With 'share' 0 nothing
 * is done here and who looks his way is left to the claims as they fell. Nothing for a player the first day deals a war.
 * (The playtester's 57 first years in small countries' seats, 24 December 2026: 48 at peace all year.)
 */
export function claimOnPlayer(g: Game, me: string): void {
  const P = SANDBOX.claims.player, ids = Object.keys(g.nations);
  if (!(P.share > 0) || !up(g, me) || g.nations[me].atWar.length || scriptDraw(g, 'onplayer') >= P.share) return;
  const wakes = g.turn + P.from - 1 + Math.floor(scriptDraw(g, 'onplayer', 'wakes') * (P.to - P.from + 1));
  const own = mapStrength(g, me), rows: { claim: DealtClaim; held: boolean; weight: number }[] = [], great = majorsOf(g);
  for (const x of ids.slice().sort()) {
    if (x === me || !up(g, x) || mapStrength(g, x) * P.even > own || (great.includes(x) && !great.includes(me))) continue;
    const c = dealtClaim(g, x);
    if (c?.on === me) { if (!g.byName[c.name]?.cap) rows.push({ claim: c, held: true, weight: 1 }); continue; }
    if (g.nations[x].atWar.length || allied(g, x, me) || !matches(g, x, me)) continue;
    const b = besides(g, x).get(me);
    if (!b) continue;
    const his = mapStrength(g, x), line = b.line.filter((r) => !r.cap).sort((p, q) => p.id - q.id);
    if (!line.length) continue;
    const at = line[Math.floor(scriptDraw(g, 'onplayer', 'ground', x) * line.length)];
    rows.push({ claim: { id: `ns-${x}-${me}-${g.flags[claimKeys(x).nth] ?? 0}`, nat: x, on: me, ground: [at.name], name: at.name, why: '', wakes }, held: false, weight: (Math.min(own, his) / Math.max(own, his, 1)) * (b.home ? SANDBOX.claims.home : 1) });
  }
  const today = (c: DealtClaim): DealtClaim => ({ ...c, wakes: 0 });
  const ready = rows.filter((r) => moment(g, today(r.claim)) !== null), pool = ready.length ? ready : rows;
  const held = pool.filter((r) => r.held).sort((x, y) => x.claim.wakes - y.claim.wakes || (x.claim.nat < y.claim.nat ? -1 : 1))[0];
  if (held) { g.flags[claimKeys(held.claim.nat).wakes] = Math.min(held.claim.wakes, wakes); return; }
  let left = scriptDraw(g, 'onplayer', 'who') * pool.reduce((t, r) => t + r.weight, 0);
  const row = pool.find((r) => (left -= r.weight) < 0);
  if (!row) return;
  const k = claimKeys(row.claim.nat);
  g.flags[k.at] = g.byName[row.claim.name].id;
  g.flags[k.on] = ids.indexOf(me) + 1;
  g.flags[k.nth] = g.flags[k.nth] ?? 0;
  g.flags[k.wakes] = wakes;
}

/** The month's reading of every claim: one that is settled or has come to nothing is put away, and its country finds another. */
export function renewClaims(g: Game): void {
  const C = SANDBOX.claims;
  if (g.human) pinQuarrel(g, g.human);
  for (const nat of Object.keys(g.nations).sort()) {
    const n = g.nations[nat], k = claimKeys(nat), nth = g.flags[k.nth];
    // (The player's country has the ground its goals name, and nobody presses a claim for it.)
    if (!up(g, nat) || n.atWar.length || (nat === g.human && nth !== undefined)) continue;
    const c = dealtClaim(g, nat);
    if (c) {
      const r = g.regions[g.flags[k.at]], went = g.flags[`amb:go:${c.id}`];
      const over = !!went || r.owner !== c.on || r.ctrl !== c.on || !up(g, c.on) || allied(g, nat, c.on) || atWar(g, nat, c.on);
      if (!over && (g.flags[`amb:${c.id}`] || g.turn - c.wakes < C.stale)) continue;
      for (const x of ['', 'last:', 'go:', 'done:', 'held:']) delete g.flags[`amb:${x}${c.id}`];
      dealClaim(g, nat, (nth ?? 0) + 1, g.turn + (over ? C.rest + Math.floor(scriptDraw(g, 'wakes', nat, (nth ?? 0) + 1) * C.wait) : 0));
    } else if (nth === undefined || g.turn - g.flags[k.wakes] >= C.stale) dealClaim(g, nat, (nth ?? -1) + 1, g.turn + (nth === undefined ? C.first + Math.floor(scriptDraw(g, 'wakes', nat, 0) * C.wait) : 0));
  }
}
