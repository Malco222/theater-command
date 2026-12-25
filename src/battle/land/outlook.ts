// What an attack on one enemy block would be like, for the player who points at it (release 2, the screen's row
// "odds"): what his blocks would do to the enemy there against what they would take, reckoned from the rules' own numbers
// for one blow (sim.ts blow()), as the blocks stand now. Like a sergeant looking over the hedge: he counts who can shoot
// at the spot, and says whether it is worth going.
//
// Only what the player's staff may know goes in: enemies he has met and that are not hidden. It decides nothing, writes
// nothing and draws no dice, so a battle fought with it asked is the battle fought without it (tests/land-outlook.test.ts).
//
// The reckoning alone runs too high: men who go in are struck on the way, and by blocks that come up. So the way there and
// the enemies on it are counted too, its answer is put against what attacks in played battles did (OUTLOOK.read below), and
// the words are only as strong as those bear out.

import { aspectOf, dist } from '../core/geometry';
import type { Side } from '../core/types';
import { faceOfAspect } from './armour';
import { coverAt, heightAt } from './field';
import { gunsOf, LAND, reachOf } from './rules';
import type { LandBattle } from './sim';
import type { LandUnit } from './units';

/** Words for an attack, the best first. */
export type OutlookWord = 'good' | 'even' | 'costly' | 'dear';
export interface Outlook {
  word: OutlookWord;
  /** What his blocks would lose for each one the enemy loses, about. */
  price: number;
  /** The enemy's other blocks that could fire on them there (his guns far behind not counted). */
  near: number;
  /** The enemy's blocks that stand between his nearest one and the one he points at. */
  ahead: number;
}

export const OUTLOOK = {
  /** Where an attacker stands and fights, as a share of his reach (sim.ts closeTo). */
  stand: 0.6,
  /**
   * From the reckoning to what came of it: the log of (what his blocks did over what they took, the way there counted) is
   * about base + ratio x log(did / took), held within 'most' either way and fading over 'fade' metres of way, + many x
   * log(how many of his blocks go) + far x the way in metres / 1,000 ('farthest' at the most) + ahead x the enemies between
   * (three at the most). The farther he sends them, the less the count of who stands where now is worth, and the more they
   * are struck on the way: a battery behind its own front looks an easy prey and is not. Fitted on 1,626 attacks of up to
   * three blocks at any distance in staff-run battles on the practice grounds, from the order to a minute after they met.
   */
  read: { base: 0.5, ratio: 1.26, fade: 500, many: -0.45, far: -0.73, farthest: 1200, ahead: -0.21, most: 2.5 },
  /**
   * The least of that log for each word ('dear' below the last). In 1,538 attacks it had not been fitted on, on the
   * practice grounds and in the set battles by the rules the game has on, his blocks came out ahead in 8 of 10 'good'
   * ones, 5 of 10 'even', 2 of 10 'costly' and 1 of 13 'dear', and paid 0.6, 1.1, 1.9 and 2.8 for each one the enemy lost.
   */
  words: { good: 0.36, even: -0.14, costly: -0.74 },
  /**
   * No more of his blocks than this for a word: four or more sent at one enemy are a battle of their own, and what comes
   * of it no longer hangs on whom they were sent at (rank correlation 0.58, 0.55 and 0.47 for one, two and three blocks,
   * 0.32 for four, 0.2 and less beyond: 600 attacks).
   */
  upTo: 3,
};

const live = (u: LandUnit): boolean => u.state === 'steady' || u.state === 'wavering';
const spread = (a: LandUnit, b: LandUnit): number => (Math.max(a.w, a.d) + Math.max(b.w, b.d)) / 4;

/** One block's blow on another a second, were they to stand at those places: blow()'s own terms, without its dice or its moment. */
function strike(b: LandBattle, u: LandUnit, t: LandUnit, uAt: [number, number], tAt: [number, number], aspect: 'front' | 'flank' | 'rear'): number {
  const gap = Math.max(0, dist(uAt[0], uAt[1], tAt[0], tAt[1]) - spread(u, t));
  let p = u.power0 * (0.35 + 0.65 * (u.str / u.str0)) * LAND.rate * LAND.aspect[aspect][0];
  if (u.state === 'wavering') p *= LAND.wavering;
  if (u.kind === 'art') { const G = gunsOf(u); p *= gap < G.closeAt ? G.close : G.punch; }
  if (u.kind === 'arm' && LAND.tanksClose.ground.includes(coverAt(b.field, uAt[0], uAt[1]))) p *= LAND.tanksClose.punch;
  const rise = b.sight ? b.lines().heightAt(uAt[0], uAt[1]) - b.lines().heightAt(tAt[0], tAt[1]) : heightAt(b.field, uAt[0], uAt[1]) - heightAt(b.field, tAt[0], tAt[1]);
  if (rise > LAND.height.over) p *= LAND.height.up; else if (rise < -LAND.height.over) p *= LAND.height.down;
  let take = b.groundTake(t, tAt);
  if (t.side === 'def' && dist(tAt[0], tAt[1], t.home[0], t.home[1]) < LAND.hold.within) take *= b.holdTake(u, t);
  if (t.kind === 'arm') {
    if (b.measured && (u.kind === 'arm' || u.team === 'atg')) take *= b.armourAt(u, t, faceOfAspect(aspect), gap) ?? 1;
    if (b.pierce) take *= b.pierceShare(u, t, gap, uAt, tAt);
  }
  return p * take;
}

/** What his blocks would do to that enemy, and take from all who could fire on them there (power a second), and how many those are. */
export function reckon(b: LandBattle, us: readonly LandUnit[], t: LandUnit): { did: number; took: number; near: number } {
  const at = us.map((u): [number, number] => {
    const far = Math.max(1, dist(u.x, u.y, t.x, t.y)), to = Math.min(far, reachOf(u) * OUTLOOK.stand + spread(u, t));
    return [t.x + ((u.x - t.x) / far) * to, t.y + ((u.y - t.y) / far) * to];
  });
  let did = 0, took = 0, near = 0;
  us.forEach((u, i) => { did += strike(b, u, t, at[i], [t.x, t.y], aspectOf(t.face, t.x, t.y, at[i][0], at[i][1])); });
  for (const e of b.units) {
    if (e.side !== t.side || !live(e) || e.hid || !b.known(e)) continue;
    let k = -1, least = Infinity;
    us.forEach((u, i) => { const g = Math.max(0, dist(e.x, e.y, at[i][0], at[i][1]) - spread(e, u)); if (g < least) { least = g; k = i; } });
    if (k < 0 || least > reachOf(e)) continue;
    if (e !== t && (e.kind !== 'art' || e.team)) near++;
    // (one in a fight with somebody else's blocks stays in it)
    if (e !== t && e.engaged !== undefined && !us.some((u) => u.id === e.engaged)) continue;
    took += strike(b, e, us[k], [e.x, e.y], at[k], 'front');
  }
  return { did, took, near };
}

/** The enemy's blocks he knows of that a block going from u at t would run into on its straight way there. */
function between(b: LandBattle, u: LandUnit, t: LandUnit): number {
  const way = Math.max(1, dist(u.x, u.y, t.x, t.y)), dx = (t.x - u.x) / way, dy = (t.y - u.y) / way;
  return b.units.filter((e) => {
    if (e === t || e.side !== t.side || !live(e) || e.hid || !b.known(e)) return false;
    const along = (e.x - u.x) * dx + (e.y - u.y) * dy, off = Math.abs((e.x - u.x) * dy - (e.y - u.y) * dx);
    return along > 0 && dist(e.x, e.y, u.x, u.y) < way - 60 && off < (e.w + u.w) / 2;
  }).length;
}

/**
 * What sending those of his blocks at that enemy would be like; null where nothing honest can be said: before the clock
 * runs, once the battle is over, an enemy not met, hidden, running or gone, or none of his that would go in (guns and
 * support teams fire from where they are; forts stay) or more than OUTLOOK.upTo.
 */
export function outlook(b: LandBattle, ids: readonly number[], target: number, me: Side): Outlook | null {
  if (b.t <= 0 || b.over) return null;
  const t = b.unit(target);
  // (a battery known only by the circle its fire has drawn: where it stands is not his to know)
  if (!t || t.side === me || !live(t) || t.hid || !b.known(t) || b.ring(t)) return null;
  const us = ids.map((id) => b.unit(id)).filter((u): u is LandUnit => !!u && u.side === me && live(u) && u.kind !== 'art' && u.kind !== 'fort');
  if (!us.length || us.length > OUTLOOK.upTo) return null;
  const r = reckon(b, us, t), R = OUTLOOK.read, W = OUTLOOK.words;
  const lead = us.reduce((n, u) => (dist(u.x, u.y, t.x, t.y) < dist(n.x, n.y, t.x, t.y) ? u : n));
  const way = dist(lead.x, lead.y, t.x, t.y), ahead = between(b, lead, t);
  const raw = Math.max(-R.most, Math.min(R.most, Math.log(Math.max(1e-6, r.did) / Math.max(1e-6, r.took))));
  const log = R.base + R.ratio * raw * Math.exp(-way / R.fade) + R.many * Math.log(us.length) + (R.far * Math.min(way, R.farthest)) / 1000 + R.ahead * Math.min(ahead, 3);
  const word: OutlookWord = log >= W.good ? 'good' : log >= W.even ? 'even' : log >= W.costly ? 'costly' : 'dear';
  return { word, price: Math.round(Math.exp(-log) * 10) / 10, near: r.near, ahead };
}
