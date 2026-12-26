// The rows of the month's card in the player's own voice, one a place (the Pacific playtest of 24 December 2026, Japan
// played by hand from 1939 to 1946: its notes J5, J26, J27, J41, J45 and J55).
//
//   J26  the lead after an attack thrown back said "their works still stand" where the battle report said the works
//        lost a month.
//   J5   Nanchang, lost with nobody in it, was three rows, two of them in the taker's words: "LOST: The bridges over
//        the Yangtze were taken intact.", "LOST: Japanese troops tear up the railway at Nanchang as they fall back."
//   J27  Canton, a port and the supply base of seven corps, fell as "The Chinese front LOST: No battle was fought."
//   J45  one unopposed landing at Davao was four rows, the last step first.
//   and two raids on one town, or two fights for one sky, were two rows.
//   J55  "The oil has run out." came a month late, the third line at home, under a lorry strafing.
//
// The months are built as tests/month-lead-outcome-r2 builds them. Display only: the card reads the game and changes
// nothing in it.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { atWar, collapseScore, createGame, declareWar } from '../src/campaign/game';
import { monthCard, monthMark, type CardRow, type MonthCard } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { prizeOf, townName, townSize } from '../src/campaign/towns';
import type { AirReport, BattleReport, Game, Headline, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const ME = 'GER';
/** September 1939 with nobody playing, Germany at war with Poland. */
const START = ((): string => {
  const g = startOpen(createGame(25, null));
  if (!atWar(g, ME, 'POL')) declareWar(g, ME, 'POL');
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const isCity = (g: Game, r: Region): boolean => ['capital', 'city'].includes(townSize(g, r));
const fields = (g: Game): Region[] => g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL' && townSize(g, r) === 'village' && !r.port);
/** German provinces Germany holds with no city, no harbour, and no more than a factory in them. */
const home = (g: Game): Region[] => g.regions.filter((r) => r.owner === ME && r.ctrl === ME && !isCity(g, r) && !r.port && prizeOf(g, r.id, ME)?.factories === 1);
/** A German city with factories that is no capital, and no goal of Germany's. */
const works = (g: Game): Region => g.regions.find((r) => r.owner === ME && r.ctrl === ME && isCity(g, r) && !r.cap && (prizeOf(g, r.id, ME)?.factories ?? 0) > 1)!;
const hold = (who: string, ...rs: Region[]): void => { for (const r of rs) r.ctrl = who; };

let nextId = 9500;
const unit = (nat: string, men = 30000): BattleReport['attackers'][number] => ({ name: 'I Corps', nat, kind: 'inf', divs: 3, men, lost: 0, fate: '' });
function land(g: Game, at: Region, o: Partial<BattleReport> = {}): void {
  const attNat = o.attNat ?? ME, defNat = o.defNat ?? 'POL';
  g.reports.push({
    id: nextId++, turn: g.turn, week: 2, region: at.id, regionName: at.name, attNat, defNat, attackers: [unit(attNat)], defenders: [unit(defNat)],
    lines: [], aPower: 2, dPower: 1, odds: 2, level: 'win', taken: true, attLost: 1000, defLost: 2000, prisoners: 0, ...o,
  } as unknown as BattleReport);
}
/** A fight in the air over a province: 200 bombers of the attacker's, `hit` or beaten off. */
function air(g: Game, at: Region, o: Partial<AirReport> & { attLost?: number; defLost?: number }): void {
  const attNat = o.attNat ?? 'POL', defNat = o.defNat ?? ME, side = (nat: string, bmr: number, ftr: number, lost: number) => ({ nat, group: 'I Group', name: 'I Group', bmr, ftr, lostBmr: bmr ? lost : 0, lostFtr: bmr ? 0 : lost });
  const sky = o.mission === 'superiority';
  g.airReports.push({
    id: nextId++, turn: g.turn, mission: 'factories', region: at.id, zone: -1, place: at.name, attNat, defNat, lines: [], odds: 1, level: 'win', won: true, sky: true, hold: 1, result: 'Its output is down.',
    ...o, att: [side(attNat, sky ? 0 : 200, sky ? 100 : 0, o.attLost ?? 0)], def: [side(defNat, 0, 50, o.defLost ?? 0)],
  } as unknown as AirReport);
}
const news = (g: Game, h: Partial<Headline> & Pick<Headline, 'kind' | 'text'>): void => { g.headlines.push({ turn: g.turn, week: 2, ...h }); };
const order = (c: MonthCard): CardRow[] => [...(c.lead ? [c.lead] : []), ...c.rows];
const at = (c: MonthCard, r: Region): CardRow[] => order(c).filter((x) => x.region === r.id);
const card = (g: Game, mark: ReturnType<typeof monthMark>): MonthCard => monthCard(g, mark, ME, { whole: true });
const say = (r: CardRow): string => `${r.place} ${r.tag} ${r.join ? `${r.join.word} ${r.join.name}` : ''}: ${r.line}`;

describe('an attack thrown back says what the battle report says of their works (J26)', () => {
  it('a month off them, all of them, or no word', () => {
    const g = game(), mark = monthMark(g, ME), [a, b, c] = fields(g);
    const of = (r: Region): string => at(card(g, mark), r)[0].follows;
    land(g, a, { taken: false, worn: 1, works: 1.5 });
    land(g, b, { taken: false, worn: 0.6, works: 0 });
    land(g, c, { taken: false });
    expect(of(a)).toBe('The attack gained no ground, but it took a month off their works: they stand at 1.5 of 3 months.');
    expect(of(b)).toBe('The attack gained no ground, but nothing is left of their works.');
    expect(of(c)).toBe('The attack gained no ground.');
  });
});

describe('the capital of a great enemy taken, and the war goes on', () => {
  // (The late wars of 26 December 2026: Moscow fell in January 1945, and no word on the card or in GOALS said that the
  // Soviet Union fought on, or how much was left to do.)
  it('the row says how much of its will to fight is left, and no more once it has given up', () => {
    const g = game(), mark = monthMark(g, ME), seat = g.regions[g.nations.POL.capital];
    hold(ME, seat);
    land(g, seat, { taken: true, town: true });
    const line = (): string => at(card(g, mark), seat).map((r) => `${r.line} ${r.follows}`).join(' ');
    const left = Math.round(100 * (1 - collapseScore(g, 'POL') / g.nations.POL.resilience));
    expect(left).toBeGreaterThan(0);
    expect(line()).toContain(`The seat of Poland's government is in your hands. It fights on, with about ${left}% of its will to fight left.`);
    g.nations.POL.alive = false;
    expect(line()).not.toContain('It fights on');
  });
});

describe('one row a place that changed hands without a battle, in his own voice (J5 and J27)', () => {
  it('lost with nobody in it: one row, with its bridges and its railway in it', () => {
    const g = game(), mark = monthMark(g, ME), [x] = home(g);
    hold('POL', x);
    news(g, { kind: 'battle', arm: 'land', text: `Polish troops seize the bridges over the Oder at ${x.name} before they can be blown.`, nat: 'POL', won: 'POL', lost: ME, region: x.id });
    news(g, { kind: 'battle', arm: 'land', text: `German troops tear up the railway at ${x.name} as they fall back.`, nat: ME, won: 'POL', lost: ME, region: x.id });
    const c = card(g, mark);
    expect(at(c, x).map(say)).toEqual([`${x.name} LOST to Poland: Lost without a battle: no corps of yours stood there. Polish troops took the Oder bridges intact. The railway there was torn up first. Its factory is lost to you.`]);
    expect(c.lead).toMatchObject({ head: `${x.name} is lost to Poland` });
  });
  it('taken the same way: his own troops have the bridges', () => {
    const g = game(), mark = monthMark(g, ME), [a] = fields(g);
    hold(ME, a);
    news(g, { kind: 'battle', arm: 'land', text: `German troops seize the bridges over the Warta at ${a.name} before they can be blown.`, nat: ME, won: ME, lost: 'POL', region: a.id });
    expect(at(card(g, mark), a).map(say)).toEqual([`${a.name} WON from Poland: Taken without a battle. Your troops took the Warta bridges intact.`]);
  });
  // (The night playtest of 26 December 2026: "British troops took the Awash bridges intact. The Blue Nile and Awash bridges were blown first.")
  it('two crossings of one river, one blown and one taken, are told in one sentence that agrees with itself', () => {
    const g = game(), mark = monthMark(g, ME), [x] = home(g);
    hold('POL', x);
    news(g, { kind: 'battle', arm: 'land', text: `Polish troops seize the bridges over the Oder at ${x.name} before they can be blown.`, nat: 'POL', won: 'POL', lost: ME, region: x.id });
    for (const river of ['Oder', 'Warta']) news(g, { kind: 'battle', arm: 'land', text: `German troops blow the bridges over the ${river} at ${x.name} as Polish forces reach the river.`, nat: ME, won: 'POL', lost: ME, region: x.id });
    expect(at(card(g, mark), x).map(say)[0]).toContain('The Warta bridges were blown first. Some of the Oder bridges were blown first; Polish troops took the others intact.');
  });
  it('ground its people took back is told in their words, once', () => {
    const g = game(), mark = monthMark(g, ME), [x, y, z] = home(g);
    hold('POL', x, y, z);
    news(g, { kind: 'battle', arm: 'land', text: `Polish guerrillas take back ${x.name} and ${y.name}: none of your troops had stood there or next door for three months.`, nat: 'POL', won: 'POL', lost: ME, region: x.id });
    const rows = order(card(g, mark));
    expect(rows.map((r) => `${r.place}: ${r.line} ${r.figures[0].n}`)).toEqual([
      `${x.name}: Polish guerrillas take back ${x.name} and ${y.name}: none of your troops had stood there or next door for three months. 2`,
      `${z.name}: Lost without a battle: no corps of yours stood there. Its factory is lost to you. 1`]);
  });
  it('a city lost with two open provinces is named, with its factories; the count names the others', () => {
    const g = game(), mark = monthMark(g, ME), city = works(g), [x, y] = home(g);
    hold('POL', city, x, y);
    const c = card(g, mark), n = prizeOf(g, city.id, ME)!.factories;
    expect(c.lead).toMatchObject({ region: city.id, tag: 'LOST', head: `${city.name} is lost to Poland`, picture: 'town' });
    expect(c.lead!.line).toBe(`Lost without a battle: no corps of yours stood there. Its ${n} factories are lost to you.`);
    const front = c.rows.find((r) => r.place === 'The Polish front')!;
    expect([`Lost without a battle: ${x.name} and ${y.name}.`, `Lost without a battle: ${y.name} and ${x.name}.`]).toContain(front.line);
    expect(front.figures).toEqual([{ n: '2', label: 'provinces' }]);
  });
  it('never says nobody stood there where troops of his laid down their arms, or a battle of an ally was fought', () => {
    const g = game(), mark = monthMark(g, ME), [x, y] = home(g);
    hold('POL', x);
    news(g, { kind: 'battle', arm: 'land', text: `Cut off and out of supply, III Corps lays down its arms at ${x.name}.`, nat: ME, lost: ME, region: x.id });
    expect(at(card(g, mark), x).map((r) => r.line)).toContain('Lost without a battle. Its factory is lost to you.');
    const h = game(), m2 = monthMark(h, ME), y2 = h.regions[y.id];
    hold('POL', y2);
    land(h, y2, { attNat: 'POL', defNat: 'HUN' });
    expect(at(card(h, m2), y2).map((r) => r.line)).toEqual(['Lost without a battle. Its factory is lost to you.']);
  });
  it('a corps hit on its crossing heads the card in whole words (America, September 1941: "... to enemy ships and aircraft on the…")', () => {
    const g = game(), mark = monthMark(g, ME), [x] = home(g);
    news(g, { kind: 'battle', arm: 'sea', text: 'XVII Corps loses 813 men to enemy ships and aircraft on the crossing to Wales.', nat: ME, lost: ME, region: x.id });
    const lead = card(g, mark).lead!;
    expect(lead.head).toBe('XVII Corps loses 813 men on the crossing to Wales');
    expect(lead.line).toContain('to enemy ships and aircraft');
  });
  // (America, August 1942: "San Francisco LOST", in red, over a corps hit on its way there; and in April five such rows, one a corps.)
  it('and the harbour it went to is not lost: one row at sea for all of a country\'s corps hit on their way, an ally\'s with whose they are', () => {
    const g = game(), mark = monthMark(g, ME), [x, y] = home(g), hit = (who: string, men: string, r: Region, nat = ME): void => news(g, { kind: 'battle', arm: 'sea', text: `${who} loses ${men} men to enemy ships and aircraft on the crossing to ${r.name}.`, nat, lost: nat, region: r.id });
    hit('XX Corps', '817', x); hit('XXI Corps', '1,861', y); hit('XXII Corps', '861', y); hit('II Corps', '1,484', x, 'ITA');
    const rows = card(g, mark).rows.filter((r) => /on the crossing/.test(r.line)).concat([card(g, mark).lead!].filter((r) => /on the crossing/.test(r?.line ?? '')));
    expect(rows.map((r) => `${r.place} ${r.tag}: ${r.line}`).sort()).toEqual([
      'At sea HIT: Italian II Corps loses 1,484 men to enemy ships and aircraft on the crossing to ' + `${x.name}.`,
      'At sea HIT: Three corps lose 3,539 men to enemy ships and aircraft on the crossings to ' + `${y.name} and ${x.name}.`]);
  });
  it('a town a campaign of his asks for says so as it falls', () => {
    const g = game(), warsaw = g.byName['Warsaw'];
    hold(ME, warsaw);
    const mark = monthMark(g, ME);
    hold('POL', warsaw);
    const line = at(card(g, mark), warsaw)[0].line;
    expect(line).toMatch(/^Lost without a battle: no corps of yours stood there\./);
    expect(line).toMatch(/ Your (short|long|bold) campaign asks for it\.$/);
  });
  it('the cabinet\'s yes is one row, not one a country with "No battle was fought"', () => {
    const g = game(), mark = monthMark(g, 'SOV');
    const baltic = g.regions.filter((r) => ['EST', 'LAT', 'LIT'].includes(r.owner));
    expect(baltic.length).toBeGreaterThan(3);
    hold('SOV', ...baltic);
    news(g, { kind: 'event', text: 'Our troops entered Estonia, Latvia and Lithuania.', nat: 'SOV' });
    const c = monthCard(g, mark, 'SOV', { whole: true });
    expect(order(c).filter((r) => r.cls === 3).map((r) => `${r.place} ${r.tag}: ${r.line} ${r.figures[0].n}`)).toEqual([
      `Estonia, Latvia and Lithuania WON: Your troops marched in on your order to the cabinet. No shot was fired. ${baltic.length}`]);
  });
  it('a landing by a friend is not "against" the friend', () => {
    const g = game(), mark = monthMark(g, ME), [x] = home(g);
    g.nations.HUN.align = 'axis';
    news(g, { kind: 'battle', arm: 'land', text: `Hungarian troops land at ${x.name} from the sea.`, nat: 'HUN', won: 'HUN', lost: 'POL', region: x.id });
    expect(at(card(g, mark), x)[0]).toMatchObject({ theirs: 'POL', join: { word: 'against', name: 'Poland' } });
  });
});

describe('one landing, one row, its steps in the order they were taken (J45)', () => {
  it('landed, closed round the town, and the gates opened', () => {
    const g = game(), mark = monthMark(g, ME);
    const beach = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && r.port)!;
    hold(ME, beach);
    // (The rules write the lines from the inside out: the town before the landing that took it.)
    const by = { kind: 'battle' as const, arm: 'land' as const, nat: ME, won: ME, lost: 'POL', region: beach.id };
    news(g, { ...by, text: `German troops close round ${beach.name}: the town is under siege, with only its guard inside.` });
    news(g, { ...by, text: `${beach.name} opens its gates to German troops without a fight.` });
    news(g, { ...by, nat: 'POL', text: `${beach.name} falls to German forces.` });
    news(g, { ...by, text: `German troops land at ${beach.name} from the sea.` });
    const rows = at(card(g, mark), beach);
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ tag: 'WON', head: `${beach.name} is taken from the sea`, line: 'Your troops landed from the sea and closed round the town, which opened its gates without a fight.' });
  });
});

describe('bridges seized on ground that is not his own (J5)', () => {
  it('a loss says who took them; a win keeps its words', () => {
    const g = game(), mark = monthMark(g, ME), [a, b] = fields(g);
    news(g, { kind: 'battle', arm: 'land', text: `Polish troops seize the bridges over the Vistula at ${a.name} before they can be blown.`, nat: 'POL', won: 'POL', lost: ME, region: a.id });
    news(g, { kind: 'battle', arm: 'land', text: `German troops seize the bridges over the San at ${b.name} before they can be blown.`, nat: ME, won: ME, lost: 'POL', region: b.id });
    const c = card(g, mark);
    expect(at(c, a).map((r) => [r.tag, r.line])).toEqual([['LOST', 'Polish troops took the bridges over the Vistula intact.']]);
    expect(at(c, b).map((r) => [r.tag, r.line])).toEqual([['WON', 'The bridges over the San were taken intact.']]);
  });
});

describe('one row a place and kind in the air and at sea', () => {
  it('two raids on one town that hit: one row, the losses added', () => {
    const g = game(), mark = monthMark(g, ME), city = works(g);
    air(g, city, { mission: 'night', attLost: 3 });
    air(g, city, { mission: 'night', attLost: 4 });
    const rows = at(card(g, mark), city);
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ tag: 'HIT', tone: 'bad', line: 'Their bombers hit its factories by night in two raids.', head: `${city.name} is bombed twice`, figures: [{ n: '7', label: 'shot down' }] });
    expect(rows[0].facts.map((f) => `${f.n} ${f.label}`)).toEqual(['400 aircraft came', '0 lost', '7 of theirs shot down']);
  });
  it('his own raids, one beaten off: both results in the line', () => {
    const g = game(), mark = monthMark(g, ME), [a] = fields(g);
    air(g, a, { attNat: ME, defNat: 'POL', attLost: 3 });
    air(g, a, { attNat: ME, defNat: 'POL', attLost: 9, won: false });
    const rows = at(card(g, mark), a);
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ tag: 'HIT', tone: 'good', line: 'One of two raids hit its factories; the other was beaten off.', figures: [{ n: '12', label: 'bombers lost' }] });
  });
  it('the raids on his factories in a month are one row from three places on, and his own stay a row each (25 December 2026)', () => {
    const g = game(), mark = monthMark(g, ME), towns = g.regions.filter((r) => r.owner === ME && r.ctrl === ME && (prizeOf(g, r.id, ME)?.factories ?? 0) > 0).slice(0, 5), [a] = fields(g);
    const name = (r: Region): string => (r.name === 'Ruhr' ? 'the Ruhr' : r.name);
    land(g, a, { attLost: 40000, defLost: 60000 });
    air(g, towns[0], { mission: 'night', attLost: 1 });
    air(g, towns[1], { mission: 'night', attLost: 2 });
    // Two places: a row each, as before.
    expect(order(card(g, mark)).filter((r) => r.sign === 'bmr').map((r) => r.region).sort()).toEqual([towns[0].id, towns[1].id].sort());
    air(g, towns[2], { mission: 'night', attLost: 9 });
    air(g, towns[3], { mission: 'night', attLost: 5 });
    air(g, towns[4], { mission: 'night', attLost: 30, won: false });
    for (const r of fields(g).slice(1, 5)) air(g, r, { attNat: ME, defNat: 'POL', attLost: 3 });
    const rows = order(card(g, mark)).filter((r) => r.sign === 'bmr');
    expect(rows.filter((r) => r.tone === 'good')).toHaveLength(4);
    const one = rows.filter((r) => r.tone === 'bad');
    expect(one).toHaveLength(1);
    expect(one[0]).toMatchObject({ place: 'Five provinces', tag: 'HIT', region: towns[2].id, figures: [{ n: '47', label: 'shot down' }],
      line: `Their bombers hit factories in ${name(towns[2])}, ${name(towns[3])}, ${name(towns[1])} and ${name(towns[0])} by night. They were beaten off over ${name(towns[4])}.` });
    // It opens the report of the heaviest raid that hit.
    expect(one[0].report).toEqual({ type: 'air', id: g.airReports.find((r) => r.region === towns[2].id)!.id });
  });
  it('his own raids on factories are one row where his air staff flies them, and a row each where he does (25 December 2026)', () => {
    const g = game(), mark = monthMark(g, ME), [a, ...rest] = fields(g), name = (r: Region): string => r.name;
    land(g, a, { attLost: 40000, defLost: 60000 });
    rest.slice(0, 5).forEach((r, i) => air(g, r, { attNat: ME, defNat: 'POL', mission: 'night', attLost: [2, 9, 5, 1, 30][i], won: i < 4 }));
    const mine = (): ReturnType<typeof order> => order(card(g, mark)).filter((r) => r.sign === 'bmr');
    // (The game is his from here: staffs serve the player only.)
    g.flags.open = 1; g.human = ME;
    setDesk(g, 'air', false);
    expect(mine()).toHaveLength(5);
    setDesk(g, 'air', true);
    const rows = mine();
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ place: 'Five provinces', tag: 'HIT', tone: 'good', region: rest[1].id, figures: [{ n: '47', label: 'bombers lost' }],
      line: `Your bombers hit factories in ${name(rest[1])}, ${name(rest[2])}, ${name(rest[0])} and ${name(rest[3])} by night. They were beaten off over ${name(rest[4])}.` });
    expect(rows[0].facts.map((f) => `${f.n} ${f.label}`)).toEqual(['1,000 aircraft flew', '47 lost', '0 of theirs shot down']);
    expect(rows[0].report).toEqual({ type: 'air', id: g.airReports.find((r) => r.region === rest[1].id)!.id });
    expect(rows[0].theirs).toBe('POL');
    // Where one of them struck another country, the one row flies nobody's flag ("Lyon, Krakow and Warsaw" stood under
    // "against France" alone; the screens' check of 26 December 2026).
    air(g, fields(g)[6], { attNat: ME, defNat: 'FRA', mission: 'night', attLost: 1 });
    const both = mine();
    expect(both).toHaveLength(1);
    expect(both[0]).toMatchObject({ place: 'Six provinces', theirs: null });
    expect(both[0].join).toBeUndefined();
  });
  // (Three German wars of 43 months: 27 cards were headed by one raid that had stopped 0.1% of the country's production.)
  it('a small raid heads the card the first time, and leaves the head to other news while such raids go on (25 December 2026)', () => {
    const lead = (before: number | null, share: string, more = '', attLost = 5, alone = false): string => {
      const g = game(), city = works(g), [field] = fields(g), result = `The bombing stopped 4% of its output for a month: ${share} of German production.`;
      g.turn = 12;
      if (before !== null) { air(g, city, { mission: 'night', result }); g.airReports[g.airReports.length - 1].turn = g.turn - before; }
      const mark = monthMark(g, ME);
      air(g, city, { mission: 'night', attLost, result: result + more });
      // (A raid on an airfield by fewer aircraft: lighter news.)
      if (!alone) air(g, field, { attNat: ME, defNat: 'POL', mission: 'airfield', attLost: 1, result: 'The airfield is out of use.' });
      return card(g, mark).lead!.picture!;
    };
    expect(lead(null, '0.1%')).toBe('factories');
    expect(lead(4, '0.1%')).toBe('factories');
    expect(lead(1, '0.1%')).toBe('airfield');
    expect(lead(3, 'less than 0.1%')).toBe('airfield');
    // What it did, or what it cost, makes it a story again; and it heads a month that has nothing else.
    expect(lead(1, '1.4%')).toBe('factories');
    expect(lead(1, '0.1%', ' A factory was wrecked outright: it earns nothing until engineers rebuild it.')).toBe('factories');
    expect(lead(1, '0.1%', '', 180)).toBe('factories');
    expect(lead(1, '0.1%', '', 5, true)).toBe('factories');
  });
  it('a day like it at that place in the three months before leaves the head to other news, or says how often (25 December 2026)', () => {
    const lead = (before: number[], alone = false, sunk = {}): { head: string; place: string } => {
      const g = game(), city = works(g), [field] = fields(g), none = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0, tp: 0 };
      g.turn = 12;
      const shell = (turn: number, lost = {}): void => {
        g.shoreReports.push({ id: nextId++, turn, nat: 'UK', fleet: 'the Home Fleet', admiral: null, ships: { ...none, bb: 2 }, sunk: { ...none, ...lost }, region: city.id, place: city.name, zone: 0, defNat: ME, what: 'troops', divs: 2, output: 0, result: 'The troops take cover.' } as unknown as Game['shoreReports'][number]);
      };
      for (const n of before) shell(g.turn - n);
      const mark = monthMark(g, ME);
      shell(g.turn, sunk);
      if (!alone) air(g, field, { attNat: ME, defNat: 'POL', mission: 'airfield', attLost: 1, result: 'The airfield is out of use.' });
      const { head, place } = card(g, mark).lead!;
      return { head: head.replace(place, 'X'), place: place === city.name ? 'shelled' : 'other' };
    };
    // The first such day leads, and one after a pause.
    expect(lead([], true)).toEqual({ head: 'X is shelled from the sea', place: 'shelled' });
    expect(lead([4], true)).toEqual({ head: 'X is shelled from the sea', place: 'shelled' });
    // While such days go on, other news with a picture goes before them ...
    expect(lead([1]).place).toBe('other');
    expect(lead([3]).place).toBe('other');
    // ... but not where a great ship was sunk there.
    expect(lead([1], false, { bb: 1 }).place).toBe('shelled');
    // And a month that brought nothing else says how often it was.
    expect(lead([2], true).head).toBe('X is shelled from the sea again');
    expect(lead([1], true).head).toBe('X is shelled from the sea again');
    expect(lead([1, 2], true).head).toBe('X is shelled from the sea, the third month running');
    expect(lead([1, 2, 3, 4, 6], true).head).toBe('X is shelled from the sea, the fifth month running');
  });
  it('a siege that is broken at the same town within three months is raised again (the late wars, 26 December 2026)', () => {
    const lead = (before: number[], theirs = true): string => {
      const g = game(), city = works(g);
      g.turn = 12;
      const relief = (turn: number, attNat: string): void => { land(g, city, { attNat, defNat: attNat === ME ? 'POL' : ME, relief: true, taken: true, town: true }); g.reports[g.reports.length - 1].turn = turn; };
      for (const n of before) relief(g.turn - n, theirs ? 'POL' : ME);
      const mark = monthMark(g, ME);
      relief(g.turn, 'POL');
      return card(g, mark).lead!.head.replace(city.name, 'X');
    };
    expect(lead([])).toBe('The siege of X is raised');
    expect(lead([4])).toBe('The siege of X is raised');
    expect(lead([2])).toBe('The siege of X is raised again');
    expect(lead([1, 2])).toBe('The siege of X is raised, the third month running');
    // (his own men set free there before is another story)
    expect(lead([1], false)).toBe('The siege of X is raised');
  });
  // (The newcomer's playtest of 26 December 2026, finds D4 and D7.)
  it('from the ninth month on a day like it says only "again"', () => {
    const g = game(), city = works(g), none = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0, tp: 0 };
    g.turn = 20;
    const shell = (turn: number, sunk = {}): void => { g.shoreReports.push({ id: nextId++, turn, nat: 'UK', fleet: 'the Home Fleet', admiral: null, ships: { ...none, bb: 2 }, sunk: { ...none, ...sunk }, region: city.id, place: city.name, zone: 0, defNat: ME, what: 'troops', divs: 2, output: 0, result: 'They lost men.' } as unknown as Game['shoreReports'][number]); };
    for (let n = 1; n <= 8; n++) shell(g.turn - n);
    const mark = monthMark(g, ME);
    shell(g.turn);
    expect(card(g, mark).lead!.head.replace(city.name, 'X')).toBe('X is shelled from the sea again');
    // And the same fleet there twice in the month is one row, which keeps the day that cost ships.
    expect(at(card(g, mark), city).map((r) => r.line)).toEqual(['The Home Fleet shelled the troops ashore.']);
    shell(g.turn, { ca: 1 });
    const [row, ...more] = at(card(g, mark), city);
    expect([more.length, row.line, row.figures]).toEqual([0, 'The Home Fleet shelled the troops ashore twice.', [{ n: '1', label: expect.stringMatching(/ sunk$/) }]]);
    shell(g.turn);
    expect(at(card(g, mark), city).map((r) => r.line)).toEqual(['The Home Fleet shelled the troops ashore three times.']);
  });
  it('where every raid of the month is an old one, the place told of least leads', () => {
    const g = game(), [a, b] = fields(g), raid = (r: Region, turn: number): void => { air(g, r, { attNat: ME, defNat: 'POL', mission: 'airfield', attLost: 1, result: 'The airfield is out of use.' }); g.airReports[g.airReports.length - 1].turn = turn; };
    g.turn = 12;
    for (const n of [1, 2, 3]) raid(a, g.turn - n);
    raid(b, g.turn - 1);
    const mark = monthMark(g, ME);
    raid(a, g.turn); raid(b, g.turn);
    expect(card(g, mark).lead!.region).toBe(b.id);
  });
  it('an attack thrown back does not head a month he has mostly won, where a win of half its weight can', () => {
    const lead = (wins: number, men = 9000, price = 40000): string => {
      const g = game(), mark = monthMark(g, ME), all = fields(g), far = all[all.length - 1];
      land(g, far, { taken: false, attLost: price, defLost: 3000 });
      for (const r of all.slice(0, wins)) { land(g, r, { attLost: 1000, defLost: men }); hold(ME, r); }
      return card(g, mark).lead!.tag;
    };
    expect([lead(0), lead(1), lead(3)]).toEqual(['LOST', 'LOST', 'WON']);
    // Three small wins do not hide a bloody defeat.
    expect(lead(3, 200, 150000)).toBe('LOST');
  });
  it('a heavy ship sunk by his own submarines is told as their work (25 December 2026)', () => {
    const sunk = (won?: string): CardRow | undefined => {
      const g = game(), mark = monthMark(g, ME);
      if (!atWar(g, ME, 'UK')) declareWar(g, ME, 'UK');
      news(g, { kind: 'battle', arm: 'sea', text: 'A submarine torpedoes and sinks a carrier of the Home Fleet in the North Sea: the fleet has too few destroyers to screen its heavy ships.', nat: 'UK', ...(won ? { won } : {}), lost: 'UK' });
      return order(card(g, mark)).find((r) => r.tag === 'SUNK');
    };
    expect(sunk(ME)).toMatchObject({ tone: 'good', head: 'Your submarines sink a carrier', line: 'Your submarines torpedoed a carrier of the Home Fleet.', figures: [{ n: '1', label: 'carrier sunk' }] });
    // Another country's boats, and it is news of elsewhere, no row of his.
    expect(sunk()).toBeUndefined();
  });
  it('a sky won and then lost is lost, whoever flew at whom', () => {
    const g = game(), mark = monthMark(g, ME), [a, b] = fields(g);
    air(g, a, { mission: 'superiority', attNat: ME, defNat: 'POL', attLost: 5, defLost: 8 });
    air(g, a, { mission: 'superiority', attNat: 'POL', defNat: ME, attLost: 2, defLost: 6 });
    air(g, b, { mission: 'superiority', attNat: ME, defNat: 'POL', attLost: 1 });
    air(g, b, { mission: 'superiority', attNat: ME, defNat: 'POL', attLost: 2 });
    const c = card(g, mark);
    expect(at(c, a).map((r) => `${r.place} ${r.tag}: ${r.line} ${r.figures[0].n} ${r.figures[0].label}`)).toEqual([`The sky over ${a.name} LOST: Won at first and lost again in the month: their fighters hold the sky there. 11 aircraft lost`]);
    expect(at(c, b).map((r) => `${r.tag}: ${r.line}`)).toEqual(['WON: Your fighters won both fights and hold the sky there.']);
  });
  it('a raid on the factories and a raid on the rail yard stay two rows', () => {
    const g = game(), mark = monthMark(g, ME), city = works(g);
    air(g, city, {});
    air(g, city, { mission: 'bomb', result: `The railway through ${city.name} is cut: no train runs until engineers relay it.` });
    expect(at(card(g, mark), city)).toHaveLength(2);
  });
  it('a raid is told as what it went for: the railway, the airfield, the fieldworks (25 December 2026)', () => {
    const g = game(), mark = monthMark(g, ME), [a, b, c, d] = fields(g).filter((r) => r.name !== 'Ruhr');
    air(g, a, { attNat: ME, defNat: 'POL', mission: 'bomb', result: `The railway through ${a.name} is cut: no train runs until engineers relay it.` });
    air(g, b, { attNat: ME, defNat: 'POL', mission: 'bomb', result: `The bombs fell on the rail yards of ${b.name}, but the line still runs.` });
    air(g, c, { attNat: ME, defNat: 'POL', mission: 'airfield', result: 'The airfield is out of use.' });
    air(g, d, { mission: 'line', attNat: 'POL', defNat: ME, result: 'The bombing took a month off the fieldworks.' });
    const month = card(g, mark), say = (r: Region): string[] => order(month).filter((x) => x.region === r.id).map((x) => `${x.picture} | ${x.head} | ${x.line}`);
    expect(say(a)[0]).toMatch(/^rail-yard \| .+ rail yard is bombed \| [\d,]+ bombers cut the railway there\.$/);
    expect(say(b)[0]).toMatch(/^rail-yard \| .+ rail yard is bombed \| [\d,]+ bombers bombed the rail yard\. The line still runs\.$/);
    expect(say(c)[0]).toMatch(new RegExp(`^airfield \\| The airfield at ${c.name} is bombed \\| [\\d,]+ bombers hit the airfield there\\.$`));
    expect(say(d)).toEqual([`fieldworks | The fieldworks at ${d.name} are bombed | Their bombers broke up the fieldworks there.`]);
  });
  // (The Soviet card of August 1942: "Tula LOST: Germany's spring offensive towards Tula is over." Tula had fallen in May.)
  it("the end of the enemy's main effort says what it came to, and is no loss of the month", () => {
    const told = (what: string, won: boolean): string => {
      const g = game(), mark = monthMark(g, ME), [a] = home(g);
      news(g, { kind: 'event', arm: 'land', nat: 'POL', region: a.id, won: won ? 'POL' : ME, lost: won ? ME : 'POL', text: `Poland's spring offensive towards ${a.name} is over. ${what}` });
      return order(card(g, mark)).filter((x) => x.region === a.id).map((x) => `${x.tag} | ${x.tone} | ${x.line.replace(a.name, 'X')}`).join();
    };
    expect(told('It took four provinces, and the staff that planned it will be looking for the next place.', true)).toBe("OVER | plain | Poland's spring offensive towards X is over: it took four provinces.");
    expect(told('The line held, and the staff that planned it will be looking for another place.', false)).toBe("HELD | good | Poland's spring offensive towards X is over: the line held.");
  });
  it('a far fight for a sky in which nobody lost a machine is no news of elsewhere', () => {
    const g = game(), mark = monthMark(g, ME), [a, b] = fields(g);
    news(g, { kind: 'battle', arm: 'air', text: `1ª Brigata Aerea fights for the sky over ${a.name}: 0 British aircraft destroyed, 0 aircraft lost. The Italian air force now holds the sky there.`, nat: 'ITA', region: a.id });
    news(g, { kind: 'battle', arm: 'air', text: `No. 3 Group bombs ${b.name}.`, nat: 'UK', region: b.id });
    const c = card(g, mark);
    expect(c.elsewhere.map((x) => x.nat)).toEqual(['UK']);
    expect(c.more).toBe(1);
  });
  it('raids on troops at three places or more are one row too', () => {
    const g = game(), mark = monthMark(g, ME), [a, ...rest] = fields(g).filter((r) => r.name !== 'Ruhr');
    land(g, a, { attLost: 40000, defLost: 60000 });
    rest.slice(0, 3).forEach((r, i) => air(g, r, { mission: 'ground', attLost: 9 - i }));
    const rows = order(card(g, mark)).filter((r) => r.sign === 'bmr');
    expect(rows.map((r) => [r.place, r.line])).toEqual([['Three provinces', `Their bombers struck the troops in ${rest[0].name}, ${rest[1].name} and ${rest[2].name}.`]]);
  });
  it('two submarines sunk in one sea by two countries are one row of two', () => {
    const g = game(), mark = monthMark(g, ME);
    news(g, { kind: 'battle', arm: 'sea', text: 'Polish aircraft sink 1 German submarine in the Baltic Sea.', nat: 'POL', won: 'POL', lost: ME });
    news(g, { kind: 'battle', arm: 'sea', text: 'British aircraft sink 1 German submarine in the Baltic Sea.', nat: 'UK', won: 'UK', lost: ME });
    const rows = order(card(g, mark)).filter((r) => r.tag === 'SUNK');
    expect(rows).toHaveLength(1);
    expect(rows[0].figures).toEqual([{ n: '2', label: 'submarines lost' }]);
    expect(rows[0].line).toBe('Polish aircraft sink 1 German submarine. British aircraft sink 1 German submarine.');
  });
});

describe('a new corps is told once (Sweden, January 1940; 25 December 2026)', () => {
  it('as a delivery, where it stands now, and the plain sentence is not said again; one that tells more is', () => {
    const month = (told: string) => {
      const g = game(), c = g.corps.find((x) => x.nat === ME && !x.dead)!, [formed, stands] = home(g), mark = monthMark(g, ME);
      c.name = 'XCIX Corps'; c.reg = stands.id;
      mark.orders.push({ id: 987654, what: 'corps', label: 'infantry corps', plural: 'infantry corps', mark: 'inf', name: c.name, region: formed.id, unit: true });
      news(g, { kind: 'info', text: told.replace('@', formed.name), nat: ME, region: formed.id });
      const m = card(g, mark);
      return { ready: m.home.filter((x) => / ready$/.test(x.text)).map((x) => `${x.count} ${x.text}, ${x.place}`), said: m.also.filter((x) => /XC(?:IX|VIII) Corps/.test(x)), stands: townName(stands) };
    };
    const plain = month('XCIX Corps has finished forming at @ and is ready for orders.');
    expect(plain.ready).toEqual([`1 infantry corps ready, ${plain.stands}`]);
    expect(plain.said).toEqual([]);
    expect(month('XCIX Corps has finished forming at @, the nearest place with room to Batavia, and is ready for orders.').said).toHaveLength(1);
    expect(month('XCIX Corps has finished forming at @ and is ready for orders. Veterans of I Corps are in its ranks.').said).toHaveLength(1);
    expect(month('XCVIII Corps has finished forming at @ and is ready for orders.').said).toHaveLength(1); // (no delivery names it)
  });
});

describe('an empty store is the first line at home, every month it is empty (J55)', () => {
  const RAN = 'The oil has run out. Only 50% of what the forces need came in this month: tanks, aircraft and ships are short of fuel. Click OIL at the top of the screen to see where it comes from and what is stopping it.';
  /** Germany's stores as they stand, and two lines of news that stood before the oil's. */
  const stores = (oil: number, oilMet: number, sup = 10, supMet = 1) => {
    const g = game(), mark = monthMark(g, ME);
    g.nations[ME].res = { oil, sup, oilMet, supMet };
    news(g, { kind: 'info', text: 'Enemy fighters strafe the lorries near Warsaw.', nat: ME });
    news(g, { kind: 'info', text: 'The 3rd Division has landed at Memel.', nat: ME });
    return { g, mark };
  };
  it('the month it runs dry with the need still met, the month it bites, and the months after', () => {
    // June 1943 in Japan's war: nothing left, 99.6% of the need met, and the rules write no news of it yet.
    let { g, mark } = stores(0, 0.9963);
    let c = card(g, mark);
    expect(c.dry).toBe(1);
    expect(c.also[0]).toBe('The oil has run out: from now on the forces have only what comes in each month.');
    expect(c.also).toHaveLength(3);
    // July: the rules' own line falls here, and is not said twice.
    ({ g, mark } = stores(0, 0.503));
    news(g, { kind: 'info', text: RAN, nat: ME });
    c = card(g, mark);
    expect(c.also.filter((t) => /oil/.test(t))).toEqual(['The oil has run out: only 50% of what the forces need came in this month.']);
    expect(c.also[0]).toMatch(/^The oil has run out/);
    expect(c.alsoFull[0]).toBe(RAN);
    // August: no news of it at all, and the line stands.
    ({ g, mark } = stores(0, 0.61));
    expect(card(g, mark).also[0]).toBe('The oil has run out: only 61% of what the forces need came in this month.');
  });
  it('supplies the same, both together, and neither where there is a store or no books are kept', () => {
    let { g, mark } = stores(0, 0.4, 0, 0.72);
    expect(card(g, mark).also.slice(0, 2)).toEqual(['The oil has run out: only 40% of what the forces need came in this month.', 'The depots are empty: only 72% of the supplies the nation needs came in this month.']);
    // (The browser's narrow box says it short.)
    expect(monthCard(g, mark, ME).also.slice(0, 2)).toEqual(['The oil has run out.', 'The depots are empty.']);
    ({ g, mark } = stores(3, 1));
    expect([card(g, mark).dry, card(g, mark).also[0]]).toEqual([undefined, 'Enemy fighters strafe the lorries near Warsaw.']);
    delete g.nations[ME].res;
    expect(card(g, mark).dry).toBeUndefined();
    expect(g.nations[ME].res).toBeUndefined(); // (the card reads the books and opens none)
  });
  it('in the 3D game\'s card it stands before what was delivered', () => {
    const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
    const text = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel3-sov-dec1941.save.json', import.meta.url), 'utf8') as string;
    const g = loadGame(text)!;
    g.nations.SOV.res!.oil = -1e6; // (no month brings that much in: the store stands at nothing when it ends)
    TC.load(saveGame(g));
    const home = TC.endMonth().month.home as { text: string; count: string }[];
    expect(home[0].text).toMatch(/^The oil has run out: only \d+% of what the forces need came in this month\.$/);
    expect(home.filter((x) => /oil has run out/.test(x.text))).toHaveLength(1);
    expect(home.slice(1).some((x) => x.count)).toBe(true);
  }, 120000);
});

// (A Soviet war of twelve months, read month by month on 25 December 2026: "The German dummy army at Kaluga is seen
// through" and its like headed the card in eight of them, in six and seven of a German and a Japanese war's fourteen.)
describe('a dummy army of the enemy that is found out', () => {
  type News = Partial<Headline> & Pick<Headline, 'kind' | 'text'>;
  const said = (at: string, by: string): News => ({ kind: 'info', nat: ME, head: `The Polish dummy army ${at} is seen through`, text: `Agent ${by}, watching that ground, has seen through the Polish dummy army ${at}: the 3 corps your forward posts reported were rubber tanks.` });
  /** The card of a month with these found out in it, after others so many months ago. */
  const months = (now: News[], before: number[]): MonthCard => {
    const g = game();
    g.turn = 12;
    for (const t of before) { news(g, said('at Lodz', 'Early')); g.headlines[g.headlines.length - 1].turn = g.turn - t; }
    const mark = monthMark(g, ME);
    for (const h of now) news(g, h);
    return card(g, mark);
  };
  const band = (c: MonthCard): string[] => c.bands.filter((b) => /dummy army/.test(b.head)).map((b) => b.head);

  it('is a band the first time in half a year, and a line at home after that, whole in its card', () => {
    const one = [said('at Kutno', 'Kestrel')];
    expect(band(months(one, []))).toEqual(['The Polish dummy army at Kutno is seen through']);
    expect(band(months(one, [7]))).toHaveLength(1);
    const c = months(one, [6, 2]);
    expect(band(c)).toEqual([]);
    expect(c.also).toContain('The Polish dummy army at Kutno is seen through.');
    expect(c.alsoFull.join(' ')).toContain('Agent Kestrel, watching that ground');
  });
  it('and several in one month are one band and one line', () => {
    const two = [said('at Kutno', 'Kestrel'), said('in the Tatras', 'Quartz')];
    const c = months(two, []);
    expect(band(c)).toEqual(['The Polish dummy army at Kutno is seen through']);
    expect(c.also).toContain('The Polish dummy army in the Tatras is seen through.');
    expect(months(two, [1]).also).toContain('Two dummy armies are seen through, at Kutno and in the Tatras.');
  });
});
