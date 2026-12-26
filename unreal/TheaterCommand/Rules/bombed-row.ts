// The chief's row for a town of his that enemy bombers come back to (release 2). The second night of whole campaigns, 26
// December 2026, find 12: raids on his capital had no row. Germany of July 1944 lost 21% of Vienna, 18% of Berlin and 22%
// of Upper Austria to nine raids in three months, and the list spoke of repairs alone, never of the guns that would have
// stopped a part of the bombs. The row names the town that lost most, by whom, and what one more battery would stop; it
// stands only where he can order the guns today, and while a battery is being built anywhere it waits.
import { flakGuns, gunsAt, gunsStop } from '../../../src/campaign/air';
import { placeName, theName } from '../../../src/campaign/game';
import { inWords } from '../../../src/campaign/rifles';
import { townName } from '../../../src/campaign/towns';
import { arsenalOffers, humanUp } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { cap, listed, money } from './page-words';

/** Raids that did harm, in how many months, and what they broke together (in hundredths of the town), before the row speaks. */
export const BOMBED = { raids: 3, months: 3, broken: 10 };

export interface Bombed { region: number; raids: number; broken: number; now: number; by: string[] }
/** His towns that enemy raids came back to in the last months, the one that lost most first. Reads his own reports only. */
export function bombedTowns(s: Game): Bombed[] {
  const me = s.human, of = new Map<number, Bombed>();
  for (const a of me ? s.airReports : []) {
    if (a.defNat !== me || !a.city || a.city.added <= 0 || a.turn < s.turn - BOMBED.months || s.regions[a.city.region]?.ctrl !== me) continue;
    const t = of.get(a.city.region) ?? { region: a.city.region, raids: 0, broken: 0, now: 0, by: [] };
    t.raids++; t.broken += a.city.added; t.now = a.city.now; if (!t.by.includes(a.attNat)) t.by.push(a.attNat);
    of.set(t.region, t);
  }
  return [...of.values()].filter((t) => t.raids >= BOMBED.raids && t.broken >= BOMBED.broken).sort((a, b) => b.broken - a.broken || a.region - b.region);
}

export interface BombedRow { k: string; t: string; tip: string; cls: string; n: number; said: string }
/** The row itself; null where no town is raided so, a battery is on order already, or no guns can be had today. */
export function bombedRow(s: Game): BombedRow | null {
  const me = s.human ? s.nations[s.human] : undefined;
  if (!me?.alive || !humanUp(s) || me.queue.some((b) => b.what === 'work' && b.item === 'aa')) return null;
  const hit = bombedTowns(s);
  for (const t of hit) {
    const guns = arsenalOffers(s, t.region).find((x) => x.key === 'work:aa' && x.at === t.region);
    if (!guns || guns.why) continue;
    const r = s.regions[t.region], town = placeName(townName(r)), level = gunsAt(s, t.region), named = `BOMBERS KEEP HITTING ${town.toUpperCase()}`;
    const others = hit.filter((x) => x !== t).slice(0, 2).map((x) => placeName(townName(s.regions[x.region])));
    return {
      k: `goto:${t.region}`, t: named.length <= 34 ? named : 'BOMBERS KEEP HITTING A TOWN', cls: 'bombed', n: Math.round(t.broken), said: `bombers keep hitting ${town}`,
      tip: `${cap(inWords(t.raids))} raids by ${listed(t.by.map((n) => theName(s.nations[n])))} have put ${Math.round(t.broken)}% of ${town} in ruins in ${inWords(BOMBED.months)} months. `
        + `${level > 0 ? `The ${flakGuns(level).all} guns built round it stop about ${Math.round(gunsStop(level) * 100)}% of a raid's bombs; with one battery more it would be ${Math.round(gunsStop(level + 1) * 100)}%` : `No guns but its own light ones stand there; a battery round it would stop about ${Math.round(gunsStop(1) * 100)}% of a raid's bombs`}, for ${money(guns.cost)} and in ${guns.months === 1 ? 'a month' : `${inWords(guns.months)} months`}. `
        + `A press shows you ${town}: order anti-aircraft guns there in BUILD.${others.length ? ` ${listed(others)} ${others.length === 1 ? 'is' : 'are'} raided as often.` : ''}`,
    };
  }
  return null;
}
