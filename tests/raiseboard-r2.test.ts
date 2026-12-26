// The BUILD screen's data (release 2, src/campaign/raiseboard.ts; Brian, 24 December 2026: "fun and easy to know what is
// required to build these more advanced units"). These tests hold what the screen promises: every unit is on it for every
// country, each missing need says what to do and the press does it, the turns shown are the turns it takes, and nothing
// of it stands with Quick building off.
import { describe, expect, it } from 'vitest';
import { offers, setQuick } from '../src/campaign/arsenal';
import { createGame } from '../src/campaign/game';
import { BOARD, linesBusy, raiseBoard, roadTo, type BoardUnit } from '../src/campaign/raiseboard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { hasTech, techTick } from '../src/campaign/tech';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const war = (nat: string, on = true): Game => { const g = startOpen(createGame(3, nat)); if (on) setQuick(g, true); return g; };
const unit = (g: Game, nat: string, id: string): BoardUnit => raiseBoard(g, nat)!.units.find((u) => u.id === id && !u.key.startsWith('abroad'))!;
/** The bridge's screen for a war begun at this seat. */
const screen = (nat: string, pp?: number) => { const g = war(nat); if (pp !== undefined) g.nations[nat].pp = pp; TC().load(saveGame(g)); return TC().raiseBoard(-1); };

describe('the BUILD screen', () => {
  it('is not there with Quick building off', () => {
    const g = war('GER', false);
    expect(raiseBoard(g, 'GER')).toBeNull();
    expect(linesBusy(g, 'GER', g.nations.GER.capital)).toBe(0);
    TC().load(saveGame(g));
    expect(TC().raiseBoard(-1)).toBeNull();
  });

  it('shows every unit to every country, each with its words and at least one need', () => {
    const g = war('GER');
    const ids = ['inf', 'mg', 'mor', 'at', 'eng', 'mtn', 'para', 'mot', 'art', 'arm', 'heavy', 'ftr', 'bmr', 'dd', 'ss', 'tp', 'ca', 'bb', 'cv'];
    for (const nat of Object.keys(g.nations)) {
      if (!g.nations[nat].alive || g.nations[nat].dormant) continue;
      const b = raiseBoard(g, nat)!;
      expect(ids.filter((id) => !b.units.some((u) => u.id === id)), nat).toEqual([]);
      for (const u of b.units) {
        expect(u.needs.length, `${nat} ${u.key}`).toBeGreaterThan(0);
        expect(BOARD.units[u.id].best).toBeTruthy();
        expect(u.name.length, u.name).toBeLessThanOrEqual(17); // (a longer one is drawn too small to read on its card)
        expect(u.tag !== '' && (u.state !== 'locked' || u.away < 100), `${nat} ${u.key} ${u.tag}`).toBe(false);
        // A unit that can be ordered has every need met, and one that cannot names what is missing.
        expect(u.needs.every((x) => x.ok), `${nat} ${u.key} ${u.why}`).toBe(u.why === null);
        expect(u.away).toBeGreaterThanOrEqual(u.turns);
      }
    }
  });

  it('says of each unit just what the arsenal says', () => {
    const g = war('GER');
    const list = offers(g, 'GER', -1);
    for (const u of raiseBoard(g, 'GER')!.units) {
      const o = list.find((x) => x.key === u.key)!;
      expect([u.cost, u.turns, u.why]).toEqual([o.cost, o.months, o.why]);
    }
  });

  it('gives each way to fight its units', () => {
    const g = war('GER');
    const of = (plan: string): string[] => raiseBoard(g, 'GER')!.units.filter((u) => u.plans.includes(plan)).map((u) => u.id);
    expect(of('break')).toEqual(expect.arrayContaining(['arm', 'heavy', 'art', 'mor', 'bmr']));
    expect(of('hold')).toEqual(expect.arrayContaining(['inf', 'mg', 'at']));
    expect(of('sky')).toEqual(['ftr', 'bmr']);
    expect(of('sea')).toEqual(expect.arrayContaining(['dd', 'ss', 'ca', 'bb', 'cv']));
    expect(of('shore')).toEqual(expect.arrayContaining(['tp', 'para']));
    for (const p of BOARD.plans) for (const id of p.picks) expect(BOARD.units[id], id).toBeDefined();
  });

  it('tells a small country how far off its first tanks are, and the road is that long', () => {
    // (With the arm's own size alone, two divisions at 6,600, the money is the long part of the road, and it says so.)
    const whole = screen('GRE');
    expect(whole.road).toMatch(/^Your first tanks are \d+ turns away: \d+ to save up for them, 2 to build\.$/);
    TC().r2Ship(['owncorpsrule']);
    const b = TC().raiseBoard(-1);
    expect(b.road).toBe('Your first tanks are 5 turns away: 3 to research them, 2 to build.');
    const arm = b.units.find((u: { id: string }) => u.id === 'arm');
    expect([arm.state, arm.size, arm.cost, arm.save, arm.away]).toEqual(['locked', '1 division', 3300, 1, 5]);
    expect(arm.why).not.toMatch(/treasury/);
    const tech = arm.needs.find((x: { k: string }) => x.k === 'tech');
    expect([tech.ok, tech.can, tech.fix]).toEqual([false, true, 'Research Tank arm']);
    expect((TC().act(tech.act) as { ok: boolean; note: string }).ok).toBe(true);
    const g = loadGame(TC().save().text)!;
    for (let k = 0; k < 3; k++) { expect(hasTech(g, 'GRE', 'tanks')).toBe(false); techTick(g, 'GRE'); }
    expect(hasTech(g, 'GRE', 'tanks')).toBe(true);
    g.nations.GRE.pp = 500;
    const now = unit(g, 'GRE', 'arm');
    expect([now.state, now.away]).toEqual(['ready', 2]);
    expect(raiseBoard(g, 'GRE')!.road).toBe('');
  });

  it('counts the saving up into how far away a unit is, and gives no number to what no press here brings', () => {
    const b = screen('GRE');
    const of = (id: string) => b.units.find((u: { id: string }) => u.id === id);
    const heavy = of('heavy');
    expect(heavy.away).toBe(Math.max(13, Math.ceil((8800 + 1500 - b.money) / b.net)) + 3); // (the tanks and the second factory)
    expect(of('cv').needs.some((x: { k: string }) => x.k === 'limit')).toBe(true);
    expect(of('cv').away).toBeGreaterThanOrEqual(100);
    // (Why no number of turns brings it stands on the picture; a unit with a number has none.)
    expect([of('cv').tag, heavy.tag]).toEqual(['no plans', '']);
    expect(of('cv').needs.find((x: { k: string }) => x.k === 'limit').text).toBe('plans for aircraft carriers');
    const hungary = screen('HUN').units as { group: string; tag: string }[];
    expect([...new Set(hungary.filter((u) => u.group === 'sea').map((u) => u.tag))]).toEqual(['no coast']);
    expect(hungary.filter((u) => u.group !== 'sea' && u.tag)).toEqual([]);
  });

  it('walks the whole road to a unit two steps of research away', () => {
    const g = war('GRE');
    expect(roadTo(g, 'GRE', 'heavies')).toEqual({ steps: ['tanks', 'mediums', 'heavies'], turns: 13 });
    const heavy = unit(g, 'GRE', 'heavy');
    expect(heavy.needs.find((x) => x.k === 'tech')!.fix).toMatchObject({ do: 'research', id: 'tanks' });
    expect(heavy.away).toBe(13 + 3);
  });

  it('puts up the factory a unit lacks with one press, and then counts it', () => {
    const b = screen('GRE', 100);
    const heavy = b.units.find((u: { id: string }) => u.id === 'heavy');
    const works = heavy.needs.find((x: { k: string }) => x.k === 'works');
    expect([works.ok, works.text, works.tail, works.fix, works.can]).toEqual([false, '2 factories in one city', 'Athens has 1', 'Build a factory in Athens', true]);
    const r = TC().act(works.act) as { ok: boolean; note: string };
    expect(r.ok).toBe(true);
    expect(r.note).toBe('A factory is going up in Athens: ready December 1939.');
    const after = TC().raiseBoard(-1).units.find((u: { id: string }) => u.id === 'heavy').needs.find((x: { k: string }) => x.k === 'works');
    expect([after.ok, after.tail, after.act]).toEqual([false, 'going up in Athens, ready in 3 turns', '']);
  });

  it('orders three at once in the cities with room, and shows them on their lines', () => {
    const b = screen('GER', 1000);
    const arm = b.units.find((u: { id: string }) => u.id === 'arm');
    expect(arm.most).toBe(9);
    const r = TC().act(`raise:order:3:-1:${arm.key}`) as { ok: boolean; note: string };
    expect(r.ok).toBe(true);
    expect(r.note).toBe('3 ordered in Berlin. Ready October 1939.');
    const berlin = TC().raiseBoard(-1).cities.find((c: { name: string }) => c.name === 'Berlin');
    expect(berlin.slots.map((x: { id: string }) => x.id)).toEqual(['', 'arm', 'arm', 'arm', '']);
    // A fourth and a fifth: the last line in Berlin, then the next city.
    expect((TC().act(`raise:order:2:-1:${arm.key}`) as { note: string }).note).toMatch(/^2 ordered: 1 in Berlin and 1 in Essen\./);
    // Placed this month, an order can be taken back from its line.
    const back = berlin.slots[1].act;
    expect((TC().act(back) as { ok: boolean }).ok).toBe(true);
  });

  it('builds in the city picked', () => {
    screen('GER', 1000);
    const ruhr = TC().raiseBoard(-1).cities.find((c: { name: string }) => c.name === 'Essen').region;
    const arm = TC().raiseBoard(ruhr).units.find((u: { id: string }) => u.id === 'arm');
    expect(arm.where).toBe('Essen');
    expect((TC().act(`raise:order:1:${ruhr}:${arm.key}`) as { note: string }).note).toMatch(/ in Essen\. /);
  });

  it('offers a poor country the size it can pay for, and says why nothing more can be ordered', () => {
    screen('GRE');
    TC().r2Ship(['owncorpsrule']); // ('Build your own corps', unitcards.ts: on in the 3D game)
    const b = TC().raiseBoard(-1);
    const inf = b.units.find((u: { id: string }) => u.id === 'inf');
    expect([inf.size, inf.state, inf.key]).toEqual(['1 division', 'ready', 'corps:inf@1']);
    const r = TC().act(`raise:order:3:-1:${inf.key}`) as { ok: boolean; note: string };
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/Only 1 could be ordered/);
  });

  it('offers a great power on the first day the tanks its money buys, not a corps it must save for', () => {
    screen('GER', 44);
    TC().r2Ship(['owncorpsrule']);
    const of = (id: string) => TC().raiseBoard(-1).units.find((u: { id: string }) => u.id === id);
    const arm = of('arm');
    expect([arm.key, arm.size, arm.state]).toEqual(['corps:arm@1', '1 division', 'ready']);
    expect(['inf', 'mot', 'art'].map((id) => of(id).state)).toEqual(['ready', 'ready', 'ready']);
    // With the money for it, the arm's own size; and a month short of the smallest, that size too.
    screen('GER', 100);
    TC().r2Ship(['owncorpsrule']);
    expect(of('arm').key).toBe('corps:arm');
    screen('GER', 2);
    TC().r2Ship(['owncorpsrule']);
    expect([of('arm').key, of('arm').state]).toEqual(['corps:arm@1', 'poor']);
  });

  it('keeps the size and the price on a card when the order empties the treasury', () => {
    // (The first look on the Mac, 24 December 2026: one division of tanks ordered for 3,300, and the card then said 6,600.)
    screen('GER', 44);
    TC().r2Ship(['owncorpsrule']);
    const of = (id: string) => TC().raiseBoard(-1).units.find((u: { id: string }) => u.id === id);
    const before = of('arm');
    expect((TC().act(`raise:order:1:-1:${before.key}`) as { ok: boolean }).ok).toBe(true);
    const after = of('arm');
    expect([after.key, after.size, after.cost, after.state]).toEqual([before.key, '1 division', before.cost, 'poor']);
    for (const u of TC().raiseBoard(-1).units.filter((x: { state: string; key: string }) => x.state === 'poor' && x.key.startsWith('corps:'))) expect([u.id, u.size]).toEqual([u.id, '1 division']);
  });

  it('takes every order it calls ready, and none it does not', () => {
    // (A team at work on the arm and the money for it in hand: the smaller size stood there as ready, and was refused.)
    const g = war('GRE');
    g.nations.GRE.pp = 30;
    TC().load(saveGame(g));
    TC().r2Ship(['owncorpsrule']);
    expect(TC().act('raise:research:motor').ok).toBe(true);
    const of = (id: string) => TC().raiseBoard(-1).units.find((u: { id: string }) => u.id === id);
    expect([of('mot').state, of('mot').size, of('mot').most, of('mot').away]).toEqual(['locked', '1 division', 0, 4]);
    expect(of('mot').why).toMatch(/Motorised infantry/);
    for (const nat of ['GRE', 'GER', 'ITA']) {
      screen(nat, 60);
      TC().r2Ship(['owncorpsrule']);
      for (const u of TC().raiseBoard(-1).units as { key: string; state: string; name: string }[]) {
        screen(nat, 60);
        TC().r2Ship(['owncorpsrule']);
        expect(TC().act(`raise:order:1:-1:${u.key}`).ok, `${nat} ${u.name} ${u.state}`).toBe(u.state === 'ready');
      }
    }
  }, 60000);

  it('calls up more of a small country\'s people for a unit it lacks the men for', () => {
    const g = war('SWE');
    Object.assign(g.nations.SWE, { pp: 60, pc: 20 });
    g.flags['mp:SWE'] = 0.4;
    const men = (b: { units: { id: string; needs: { k: string }[]; state: string; away: number }[] }, id = 'mg') => { const u = b.units.find((x) => x.id === id)!; return { u, m: u.needs.find((x) => x.k === 'men') as any }; };
    TC().load(saveGame(g));
    expect(men(TC().raiseBoard(-1)).m.fix, 'no wider call-up, no press').toBe('');
    const alone = men(TC().raiseBoard(-1)).u.away;
    TC().r2Ship(['widerrule']);
    const { u, m } = men(TC().raiseBoard(-1));
    expect([u.state, m.ok, m.fix, m.terms, m.can]).toEqual(['locked', false, 'Call up 30,000 more men', '6 political capital', true]);
    expect([u.away, alone > 1]).toEqual([1, true]);
    TC().act(m.act); // (asked twice: it cannot be undone)
    expect(TC().act(m.act).ok).toBe(true);
    expect([men(TC().raiseBoard(-1)).u.state, men(TC().raiseBoard(-1)).m.ok]).toEqual(['ready', true]);
    // Two more, and the men are gone: the next call is three turns after the last.
    for (let k = 0; k < 2; k++) expect(TC().act('raise:order:1:-1:corps:mg').ok).toBe(true);
    const then = men(TC().raiseBoard(-1));
    expect([then.m.can, then.u.away]).toEqual([false, 4]);
    expect(then.m.whyNot).toMatch(/still being gathered in/);
    expect(then.m.under).toMatch(/^The next call can go out in \w+ \d{4}\.$/);
    // A great power calls nobody this way.
    const big = war('ITA');
    big.flags['mp:ITA'] = 0.4;
    TC().load(saveGame(big));
    TC().r2Ship(['widerrule']);
    expect(men(TC().raiseBoard(-1)).m.fix).toBe('');
  });

  it('says when a busy factory is free again', () => {
    const g = war('GRE');
    g.nations.GRE.pp = 500;
    TC().load(saveGame(g));
    expect((TC().act('raise:order:1:-1:air:ftr') as { ok: boolean }).ok).toBe(true);
    const h = loadGame(TC().save().text)!, ftr = unit(h, 'GRE', 'ftr');
    expect(ftr.state).toBe('busy');
    expect(ftr.needs.find((x) => x.k === 'line')!.tail).toBe('all are busy, the next is free in 2 turns');
    expect(ftr.away).toBe(4);
    expect(linesBusy(h, 'GRE', h.nations.GRE.capital)).toBe(1);
  });

  it('gives a smaller size the turns its order really takes in a city of many factories', () => {
    const g = war('USA');
    g.nations.USA.pp = 24;
    TC().load(saveGame(g));
    TC().r2Ship(['owncorpsrule']);
    const arm = TC().raiseBoard(-1).units.find((u: { id: string }) => u.id === 'arm');
    expect([arm.key, arm.faster, arm.turns]).toEqual(['corps:arm@1', true, 1]);
    expect((TC().act(`raise:order:1:-1:${arm.key}`) as { ok: boolean }).ok).toBe(true);
    const h = loadGame(TC().save().text)!, b = h.nations.USA.queue.find((x) => x.what === 'corps' && x.kind === 'arm')!;
    expect(b.eta - h.turn).toBe(1);
  });

  it('is the first thing in the home front room, for the city the room is asked for', () => {
    const g = war('GER');
    TC().load(saveGame(g));
    const ruhr = g.regions.find((r) => r.name === 'Ruhr')!.id;
    const p = TC().page('home', ruhr);
    expect(p.title).toMatch(/^BUILD {2}·/);
    expect(p.headline).toMatch(/ to spend, [+−][\d,]+ a month$/);
    expect(p.home.raising.picked).toBe(ruhr);
    expect(p.home.raising.units.length).toBeGreaterThan(18);
    expect(p.home.towns.length).toBeGreaterThan(0);
    TC().load(saveGame(war('GER', false)));
    expect(TC().page('home', -1).home.raising).toBeUndefined();
    expect(TC().page('home', -1).title).toMatch(/^THE HOME FRONT/);
  });

  it('says how many turns of saving a price is away', () => {
    const b = screen('GRE', 2);
    for (const u of b.units) {
      if (u.cost <= b.money) expect(u.save, u.key).toBe(0);
      else expect(u.save, u.key).toBe(b.net > 0 ? Math.ceil((u.cost - b.money) / b.net) : -1);
    }
  });

  it('counts the lines at work in the list of towns, for his own towns alone', () => {
    screen('GER', 1000);
    expect((TC().act('raise:order:2:-1:corps:arm') as { ok: boolean }).ok).toBe(true);
    const towns = TC().towns().towns as { region: number; linesBusy?: number }[], g = loadGame(TC().save().text)!;
    expect(towns.reduce((n, t) => n + (t.linesBusy ?? 0), 0)).toBeGreaterThanOrEqual(2);
    for (const t of towns) expect(t.linesBusy !== undefined, String(t.region)).toBe(g.regions[t.region].ctrl === 'GER');
  });

  it('offers a country without a coast no fleet and no landing, and one that may tell its tanks\' road only where tanks belong', () => {
    const hun = screen('HUN'), swe = screen('SWE');
    const ids = (b: { plans: { id: string }[] }): string[] => b.plans.map((p) => p.id);
    expect(ids(hun)).toEqual(['break', 'hold', 'sky']);
    expect(hun.units.filter((u: BoardUnit) => u.group === 'sea').every((u: BoardUnit) => u.tag === 'no coast')).toBe(true);
    expect(hun.groups.find((x: { id: string }) => x.id === 'sea').hint).toBe('you hold no coast: take a port, and you can build ships there');
    expect(ids(swe)).toEqual(['break', 'hold', 'sky', 'sea', 'shore']);
    expect(swe.groups.find((x: { id: string }) => x.id === 'sea').hint).toBe('built in a port with a shipyard');
    expect(hun.road).toMatch(/first tanks/);
    expect(hun.roadWays).toEqual(['break']);
    expect(hun.roadWays).toEqual(BOARD.plans.filter((p) => p.picks.includes('arm')).map((p) => p.id));
  });

  it('says of troopships that there are enough, once the ports can handle no more', () => {
    expect(unit(war('UK'), 'UK', 'tp').tag).toBe('');
    const g = war('UK');
    g.flags['wk:tp:UK'] = 1000;
    const full = unit(g, 'UK', 'tp');
    expect([full.state, full.tag, full.size]).toEqual(['locked', 'enough', 'room for one corps']);
    expect(full.needs.some((x) => !x.ok && x.k === 'limit' && x.tail === 'your ports can handle no more')).toBe(true);
  });

  it('counts his towns\' buildings with the units on order, as the map\'s own tile does', () => {
    const b = screen('GER', 200);
    expect(b).toBeTruthy();
    const tile = (): { figure: string; sub: string } => TC().homeFront().tiles.find((t: { k: string }) => t.k === 'orders');
    const before = Number(tile().figure);
    expect(TC().act('home:plan:every').ok).toBe(true);
    const h = TC().homeFront();
    expect(h.counts.going).toBeGreaterThan(0);
    expect(Number(tile().figure)).toBe(before + h.counts.going);
    expect(tile().sub).toMatch(/\d+ buildings?$/);
  });

  it('refuses a press it does not know, and a research no team is free for', () => {
    screen('GRE');
    expect((TC().act('raise:nothing') as { ok: boolean }).ok).toBe(false);
    expect((TC().act('raise:research:tanks') as { ok: boolean }).ok).toBe(true);
    const r = TC().act('raise:research:motor') as { ok: boolean; note: string };
    expect(r.ok).toBe(false);
    expect(r.note).toMatch(/team/);
  });
});

describe('the BUILD screen on the eve of war', () => {
  it('tells a country that is attacked first to place its army, and offers nothing to press', () => {
    // (Poland in September 1939: until its army is placed every card said only that it was not the player's month.)
    TC().start({ human: 'POL', view: 'grand', seed: 1, grand: true, from: 1, ship: ['quickbuildrule'] });
    TC().r2Ship(['quickbuildrule']);
    const eve = TC().raiseBoard(-1);
    expect(eve.up).toBe(false);
    expect(eve.units.length).toBeGreaterThan(0);
    for (const u of eve.units) expect(u.why).toMatch(/^Your enemy moves first\. Place your army, then end the month\./);
    for (const u of eve.units) expect(['wait', 'locked', 'poor', 'busy']).toContain(u.state);
    expect(eve.units.flatMap((u: { needs: { can: boolean }[] }) => u.needs).filter((x: { can: boolean }) => x.can)).toEqual([]);
  });
});

describe('the Quick building switch through the bridge', () => {
  it('the ship list turns it on once, and Options turns it off and on', () => {
    TC().load(saveGame(war('GER', false)));
    expect(TC().view().quickBuild).toBe(false);
    expect(TC().r2Ship(['quickbuildrule'])).not.toBeNull();
    expect(TC().view().quickBuild).toBe(true);
    const off = TC().act('quickbuildrule:off') as { ok: boolean; note: string };
    expect([off.ok, /is off/.test(off.note)]).toEqual([true, true]);
    expect(TC().r2Ship(['quickbuildrule'])).toBeNull();
    expect(TC().view().quickBuild).toBe(false);
    expect((TC().act('quickbuildrule:on') as { view: { quickBuild: boolean } }).view.quickBuild).toBe(true);
  });

  it('a historical scenario cannot take it', () => {
    TC().load(saveGame(createGame(3, 'GER')));
    expect(TC().r2Ship(['quickbuildrule'])).toBeNull();
    expect(TC().raiseBoard(-1)).toBeNull();
  });
});
