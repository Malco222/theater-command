// The BUILD screen played in 65 countries (release 2, 24 December 2026): the six places where a card did not keep its
// word, on the whole-world map where they were found. A price that doubled while the only factory was busy, warships
// promised to countries with no harbour, tanks promised in mountain cities, rifles nobody mentioned, a shipyard's levels
// counted as one, and a rich country at peace that is not told why it has so little to spend.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; }); // (the whole-world map: China, Nepal)
import { harbourSite, offers } from '../src/campaign/arsenal';
import { canRaiseKind } from '../src/campaign/economy';
import { inExile } from '../src/campaign/exile';
import { atWar, capitulate, declareWar } from '../src/campaign/game';
import { FAR } from '../src/campaign/raiseboard';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
interface Need { k: string; ok: boolean; text: string; tail: string; fix: string; act: string; can: boolean }
interface Unit { id: string; key: string; size: string; cost: number; state: string; why: string; note: string; away: number; turns: number; most: number; where: string; city: number; pays?: string; needs: Need[] }
interface Screen { road: string; groups: { id: string; hint: string }[]; units: Unit[]; cities: { name: string; region: number; slots: { id: string }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const ROWS = ['quickbuildrule', 'owncorpsrule', 'widerrule']; // (as the 3D game ships them: sizes of his own, and the wider call-up)
const begin = (human: string, rows = ROWS): Screen => {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: 3, ship: rows });
  TC().r2Ship(rows);
  return TC().raiseBoard(-1) as Screen;
};
const board = (): Screen => TC().raiseBoard(-1) as Screen;
const of = (b: Screen, id: string): Unit => b.units.find((u) => u.id === id)!;
const need = (u: Unit, k: string): Need => u.needs.find((x) => x.k === k)!;
const press = (act: string): { ok: boolean; note: string } => TC().act(act) as { ok: boolean; note: string };
/** The war as it stands, read out of the bridge as a save. */
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
/** The same war with so much in a country's treasury (in the rules' points, a hundredth of the money on the screen). */
const paid = (nat: string, pp: number): Screen => {
  const o = JSON.parse((TC().save() as { text: string }).text);
  o.nations[nat].pp = pp;
  TC().load(JSON.stringify(o));
  return board();
};
/** Ends so many months. */
const wait = (turns: number): void => { for (let i = 0; i < turns; i++) TC().endMonth(); };

describe('the BUILD screen, as 65 countries played it', () => {
  it('keeps the price of tanks while the only factory is busy', () => {
    // (Portugal ordered fighters, and one division of tanks at 3,300 became two at 6,600, "3 turns of saving away".)
    begin('POR');
    const before = of(paid('POR', 45), 'arm');
    expect([before.key, before.size, before.cost]).toEqual(['corps:arm@1', '1 division', 3300]);
    expect(press('raise:order:1:-1:air:ftr').ok).toBe(true);
    const after = of(board(), 'arm');
    expect([after.key, after.size, after.cost]).toEqual([before.key, before.size, before.cost]);
    expect(need(after, 'line')).toMatchObject({ ok: false });
    expect(need(after, 'men')).toMatchObject({ text: '15,000 men', ok: true });
  });

  it('builds a harbour, and then warships, in a country with a coast and no port on the chart', () => {
    begin('SWE');
    const dd = of(paid('SWE', 60), 'dd');
    const yard = need(dd, 'yard');
    expect([yard.ok, yard.tail, yard.fix, yard.can]).toEqual([false, 'you have no harbour yet', 'Build a harbour at Stockholm', true]);
    expect(dd.away).toBe(5); // (three turns for the harbour and its shipyard, two for the ship)
    const done = press(yard.act);
    expect([done.ok, done.note.startsWith('A harbour with a shipyard is going up in Stockholm: ready ')]).toEqual([true, true]);
    // (ordered, saved and read in again half way: the harbour still comes)
    wait(1);
    TC().load((TC().save() as { text: string }).text);
    wait(2);
    const now = of(board(), 'dd');
    expect([now.state, now.where, now.away]).toEqual(['ready', 'Stockholm', 2]);
    const at = now.city;
    expect(war().regions[at].port).toBe(true); // (and it outlives a save)
    expect(press(`raise:order:1:-1:${now.key}`).ok).toBe(true);
    const had = war().fleets.filter((f) => f.nat === 'SWE').reduce((t, f) => t + (f.ships.dd ?? 0), 0);
    wait(2);
    expect(war().fleets.filter((f) => f.nat === 'SWE').reduce((t, f) => t + (f.ships.dd ?? 0), 0)).toBeGreaterThan(had);
  }, 60_000);

  it('puts the harbour where the seaport is: the capital by the sea before a far port, Split before Zagreb', () => {
    // (The second round: Finland's navy was built at Petsamo on the Arctic, its only port on the chart; Turkey had none at
    // Istanbul; and Yugoslavia was offered a harbour at Zagreb, a hundred kilometres inland.)
    const yard = (human: string): Need => need(of(begin(human), 'dd'), 'yard');
    expect(yard('YUG').fix).toBe('Build a harbour at Split');
    expect(yard('TUR').fix).toBe('Build a harbour at Istanbul');
    const fin = yard('FIN');
    expect([fin.fix, fin.tail]).toEqual(['Build a harbour at Helsinki', 'you have none yet']);
    paid('FIN', 60);
    expect(press(need(of(board(), 'dd'), 'yard').act)).toMatchObject({ ok: true, note: expect.stringMatching(/^A harbour with a shipyard is going up in Helsinki: ready /) });
    wait(3);
    expect([of(board(), 'dd').state, of(board(), 'dd').where]).toEqual(['ready', 'Helsinki']);
    // (No seaport of its own left and no harbour: any coast will do. And with the switch off, none but the chart's.)
    const g = war(), at = (name: string) => g.regions.find((r) => r.name === name)!;
    expect(harbourSite(g, 'FIN', at('Turku'))).toBe(true);
    expect(harbourSite(g, 'YUG', at('Croatia'))).toBe(false);
    at('Dalmatia').ctrl = 'ITA';
    expect(harbourSite(g, 'YUG', at('Croatia'))).toBe(true);
    g.flags.quick = 0;
    expect(harbourSite(g, 'FIN', at('Turku'))).toBe(false);
  }, 60_000);

  it('says of a country with no coast that it has none, and promises it no ship', () => {
    const b = begin('HUN');
    for (const id of ['dd', 'ss', 'tp', 'ca', 'bb', 'cv']) {
      const u = of(b, id), y = need(u, 'yard');
      expect([id, y.ok, y.fix, u.away >= FAR]).toEqual([id, false, '', true]);
      expect(y.tail).toMatch(/^your country has no coast/);
    }
  });

  it('counts every level a bigger shipyard still lacks', () => {
    // (Mexico's cruiser said 6 turns and took 9: with two levels to build, one after the other as the money comes in.)
    const slow = of(begin('MEX'), 'ca');
    expect([need(slow, 'yard').tail, slow.away]).toEqual(['you have none yet, 2 levels to build', 9]);
    // With the money for both levels in hand they go up side by side, and the card counts on that.
    const ca = of(paid('MEX', 200), 'ca');
    expect(ca.away).toBe(6);
    expect(press(need(ca, 'yard').act).ok).toBe(true);
    const mid = need(of(board(), 'ca'), 'yard');
    expect([mid.ok, mid.tail, mid.fix, mid.can]).toEqual([false, 'one is going up in Veracruz', 'Enlarge the shipyard at Veracruz', true]);
    expect(press(mid.act).ok).toBe(true);
    wait(3);
    expect([of(board(), 'ca').state, of(board(), 'ca').away]).toEqual(['ready', 3]);
  }, 60_000);

  it('builds tanks in the cities of a country that is all mountains, for the player alone', () => {
    begin('NEP');
    const g = war(), home = g.regions[g.nations.NEP.capital];
    expect(canRaiseKind(g, 'NEP', home, 'arm')).toBe(true);
    const arm = of(board(), 'arm');
    expect([need(arm, 'works').ok, need(arm, 'works').tail]).toEqual([true, 'Kathmandu has 1']);
    expect(arm.away).toBe(5);
    g.human = 'CHN';
    expect(canRaiseKind(g, 'NEP', home, 'arm')).toBe(false);
  });

  it('offers China one division, and says its price in rifles', () => {
    const b = begin('CHN');
    const inf = of(b, 'inf'), arms = need(inf, 'rifles');
    expect([inf.key, inf.size, inf.pays]).toEqual(['corps:inf@1', '1 division', '21,300 rifles']);
    expect([arms.ok, arms.text]).toEqual([false, '21,300 rifles']);
    expect(arms.tail).toMatch(/in store, [\d,]+ more come in each turn$/);
    expect(inf.needs.some((x) => x.k === 'money')).toBe(false);
    expect(inf.why).toMatch(/^Not enough rifles: this corps takes 21,300 .* come in each turn, so it can be ordered in \w+ turns?\.$/); // (one word for it, as the screen has it)
    expect(inf.away).toBeLessThan(FAR);
    // The turn it names is the turn it can be ordered.
    wait(inf.away - inf.turns);
    const then = of(board(), 'inf');
    expect([then.key, then.state]).toEqual(['corps:inf@1', 'ready']);
    expect(press(`raise:order:1:-1:${then.key}`).ok).toBe(true);
  }, 60_000);

  it('tells America at peace why 63 factories bring in so little', () => {
    expect(begin('USA').road).toMatch(/^At peace only 10 in 100 of your factories work for war/);
    expect(begin('GER').road).toBe('');
  });

  it('keeps the rules of the unit list and the arsenal as one: what a card lacks, the offer lacks', () => {
    for (const nat of ['POR', 'NEP', 'CHN']) {
      begin(nat);
      const g = war(), list = offers(g, nat, -1);
      for (const u of board().units) {
        const o = list.find((x) => x.key === u.key.split('@')[0])!;
        if (u.state === 'ready') expect([nat, u.key, u.key.includes('@') || o.why === null]).toEqual([nat, u.key, true]);
        else expect([nat, u.key, u.needs.some((x) => !x.ok)]).toEqual([nat, u.key, true]);
      }
    }
  }, 60_000);

  // A small country's whole war (the playtest of 25 December 2026: the Netherlands, its home lost in April 1940, the war
  // led from Java with 44 provinces). Every ship on the screen said the country has no coast, and heavy tanks that it has
  // no city to build a factory in, though the rules took both orders.
  const away = (nat: string): Screen => {
    begin(nat, [...ROWS, 'exilerule']);
    const g = war();
    if (!atWar(g, 'GER', nat)) declareWar(g, 'GER', nat);
    capitulate(g, nat, 'GER');
    g.nations[nat].pp = 300;
    expect(inExile(g, nat)).toBe(true);
    TC().load(saveGame(g));
    return board();
  };

  it('builds the yard, the factory and the ships of a country led from its colonies', () => {
    for (const [nat, port] of [['NED', 'Batavia'], ['BEL', 'Matadi'], ['POR', 'Beira']]) {
      const b = away(nat);
      expect([nat, b.groups.find((x) => x.id === 'foot')!.hint]).toEqual([nat, 'any port of yours can train them']);
      expect([nat, of(b, 'mg').state, of(b, 'mg').where]).toEqual([nat, 'ready', port]);
      for (const u of b.units) for (const x of u.needs) expect([nat, u.id, /no coast|no city to build/.test(x.tail)]).toEqual([nat, u.id, false]);
      const dd = of(b, 'dd'), yard = need(dd, 'yard');
      expect([nat, yard.ok, yard.tail, yard.fix, yard.can, dd.away]).toEqual([nat, false, 'you have none yet', `Build a shipyard at ${port}`, true, 5]);
      const works = need(of(b, 'heavy'), 'works');
      expect([nat, works.ok, works.fix.startsWith('Build a factory in '), works.can]).toEqual([nat, false, true, true]);
      expect([nat, press(yard.act).ok, press(works.act).ok]).toEqual([nat, true, true]);
    }
    // The turn it names is the turn the ship can be ordered.
    const dd = need(of(away('NED'), 'dd'), 'yard');
    expect(press(dd.act).ok).toBe(true);
    wait(3);
    const now = of(board(), 'dd');
    expect([now.state, now.where, now.away]).toEqual(['ready', 'Batavia', 2]);
    expect(press(`raise:order:1:-1:${now.key}`).ok).toBe(true);
  }, 120_000);

  it('still says so of a country with no coast at all, and keeps a colony\'s ground out while home stands', () => {
    begin('SUI');
    expect(need(of(paid('SUI', 60), 'dd'), 'yard')).toMatchObject({ ok: false, tail: 'your country has no coast: take a harbour from another first', fix: '' });
    const b = begin('NED');
    expect(b.groups.find((x) => x.id === 'foot')!.hint).toBe('any town at home can train them');
    const g = war(), java = g.byName.Soerabaja.id;
    expect(offers(g, 'NED', java).find((o) => o.key === 'work:factory')!.why).toBe('Factories are built in the home country.');
    expect(harbourSite(g, 'NED', g.byName.Soerabaja)).toBe(false);
  }, 60_000);

  it('says why a corps does not form in the town he picked', () => {
    begin('NED');
    const g = war(), java = g.byName.Soerabaja.id;
    const inf = offers(g, 'NED', java).find((o) => o.key === 'corps:inf')!;
    expect(inf.apart).toBe('Forms up at Amsterdam: troops are raised at home and shipped to Soerabaja.');
    const mg = (TC().raiseBoard(java) as Screen).units.find((u) => u.id === 'mg')!;
    expect([mg.where, mg.note.includes('Forms up at Amsterdam: troops are raised at home and shipped to Soerabaja.')]).toEqual(['Amsterdam', true]);
    // Picked at home, there is nothing to say; and without Quick building the list reads as it always did.
    expect(offers(g, 'NED', g.nations.NED.capital).find((o) => o.key === 'corps:inf')!.apart).toBeUndefined();
    delete g.flags.quick;
    expect(offers(g, 'NED', java).find((o) => o.key === 'corps:inf')!.apart).toBeUndefined();
  }, 60_000);
});
