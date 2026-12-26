// The enemy retools (release 2; Brian, 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general
// with everything December added; piece 5 of five). The numbers and the rules' words are in
// data/campaign/staffretools.json.
//
// Two of the player's orders that no computer staff gave, by his rules and at his prices:
//   - RETRAIN A CORPS: between campaigns a great power's staff turns a seasoned infantry corps into tanks while its
//     striking arm is thin, as armies did in the quiet months between one campaign and the next. Only while his
//     'Retrain a corps' rule is on, and only a country that has the tank technology.
//   - SURPLUS ARMS: a smaller country that is threatened, at war or with an army at war on its border, buys a great
//     power's older tanks or fighters as he can. Only while his 'Surplus arms' rule is on.
// Like a football manager in the close season: he does not buy a new side; he retrains a good defender as a striker,
// and the small club up the road buys last year's kit from the big one.
//
// The grand campaign only, never for the player's country. The switch is g.flags.staffRetools: the release 2 ship list
// sets it, Options turns it off or on in any month. With it off nothing here is read and every war plays out as before.

import data from '../../data/campaign/staffretools.json';
import type { Corps, Game } from './types';
import { atWar, allied, fights, headline, theName } from './game';
import { majorsOf } from './diplomacy';
import { SIGHT, sightOf } from './intel';
import { quietWith } from './staff';
import { capitalNear } from './staffcards';
import { isTeam } from './teams';
import { asStaffUnder, orderRetrain, retrainOn, retrainTerms, whyNoRetrain } from './unitcards';
import { SURPLUS, asSurplusStaff, onTheWay, orderSurplus, surplusMonths, surplusOn, surplusPrice, surplusSellers, whyNoSurplus, type SurplusKind } from './surplus';
import { airFleetsOf } from './air';
import { stationSite } from './arsenal';
import { turnToDate } from '../core/ticket';

export const STAFF_RETOOLS = data as unknown as {
  retrain: { per: number; quiet: number; far: number; keep: number };
  surplus: { least: number; keep: number };
};

// ---- The switch -------------------------------------------------------------------------------------------

/** 'The enemy retools', as set (any month of a grand campaign). */
export const staffRetoolsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.staffRetools === 1;

/** The Options switch. Off, no staff gives these orders; a corps already retraining finishes, and arms on the way still come. */
export function setStaffRetools(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.staffRetools = 1; else delete g.flags.staffRetools;
  return staffRetoolsOn(g) === on;
}

/**
 * For measuring (tools/general, the tests): told of each corps a staff sends to retrain, and of each order from a great
 * power's old stocks. Null in play.
 */
export const retoolWatch: { tell: ((e: { what: 'retrain' | 'surplus'; nat: string; corps?: Corps; kind?: SurplusKind; seller?: string; paid: number }) => void) | null } = { tell: null };

// ---- Retrain a corps --------------------------------------------------------------------------------------

/** True for a staff between campaigns: at peace, or quiet on land with every enemy it has for the rule's months, and nobody near its capital. */
export function betweenCampaigns(g: Game, nat: string): boolean {
  const n = g.nations[nat];
  if (!n?.alive) return false;
  for (const e of n.atWar) if (g.nations[e]?.alive && quietWith(g, nat, e) < STAFF_RETOOLS.retrain.quiet) return false;
  return !capitalNear(g, nat);
}

/** How many more tank and motorised corps a staff's army wants: one to every 'per' corps on foot, those forming and retraining counted. (The offer to the player asks with a measure of its own: moves-armour.ts.) */
export function strikingArmShort(g: Game, nat: string, per = STAFF_RETOOLS.retrain.per): number {
  let foot = 0, fast = 0;
  for (const c of g.corps) {
    if (c.nat !== nat || c.dead || isTeam(c)) continue;
    const kind = c.retrain?.to ?? c.kind;
    if (kind === 'arm' || kind === 'mot') fast++;
    else if (kind === 'inf' || kind === 'mtn' || kind === 'cav') foot++;
  }
  for (const b of g.nations[nat]?.queue ?? []) if (b.what === 'corps' && (b.kind === 'arm' || b.kind === 'mot')) fast++;
  return Math.max(0, Math.ceil(foot / per) - fast);
}

/** True where ground an enemy of this country holds lies within so many provinces of this one. */
export function enemyWithin(g: Game, nat: string, from: number, steps: number): boolean {
  const seen = new Set<number>([from]);
  let ring = [from];
  for (let d = 0; d < steps; d++) {
    const next: number[] = [];
    for (const id of ring) for (const j of g.regions[id].nb) {
      if (seen.has(j)) continue;
      seen.add(j);
      const o = g.regions[j].ctrl;
      if (o && o !== nat && atWar(g, nat, o)) return true;
      next.push(j);
    }
    ring = next;
  }
  return false;
}

/**
 * The infantry corps a staff would send to retrain as tanks this month, or null: a great power's, between campaigns,
 * its striking arm thin, nothing of its retraining already; the most seasoned corps the player's own rule allows
 * that the staff is not holding in its place, well behind any front, that it can pay for and keep its reserve.
 */
export function retrainPick(g: Game, nat: string): Corps | null {
  const R = STAFF_RETOOLS.retrain, n = g.nations[nat];
  if (!staffRetoolsOn(g) || !retrainOn(g) || nat === g.human || !n?.alive || !majorsOf(g).includes(nat)) return null;
  if (g.corps.some((c) => c.nat === nat && !c.dead && c.retrain)) return null;
  if (strikingArmShort(g, nat) < 1 || !betweenCampaigns(g, nat)) return null;
  const can = asStaffUnder(g, nat, true, () => g.corps.filter((c) => {
    // (Not a corps the staff holds in its place, the capital's guard above all: that one is not idle.)
    if (c.nat !== nat || c.dead || c.kind !== 'inf' || c.hold || whyNoRetrain(g, c, 'arm') !== null) return false;
    const t = retrainTerms(g, c, 'arm');
    return !!t && n.pp - t.price >= R.keep - 1e-9 && !enemyWithin(g, nat, c.reg, R.far);
  })) ?? [];
  return can.sort((a, b) => b.xp - a.xp || a.divs - b.divs || a.id - b.id)[0] ?? null;
}

/**
 * A staff's month opens (ai.ts runAI, before anyone moves): between campaigns it sends one infantry corps to retrain as
 * tanks, by the player's rule and at his price. Returns the corps, or null. Nothing with the switch off, with his
 * 'Retrain a corps' rule off, or for the player's country.
 */
export function staffRetrains(g: Game, nat: string): Corps | null {
  const c = retrainPick(g, nat);
  if (!c) return null;
  const before = g.nations[nat].pp;
  const why = asStaffUnder(g, nat, true, () => orderRetrain(g, c.id, 'arm'));
  if (why !== null || !c.retrain) return null;
  retoolWatch.tell?.({ what: 'retrain', nat, corps: c, paid: before - g.nations[nat].pp });
  return c;
}

// ---- Surplus arms -----------------------------------------------------------------------------------------

/**
 * Why a smaller country feels threatened, as its own staff sees it: 'war' where it is at war with a country that
 * stands; else the country at war, not its ally, with the most fighting corps in the field in sight next to ground it
 * holds, where they are 'least' or more; else null.
 */
export function threatTo(g: Game, nat: string): { why: 'war' } | { why: 'border'; by: string; corps: number } | null {
  const n = g.nations[nat];
  if (!n?.alive) return null;
  if (n.atWar.some((e) => g.nations[e]?.alive)) return { why: 'war' };
  const sight = sightOf(g, nat);
  const seen = new Set<number>(), by = new Map<string, number>();
  for (const r of g.regions) {
    if (r.ctrl !== nat) continue;
    for (const j of r.nb) {
      if (seen.has(j) || sight[j] === SIGHT.none) continue;
      seen.add(j);
      for (const u of g.regions[j].units) {
        if (u.dead || u.town !== undefined || !fights(u) || u.nat === nat || allied(g, u.nat, nat) || !g.nations[u.nat]?.atWar.length) continue;
        by.set(u.nat, (by.get(u.nat) ?? 0) + 1);
      }
    }
  }
  let worst: { why: 'border'; by: string; corps: number } | null = null;
  for (const [k, v] of [...by].sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1))) if (v >= STAFF_RETOOLS.surplus.least && (!worst || v > worst.corps)) worst = { why: 'border', by: k, corps: v };
  return worst;
}

/**
 * What a threatened smaller country would buy from a great power's old stocks this month, and from whom, or null: a
 * corps' worth of older tanks while it has no tank corps, else a wing of older fighters while it has an airfield and
 * no fighters; from the first seller the player's rule gives that is not the player; with its reserve kept.
 */
export function surplusPick(g: Game, nat: string): { seller: string; kind: SurplusKind; why: NonNullable<ReturnType<typeof threatTo>> } | null {
  const n = g.nations[nat];
  if (!staffRetoolsOn(g) || !surplusOn(g) || nat === g.human || !n?.alive || majorsOf(g).includes(nat)) return null;
  // (What it lacks and can pay for first: the look across its borders is the dear part, and most months it is not needed.)
  const wants: SurplusKind[] = [];
  if (!g.corps.some((c) => c.nat === nat && !c.dead && c.kind === 'arm') && !n.queue.some((b) => b.what === 'corps' && b.kind === 'arm')) wants.push('arm');
  if (stationSite(g, nat) >= 0 && !airFleetsOf(g, nat).some((f) => f.ftr > 0) && !n.queue.some((b) => b.what === 'air' && b.item === 'ftr')) wants.push('ftr');
  const can = wants.filter((kind) => !onTheWay(g, nat, kind) && n.pp - surplusPrice(g, nat, kind) >= STAFF_RETOOLS.surplus.keep - 1e-9);
  if (!can.length) return null;
  const sellers = surplusSellers(g, nat).filter((x) => x !== g.human);
  if (!sellers.length) return null;
  const why = threatTo(g, nat);
  if (!why) return null;
  return asSurplusStaff(g, nat, () => {
    for (const kind of can) {
      const seller = sellers.find((s) => whyNoSurplus(g, nat, s, kind) === null);
      if (seller) return { seller, kind, why };
    }
    return null;
  });
}

/**
 * A staff's month, before its ordinary orders (ai.ts runAI): a threatened smaller country buys from a great power's old
 * stocks, by the player's rule and at his price. The player hears of it where the buyer is at war with him, or where
 * it is his own army on its border that made it buy. Returns what was bought, or null. Nothing with the switch off,
 * with his 'Surplus arms' rule off, or for the player's country.
 */
export function staffSurplus(g: Game, nat: string): { seller: string; kind: SurplusKind } | null {
  const pick = surplusPick(g, nat);
  if (!pick) return null;
  const n = g.nations[nat], before = n.pp;
  const why = asSurplusStaff(g, nat, () => orderSurplus(g, nat, pick.seller, pick.kind));
  if (why !== null) return null;
  retoolWatch.tell?.({ what: 'surplus', nat, kind: pick.kind, seller: pick.seller, paid: before - n.pp });
  const me = g.human;
  if (me && g.nations[me]?.alive && (atWar(g, nat, me) || (pick.why.why === 'border' && pick.why.by === me))) {
    const what = pick.kind === 'arm' ? "a corps' worth of older tanks" : 'a wing of older fighters';
    const due = turnToDate(g.turn + surplusMonths(g, pick.kind)).label;
    const cause = atWar(g, nat, me) ? 'It is arming against you with what it can get.' : 'Your army on its border did not go unnoticed.';
    headline(g, 'info', `${theName(n, true)} has bought ${what} from the old stocks of ${theName(g.nations[pick.seller])}, to arrive in ${due}. ${cause}`, me, n.capital >= 0 ? n.capital : undefined);
  }
  return { seller: pick.seller, kind: pick.kind };
}

// ---- Words ------------------------------------------------------------------------------------------------

/** The rule in a line or two, for the bridge's note; says which of the player's own rules it waits on. */
export function retoolsHelp(g: Game): string {
  const waits = [retrainOn(g) ? '' : 'Retrain a corps', surplusOn(g) ? '' : 'Surplus arms'].filter(Boolean);
  return waits.length ? ` Each part works only while your own rule is switched on too: ${waits.join(' and ')} ${waits.length === 1 ? 'is' : 'are'} off now.` : '';
}
