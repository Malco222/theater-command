// The month of a player whose country has fallen (release 2, Rules/world-news.ts): the strip opens with who took ground
// from whom, and says when nobody is left who could set his country free. (The playtests of late wars, 26 December 2026,
// find E and its second round: a fallen Germany sat through fifty-four months told by "XX Bomber Command is no more".)
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { fallCounted, fallFacts } from '../unreal/TheaterCommand/Rules/war-ends';
import { eachOnce, groundLine, nobodyFrees, onceInAMonth, watchersMonth, watchersNews } from '../unreal/TheaterCommand/Rules/world-news';
import { loadGame, saveGame } from '../src/campaign/save';
import { playerFell, playerLost } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const fresh = (): Game => { TC().start({ view: 'grand', human: 'POL', seed: 5 }); return loadGame(TC().save().text)!; };
const id = (s: Game, name: string): number => s.regions.find((r) => r.name === name)!.id;
/** Poland is struck from the map, its ground in German hands, and nobody at war with Germany. */
function fallen(peace: boolean): Game {
  const s = fresh(), pol = s.nations.POL;
  for (const r of s.regions) if (r.ctrl === 'POL') r.ctrl = 'GER';
  s.corps = s.corps.filter((c) => c.nat !== 'POL');
  pol.alive = false; pol.fellOn = { turn: 1, week: 4, to: 'GER', how: 'terms' };
  if (peace) for (const n of Object.values(s.nations)) n.atWar = n.atWar.filter((x) => x !== 'GER' && n.id !== 'GER');
  playerFell(s);
  return s;
}

describe('the month of a player whose country has fallen', () => {
  let s: Game;
  beforeAll(() => { s = fresh(); });

  it('names who took ground and from whom, the largest gain first, the capital first among the places', () => {
    const had = s.regions.map((r) => r.ctrl), pol = s.regions.filter((r) => r.ctrl === 'POL'), g = loadGame(saveGame(s))!;
    expect(groundLine(g, had)).toBe('');
    for (const r of pol.slice(0, 5)) g.regions[r.id].ctrl = 'GER';
    g.regions[id(g, 'Warsaw')].ctrl = 'GER';
    const line = groundLine(g, had);
    expect(line).toMatch(/^Germany took (five|six) provinces, Warsaw and .+ among them, from Poland\.$/);
    // (Two at most are named whole, and ground that passes between friends is nobody's gain at a front.)
    const h = loadGame(saveGame(s))!; h.regions[id(h, 'Warsaw')].ctrl = 'GER';
    expect(groundLine(h, had)).toBe('Germany took Warsaw from Poland.');
    const f = loadGame(saveGame(s))!, uk = f.regions.find((r) => r.ctrl === 'UK')!; uk.ctrl = 'FRA';
    expect(groundLine(f, had)).toBe('');
  });

  it('says that nobody can set his country free only while nobody is at war with the country that holds its capital', () => {
    expect(nobodyFrees(fallen(false), 'POL')).toBe('');
    expect(nobodyFrees(fallen(true), 'POL')).toBe('Nobody is at war with Germany, which holds Warsaw: as things stand nobody can set Poland free. You can watch on, or start another war from the main menu.');
    expect(nobodyFrees(fresh(), 'POL')).toBe('');
  });

  it('says so in the first month he watches and twice a year from then on, and has a line for a quiet month', () => {
    const g = fallen(true), had = g.regions.map((r) => r.ctrl), at = (turn: number, more = false): string[] => { g.turn = turn; return watchersMonth(g, had, 'POL', more); };
    expect([3, 4, 5, 6, 7, 8, 9].map((t) => at(t)[0].slice(0, 9))).toEqual(['Nobody is', 'A quiet m', 'A quiet m', 'A quiet m', 'A quiet m', 'A quiet m', 'Nobody is']);
    expect(at(4)).toEqual(['A quiet month in the world: no ground changed hands.']);
    expect(at(4, true)).toEqual([]);
  });

  it('is what the month brings to the screen, and a war read in after the fall still says whose country fell', () => {
    const g = fallen(true);
    expect(playerLost(g)).toBe('POL');
    TC().load(saveGame(g));
    expect(TC().view().fallen).toBe('POL');
    const m = TC().endMonth();
    expect(m.fallen).toBeNull();
    expect(m.events.length).toBeGreaterThan(0);
    // (What a foreign staff did at its desks is no news to a watcher.)
    expect(m.events.every((e: { kind: string }) => e.kind !== 'info')).toBe(true);
  }, 120000);
});

describe('the news a player reads once his country has fallen, five lines of a month', () => {
  const g = (): Game => fresh();
  const war = (nat: string, text: string) => ({ kind: 'war', nat, text });
  const texts = (s: Game, news: { kind: string; nat: string | null; text: string }[]): string[] => watchersNews(s, news).map((h) => h.text);

  it('tells three declarations of war by one country, or on one country, as one line with the great powers first', () => {
    const s = g(), on = ['Guatemala', 'Cuba', 'the United Kingdom', 'Haiti', 'France', 'Brazil'];
    expect(texts(s, on.map((n) => war('SPA', `Spain declares war on ${n}.`)))).toEqual(['Spain declares war on the United Kingdom, France, Guatemala and three more countries.']);
    expect(texts(s, ['Cuba', 'Haiti', 'Brazil'].map((n) => war('CUB', `${n} declares war on Germany.`)))).toEqual(['Cuba, Haiti and Brazil declare war on Germany.']);
    // Two stay two, each in its own words.
    const two = ['Cuba declares war on Germany.', 'Haiti declares war on Germany.'];
    expect(texts(s, two.map((t) => war('CUB', t)))).toEqual(two);
  });

  it('puts falls and wars before an armistice, an armistice before the other events, honours last, and leaves airfields out', () => {
    const s = g();
    expect(texts(s, [
      { kind: 'honour', nat: 'USA', text: 'V Corps adds a second honour to its colours.' },
      { kind: 'event', nat: 'USA', text: 'The harbour of Naples works again.' },
      { kind: 'event', nat: 'ITA', text: 'With Rome lost, the 1st Air Group falls back to airfields in Tuscany.' },
      { kind: 'event', nat: 'ITA', text: 'Italy signs an armistice with the Allies.' },
      war('SPA', 'Spain declares war on Germany.'),
      { kind: 'fall', nat: 'JAP', text: 'Tokyo falls to the United States.' },
      { kind: 'fall', nat: 'JAP', text: 'Japan capitulates to the United States.' },
    ])).toEqual([
      'Japan capitulates to the United States.', 'Spain declares war on Germany.', 'Italy signs an armistice with the Allies.',
      'The harbour of Naples works again.', 'V Corps adds a second honour to its colours.',
    ]);
  });
});

describe('the war of a player whose country has fallen, counted', () => {
  // (Beaten after sixty months, Germany's player read "Week of the war 237" and three lost campaigns, and nothing of the war.)
  const roll = [{ label: 'Fell to', value: 'Germany' }, { label: 'Home provinces', value: '12' }, { label: 'Week of the war', value: '237' }];
  const down = (g: Game, nat: string, by: string, turn: number): void => { g.passings.push({ id: g.passings.length + 1, turn, week: 1, kind: 'fell', nat, by, how: 'beaten', capital: -1, provinces: 12 }); };
  it('says how long he led it and whom he had beaten, each country once, and which of them is free again', () => {
    const g = fallen(true); g.turn = 40;
    down(g, 'LIT', 'POL', 3); down(g, 'DEN', 'POL', 5); down(g, 'LIT', 'POL', 20); down(g, 'NOR', 'GER', 8); down(g, 'POL', 'GER', 38);
    g.nations.DEN.alive = false; g.nations.LIT.alive = true;
    expect(fallFacts(g, 'POL', roll)).toEqual([roll[0], { label: 'You led it for', value: '38 months' }, { label: 'Countries it brought down', value: '2' }]);
    const c = fallCounted(g, 'POL');
    expect(c.text).toBe('Poland fell to Germany in October 1942.');
    expect(c.rows.map((r) => `${r.title}: ${r.lines[0]}`)).toEqual(['You led Poland for 38 months: From September 1939 to October 1942.', '2 countries fell to you: Denmark in January 1940, Lithuania in April 1941. Lithuania is free again.']);
  });
  it('keeps the home provinces on the card of one that beat nobody, and stands at the head of his GOALS', () => {
    const g = fallen(true); down(g, 'POL', 'GER', 1);
    expect(fallFacts(g, 'POL', roll)).toEqual([roll[0], { label: 'You led it for', value: 'one month' }, roll[1]]);
    TC().load(saveGame(g));
    const p = TC().page('goals');
    expect(p.sections[0]).toMatchObject({ heading: 'YOUR WAR, COUNTED', text: 'Poland fell to Germany in September 1939.' });
    expect(p.sections[0].rows[1].title).toBe('No country fell to you');
    expect(p.sections[1].heading).toMatch(/^THE SHORT CAMPAIGN/);
  });
});

describe("the month's report", () => {
  it('says a sentence once, however many raids bring it', () => {
    const cost = "Merchant shipping losses cost Italy 0.4% of a month's production.", rest = 'They fight the weaker for it until they have rested.';
    expect(eachOnce(`1 destroyer sunk. ${cost} ${cost} The raids wore down III Corps at Lwow by 6%. ${rest} The raids wore down V Corps at Minsk by 3%. ${rest}`))
      .toBe(`1 destroyer sunk. ${cost} The raids wore down III Corps at Lwow by 6%. ${rest} The raids wore down V Corps at Minsk by 3%.`);
    expect(eachOnce('Berlin holds. Berlin holds.')).toBe('Berlin holds. Berlin holds.');
  });
  it('does not say again, while the others move, what an earlier step has said word for word', () => {
    const hungry = 'Two of your corps at Tobruk had no supplies this month.', steps: Record<string, unknown>[] = [
      { note: `Italy moves. ${hungry}` }, { note: `${hungry} Britain landed at Tripoli.` }, { note: hungry }, { note: '' }, {}, { note: 'They held. They held.' },
    ];
    onceInAMonth(steps, 'note');
    // (A step that has nothing else to say keeps its sentence; a short one is no news and may come again.)
    expect(steps.map((x) => x.note)).toEqual([`Italy moves. ${hungry}`, 'Britain landed at Tripoli.', hungry, '', undefined, 'They held. They held.']);
  });
});
