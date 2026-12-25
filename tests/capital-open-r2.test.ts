// Release 2: the capital that lies open (the campaign playtest of 22 December 2026).
//
// The rule of the country in danger promises a red band at least a month before a campaign ends on the player
// (danger.ts, rulings 117(d) and 133(a)). In whole wars 8 of 53 falls had none. A player's Romania, March 1941: seven
// corps away storming Budapest, Bucharest empty, a Yugoslav army in Serbia beat the corps in Oltenia and walked in. His
// Greece, February 1941: six fast German divisions at Salonika, one division in Athens, both towns gone in two weeks.
// The reading looked for an enemy army beside the capital; these stood two provinces off, and a month is enough.
//
// So the reading looks two marches out: an enemy army the player can see that outweighs, in divisions at their
// strength, all of his side on its road (the province between and the capital together) is within reach of the
// capital and is weighed as one beside it. It is said in the band, and first among the alarms of his home ground with
// the nearest help a press picks up. Display only: no rule is changed, nothing is written and no dice are thrown.
import { describe, expect, it } from 'vitest';
import { SEAT_SORTIE, fallWarning, homeAlarms, openRoad, reading, withinReach } from '../src/campaign/danger';
import { addCorps, atWar, createGame, ensureSupply, setWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { attackOutlook, beginHuman, humanUp, openingForce, reach, stepAI, verdictOf } from '../src/campaign/turn';
import type { Corps, Game, Kind, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** Romania's seat in the grand campaign, at war with Yugoslavia: Bucharest, Oltenia beside it, Serbia beyond. */
const romania = (): Game => { const g = startOpen(createGame(7, 'ROM')); if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG'); return g; };
const put = (g: Game, nat: string, kind: Kind, divs: number, where: string): Corps => addCorps(g, nat, nat === 'ROM' ? '3rd Army' : 'Test Army', kind, divs, where, {});
const empty = (r: Region): void => { for (const c of [...r.units, ...(r.garr ?? [])]) c.dead = true; r.units = []; r.garr = []; };
const at = (g: Game, name: string): Region => g.byName[name];
const seatOf = (g: Game, nat = 'ROM'): Region => g.regions[g.nations[nat].capital];

describe('the capital lies open to an army two marches off', () => {
  it('says nothing while no enemy army stands there', () => {
    const g = romania();
    const r = reading(g, 'ROM')!;
    expect(r.seat).toBe('free');
    expect(r.open).toBeNull();
    expect(r.within).toBe(false);
    expect(r.capital).toBe('Bucharest is free');
    expect(fallWarning(g, 'ROM')).toBeNull();
    expect(homeAlarms(g, 'ROM')).toEqual([]);
  });

  it('an army that outweighs its road: the band a month before, and the alarm first with the help', () => {
    const g = romania();
    put(g, 'YUG', 'inf', 12, 'Serbia');
    const seat = seatOf(g);
    const r = reading(g, 'ROM')!;
    // (Sofia is Bulgaria's, at peace: only the road through Oltenia is one.)
    expect(r.open).toMatchObject({ by: 'YUG', from: at(g, 'Serbia').id, via: at(g, 'Oltenia').id, foe: 12, barred: 0, bare: false });
    expect(r.seat).toBe('free');
    expect(r.within).toBe(true);
    expect(withinReach(g, 'ROM')).toBe(true);
    expect(r.capital).toBe('Bucharest lies open, two marches from Yugoslav troops at Serbia');
    // Bucharest alone keeps Romania in the war: the band every such month, said or not the month before.
    expect(r).toMatchObject({ canFall: true, how: 'taken', sure: true });
    for (const told of [false, true]) {
      const w = fallWarning(g, 'ROM', told)!;
      expect(w.level).toBe('fall');
      expect(w.head).toBe('Romania can fall next month');
      expect(w.text).toContain('Bucharest lies open, two marches from Yugoslav troops at Serbia, no home province is lost and the army is at full strength.');
      expect(w.text).toContain('If Bucharest is taken, Romania gives in and your campaign ends.');
      expect(w.note).toBe('Put an army into Bucharest, or bar the road at Oltenia.');
      expect(w.text).toContain('Nearest help for Bucharest: ');
    }
    const rows = homeAlarms(g, 'ROM');
    expect(rows).toHaveLength(1);
    const row = rows[0];
    expect(row).toMatchObject({ case: 'open', region: at(g, 'Serbia').id, by: 'YUG', reach: [seat.id] });
    expect(row.lines[0]).toBe('Bucharest lies open to a Yugoslav corps at Serbia, two marches off.');
    expect(row.lines[1]).toBe('Next month it can reach the city: nothing stands on its road, and it is stronger than your troops in the city. If Bucharest falls, Romania is out of the war.');
    expect(row.lines[2]).toMatch(/^Nearest help for Bucharest: .+\.$/);
    // The help is never the troops already in the city, and a press sends it to the city itself.
    expect(row.help).not.toBeNull();
    expect(row.help!.region).not.toBe(seat.id);
    expect(row.help!.to).toBe(seat.id);
    expect(row.hand).toMatch(/ is in hand\. Right-click Bucharest to march in\.$/);
  });

  it('an empty capital is called empty, and the troops on the road are named', () => {
    const g = romania();
    put(g, 'YUG', 'inf', 12, 'Serbia');
    empty(seatOf(g));
    put(g, 'ROM', 'inf', 3, 'Oltenia');
    const r = reading(g, 'ROM')!;
    expect(r.open).toMatchObject({ via: at(g, 'Oltenia').id, own: 3, barred: 1, bare: true });
    expect(r.capital).toBe('Bucharest stands empty, two marches from Yugoslav troops at Serbia');
    const row = homeAlarms(g, 'ROM')[0];
    expect(row.lines[0]).toBe('Bucharest stands empty, two marches from a Yugoslav corps at Serbia.');
    expect(row.lines[1]).toBe('Next month it can reach the city: only one corps at Oltenia stands on its road. If Bucharest falls, Romania is out of the war.');
    // (the corps on the road is not the help: leaving Oltenia would open the road wider)
    expect(row.help === null || row.help.region !== at(g, 'Oltenia').id).toBe(true);
  });

  it('troops on the road that outweigh it: no warning (and ground at peace bars the other road)', () => {
    const g = romania();
    put(g, 'YUG', 'inf', 12, 'Serbia');
    put(g, 'ROM', 'inf', 10, 'Oltenia');
    // Oltenia's ten and Bucharest's three outweigh twelve; Serbia also touches Sofia, beside Bucharest, but Bulgaria is at peace.
    expect(reading(g, 'ROM')!.open).toBeNull();
    expect(fallWarning(g, 'ROM')).toBeNull();
    expect(homeAlarms(g, 'ROM')).toEqual([]);
    // At war with Bulgaria and Sofia empty, that road is open: nothing of his stands on enemy ground.
    setWar(g, 'ROM', 'BUL');
    for (const name of ['Sofia', 'Varna', 'Plovdiv']) empty(at(g, name));
    const r = reading(g, 'ROM')!;
    expect(r.open).toMatchObject({ from: at(g, 'Serbia').id, via: at(g, 'Sofia').id, own: 3, barred: 0 });
    expect(fallWarning(g, 'ROM')!.note).toBe('Put an army into Bucharest.');
  });

  it('never tells of an army the fog hides', () => {
    const g = romania();
    put(g, 'YUG', 'inf', 12, 'Serbia');
    expect(openRoad(g, 'ROM', new Uint8Array(g.regions.length))).toBeNull();
    expect(openRoad(g, 'ROM', new Uint8Array(g.regions.length).fill(1))).not.toBeNull();
  });

  it('guns alone open no road', () => {
    const g = romania();
    put(g, 'YUG', 'art', 12, 'Serbia');
    expect(reading(g, 'ROM')!.open).toBeNull();
    put(g, 'YUG', 'inf', 4, 'Serbia');
    // (the infantry with them counts, the guns still do not: four against Bucharest's three)
    expect(reading(g, 'ROM')!.open).toMatchObject({ foe: 4, own: 3 });
  });
});

describe('a great power, whose capital alone does not end it', () => {
  /** Germany at war with the Soviet Union, a Soviet army at Hesse: German home ground, two marches from Berlin by Saxony or Magdeburg. */
  const germany = (): Game => {
    const g = startOpen(createGame(7, 'GER'));
    if (!atWar(g, 'GER', 'SOV')) setWar(g, 'GER', 'SOV');
    const c = addCorps(g, 'SOV', 'Test Army', 'inf', 10, g.nations.SOV.capital, {});
    const from = g.regions[c.reg], to = at(g, 'Hesse');
    from.units.splice(from.units.indexOf(c), 1);
    c.reg = to.id;
    to.units.push(c);
    return g;
  };

  it('is told once that the enemy is within reach, and what bars the way', () => {
    const g = germany();
    const r = reading(g, 'GER')!;
    expect(r.open).toMatchObject({ by: 'SOV', from: at(g, 'Hesse').id, bare: false, barred: 0 });
    expect(r.canFall).toBe(false);
    const w = fallWarning(g, 'GER', false)!;
    expect(w.level).toBe('reach');
    expect(w.head).toBe('The enemy is within reach of Berlin');
    expect(w.text).toContain('Soviet troops at Hesse can reach Berlin next month: nothing stands on their road, and they are stronger than your troops in the city.');
    expect(w.note).toMatch(/^Put an army into Berlin, or bar the road at (Saxony|Magdeburg)\.$/);
    // said once: the month after, with nothing changed, the card has no band
    expect(fallWarning(g, 'GER', true)).toBeNull();
  });

  it('the army has one row, its own, with a sentence more that names the capital', () => {
    const g = germany();
    const plain = (() => { const h = germany(); for (const j of seatOf(h, 'GER').nb) put(h, 'GER', 'inf', 12, h.regions[j].name); return homeAlarms(h, 'GER').find((a) => a.region === at(h, 'Hesse').id)!; })();
    const rows = homeAlarms(g, 'GER').filter((a) => a.region === at(g, 'Hesse').id);
    expect(rows).toHaveLength(1);
    expect(homeAlarms(g, 'GER')[0]).toEqual(rows[0]);
    // Its own case, sentences and reach, as the row has them with the road barred: it is round Hesse's town.
    expect(plain.capital).toBeUndefined();
    expect(rows[0].case).toBe('storm');
    expect(rows[0].lines[0]).toBe('A Soviet corps is round Kassel and can storm it this month.');
    expect(rows[0].lines[0]).toBe(plain.lines[0]);
    expect(rows[0].lines[1]).toBe(plain.lines[1]);
    expect(rows[0].reach).toEqual(plain.reach);
    expect(rows[0].capital).toBe('In the same month it can go on to Berlin, your capital: nothing stands on its road, and it is stronger than your troops in the city.');
  });

  it('that row\'s help is the help for the capital, and a press sends it to the city, not at the army', () => {
    // (The playtest's Greece, February 1941: "Right-click Salonika to send it" sent five corps at the army that had
    // taken it; they lost, and Athens fell that month. Sent to Athens they held it.)
    const g = germany();
    const row = homeAlarms(g, 'GER')[0];
    const berlin = seatOf(g, 'GER');
    expect(row.capital).toBeDefined();
    expect(row.help).toMatchObject({ region: at(g, 'Neumark').id, months: 0, name: 'III Corps at Neumark', to: berlin.id });
    expect(row.lines[2]).toBe('Nearest help for Berlin: III Corps at Neumark, in reach this month.');
    expect(row.hand).toBe('III Corps is in hand. Right-click Berlin to march in.');
  });

  it('with no help but the troops on the road themselves, the row sends nobody away', () => {
    const g = germany();
    const berlin = seatOf(g, 'GER');
    for (const c of [...g.corps]) if (c.nat === 'GER' && c.reg !== berlin.id) { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); g.corps.splice(g.corps.indexOf(c), 1); }
    const row = homeAlarms(g, 'GER').find((a) => a.region === at(g, 'Hesse').id)!;
    expect(row.capital).toBeDefined();
    // (Left to itself the row would send the garrison of Berlin out against the army at Kassel.)
    expect(row.help).toBeNull();
    expect(row.lines[2]).toBe('No other army of yours can come: the army at Berlin must hold your capital. A new corps takes 5 months.');
    expect(row.hand).toBe('');
  });

  it('is the grand campaign\'s alone: a scripted campaign opens as history set it, with no band', () => {
    // Germany's first day of 1939: the Polish army at Poznan (5 divisions) outweighs III Corps at Neumark and the
    // garrison of Berlin (4). The scripted campaign's opening card is left as it was.
    const g = createGame(25, 'GER');
    expect(g.flags.open).not.toBe(1);
    expect(openRoad(g, 'GER')).toBeNull();
    expect(reading(g, 'GER')?.open ?? null).toBeNull();
    g.flags.open = 1;
    expect(openRoad(g, 'GER')).toMatchObject({ by: 'POL', from: at(g, 'Poznan').id, via: at(g, 'Neumark').id });
  });
});

describe('the army that holds the capital is not sent out against the odds', () => {
  // The playtest's Greece, March 1941: "Nearest help: the army at Athens ... Right-click Thessaly", with two more
  // German corps at Patras. It won at Thessaly and Athens fell that month; kept where it was, the city held. A row
  // sends the capital's own army out only where that leaves the city safe: no other enemy army in sight beside it,
  // no army two marches off that outweighs its road, and the army it is sent against far the weaker.
  /** Romania's own month, one army of its own, in Bucharest; a Yugoslav army at Oltenia beside it, on Romanian ground. */
  const staged = (mine: number, theirs: number): Game => {
    const g = startOpen(createGame(7, 'ROM'));
    for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
    beginHuman(g);
    if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
    for (const c of [...g.corps]) if (c.nat === 'ROM') { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); }
    put(g, 'ROM', 'inf', mine, 'Bucharest');
    if (theirs > 0) put(g, 'YUG', 'inf', theirs, 'Oltenia');
    return g;
  };
  const rowAt = (g: Game, name: string) => homeAlarms(g, 'ROM').find((a) => a.region === at(g, name).id)!;
  const KEEP = 'No other army of yours can come: 3rd Army at Bucharest must hold your capital. A new corps takes 5 months.';

  it('goes out against an army far weaker, with no other enemy near', () => {
    const g = staged(6, 1);
    expect(6 >= 1 * SEAT_SORTIE).toBe(true);
    const row = rowAt(g, 'Oltenia');
    expect(row.help).toMatchObject({ region: seatOf(g).id, months: 0, to: at(g, 'Oltenia').id });
    expect(row.lines[2]).toBe('Nearest help: 3rd Army at Bucharest, in reach this month.');
    expect(row.hand).toBe('3rd Army is in hand. Right-click Oltenia to send it.');
  });

  it('is kept in the city against an army that is not far the weaker', () => {
    const g = staged(6, 3);
    expect(6 >= 3 * SEAT_SORTIE).toBe(false);
    const row = rowAt(g, 'Oltenia');
    expect(row.help).toBeNull();
    expect(row.lines[2]).toBe(KEEP);
    expect(row.hand).toBe('');
    // At the very weight that is enough, it goes.
    const even = staged(6, 2);
    expect(rowAt(even, 'Oltenia').help?.region).toBe(seatOf(even).id);
  });

  it('is kept in the city while a second enemy army stands beside it', () => {
    const g = staged(6, 1);
    addCorps(g, 'YUG', 'Second Army', 'inf', 1, 'Ploiesti', {});
    expect(seatOf(g).nb).toContain(at(g, 'Ploiesti').id);
    for (const name of ['Oltenia', 'Ploiesti']) {
      const row = rowAt(g, name);
      expect(row.help, name).toBeNull();
      expect(row.lines[2], name).toBe(KEEP);
      expect(row.hand, name).toBe('');
    }
  });

  it('another army of his is named in its place', () => {
    const g = staged(6, 3);
    const far = at(g, 'Moldavia');
    expect(seatOf(g).nb.includes(far.id) || at(g, 'Oltenia').nb.includes(far.id)).toBe(false);
    addCorps(g, 'ROM', '4th Army', 'inf', 4, 'Moldavia', {});
    const row = rowAt(g, 'Oltenia');
    expect(row.help).toMatchObject({ region: far.id, name: '4th Army at Moldavia' });
    expect(row.lines[2]).toMatch(/^Nearest help: 4th Army at Moldavia, /);
    expect(row.hand).toMatch(/^4th Army is in hand\. /);
  });

  it('nor is it sent to take back empty ground while an enemy army stands beside the city', () => {
    const g = staged(6, 0);
    at(g, 'Oltenia').ctrl = 'YUG';
    const alone = rowAt(g, 'Oltenia');
    expect(alone.case).toBe('empty');
    expect(alone.lines[2]).toBe('3rd Army at Bucharest can march in and take it back this month.');
    addCorps(g, 'YUG', 'Second Army', 'inf', 1, 'Ploiesti', {});
    const row = rowAt(g, 'Oltenia');
    expect(row.help).toBeNull();
    expect(row.lines[2]).toBe('No other army of yours can reach it: 3rd Army at Bucharest must hold your capital. A new corps takes 5 months.');
    // The one enemy army beside the city is far the weaker, and nothing else is near: against it the army may go.
    expect(rowAt(g, 'Ploiesti').help?.region).toBe(seatOf(g).id);
  });
});

describe('a row never asks for an attack its own card calls lost', () => {
  // The playtest's count of 22 December 2026, with the card read as the 3D game opens it (everyone in reach): of 88
  // rows of saved wars that ended "Right-click X to send it" at an enemy army in reach, the attack card on that very
  // order was red in 43, and none of those 43 was won when fought; in 40 of them the army named already stood in a
  // town the enemy could reach next, and staying kept that town three months on more often than attacking did (21
  // against 16). (Its first count, 65 of 86, had read the card with the named army alone.) The Soviet Union,
  // September 1942: "The army at Tikhvin is in hand. Right-click Valdai", and then the card: "This attack will fail".
  // So the row asks the card first: the corps a press picks up, widened as the card widens them, forecast as the
  // card forecasts it.
  /** Romania's own month, a strong army in Bucharest, a Yugoslav army in the Banat (two marches off), and Romania's other armies as given. */
  const staged = (theirs: number, mine: [string, number][], foreign: string[] = []): Game => {
    const g = startOpen(createGame(7, 'ROM'));
    for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
    beginHuman(g);
    if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
    for (const c of [...g.corps]) if (c.nat === 'ROM' || c.nat === 'YUG') { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); }
    for (const name of foreign) at(g, name).ctrl = 'ROM';
    put(g, 'ROM', 'inf', 12, 'Bucharest');
    put(g, 'YUG', 'inf', theirs, 'Banat');
    for (const [where, divs] of mine) addCorps(g, 'ROM', '4th Army', 'inf', divs, where, {});
    return g;
  };
  const row = (g: Game) => homeAlarms(g, 'ROM').find((a) => a.region === at(g, 'Banat').id)!;
  const card = (g: Game, from: string): string => {
    const r = at(g, 'Banat');
    const look = attackOutlook(g, openingForce(g, at(g, from).units.filter((c) => c.nat === 'ROM'), r).corps, r)!;
    return verdictOf(look).tone;
  };

  it('an army strong enough is sent as before', () => {
    const g = staged(1, [['Transylvania', 8]]);
    expect(card(g, 'Transylvania')).not.toBe('loss');
    const a = row(g);
    expect(a.help).toMatchObject({ region: at(g, 'Transylvania').id, months: 0, to: at(g, 'Banat').id });
    expect(a.lines[2]).toBe('Nearest help: 4th Army at Transylvania, in reach this month.');
    expect(a.hand).toBe('4th Army is in hand. Right-click Banat to send it.');
  });

  it('a weak army in a town the enemy can reach next is told to keep it', () => {
    const g = staged(8, [['Transylvania', 1]]);
    expect(card(g, 'Transylvania')).toBe('loss');
    const a = row(g);
    expect(a.reach).toContain(at(g, 'Transylvania').id);
    // A press still takes that army in hand; the place the paper points at is where it stands.
    expect(a.help).toMatchObject({ region: at(g, 'Transylvania').id, months: 0, to: at(g, 'Transylvania').id });
    expect(a.lines[2]).toBe('Nearest help: 4th Army at Transylvania, in reach this month but too weak to win there. Keep it at Transylvania, where the enemy can come next month.');
    expect(a.hand).toBe('4th Army is in hand. An attack on Banat would fail: keep it at Transylvania.');
    expect(a.hand).not.toContain('Right-click');
  });

  it('a weak army on ground that is not his home is sent to a town of his the enemy can reach next', () => {
    // (Belgrade taken from Yugoslavia: beside the Banat and beside Oltenia, and no home ground of Romania's.)
    const g = staged(8, [['Belgrade', 1]], ['Belgrade']);
    expect(card(g, 'Belgrade')).toBe('loss');
    const a = row(g);
    expect(a.help!.region).toBe(at(g, 'Belgrade').id);
    expect(a.reach).not.toContain(at(g, 'Belgrade').id);
    const to = a.help!.to;
    expect(a.reach).toContain(to);
    const town = g.regions[to].name;
    const corps = at(g, 'Belgrade').units.find((c) => c.nat === 'ROM')!;
    expect(reach(g, corps).get(to)).toMatchObject({ attack: false });
    expect(a.lines[2]).toBe(`Nearest help: 4th Army at Belgrade, in reach this month but too weak to win there. Send it to ${town} instead, where the enemy can come next month.`);
    expect(a.hand).toBe(`4th Army is in hand. An attack on Banat would fail: right-click ${town} to hold that instead.`);
  });

  it('with no town of his in its reach, it is told to wait for more', () => {
    // (Vojvodina taken from Yugoslavia: beside the Banat, and beside no other ground of Romania's.)
    const g = staged(8, [['Vojvodina', 1]], ['Vojvodina']);
    expect(at(g, 'Vojvodina').nb.filter((j) => g.regions[j].owner === 'ROM').map((j) => g.regions[j].name)).toEqual(['Banat']);
    expect(card(g, 'Vojvodina')).toBe('loss');
    const a = row(g);
    expect(a.help).toMatchObject({ region: at(g, 'Vojvodina').id, to: at(g, 'Banat').id });
    expect(a.lines[2]).toBe('Nearest help: 4th Army at Vojvodina, in reach this month but too weak to win there. Bring up more troops before you attack.');
    expect(a.hand).toBe('4th Army is in hand. An attack on Banat would fail as things stand: bring up more troops first.');
  });

  it('says nothing new for a country the player does not play: the card is his alone', () => {
    const g = staged(8, [['Transylvania', 1]]);
    g.human = 'YUG';
    expect(row(g).lines[2]).toBe('Nearest help: 4th Army at Transylvania, in reach this month.');
  });

  it('where the staff can bring in enough from elsewhere, the card is not red and the row stands', () => {
    // The card opens on everyone the roads will carry: one division at Transylvania and eight at Oltenia together.
    const g = staged(3, [['Transylvania', 1], ['Oltenia', 8]]);
    expect(card(g, 'Transylvania')).not.toBe('loss');
    const a = row(g);
    expect(a.lines[2]).toMatch(/^Nearest help: 4th Army at (Transylvania|Oltenia), in reach this month\.$/);
    expect(a.hand).toMatch(/^4th Army is in hand\. Right-click Banat to send it\.$/);
  });

  it('asks the card once for the same troops, writes nothing, and a war with it is the war without', () => {
    const g = staged(8, [['Transylvania', 1]]);
    const before = saveGame(g);
    const first = homeAlarms(g, 'ROM');
    expect(homeAlarms(g, 'ROM')).toEqual(first);
    expect(saveGame(g)).toBe(before);
    // The troops change, and the row follows at once: seven more divisions come up beside the one.
    addCorps(g, 'ROM', '5th Army', 'inf', 12, 'Transylvania', {});
    expect(card(g, 'Transylvania')).not.toBe('loss');
    expect(row(g).hand).toMatch(/Right-click Banat to send it\.$/);
  });

  it('never draws the supply picture afresh itself: on a stale one the row stands as it was', () => {
    // (Both games make supply fresh before they draw, the browser's refresh and the doorway's view, so a row on
    // the screen has the card's answer; a reading of the alarms in between writes nothing all the same.)
    const g = staged(8, [['Transylvania', 1]]);
    g.supplyDirty = true;
    const before = saveGame(g);
    expect(row(g).lines[2]).toBe('Nearest help: 4th Army at Transylvania, in reach this month.');
    expect(saveGame(g)).toBe(before);
    ensureSupply(g);
    expect(row(g).lines[2]).toMatch(/too weak to win there\. Keep it at Transylvania/);
  });

  it('the 3D game is sent the province to point at and the new words', () => {
    const g = staged(8, [['Transylvania', 1]]);
    const door = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { alarms: { region: number; lines: string[]; help: number; pick: number[]; to: number; hand: string }[] } };
    door.load(saveGame(g));
    const sent = door.view().alarms.find((a) => a.region === at(g, 'Banat').id)!;
    expect(sent.help).toBe(at(g, 'Transylvania').id);
    expect(sent.to).toBe(at(g, 'Transylvania').id);
    expect(sent.pick.length).toBe(1);
    expect(sent.lines[sent.lines.length - 1]).toBe('Nearest help: 4th Army at Transylvania, in reach this month but too weak: its attack card gives no chance. Keep it at Transylvania, where the enemy can come next month.');
    expect(sent.hand).toBe('4th Army is in hand. The attack card gives it no chance at Banat: keep it at Transylvania.');
  });
});

describe('the 3D game is sent the row as the rules have it', () => {
  interface Row { case: string; region: number; lines: string[]; help: number; pick: number[]; to: number; hand: string }
  const TC = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { alarms: Row[] } };
  /** A campaign brought to the player's own month, as the 3D game holds it. */
  const playing = (human: string): Game => {
    const g = startOpen(createGame(7, human));
    for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
    beginHuman(g);
    return g;
  };

  it('a row of its own: three sentences, the capital as the place a press sends the help to', () => {
    const g = playing('ROM');
    if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
    put(g, 'YUG', 'inf', 12, 'Serbia');
    const rules = homeAlarms(g, 'ROM')[0];
    expect(rules.case).toBe('open');
    TC.load(saveGame(g));
    const row = TC.view().alarms[0];
    expect(row).toMatchObject({ case: 'open', region: at(g, 'Serbia').id, to: seatOf(g).id });
    expect(row.lines).toEqual(rules.lines);
    expect(row.lines).toHaveLength(3);
    expect(row.lines[0]).toBe('Bucharest lies open to a Yugoslav corps at Serbia, two marches off.');
    expect(row.hand).toBe(rules.hand);
    expect(row.pick).toEqual(rules.help!.corps);
  });

  it('an army with a row already: its sentences, then the capital, then the help', () => {
    const g = playing('GER');
    if (!atWar(g, 'GER', 'SOV')) setWar(g, 'GER', 'SOV');
    const c = addCorps(g, 'SOV', 'Test Army', 'inf', 10, g.nations.SOV.capital, {});
    const from = g.regions[c.reg], to = at(g, 'Hesse');
    from.units.splice(from.units.indexOf(c), 1);
    c.reg = to.id;
    to.units.push(c);
    const rules = homeAlarms(g, 'GER')[0];
    expect(rules.region).toBe(to.id);
    expect(rules.capital).toMatch(/^In the same month it can go on to Berlin, your capital: /);
    TC.load(saveGame(g));
    const row = TC.view().alarms[0];
    expect(row.region).toBe(to.id);
    expect(row.lines).toEqual([rules.lines[0], rules.lines[1], rules.capital, rules.lines[2]].filter((t) => !!t));
    expect(row.lines[row.lines.length - 2]).toBe(rules.capital);
  });
});
