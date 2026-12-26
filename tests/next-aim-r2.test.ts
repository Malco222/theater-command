// Release 2: THE NEXT AIM (the campaign playtest of 24 December 2026, findings 1 and 8). A small country had years
// with nothing to decide once its goals were won or lost, and Germany after France read "That war is yours to start"
// at the head of its list for years. Beside his three campaigns the player now always has one near aim: an offer with
// a clock, laid to fit his position on the day, told when it is set, won or left, and followed by another.
//
// What is pinned here, through the doorway the 3D game uses (TC.start, TC.r2Ship, TC.endMonth, TC.act, TC.load): an
// aim stands from the first day and is the objectives page's fourth entry and a stop of the briefing; one not taken
// up ends in one quiet line with no card, and a different one follows the same month; one won by the player's own
// order is told on a card and counted; an aim stands open when the short campaign is won, and a war saved before the
// aims takes one up when it is loaded; the switch off leaves no flag of the aims in the save; a war nobody plays is
// the same save with the row on the ship list and without it; a war with a player differs by the aims' own flags and
// lines of news alone; an aim never names a country he is at peace with; the row on the chief's list takes the place
// of "That war is yours to start" and of nothing else; and the quiet-months run stops when an aim is decided.
//
// Not pinned here: the words of every row of the ladder in every position (the played wars of the report list them),
// and anything of the 3D game's own screens: the C++ row is read as text, never compiled here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, describe, expect, it } from 'vitest';
import { AIMS, AIM_NEWS, aimOnlyLeft, aimSpot, aimView, judgeAims, layAim, nextAimOn } from '../src/campaign/aims';
import { redAlarm } from '../src/campaign/danger';
import { scheduledDivisions } from '../src/campaign/economy';
import { fieldDivisions, goalOf, goalState } from '../src/campaign/goals';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string }
interface View { todo: Todo[]; nextAim: boolean; date: string; human: string | null }
interface Card { title: string; text: string; kicker?: string; good?: boolean; ending?: boolean }
interface Month { announce: Card[]; fallen?: string; view: View }
interface Page { sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const view = (): View => TC().view() as View;
const page = (): Page => TC().page('goals') as Page;
const endMonth = (): Month => TC().endMonth() as Month;
const entry = (): Page['sections'][number] | undefined => page().sections.find((s) => s.heading.startsWith('NEXT AIM'));
const aimFlags = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('aim:')).sort();
const aimNews = (g: Game): string[] => g.headlines.filter((h) => h.text.includes(AIM_NEWS)).map((h) => h.text);

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const WITHOUT = SHIP.filter((id) => id !== 'nextaimrule');

/** A campaign as the 3D game starts it on Brian's map: the wider chart, then the shipped switches. */
function start(human: string | null, ship: string[] = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}

describe('the next aim ships on, behind its own switch', () => {
  it('the ship list carries its row, on, and the bridge answers its word', () => {
    expect(cpp).toMatch(/\{ TEXT\("nextaim"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("nextaimrule"\), true, TEXT\("The next aim [^\n]*"\), false \},/);
    expect(SHIP).toContain('nextaimrule');
    // (A rule row of the ship list only switches the rule on: the row he reads on OPTIONS is the controller's.)
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${f}`, import.meta.url), 'utf8') as string;
    const controller = src('CampaignPlayerController.cpp');
    expect(controller).toMatch(/Add\(TEXT\("nextaimrule"\), TEXT\("The next aim"\), TEXT\("Beside your three campaigns [^"]+"\),\s+Now\.bNextAim \? TEXT\("ON"\) : TEXT\("OFF"\), Now\.bNextAim\);/);
    expect(controller).toContain('Id == TEXT("nextaimrule") || ');
    expect(controller).toContain('Id == TEXT("nextaimrule") ? Now.bNextAim : ');
    expect(src('CampaignSession.cpp')).toContain('Object->TryGetBoolField(TEXT("nextAim"), Out.bNextAim);');
    expect(src('CampaignView.h')).toMatch(/\tbool bNextAim = false;/);
    expect(src('CampaignOptionShelves.h')).toContain('{ TEXT("nextaimrule"), TEXT("war") }');
    expect(AIMS.months).toBe(12);
    expect(new Set(AIMS.ladder.map((r) => r.n)).size).toBe(AIMS.ladder.length);
  });

  it('a war nobody plays is the same save with the row on the list and without it, month after month', () => {
    const saves: string[][] = [];
    for (const ship of [SHIP, WITHOUT]) {
      start(null, ship);
      const mine = [text()];
      for (let i = 0; i < 3; i++) { endMonth(); mine.push(text()); }
      // (and asked for by hand it is refused: there is nobody to lay an aim for)
      const asked = TC().act('nextaimrule:on') as { ok: boolean; note: string };
      expect(asked.ok).toBe(false);
      expect(asked.note).toBe('The next aim is for a country you lead in the grand campaign.');
      mine.push(text());
      saves.push(mine);
    }
    expect(saves[0]).toEqual(saves[1]);
    expect(saves[0][3]).not.toMatch(/aim:|nextaimrule/);
  }, 120000);

  it('a war with a player differs by the aims\' own flags and lines of news, and by nothing else', () => {
    const wars: Game[] = [];
    for (const ship of [SHIP, WITHOUT]) {
      start('GRE', ship);
      for (let i = 0; i < 3; i++) endMonth();
      wars.push(game());
    }
    const [on, off] = wars;
    // (The playtest of 24 December 2026, second look, the outbreak of war: an aim laid at peace carries the mark
    // 'aim:peace', so that the month a war comes it is set aside. Greece is at peace here, and the mark stands.)
    expect(aimFlags(on)).toEqual(['aim:by', 'aim:laid', 'aim:need', 'aim:on', 'aim:open', 'aim:peace', 'aim:row']);
    expect(aimFlags(off)).toEqual([]);
    expect(aimNews(on)).toEqual(["Greece's next aim is set: New research."]);
    expect(aimNews(off)).toEqual([]);
    // (the table's own mark of where the month's news begins counts the lines, so it stands one further on)
    const book = (g: Game): { h: number } => (g.flags as unknown as { monthBook: { h: number } }).monthBook;
    expect(book(on).h - book(off).h).toBe(1);
    book(on).h = book(off).h;
    for (const k of aimFlags(on)) delete on.flags[k];
    delete on.flags['r2:nextaimrule'];
    on.headlines = on.headlines.filter((h) => !h.text.includes(AIM_NEWS));
    expect(saveGame(on)).toBe(saveGame(off));
  }, 120000);
});

describe('the next aim of a small country at peace, from its first day', () => {
  it('stands from the first day: the fourth entry of the objectives page, a stop of the briefing, one line of news', () => {
    start('GRE');
    const g = game();
    expect(view().nextAim).toBe(true);
    expect(nextAimOn(g)).toBe(true);
    expect(aimSpot(g, 'GRE')).toBe('peace');
    expect(g.flags['aim:open']).toBe(1);
    expect(g.flags['aim:laid']).toBe(1);
    expect(g.flags['aim:by']).toBe(12);
    expect(aimNews(g)).toEqual(["Greece's next aim is set: New research."]);
    const sections = page().sections;
    expect(sections.length).toBe(4);
    const aim = sections[3];
    expect(aim.heading).toBe('NEXT AIM  \u00B7  NEW RESEARCH');
    expect(aim.text).toBe('Your research teams finish one more project by the end of August 1940: 2 in all.\nAn offer, never a duty: nothing is lost by leaving it, and another follows.\nIt runs to the end of August 1940 (12 months left).');
    expect(aim.rows.map((r) => r.title)).toEqual(['\u25CB  2 research projects finished']);
    expect(aim.rows[0].lines).toEqual(['1 finished today: one more to come. 2 of your research teams stand idle: open RESEARCH and give them work.']);
    const cards = (TC().briefing() as { cards: Card[] }).cards;
    const stop = cards.find((c) => c.title.startsWith('NEXT AIM'))!;
    expect(stop.title).toBe('NEXT AIM  \u00B7  NEW RESEARCH');
    expect(stop.text).toMatch(/^Your research teams finish one more project by the end of August 1940: 2 in all\. .* It runs to the end of August 1940 \(12 months left\)\. An offer, never a duty: when it is won or its time is up, another follows\.$/);
    // (his goal row has a step he can take, a league to found: it keeps its place at the head, and the aim stands at
    // the foot of a list that has room for it)
    const list = view().todo.map((t) => t.t);
    expect(list[0]).toBe('YOUR GOAL NEEDS A LEAGUE');
    expect(list[list.length - 1]).toBe('NEXT AIM: NEW RESEARCH');
    expect(list.filter((t) => /NEXT AIM/.test(t))).toHaveLength(1);
  }, 60000);

  it('not taken up, it ends in one quiet line and no card, a different aim follows the same month, and no run stops for it', () => {
    start('GRE');
    const cards: string[] = [];
    for (let i = 0; i < 11; i++) cards.push(...endMonth().announce.map((c) => c.title));
    // The twelfth month, its last: the page says so, and nothing is decided yet.
    expect(view().date).toBe('August 1940');
    expect(entry()!.text).toMatch(/It runs to the end of August 1940 \(this is its last month\)\.$/);
    expect(aimNews(game())).toEqual(["Greece's next aim is set: New research."]);
    TC().quietBegin();
    const out = endMonth();
    cards.push(...out.announce.map((c) => c.title));
    const need = TC().needsYou() as { stop: boolean; reasons: string[]; why: string };
    TC().quietEnd('need');
    const g = game();
    // (The third round's find 8, the same day: one more building is laid only where nothing else is, and a neighbour that says yes today comes first.)
    expect(aimNews(g)).toEqual(["Greece's next aim is set: New research.", "Greece's next aim was not taken up: New research.", "Greece's next aim is set: A league with Yugoslavia."]);
    expect(cards.filter((t) => /AIM/.test(t))).toEqual([]);
    expect(g.flags['aim:won']).toBeUndefined();
    expect(g.flags['aim:open']).toBe(1);
    expect(g.flags['aim:laid']).toBe(13);
    expect(entry()!.heading).toBe('NEXT AIM  \u00B7  A LEAGUE WITH YUGOSLAVIA');
    expect(entry()!.text).toMatch(/^You and Yugoslavia stand together in one league by the end of August 1941\./);
    // (The campaign playtest of 24 December 2026, second look: an offer he let pass asks nothing of him, and it stopped
    // a quiet Greece once a year. The run goes on, and the card it stops on tells the two lines with their month:
    // tests/quiet-stops-r2.)
    expect(need.stop).toBe(false);
    expect(JSON.stringify(need)).not.toContain('next aim');
    expect(aimOnlyLeft(aimNews(g).slice(1))).toBe(true);
    expect(aimOnlyLeft(["Greece's next aim is won: New research.", "Greece's next aim is set: Build at home."])).toBe(false);
    expect(aimOnlyLeft(['Greece\'s next aim "New research" is set aside: the war has come.', "Greece's next aim is set: Hold Athens."])).toBe(false);
    expect(aimOnlyLeft(["Greece's next aim is set: New research."])).toBe(false);
    // (nothing of a defeat anywhere: his campaigns stand as they stood)
    expect(g.headlines.filter((h) => h.text.includes(AIM_NEWS) && /lost|defeat|fail/i.test(h.text))).toEqual([]);
  }, 120000);

  it('won by his own order, it is told on a card that is no ending, counted, and another follows', () => {
    start('GRE');
    const tree = TC().tech() as { nodes: { id: string; can: boolean }[] };
    const first = tree.nodes.find((n) => n.can)!;
    expect((TC().techStart(first.id) as { ok: boolean }).ok).toBe(true);
    let won: Card | undefined, months = 0;
    while (!won && months < 12) { won = endMonth().announce.find((c) => /^Aim won /.test(c.kicker ?? '')); months++; }
    expect(won).toBeDefined();
    expect(won!.title).toBe('THE NEW RESEARCH IS DONE'); // (what he has brought about, not the order said again)
    expect(won!.text).toBe('Your research teams finish one more project by the end of August 1940: 2 in all. It is done.');
    expect(won!.good).toBe(true);
    expect(won!.ending).toBeUndefined();
    const g = game();
    expect(g.flags['aim:won']).toBe(1);
    expect(aimNews(g).slice(0, 2)).toEqual(["Greece's next aim is set: New research.", "Greece's next aim is won: New research."]);
    // Another is laid the same month, and it is not the same one over again.
    const now = aimView(g, 'GRE');
    expect(now.state).toBe('open');
    expect(now.id).not.toBe('research');
    expect(entry()!.text).toMatch(/One aim won so far\.$/);
  }, 120000);

  it('the switch off leaves no flag of the aims in the save; on again, an aim is laid at once', () => {
    start('GRE');
    endMonth();
    const off = TC().act('nextaimrule:off') as { ok: boolean; note: string; view: View };
    expect(off.ok).toBe(true);
    expect(off.note).toBe('The next aim is off: no aim is set, and the one that stood is gone. Your campaigns are as they were.');
    expect(off.view.nextAim).toBe(false);
    expect(aimFlags(game())).toEqual([]);
    expect(Object.keys((JSON.parse(text()) as { flags: Record<string, unknown> }).flags).filter((k) => k.startsWith('aim:'))).toEqual([]);
    expect(entry()).toBeUndefined();
    expect(page().sections.length).toBe(3);
    // (off stays off: the ship list set it once, and the months that follow lay nothing)
    TC().r2Ship(SHIP);
    endMonth();
    expect(aimFlags(game())).toEqual([]);
    const on = TC().act('nextaimrule:on') as { ok: boolean; note: string; view: View };
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The next aim is on: beside your campaigns you always have one near thing to play for, an offer with a year to run and never a duty\. Won or left, another follows\. Yours now: .+\. The O key shows it\.$/);
    expect(on.view.nextAim).toBe(true);
    expect(game().flags['aim:open']).toBe(1);
    expect((TC().nextAim(false) as { on: boolean }).on).toBe(false);
    expect(aimFlags(game())).toEqual([]);
  }, 60000);
});

describe('the next aim beside the campaigns', () => {
  it('a war saved before the aims takes one up when it is loaded, and when the short campaign is won an aim stands open beside it', () => {
    start('HUN', WITHOUT);
    endMonth();
    const old = game();
    expect(aimFlags(old)).toEqual([]);
    // Hungary's short campaign asks for seven divisions and Budapest when 1942 opens: its army is brought up to them in the old save.
    const corps = old.corps.find((c) => c.nat === 'HUN' && !c.dead && c.kind !== 'fort')!;
    corps.divs += Math.ceil(7 - fieldDivisions(old, 'HUN'));
    TC().load(saveGame(old));
    TC().r2Ship(SHIP);
    const g = game();
    expect(g.flags['aim:open']).toBe(1);
    expect(g.flags['aim:laid']).toBe(g.turn);
    expect(aimNews(g).length).toBe(1);
    // (a save made now is read back with its aim as it stood, and nothing is laid twice)
    TC().load(text());
    TC().r2Ship(SHIP);
    expect(aimFlags(game())).toEqual(aimFlags(g));
    expect(aimNews(game())).toEqual(aimNews(g));
    // The months to January 1942, with END THE MONTH alone: no month of them without an aim open.
    let won: Card | undefined, gaps = 0;
    const seen = new Set<string>();
    for (let i = 0; i < 30 && !won; i++) {
      won = endMonth().announce.find((c) => /^VICTORY: /.test(c.title));
      const a = game().flags;
      if (a['aim:open'] !== 1) gaps++;
      seen.add(`${a['aim:row']}:${a['aim:laid']}`);
    }
    expect(won!.title).toBe(`VICTORY: ${goalOf(game(), 'HUN', 'short')!.title.toUpperCase()}`);
    expect(won!.ending).toBe(true);
    expect(view().date).toBe('January 1942');
    expect(goalState(game(), 'short')).toBe('won');
    expect(gaps).toBe(0);
    expect(seen.size).toBe(3);
    expect(game().flags['aim:open']).toBe(1);
    const sections = page().sections;
    expect(sections[0].text).toMatch(/Won/);
    expect(sections[sections.length - 1].heading).toMatch(/^NEXT AIM {2}\u00B7 {2}/);
    expect(sections[sections.length - 1].text).toMatch(/It runs to the end of \w+ 194\d \(\d+ months left\)\.$/);
    // (never the same aim twice running)
    const laid = aimNews(game()).filter((t) => t.includes('is set')).map((t) => t.split(': ')[1]);
    for (let i = 1; i < laid.length; i++) expect(laid[i]).not.toBe(laid[i - 1]);
  }, 240000);

  // (The third round's find 8, the same day: "with no enemy left, the next town the campaign needs". An aim named no
  // country he is at peace with, and Italy was offered "New research" here. Now the one row that follows his own
  // campaign names Athens, says who holds it and who a war there brings in, and leaves the choice to him:
  // tests/aim-campaign-r2 pins its words.)
  it('names a country he is at peace with only for his own campaign; on the list it takes the place of a goal row with no step for him, and stands at the foot beside one that has', () => {
    // Italy at peace in September 1939: its goals give the list no row, and the aim stands in that place.
    start('ITA', WITHOUT);
    expect(view().todo.filter((t) => t.k === 'page:goals')).toEqual([]);
    start('ITA');
    const g = game();
    expect(aimSpot(g, 'ITA')).toBe('idle');
    const a = aimView(g, 'ITA');
    expect(a.state).toBe('open');
    expect([a.id, a.place]).toEqual(['goal', g.byName.Athens.id]);
    expect(a.line).toMatch(/You are at peace with Greece: a war there brings /);
    const rows = view().todo.filter((t) => t.k === 'page:goals');
    expect(rows.map((t) => t.t)).toEqual([`NEXT AIM: ${a.title.toUpperCase()}`]);
    expect(rows[0].tip).toBe(`Your next aim, ${a.title}: ${a.text} ${a.line} It runs to the end of August 1940 (12 months left). An offer, never a duty: nothing is lost by leaving it, and another follows.`);
    // (a standing row of the list: the run never stops for the row itself)
    expect(quietRowClass(rows[0]).id).toBe('aim');
    expect(quietRowClass(rows[0]).key).toBeNull();
    // Turkey's goal row names a step he can take, divisions to raise: it keeps its place, and the aim stands after it,
    // last on the list, as well as on the page.
    start('TUR');
    expect(view().todo.filter((t) => t.k === 'page:goals').map((t) => t.t)).toEqual(['3 DIVISIONS SHORT OF YOUR GOAL', 'NEXT AIM: NEW RESEARCH']);
    expect(view().todo[view().todo.length - 1].t).toBe('NEXT AIM: NEW RESEARCH');
    expect(entry()!.heading).toMatch(/^NEXT AIM/);
  }, 60000);

  it('takes the place of "That war is yours to start": the find of Germany after France', () => {
    // Germany with its short campaign won and Paris in hand, at peace with the Soviet Union, its last objective.
    // (Its armies have had their month: with an attack worth making the list has no room for the aim, see below.)
    const row = (ship: string[], moved = true): Todo | undefined => {
      start('GER', WITHOUT);
      const g = game();
      if (moved) for (const c of g.corps) if (c.nat === 'GER') c.ap = 0;
      g.flags['goal:short'] = 1;
      g.regions[g.nations.FRA.capital].ctrl = 'GER';
      TC().load(saveGame(g));
      TC().r2Ship(ship);
      return view().todo.find((t) => t.k === 'page:goals');
    };
    const was = row(WITHOUT)!;
    expect(was.t).toBe('LAST OBJECTIVE: THE SOVIET UNION');
    expect(was.tip).toMatch(/Your last objective is the Soviet Union, and you are at peace with it\. That war is yours to start: open DIPLOMACY\.$/);
    const now = row(SHIP)!;
    const w = game(), a = aimView(w, 'GER');
    expect(now.t).toBe('NEXT AIM: TAKE KATOWICE');
    expect(now.tip).toBe(`Your next aim, ${a.title}: ${a.text} ${a.line} It runs to the end of August 1940 (12 months left). An offer, never a duty: nothing is lost by leaving it, and another follows.`);
    expect(now.tip).not.toMatch(/at peace with it|war is yours/);
    // (and his campaign is where it was: the objectives page still names the Soviet Union)
    expect(page().sections.some((x) => /Soviet Union/.test(x.text))).toBe(true);
    // Its aim names a town in reach of its front, held by an enemy it is at war with already.
    expect(aimSpot(w, 'GER')).toBe('attack');
    expect(['take', 'capital']).toContain(a.id);
    // With his month before him Poland's border can be attacked, and that row takes the last place: it names the aim.
    expect(row(SHIP, false)).toBeUndefined();
    expect(view().todo.find((t) => t.t === 'GROUND YOU COULD TAKE THIS MONTH')!.tip).toContain(`Your next aim is "${a.title}" (the O key).`);
    expect(w.nations.GER.atWar).toContain(w.regions[a.place].ctrl);
    expect(a.title).toBe('Take Katowice');
    expect(a.line).toBe('In the hands of Poland.');
  }, 60000);

  it('a country on the defence is asked to win back its ground, or to hold what the war has come near by a shorter clock', () => {
    start('POL');
    // The eve of the war: the doorway lays nothing before it has begun. Asked of the rules themselves, Warsaw is to hold.
    const eve = game();
    expect(eve.flags['aim:on']).toBe(1);
    expect(eve.flags['aim:open']).toBeUndefined();
    expect(aimSpot(eve, 'POL')).toBe('defence');
    expect(layAim(eve, 'POL')).toBe('Hold Warsaw');
    const h = aimView(eve, 'POL');
    expect(h.id).toBe('hold');
    expect(h.text).toBe('Warsaw is still under your flag when December 1939 ends.');
    expect(h.line).toBe('Under your flag today: 4 months to hold it.');
    expect(h.left).toBe(4);
    // Held to the end of its clock it is won; lost sooner, it goes without a word (the war tells of the fall).
    const held = structuredClone(eve);
    held.turn = h.by;
    expect(judgeAims(held, 'POL')).toBeNull();
    held.turn = h.by + 1;
    expect(judgeAims(held, 'POL')).toMatchObject({ won: true, title: 'Hold Warsaw' });
    const lost = structuredClone(eve), news = lost.headlines.length;
    lost.regions[h.place].ctrl = 'GER';
    expect(judgeAims(lost, 'POL')).toBeNull();
    expect(lost.flags['aim:open']).toBeUndefined();
    expect(lost.headlines.length).toBe(news);
    // Through the doorway, the first month of the war: a home province is lost, and once the capital is safe the aim is to take it back.
    endMonth();
    // (25 December 2026: while the red band says "Poland can fall next month" the aim is to hold, and nothing else is asked.)
    const red = game(), stands = aimView(red, 'POL');
    expect(redAlarm(red, 'POL')).toBe(true);
    expect([stands.id, stands.title]).toEqual(['hold', 'Hold Warsaw']);
    const g = structuredClone(red);
    g.human = 'FRA';
    delete g.flags['aim:open']; g.flags['aim:end'] = 1;
    expect(layAim(g, 'POL')).toBe('Take back Mlawa');
    const a = aimView(g, 'POL');
    expect(a.id).toBe('retake');
    expect(a.title).toBe('Take back Mlawa');
    expect(a.text).toBe('Mlawa is under your flag again by the end of August 1940.');
    expect(a.line).toBe('In the hands of Germany: it must be under your own flag.');
    expect(g.nations.POL.atWar).toContain(g.regions[a.place].ctrl);
  }, 60000);
});

describe('a place to hold is not asked for over and over (the second playtest of late wars, 26 December 2026)', () => {
  const whole = AIMS.ladder.slice();
  afterEach(() => { AIMS.ladder.splice(0, AIMS.ladder.length, ...whole); });
  /** France of October 1939 with a German corps in Savoy: Lyon and Marseille are near enough to be held, and the ladder is cut to that row and the army's. */
  const pressed = (): Game => {
    start('FRA');
    endMonth();
    const g = game(), c = g.corps.find((x) => x.nat === 'GER' && !x.dead && x.kind === 'inf')!, from = g.regions[c.reg], to = g.regions.find((r) => r.name === 'Savoy')!;
    from.units = from.units.filter((x) => x.id !== c.id);
    c.reg = to.id;
    to.units.push(c);
    AIMS.ladder.splice(0, AIMS.ladder.length, ...whole.filter((r) => r.id === 'hold' || r.id === 'army'));
    delete g.flags['aim:open'];
    g.flags['aim:end'] = 1;
    return g;
  };
  /** The aim's clock run to its end, and what the rules make of it then. */
  const runOut = (g: Game): unknown => { g.turn = aimView(g, 'FRA').by + 1; return judgeAims(g, 'FRA'); };

  it('one held is not asked for again within the year, and may be after it', () => {
    const g = pressed(), first = g.turn;
    expect(layAim(g, 'FRA')).toBe('Hold Lyon');
    expect(runOut(g)).toMatchObject({ won: true, title: 'Hold Lyon' });
    const won = g.turn;
    expect(won).toBe(first + 4);
    expect(layAim(g, 'FRA')).toBe('Hold Marseille');
    expect(runOut(g)).toMatchObject({ won: true, title: 'Hold Marseille' });
    // (It went on: Hold Lyon, Hold Marseille, Hold Lyon.)
    expect(layAim(g, 'FRA')).toBe('A bigger army');
    // A year after it was won it rests no longer. (The clock is moved and not the war: by the next autumn his front reads otherwise.)
    const rest = `aim:rest:${g.regions.find((r) => r.name === 'Lyon')!.id}`;
    expect(g.flags[rest]).toBe(won + AIMS.months);
    delete g.flags['aim:open'];
    g.flags[rest] = g.turn;
    expect(layAim(g, 'FRA')).toBe('Hold Lyon');
  }, 60000);

  it('it is won on the day no enemy is left, and not held on into the peace', () => {
    const g = pressed();
    expect(layAim(g, 'FRA')).toBe('Hold Lyon');
    g.turn++;
    expect(judgeAims(g, 'FRA')).toBeNull();
    for (const id of g.nations.FRA.atWar) g.nations[id].atWar = g.nations[id].atWar.filter((x) => x !== 'FRA');
    g.nations.FRA.atWar = [];
    expect(judgeAims(g, 'FRA')).toMatchObject({ won: true, title: 'Hold Lyon' });
    expect(g.flags['aim:open']).toBeUndefined();
  }, 60000);
});

describe('"A bigger army" is not won by waiting', () => {
  // (The review of the night it was built: France's dated mobilisation won this aim in two months with no order given.)
  // (The third round's find 8, the same day: the army's row is a chore now, laid only where no other row has anything
  // for him, and for six months, not twelve. So the ladder is cut to the two chores here, and put back after each.)
  const whole = AIMS.ladder.slice();
  afterEach(() => { AIMS.ladder.splice(0, AIMS.ladder.length, ...whole); });
  /** The war as the rules hold it, with the ladder turned so that the army's row is the next one tried. */
  const turned = (who: string, ship = SHIP): Game => {
    start(who, ship);
    const g = game();
    AIMS.ladder.splice(0, AIMS.ladder.length, ...whole.filter((r) => r.chore));
    for (const k of ['aim:open', 'aim:at', 'aim:need', 'aim:peace']) delete g.flags[k];
    g.flags['aim:row'] = AIMS.ladder.find((r) => r.id === 'build')!.n;
    g.flags['aim:end'] = 2;
    return g;
  };

  it("counts the divisions history's mobilisation still brings inside the clock as had, and says so", () => {
    const g = turned('FRA');
    const clock = AIMS.ladder.find((r) => r.id === 'army')!.months!;
    const have = fieldDivisions(g, 'FRA'), due = scheduledDivisions(g, 'FRA', g.turn + clock - 1);
    expect([clock, have, due]).toEqual([6, 60, 14]);
    expect(layAim(g, 'FRA')).toBe('A bigger army');
    // (a tenth of the army he has, six at most, on top of all that comes by itself)
    expect(g.flags['aim:need']).toBe(60 + 14 + 6);
    expect(aimView(g, 'FRA').line).toMatch(/^60 today, forts not counted: 20 more to come, 14 of them on their way already and 6 still to raise\. An infantry corps costs [\d,]+, and your treasury holds [\d,]+: open /);
    // A country with no dated arrivals is asked as before.
    // (In six months Italy's purse at peace raises no corps at all, and the row is not laid: here it has the money.)
    // (Without Quick building, by which a corps takes one month and Italy's capital pays it more: there the money comes in time.)
    const i = turned('ITA', SHIP.filter((id) => id !== 'quickbuildrule'));
    expect(layAim(i, 'ITA')).toBeNull();
    i.nations.ITA.pp = 400;
    expect(scheduledDivisions(i, 'ITA', i.turn + clock - 1)).toBe(0);
    expect(layAim(i, 'ITA')).toBe('A bigger army');
    expect(i.flags['aim:need']).toBe(43 + 4);
    expect(aimView(i, 'ITA').line).toMatch(/^43 today, forts not counted: 4 more to raise\. /);
  }, 60000);

  it('so the months that bring those divisions leave it open', () => {
    const g = turned('FRA');
    TC().load(saveGame(g));
    TC().r2Ship(SHIP);
    AIMS.ladder.splice(0, AIMS.ladder.length, ...whole);
    expect(aimView(game(), 'FRA').title).toBe('A bigger army');
    for (let m = 0; m < 4; m++) endMonth();
    const later = game();
    // (the mobilisation has come in, and the aim still asks for more than it brought)
    expect(fieldDivisions(later, 'FRA')).toBeGreaterThan(60);
    const a = aimView(later, 'FRA');
    if (later.nations.FRA.alive && a.title === 'A bigger army') expect(a.state).toBe('open');
    expect(later.flags['aim:won'] ?? 0).toBe(0);
  }, 120000);

  it('is not offered while a standing call-up raises a wave every month', () => {
    // The Soviet Union at peace has no call-up running: the aim can be laid. At war with a great power it raises corps
    // each month with no order, and the row is passed over.
    const peace = turned('SOV');
    expect(layAim(peace, 'SOV')).toBe('A bigger army');
    const war = turned('SOV');
    war.nations.SOV.atWar.push('GER');
    war.nations.GER.atWar.push('SOV');
    expect(layAim(war, 'SOV')).not.toBe('A bigger army');
  }, 60000);
});
