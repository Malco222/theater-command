// News that is no battle leads the month's card (the Pacific playtest of 24 December 2026, Japan and America played by
// hand: J59, J68 and A55 of its notes, ask 6 of its review).
//
//   J59  November 1943: the Soviet Union declared war on Japan, and the lead was "The Mobile Fleet is struck from the
//        air".
//   A55  November 1943: Norway capitulated to Germany, and the lead was "Australian troops land at Palawan from the
//        sea". September 1944: Germany itself fell, under "Samoa is lost to Japan".
//   J68  a long campaign was decided in a brass row under a raid on the fleet.
//
// Such news has a weight in men now (monthcard.ts STORY_MEN). What must not change is pinned beside it: a capital lost,
// a front that gives way and a fleet action lost with a great ship still lead; the news that leads is said once, and
// where it does not lead its band stands as it did. Display only: the card reads the game and changes nothing in it.
import { describe, expect, it } from 'vitest';
import parley from '../data/campaign/parley.json';
import { atWar, capitulate, createGame, declareWar } from '../src/campaign/game';
import { judgeGoals } from '../src/campaign/goals';
import { monthCard, monthMark, type CardRow, type MonthCard } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { townSize } from '../src/campaign/towns';
import type { AirReport, BattleReport, Game, Headline, Region, SeaReport, SeaSide, Ships } from '../src/campaign/types';

const ME = 'GER';
/** September 1939 with nobody playing, Germany at war with Poland. */
const START = ((): string => {
  const g = startOpen(createGame(25, null));
  if (!atWar(g, ME, 'POL')) declareWar(g, ME, 'POL');
  g.turn = 3; // (November: what opened the war is no news of the month)
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const isCity = (g: Game, r: Region): boolean => ['capital', 'city'].includes(townSize(g, r));
const works = (g: Game): Region => g.regions.find((r) => r.owner === ME && r.ctrl === ME && isCity(g, r) && !r.cap)!;
const fields = (g: Game): Region[] => g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL' && townSize(g, r) === 'village' && !r.port);

let nextId = 9900;
const unit = (nat: string, men = 30000): BattleReport['attackers'][number] => ({ name: 'I Corps', nat, kind: 'inf', divs: 3, men, lost: 0, fate: '' });
function land(g: Game, at: Region, o: Partial<BattleReport> = {}): void {
  const attNat = o.attNat ?? ME, defNat = o.defNat ?? 'POL';
  g.reports.push({
    id: nextId++, turn: g.turn, week: 2, region: at.id, regionName: at.name, attNat, defNat, attackers: [unit(attNat)], defenders: [unit(defNat)],
    lines: [], aPower: 2, dPower: 1, odds: 2, level: 'win', taken: true, attLost: 1000, defLost: 2000, prisoners: 0, ...o,
  } as unknown as BattleReport);
}
/** A night raid on a town of his: 200 bombers, nine shot down. */
function raid(g: Game, at: Region): void {
  const side = (nat: string, bmr: number, ftr: number, lostBmr: number) => ({ nat, group: 'I Group', name: 'I Group', bmr, ftr, lostBmr, lostFtr: 0 });
  g.airReports.push({ id: nextId++, turn: g.turn, mission: 'night', region: at.id, zone: -1, place: at.name, attNat: 'POL', defNat: ME, lines: [], odds: 1, level: 'win', won: true, sky: false, hold: 1, result: '', att: [side('POL', 200, 0, 9)], def: [side(ME, 0, 50, 0)] } as unknown as AirReport);
}
const ships = (o: Partial<Ships> = {}): Ships => ({ bb: 0, cv: 0, ca: 0, dd: 0, ss: 0, ...o });
const fleet = (nat: string, name: string, has: Partial<Ships>, sunk: Partial<Ships> = {}): SeaSide => ({ nat, fleet: name, admiral: null, ships: ships(has), sunk: ships(sunk) });
function sea(g: Game, o: Partial<SeaReport>): void {
  g.seaReports.push({ id: nextId++, turn: g.turn, zone: 0, zoneName: 'the North Sea', attNat: 'UK', defNat: ME, att: [], def: [], lines: [], aPower: 1, dPower: 1, odds: 1, level: 'win', won: true, ...o } as unknown as SeaReport);
}
const news = (g: Game, h: Partial<Headline> & Pick<Headline, 'kind' | 'text'>): void => { g.headlines.push({ turn: g.turn, week: 2, ...h }); };
const card = (g: Game, mark: ReturnType<typeof monthMark>): MonthCard => monthCard(g, mark, ME, { whole: true });
const all = (c: MonthCard): CardRow[] => [...(c.lead ? [c.lead] : []), ...c.rows];
/** Every place of the card that says it: the bands, the lead and the rows. */
const said = (c: MonthCard, re: RegExp): number => c.bands.filter((b) => re.test(b.head)).length + all(c).filter((r) => re.test(r.head)).length;

describe('a great power\'s declaration of war', () => {
  it('on him leads over a raid, and is said once; what it means for him is under it', () => {
    const g = game(), mark = monthMark(g, ME);
    raid(g, works(g));
    declareWar(g, 'SOV', ME);
    const c = card(g, mark);
    expect(c.lead).toMatchObject({ cls: 2, tag: 'WAR', tone: 'bad', kind: 'DECLARATION OF WAR', ours: ME, theirs: 'SOV', picture: 'troops' });
    expect(c.lead!.head).toMatch(/^The Soviet Union declares war on Germany/);
    expect(c.lead!.follows).toBe('Its ground borders none of yours: it can come at you only by sea, by air or across another country. You are at war with the United Kingdom and France too.');
    expect(said(c, /Soviet Union declares war/)).toBe(1);
    expect(c.rows.some((r) => r.tag === 'HIT')).toBe(true);
    // A province of his beside theirs is named.
    const beside = g.regions.find((r) => r.owner === 'POL' && r.nb.some((n) => g.regions[n]?.ctrl === 'SOV'))!;
    beside.ctrl = ME;
    const d = card(g, mark).lead!;
    expect(d.follows).toContain('Its ground borders ');
    expect(d.follows).toContain(beside.name);
    expect(d.facts[0]).toEqual({ n: '1', label: 'province of yours on its border' });
  });
  // (The same: "Britain and France stand by Greece. Its ground borders 23 of your provinces.")
  it('names whose ground it is where the headline has two countries', () => {
    const g = game(), mark = monthMark(g, ME);
    for (const x of ['UK', 'FRA']) { g.nations[ME].atWar = g.nations[ME].atWar.filter((y) => y !== x); g.nations[x].atWar = g.nations[x].atWar.filter((y) => y !== ME); }
    declareWar(g, ME, 'GRE'); // (Britain and France keep their guarantee)
    const lead = card(g, mark).lead!;
    expect(lead.head).toBe('Britain and France stand by Greece');
    expect(lead.follows).toMatch(/^The ground of (France|the United Kingdom) borders /);
  });
  it('on an ally of his leads over a raid too, and stands under a city lost in a fight', () => {
    const g = game(), mark = monthMark(g, ME);
    g.nations.HUN.align = 'axis';
    raid(g, works(g));
    declareWar(g, 'SOV', 'HUN');
    const c = card(g, mark);
    expect(c.lead).toMatchObject({ tag: 'WAR', ours: 'SOV', theirs: 'HUN' });
    expect(c.lead!.follows).toMatch(/^Hungary is on your side\. /);
    const city = works(g);
    city.ctrl = 'POL';
    land(g, city, { attNat: 'POL', defNat: ME, defLost: 9000 });
    const d = card(g, mark);
    expect(d.lead).toMatchObject({ tag: 'LOST', region: city.id });
    expect(d.bands.some((b) => b.word === 'WAR' && /Soviet Union/.test(b.head))).toBe(true);
  });
  it('his own declaration, and an ally\'s on a small country, lead nothing', () => {
    const g = game(), mark = monthMark(g, ME);
    raid(g, works(g));
    declareWar(g, ME, 'SOV');
    g.nations.HUN.align = 'axis';
    declareWar(g, 'HUN', 'LAT');
    const c = card(g, mark);
    expect(c.lead!.cls).toBe(4);
    expect(said(c, /Germany declares war|war on the Soviet Union/i)).toBeGreaterThan(0);
  });
});

describe('a country that gives in', () => {
  it('an enemy: it leads over a raid, says who is still at war with him and which corps are free', () => {
    const g = game(), mark = monthMark(g, ME);
    raid(g, works(g));
    // (To an ally of his, as Germany fell to the Soviet Union in America's war: where his own armies take the whole
    // country, his front's own story is the heavier and the fall is the band over it.)
    g.nations.ITA.align = 'axis';
    capitulate(g, 'POL', 'ITA');
    const c = card(g, mark), corps = g.corps.filter((x) => x.nat === ME && !x.dead && g.regions[x.reg].owner === 'POL').length;
    expect(c.lead).toMatchObject({ tag: 'FALLEN', tone: 'good', kind: 'CAPITULATION', ours: 'POL', theirs: null, picture: 'town', head: 'Poland capitulates to Italy' });
    expect(c.lead!.follows).toMatch(/^(No great power is at war with you now\.|Still at war with you: .+\.|.+ is the one great power still at war with you\.)/);
    if (corps) expect(c.lead!.follows).toMatch(/ of yours stands? on [A-Z][a-z]+ ground, free for another front\.$/);
    expect(said(c, /^Poland capitulates/)).toBe(1);
  });
  // (The newcomer's playtest of 26 December 2026, night round: Italy, at peace with everyone since the war began, read
  // "The Netherlands capitulates to Germany. No great power is at war with you now.")
  it('says so in plain words where he is at war with nobody himself', () => {
    const g = game(), mark = monthMark(g, ME), me = g.nations[ME];
    g.nations.ITA.align = 'axis';
    for (const x of [...me.atWar]) if (x !== 'POL') { me.atWar = me.atWar.filter((y) => y !== x); g.nations[x].atWar = g.nations[x].atWar.filter((y) => y !== ME); }
    capitulate(g, 'POL', 'ITA');
    expect(card(g, mark).lead!.follows).toMatch(/^You are at war with nobody\./);
  });
  it('an ally: the same place, in red, and the great powers still beside him', () => {
    const g = game(), mark = monthMark(g, ME);
    g.nations.HUN.align = 'axis';
    raid(g, works(g));
    if (!atWar(g, 'POL', 'HUN')) declareWar(g, 'POL', 'HUN');
    capitulate(g, 'HUN', 'POL');
    const c = card(g, mark);
    expect(c.lead).toMatchObject({ tag: 'FALLEN', tone: 'bad', ours: 'HUN' });
    expect(c.lead!.follows).toMatch(/^Hungary fights beside you no more\. /);
  });
  it('a great power\'s fall leads over a city lost in a hard fight; a small one\'s does not', () => {
    const run = (nat: string): MonthCard => {
      const g = game(), mark = monthMark(g, ME), city = works(g);
      g.nations.ITA.align = 'axis';
      for (const x of [ME, 'ITA']) if (!atWar(g, x, nat)) declareWar(g, x, nat);
      city.ctrl = 'POL';
      land(g, city, { attNat: 'POL', defNat: ME, attLost: 30000, defLost: 60000 });
      capitulate(g, nat, 'ITA');
      return card(g, mark);
    };
    expect(run('FRA').lead).toMatchObject({ tag: 'FALLEN', ours: 'FRA' });
    const small = run('DEN');
    expect(small.lead).toMatchObject({ tag: 'LOST' });
    expect(said(small, /^Denmark capitulates/)).toBe(1);
  });
});

describe('his own campaign, and a peace', () => {
  it('a campaign lost, and one won, leads over a raid; an aim does not', () => {
    const g = game();
    g.turn = 77;
    const mark = monthMark(g, ME);
    raid(g, works(g));
    news(g, { kind: 'goal', text: 'Germany\'s next aim is won: The road to Lodz.', nat: ME });
    expect(card(g, mark).lead!.cls).toBe(4);
    expect(judgeGoals(g, ME).map((x) => [x.key, x.won])).toEqual([['short', false], ['long', false]]);
    const c = card(g, mark);
    expect(c.lead).toMatchObject({ tag: 'LOST', tone: 'bad', kind: 'YOUR CAMPAIGN', head: 'Your long campaign is lost: The war history lost', follows: 'No campaign of yours is still open. The war goes on.' });
    expect(c.lead!.facts).toEqual([{ n: 'Lost', label: 'short campaign' }, { n: 'Lost', label: 'long campaign' }]);
    // The other one decided keeps its row, in the colour of a loss; the one that leads has none.
    expect(c.rows.filter((r) => r.kind === 'CAMPAIGN GOAL').map((r) => [r.line, r.tone])).toEqual([['Germany\'s next aim is won: The road to Lodz.', 'good'], ['Germany\'s short campaign is lost: Master of the continent.', 'bad']]);

    const h = game(), mark2 = monthMark(h, ME);
    raid(h, works(h));
    for (const name of ['Warsaw', 'Oslo', 'Paris']) h.byName[name].ctrl = ME;
    expect(judgeGoals(h, ME).map((x) => [x.key, x.won])).toEqual([['short', true]]);
    expect(card(h, mark2).lead).toMatchObject({ tag: 'WON', tone: 'good', head: 'Your short campaign is won: Master of the continent', follows: 'Still open: your long campaign (The war history lost). The war goes on.' });
  });
  it('a peace of his with a great power leads, and is said once though it is written under both flags', () => {
    const g = game(), mark = monthMark(g, ME), S = parley.says as unknown as Record<string, string>;
    const fill = (t: string, m: Record<string, string>): string => t.replace(/\{(\w+)\}/g, (_, k: string) => m[k] ?? '');
    const head = fill(S.peaceHead, { A: 'Britain', B: 'Germany' });
    raid(g, works(g));
    news(g, { kind: 'event', head, text: fill(S.peaceKeeps, { A: 'Britain', b: 'Germany', kept: 'Malta' }), nat: 'UK' });
    news(g, { kind: 'event', head, text: fill(S.peaceNone, { A: 'Germany', b: 'Britain' }), nat: ME });
    const c = card(g, mark);
    expect(c.lead).toMatchObject({ tag: 'PEACE', kind: 'PEACE', head: 'Peace between Britain and Germany', theirs: null });
    expect(c.lead!.follows).toBe('Germany makes peace with Britain, and no ground changes hands. France is the one great power still at war with you.');
    expect(said(c, /^Peace between/)).toBe(1);
  });
});

describe('what no such news leads over', () => {
  it('a capital lost, a front that gives way, and a fleet action lost with a battleship', () => {
    const start = () => { const g = game(), mark = monthMark(g, ME); return { g, mark, war: (): MonthCard => { declareWar(g, 'SOV', ME); return card(g, mark); } }; };
    const a = start(), berlin = a.g.regions[a.g.nations[ME].capital];
    berlin.ctrl = 'POL';
    land(a.g, berlin, { attNat: 'POL', defNat: ME, defLost: 5000 });
    const one = a.war();
    expect(one.lead).toMatchObject({ tag: 'LOST', region: berlin.id });
    expect(one.bands[0]).toMatchObject({ word: 'WAR' });

    // (His own attack on Warsaw thrown back is stamped LOST as well, and is no capital lost.)
    const w = start();
    land(w.g, w.g.regions[w.g.nations.POL.capital], { taken: false });
    expect(card(w.g, w.mark).lead).toMatchObject({ tag: 'LOST', cls: 3 });
    expect(w.war().lead).toMatchObject({ tag: 'WAR' });

    const b = start(), line = b.g.regions.filter((r) => r.owner === ME && r.ctrl === ME && !r.cap && r.nb.some((n) => b.g.regions[n]?.ctrl === 'POL')).slice(0, 5);
    for (const r of line) r.ctrl = 'POL';
    expect(b.war().lead).toMatchObject({ tag: 'LOST', kind: 'THE FRONT' });

    const c = start();
    sea(c.g, { att: [fleet('UK', 'Home Fleet', { bb: 3, dd: 6 })], def: [fleet(ME, 'High Seas Fleet', { bb: 1, dd: 4 }, { bb: 1 })] });
    expect(c.war().lead).toMatchObject({ tag: 'LOST', kind: 'FLEET ACTION' });
    // One that cost no great ship gives way to it.
    const d = start();
    sea(d.g, { att: [fleet('UK', 'Home Fleet', { bb: 3, dd: 6 })], def: [fleet(ME, 'High Seas Fleet', { bb: 1, dd: 4 }, { dd: 2 })] });
    expect(d.war().lead).toMatchObject({ tag: 'WAR' });
  });
  it('the card that opens a campaign has no lead, and the card changes nothing in the game', () => {
    const g = game(), mark = monthMark(g, ME);
    declareWar(g, 'SOV', ME);
    const before = saveGame(g);
    expect(monthCard(g, mark, ME, { opening: true, whole: true }).lead).toBeNull();
    expect(card(g, mark).lead).toMatchObject({ tag: 'WAR' });
    expect(saveGame(g)).toBe(before);
  });
});
