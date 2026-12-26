// Release 2: THE NEXT AIM, A CAMPAIGN ON THE MAP (the campaign playtest of 24 December 2026, second look, finding 8:
// "One aim for four years ... there is enough to do and no one says what for"; and the night the aims were built
// Germany was offered "Take Lillehammer", then "Take Nalut", single towns with no thread between them). A great power
// at war is now offered the next step of a campaign: a stretch of ground to clear, by the map's own name for it; the
// road to a capital; a landing on a shore that leads somewhere. An aim won is followed by the one that carries it on.
// And an aim laid at peace is set aside, without blame, the month a war comes.
//
// What is pinned here, through the doorway the 3D game uses (TC.start, TC.r2Ship, TC.load, TC.endMonth) on wars built
// from the first day: the three rows and their numbers; Germany's first town, capital and country in one thread, and
// the words of each; the line that counts what is left of a stretch, down to the last province; the shorter title the
// chief's list takes where the full one is too long for its row; a great power at peace that is attacked; a small
// country attacked in its own war, with no card; a war already fought that gains an enemy and keeps its aim; and a
// landing named by its shore, with the country behind it as the next aim; and that shore a great enemy's, however
// empty the beaches of a small one at the far end of the world.
//
// Not pinned here: which stretch, capital or shore every saved war of the report is offered (the report's table lists
// them), and the 3D game's own screens. No place is named here because history fought there: each is what the map
// gives on the day, with the ground handed over by the test where a step must be won.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { AIMS, AIM_NEWS, aimSpot, aimView } from '../src/campaign/aims';
import { allied, setWar, theatreName } from '../src/campaign/game';
import { crossingsOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string }
interface View { todo: Todo[]; date: string }
interface Card { title: string; text: string }
interface Month { announce: Card[]; view: View }
interface Section { heading: string; text: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string }[] }[] }
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const view = (): View => TC().view() as View;
const endMonth = (): Month => TC().endMonth() as Month;
const entry = (): Section | undefined => (TC().page('goals') as { sections: Section[] }).sections.find((s) => s.heading.startsWith('NEXT AIM'));
/** The aim's row on the chief's list, as he reads it. */
const listed = (): string | undefined => view().todo.map((t) => t.t).find((t) => /NEXT AIM/.test(t));
/** Where the list has no room for that row, the row of the ground he could take names the aim. */
const named = (): string | undefined => /Your next aim is "([^"]+)" \(the O key\)\./.exec(view().todo.find((t) => t.t === 'GROUND YOU COULD TAKE THIS MONTH')?.tip ?? '')?.[1];
const aimFlags = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('aim:')).sort();
const aimNews = (g: Game): string[] => g.headlines.filter((h) => h.text.includes(AIM_NEWS)).map((h) => h.text);

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** A campaign as the 3D game starts it on Brian's map; with `dated`, the door's own history, so that its wars come. */
function start(human: string, seed = 7, dated = false): void {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human, view: 'grand', seed, world: true, level: door.level, depth: door.depth, ...(dated ? { history: door.history } : {}), ship: SHIP });
  TC().r2Ship(SHIP);
}
/** The war as changed by the test, taken up again through the doorway: the aim is judged and the next one laid there. */
function through(g: Game): void {
  TC().load(saveGame(g));
  TC().r2Ship(SHIP);
}
/** A province handed to the player: its defenders gone, his flag over it. */
function hand(g: Game, nat: string, r: Region): void {
  for (const c of g.corps) if (c.reg === r.id && !allied(g, c.nat, nat)) c.dead = true;
  r.units = r.units.filter((c) => !c.dead);
  if (r.garr) r.garr = r.garr.filter((c) => !c.dead);
  r.ctrl = nat;
}
/** The place the open aim names is handed over, and the war taken up again. */
function win(nat: string): void {
  const g = game();
  hand(g, nat, g.regions[g.flags['aim:at']]);
  through(g);
}

describe('the rows of a campaign', () => {
  it('stand in the ladder for great powers alone, under their own numbers, before the single town and the plain landing', () => {
    const row = (id: string): (typeof AIMS.ladder)[number] => AIMS.ladder.find((r) => r.id === id)!;
    expect([row('theatre').n, row('landing').n, row('road').n]).toEqual([10, 11, 12]);
    expect(new Set(AIMS.ladder.map((r) => r.n)).size).toBe(AIMS.ladder.length);
    for (const id of ['theatre', 'landing', 'road']) expect(row(id).great).toBe(true);
    for (const r of AIMS.ladder) if (!['theatre', 'landing', 'road'].includes(r.id)) expect(r.great).toBeUndefined();
    expect(row('theatre').fits).toEqual(['attack', 'defence']);
    expect(row('road').fits).toEqual(['attack']);
    expect(row('landing').fits).toEqual(['sea']);
    // (a stretch of ground is the work of more than a year)
    expect(row('theatre').months).toBe(24);
    expect([AIMS.theatre.most, AIMS.road.marches]).toEqual([24, 4]);
    expect(AIMS.thread).toEqual(['theatre', 'road', 'landing', 'capital']);
    const at = (id: string): number => AIMS.ladder.findIndex((r) => r.id === id);
    expect(at('road')).toBeLessThan(at('theatre'));
    expect(at('theatre')).toBeLessThan(at('take'));
    expect(at('landing')).toBeLessThan(at('foothold'));
    // Every title of theirs that can outgrow the list's row carries a shorter one.
    expect([row('road').short, row('landing').short]).toEqual(['To {Place}', 'Land {In}']);
  });
});

describe('a thread: the first town, the capital, the country', () => {
  it('Germany is offered Katowice on the first day as before, then Warsaw, then Poland, and reads what is left of it', () => {
    start('GER');
    expect(listed()).toBe('NEXT AIM: TAKE KATOWICE');
    win('GER');
    expect(aimNews(game()).slice(-2)).toEqual(["Germany's next aim is won: Take Katowice.", "Germany's next aim is set: March on Warsaw."]);
    expect(listed()).toBe('NEXT AIM: MARCH ON WARSAW');
    win('GER');
    // The capital taken, the country it stands in is the aim: no single town, and no turn of the ladder.
    let g = game();
    expect(aimNews(g).slice(-2)).toEqual(["Germany's next aim is won: March on Warsaw.", "Germany's next aim is set: Clear Poland."]);
    expect(aimSpot(g, 'GER')).toBe('attack');
    let a = aimView(g, 'GER');
    expect([a.id, a.title, a.short, a.left]).toEqual(['theatre', 'Clear Poland', 'Clear Poland', 24]);
    expect(a.text).toBe('No enemy holds a province in Poland by the end of August 1941.');
    expect(a.label).toBe('No enemy province left in Poland');
    expect(a.line).toBe('15 provinces there are still in enemy hands. The nearest to take is Lodz.');
    expect(aimFlags(g)).toEqual(['aim:at', 'aim:by', 'aim:laid', 'aim:on', 'aim:open', 'aim:row', 'aim:won']);
    expect([g.flags['aim:row'], g.flags['aim:by'], g.flags['aim:won']]).toEqual([10, 24, 2]);
    // (With Warsaw his the list is full, and there is ground worth taking: that row names the aim.)
    expect([listed(), named()]).toEqual([undefined, 'Clear Poland']);
    const e = entry()!;
    expect(e.heading).toBe('NEXT AIM  \u00B7  CLEAR POLAND');
    expect(e.rows[0].title).toBe('\u25CB  No enemy province left in Poland');
    expect(e.rows[0].lines).toEqual(['15 provinces there are still in enemy hands. The nearest to take is Lodz.']);
    // (the button looks at the province to take next, not at a place fixed on the day the aim was set)
    const lodz = g.regions.find((r) => r.name === 'Lodz')!;
    expect(e.rows[0].buttons.map((b) => [b.label, b.act])).toEqual([['GO THERE', `goto:region:${lodz.id}`]]);

    // All of Poland but one province in his hands: the aim stands, and names the one.
    for (const r of g.regions) if (r.ctrl === 'POL' && r.id !== lodz.id) hand(g, 'GER', r);
    through(g);
    g = game();
    a = aimView(g, 'GER');
    expect([a.title, a.state, a.line]).toEqual(['Clear Poland', 'open', 'One province there is still in enemy hands: Lodz.']);
    expect(aimNews(g).slice(-1)).toEqual(["Germany's next aim is set: Clear Poland."]);
    // The last one taken, it is won and counted.
    hand(g, 'GER', g.regions[lodz.id]);
    through(g);
    g = game();
    expect(aimNews(g).slice(-2, -1)).toEqual(["Germany's next aim is won: Clear Poland."]);
    expect(g.flags['aim:won']).toBe(3);
  }, 120000);

  it('a title too long for the list\'s row gives it the aim\'s shorter one', () => {
    start('GER');
    const g = game();
    setWar(g, 'GER', 'UK');
    // (the aim as a landing on that shore would stand: the row of the ladder, the place, the clock)
    const shore = g.regions.find((r) => r.name === 'Highlands')!;
    delete g.flags['aim:need'];
    g.flags['aim:row'] = AIMS.ladder.find((r) => r.id === 'landing')!.n;
    g.flags['aim:at'] = shore.id;
    through(g);
    const a = aimView(game(), 'GER');
    expect([a.title, a.short, a.state]).toEqual(['A foothold in the Highlands', 'Land in the Highlands', 'open']);
    expect(a.text).toBe("The Highlands is in your hands, or an ally's, by the end of August 1940.");
    expect(a.label).toBe("The Highlands in your hands or an ally's");
    expect(`NEXT AIM: ${a.title.toUpperCase()}`.length).toBeGreaterThan(34);
    expect(listed()).toBe('NEXT AIM: LAND IN THE HIGHLANDS');
    expect(entry()!.heading).toBe('NEXT AIM  \u00B7  A FOOTHOLD IN THE HIGHLANDS');
  }, 60000);
});

describe('the outbreak of war', () => {
  it('a great power at peace is attacked: the aim laid at peace is set aside in one line, and the war\'s own aim follows', () => {
    start('ITA');
    let g = game();
    expect(aimSpot(g, 'ITA')).toBe('idle');
    // (The third round's find 8, the same day: with no enemy the aim is the place Italy's own campaign asks for. It was "New research".)
    expect(listed()).toBe('NEXT AIM: ATHENS');
    // (an aim laid at peace carries its mark)
    expect(aimFlags(g)).toEqual(['aim:at', 'aim:by', 'aim:laid', 'aim:on', 'aim:open', 'aim:peace', 'aim:row']);
    setWar(g, 'ITA', 'UK');
    through(g);
    g = game();
    expect(aimNews(g)).toEqual([
      "Italy's next aim is set: Athens.",
      'Italy\'s next aim "Athens" is set aside: the war has come.',
      "Italy's next aim is set: Clear North Africa.",
    ]);
    // Neither won nor left: nothing is counted, the mark of peace is gone, and the new aim carries none.
    expect(aimFlags(g).filter((k) => !k.startsWith('aim:vs:'))).toEqual(['aim:at', 'aim:by', 'aim:laid', 'aim:on', 'aim:open', 'aim:row']);
    expect(aimSpot(g, 'ITA')).toBe('attack');
    const a = aimView(g, 'ITA');
    expect([a.id, a.title, a.left]).toEqual(['theatre', 'Clear North Africa', 24]);
    expect(a.line).toBe('11 provinces there are still in enemy hands. The nearest to take is Sidi Barrani.');
    expect(listed()).toBe('NEXT AIM: CLEAR NORTH AFRICA');
    const e = entry()!;
    expect(e.heading).toBe('NEXT AIM  \u00B7  CLEAR NORTH AFRICA');
    expect(e.text).toBe('No enemy holds a province in North Africa by the end of August 1941.\nAn offer, never a duty: nothing is lost by leaving it, and another follows.\nIt runs to the end of August 1941 (24 months left).');
    // The month after, it stands: an aim laid in the war is not set aside by the war.
    const m = endMonth();
    expect(m.announce.filter((c) => /AIM/.test(c.title))).toEqual([]);
    expect(aimNews(game()).length).toBe(3);
    expect(aimView(game(), 'ITA').title).toBe('Clear North Africa');
  }, 120000);

  it('a small country attacked in its own war: one line, no card, nothing counted, and an aim that fits the war', () => {
    start('FIN', 1, true);
    expect(aimFlags(game())).toEqual(['aim:by', 'aim:laid', 'aim:need', 'aim:on', 'aim:open', 'aim:peace', 'aim:row']);
    const cards: Card[] = [];
    let last = '';
    for (let i = 0; i < 3; i++) { const m = endMonth(); cards.push(...m.announce); last = m.view.date; }
    const g = game();
    expect(last).toBe('December 1939');
    expect(g.nations.FIN.atWar).toContain('SOV');
    expect(aimNews(g)).toEqual([
      "Finland's next aim is set: New research.",
      'Finland\'s next aim "New research" is set aside: the war has come.',
      // (It was "Take Belomorsk", beside a red band that said "Finland can fall next month": the Mac's night of 25 December 2026.)
      "Finland's next aim is set: Hold Helsinki.",
    ]);
    expect(cards.filter((c) => /AIM/.test(c.title) || /set aside/.test(c.text))).toEqual([]);
    // (The third round's find 8, the same day: the front with the Soviet Union is noted as one that stood when this aim was laid.)
    expect(aimFlags(g)).toEqual(['aim:at', 'aim:by', 'aim:laid', 'aim:on', 'aim:open', 'aim:row', 'aim:vs:SOV']);
    // (the new aim's clock runs from the month the war came, and no campaign is offered to a small country)
    expect([g.flags['aim:laid'], g.flags['aim:by']]).toEqual([4, 7]);
    expect(aimView(g, 'FIN').id).toBe('hold');
  }, 180000);
});

describe('a landing that leads somewhere', () => {
  it('Britain: a war already fought keeps its aim when an enemy joins; North Africa, then a named shore, then the country behind it', () => {
    start('UK');
    // On the first day German fighters bar every crossing: no shore can be named, and the aim is one he can carry out at
    // home. (The newcomer's night playtest of 26 December 2026: it was "A foothold over the sea" for twelve months, while
    // MOVE THE ARMY said that every landing "would be thrown back into the sea".)
    expect(listed()).toBe('NEXT AIM: NEW RESEARCH');
    let g = game();
    expect(aimFlags(g)).toEqual(['aim:by', 'aim:laid', 'aim:need', 'aim:on', 'aim:open', 'aim:row']);
    setWar(g, 'UK', 'ITA');
    through(g);
    g = game();
    expect(aimNews(g)).toEqual(["The United Kingdom's next aim is set: New research."]);
    // He leaves it: with Italy beside Egypt, the stretch of ground they stand on is the aim.
    delete g.flags['aim:open'];
    g.flags['aim:end'] = 2;
    through(g);
    g = game();
    let a = aimView(g, 'UK');
    expect([a.title, a.line]).toEqual(['Clear North Africa', '15 provinces there are still in enemy hands. The nearest to take is Bir Hakeim.']);
    // North Africa cleared, the enemy lies over the sea: a shore is named, one with enemy ground behind the beach. (It was
    // Calabria until 26 December 2026, where nothing feeds an army: Sicily has the harbour. wayover.ts, `fedAt`.)
    for (const r of g.regions) if (theatreName(r) === 'North Africa' && g.nations.UK.atWar.includes(r.ctrl)) hand(g, 'UK', r);
    through(g);
    g = game();
    expect(aimNews(g).slice(-2)).toEqual(["The United Kingdom's next aim is won: Clear North Africa.", "The United Kingdom's next aim is set: A foothold in Sicily."]);
    expect(aimSpot(g, 'UK')).toBe('sea');
    a = aimView(g, 'UK');
    expect([a.id, a.title, a.short, a.left]).toEqual(['landing', 'A foothold in Sicily', 'Land in Sicily', 12]);
    expect(a.text).toBe("Sicily is in your hands, or an ally's, by the end of August 1940.");
    expect(a.label).toBe("Sicily in your hands or an ally's");
    expect(a.line).toBe('In the hands of Italy. When this aim was set, a landing here had the best outlook of the shores your ships could reach. Today you cannot see what stands there. Your ships carry 4 corps a month.');
    const shore = g.regions[g.flags['aim:at']];
    expect(shore.nb.some((j) => g.regions[j].ctrl === 'ITA')).toBe(true);
    expect(listed()).toBe('NEXT AIM: A FOOTHOLD IN SICILY');
    expect(entry()!.rows[0].buttons.map((b) => b.act)).toEqual([`goto:region:${shore.id}`]);
    // The beach won, the country behind it follows.
    win('UK');
    g = game();
    expect(aimNews(g).slice(-2)).toEqual(["The United Kingdom's next aim is won: A foothold in Sicily.", "The United Kingdom's next aim is set: Clear Italy."]);
    a = aimView(g, 'UK');
    expect([a.id, a.title, a.line]).toEqual(['theatre', 'Clear Italy', '17 provinces there are still in enemy hands. The nearest to take is Reggio.']);
    expect(g.flags['aim:won']).toBe(2);
  }, 180000);

  it('the war that counts comes first: a small country far away with empty beaches is no aim beside Italy (Aysen, 25 December 2026)', () => {
    start('UK');
    let g = game();
    setWar(g, 'UK', 'ITA');
    setWar(g, 'UK', 'CHL');
    delete g.flags['aim:open'];
    g.flags['aim:end'] = 2;
    through(g);
    g = game();
    expect(aimView(g, 'UK').title).toBe('Clear North Africa');
    // North Africa cleared, the enemy lies over the sea: Chile's shore is open to every ship and nobody stands there.
    g.corps = g.corps.filter((c) => c.nat !== 'CHL');
    for (const r of g.regions) if (theatreName(r) === 'North Africa' && g.nations.UK.atWar.includes(r.ctrl)) hand(g, 'UK', r);
    through(g);
    const now = game(), a = aimView(now, 'UK');
    expect(crossingsOf(now, 'UK', { every: true }).some((x) => x.to.ctrl === 'CHL')).toBe(true);
    expect([a.id, now.regions[now.flags['aim:at']].ctrl, a.title]).toEqual(['landing', 'ITA', 'A foothold in Sicily']);
  }, 180000);
});
