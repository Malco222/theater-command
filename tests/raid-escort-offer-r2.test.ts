// His fighters offered on a raid's card (release 2, the Battle rules card's row flySendEscort; Brian, 24 December 2026
// 12:37Z: "making sure the gameplay during the battles is easy and fun"). The staff's proposal sends the bombers of the
// nearest airfield and never a fighter group, unless one stands ordered to stick with them, so the raid a player flies
// without looking further is lost nearly always. The card now carries what every fighter group that can still go would
// change, in its own two forecasts, and the one press that adds them all. The 3D card draws it with the row on.
import { beforeAll, describe, expect, it } from 'vitest';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Offer { label: string; head: string; words: string; tip: string; act: string }
interface Card { success: number; bombers: number; bomberLoss: number; fighters: number; escort: Offer | null; seats: { id: number; name: string; kind: string; why: string; picked: boolean }[]; fly: { act: string; ok: boolean } }
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Record<string, unknown>).TC as any;
const cardOf = (kind: string, target: number, ids: number[]): Card => TC.page(`plan:${kind}:${target}:${ids.join('.')}`).card;
const pressed = (act: string): Card => { const [, , kind, target, ids] = act.split(':'); return cardOf(kind, Number(target), ids.split('.').map(Number)); };

describe('fighters offered on the raid\'s card', () => {
  let g: Game;
  let target = -1, staff: number[] = [], alone: Card;
  beforeAll(() => {
    TC.start({ view: 'grand', human: 'FRA', from: 5, seed: 1 });
    g = loadGame(TC.save().text)!;
    for (const t of raidTargets(g, 'bomb', 'FRA')) {
      const p = planRaid(g, 'bomb', t.id, undefined, 'FRA');
      if (p.why || p.bombers < 1 || !p.seats.some((x) => x.kind === 'ftr' && !x.why && !x.picked)) continue;
      target = t.id; staff = p.picked; break;
    }
    alone = cardOf('bomb', target, staff);
  });

  it('says what the staff\'s proposal leaves at home, with the card\'s own figures both ways', () => {
    expect(target).toBeGreaterThanOrEqual(0);
    expect(alone.fighters).toBe(0);
    const o = alone.escort!;
    expect(o.label).toBe('SEND FIGHTERS TOO');
    expect(o.head).toBe('Your bombers fly without fighters.');
    const then = pressed(o.act);
    const pc = (n: number): string => `${Math.round(n * 100)}%`;
    expect(o.words).toBe(`With your ${then.fighters} fighters in reach the chance goes from ${pc(alone.success)} to ${pc(then.success)}, and about ${then.bomberLoss} bombers are lost, not ${alone.bomberLoss}.`);
    expect(then.success).toBeGreaterThan(alone.success);
    expect(then.bomberLoss).toBeLessThan(alone.bomberLoss);
    expect(o.tip).toMatch(/with the bombers and (leaves its patrol|leave their patrols) at home for the rest of the month\.$/);
  });

  it('one press adds every fighter group that can go, keeps the bombers, and the offer is gone', () => {
    const then = pressed(alone.escort!.act);
    expect(then.seats.filter((x) => x.picked).map((x) => x.id)).toEqual(expect.arrayContaining(staff));
    expect(then.seats.filter((x) => x.kind === 'ftr' && !x.why && !x.picked)).toEqual([]);
    expect(then.bombers).toBe(alone.bombers);
    expect(then.escort).toBeNull();
    expect(then.fly.ok).toBe(true);
  });

  it('a raid with some of them already picked is offered the rest, in other words', () => {
    const ftr = alone.seats.filter((x) => x.kind === 'ftr' && !x.why).map((x) => x.id);
    for (const id of ftr) {
      const some = cardOf('bomb', target, [...staff, id]);
      if (ftr.length === 1) expect(some.escort).toBeNull();
      else if (some.escort) { expect(some.escort.label).toBe('SEND MORE FIGHTERS'); expect(some.escort.head).toMatch(/^[\d,]+ more fighters could go with your bombers\.$/); }
    }
  });

  it('is never made by night, for a scout, or for a fight for the sky, and changes nothing by being made', () => {
    const before = TC.save().text;
    for (const kind of ['night', 'recon', 'superiority']) {
      const t = raidTargets(g, kind as 'night', 'FRA')[0];
      if (t) expect(cardOf(kind, t.id, planRaid(g, kind as 'night', t.id, undefined, 'FRA').picked)?.escort ?? null, kind).toBeNull();
    }
    cardOf('bomb', target, staff);
    expect(TC.save().text).toBe(before);
  });
});
