// Bombers sent alone against the enemy's airfields, a fight for the sky by the campaign's name for it (the air battle
// tester's find 12, 26 December 2026): the bombs on the fields count while it is flown, so the battle's own end is the
// campaign's, and it is named and told as the raid it is. The screen said BEHIND SO FAR and YOU LOST, and the card then
// DECISIVE VICTORY without a reason, in 92 of 371 such raids.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { airBattle } from '../src/battle/air/sim';
import { airTicket, foughtAir } from '../src/battle/air/ticket';
import { afterCard } from '../src/campaign/airfought';
import { launchRaid, planRaid, raidTargets } from '../src/campaign/airwar';
import { loadGame } from '../src/campaign/save';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as unknown as { TC: any }).TC;

describe('bombers alone in a fight for the sky', () => {
  TC.start({ view: 'grand', human: 'GER', from: 10, seed: 11 });
  const text = TC.save().text, g = loadGame(text)!;
  const raid = (name: string) => {
    const id = raidTargets(g, 'superiority', 'GER').find((t) => t.name === name)!.id;
    return { id, ids: planRaid(g, 'superiority', id, undefined, 'GER').picked };
  };
  const fly = (name: string, dice = 0) => {
    const { id, ids } = raid(name), tk = airTicket(g, 'superiority', id, ids, 'GER').ticket!;
    const s = airBattle(dice ? { ...tk, seed: dice } : tk);
    s.ai.def = true;
    while (!s.over) s.step();
    const after = loadGame(text)!, fought = foughtAir(s.outcome()), rep = launchRaid(after, 'superiority', id, ids, 'GER', fought)!;
    return { tk, s, rep, card: afterCard(after, rep, fought) };
  };

  it('is the raid on the airfields, and the card says what the bombs did there', () => {
    const { tk, s, rep, card } = fly('Lorraine');
    expect(tk.place.fields).toBe('alone');
    expect(tk.title).toBe('The raid on the airfields of Lorraine');
    expect(s.history().find((e) => e.what === 'air:bombs')!.text).toMatch(/ bombs the airfields of Lorraine: \d+ bombers over the target\./);
    // (Far more bombers down than fighters, and won by what burned on the ground.)
    const { lost, worth, ratio } = s.score();
    expect(lost.att).toBeGreaterThan(5 * lost.def);
    expect(worth).toBeGreaterThan(200);
    expect(ratio).toBeGreaterThan(1);
    expect([s.over!.level, rep.level, card.level]).toEqual(['Decisive victory', 'Decisive victory', 'Decisive victory']);
    expect(card.lines[0]).toMatch(/^\d+ of your 500 bombers dropped their bombs on the airfields of Lorraine; \d+ were lost before the target\.$/);
    expect(card.lines[1]).toMatch(/^The bombs hit the airfields: the squadrons there are \d+% less ready to fly\. .*\d+ aircraft destroyed on the ground\.$/);
    expect(card.lines[2]).toMatch(/^The raid cost you \d+ bombers/);
    // (The bombers burned on their field never flew.)
    expect(card.groups.find((x) => x.name === 'Groupement de Bombardement 1')!.words).toMatch(/^lost \d+ of its 100 on the ground$/);
  });

  it('counts nothing for bombs still aboard, and ends on the field as the campaign books it', () => {
    const { id, ids } = raid('Lorraine'), s = airBattle(airTicket(g, 'superiority', id, ids, 'GER').ticket!);
    expect(s.score().worth).toBe(0);
    for (const name of ['Rouen', 'Lincolnshire', 'Belfort']) {
      const { s: b, rep } = fly(name, 4242);
      expect([name, b.over!.level.includes('victory')]).toEqual([name, rep.won]);
    }
  });

  it('a fight for the sky without bombers is as it was', () => {
    const f = g.airFleets.filter((x) => x.nat === 'GER' && x.kind === 'ftr' && x.ftr > 0).map((x) => x.id);
    const t = raidTargets(g, 'superiority', 'GER').map((x) => airTicket(g, 'superiority', x.id, planRaid(g, 'superiority', x.id, f, 'GER').picked, 'GER').ticket)
      .find((x) => x && x.att.forces.every((y) => y.kind !== 'bmr'))!;
    expect(t.place.fields).toBeUndefined();
    expect(t.title).toMatch(/^The fight for the sky over /);
    expect(airBattle(t).score().worth).toBe(0);
  });
});
