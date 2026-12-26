// The month's card leads with what the month came to (the campaign playtest of 24 December 2026, the second look's
// find 2: "the front page tells the wrong story, the lead goes to the bloodiest single fight").
//
// a. Landings and ground occupied without a battle: Rouen and Cherbourg taken in March 1941 read "The German front: No
//    battle was fought. 2 provinces" under the lead "Four German submarines sunk"; of twenty months with a landing two led.
// b. Gains told as defeats: "The attack on Latvia is thrown back" led a month in which five provinces were taken, and
//    "The attack on Orel is thrown back" a month in which the second attack took Orel.
// c. A collapse told as one town: six provinces lost with Minsk and Riga, lead "The siege of Kaunas is raised".
// d. Eight rows "Panama declares war on Germany" before his own battles.
// e. One town in opposite rows of one card.
// And two small things of the card's: six honours rows of nineteen, and "Quiet on every front" in a month with a fleet
// action and raids (that line is the war diary's: src/campaign/diary.ts).
//
// The months are built in the test as tests/month-card-82 builds them, and September 1939 is played through the rules'
// doorway the 3D game plays by. Display only: the card reads the game and changes nothing in it.
import { describe, expect, it } from 'vitest';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { DIARY, diaryEntry } from '../src/campaign/diary';
import { monthCard, monthMark, toSentence, type CardRow, type MonthCard } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { townSize } from '../src/campaign/towns';
import type { BattleReport, Game, Headline, Region, SeaReport, SeaSide, Ships } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const ME = 'GER';
/** September 1939 on the wider world with nobody playing, Germany at war with Poland. */
const START = ((): string => {
  const g = startOpen(createGame(25, null));
  if (!atWar(g, ME, 'POL')) declareWar(g, ME, 'POL');
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const isCity = (g: Game, r: Region): boolean => ['capital', 'city'].includes(townSize(g, r));
/** Polish open country that Poland holds, no town and no harbour in it: nothing but the fight and the ground weighs. */
const fields = (g: Game): Region[] => g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL' && townSize(g, r) === 'village' && !r.port);
/** German provinces Germany holds, without a city and without a harbour. */
const home = (g: Game): Region[] => g.regions.filter((r) => r.owner === ME && r.ctrl === ME && !isCity(g, r) && !r.port);

let nextId = 9000;
const unit = (nat: string, men = 30000): BattleReport['attackers'][number] => ({ name: 'I Corps', nat, kind: 'inf', divs: 3, men, lost: 0, fate: '' });
/** A land battle in the month's reports. Germany attacks and takes the ground unless told otherwise. */
function land(g: Game, at: Region, o: Partial<BattleReport> = {}): BattleReport {
  const attNat = o.attNat ?? ME, defNat = o.defNat ?? 'POL';
  const rep = {
    id: nextId++, turn: g.turn, week: 2, region: at.id, regionName: at.name, attNat, defNat, attackers: [unit(attNat)], defenders: [unit(defNat)],
    lines: [], aPower: 2, dPower: 1, odds: 2, level: 'win', taken: true, attLost: 1000, defLost: 2000, prisoners: 0, ...o,
  } as unknown as BattleReport;
  g.reports.push(rep);
  return rep;
}
const ships = (o: Partial<Ships> = {}): Ships => ({ bb: 0, cv: 0, ca: 0, dd: 0, ss: 0, ...o });
const fleet = (nat: string, name: string, has: Partial<Ships>, sunk: Partial<Ships> = {}): SeaSide => ({ nat, fleet: name, admiral: null, ships: ships(has), sunk: ships(sunk) });
function sea(g: Game, o: Partial<SeaReport>): SeaReport {
  const rep = { id: nextId++, turn: g.turn, zone: 0, zoneName: 'the North Sea', attNat: 'UK', defNat: ME, att: [], def: [], lines: [], aPower: 1, dPower: 1, odds: 1, level: 'win', won: true, ...o } as unknown as SeaReport;
  g.seaReports.push(rep);
  return rep;
}
const news = (g: Game, h: Partial<Headline> & Pick<Headline, 'kind' | 'text'>): void => { g.headlines.push({ turn: g.turn, week: 2, ...h }); };
/** The card's rows in their order: what found no band, then the lead story, then the rest. */
const order = (c: MonthCard): CardRow[] => [...c.rows.filter((r) => r.cls === 2 && r.tag !== 'WAR'), ...(c.lead ? [c.lead] : []), ...c.rows.filter((r) => r.cls !== 2 || r.tag === 'WAR')];
/** The rows of the fighting for one province (a front's own row is not one of them). */
const at = (c: MonthCard, r: Region): CardRow[] => order(c).filter((x) => x.region === r.id && x.cls === 3 && x.kind !== 'THE FRONT');
/** The ground changes hands as the month's fighting left it: the card reads who holds it now against its mark. */
const hold = (who: string, ...rs: Region[]): void => { for (const r of rs) r.ctrl = who; };

describe('the outcome weighs (find 2a)', () => {
  it('two provinces occupied without a battle lead four submarines sunk', () => {
    const g = game();
    const [a, b] = fields(g);
    const mark = monthMark(g, ME);
    hold(ME, a, b);
    news(g, { kind: 'battle', arm: 'sea', text: 'The escorts of the Baltic Fleet sink 4 Polish submarines in the Baltic.', nat: ME, won: ME, lost: 'POL' });
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'WON', head: '2 provinces occupied from Poland', kind: 'GROUND' });
    expect(card.rows.map((r) => r.tag)).toContain('SUNK');
    // One province taken the same way still leads them, half a corps for the ground against four small hulls, and its
    // headline names it: over the picture "1 province occupied" would name no place.
    const h = game(), mark2 = monthMark(h, ME), first = fields(h)[0];
    hold(ME, first);
    news(h, { kind: 'battle', arm: 'sea', text: 'The escorts of the Baltic Fleet sink 4 Polish submarines in the Baltic.', nat: ME, won: ME, lost: 'POL' });
    const one = monthCard(h, mark2, ME).lead!;
    expect(one).toMatchObject({ tag: 'WON', head: `${first.name} is occupied`, line: 'Taken without a battle.' });
  });

  it('a landing that stands ashore is one row, and leads a fleet action that sank no great ship', () => {
    const g = game();
    const beach = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && r.port)!;
    const mark = monthMark(g, ME);
    hold(ME, beach);
    news(g, { kind: 'battle', arm: 'land', text: `German troops land at ${beach.name} from the sea.`, nat: ME, won: ME, lost: 'POL', region: beach.id });
    sea(g, { attNat: ME, defNat: 'POL', att: [fleet(ME, 'Baltic Fleet', { ca: 2, dd: 6 })], def: [fleet('POL', 'Polish Navy', { dd: 4 }, { dd: 2 })] });
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'WON', region: beach.id });
    expect(card.lead!.line).toBe(`German troops land at ${beach.name} from the sea.`);
    // The province is in no count of "provinces occupied" beside its own row.
    expect(order(card).filter((r) => /^(Taken|Lost) without a battle/.test(r.line))).toHaveLength(0);
    expect(order(card).filter((r) => r.region === beach.id && r.cls === 3)).toHaveLength(1);
  });

  // (The newcomer's night of 26 December 2026: the British came ashore in Brittany in January 1943, Paris fell to them in
  // March, and Germany's card of that January was led by "Bryansk is taken and held", 232,000 men against one shore.)
  it('a landing that opens a new front leads a hard fight won elsewhere, and says that it does', () => {
    const month = (near: boolean): MonthCard => {
      const g = game(), beach = g.byName.Brittany, far = fields(g)[0];
      declareWar(g, 'UK', ME);
      const round = new Set([beach.id]);
      for (let k = 0; k < 6; k++) for (const i of [...round]) for (const j of g.regions[i].nb) round.add(j);
      for (const i of round) if (atWar(g, ME, g.regions[i].ctrl) || i === beach.id) g.regions[i].ctrl = ME;
      if (near) g.regions[beach.nb[0]].ctrl = 'UK';
      const mark = monthMark(g, ME);
      hold('UK', beach);
      hold(ME, far);
      news(g, { kind: 'battle', arm: 'land', text: `British troops land at ${beach.name} from the sea.`, nat: 'UK', won: 'UK', lost: ME, region: beach.id });
      land(g, far, { attLost: 36000, defLost: 195000 });
      return monthCard(g, mark, ME);
    };
    const lead = month(false).lead!;
    expect(lead).toMatchObject({ tag: 'LOST', place: 'Brittany' });
    expect(lead.follows).toMatch(/ It opens a new front: as the month began no enemy stood within six marches of it\.$/);
    // With the British next door already it is one shore more, and the hard fight leads as before.
    expect(month(true).lead).toMatchObject({ tag: 'WON' });
    expect(order(month(true)).some((r) => /new front/.test(r.follows))).toBe(false);
  });

  it('a landing thrown back into the sea adds nothing, and the fleet action leads', () => {
    const g = game();
    const beach = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && r.port)!;
    const mark = monthMark(g, ME);
    news(g, { kind: 'battle', arm: 'land', text: `The German landing at ${beach.name} is thrown back into the sea.`, nat: ME, won: 'POL', lost: ME, region: beach.id });
    sea(g, { attNat: ME, defNat: 'POL', att: [fleet(ME, 'Baltic Fleet', { ca: 2, dd: 6 })], def: [fleet('POL', 'Polish Navy', { dd: 4 }, { dd: 2 })] });
    expect(monthCard(g, mark, ME).lead).toMatchObject({ cls: 4, arm: 'sea' });
  });

  it('a battle fought on the beach is told as the landing it was', () => {
    const g = game();
    const beach = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && r.port)!;
    const mark = monthMark(g, ME);
    hold(ME, beach);
    land(g, beach, { attLost: 4000, defLost: 9000 });
    news(g, { kind: 'battle', arm: 'land', text: `German troops land at ${beach.name} from the sea.`, nat: ME, won: ME, lost: 'POL', region: beach.id });
    const rows = at(monthCard(g, mark, ME), beach);
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ tag: 'WON', line: 'One corps landed from the sea and took it.' });
    expect(rows[0].head).toMatch(/ is taken from the sea$/);
  });

  it('a fight whose ground changed hands again inside the month weighs by where it ended', () => {
    // Two fights of the same cost: the province that is still his as the card is made stands first.
    const g = game();
    const [a, b] = fields(g);
    const mark = monthMark(g, ME);
    land(g, a, { attLost: 5000, defLost: 5000 });
    land(g, b, { attLost: 5000, defLost: 5000 });
    hold(ME, b);
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'WON', region: b.id });
  });

  it('taken and lost again inside the month is told as lost, and adds no ground to its weight', () => {
    const g = game();
    const [a, b] = fields(g);
    const mark = monthMark(g, ME);
    land(g, a, { attLost: 5000, defLost: 5000 });
    land(g, a, { attNat: 'POL', defNat: ME, attLost: 100, defLost: 100 });
    land(g, b, { attLost: 5000, defLost: 5000 });
    hold(ME, b);
    const card = monthCard(g, mark, ME);
    expect(at(card, a)).toHaveLength(1);
    expect(at(card, a)[0]).toMatchObject({ tag: 'LOST', head: `${a.name} is taken and lost again`, line: 'Taken earlier in the month and lost again.' });
    // The province he still holds leads it, though what is LOST ranks at twice its men.
    expect(card.lead).toMatchObject({ tag: 'WON', region: b.id });
  });
});

describe('one lead for a whole front (find 2b and 2c)', () => {
  it('six provinces lost to one enemy: the front gives way, and the lifted siege is a row under it', () => {
    const g = game();
    const lost = home(g).slice(0, 6), town = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && isCity(g, r) && !r.cap)!;
    const mark = monthMark(g, ME);
    hold('POL', ...lost);
    land(g, lost[0], { attNat: 'POL', defNat: ME, attLost: 2000, defLost: 9000 });
    // The bloodiest single fight of the month: their relief breaks his siege of a Polish city.
    land(g, town, { attNat: 'POL', defNat: ME, relief: true, attLost: 30000, defLost: 60000 } as Partial<BattleReport>);
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'LOST', kind: 'THE FRONT', place: 'The Polish front' });
    expect(card.lead!.head).toMatch(/^The front gives way from .+ to .+: six provinces lost/);
    expect(card.lead!.line).toBe('Six provinces lost, five of them without a battle.');
    expect(card.lead!.facts.map((f) => `${f.n} ${f.label}`)).toEqual(['6 provinces lost', '9,000 men lost']);
    // The single fights stay as rows under it, and no count of provinces says the same again.
    expect(at(card, town).map((r) => r.tag)).toEqual(['LOST']);
    expect(at(card, lost[0]).map((r) => r.tag)).toEqual(['LOST']);
    expect(order(card).filter((r) => /^(Taken|Lost) without a battle/.test(r.line))).toHaveLength(0);
  });

  it('is dated in its own month where the ground was given up with an older date on it (late wars, 26 December 2026)', () => {
    // (Japan out of the war in August 1944: twenty-one provinces were Britain's, "THE FRONT, AS FEBRUARY OPENS".)
    const g = game();
    g.turn = 30;
    const mark = monthMark(g), ground = fields(g).slice(0, 6);
    for (const r of ground) r.since = 24;
    hold(ME, ...ground);
    const front = order(monthCard(g, mark, ME)).find((r) => r.kind === 'THE FRONT')!;
    expect(front).toMatchObject({ tag: 'WON' });
    expect([front.month, front.when]).toEqual([undefined, `week ${front.week}`]);
  });

  it('ground taken far apart is two fronts, though land joins it: each is named by its own ends (late wars, 26 December 2026)', () => {
    // ("The front moves forward from Rotterdam to Emilia", "from Gascony to Adowa": Holland and Italy, France and Ethiopia.)
    const g = game(), of = (...names: string[]): Region[] => names.map((n) => g.regions.find((r) => r.name === n && r.ctrl === ME)!);
    const left = of('Eifel', 'Saar', 'Baden', 'Westphalia', 'Hesse'), right = of('Memel', 'Konigsberg', 'Masuria', 'Elbing'), mark = monthMark(g, ME);
    hold('POL', ...left, ...right);
    const fronts = order(monthCard(g, mark, ME)).filter((r) => r.kind === 'THE FRONT');
    expect(fronts.map((r) => r.figures[0].n).sort()).toEqual(['4', '5']);
    for (const r of fronts) {
      const [, from, to] = r.head.match(/^The front gives way from (.+) to (.+): (?:four|five) provinces lost/)!, side = (r.figures[0].n === '5' ? left : right).flatMap((x) => [x.name]);
      for (const end of [from, to]) expect(side.some((name) => end.endsWith(name)), `${r.head} | ${side.join(', ')}`).toBe(true);
    }
    // (Three here and three there are no front, where six on one front were.)
    const h = game(), mark2 = monthMark(h, ME);
    hold('POL', ...[...left.slice(0, 3), ...right.slice(0, 3)].map((r) => h.regions[r.id]));
    expect(order(monthCard(h, mark2, ME)).some((r) => r.kind === 'THE FRONT')).toBe(false);
  });

  it('a country that gives up in the month is told so, whatever ground of its came with it', () => {
    // (Britain's card of August 1944, Japan beaten: "The front moves forward from Kushiro to Kagoshima: 19 provinces taken".)
    const g = game(), mark = monthMark(g, ME), ground = g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'POL');
    hold(ME, ...ground);
    Object.assign(g.nations.POL, { alive: false, fellOn: { turn: g.turn, week: 4, to: ME, how: 'beaten' } });
    const row = (): CardRow => order(monthCard(g, mark, ME)).find((r) => r.kind === 'THE FRONT')!;
    expect(row().head).toMatch(/^Poland lays down its arms: \w+ provinces pass to you, Warsaw and .+ among them$/);
    g.nations.POL.fellOn!.how = 'annexed';
    expect(row().head).toMatch(/^Poland is no more: /);
    // (One that fell in an earlier month gives up nothing in this one.)
    g.nations.POL.fellOn!.turn = g.turn - 1;
    expect(row().head).toMatch(/^The front moves forward from /);
  });

  it('three provinces lost are not a front: the heaviest row leads as before', () => {
    const g = game();
    const lost = home(g).slice(0, 3), town = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && isCity(g, r) && !r.cap)!;
    const mark = monthMark(g, ME);
    hold('POL', ...lost);
    land(g, town, { attNat: 'POL', defNat: ME, relief: true, attLost: 30000, defLost: 60000 } as Partial<BattleReport>);
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'LOST', region: town.id });
    expect(order(card).some((r) => r.kind === 'THE FRONT')).toBe(false);
    expect(order(card).filter((r) => /^(Taken|Lost) without a battle/.test(r.line)).map((r) => r.figures[0].n)).toEqual(['3']);
  });

  it('five provinces taken: the front moves forward, and the attack thrown back is a row under it', () => {
    const g = game();
    const [a, b, c, d, e, f] = fields(g);
    const mark = monthMark(g, ME);
    hold(ME, a, b, c, d, e);
    for (const r of [a, b, c]) land(g, r, { attLost: 3000, defLost: 6000 });
    // The bloodiest single fight of the month: his attack on a sixth province fails.
    land(g, f, { taken: false, attLost: 60000, defLost: 9000 });
    const card = monthCard(g, mark, ME);
    expect(card.lead).toMatchObject({ tag: 'WON', kind: 'THE FRONT' });
    expect(card.lead!.head).toMatch(/^The front moves forward from .+ to .+: five provinces taken/);
    expect(card.lead!.line).toBe('Five provinces taken, two of them without a battle.');
    expect(at(card, f).map((r) => r.tag)).toEqual(['LOST']);
    expect(at(card, a).map((r) => r.tag)).toEqual(['WON']);
  });

  it('an attack thrown back never leads a month in which its front took four provinces, though two went back', () => {
    const g = game();
    // (The two that go back lie on the same front: his ground nearest to theirs.)
    const [a, b, c, d, f] = fields(g), far = (r: Region): number => (r.x - a.x) ** 2 + (r.y - a.y) ** 2, [x, y] = home(g).sort((p, q) => far(p) - far(q));
    const mark = monthMark(g, ME);
    hold(ME, a, b, c, d);
    hold('POL', x, y);
    for (const r of [a, b]) land(g, r, { attLost: 3000, defLost: 6000 });
    land(g, f, { taken: false, attLost: 60000, defLost: 9000 });
    const card = monthCard(g, mark, ME);
    // Four taken and two lost is two to the good: no front's row. The failed attack is the heaviest row, and does not lead.
    expect(order(card).some((r) => r.kind === 'THE FRONT')).toBe(false);
    expect(card.lead!.region).not.toBe(f.id);
    expect(at(card, f).map((r) => r.tag)).toEqual(['LOST']);
    // With three taken it leads, as bad news does.
    const h = game(), [a2, b2, c2, , f2] = fields(h), mark2 = monthMark(h, ME);
    hold(ME, a2, b2, c2);
    for (const r of [a2, b2]) land(h, r, { attLost: 3000, defLost: 6000 });
    land(h, f2, { taken: false, attLost: 60000, defLost: 9000 });
    expect(monthCard(h, mark2, ME).lead).toMatchObject({ tag: 'LOST', region: f2.id });
  });

  it('reads the game and changes nothing in it', () => {
    const g = game();
    const [a, b, c, d, e] = fields(g);
    const mark = monthMark(g, ME);
    hold(ME, a, b, c, d, e);
    land(g, a, { taken: false });
    land(g, a);
    const was = saveGame(g);
    monthCard(g, mark, ME);
    expect(saveGame(g)).toBe(was);
  });
});

describe('one row a town, with its end state (find 2e)', () => {
  it('an attack thrown back and then the province taken: taken at the second attempt', () => {
    const g = game();
    const [a] = fields(g);
    const mark = monthMark(g, ME);
    land(g, a, { taken: false, attLost: 25090, defLost: 6244 });
    land(g, a, { attLost: 19750, defLost: 31963 });
    hold(ME, a);
    const card = monthCard(g, mark, ME), rows = at(card, a);
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatchObject({ tag: 'WON', head: `${a.name} is taken at the second attempt`, line: 'The second attack took the province.' });
    expect(rows[0].figures.map((f) => `${f.n} ${f.label}`)).toEqual(['44,840 lost', '38,207 theirs']);
    expect(card.lead).toBe(rows[0]);
  });

  it('taken, and held against the counter-attack; held twice and lost at the third attack', () => {
    const g = game();
    const [a] = fields(g), [x] = home(g);
    const mark = monthMark(g, ME);
    land(g, a);
    land(g, a, { attNat: 'POL', defNat: ME, taken: false });
    hold(ME, a);
    for (const won of [false, false, true]) land(g, x, { attNat: 'POL', defNat: ME, taken: won });
    hold('POL', x);
    const card = monthCard(g, mark, ME);
    expect(at(card, a)).toHaveLength(1);
    expect(at(card, a)[0]).toMatchObject({ tag: 'WON', head: `${a.name} is taken and held`, line: 'Taken, and held against a counter-attack.' });
    expect(at(card, x)).toHaveLength(1);
    expect(at(card, x)[0]).toMatchObject({ tag: 'LOST', head: `${x.name} is lost at the third attack`, line: 'The third attack broke the line.' });
  });

  it('a province taken, and lost again with no battle of his, says so', () => {
    const g = game();
    const [a] = fields(g);
    const mark = monthMark(g, ME);
    land(g, a);
    // (The game keeps the month a province last changed hands, and who held it before: Poland's again, after it was his.)
    a.since = g.turn;
    a.prev = ME;
    const rows = at(monthCard(g, mark, ME, { whole: true }), a);
    expect(rows.map((r) => `${r.tag}: ${r.line}`)).toEqual(['LOST: One corps took the province. It was lost again before the month was out.']);
    expect(rows[0].head).toBe(`${a.name} is taken and lost again`);
  });

  // (Seen on the Mac, 25 December 2026: "Petsamo holds. The line holds where it stood." led December 1939, and Petsamo had been starved out the same month.)
  it('an attack thrown back and the province lost after it leads as lost, in its head and in the sentence beneath', () => {
    const g = game();
    const [x] = home(g);
    const mark = monthMark(g, ME);
    land(g, x, { attNat: 'POL', defNat: ME, taken: false });
    x.since = g.turn;
    x.prev = ME;
    x.ctrl = 'POL';
    const card = monthCard(g, mark, ME), [r] = at(card, x);
    expect(at(card, x)).toHaveLength(1);
    expect([r.tag, r.tone, r.head]).toEqual(['LOST', 'bad', `${x.name} is lost`]);
    expect(r.follows).toBe(r.line);
    expect(r.line).toMatch(/ attack was thrown back\. It was lost later in the month, without a battle\.$/);
    expect(card.lead).toBe(r);
  });

  it('their relief thrown back and then his siege broken: one row that says how it ended', () => {
    const g = game();
    const town = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL' && isCity(g, r) && !r.cap)!;
    const mark = monthMark(g, ME);
    land(g, town, { attNat: 'POL', defNat: ME, relief: true, taken: false, attLost: 64648, defLost: 20827 } as Partial<BattleReport>);
    land(g, town, { attNat: 'POL', defNat: ME, relief: true, attLost: 4503, defLost: 4416 } as Partial<BattleReport>);
    const rows = at(monthCard(g, mark, ME), town);
    expect(rows).toHaveLength(1);
    expect(rows[0].tag).toBe('LOST');
    expect(rows[0].line).toMatch(/ Earlier this month: their relief thrown back\.$/);
    expect(rows[0].figures.map((f) => `${f.n} ${f.label}`)).toEqual(['25,243 lost', '69,151 theirs']);
  });
});

describe('far declarations fold (find 2d)', () => {
  const FAR = ['PAN', 'COS', 'NIC', 'HON', 'ELS', 'HAI', 'DOM', 'CUB'];
  /** The British card of a month in which eight countries of Central America declare war on Germany. */
  function declared(g: Game, who: string[]): MonthCard {
    const [a] = g.regions.filter((r) => r.ctrl === ME && !r.port && !isCity(g, r));
    const mark = monthMark(g, 'UK');
    land(g, a, { attNat: 'UK', defNat: ME, attLost: 3000, defLost: 2000 });
    // (They stand with the Allies as they come in, as the event that brings the republics in after America has it.)
    for (const n of who) { g.nations[n].align = 'allies'; declareWar(g, n, ME); }
    news(g, { kind: 'honour', text: 'The Military Cross for I Corps.', nat: 'UK' });
    return monthCard(g, mark, 'UK', { whole: true });
  }

  it('eight far countries are one row after his own battles, and take no band', () => {
    const g = game();
    const card = declared(g, FAR);
    expect(card.bands.filter((b) => b.word === 'WAR')).toHaveLength(0);
    const rows = order(card), war = rows.filter((r) => r.tag === 'WAR');
    expect(war).toHaveLength(1);
    expect(war[0]).toMatchObject({ place: '8 countries', head: 'Eight countries declare war on Germany', line: 'Eight countries declare war on Germany: Panama, Costa Rica, Nicaragua and 5 more.' });
    const fight = rows.findIndex((r) => r.cls === 3 && r.tag === 'WON'), honour = rows.findIndex((r) => r.cls === 5);
    expect(fight).toBeGreaterThanOrEqual(0);
    expect(rows.indexOf(war[0])).toBeGreaterThan(fight);
    expect(rows.indexOf(war[0])).toBeLessThan(honour);
  });

  it('a great power that enters the war keeps its red band, and the far ones are "more"', () => {
    const g = game();
    const card = declared(g, ['USA', ...FAR]);
    expect(card.bands.map((b) => b.head)).toContain('The United States declares war on Germany');
    const war = order(card).filter((r) => r.tag === 'WAR');
    expect(war.map((r) => r.head)).toEqual(['Eight more countries declare war on Germany']);
  });

  it('one far country has its own row, after his battles; a war that touches him keeps its band', () => {
    const g = game();
    const card = declared(g, ['PAN']);
    expect(card.bands.filter((b) => b.word === 'WAR')).toHaveLength(0);
    const rows = order(card), war = rows.filter((r) => r.tag === 'WAR');
    expect(war.map((r) => r.line)).toEqual(['Panama declares war on Germany.']);
    expect(rows.indexOf(war[0])).toBeGreaterThan(rows.findIndex((r) => r.cls === 3));
    // Germany's own card: a war declared on him is his own war, and keeps its band (ruling 64).
    const h = game(), mark = monthMark(h, ME);
    declareWar(h, 'PAN', ME);
    expect(monthCard(h, mark, ME).bands.filter((b) => b.word === 'WAR')).toHaveLength(1);
  });
});

describe('honours: three rows, and the rest one row that counts them', () => {
  const earn = (g: Game, n: number): void => { for (let i = 1; i <= n; i++) news(g, { kind: 'honour', text: `The Iron Cross for ${i} Corps.`, nat: ME }); };

  it('six honours are three rows and "Three more honours"', () => {
    const g = game(), mark = monthMark(g, ME);
    earn(g, 6);
    // (The 3D game is handed each row's whole sentence; the card that fits a row to its room keeps the count.)
    const rows = monthCard(g, mark, ME, { whole: true }).rows.filter((r) => r.cls === 5);
    expect(rows.map((r) => r.line)).toEqual(['The Iron Cross for 1 Corps.', 'The Iron Cross for 2 Corps.', 'The Iron Cross for 3 Corps.', 'Three more honours were earned this month: they are in the Newsreel.']);
    expect(monthCard(g, mark, ME).rows.filter((r) => r.cls === 5)[3].line).toBe('Three more honours were earned this month.');
  });

  it('four honours keep a row each: a row that counted one would save none', () => {
    const g = game(), mark = monthMark(g, ME);
    earn(g, 4);
    expect(monthCard(g, mark, ME, { whole: true }).rows.filter((r) => r.cls === 5).map((r) => r.line)).toEqual([1, 2, 3, 4].map((i) => `The Iron Cross for ${i} Corps.`));
  });
});

describe('"Quiet on every front" only when nothing of his was fought (the war diary)', () => {
  const WIDE = DIARY.quiet.find((q) => q.includes('every front'))!;
  /** A war Germany plays, at the opening of a month whose quiet line is the one given (or is not). */
  function quietMonth(wide: boolean): Game {
    for (let turn = 3; turn < 200; turn++) {
      const g = game();
      g.human = ME;
      g.turn = turn;
      const said = diaryEntry(g)!;
      if (DIARY.quiet.some((q) => said.endsWith(q)) && said.endsWith(WIDE) === wide) return g;
    }
    throw new Error('no such month');
  }

  it('a month with a fleet action of his takes another quiet line; a month without one keeps it', () => {
    const g = quietMonth(true);
    expect(diaryEntry(g)).toMatch(/Quiet on every front\. The men cleaned their rifles and wrote home\.$/);
    sea(g, { turn: g.turn - 1, attNat: ME, defNat: 'UK', att: [fleet(ME, 'Baltic Fleet', { ca: 2 })], def: [fleet('UK', 'Home Fleet', { dd: 4 }, { dd: 1 })] });
    const said = diaryEntry(g)!;
    expect(said).not.toContain('every front');
    expect(DIARY.quiet.some((q) => said.endsWith(q))).toBe(true);
  });

  it('a raid on his ground does the same, and a fight of somebody else does not', () => {
    const g = quietMonth(true);
    g.airReports.push({ id: 1, turn: g.turn - 1, mission: 'bomb', region: g.nations[ME].capital, zone: -1, place: 'Berlin', attNat: 'UK', defNat: ME, att: [], def: [], lines: [], odds: 1, level: 'win', won: true, sky: false, hold: 0, result: '' } as unknown as Game['airReports'][number]);
    expect(diaryEntry(g)).not.toContain('every front');
    const h = quietMonth(true);
    sea(h, { turn: h.turn - 1, attNat: 'UK', defNat: 'ITA', att: [fleet('UK', 'Mediterranean Fleet', { ca: 2 })], def: [fleet('ITA', 'Regia Marina', { dd: 4 }, { dd: 1 })] });
    expect(diaryEntry(h)).toContain('Quiet on every front');
  });

  it('every other quiet month reads as it did', () => {
    const g = quietMonth(false);
    const was = diaryEntry(g);
    sea(g, { turn: g.turn - 1, attNat: ME, defNat: 'UK', att: [fleet(ME, 'Baltic Fleet', { ca: 2 })], def: [fleet('UK', 'Home Fleet', { dd: 4 }, { dd: 1 })] });
    expect(diaryEntry(g)).toBe(was);
  });
});

// ---- Through the doorway the 3D game plays by ---------------------------------------------------------------
interface Card { lead: { stamp: string; headline: string; region: number; figures: { value: string; label: string }[] } | null; rows: { tag: string; region: number; text: string; place: string; figures: { value: string; label: string }[] }[] }
interface Bridge {
  start(o: object): unknown;
  save(): { text: string };
  view(): { corps: { id: number; nat: string; reg: number; canOrder: boolean; ap: number; kind: string; garrison?: boolean }[] };
  reach(ids: number[]): { regions: { id: number; attack?: boolean }[] };
  previewAttack(ids: number[], to: number, all?: boolean): { ids: number[]; chance: number } | null;
  attack(ids: number[], to: number): { report: BattleReport | null };
  endMonth(): { month: Card };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;
const MLAWA = 41;

describe('September 1939, played through the bridge', () => {
  it('Mlawa: one corps alone is thrown back, the rest take it, and the card has one row for it', () => {
    TC.start({ view: 'grand', human: 'GER', seed: 1, world: true });
    const war = loadGame(TC.save().text)!;
    const loss = TC.attack([4], MLAWA).report!;
    const rest = war.corps.filter((c) => c.nat === 'GER' && !c.dead && c.id !== 4).map((c) => c.id);
    const win = TC.attack(TC.previewAttack(rest, MLAWA, true)!.ids, MLAWA).report!;
    expect([loss.taken, win.taken]).toEqual([false, true]);
    const card = TC.endMonth().month;
    // The ground at Mlawa has one story, the lead's or a row's: nothing beside it says the attack was thrown back.
    const rows = card.rows.filter((r) => r.place === 'Mlawa'), leads = card.lead?.region === MLAWA && card.lead.headline.startsWith('Mlawa');
    expect(rows.length + (leads ? 1 : 0)).toBe(1);
    const ours = (loss.attLost + win.attLost).toLocaleString('en-US'), theirs = (loss.defLost + win.defLost + win.prisoners).toLocaleString('en-US');
    if (leads) {
      expect(card.lead).toMatchObject({ stamp: 'WON', headline: 'Mlawa is taken at the second attempt' });
      expect(card.lead!.figures.slice(1).map((f) => `${f.value} ${f.label}`)).toEqual([`${ours} men lost`, `${theirs} of theirs`]);
    } else {
      expect(rows[0]).toMatchObject({ tag: 'WON', text: 'The second attack took the province.' });
      expect(rows[0].figures.map((f) => `${f.value} ${f.label}`)).toEqual([`${ours} lost`, `${theirs} theirs`]);
    }
  });

  it('four Polish provinces and more taken in the month: the front moves forward', () => {
    TC.start({ view: 'grand', human: 'GER', seed: 1, world: true });
    // The best attack on offer, again and again, as a player would open the war.
    const tried = new Set<string>();
    let won = 0;
    for (let i = 0; i < 14; i++) {
      const by: Record<number, number[]> = {};
      for (const c of TC.view().corps) if (c.nat === 'GER' && c.canOrder && c.ap >= 1 && c.kind !== 'fort' && !c.garrison) (by[c.reg] ??= []).push(c.id);
      let best: { ids: number[]; to: number; chance: number; key: string } | null = null;
      for (const reg of Object.keys(by)) {
        for (const q of TC.reach(by[Number(reg)]).regions) {
          const key = `${q.id}/${reg}`;
          if (!q.attack || tried.has(key)) continue;
          const c = TC.previewAttack(by[Number(reg)], q.id, true);
          if (c && c.chance >= 0.6 && (!best || c.chance > best.chance)) best = { ids: c.ids, to: q.id, chance: c.chance, key };
        }
      }
      if (!best) break;
      tried.add(best.key);
      if (TC.attack(best.ids, best.to).report?.taken) won++;
    }
    expect(won).toBeGreaterThanOrEqual(4);
    const card = TC.endMonth().month;
    expect(card.lead).toMatchObject({ stamp: 'WON' });
    expect(card.lead!.headline).toMatch(/^The front moves forward from .+ to .+: \w+ provinces taken/);
  });
});

describe('a text cut for the newsreel', () => {
  it('ends with a sentence, and never at the point of a figure', () => {
    const told = "Soviet forces took Frankfurt and St. Vith. The bombing stopped 2% of Paris's output for a month: 0.4% of German production.";
    expect(toSentence(told, told.length)).toBe(told);
    for (let most = 45; most < told.length; most++) expect(toSentence(told, most)).toBe('Soviet forces took Frankfurt and St. Vith.');
    expect(toSentence('One long line without an end', 8)).toBe('One long...');
  });
});
