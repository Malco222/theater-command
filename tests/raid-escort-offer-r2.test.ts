// His fighters offered on a raid's card (release 2, the Battle rules card's row flySendEscort; Brian, 24 December 2026
// 12:37Z: "making sure the gameplay during the battles is easy and fun"). The staff's proposal sends the bombers of the
// nearest airfield and never a fighter group, unless one stands ordered to stick with them, so the raid a player flies
// without looking further is lost nearly always. The card now carries what every fighter group that can still go would
// change, in its own two forecasts, and the one press that adds them: as many as help, and no more (the air battle tester,
// 26 December 2026). The 3D card draws it with the row on.
import { beforeAll, describe, expect, it } from 'vitest';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { loadGame, saveGame } from '../src/campaign/save';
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

  it('one press adds the fighter groups that can go, keeps the bombers, and the offer is gone', () => {
    const then = pressed(alone.escort!.act);
    expect(then.seats.filter((x) => x.picked).map((x) => x.id)).toEqual(expect.arrayContaining(staff));
    expect(then.seats.filter((x) => x.kind === 'ftr' && !x.why && !x.picked)).toEqual([]);
    expect(then.bombers).toBe(alone.bombers);
    expect(then.escort).toBeNull();
    expect(then.fly.ok).toBe(true);
  });

  it('sends as many as help and no more: with fighters to spare, the rest keep their patrols', () => {
    // (Sicily, June 1944, in the tester's second round: 23 groups went where the first 3 brought the same chance.)
    const spare = loadGame(saveGame(g))!, ftr = alone.seats.filter((x) => x.kind === 'ftr' && !x.why).map((x) => x.id);
    let id = Math.max(...spare.airFleets.map((f) => f.id));
    for (let k = 0; k < 12; k++) for (const f of spare.airFleets.filter((x) => ftr.includes(x.id))) spare.airFleets.push({ ...f, est: { ...f.est }, id: ++id, name: `${f.name} (${k + 2})` });
    const was = TC.save().text;
    TC.load(saveGame(spare));
    const c = cardOf('bomb', target, staff), o = c.escort!, then = pressed(o.act);
    const can = then.seats.filter((x) => x.kind === 'ftr' && !x.why), stay = can.filter((x) => !x.picked), all = cardOf('bomb', target, [...staff, ...can.map((x) => x.id)]);
    expect(can.length).toBe(ftr.length * 13);
    expect(stay.length).toBeGreaterThan(0);
    expect(Math.round(all.success * 100) - Math.round(then.success * 100)).toBeLessThanOrEqual(2);
    expect(o.words).toContain(`With ${then.fighters.toLocaleString('en-US')} of your fighters the chance goes from `);
    expect(o.tip).toMatch(/^\d+ fighter groups go with the bombers and leave their patrols at home for the rest of the month\. The other (one in reach would add nothing, so it stays|\d+ in reach would add nothing, so they stay)\.$/);
    expect(then.escort).toBeNull();
    TC.load(was);
  });

  it('a raid with some of them already picked is offered the rest, in other words', () => {
    const ftr = alone.seats.filter((x) => x.kind === 'ftr' && !x.why).map((x) => x.id);
    for (const id of ftr) {
      const some = cardOf('bomb', target, [...staff, id]);
      if (ftr.length === 1) expect(some.escort).toBeNull();
      else if (some.escort) { expect(some.escort.label).toBe('SEND MORE FIGHTERS'); expect(some.escort.head).toMatch(/^[\d,]+ more fighters could go with your bombers\.$/); }
    }
  });

  it('is never made by night or for a scout, and changes nothing by being made', () => {
    const before = TC.save().text;
    for (const kind of ['night', 'recon']) {
      const t = raidTargets(g, kind as 'night', 'FRA')[0];
      if (t) expect(cardOf(kind, t.id, planRaid(g, kind as 'night', t.id, undefined, 'FRA').picked)?.escort ?? null, kind).toBeNull();
    }
    cardOf('bomb', target, staff);
    expect(TC.save().text).toBe(before);
  });

  it('a fight for the sky is offered the fighters of the other airfields, in its own words (the air battle tester, 26 December 2026)', () => {
    // Half of the staff's nearest wing stationed at another airfield of theirs: the staff sends the near half alone.
    TC.start({ view: 'grand', human: 'GER', from: 33, seed: 11 });
    const war = loadGame(TC.save().text)!, before = TC.save().text;
    let made = 0;
    for (const t of raidTargets(war, 'superiority', 'GER')) {
      const p = planRaid(war, 'superiority', t.id, undefined, 'GER');
      if (p.why || p.fighters < 40 || !p.meets.length) continue;
      const lead = war.airFleets.find((f) => p.picked.includes(f.id) && f.ftr >= 40)!;
      const to = war.regions[t.id], off = (r: { x: number; y: number }): number => Math.hypot(r.x - to.x, r.y - to.y);
      // (as near the target as their own field, never nearer: the staff goes by the nearest)
      const at = war.regions.filter((r) => r.ctrl === 'GER' && r.id !== lead.base && off(r) >= off(war.regions[lead.base])).sort((x, y) => off(x) - off(y))[0];
      if (!at) continue;
      const g2 = loadGame(before)!, near = g2.airFleets.find((f) => f.id === lead.id)!;
      const far = { ...near, id: Math.max(...g2.airFleets.map((f) => f.id)) + 1, name: `${near.name} (away)`, base: at.id };
      near.ftr = Math.ceil(near.ftr / 4); near.est = { ...near.est, ftr: near.ftr };
      g2.airFleets.push(far);
      TC.load(saveGame(g2));
      const c = cardOf('superiority', t.id, planRaid(loadGame(TC.save().text)!, 'superiority', t.id, undefined, 'GER').picked), o = c.escort;
      if (!o) continue;
      made++;
      expect(o.label).toBe('SEND MORE FIGHTERS');
      expect(o.head).toMatch(/^[\d,]+ more fighters could go with your fighters\.$/);
      expect(o.words).toMatch(/^With them (there are enough to hold this sky|the chance goes from \d+% to \d+%)(, and the chance goes from \d+% to \d+%)?\.$/);
      expect(o.tip).toMatch(/with the others and (leaves its patrol|leave their patrols) at home for the rest of the month\.$/);
      const then = pressed(o.act);
      expect(then.fighters).toBeGreaterThan(c.fighters);
      expect(then.success).toBeGreaterThanOrEqual(c.success);
      expect(then.escort).toBeNull();
    }
    expect(made).toBeGreaterThan(0);
  });
});
